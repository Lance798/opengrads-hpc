"""One GrADS that stays open, driven through pipes (grads -u)."""
import atexit
import os
import queue
import re
import select
import shlex
import shutil
import signal
import struct
import subprocess
import tempfile
import threading
import zlib

from . import fields

ANSI = re.compile(r"\x1b\[[0-9;]*m")
RC = re.compile(r"<RC> (-?\d+) </RC>")
QUIT = -1
EXIT = 4              # a script that ended with `exit`, which is no error
START_SECONDS = 60
# Ends GrADS, which would go on with a long calculation, if Python is killed: then
# the pipe to this shell closes. An idle GrADS ends by itself within the first second.
WATCH = "read x; sleep 1; kill -TERM -$1 2>/dev/null; sleep 2; kill -KILL -$1 2>/dev/null"


class GradsError(RuntimeError):
    """A command that failed. `command` is the command, `output` what GrADS said."""

    def __init__(self, message, command="", output=""):
        super().__init__(f"{message}\n{output}" if output else message)
        self.message, self.command, self.output = message, command, output
        self.printed = False    # the output is in the notebook already

    def _render_traceback_(self):       # for IPython: where in Python does not matter here
        text = self.message if self.printed else str(self)
        return [f"\x1b[31mGradsError\x1b[39m: {text}"]


class _Call:
    """A command on its way. Only the thread that runs it reads from GrADS, so that an
    interrupt of Python, which can come at any moment, never loses a part of an answer."""

    def __init__(self, command):
        self.command = command
        self.events = queue.Queue()     # ("line", text), ("ask", prompt), ("done", None)
        self.done = threading.Event()
        self.answered = threading.Event()
        self.interrupted = False
        self.lines = []
        self.rc = None                  # stays None if GrADS ended before it answered
        self.error = None


