#!/usr/bin/env bash
# Ctrl-C while GrADS draws, prints, reads, or writes. Added in 2026. GPLv2; see
# COPYING.
#
# It has to stop then and there, not when the picture is finished, and say so
# in one line instead of the errors that follow from it. A picture left half
# drawn can be taken back, and drawing it again gives the same as ever. No part
# of a file is left. An animation keeps its last complete frame. Large
# sections of NetCDF files, which are read and written in pieces for this, have
# to come out as before.
set -euo pipefail
repo_root="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_root="${OPENGRADS_BUILD_ROOT:-$repo_root/build}"
launcher="${OPENGRADS_LAUNCHER:-$repo_root/opengrads}"
if ! find "$build_root/src/.libs" -maxdepth 1 \( -name 'libgxpCairo.so' -o -name 'libgxpCairo.dylib' \) \
    -print -quit 2> /dev/null | grep -q .; then
  printf 'SKIP: the checks of Ctrl-C need the Cairo printing plug-in\n'
  exit 0
fi
if ! command -v python3 > /dev/null 2>&1; then
  printf 'SKIP: the checks of Ctrl-C need python3\n'
  exit 0
fi
test_root="$(mktemp -d /tmp/opengrads-interrupt.XXXXXX)"
trap 'rm -rf -- "$test_root"' EXIT
cat > "$test_root/check.py" <<'PY'
import array
import errno
import math
import os
from pathlib import Path
import pty
import random
import re
import select
import signal
import sys
import time
import unittest

LAUNCHER, BUILD = sys.argv[1:3]
ROOT = Path(sys.argv[3])
PROMPT = b'ga-> '
PARTIAL = 'Interrupted: the picture is not complete; undo takes it back, c clears it'
FRAMES = 'Interrupted; undo takes back what was drawn, c clears it'
NX, NY = 1200, 600                 # large enough for a picture to take a while


def data(name, nx, ny, nt, value):
    values = array.array('f')
    for t in range(nt):
        for variable in 0, 1:
            values.extend(value(t, variable, nx, ny))
    if sys.byteorder == 'big':
        values.byteswap()
    (ROOT/(name+'.dat')).write_bytes(values.tobytes())
    (ROOT/(name+'.ctl')).write_text(
        'dset ^%s.dat\noptions little_endian\nundef -9.99e8\nxdef %d linear 0 %g\nydef %d linear -89 %g\n'
        'zdef 1 levels 1000\ntdef %d linear 00z01jan2020 1hr\nvars 2\na 0 99 a\nb 0 99 b\nendvars\n'
        % (name, nx, 350/nx, ny, 178/(ny-1), nt))


noise = random.Random(1)
data('large', NX, NY, 1, lambda t, variable, nx, ny: [10*noise.random()-5 for n in range(nx*ny)])
data('many', 40, 30, 500, lambda t, variable, nx, ny: [
    10*math.sin((i+t*(variable+1))*0.2)*math.cos(j*0.15) for j in range(ny) for i in range(nx)])
(ROOT/'buffered.gs').write_text(
    "'set dbuff on'\nt=1\nwhile (t<=500)\n'set t 't\n'set timelab off'\n'd a'\n'd b'\n'swap'\nt=t+1\nendwhile\n")


