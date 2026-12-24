#!/usr/bin/env bash
# The commands behind a picture: q commands, gxprint name.gs, and animate.gs.
# Added in 2026. GPLv2; see COPYING.
#
# The list has to be the shortest that draws the picture on the screen: what
# was drawn before the last clear or undone, settings that something else
# replaced or that make no difference, files and variables not used, all go. A
# helper script stays one command; other scripts are given by what they ran.
# Finding it must not do anything over again that a script did besides
# drawing, nor calculate again what the picture took. The script that gxprint
# writes has to draw the same pixels in another GrADS, and animate has to
# repeat all of the picture for each time, as does the script that it writes.
# Undo brings back the picture from before an animation.
set -euo pipefail
repo_root="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_root="${OPENGRADS_BUILD_ROOT:-$repo_root/build}"
launcher="${OPENGRADS_LAUNCHER:-$repo_root/opengrads}"
if ! find "$build_root/src/.libs" -maxdepth 1 \( -name 'libgxpCairo.so' -o -name 'libgxpCairo.dylib' \) \
    -print -quit 2> /dev/null | grep -q .; then
  printf 'SKIP: the checks of pictures need the Cairo printing plug-in\n'
  exit 0
fi
if ! command -v python3 > /dev/null 2>&1; then
  printf 'SKIP: the checks of pictures need python3\n'
  exit 0
fi
test_root="$(mktemp -d /tmp/opengrads-picture-commands.XXXXXX)"
trap 'rm -rf -- "$test_root"' EXIT
cat > "$test_root/check.py" <<'PY'
import math
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import unittest

LAUNCHER, BUILD = sys.argv[1:3]
ROOT = Path(sys.argv[3])
sys.path.insert(0, sys.argv[4])
from vector_export import png_pixels

NX, NY, NZ, NT = 20, 10, 3, 5
SAME = 'These draw the same picture, and it takes all of them.'


def write(name, scale):
    values = []
    for t in range(NT):
        for variable in 0, 1:
            for z in range(NZ):
                for y in range(NY):
                    for x in range(NX):
                        values.append(scale*(math.sin((x+t*2)/3.0)*8+y+z if variable == 0 else (x-9.5)*(y-4.5)/4+t))
    (ROOT/(name+'.dat')).write_bytes(struct.pack('<%df' % len(values), *values))
    (ROOT/(name+'.ctl')).write_text(
        'dset ^%s.dat\noptions little_endian\nundef -9.99e8\nxdef 20 linear 100 1\nydef 10 linear 10 1\n'
        'zdef 3 levels 1000 850 700\ntdef 5 linear 00z01jan2020 1hr\nvars 2\na 3 99 a\nb 3 99 b\nendvars\n' % name)


def stations(name):
    """Two of them, with values at three levels for each time."""
    data, starts = b'', []
    for t in range(NT):
        starts.append(len(data))
        for n, station in enumerate((b'aa', b'bb')):
            data += struct.pack('<8sfffii', station.ljust(8), 20+n, 110+n, 0.0, 3, 0)
            for k, level in enumerate((1000, 850, 500)):
                data += struct.pack('<ff', level, 8*n+t+k*(t+1))
        data += struct.pack('<8sfffii', b'end     ', 0, 0, 0, 0, 0)
    (ROOT/(name+'.dat')).write_bytes(data)
    (ROOT/(name+'.map')).write_bytes(b'GrADS_stnmapV002'+struct.pack('>%di' % (2+2*NT), NT, 6, *starts, *[2]*NT))
    (ROOT/(name+'.ctl')).write_text(
        'dset ^%s.dat\ndtype station\nstnmap ^%s.map\noptions little_endian\nundef -999\n'
        'tdef 5 linear 00z01jan2020 1hr\nvars 1\nv 3 99 v\nendvars\n' % (name, name))


write('grid', 1.0)
write('other', 3.0)
stations('stations')
(ROOT/'note.gs').write_text("'set string 2 c 6'\n'draw string 5.5 4 a note'\n")
(ROOT/'both.gs').write_text("function main(args)\n'set gxout shaded'\n'd a'\n'cbarn'\n'run note.gs'\nsay 'done'\n")
(ROOT/'acts.gs').write_text("'d a'\n'!echo again >> log.txt'\n'printim acts.png'\nrc = write('acts.txt',b)\n'draw title acts'\n")
(ROOT/'tmp').mkdir()