class Grads:
    """GrADS, started by the first command, and anew by the next one after it has ended.

    ga("d t2m")            run a command, or several lines of them; returns what they print
    ga.get("ave(t2m,t=1,t=4)")   a field as xarray.DataArray
    ga.put("anom", field)  the other way: then `d anom`
    ga.show()              the picture, for a notebook
    """

    def __init__(self, exe=None, options=""):
        self.exe, self.options = exe, options
        self._process = self._watcher = self._folder = None
        self._buffer = b""
        self._count = 0
        self._put = {}
        self._lock = threading.RLock()
        atexit.register(self.close)

    # ---- start and end

    @property
    def running(self):
        return self._process is not None

    def _program(self):
        given = self.exe or os.environ.get("GRADS_EXE")
        found = shutil.which(os.path.expanduser(given)) if given else \
            shutil.which("opengrads") or shutil.which("grads")
        if found:
            return found
        raise GradsError(f"There is no program {given}." if given else
                         "GrADS was not found. Say where it is, for example with\n"
                         "%env GRADS_EXE=/path/to/opengrads-hpc/opengrads")

    def start(self):
        if self.running:
            return
        options = shlex.split(self.options)
        command = [self._program(), "-u", "-b"]
        if not any(re.match(r"-[a-z]*[lpa]", o) for o in options):
            command.append("-l")
        self._buffer, self._put = b"", {}
        self._folder = tempfile.TemporaryDirectory(prefix="opengrads-notebook-")
        self._process = subprocess.Popen(
            command + options, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, bufsize=0, start_new_session=True,
            env={**os.environ, "OPENGRADS_TERM": "0", "OPENGRADS_UPDATE_CHECK": "0"})
        self._watcher = subprocess.Popen(
            ["/bin/sh", "-c", WATCH, "watch", str(self._process.pid)], stdin=subprocess.PIPE,
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
        call = _Call(None)
        threading.Thread(target=self._exchange, args=(call,), daemon=True).start()
        try:
            answered = call.done.wait(START_SECONDS)
        except BaseException:
            self._end()
            raise
        if not answered or call.rc is None:
            self._end()
            raise GradsError(f"{command[0]} did not start.", output="\n".join(call.lines))

    def _end(self):
        """Forget the process, and end it if it is still there. Returns its exit status."""
        process, self._process = self._process, None
        if process is None:
            return None
        self._watcher.kill()        # first: it must not act on a number that is free again
        self._watcher.wait()
        self._watcher.stdin.close()
        try:
            process.stdin.close()   # GrADS ends at the end of its input
            process.wait(0.5)
        except (OSError, subprocess.TimeoutExpired):
            pass
        if process.returncode is None:
            os.killpg(process.pid, signal.SIGKILL)
            process.wait()
        process.stdout.close()
        self._folder.cleanup()
        return process.returncode

    def close(self):
        """End GrADS. Its files, settings, and defined variables are gone."""
        self._end()

    def restart(self, options=None):
        """Start anew, with these options of the command line, such as "-p -j 8"."""
        if options is not None:
            self.options = options
        self.close()
        self.start()

    # ---- commands

    def _exchange(self, call):
        """Send the command and collect the answer, in a thread of its own."""
        try:
            if call.command is not None:
                self._process.stdin.write(call.command.encode()+b"\n")
            inside, blank = False, 0
            while True:
                line = self._line(call, inside)
                if line is None:
                    return
                if not inside:      # an empty line after an interrupt is a command as well
                    inside = line == "<IPC>" if call.command is None else \
                        line[:6] == "<IPC> " and line[6:206].strip() == call.command[:200].strip()
                elif RC.fullmatch(line):
                    call.rc = int(RC.fullmatch(line)[1])
                elif line == "</IPC>" and call.rc is not None:
                    return
                elif not line.strip():
                    blank += 1      # those at the end belong to the protocol
                else:
                    for text in [""]*(blank if call.lines else 0)+[line.rstrip()]:
                        call.lines.append(text)
                        call.events.put(("line", text))
                    blank = 0
        except Exception as error:      # the pipe is closed, above all
            call.error = error
        finally:
            call.done.set()
            call.events.put(("done", None))

    def _line(self, call, inside):
        output = self._process.stdout.fileno()
        while b"\n" not in self._buffer:
            if inside and not select.select([output], [], [], 0.3)[0]:
                if not call.interrupted and self._asks():
                    prompt, self._buffer = self._text(self._buffer), b""
                    call.answered.clear()
                    call.events.put(("ask", prompt))
                    call.answered.wait()
                continue
            data = os.read(output, 1 << 16)
            if not data:
                if self._buffer.strip():
                    call.lines.append(self._text(self._buffer))
                return None
            self._buffer += data
        line, self._buffer = self._buffer.split(b"\n", 1)
        return self._text(line)

    @staticmethod
    def _text(data):
        return ANSI.sub("", data.decode("utf-8", "replace"))

    def _asks(self):
        """Whether GrADS waits for a line, as `pull` in a script does. Linux only."""
        try:
            with open(f"/proc/{self._process.pid}/syscall") as file:
                words = file.read().split()
            with open(f"/proc/{self._process.pid}/wchan") as file:
                return len(words) > 1 and words[1] == "0x0" and "pipe_read" in file.read()
        except OSError:
            return False

    def _interrupt(self, call):
        call.interrupted = True
        call.answered.set()
        try:
            os.killpg(self._process.pid, signal.SIGINT)
            if not call.done.wait(1):
                self._process.stdin.write(b"\n")    # `pull` reads to the end of the line first
                if not call.done.wait(10):
                    os.killpg(self._process.pid, signal.SIGKILL)
                    call.done.wait(10)
        except OSError:
            pass
        if call.rc is None:
            self._end()

    def _run(self, command, each=None):
        with self._lock:
            self.start()
            call = _Call(command)
            thread = threading.Thread(target=self._exchange, args=(call,), daemon=True)
            thread.start()
            try:
                while True:
                    try:
                        kind, text = call.events.get(timeout=1)
                    except queue.Empty:
                        if call.done.is_set():
                            break
                        continue
                    if kind == "done":
                        break
                    if kind == "line" and each:
                        each(text)
                    elif kind == "ask":
                        try:
                            answer = input(text)
                        except Exception as error:      # a notebook that runs unattended
                            self._interrupt(call)
                            raise GradsError(f"The script asks for input: {text}", command) from error
                        self._process.stdin.write(answer.encode()+b"\n")
                        call.answered.set()
            except KeyboardInterrupt:
                self._interrupt(call)
                raise
            output = "\n".join(call.lines)
            if call.rc is None:
                status = self._end()
                raise GradsError(f"GrADS has ended unexpectedly (status {status}) at: {command}\n"
                                 "The next command starts it anew, without the files that were open.",
                                 command, output)
            if call.rc == QUIT:
                self._end()
            elif call.rc not in (0, EXIT):
                raise GradsError(f"GrADS stopped at: {command}", command, output)
            return output

    def __call__(self, commands, each=None):
        """Run one command, or one in each line. Returns the text that they print; `each`
        is called with every line of it as it comes. GradsError if one fails."""
        lines = [line.strip() for line in commands.splitlines()]
        return "\n".join(filter(None, [self._run(line, each) for line in lines
                                       if line and not line.startswith("*")]))

    def script(self, text, each=None):
        """Run text in the script language, as if it were a .gs file."""
        with self._lock:
            path = self._path(".gs")
            with open(path, "w", encoding="utf-8") as file:
                file.write(text.rstrip("\n")+"\n")
            return self._run(f"run {path}", each)

    def _path(self, suffix):
        self.start()
        self._count += 1
        return os.path.join(self._folder.name, f"cell{self._count}{suffix}")

    # ---- pictures

    def png(self, width=1400, background="white"):
        """The page as it is now, as the bytes of a PNG file; None if it is empty."""
        with self._lock:
            path = self._path(".png")
            across, up = re.search(r"Page Size = (\S+) by (\S+)", self._run("q gxinfo")).groups()
            self._run(f"gxprint {path} {background} x{width} y{round(width*float(up)/float(across))}")
            with open(path, "rb") as file:
                data = file.read()
            os.unlink(path)
        return None if _empty(data) else data

    def show(self, width=1400, background="white"):
        """The picture for a notebook, at half its width in points, so that it is sharp."""
        from IPython.display import Image
        data = self.png(width, background)
        return None if data is None else Image(data=data, format="png", width=width//2)

    # ---- fields

    def get(self, expression):
        """The values of an expression in the present dimensions, as xarray.DataArray."""
        with self._lock:
            return fields.get(self, expression)

    def put(self, name, field):
        """Define a variable in GrADS from an xarray.DataArray."""
        with self._lock:
            fields.put(self, name, field)


def _empty(png):
    """Whether all rows of a picture are alike, which only an empty page has."""
    width, height, depth, kind = struct.unpack(">IIBB", png[16:26])
    at, data = 8, b""
    while at < len(png):
        size, name = struct.unpack(">I4s", png[at:at+8])
        if name == b"IDAT":
            data += png[at+8:at+8+size]
        at += size+12
    row = (width*depth*{0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[kind]+7)//8+1
    rows = memoryview(zlib.decompress(data))
    return rows[2*row:] == rows[row:-row]   # the first is stored in another way