class Terminal:
    """GrADS on a terminal. do types a command and waits for the prompt; cut presses Ctrl-C on the way."""

    def __init__(self, *commands):
        self.pid, self.fd = pty.fork()
        if self.pid == 0:
            os.chdir(str(ROOT))
            env = dict(os.environ, OPENGRADS_BUILD_ROOT=BUILD, OPENGRADS_COLOR='0', OPENGRADS_UPDATE_CHECK='0',
                       OPENGRADS_HISTORY='0', GA_PROGRESS='off', TERM='xterm')
            os.execve(LAUNCHER, [LAUNCHER, '-bl', '-d', 'gxdummy', '-h', 'Cairo'], env)
        self.out = b''
        self.wait(30)
        for command in commands:
            self.do(command)

    def read(self, most):
        if select.select([self.fd], [], [], most)[0]:
            try:
                piece = os.read(self.fd, 65536)
            except OSError as error:
                if error.errno != errno.EIO:
                    raise
                piece = b''
            if not piece:
                raise AssertionError('GrADS has ended:\n'+self.out.decode('latin1')[-2000:])
            self.out += piece

    def wait(self, most=120):
        end = time.monotonic()+most
        while not self.out.endswith(PROMPT):
            if time.monotonic() > end:
                raise AssertionError('no prompt after %g s:\n%s' % (most, self.out.decode('latin1')[-2000:]))
            self.read(0.02)

    def do(self, command):
        self.out = b''
        start = time.monotonic()
        os.write(self.fd, command.encode()+b'\n')
        self.wait()
        self.took = time.monotonic()-start
        return self.text()

    def text(self):
        return re.sub(r'\x1b\[[?0-9;]*[a-zA-Z]|\r', '', self.out.decode('latin1'))

    def cut(self, command, after):
        """Returns how long the prompt took to come back, None if the command was through before."""
        self.out = b''
        os.write(self.fd, command.encode()+b'\n')
        end = time.monotonic()+after
        while time.monotonic() < end:
            self.read(0.005)
            if self.out.endswith(PROMPT):
                return None
        start = time.monotonic()
        os.write(self.fd, b'\x03')
        self.wait()
        return time.monotonic()-start if b'Interrupted' in self.out else None

    def close(self):
        os.kill(self.pid, signal.SIGKILL)
        os.waitpid(self.pid, 0)
        os.close(self.fd)


def pixels(name):
    return (ROOT/name).read_bytes()