def grads(*commands, threads=None):
    """Type the commands at the prompt; what each of them printed."""
    env = dict(os.environ, OPENGRADS_BUILD_ROOT=BUILD, OPENGRADS_COLOR='0', OPENGRADS_UPDATE_CHECK='0',
               OPENGRADS_HISTORY='0', TMPDIR=str(ROOT/'tmp'))
    if threads:
        env['GA_NUM_THREADS'] = str(threads)
    run = subprocess.run([LAUNCHER, '-blu', '-d', 'gxdummy', '-h', 'Cairo'],
                         input=('\n'.join(commands)+'\nquit\n').encode(), cwd=str(ROOT), env=env, timeout=120,
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    text = run.stdout.decode('latin1')
    if run.returncode:
        raise AssertionError('GrADS ended with %d:\n%s' % (run.returncode, text))
    parts = re.findall(r'<IPC>(.*?)\n<RC>', text, re.S)
    return [part.split('\n', 1)[1] if '\n' in part else '' for part in parts[1:len(commands)+1]]


def listed(*commands):
    """The commands behind the picture that these draw, and the remark on them."""
    lines = grads(*commands, 'q commands')[len(commands)].strip().splitlines()
    return [line for line in lines if line[:1] != '*'], ' '.join(line[2:] for line in lines if line[:1] == '*')


def pixels(name):
    return (ROOT/name).read_bytes()


class Commands(unittest.TestCase):
    maxDiff = None

    def gives(self, commands, expected, remark=SAME):
        got, said = listed(*commands)
        self.assertEqual(got, expected)
        self.assertEqual(said, remark)

    def test_shortest(self):
        self.gives(['open grid.ctl', 'set z 2', 'set gxout grfill', 'd b', 'draw title old', 'c', 'set z 1', 'set t 2',
                    'set t 3', 'set ccolor 3', 'set gxout shaded', 'd a', 'set gxout contour', 'set cthick 9', 'q dims',
                    'd b', 'draw title both', 'set lon 105 110'],
                   ['open grid.ctl', 'set t 3', 'set gxout shaded', 'd a', 'set gxout contour', 'set cthick 9', 'd b',
                    'draw title both'])

    def test_settings(self):
        # one time only, until a clear, until a reset, and for good
        self.gives(['open grid.ctl', 'set grads off', 'set clevs 0 5', 'set xlint 5', 'd a', 'c', 'set rgb 40 200 80 20',
                    'set line 40 1 6', 'd a', 'draw line 1 1 5 5', 'reset', 'set line 40', 'set mpdraw off',
                    'set clevs 1 3', 'd a', 'draw line 1 1 5 6'],
                   ['open grid.ctl', 'set rgb 40 200 80 20', 'set line 40', 'set mpdraw off', 'set clevs 1 3', 'd a',
                    'draw line 1 1 5 6'])
        # what a number stands for: a width, a colour within a pattern
        self.gives(['open grid.ctl', 'd a', 'set lwid 13 4', 'set lwid 14 9', 'set line 5 1 14', 'draw line 1 1 5 5'],
                   ['open grid.ctl', 'd a', 'set lwid 14 9', 'set line 5 1 14', 'draw line 1 1 5 5'])
        self.gives(['open grid.ctl', 'd a', 'set rgb 41 9 9 9', 'set rgb 42 0 0 200', 'set tile 1 3 8 8 2 42',
                    'set rgb 50 tile 1', 'set line 50', 'draw recf 1 1 3 3'],
                   ['open grid.ctl', 'd a', 'set rgb 42 0 0 200', 'set tile 1 3 8 8 2 42', 'set rgb 50 tile 1',
                    'set line 50', 'draw recf 1 1 3 3'])

    def test_undo_and_clear_canvas(self):
        self.gives(['open grid.ctl', 'd a', 'set gxout shaded', 'd b', 'undo', 'draw title a', 'draw title b', 'undo 1'],
                   ['open grid.ctl', 'd a', 'draw title a'])
        self.gives(['open grid.ctl', 'set ccolor 2', 'd a', 'cc', 'd b'], ['open grid.ctl', 'set ccolor 2', 'd b'])
        self.gives(['open grid.ctl', 'set ccolor 2', 'd a', 'c', 'd b', 'undo 2'],
                   ['open grid.ctl', 'set ccolor 2', 'd a'])
        # a clear that was undone did not happen: the next plot goes on top
        self.gives(['open grid.ctl', 'set gxout shaded', 'd a', 'c', 'undo', 'set gxout contour', 'd b'],
                   ['open grid.ctl', 'set gxout shaded', 'd a', 'set gxout contour', 'd b'])

    def test_files_and_definitions(self):
        self.gives(['open grid.ctl', 'open other.ctl', 'set dfile 2', 'd a'], ['open other.ctl', 'd a'])
        self.gives(['open grid.ctl', 'open other.ctl', 'open grid.ctl', 'set dfile 2', 'd a'], ['open other.ctl', 'd a'])
        self.gives(['open grid.ctl', 'open grid.ctl', 'open other.ctl', 'set dfile 3', 'd a'], ['open other.ctl', 'd a'])
        self.gives(['open grid.ctl', 'open other.ctl', 'd a.2-a.1'], ['open grid.ctl', 'open other.ctl', 'd a.2-a.1'])
        self.gives(['open grid.ctl', 'set t 4', 'late=a', 'unused=b', 'set t 1', 'define twice=late*2', 'late=b', 'set t 2',
                    'd twice'],
                   ['open grid.ctl', 'set t 4', 'late=a', 'define twice=late*2', 'd twice'])
        # names that are commands as well
        self.gives(['open grid.ctl', 'd b', 'x = a*2', 'c = a*3', 'd c', 'd x'],
                   ['open grid.ctl', 'd b', 'x = a*2', 'c = a*3', 'd c', 'd x'])
        # a variable that hides one of the file, until it is released
        self.gives(['open grid.ctl', 'define a=b*10', 'set gxout shaded', 'd a', 'undefine a', 'set gxout contour', 'd a'],
                   ['open grid.ctl', 'define a=b*10', 'set gxout shaded', 'd a', 'undefine a', 'set gxout contour', 'd a'])
        self.gives(['open grid.ctl', 'define a=b*10', 'd a', 'undefine a'], ['open grid.ctl', 'define a=b*10', 'd a'])
        # and a collection, which adds up until it is freed
        place = ['set lat 20', 'set lon 110', 'set lev 1000 500', 'set t 1']
        self.gives(['open stations.ctl', *place, 'collect 1 v(stid=aa)', 'set t 2', 'collect 1 v(stid=aa)', 'set x 1 2',
                    'd coll2gr(1)', *place, 'collect 1 free', 'collect 1 v(stid=bb)', 'set t 3', 'collect 1 v(stid=bb)',
                    'set x 1 2', 'set gxout shaded', 'd coll2gr(1)'],
                   ['open stations.ctl', *place[:3], 'collect 1 v(stid=aa)', 'set t 2', 'collect 1 v(stid=aa)', 'set x 1 2',
                    'd coll2gr(1)', 'set lon 110', 'set t 1', 'collect 1 free', 'collect 1 v(stid=bb)', 'set t 3',
                    'collect 1 v(stid=bb)', 'set x 1 2', 'set gxout shaded', 'd coll2gr(1)'])

    def test_scripts(self):
        self.gives(['open grid.ctl', 'both'],
                   ['open grid.ctl', 'set gxout shaded', 'd a', 'cbarn', 'run note.gs'])
        self.gives(['open grid.ctl', 'd a', 'note'], ['open grid.ctl', 'd a', 'note'])

    def test_nothing_happens_twice(self):
        got, said = listed('open grid.ctl', 'acts')
        self.assertEqual(got, ['open grid.ctl', 'd a', 'draw title acts'])
        self.assertEqual((ROOT/'log.txt').read_text(), 'again\n')
        self.assertEqual(list((ROOT/'tmp').iterdir()), [])

    def test_background(self):
        # it shows from the next clear on, so that has to stay
        self.gives(['open grid.ctl', 'set display color white', 'c', 'd a'],
                   ['open grid.ctl', 'set display color white', 'c', 'd a'])

    def test_what_came_before(self):
        # a title drawn first goes where the last plot was; output as numbers makes the next plot an overlay
        self.gives(['open grid.ctl', 'set parea 2 6 2 6', 'd a', 'c', 'draw title first', 'set parea off', 'd a'],
                   ['open grid.ctl', 'set parea 2 6 2 6', 'd a', 'c', 'draw title first', 'set parea off', 'd a'])
        got, said = listed('open grid.ctl', 'set gxout stat', 'd a', 'set gxout contour', 'd a')
        self.assertIn(said, (SAME, 'These draw the same picture, but for the GrADS label in the corner.'))
        # and so does a file, which uses up what was set for one plot. Half of the number 20 is zeros,
        # as after that; half of -10 to 0 is, too.
        for range_ in '-10 20', '-10 0', '-10.1 20.3':
            self.gives(['open grid.ctl', 'set rbrange '+range_, 'set gxout fwrite', 'set fwrite out.dat', 'd a',
                        'disable fwrite', 'set gxout contour', 'd b'],
                       ['open grid.ctl', 'set gxout stat', 'd a', 'set gxout contour', 'd b'])
            self.gives(['open grid.ctl', 'set rbrange '+range_, 'd b'], ['open grid.ctl', 'set rbrange '+range_, 'd b'])

    def test_what_drew_nothing(self):
        # an animation that fails has cleared the page all the same, but not the settings
        self.gives(['open grid.ctl', 'd a', 'set antialias off', 'set ylab %.2f', 'set t 2 4', 'd nosuch', 'set t 2', 'd b'],
                   ['open grid.ctl', 'set ylab %.2f', 'set t 2', 'd b'])
        # a map that is off still says where the plot is, and the title goes there
        self.gives(['open grid.ctl', 'set mpdraw off', 'draw map', 'draw title off'],
                   ['open grid.ctl', 'set mpdraw off', 'draw map', 'draw title off'])
        # without double buffering, swap is a clear that leaves the page as it is. It moves the label
        self.gives(['open grid.ctl', 'd a', 'clear', 'swap', 'draw ylab y'], ['open grid.ctl', 'd a', 'c', 'draw ylab y'])
        self.gives(['open grid.ctl', 'd a', 'swap', 'draw ylab y'], ['open grid.ctl', 'd a', 'swap', 'draw ylab y'])

    def test_time_to_try(self):
        commands = ['open grid.ctl', 'set ccolor 3', 'set gxout shaded', 'd a']
        out = grads(*commands, 'q commands quick', 'q commands 0.00001', 'q commands', 'q commands -1')[4:]
        for text, remark in zip(out, ('Not tried out: some', 'takes too long', None, None)):
            if remark:
                self.assertEqual(text.strip().splitlines()[:4], commands)
                self.assertIn(remark, ' '.join(text.split()))
        self.assertEqual(out[2].strip().splitlines()[:3], ['open grid.ctl', 'set gxout shaded', 'd a'])
        self.assertIn('expected nothing, quick, or a number of seconds', out[3])
        self.assertEqual(list((ROOT/'tmp').iterdir()), [])

    def test_calculates_once(self):
        # with what the picture took at hand, trying each of the commands takes less than drawing it did
        nx, ny = 700, 500
        (ROOT/'wide.dat').write_bytes(struct.pack('<%df' % (nx*ny), *((n % 997)*0.01+n//nx for n in range(nx*ny))))
        (ROOT/'wide.ctl').write_text('dset ^wide.dat\noptions little_endian\nundef -9.99e8\nxdef 700 linear 0 0.1\n'
                                     'ydef 500 linear 0 0.1\nzdef 1 levels 1000\ntdef 1 linear 00z01jan2020 1hr\n'
                                     'vars 1\na 0 99 a\nendvars\n')
        clock = '!%s -c "import time; print(\'clock\', time.time())"' % sys.executable
        commands = ['open wide.ctl', 'set mpdraw off', 'set grads off', 'set lon 1 60', 'set lat 1 40', 'set gxout shaded',
                    'set clevs 100 200 300', 'd '+'+'.join(['sin(a)*cos(a+1)*100']*60), 'draw title slow']
        out = grads(*commands[:7], clock, *commands[7:], clock, 'q commands', clock, threads=1)
        times = [float(match) for match in re.findall(r'clock (\S+)', '\n'.join(out))]
        self.assertEqual(len(times), 3)
        self.assertIn(SAME, ' '.join(out[-2].replace('*', ' ').split()))
        self.assertLess(times[2]-times[1], times[1]-times[0]+0.5)

    def test_no_picture(self):
        self.assertIn('There is no picture', grads('open grid.ctl', 'd a', 'c', 'q commands')[3])

    def test_script_draws_the_same(self):
        commands = ['open grid.ctl', 'set timelab off', 'both', 'set gxout vector', 'd a;b', "draw title it's",
                    'draw string 2 1 "both" kinds, it\'s', 'draw xlab "quoted"']
        out = grads(*commands, 'gxprint fig.gs', 'printim one.png x600 y450 white', 'gxprint fig.gs')
        self.assertIn('Created GS file fig.gs', out[-3])
        self.assertIn('Created GS file fig.gs', out[-1])                 # its own it may replace
        grads('open other.ctl', 'set z 2', 'd b', 'run fig.gs', 'printim two.png x600 y450 white')
        self.assertEqual(pixels('one.png'), pixels('two.png'))
        self.assertEqual((ROOT/'fig.gs').read_text().splitlines()[2:4], ["'reinit'", "'open grid.ctl'"])

    def test_keeps_scripts_of_others(self):
        before = (ROOT/'note.gs').read_text()
        self.assertIn('gxprint did not write it', grads('open grid.ctl', 'd a', 'gxprint note.gs')[2])
        self.assertEqual((ROOT/'note.gs').read_text(), before)


class Frames(unittest.TestCase):
    def colours(self, name):
        width, height, pixel = png_pixels(ROOT/name)
        return len({tuple(pixel(x, y)) for x in range(0, width, 7) for y in range(0, height, 7)})

    def test_print_after_swap(self):
        # the page that is being drawn is still empty then; print the one on the screen
        grads('open grid.ctl', 'set gxout shaded', 'set dbuff on', 'd a', 'swap', 'printim swap.png x300 y225',
              'set dbuff off', 'set t 1 5', 'd a', 'printim loop.png x300 y225')
        self.assertGreater(self.colours('swap.png'), 4)
        self.assertGreater(self.colours('loop.png'), 4)

    def test_animate(self):
        out = grads('open grid.ctl', 'set t 2', 'set gxout shaded', 'd a', 'q shades', 'cbarn', 'set gxout contour', 'd b',
                    'animate -png all', 'q dims', 'q commands', 'q shades', 'animate 1 last 2 -png some', 'q commands',
                    'animate z 1 2 -free', 'q commands', 'c', 'set t 1 5', 'd a', 'animate')
        self.assertEqual(sorted(path.name for path in ROOT.glob('all*.png')), ['all%03d.png' % n for n in range(1, 6)])
        self.assertEqual(sorted(path.name for path in ROOT.glob('some*.png')), ['some%03d.png' % n for n in range(1, 4)])
        self.assertEqual(len({pixels('all%03d.png' % n) for n in range(1, 6)}), 5)
        self.assertEqual(pixels('all003.png'), pixels('some002.png'))
        self.assertIn('T = 5', out[9])                                    # the last one stays
        self.assertEqual(out[11].split(), out[4].split())                 # with the levels of the picture before
        for text in out[10], out[13]:
            lines = [line for line in text.strip().splitlines() if line[:1] != '*']
            self.assertEqual([line for line in lines if line[:2] == 'd '], ['d a', 'd b'])
            self.assertIn('cbarn', lines)
            self.assertIn('set t 5', lines)
            self.assertEqual([line for line in lines if line.startswith('draw string')],
                             ['draw string 10.9 0.0801 04Z01JAN2020'])
        self.assertIn('set z 2', out[15])
        self.assertIn('Lev = 850', out[15])
        self.assertIn('covers a range', out[19])
        # what is no option, or lacks its value, is told instead of handed to sleep
        for options in '-sec', '-sec fast', '-sec -1', '-sec 1;echo', '-png', '-png -free', '-slow', '-gs', '-gs -free':
            self.assertIn('Usage: animate', grads('open grid.ctl', 'd a', 'animate '+options)[2], options)

    def test_undo_an_animation(self):
        before = ['open grid.ctl', 'set t 2', 'set gxout shaded', 'set clevs 0 5 10', 'd a', 'cbarn', 'set gxout contour',
                  'set clevs 3 6', 'd b', 'draw title before', 'printim before.png x300 y225', 'q commands', 'q dims']
        (ROOT/'frames.gs').write_text("'set dbuff on'\nt = 1\nwhile (t <= 5)\n'set t 't\n'set gxout grfill'\n'd a'\n"
                                      "'swap'\nt = t + 1\nendwhile\n'set dbuff off'\n'set t 4'\n'd b'\n")
        for animation in ('animate',), ('animate z 1 3 -free',), ('frames',), ('set t 1 5', 'set gxout grfill', 'd a'):
            out = grads(*before, *animation, 'printim moved.png x300 y225', 'undo', 'printim after.png x300 y225',
                        'q commands', 'q dims')
            self.assertIn('Undid 1 step', out[-4], animation)
            self.assertNotEqual(pixels('moved.png'), pixels('before.png'), animation)
            self.assertEqual(pixels('after.png'), pixels('before.png'), animation)
            self.assertEqual(out[-2], out[len(before)-2], animation)
            if len(animation) == 1:                              # what was set by hand stays
                self.assertEqual(out[-1], out[len(before)-1], animation)

    def test_animation_as_a_script(self):
        picture = ['open grid.ctl', 'set t 2', 'set gxout shaded', 'd a', 'cbarn', 'set gxout contour', 'set ccolor 2',
                   'd b', 'draw title it\'s "both"', 'printim here.png x300 y225']
        out = grads(*picture, 'animate -gs movie -png made', 'printim still.png x300 y225', 'animate -png shown',
                    'q commands', 'animate -gs note')
        self.assertIn('Created GS file movie.gs', out[10])
        self.assertEqual(pixels('here.png'), pixels('still.png'))        # writing it draws nothing
        self.assertIn('animate -png shown -gs name', out[13])
        self.assertIn('animate did not write it', out[14])
        self.assertIn('draw string 5.5 4 a note', (ROOT/'note.gs').read_text())
        self.assertIn('while (t <= 5)', (ROOT/'movie.gs').read_text())
        self.assertNotIn('rror', ''.join(grads('open other.ctl', 'run movie.gs')))
        for n in range(1, 6):
            self.assertEqual(pixels('made%03d.png' % n), pixels('shown%03d.png' % n))
        # one more time: this file it may replace. Every other level, where the time stays
        out = grads(*picture, 'animate z 1 3 2 -gs movie.gs', 'run movie.gs', 'q dims')
        self.assertIn('Created GS file movie.gs', out[10])
        self.assertIn('Lev = 700', out[12])
        self.assertIn('T = 2', out[12])


class Traces(unittest.TestCase):
    def test_undo_counts_what_shows(self):
        out = grads('open grid.ctl', 'd a', 'set rgb 20 1 2 3', 'set gxout stat', 'd a', 'q undo', 'undo', 'q commands')
        self.assertIn('1 step can be undone', out[5])
        self.assertIn('There is no picture', out[7])

    def test_failed_display_leaves_nothing(self):
        one = ['open grid.ctl', 'set timelab off']
        two = ['set lat 15', 'd a', 'printim %s.png x600 y450 white']
        grads(*one, *(line.replace('%s', 'plain') for line in two))
        grads(*one, 'd nosuch', *(line.replace('%s', 'after') for line in two))
        self.assertEqual(pixels('plain.png'), pixels('after.png'))

    def test_reset_keeps_the_plugins(self):
        self.assertIn('GX Print   "Cairo"', grads('reset', 'q gxconfig')[1])


unittest.main(argv=['check.py'], verbosity=0)
PY
python3 "$test_root/check.py" "$launcher" "$build_root" "$test_root" "$repo_root/pytests"
printf 'Picture command checks passed: shortest lists, scripts, undo, clear, files, trials without side effects or repeated calculations, gxprint name.gs, animate, its script, undo of animations\n'
