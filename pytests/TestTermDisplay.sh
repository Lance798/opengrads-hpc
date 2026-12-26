#!/usr/bin/env bash
# Added in 2026 for the terminal display. GPLv2; see COPYING.
#
# The terminal display (-d Term) draws without an X server and writes the
# picture whenever GrADS waits for the user, plus each animation frame. These
# checks cover what can be seen without a real iTerm2: the PNG and its size,
# one picture per prompt, live frames, looping GIF animations (decoded by an
# independent decoder when python3 is available), the inline image sequence,
# cleanup, the viewer's FIFO wake-up, tmux wrapping and multipart transfer,
# which pictures a terminal gets (iTerm2's, kitty graphics, sixel, or none,
# asked of a terminal that answers as each does), and, inside a real tmux
# (plain, in small steps, and -CC), that every picture arrives whole at its
# pane, that a picture for a pane in another tmux window waits for it, and
# that tmux's word on its terminal picks the pictures. Skipped when the
# build has no Cairo, which the display needs.

set -euo pipefail

repo_root="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_root="${OPENGRADS_BUILD_ROOT:-/tmp/opengrads-build-cpu}"
launcher="${OPENGRADS_LAUNCHER:-$repo_root/opengrads}"
viewer="$repo_root/libexec/grads-termview"
model_ctl="$repo_root/pytests/data/model.ctl"

case "${OPENGRADS_RELEASE_PLATFORM:-$(uname -s)}" in
  Darwin*) plugin_ext=dylib ;;
  *) plugin_ext=so ;;
esac
if [[ ! -r "$build_root/src/.libs/libgxdTerm.$plugin_ext" ]]; then
  printf 'SKIP: terminal display plug-in was not built (needs Cairo)\n'
  exit 0
fi