class Interrupted(unittest.TestCase):
    def start(self, *commands):
        self.grads = Terminal(*commands)
        self.addCleanup(self.grads.close)
        return self.grads

    def stops(self, command, before=(), says='Interrupted', ends=False):
        """Ctrl-C on the way: back at once, not when it would have been through. The commands before it, and it, have
        been given once, to see how long it takes. ends: the last thing it does can't be stopped, which may be most of
        it, so that one of the points will do. Returns what GrADS said."""
        grads = self.grads
        full = grads.took
        late = ''
        for part in 0.4, 0.55, 0.7, 0.25, 0.1, 0.85:           # some of the time is not for drawing
            for again in False, True:                          # a busy machine may be late once
                for line in before:
                    grads.do(line)
                waited = grads.cut(command, part*full)
                if waited is None or says not in grads.text():
                    break
                if waited < max(0.2, 0.25*full):
                    return grads.text()
            else:
                late = 'took %.2f s to stop' % waited
                if not ends:
                    break
        self.fail('%s, which takes %.2f s, %s' % (command, full, late or 'was not cut short: '+grads.text()[-300:]))

    def test_pictures(self):
        region = ['set lon 0 200', 'set lat -60 60']
        for settings, command in ((['set gxout shaded'], 'd a'), (['set gxout shade2', 'set clevs -4 -2 0 2 4'], 'd a'),
                                  (['set gxout stream', 'set strmden 8', *region], 'd a;b'),
                                  (['set gxout contour', 'set clab masked', 'set cint 2', *region], 'd a')):
            grads = self.start('open large.ctl', 'set mpdraw off')
            setup = ['c', 'set timelab off']+settings
            for line in setup+[command, 'printim full.png x600 y450']+setup+[command]:
                grads.do(line)
            self.stops(command, setup, PARTIAL)
            grads.do('printim part.png x600 y450')
            self.assertNotEqual(pixels('part.png'), pixels('full.png'))
            # taken back, with the settings for one plot, and drawn again
            self.assertIn('Undid 1 step', grads.do('undo'))
            grads.do(command)
            grads.do('printim again.png x600 y450')
            self.assertEqual(pixels('again.png'), pixels('full.png'), command)

    def test_calculation(self):
        grads = self.start('open large.ctl', 'set mpdraw off', 'set timelab off', 'set ccolor 3', 'set clevs 0',
                           'set lon 0 40', 'set lat 0 40', 'd a', 'printim plain.png x600 y450')
        long = 'd '+'+'.join(['sin(a)*cos(b)']*40)
        setup = ['c', 'set timelab off', 'set lon 0 350', 'set lat -89 89', 'set ccolor 3', 'set clevs 0']
        for line in setup+[long]:
            grads.do(line)
        said = self.stops(long, setup)
        self.assertRegex(said, r'\n(\^C)?Interrupted\n')       # and no errors, or advice on them
        self.assertNotRegex(said, '(?i)error|usage')
        # as if it had not been given: the settings still hold
        for line in 'set lon 0 40', 'set lat 0 40', 'd a', 'printim held.png x600 y450':
            grads.do(line)
        self.assertEqual(pixels('held.png'), pixels('plain.png'))

    def test_numbers(self):
        grads = self.start('open large.ctl', 'set gxout print', 'd a')
        said = self.stops('d a')
        self.assertTrue(said.rstrip().endswith('Interrupted\nga->'), said[-300:])

    def test_files(self):
        grads = self.start('open large.ctl', 'set mpdraw off', 'set gxout grfill', 'd a', 'printim old.png x600 y450')
        before = pixels('old.png')
        said = self.stops('printim old.png x600 y450 white')
        self.assertIn('Interrupted: old.png was not made', said)
        self.assertEqual(pixels('old.png'), before)            # it is only written when the picture is done
        for line in 'c', 'set lon 0 150', 'd a':
            grads.do(line)
        for name in 'out.pdf', 'out.svg':
            grads.do('gxprint '+name)
            size = (ROOT/name).stat().st_size
            said = self.stops('gxprint '+name, ends=True)       # Cairo writes the file at the end, in one go
            self.assertIn('Interrupted: %s was not made' % name, said)
            self.assertFalse((ROOT/name).exists(), name)
            self.assertIn('Created', grads.do('gxprint '+name))
            self.assertAlmostEqual((ROOT/name).stat().st_size, size, delta=100)      # the time of day is in it

    def test_animation(self):
        grads = self.start('open many.ctl', 'set timelab off', 'd a', 'printim plain.png x600 y450', 'set t 3', 'd b',
                           'printim more.png x600 y450', 'c', 'set t 1 500', 'd a')
        self.stops('d a', ['c'], FRAMES)
        # the next picture has its contour labels
        for line in 'c', 'set timelab off', 'set t 1', 'd a', 'printim after.png x600 y450':
            grads.do(line)
        self.assertEqual(pixels('after.png'), pixels('plain.png'))
        # a script with double buffering leaves its last frame as the page, and one can draw on it
        grads.do('run buffered.gs')
        self.stops('run buffered.gs', ['c'], FRAMES)
        for line in 'printim one.png x600 y450', 'draw recf 1 1 3 3', 'printim two.png x600 y450', 'undo', \
                    'printim three.png x600 y450':
            grads.do(line)
        self.assertNotEqual(pixels('one.png'), pixels('two.png'))
        self.assertEqual(pixels('one.png'), pixels('three.png'))
        for line in 'c', 'set timelab off', 'set t 1', 'd a', 'set t 3', 'd b', 'printim after.png x600 y450':
            grads.do(line)
        self.assertEqual(pixels('after.png'), pixels('more.png'))

    def test_animation_script(self):
        """The one of the library, also while it waits between frames. Undo goes back to the picture before."""
        # without the time of day in the corner: the minute can change between the two pictures
        picture = ['reset', 'set timelab off', 'set t 7', 'set gxout shaded', 'd a']
        grads = self.start('open many.ctl', *picture, 'printim before.png x600 y450', 'animate 1 500')
        for options in '1 500', '1 3 -sec 5':
            if '-sec' in options:
                self.assertLess(grads.cut('animate '+options, 1.5) or 0, 1.5, options)
            else:
                self.stops('animate '+options, picture, FRAMES)
            self.assertIn(FRAMES, grads.text())
            self.assertIn('Undid 1 step', grads.do('undo'))
            grads.do('printim after.png x600 y450')
            self.assertEqual(pixels('after.png'), pixels('before.png'), options)
            self.assertIn('T = 7', grads.do('q dims'))

    def test_commands_of_picture(self):
        """q commands prints no list then, and gxprint makes no script."""
        # the list of a picture is kept, so each time another one is drawn
        picture = ['c', 'set timelab off', 'set gxout shaded', 'd a*2+b', 'set gxout contour', 'set cthick 9', 'd a']
        grads = self.start('open large.ctl', 'set mpdraw off', 'set lon 0 120', 'set lat -30 30', *picture, 'q commands')
        said = self.stops('q commands', picture)
        self.assertNotIn('open large.ctl', said)
        for line in [*picture, 'gxprint listed.gs']:
            grads.do(line)
        (ROOT/'listed.gs').unlink()
        self.stops('gxprint listed.gs', picture, says='Interrupted: listed.gs was not made')
        self.assertFalse((ROOT/'listed.gs').exists())
        self.assertIn('open large.ctl', grads.do('q commands'))

    def test_sections(self):
        """The pieces that long sections of NetCDF files are written and read in make a whole."""
        grads = self.start('open many.ctl', 'set t 1 500', 'define z=a')
        if 'Wrote' not in grads.do('sdfwrite z'):
            self.skipTest('this GrADS writes no NetCDF')
        names = ['grads.sdfwrite.nc']
        if 'classic format instead' not in grads.do('set sdfwrite -4d -nc4 -zip chunks.nc'):
            self.assertIn('Wrote', grads.do('sdfwrite z'))
            names.append('chunks.nc')
        for name in names:
            self.assertIn('is open as file 2', grads.do('sdfopen '+name))
            for section in (['set y 15', 'set x 1 40', 'set t 1 500'], ['set x 9', 'set y 1 30', 'set t 3 499'],
                            ['set x 7', 'set y 20', 'set t 1 500'], ['set x 1 40', 'set y 1 30', 'set t 321']):
                for line in section+['set gxout stat']:
                    grads.do(line)
                for what in 'abs(z.2(z=1)-a.1(z=1))', 'z.2(z=1)':
                    said = grads.do('d '+what)
                    self.assertIn('Undef count = 0', said, '%s %s' % (name, section))
                    lowest, highest = map(float, re.search(r'Min, Max = (\S+) (\S+)', said).groups())
                    if what[:3] == 'abs':
                        self.assertLess(highest, 1e-5, '%s %s' % (name, section))
                    else:
                        self.assertGreater(highest-lowest, 5, '%s %s' % (name, section))
            grads.do('set t 1')
            grads.do('close 2')

    def test_scripts(self):
        """One that waits for the user to type, and one that has drawn something: it says where that stands."""
        (ROOT/'asks.gs').write_text("say 'your turn'\npull x\nsay 'you said 'x\n")
        (ROOT/'draws.gs').write_text("'d a'\nwhile (1)\ny=f(1)\nendwhile\nfunction f(n)\n'q undef'\nreturn n\n")
        (ROOT/'draws').write_text('d a\nrun asks.gs\nd b\n')
        grads = self.start('open many.ctl', 'set timelab off')
        self.assertIsNotNone(grads.cut('run asks.gs', 0.5))
        self.assertRegex(grads.text(), r'your turn\n(\^C)?Interrupted\n')
        for command in 'run draws.gs', 'exec draws':
            waits = []
            for again in False, True:
                waits.append(grads.cut(command, 0.5))
                self.assertIsNotNone(waits[-1], grads.text())
                self.assertIn('Interrupted; undo takes back what was drawn, c clears it\nga-> ', grads.text())
                self.assertNotIn('rror', grads.text())         # no place in the script where it went wrong
                self.assertIn('Undid 1 step', grads.do('undo'))
            self.assertLess(min(waits), 0.3)

    def test_constant_shapefile(self):
        """There is nothing to write then, which used to end GrADS."""
        grads = self.start('open many.ctl', 'set gxout shp', 'set shp -ln shape')
        grads.do('d const(a,3)')
        grads.do('set shp -poly shape')
        grads.do('d const(a,3)')
        # and shading is drawn again, not kept for the file
        for line in 'set gxout shade2', 'c', 'set timelab off', 'd a', 'printim shade.png x600 y450', 'c', \
                    'set timelab off', 'printim empty.png x600 y450':
            grads.do(line)
        self.assertGreater(len(pixels('shade.png')), 3*len(pixels('empty.png')))


unittest.main(argv=['check.py'], verbosity=0)
PY
python3 "$test_root/check.py" "$launcher" "$build_root" "$test_root"
printf 'Ctrl-C checks passed: pictures, undo, calculations, numbers, printed files, animations, lists of commands, scripts, NetCDF sections, shapefiles\n'