test_root="$(mktemp -d /tmp/opengrads-term-test.XXXXXX)"
socket_root=""
background_pids=()
cleanup()
{
  local pid socket
  # bash 3.2, on macOS, takes an empty array for an unset one under set -u
  for pid in ${background_pids[@]+"${background_pids[@]}"}; do
    kill "$pid" 2>/dev/null || true
  done
  # Failed Python drivers can leave their private tmux server detached.
  for socket in "${socket_root:-$test_root}"/*.sock; do
    [[ -S "$socket" ]] || continue
    "${TEST_TMUX:-tmux}" -S "$socket" kill-server >/dev/null 2>&1 || true
  done
  rm -rf -- "$test_root"
  if [[ -n "$socket_root" ]]; then rm -rf -- "$socket_root"; fi
}
trap cleanup EXIT

# Unix socket paths are short (104/108 bytes). Keep just the sockets in
# system /tmp even when images and fixtures use a deep TMPDIR.
socket_root="$(/usr/bin/mktemp -d /tmp/opengrads-term-sockets.XXXXXX)"
export TEST_TMUX_SOCKET_DIR="$socket_root"

fail()
{
  printf 'FAIL: %s\n' "$1" >&2
  if [[ -n "${2:-}" ]]; then
    printf '%s\n' "$2" >&2
  fi
  exit 1
}

# PNG width and height, from the IHDR chunk.
png_size()
{
  local hex
  hex="$(od -An -tx1 -j16 -N8 "$1" | tr -d ' \n')"
  printf '%dx%d\n' "$((16#${hex:0:8}))" "$((16#${hex:8:8}))"
}

# Walk the GIF block structure: "WxH frames looping first-delay trailer".
gif_info()
{
  od -An -v -tu1 "$1" | awk '
    { for (i = 1; i <= NF; i++) b[n++] = $i }
    END {
      if (b[0] != 71 || b[1] != 73 || b[2] != 70) { print "not-a-gif"; exit }
      p = 13
      if (int(b[10] / 128) % 2) p += 3 * 2 ^ (b[10] % 8 + 1)
      frames = 0; loop = 0; delay = -1; trailer = 0
      while (p < n) {
        c = b[p]
        if (c == 59) { trailer = 1; break }
        if (c == 33) {
          if (b[p + 1] == 255 && b[p + 3] == 78 && b[p + 11] == 50) loop = 1
          if (b[p + 1] == 249 && delay < 0) delay = b[p + 4] + 256 * b[p + 5]
          p += 2
        } else if (c == 44) {
          frames++
          packed = b[p + 9]
          p += 10
          if (int(packed / 128) % 2) p += 3 * 2 ^ (packed % 8 + 1)
          p++
        } else { print "bad-block"; exit }
        while (b[p] != 0 && p < n) p += b[p] + 1
        p++
      }
      printf "%dx%d %d %d %d %d\n", b[6] + 256 * b[7], b[8] + 256 * b[9],
        frames, loop, delay, trailer
    }'
}

# Decode every frame of a GIF, LZW included, and print "WxH frames". This is
# an independent check of the encoder; it is skipped without python3.
gif_decode()
{
  python3 - "$1" <<'PYTHON'
import sys
d = open(sys.argv[1], 'rb').read()
assert d[:6] == b'GIF89a', 'header'
W = d[6] | d[7] << 8
H = d[8] | d[9] << 8
p = 13
if d[10] & 0x80:
    p += 3 * (2 << (d[10] & 7))
frames = 0
while True:
    c = d[p]
    if c == 0x3b:
        break
    if c == 0x21:
        p += 2
        while d[p]:
            p += d[p] + 1
        p += 1
        continue
    assert c == 0x2c, 'block %d at %d' % (c, p)
    x, y, w, h = [d[p + 1 + 2 * i] | d[p + 2 + 2 * i] << 8 for i in range(4)]
    packed = d[p + 9]
    p += 10
    assert x + w <= W and y + h <= H, 'frame outside the canvas'
    ncolors = 0
    if packed & 0x80:
        ncolors = 2 << (packed & 7)
        p += 3 * ncolors
    mcs = d[p]
    p += 1
    data = bytearray()
    while d[p]:
        data += d[p + 1:p + 1 + d[p]]
        p += d[p] + 1
    p += 1
    clear, eoi = 1 << mcs, (1 << mcs) + 1
    table = [bytes([i]) for i in range(clear)] + [b'', b'']
    cs, prev, out, acc, nb, i = mcs + 1, None, bytearray(), 0, 0, 0
    while True:
        while nb < cs and i < len(data):
            acc |= data[i] << nb
            nb += 8
            i += 1
        assert nb >= cs, 'data ends without an end code'
        code = acc & ((1 << cs) - 1)
        acc >>= cs
        nb -= cs
        if code == clear:
            table = table[:clear + 2]
            cs, prev = mcs + 1, None
            continue
        if code == eoi:
            break
        if code < len(table):
            entry = table[code]
        elif code == len(table) and prev is not None:
            entry = prev + prev[:1]
        else:
            raise AssertionError('invalid code %d' % code)
        out += entry
        if prev is not None and len(table) < 4096:
            table.append(prev + entry[:1])
        prev = entry
        if len(table) == (1 << cs) and cs < 12:
            cs += 1
    assert len(out) == w * h, 'frame has %d pixels, expected %d' % (len(out), w * h)
    assert max(out) < ncolors, 'colour index outside the palette'
    frames += 1
print('%dx%d %d' % (W, H, frames))
PYTHON
}

# The number in "seq", which counts the pictures shown.
seq_number()
{
  local n name
  read -r n name < "$1"
  printf '%s\n' "$n"
}

run_grads()
{
  OPENGRADS_BUILD_ROOT="$build_root" \
  OPENGRADS_COLOR=0 \
  GA_TERM_VIEWER="$viewer" \
    "$launcher" -l -d Term "$@" 2>&1
}

cat > "$test_root/clearloop.gs" <<'GRADS_SCRIPT'
i=1
while (i<=5)
  'clear'
  'set t 'i
  'd ts'
  i=i+1
endwhile
GRADS_SCRIPT

cat > "$test_root/dbuffloop.gs" <<'GRADS_SCRIPT'
'set dbuff on'
i=1
while (i<=5)
  'set t 'i
  'd ts'
  'swap'
  i=i+1
endwhile
GRADS_SCRIPT

# 1. File mode with animation off: the picture, its size, and one picture
#    per prompt however many times a script draws.
pictures="$test_root/pictures"
output="$(
  GA_TERM_MODE=file GA_TERM_DIR="$pictures" GA_TERM_SCALE=1 GA_TERM_SYNC=1 \
  GA_TERM_ANIM=off run_grads -g 400x300 <<GRADS_COMMANDS
open $model_ctl
d ts
!cp $pictures/seq $test_root/seq_after_display
run $test_root/clearloop.gs
!cp $pictures/seq $test_root/seq_after_script
q dims
!cp $pictures/seq $test_root/seq_after_query
quit
GRADS_COMMANDS
)"

[[ -s "$pictures/plot.png" ]] || fail 'no plot.png was written' "$output"
[[ "$(head -c 4 "$pictures/plot.png" | od -An -c | tr -d ' ')" == '211PNG' ]] ||
  fail 'plot.png is not a PNG'
size="$(png_size "$pictures/plot.png")"
[[ "$size" == 400x300 ]] || fail "picture is $size, expected 400x300 from -g"
if command -v python3 > /dev/null 2>&1; then
  python3 - "$pictures/plot.png" <<'PYTHON' || fail 'plot.png does not decode'
import sys, zlib, struct
d = open(sys.argv[1], 'rb').read()
p, idat = 8, b''
while p < len(d):
    n, = struct.unpack('>I', d[p:p + 4])
    kind, body, crc = d[p + 4:p + 8], d[p + 8:p + 8 + n], d[p + 8 + n:p + 12 + n]
    assert struct.unpack('>I', crc)[0] == zlib.crc32(kind + body), 'bad CRC'
    if kind == b'IHDR':
        w, h = struct.unpack('>II', body[:8])
    if kind == b'IDAT':
        idat += body
    p += 12 + n
assert len(zlib.decompress(idat)) == h * (1 + 3 * w), 'wrong amount of pixel data'
PYTHON
fi

after_display="$(seq_number "$test_root/seq_after_display")"
after_script="$(seq_number "$test_root/seq_after_script")"
after_query="$(seq_number "$test_root/seq_after_query")"
(( after_script == after_display + 1 )) ||
  fail "a script drawing five times wrote $((after_script - after_display)) pictures, expected 1"
(( after_query == after_script )) ||
  fail 'a command that draws nothing wrote a new picture'
grep -Fq 'pictures are written to' <<< "$output" ||
  fail 'file mode did not say where the pictures go' "$output"

# 2. Frames are shown as they are made: a script that clears between
#    pictures shows each one.
live="$test_root/live"
GA_TERM_MODE=file GA_TERM_DIR="$live" GA_TERM_SCALE=1 GA_TERM_SYNC=1 \
  run_grads -g 400x300 > /dev/null <<GRADS_COMMANDS
open $model_ctl
d ts
!cp $live/seq $test_root/live_before
run $test_root/clearloop.gs
!cp $live/seq $test_root/live_after
quit
GRADS_COMMANDS
shown=$(( $(seq_number "$test_root/live_after") - $(seq_number "$test_root/live_before") ))
(( shown == 5 )) || fail "a five-frame script showed $shown pictures, expected 5"

# 3. By default a double-buffered loop shows every frame, in order, with no
#    GIF afterwards; written in the background, no frame is skipped.
GA_TERM_MODE=file GA_TERM_DIR="$test_root/frames" \
  run_grads -g 400x300 > /dev/null <<GRADS_COMMANDS
open $model_ctl
run $test_root/dbuffloop.gs
quit
GRADS_COMMANDS
read -r n name < "$test_root/frames/seq"
(( n == 6 )) || fail "a blank page and five frames made $n pictures, expected 6"
[[ "$name" == plot.png && ! -e "$test_root/frames/plot.gif" ]] ||
  fail 'a double-buffered loop left a GIF without GA_TERM_ANIM=gif'

# 4. With GA_TERM_ANIM=gif a double-buffered loop also leaves a looping GIF
#    of all its frames, which decodes.
check_animation()
{
  local label="$1" dir="$2" expect="$3" info
  [[ -s "$dir/plot.gif" ]] || fail "$label: no animation was written"
  info="$(gif_info "$dir/plot.gif")"
  [[ "$info" == "$expect" ]] ||
    fail "$label: GIF is \"$info\", expected \"$expect\" (size frames loop delay trailer)"
  if command -v python3 > /dev/null 2>&1; then
    info="$(gif_decode "$dir/plot.gif")" || fail "$label: the GIF does not decode"
    [[ "$info" == "${expect% * * *}" ]] ||
      fail "$label: decoded \"$info\", expected \"${expect% * * *}\""
  fi
}

GA_TERM_MODE=file GA_TERM_DIR="$test_root/dbuff" GA_TERM_SYNC=1 GA_TERM_ANIM=gif \
  run_grads -g 400x300 > /dev/null <<GRADS_COMMANDS
open $model_ctl
run $test_root/dbuffloop.gs
quit
GRADS_COMMANDS
check_animation 'double-buffer loop' "$test_root/dbuff" '400x300 5 1 20 1'
read -r _ name < "$test_root/dbuff/seq"
[[ "$name" == plot.gif ]] || fail "the last picture shown is $name, not the animation"

GA_TERM_MODE=file GA_TERM_DIR="$test_root/looping" GA_TERM_SYNC=1 GA_TERM_ANIM=gif \
  run_grads -g 400x300 > /dev/null <<GRADS_COMMANDS
open $model_ctl
set looping on
set t 1 5
d ts
quit
GRADS_COMMANDS
check_animation 'set looping on' "$test_root/looping" '400x300 5 1 20 1'

GA_TERM_MODE=file GA_TERM_DIR="$test_root/gifopts" GA_TERM_SYNC=1 \
GA_TERM_ANIM=gif GA_TERM_ANIM_DELAY=0.5 GA_TERM_ANIM_SCALE=0.5 \
  run_grads -g 400x300 > /dev/null <<GRADS_COMMANDS
open $model_ctl
run $test_root/dbuffloop.gs
quit
GRADS_COMMANDS
check_animation 'GIF delay and scale' "$test_root/gifopts" '200x150 5 1 50 1'

output="$(
  GA_TERM_MODE=file GA_TERM_DIR="$test_root/cut" GA_TERM_SYNC=1 GA_TERM_ANIM=gif \
  GA_TERM_ANIM_MAX=3 run_grads -g 400x300 <<GRADS_COMMANDS
open $model_ctl
run $test_root/dbuffloop.gs
quit
GRADS_COMMANDS
)"
check_animation 'GA_TERM_ANIM_MAX=3' "$test_root/cut" '400x300 3 1 20 1'
grep -Fq 'keeps its first 3 frames; 2 more were left out' <<< "$output" ||
  fail 'a cut-short animation gave no warning' "$output"

GA_TERM_MODE=file GA_TERM_DIR="$test_root/async" GA_TERM_ANIM=gif \
  run_grads -g 400x300 > /dev/null <<GRADS_COMMANDS
open $model_ctl
run $test_root/dbuffloop.gs
quit
GRADS_COMMANDS
check_animation 'GIF written in the background' "$test_root/async" '400x300 5 1 20 1'

# 5. Inline mode: one image per drawn picture, none for a cleared page, the
#    last frame of an animation (a GIF with GA_TERM_ANIM=gif), and the
#    temporary directory is gone afterwards. Without a terminal the images
#    go to standard output.
mkdir "$test_root/tmp"
output="$(
  unset TMUX TMUX_PANE
  TMPDIR="$test_root/tmp" GA_TERM_MODE=inline GA_TERM_SCALE=1 GA_TERM_PROTOCOL=iterm2 \
    run_grads -g 200x150 <<GRADS_COMMANDS
open $model_ctl
d ts
clear
run $test_root/dbuffloop.gs
quit
GRADS_COMMANDS
)"
images="$(grep -o $'\033\\]1337;File=inline=1;size=[0-9]*' <<< "$output" | wc -l)"
(( images == 2 )) || fail "inline mode printed $images images, expected 2"
if grep -aq $'\033\\]1337;File=[^:]*:R0lGODlh' <<< "$output"; then
  fail 'inline mode printed a GIF without GA_TERM_ANIM=gif'
fi
output="$(
  unset TMUX TMUX_PANE
  TMPDIR="$test_root/tmp" GA_TERM_MODE=inline GA_TERM_SCALE=1 GA_TERM_ANIM=gif GA_TERM_PROTOCOL=iterm2 \
    run_grads -g 200x150 <<GRADS_COMMANDS
open $model_ctl
run $test_root/dbuffloop.gs
quit
GRADS_COMMANDS
)"
grep -aq $'\033\\]1337;File=[^:]*:R0lGODlh' <<< "$output" ||
  fail 'inline mode did not print the animation as a GIF'
if compgen -G "$test_root/tmp/grads-term-*" > /dev/null; then
  fail 'the temporary picture directory was left behind'
fi

# 6. Outside tmux there is no picture pane: -d Term says so and stops, with
#    or without GA_TERM_MODE=tmux, and leaves no directory behind; chosen by
#    the launcher (GA_TERM_AUTO=1), it writes the pictures to files instead.
for how in auto tmux; do
  rc=0
  output="$(
    unset TMUX
    TMPDIR="$test_root/tmp" GA_TERM_MODE="$how" run_grads <<'GRADS_COMMANDS'
quit
GRADS_COMMANDS
  )" || rc=$?
  grep -Fq 'GrADS is not running inside tmux.' <<< "$output" && (( rc != 0 )) ||
    fail "-d Term went on outside tmux (GA_TERM_MODE=$how, exit $rc)" "$output"
  if grep -Fq 'ga->' <<< "$output"; then
    fail "GrADS took commands with -d Term outside tmux ($how)" "$output"
  fi
done
if compgen -G "$test_root/tmp/grads-term-*" > /dev/null; then
  fail 'the temporary picture directory was left behind outside tmux'
fi
output="$(
  unset TMUX
  TMPDIR="$test_root/tmp" GA_TERM_AUTO=1 run_grads <<'GRADS_COMMANDS'
quit
GRADS_COMMANDS
)"
grep -Fq 'the pictures go to files in' <<< "$output" ||
  fail 'chosen by the launcher outside tmux, -d Term did not write files' "$output"

# 7. The viewer wraps the image for tmux, sizes it to the pane, wakes up for
#    a new picture, sends a picture over 1 MiB in parts, and exits with the
#    GrADS process it follows.
view="$test_root/view"
mkdir "$view"
mkfifo "$view/notify"
cp "$pictures/plot.png" "$view/plot.png"
printf '1 plot.png\n' > "$view/seq"
head -c 1100000 /dev/urandom > "$view/plot.gif"
sleep 30 &
follow_pid=$!
background_pids+=("$follow_pid")
TMUX=/tmp/fake,1,0 "$viewer" "$view" "$follow_pid" \
  > "$test_root/viewer.out" 2>/dev/null < /dev/null &
viewer_pid=$!
background_pids+=("$viewer_pid")

wait_for()
{
  local pattern="$1" i
  for i in $(seq 1 50); do
    if grep -aFq "$pattern" "$test_root/viewer.out" 2>/dev/null; then
      return 0
    fi
    sleep 0.1
  done
  return 1
}

wait_for $'\033Ptmux;\033\033]1337;File=inline=1;' ||
  fail 'the viewer did not show the picture, wrapped for tmux'
grep -aEq 'width=[0-9]+;height=[0-9]+;preserveAspectRatio=1:' \
  "$test_root/viewer.out" || fail 'the viewer did not size the image in cells'
printf '2 plot.gif\n' > "$view/seq"
printf '\n' > "$view/notify"
wait_for $'1337;FileEnd' || fail 'the viewer did not send the new picture'
grep -aFq $'\033Ptmux;\033\033]1337;MultipartFile=inline=1;size=1100000;' \
  "$test_root/viewer.out" || fail 'a large picture was not sent in parts'
grep -ao $'1337;FilePart=[A-Za-z0-9+/=]*' "$test_root/viewer.out" |
  sed 's/^1337;FilePart=//' | tr -d '\n' | base64 -d 2>/dev/null |
  cmp -s - "$view/plot.gif" || fail 'the parts do not add up to the picture'

kill "$follow_pid"
for i in $(seq 1 30); do
  kill -0 "$viewer_pid" 2>/dev/null || break
  sleep 0.1
done
if kill -0 "$viewer_pid" 2>/dev/null; then
  fail 'the viewer did not exit after the GrADS process it follows'
fi

# 8. In --hold mode the viewer only keeps the pane: it prints nothing (GrADS
#    writes all the pane shows, so nothing can land after a picture), and
#    exits with GrADS.
sleep 30 &
follow_pid=$!
background_pids+=("$follow_pid")
"$viewer" --hold "$view" "$follow_pid" > "$test_root/hold.out" 2>/dev/null < /dev/null &
hold_pid=$!
background_pids+=("$hold_pid")
sleep 0.5
kill "$follow_pid"
for i in $(seq 1 30); do
  kill -0 "$hold_pid" 2>/dev/null || break
  sleep 0.1
done
if kill -0 "$hold_pid" 2>/dev/null; then
  fail 'the --hold viewer did not exit after GrADS'
fi
if [[ -s "$test_root/hold.out" ]]; then
  fail 'the --hold viewer printed something' "$(od -c "$test_root/hold.out" | head -5)"
fi
#    But a picture GrADS placed directly (kitty graphics in Konsole), which
#    outlasts the pane, the viewer takes away when GrADS ends without
#    doing so.
printf '123\n' > "$view/kitty"
sleep 30 &
follow_pid=$!
background_pids+=("$follow_pid")
TMUX=/tmp/stand-in,1,0 "$viewer" --hold "$view" "$follow_pid" > "$test_root/hold.out" \
  2>/dev/null < /dev/null &
hold_pid=$!
background_pids+=("$hold_pid")
sleep 0.5
kill "$follow_pid"
for i in $(seq 1 30); do
  kill -0 "$hold_pid" 2>/dev/null || break
  sleep 0.1
done
printf '\033Ptmux;\033\033_Ga=d,d=I,i=123,q=2\033\033\\\033\\' > "$test_root/hold.want"
cmp -s "$test_root/hold.out" "$test_root/hold.want" && [[ ! -e "$view/kitty" ]] ||
  fail 'the --hold viewer did not take away the picture GrADS left' \
    "$(od -c "$test_root/hold.out" | head -5)"

if ! command -v python3 > /dev/null 2>&1; then
  printf 'SKIP: Ctrl-C and tmux checks need python3\n'
  printf 'Terminal display checks passed\n'
  exit 0
fi

# 9. Ctrl-C, typed into a terminal. Half-way through a command line it
#    starts a fresh line, at an empty prompt it does nothing, and it never
#    ends GrADS. During an animation it stops the script, and nothing more
#    is shown until the next command draws. That shows at once: the script's
#    double buffering has ended with it. What a command had drawn by the time
#    it was interrupted is shown, as it stays on the page. It ends a wait for
#    the user, too.
cat > "$test_root/long.gs" <<'GRADS_SCRIPT'
'set dbuff on'
i=1
while (i<=400)
  'set t '%(math_mod(i-1,5)+1)
  'd ts'
  'swap'
  i=i+1
endwhile
say 'loop finished'
GRADS_SCRIPT
cat > "$test_root/once.gs" <<'GRADS_SCRIPT'
'c'
'd ts'
while (1)
  'q undef'
endwhile
GRADS_SCRIPT
cat > "$test_root/ctrlc.py" <<'PYTHON'
import os, pty, sys, time, select
launcher, ctl, root = sys.argv[1:4]
pid, fd = pty.fork()
if pid == 0:
    os.execv(launcher, [launcher, '-l', '-d', 'Term', '-g', '400x300'])
out = bytearray()
def pump(t):
    end = time.time() + t
    while time.time() < end:
        r, _, _ = select.select([fd], [], [], 0.05)
        if r:
            try: out.extend(os.read(fd, 65536))
            except OSError: return
def send(b, t=0.5):
    os.write(fd, b); pump(t)
pump(2)
send(('open ' + ctl + '\r').encode(), 1)
send(b'd ts')
send(b'\x03')
send(b'q dims\r', 1)
send(b'\x03'); send(b'\x03')
send(('run ' + root + '/long.gs\r').encode(), 2)
send(b'\x03', 1.5)
send(('!cp ' + root + '/ctrlc_pics/seq ' + root + '/seq_a\r').encode(), 1.5)
send(('!cp ' + root + '/ctrlc_pics/seq ' + root + '/seq_b\r').encode(), 1)
send(b'd ps\r', 1)
send(('!cp ' + root + '/ctrlc_pics/seq ' + root + '/seq_c\r').encode(), 1)
send(('run ' + root + '/once.gs\r').encode(), 1)
os.system('cp ' + root + '/ctrlc_pics/seq ' + root + '/seq_d')
send(b'\x03', 1.5)
send(('!cp ' + root + '/ctrlc_pics/seq ' + root + '/seq_e\r').encode(), 1)
send(b'q pos\r', 1)                          # no mouse without tmux: it waits for Enter
send(b'\x03', 1)
alive = os.waitpid(pid, os.WNOHANG) == (0, 0)
if alive: send(b'quit\r', 2)
text = out.decode(errors='replace')
print('alive' if alive else 'exited')
print('typed-line-ran' if 'Contouring' in text.split('q dims')[0] else 'typed-line-dropped')
print('dims' if 'Default file number' in text else 'no-dims')
print('loop-finished' if 'loop finished' in text else 'loop-stopped')
print('wait-ended' if text.split('press Enter to continue ')[-1].lstrip('^C\r\n').startswith('Interrupted') else 'wait-went-on')
PYTHON
mkdir "$test_root/ctrlc_pics"
result="$(
  OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 GA_TERM_VIEWER="$viewer" \
  GA_TERM_MODE=file GA_TERM_DIR="$test_root/ctrlc_pics" GA_TERM_SYNC=1 \
    python3 "$test_root/ctrlc.py" "$launcher" "$model_ctl" "$test_root"
)"
[[ "$result" == *alive* ]] || fail 'Ctrl-C ended GrADS' "$result"
[[ "$result" == *typed-line-dropped* ]] ||
  fail 'Ctrl-C did not drop the half-typed command' "$result"
[[ "$result" == *dims* ]] || fail 'the command typed after Ctrl-C did not run' "$result"
[[ "$result" == *loop-stopped* ]] || fail 'Ctrl-C did not stop the animation' "$result"
[[ "$result" == *wait-ended* ]] || fail 'Ctrl-C did not end the wait of q pos' "$result"
a="$(seq_number "$test_root/seq_a")"
b="$(seq_number "$test_root/seq_b")"
c="$(seq_number "$test_root/seq_c")"
d="$(seq_number "$test_root/seq_d")"
e="$(seq_number "$test_root/seq_e")"
(( a == b )) || fail "pictures were still shown after Ctrl-C ($a, then $b)"
(( c == b + 1 )) || fail "the next command after Ctrl-C showed $((c - b)) pictures, expected 1"
(( d == c )) || fail "a script that draws one picture showed $((d - c)) before it was through"
(( e == d + 1 )) || fail "what was drawn before Ctrl-C was shown $((e - d)) times, expected 1"

# 10. Which pictures the terminal shows: GrADS asks it (a kitty graphics
#     query, XTVERSION, the cell size, and Device Attributes, which every
#     terminal answers), unless the environment says. Here a terminal that
#     answers as kitty does gets the kitty graphics protocol, a picture of
#     the cells it fills; one that answers as xterm -ti vt340 does gets sixel
#     like the PNG; iTerm2 its own; a plain xterm, or a terminal that answers
#     nothing, no -d Term at all (unless the launcher chose it: then files).
#     LC_TERMINAL=iTerm2 and GA_TERM_PROTOCOL need no asking.
cat > "$test_root/termkind.py" <<'PYTHON'
import os, pty, fcntl, termios, struct, subprocess, time, select, re, sys, base64, zlib
# termkind.py WHERE PROFILE LAUNCHER CTL ROOT TMUX [VAR=VALUE...]: run GrADS
# on a terminal that answers as PROFILE does, outside tmux (WHERE=direct) or
# as the terminal of a tmux client (WHERE=tmux); draw, and say what came out.
where, profile, launcher, ctl, root, tmux = sys.argv[1:7]
settings = dict(kv.split('=', 1) for kv in sys.argv[7:])
draw = settings.pop('KIND_DRAW', 'd ts')    # the command that draws
hide = settings.pop('KIND_HIDE', '')        # then show another tmux window, and back
PROFILES = {   # kitty graphics, XTVERSION, cell size (CSI 16 t), DA1
    'kitty':  (True, b'kitty(0.32.2)', (18, 9), b'?62;c'),
    'vt340':  (False, b'XTerm(390)', None, b'?63;1;2;4;6;9;15;16;22;28c'),
    'mlterm': (False, b'mlterm(3.9.3)', (19, 10), b'?63;1;2;3;4;6;7;15;18;22;29c'),
    'iterm':  (False, b'iTerm2 3.5.0', None, b'?62;4c'),
    'xterm':  (False, b'XTerm(390)', None, b'?64;1;2;6;9;15;16;17;18;21;22;28c'),
    # Windows Terminal: no XTVERSION, sixel by cells of 10 x 20 whatever its
    # font, and from Windows (ssh, WSL) no pixel size reaches the kernel
    'winterm': (False, None, (20, 10), b'?61;4;6;7;14;21;22;23;24;28;32;42c'),
    # Konsole: kitty graphics without Unicode placeholders, and sixel
    'konsole': (True, b'Konsole 26.08.1', None, b'?62;1;4c'),
    'silent': None,
}
P = PROFILES[profile]
COLS, ROWS, CW, CH = 120, 40, 7, 14
if profile == 'winterm':
    CW, CH = 0, 0
utf8 = 'en_US.UTF-8' if sys.platform == 'darwin' else 'C.UTF-8'
log = root + '/kind-%s-%s.log' % (where, profile)
if os.path.exists(log):
    os.unlink(log)
env = dict(os.environ, TERM='xterm-256color', OPENGRADS_COLOR='0', LANG=utf8, GA_TERM_LOG=log)
for k in ('TMUX', 'TMUX_PANE', 'LC_TERMINAL', 'TERM_PROGRAM', 'KITTY_WINDOW_ID', 'GA_TERM_AUTO',
          'GA_TERM_PROTOCOL', 'GA_TERM_MODE', 'GA_TERM_TMUX_STEP', 'LC_ALL', 'LC_CTYPE'):
    env.pop(k, None)
if where == 'direct':                       # outside tmux, pictures below the commands
    env['GA_TERM_MODE'] = 'inline'
env.update(settings)
if os.sep in tmux:
    env['PATH'] = os.path.dirname(os.path.abspath(tmux)) + os.pathsep + env['PATH']
size = struct.pack('HHHH', ROWS, COLS, COLS * CW, ROWS * CH)
tm = [tmux, '-S', os.path.join(os.environ['TEST_TMUX_SOCKET_DIR'], 'kind.sock'), '-f', '/dev/null']
if where == 'direct':
    pid, fd = pty.fork()
    if pid == 0:
        fcntl.ioctl(0, termios.TIOCSWINSZ, size)
        os.execve(launcher, [launcher, '-l', '-d', 'Term'], env)
    def keys(c):
        os.write(fd, (c + '\r').encode())
else:
    subprocess.run(tm + ['kill-server'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env)
    subprocess.run(tm + ['new-session', '-d', '-s', 'k', '-x', str(COLS), '-y', str(ROWS),
                   launcher + ' -l -d Term; sleep 30'], env=env, check=True)
    fd, slave = pty.openpty()
    fcntl.ioctl(slave, termios.TIOCSWINSZ, size)
    client = subprocess.Popen(tm + ['attach', '-t', 'k'], stdin=slave, stdout=slave,
                              stderr=slave, env=env, start_new_session=True)
    def keys(c):
        subprocess.run(tm + ['send-keys', '-t', 'k:0.0', c, 'Enter'], env=env, check=True)
out = bytearray()
asked = []
answered = {}                               # where the last question of each kind ended
def pump(most, idle):
    end = time.time() + most
    last = time.time()
    while time.time() < end and time.time() - last < idle:
        r, _, _ = select.select([fd], [], [], 0.05)
        if not r:
            continue
        try:
            chunk = os.read(fd, 65536)
        except OSError:
            return
        if not chunk:
            return
        n = len(out)
        out.extend(chunk)
        last = time.time()
        for q, what in ((b'\x1b_Gi=31,', 'kitty'), (b'\x1b[>0q', 'version'), (b'\x1b[>q', 'version'),
                        (b'\x1b[16t', 'cell'), (b'\x1b[18t', 'chars'), (b'\x1b[14t', 'area'),
                        (b'\x1b[c', 'da')):
            # A question may lie across two reads. It gets one answer: tmux
            # takes a second one for typing, and the next command goes with it.
            at = out.find(q, max(n - 40, answered.get(q, 0)))
            if at < 0 or (where == 'direct' and what in asked):
                continue
            answered[q] = at + len(q)
            asked.append(what)
            if P is None:
                continue
            if what == 'kitty' and P[0]:
                os.write(fd, b'\x1b_Gi=31;OK\x1b\\')
            if what == 'version' and P[1]:
                os.write(fd, b'\x1bP>|' + P[1] + b'\x1b\\')
            if what == 'cell' and P[2]:
                os.write(fd, b'\x1b[6;%d;%dt' % P[2])
            if what == 'area' and P[2]:      # tmux 3.6 and later ask
                os.write(fd, b'\x1b[4;%d;%dt' % (ROWS * P[2][0], COLS * P[2][1]))
            if what == 'chars':
                os.write(fd, b'\x1b[8;%d;%dt' % (ROWS, COLS))
            if what == 'da':
                os.write(fd, b'\x1b[' + P[3])
def screen():
    if where == 'direct':
        return out.decode('utf-8', 'replace')
    return subprocess.run(tm + ['capture-pane', '-p', '-J', '-t', 'k:0.0'], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          universal_newlines=True, env=env).stdout
def prompts():
    return screen().count('ga->')
status = None                               # how GrADS ended, once it has (outside tmux)
def ended():
    global status
    if where == 'direct' and status is None:
        done, how = os.waitpid(pid, os.WNOHANG)
        if done:
            status = how
    return status is not None
# Wait for the prompt: typed too soon, a command may be lost. On a terminal
# that shows no pictures GrADS says so, and then either ends or goes on to its
# prompt; a busy machine may take a while between the two.
end = time.time() + 30
while time.time() < end and not prompts() and not ended():
    pump(0.3, 0.3)
    if where == 'tmux' and 'shows no pictures' in screen():
        end = min(end, time.time() + 5)
pump(1, 0.3)                                # what it said last
said = [l for l in screen().splitlines() if 'Terminal display:' in l]
for c in ('open ' + ctl, draw, 'quit') if prompts() else ():
    if c == 'quit' and hide and where == 'tmux':
        subprocess.run(tm + ['new-window', '-t', 'k', 'sleep 60'], env=env, check=True)
        pump(3, 2)
        subprocess.run(tm + ['select-window', '-t', 'k:0'], env=env, check=True)
        pump(5, 2.5)
    n = prompts()
    keys(c)
    end = time.time() + 30
    while time.time() < end and prompts() <= n and c != 'quit':
        pump(0.3, 0.3)
    pump(10, 1.5)
if where == 'direct':
    for _ in range(100):
        if ended():
            print('exit', os.WEXITSTATUS(status) if os.WIFEXITED(status) else 'signal')
            break
        time.sleep(0.1)
    else:
        os.kill(pid, 9)
        print('exit hung')
else:
    client.terminate()
    subprocess.run(tm + ['kill-server'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env)
d = bytes(out)
print('asked', ' '.join(sorted(set(asked))) or 'nothing')

def png_size(png):
    if not png.startswith(b'\x89PNG') or b'IEND' not in png[-12:]:
        return None
    return '%dx%d' % struct.unpack('>II', png[16:24])

# kitty: the picture's parts, put together
for m in re.finditer(rb'\x1b_G(a=T[^;]*);', d):
    keys_, b64, p = m.group(1).decode(), b'', m.start()
    for c in re.finditer(rb'\x1b_G(?:a=T[^;]*|m=\d);([A-Za-z0-9+/=]*)\x1b\\', d[p:]):
        b64 += c.group(1)
        last = p + c.start()
        if re.match(rb'\x1b_G[^;]*m=0;', d[last:]):
            break
    print('kitty', keys_, 'png', png_size(base64.b64decode(b64)))
    # where the cursor was sent before the last part, which places it
    at = re.search(rb'\x1b7\x1b\[(\d+);(\d+)H$', d[max(0, last - 24):last])
    print('kitty-at', '%s;%s' % (at.group(1).decode(), at.group(2).decode()) if at else 'none')
# kitty pictures placed (T) and taken away (D), in order
print('kitty-events', ' '.join('D' if m.group(1) == b'a=d' else 'T' for m in
                               re.finditer(rb'\x1b_G(a=T|a=d)', d)) or 'none')
# kitty placeholders: the rows named by the first mark of each row
marks = '̅̍̎̐̒̽̾̿͆͊͋͌͐͑͒͗͛ͣͤͥͦͧͨͩͪͫͬͭͮͯ҃҄҅҆҇֒֓֔֕֗֘֙֜֝֞֟֠֡֨֩'
t = d.decode('utf-8', 'replace')
rows = sorted(set(marks.index(m.group(1)) for m in
                  re.finditer('\U0010eeee([%s])[%s]' % (marks, marks), t)))
cells = len(re.findall('\U0010eeee(?=[\U0010eeee\x1b]|$)', t))
if rows:
    print('placeholders rows', len(rows), 'in order', rows == list(range(len(rows))),
          'colour', ' '.join(sorted(set(re.findall(r'\x1b\[38;5;(\d+)m\U0010eeee', t)))))
# sixel: decode, and compare with the PNG GrADS wrote
pic = None
for m in re.finditer(rb'\x1bP[0-9;]*q"1;1;(\d+);(\d+)([^\x1b]*)\x1b\\', d):
    W, H, s = int(m.group(1)), int(m.group(2)), m.group(3)
    pal, img = {}, [bytearray(W) for _ in range(H)]
    painted = [bytearray(W) for _ in range(H)]
    x = band = col = 0
    p = 0
    while p < len(s):
        c = s[p]
        if c == 35:
            mm = re.match(rb'#(\d+)(?:;2;(\d+);(\d+);(\d+))?', s[p:])
            col = int(mm.group(1))
            if mm.group(2):
                pal[col] = tuple(int(mm.group(k)) * 255 // 100 for k in (2, 3, 4))
            p += mm.end()
            continue
        if c == 36 or c == 45:
            x = 0
            band += c == 45
            p += 1
            continue
        if c == 33:
            mm = re.match(rb'!(\d+)(.)', s[p:], re.S)
            n, bits = int(mm.group(1)), mm.group(2)[0] - 63
            p += mm.end()
        else:
            n, bits = 1, c - 63
            p += 1
        for _ in range(n):
            for b in range(6):
                y = band * 6 + b
                if bits >> b & 1 and y < H and x < W:
                    img[y][x] = col
                    painted[y][x] = 1
            x += 1
    holes = sum(W - sum(r) for r in painted)
    pic = (W, H, pal, img)
    print('sixel %dx%d colours %d holes %d' % (W, H, len(pal), holes))
pngs = [os.path.join(dp, f) for dp, _, fs in os.walk(settings.get('GA_TERM_DIR', '/nonexistent'))
        for f in fs if f == 'plot.png']
if pic and pngs:
    png = open(pngs[0], 'rb').read()
    pw, ph = struct.unpack('>II', png[16:24])
    raw, p = b'', 8
    while p < len(png):
        n, = struct.unpack('>I', png[p:p + 4])
        if png[p + 4:p + 8] == b'IDAT':
            raw += png[p + 8:p + 8 + n]
        p += 12 + n
    raw = zlib.decompress(raw)              # GrADS writes rows unfiltered
    W, H, pal, img = pic
    alike = total = 0
    for y in range(0, H, 3):
        for x in range(0, W, 3):
            o = (y * ph // H) * (1 + 3 * pw) + 1 + 3 * (x * pw // W)
            total += 1
            alike += all(abs(a - b) < 48 for a, b in zip(pal[img[y][x]], raw[o:o + 3]))
    print('sixel like the PNG %d%%' % (100 * alike // total))
print('iterm', len(re.findall(rb'\x1b\]1337;(?:File|MultipartFile)=', d)))
for line in said:
    print('said', line[line.index('Terminal display:'):].strip())
PYTHON

# kind WHERE PROFILE TMUX [VAR=VALUE...], and the log for a failure
kind()
{
  local where="$1" profile="$2" tmux="$3"
  shift 3
  rm -rf "$test_root/kind-pics"
  OPENGRADS_BUILD_ROOT="$build_root" GA_TERM_VIEWER="$viewer" \
    python3 "$test_root/termkind.py" "$where" "$profile" "$launcher" "$model_ctl" \
      "$test_root" "$tmux" GA_TERM_DIR="$test_root/kind-pics" "$@" 2>&1 || true
  cat "$test_root/kind-$where-$profile.log" 2>/dev/null || true
}

# a terminal of 120 x 40 cells of 7 x 14 pixels: 70% of it is 84 columns
result="$(kind direct kitty -)"
grep -qx 'asked cell da kitty version' <<< "$result" ||
  fail 'the terminal was not asked what it shows' "$result"
grep -Eqx 'kitty a=T,f=100,t=d,q=2,c=84,m=1 png 756x[0-9]+' <<< "$result" ||
  fail 'kitty did not get the picture, made for its cells of 9 pixels' "$result"
result="$(kind direct vt340 -)"
grep -Eqx 'sixel 588x[0-9]+ colours [0-9]+ holes 0' <<< "$result" ||
  fail 'a sixel terminal did not get the picture as sixel' "$result"
grep -Eqx 'sixel like the PNG (8[0-9]|9[0-9]|100)%' <<< "$result" ||
  fail 'the sixel picture is not the plot' "$result"
result="$(kind direct iterm -)"
grep -qx 'iterm 1' <<< "$result" || fail 'iTerm2 did not get its own picture' "$result"
# only iTerm2 plays a GIF: elsewhere the last frame stays
result="$(kind direct kitty - GA_TERM_ANIM=gif "KIND_DRAW=run $test_root/dbuffloop.gs")"
(( $(grep -c '^kitty a=T' <<< "$result") == 1 )) ||
  fail 'kitty did not get the last frame of an animation, once' "$result"
for profile in xterm silent; do
  result="$(kind direct "$profile" -)"
  grep -qx 'exit 1' <<< "$result" && grep -q '^said .*shows no pictures' <<< "$result" ||
    fail "-d Term went on in a terminal that shows no pictures ($profile)" "$result"
  if grep -q '^kitty \|^sixel \|^iterm [1-9]' <<< "$result"; then
    fail "a picture went to a terminal that shows none ($profile)" "$result"
  fi
done
grep -q 'did not answer' <<< "$result" || fail 'no word of a terminal that did not answer' "$result"
result="$(kind direct xterm - GA_TERM_AUTO=1)"
grep -qx 'exit 0' <<< "$result" && grep -q '^said .*they go to files in' <<< "$result" &&
  [[ -s "$test_root/kind-pics/plot.png" ]] ||
  fail 'chosen by the launcher, -d Term did not fall back to files' "$result"
result="$(kind direct xterm - LC_TERMINAL=iTerm2)"
grep -qx 'asked nothing' <<< "$result" && grep -qx 'iterm 1' <<< "$result" ||
  fail 'with LC_TERMINAL=iTerm2 the terminal was asked, or got no picture' "$result"
result="$(kind direct xterm - GA_TERM_PROTOCOL=sixel)"
grep -qx 'asked nothing' <<< "$result" && grep -q '^sixel ' <<< "$result" ||
  fail 'GA_TERM_PROTOCOL=sixel did not send sixel unasked' "$result"

# 11. Inside tmux, with a client attached on a terminal read at 1 MB/s,
#     like an ssh link: the pane says it is waiting until the first picture,
#     every frame arrives whole, each is placed at the viewer pane, and the
#     pane closes with GrADS. Three ways: plain tmux; plain tmux handed the
#     picture a few KB at a time, in parts, as for tmux before 3.3, which
#     drops output the terminal cannot take fast enough; and iTerm2's tmux
#     integration (tmux -CC), where the sequences go into the pane unwrapped
#     and placed at its own top left corner. TEST_TMUX names another tmux to
#     run, such as a build of 3.2a.
tmux_bin="${TEST_TMUX:-tmux}"
if ! command -v "$tmux_bin" > /dev/null 2>&1; then
  printf 'SKIP: tmux checks need tmux\n'
  printf 'Terminal display checks passed\n'
  exit 0
fi
cat > "$test_root/intmux.py" <<'PYTHON'
import os, pty, fcntl, termios, struct, subprocess, time, select, re, sys, base64
launcher, ctl, root, viewer, build, tmux, how = sys.argv[1:8]
control = how == 'control'
sock = os.path.join(os.environ['TEST_TMUX_SOCKET_DIR'], 'tmux-' + how + '.sock')
env = dict(os.environ, TERM='xterm-256color', OPENGRADS_COLOR='0',
           OPENGRADS_BUILD_ROOT=build, GA_TERM_VIEWER=viewer,
           GA_TERM_LOG=root + '/term-' + how + '.log')
if os.sep in tmux:
    env['PATH'] = os.path.dirname(os.path.abspath(tmux)) + os.pathsep + env['PATH']
for k in ('TMUX', 'TMUX_PANE', 'LC_TERMINAL', 'GA_TERM_TMUX_STEP', 'GA_TERM_PROTOCOL'):
    env.pop(k, None)
if how == 'plain':                          # this terminal answers nothing
    env.update(GA_TERM_PROTOCOL='iterm2')
if how == 'steps':
    env.update(GA_TERM_TMUX_STEP='4096', LC_TERMINAL='iTerm2')
COLS, ROWS = 160, 45
tm = [tmux, '-S', sock, '-f', '/dev/null']
subprocess.run(tm + ['new-session', '-d', '-s', 't', '-x', str(COLS), '-y', str(ROWS),
               launcher + ' -l -d Term; sleep 30'], env=env, check=True)
master, slave = pty.openpty()
fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack('HHHH', ROWS, COLS, 0, 0))
client = subprocess.Popen(tm + (['-CC'] if control else []) + ['attach', '-t', 't'],
                          stdin=slave, stdout=slave, stderr=slave, env=env,
                          start_new_session=True)
if control:
    os.write(master, b'refresh-client -C %d,%d\n' % (COLS, ROWS))
out = bytearray()
marks = []                                  # (bytes read before, when)
def pump(most, idle=1.5):
    # Read at about 1 MB/s until nothing has come for idle seconds. Sleep
    # only when ahead of that: a macOS pty hands over a KB or two at a time,
    # and a sleep after each read would make the link ten times slower.
    start = last = time.time()
    end = start + most
    got = 0
    while time.time() < end and time.time() - last < idle:
        r, _, _ = select.select([master], [], [], 0.05)
        if r:
            chunk = os.read(master, 4096)
            marks.append((len(out), time.time()))
            out.extend(chunk)
            got += len(chunk)
            last = time.time()
            ahead = got / 1e6 - (last - start)
            if ahead > 0:
                time.sleep(ahead)
def when(i):
    t = None
    for n, at in marks:
        if n > i:
            break
        t = at
    return '%.2f' % (t - t0) if t else '?'
def fmt(f):
    return subprocess.run(tm + ['display-message', '-p', '-t', 't:0.0', f], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          universal_newlines=True, env=env).stdout.strip()
def keys(*k):
    subprocess.run(tm + ['send-keys', '-t', 't:0.0'] + list(k), check=True, env=env)
pump(3, 3)
panes = subprocess.run(tm + ['list-panes', '-t', 't', '-F', '#{pane_id} #{pane_left} #{pane_top}'],
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True, env=env).stdout.split()
keys('open ' + ctl, 'Enter'); pump(2, 1)
t0 = time.time()
keys('run ' + root + '/dbuffloop.gs', 'Enter'); pump(120, 3)
print('pumped %.2f' % (time.time() - t0))
discarded = fmt('#{client_discarded}')
keys('quit', 'Enter'); pump(3, 1)
version = subprocess.run([tmux, '-V'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True, env=env).stdout.strip()
after = subprocess.run(tm + ['list-panes', '-t', 't'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True,
                       env=env).stdout
client.terminate()
subprocess.run(tm + ['kill-server'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env)
d = bytes(out)
print('panes', len(panes) // 3)
if len(panes) != 6:
    sys.exit()
if control:
    # the picture pane's own output, as tmux hands it to iTerm2
    pane = bytearray()
    for line in d.split(b'\n'):
        m = re.match(rb'%output (%\d+) (.*)', line.rstrip(b'\r'))
        if m and m.group(1) == panes[3].encode():
            pane.extend(re.sub(rb'\\([0-7]{3})', lambda x: bytes([int(x.group(1), 8)]),
                               m.group(2)))
    d = bytes(pane)
    at = rb'\x1b\[H'
else:
    at = rb'\x1b7\x1b\[%d;%dH' % (int(panes[5]) + 1, int(panes[4]) + 1)
pics = whole = placed = 0
arrived = []
for m in re.finditer(rb'\x1b\]1337;(File=|MultipartFile=)([^:\x07]*)', d):
    pics += 1
    if not control:
        arrived.append(when(m.start()))
    size = int(re.search(rb'size=(\d+)', m.group(2)).group(1))
    if m.group(1) == b'File=':
        e = re.match(rb'[^:]*:([A-Za-z0-9+/=]*)\x07', d[m.end():])
        b64 = e.group(1) if e else b''
        ends = []
    else:
        rest = d[m.end():]
        end = rest.find(b'\x1b]1337;FileEnd\x07')
        b64 = b''.join(re.findall(rb'\x1b\]1337;FilePart=([A-Za-z0-9+/=]*)\x07', rest[:end]))
        if end < 0 or re.search(rb'FilePart=[A-Za-z0-9+/=]*[^A-Za-z0-9+/=\x07]', rest[:end]):
            b64 = b''
        ends = [m.end() + end]
    try:
        png = base64.b64decode(b64, validate=True)
    except ValueError:
        png = b''
    whole += len(png) == size and png.startswith(b'\x89PNG') and b'IEND' in png[-12:]
    placed += all(re.search(at + rb'$', d[max(0, i - 32):i]) for i in [m.start()] + ends)
first = d.find(b'\x1b]1337;')
print('waiting', int(0 <= d.find(b'Waiting for a GrADS picture') < first))
print('pictures', pics)
print('whole', whole)
print('placed', placed)
print('wrapped', d.count(b'Ptmux;'))
print('panes-after', len([l for l in after.splitlines() if l.strip()]))
print('tmux', version, 'discarded', discarded, 'bytes', len(d), 'images', d.count(b'1337;File='),
      d.count(b'1337;MultipartFile='), 'arrived', ' '.join(arrived))
PYTHON
for how in plain steps control; do
  result="$(python3 "$test_root/intmux.py" "$launcher" "$model_ctl" "$test_root" \
    "$viewer" "$build_root" "$tmux_bin" "$how" 2>&1)" || \
    fail "tmux test driver failed ($how)" "$result"
  # what GrADS saw, for a failure
  result="$result"$'\n'"$(cat "$test_root/term-$how.log" 2>/dev/null || true)"
  grep -qx 'panes 2' <<< "$result" ||
    fail "GrADS did not split a pane in tmux ($how)" "$result"
  grep -qx 'waiting 1' <<< "$result" ||
    fail "the pane did not say it was waiting before the first picture ($how)" "$result"
  grep -qx 'pictures 5' <<< "$result" ||
    fail "five frames, and only those, did not arrive through tmux ($how)" "$result"
  grep -qx 'whole 5' <<< "$result" ||
    fail "pictures arrived incomplete through tmux ($how)" "$result"
  grep -qx 'placed 5' <<< "$result" ||
    fail "pictures were not placed at the viewer pane ($how)" "$result"
  grep -qx 'wrapped 0' <<< "$result" ||
    fail "passthrough wrapping reached the terminal ($how)" "$result"
  grep -qx 'panes-after 0' <<< "$result" || grep -qx 'panes-after 1' <<< "$result" ||
    fail "the viewer pane outlived GrADS ($how)" "$result"
  printf '  in tmux (%s): %s\n' "$how" "$(grep '^tmux ' <<< "$result")"
done

# 12. A picture drawn while its pane is in another tmux window waits, and
#     appears when the window is shown again.
cat > "$test_root/hidden.py" <<'PYTHON'
import os, pty, fcntl, termios, struct, subprocess, time, select, sys
launcher, ctl, root, viewer, build, tmux = sys.argv[1:7]
sock = os.path.join(os.environ['TEST_TMUX_SOCKET_DIR'], 'tmux-hidden.sock')
env = dict(os.environ, TERM='xterm-256color', OPENGRADS_COLOR='0', OPENGRADS_BUILD_ROOT=build,
           GA_TERM_VIEWER=viewer, GA_TERM_LOG=root + '/term-hidden.log', GA_TERM_PROTOCOL='iterm2')
if os.sep in tmux:
    env['PATH'] = os.path.dirname(os.path.abspath(tmux)) + os.pathsep + env['PATH']
for k in ('TMUX', 'TMUX_PANE', 'LC_TERMINAL', 'GA_TERM_TMUX_STEP'):
    env.pop(k, None)
tm = [tmux, '-S', sock, '-f', '/dev/null']
subprocess.run(tm + ['new-session', '-d', '-s', 'h', '-x', '160', '-y', '45',
               launcher + ' -l -d Term; sleep 30'], env=env, check=True)
master, slave = pty.openpty()
fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack('HHHH', 45, 160, 0, 0))
client = subprocess.Popen(tm + ['attach', '-t', 'h'], stdin=slave, stdout=slave, stderr=slave,
                          env=env, start_new_session=True)
out = bytearray()
def pump(t):
    end = time.time() + t
    while time.time() < end:
        r, _, _ = select.select([master], [], [], 0.05)
        if r:
            out.extend(os.read(master, 65536))
def pics():
    return out.count(b'1337;File=') + out.count(b'1337;MultipartFile=')
def keys(*k):
    subprocess.run(tm + ['send-keys', '-t', 'h:0.0'] + list(k), env=env, check=True)
pump(3)
keys('open ' + ctl, 'Enter'); pump(1)
keys('d ts', 'Enter'); pump(3)
print('shown', pics())
subprocess.run(tm + ['new-window', '-t', 'h', 'sleep 60'], env=env, check=True); pump(1)
n = pics()
keys('c', 'Enter'); pump(0.5)
keys('d ps', 'Enter'); pump(3)
print('hidden', pics() - n)
subprocess.run(tm + ['select-window', '-t', 'h:0'], env=env, check=True); pump(3)
print('back', pics() - n)
keys('quit', 'Enter'); pump(1)
client.terminate()
subprocess.run(tm + ['kill-server'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env)
PYTHON
result="$(python3 "$test_root/hidden.py" "$launcher" "$model_ctl" "$test_root" \
  "$viewer" "$build_root" "$tmux_bin" 2>&1)" || \
  fail 'hidden-pane test driver failed' "$result"
result="$result"$'\n'"$(cat "$test_root/term-hidden.log" 2>/dev/null || true)"
grep -qx 'shown 1' <<< "$result" ||
  fail 'the first picture did not arrive (hidden pane check)' "$result"
grep -qx 'hidden 0' <<< "$result" ||
  fail 'a picture was drawn while its pane was in another window' "$result"
grep -qx 'back 1' <<< "$result" ||
  fail 'the held picture did not appear when its window came back' "$result"

# 13. Inside tmux, tmux says which terminal its client is in, and whether
#     it shows sixel (a tmux built with sixel, 3.5 or later, then draws it
#     in the pane itself): kitty gets the picture and draws it in place of
#     placeholder characters, which tmux keeps with the pane; a sixel
#     terminal gets sixel; iTerm2 its own; a plain xterm no -d Term.
result="$(kind tmux kitty "$tmux_bin")"
# the pane is half of 120 columns, of 7 pixels
read -r cols rows width <<< "$(sed -n \
  's/^kitty a=T,U=1,f=100,t=d,q=2,i=[0-9]*,c=\([0-9]*\),r=\([0-9]*\),m=1 png \([0-9]*\)x.*/\1 \2 \3/p' \
  <<< "$result")"
(( ${cols:-0} >= 58 && ${cols:-0} <= 60 && ${width:-0} == ${cols:-0} * 7 )) ||
  fail 'kitty in tmux did not get the picture, made for the pane' "$result"
grep -Eqx "placeholders rows $rows in order True colour (1[6-9]|[2-9][0-9]|1[0-9][0-9]|2[0-5][0-9])" \
  <<< "$result" || fail 'the kitty placeholders do not cover the picture' "$result"
# An animation: kitty drops an image's placements as soon as another image
# with its id starts to come in, so the pane's pictures take two ids in
# turn, and none is taken away before GrADS ends: the picture shown stays
# until the next is all there.
result="$(kind tmux kitty "$tmux_bin" "KIND_DRAW=run $test_root/dbuffloop.gs")"
sed -n 's/^kitty a=T,U=1,.*,i=\([0-9]*\),.*/\1/p' <<< "$result" | awk '
  NR > 1 && $1 == last { same = 1 }
  { last = $1; ids[$1] = 1; n++ }
  END { for (i in ids) k++; exit !(n >= 3 && k == 2 && !same) }' &&
  grep -Eqx 'kitty-events (T ){3,}D D' <<< "$result" ||
  fail 'the pictures of an animation in kitty did not take two ids in turn' "$result"
# Konsole shows kitty pictures, but not by placeholders, and drops a sixel
# one at any erase in its rows, as tmux makes them for the pane beside: the
# picture goes straight to the pane's top left corner, made for its cells,
# is taken away while another window is shown and put back after, and is
# taken away at quit. Outside tmux it goes at the cursor, as for kitty.
result="$(kind tmux konsole "$tmux_bin" KIND_HIDE=1)"
grep -Eqx 'kitty a=T,f=100,t=d,q=2,C=1,i=[0-9]+,p=1,m=1 png (406|413|420)x[0-9]+' <<< "$result" &&
  grep -Eqx 'kitty-at 1;(60|61|62)' <<< "$result" && ! grep -q '^placeholders' <<< "$result" ||
  fail 'Konsole in tmux did not get the picture placed at the pane' "$result"
grep -qx 'kitty-events T D T D' <<< "$result" ||
  fail 'the picture in Konsole was not taken away with its window, or at quit' "$result"
result="$(kind direct konsole -)"
grep -Eqx 'kitty a=T,f=100,t=d,q=2,c=84,m=1 png 588x[0-9]+' <<< "$result" ||
  fail 'Konsole outside tmux did not get the kitty picture at the cursor' "$result"
result="$(kind tmux iterm "$tmux_bin")"
grep -qx 'iterm 1' <<< "$result" || fail 'iTerm2 in tmux did not get its own picture' "$result"
result="$(kind tmux xterm "$tmux_bin")"
grep -q '^said .*shows no pictures' <<< "$result" ||
  fail '-d Term went on in tmux in a terminal that shows no pictures' "$result"
result="$(kind tmux mlterm "$tmux_bin")"
grep -Eq '^sixel [0-9]+x[0-9]+ colours' <<< "$result" ||
  fail 'a sixel terminal in tmux did not get sixel' "$result"
how="$(sed -n 's/.*protocol: sixel (\(tmux draws\).*/tmux draws it/p' <<< "$result")"
# Windows Terminal draws sixel by cells of 10 x 20 pixels, and tmux before
# 3.6 does not learn that, so GrADS takes cells of that size when it is not
# told: the picture fills the half of 120 columns, rather than six tenths of
# it (tmux 3.4 does not see sixel in it at all, hence GA_TERM_PROTOCOL).
result="$(kind tmux winterm "$tmux_bin" GA_TERM_PROTOCOL=sixel)"
width="$(sed -n 's/^sixel \([0-9]*\)x[0-9]* colours.*/\1/p' <<< "$result" | head -1)"
(( ${width:-0} >= 570 && ${width:-0} <= 600 )) ||
  fail 'Windows Terminal in tmux did not get the picture made for the pane' "$result"
printf '  pictures by terminal: kitty, Konsole, sixel, iTerm2, none; in tmux too (sixel: %s)\n' \
  "${how:-passed through}"

# 14. Clicks: in the tmux pane, a script waiting on "q pos" takes a click in
#     the picture, the cell's centre on the page; a press inside a rubber
#     band and its release give both corners, so zoomin.gs zooms; Enter
#     still answers; and with tmux's mouse on, the keyboard goes back to
#     the GrADS pane. A terminal stand-in sends the clicks as SGR reports.
cat > "$test_root/pos.gs" <<'GRADS_SCRIPT'
'q pos'
say 'POS 'result
'set rband 21 box 0.25 0.25 10.75 7.75'
'q pos'
say 'BAND 'result
GRADS_SCRIPT
cat > "$test_root/click.py" <<'PYTHON'
import os, pty, fcntl, termios, struct, subprocess, time, select, sys
launcher, ctl, root, viewer, build, tmux = sys.argv[1:7]
env = dict(os.environ, TERM='xterm-256color', OPENGRADS_COLOR='0', OPENGRADS_BUILD_ROOT=build,
           GA_TERM_VIEWER=viewer, GA_TERM_PROTOCOL='iterm2', GA_TERM_LOG=root + '/term-click.log')
for k in ('TMUX', 'TMUX_PANE', 'LC_TERMINAL', 'GA_TERM_TMUX_STEP'):
    env.pop(k, None)
if os.sep in tmux:
    env['PATH'] = os.path.dirname(os.path.abspath(tmux)) + os.pathsep + env['PATH']
tm = [tmux, '-S', root + '/tmux-click.sock', '-f', '/dev/null']
subprocess.run(tm + ['new-session', '-d', '-s', 'c', '-x', '160', '-y', '45',
               'cd ' + root + ' && ' + launcher + ' -l -d Term; sleep 30'], env=env, check=True)
subprocess.run(tm + ['set', '-g', 'mouse', 'on'], env=env, check=True)
m, s = pty.openpty()
fcntl.ioctl(s, termios.TIOCSWINSZ, struct.pack('HHHH', 45, 160, 0, 0))
c = subprocess.Popen(tm + ['attach', '-t', 'c'], stdin=s, stdout=s, stderr=s, env=env,
                     start_new_session=True)
def pump(t):
    end = time.time() + t
    while time.time() < end:
        r, _, _ = select.select([m], [], [], 0.05)
        if r:
            os.read(m, 1 << 16)
def keys(*k):
    subprocess.run(tm + ['send-keys', '-t', 'c:0.0'] + list(k), env=env, check=True)
pump(3)
L, T = map(int, subprocess.run(tm + ['list-panes', '-t', 'c', '-F', '#{pane_left} #{pane_top}'],
                               capture_output=True, text=True, env=env).stdout.split()[2:4])
def click(col, row, release=None):          # within the picture pane, 1-based
    os.write(m, b'\x1b[<0;%d;%dM' % (L + col, T + row)); pump(0.3)
    if release:
        col, row = release
    os.write(m, b'\x1b[<0;%d;%dm' % (L + col, T + row)); pump(1.5)
keys('open ' + ctl, 'Enter'); pump(1)
keys('d ts', 'Enter'); pump(3)
keys('run pos.gs', 'Enter'); pump(2)
# a key in the picture pane before the click must not swallow it
subprocess.run(tm + ['send-keys', '-t', 'c:0.1', 'Escape'], env=env, check=True); pump(0.7)
click(40, 10)
click(10, 5, release=(60, 25))
keys('zoomin ts', 'Enter'); pump(2)
click(20, 8, release=(50, 22))
keys('q dims', 'Enter'); pump(1)
keys('q pos', 'Enter'); pump(1.5)
keys('', 'Enter'); pump(1.5)
active = subprocess.run(tm + ['display', '-p', '-t', 'c', '#{pane_index}'], capture_output=True,
                        text=True, env=env).stdout.strip()
print(subprocess.run(tm + ['capture-pane', '-p', '-J', '-t', 'c:0.0', '-S', '-300'],
                     capture_output=True, text=True, env=env).stdout)
print('active', active)
keys('quit', 'Enter'); pump(1)
c.terminate()
subprocess.run(tm + ['kill-server'], capture_output=True, env=env)
PYTHON
result="$(cd "$test_root" && python3 "$test_root/click.py" "$launcher" "$model_ctl" "$test_root" \
  "$viewer" "$build_root" "$tmux_bin" 2>&1)"
result="$result"$'\n'"$(cat "$test_root/term-click.log" 2>/dev/null || true)"
# an 80-column pane of cells twice as tall as wide: the page is 80 cells
# across, 30.9 down; column 40 row 10 is 5.43 inches across, 5.89 up
grep -q '^POS Position = 5.431[0-9]* 5.887[0-9]* 1 0$' <<< "$result" ||
  fail 'a click in the picture did not give its point on the page' "$result"
grep -q '^BAND Position = 1.306[0-9]* 7.262[0-9]* 1 2 21 8.181[0-9]* 1.762[0-9]*$' <<< "$result" ||
  fail 'a drag inside a rubber band did not give both corners' "$result"
grep -Eq 'Lon = 78\.5[0-9]* to 227\.0[0-9]*' <<< "$result" ||
  fail 'zoomin.gs did not zoom to the box dragged in the picture' "$result"
grep -q '^Position = -999.9 -999.9 1 -1$' <<< "$result" ||
  fail 'Enter did not answer q pos' "$result"
grep -qx 'active 0' <<< "$result" ||
  fail 'with tmux mouse on, the keyboard did not go back to the GrADS pane' "$result"
printf '  clicks in the picture: q pos, rubber band, zoomin, Enter\n'

printf 'Terminal display checks passed\n'
