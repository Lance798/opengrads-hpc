#!/usr/bin/env bash
# Details of plots, printing, and messages, added in 2026. GPLv2; see COPYING.
#
# Each of these crashed, drew nothing, drew outside of the frame, or was
# ignored: long titles, bars along the vertical, scatter plots with a range,
# a page border below one inch, a file name without an extension, and long
# messages in color.
set -euo pipefail
repo_root="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_root="${OPENGRADS_BUILD_ROOT:-$repo_root/build}"
launcher="${OPENGRADS_LAUNCHER:-$repo_root/opengrads}"
if ! find "$build_root/src/.libs" -maxdepth 1 \( -name 'libgxpCairo.so' -o -name 'libgxpCairo.dylib' \) \
    -print -quit 2> /dev/null | grep -q .; then
  printf 'SKIP: the plot checks need the Cairo printing plug-in\n'
  exit 0
fi
test_root="$(mktemp -d /tmp/opengrads-plot-details.XXXXXX)"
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
from vector_export import pdf_content, png_pixels

NX, NY, NZ = 20, 10, 6
values = []
for variable in 0, 1:
    for z in range(NZ):
        for y in range(NY):
            for x in range(NX):
                values.append(float(x-9.5 if variable == 0 else (y-4.5)*2)+z*0.1)
(ROOT/'grid.dat').write_bytes(struct.pack('<%df' % len(values), *values))
TITLE = 'a title of three hundred letters '+'t'*260+' its end'
(ROOT/'grid.ctl').write_text('dset ^grid.dat\noptions little_endian\nundef -9.99e8\ntitle '+TITLE+'\n'
                             'xdef 20 linear 0 1\nydef 10 linear 0 1\nzdef 6 levels 1000 850 700 500 300 200\n'
                             'tdef 1 linear 00z01jan2020 1hr\nvars 2\na 6 99 a\nb 6 99 b\nendvars\n')


def grads(commands, color='0', printing='Cairo'):
    env = dict(os.environ, OPENGRADS_BUILD_ROOT=BUILD, OPENGRADS_COLOR=color, OPENGRADS_UPDATE_CHECK='0',
               OPENGRADS_HISTORY='0')
    run = subprocess.run([LAUNCHER, '-bl', '-d', 'gxdummy', '-h', printing], input=(commands+'\nquit\n').encode(),
                         cwd=str(ROOT), env=env, timeout=60, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    text = run.stdout.decode('latin1')
    if run.returncode:
        raise AssertionError('GrADS ended with %d:\n%s' % (run.returncode, text))
    return text


class Plots(unittest.TestCase):
    def picture(self, name, commands):
        """A picture at 100 pixels an inch, and the frame of the plot in pixels."""
        text = grads('open grid.ctl\nset grads off\nset grid off\nset mpdraw off\n'+commands
                     + '\nq gxinfo\nprintim %s.png x1100 y850 white' % name)
        limits = [float(value) for axis in 'XY'
                  for value in re.search(r'^%s Limits = (\S+) to (\S+)' % axis, text, re.M).groups()]
        self.assertEqual(png_pixels(ROOT/(name+'.png'))[:2], (1100, 850))
        pixel = png_pixels(ROOT/(name+'.png'))[2]
        left, right = (int(round(value*100)) for value in limits[:2])
        top, bottom = (int(round(850-value*100)) for value in reversed(limits[2:]))
        return pixel, (left, right, top, bottom)

    def test_font_without_a_file(self):
        """Fonts 4 and 6 to 9 have no file of their own: said once, and the text is drawn all the same."""
        text = ['set strsiz 0.4', 'set font %d', 'draw string 1 5 Some `%dtext`0 here', 'gxprint %s.png x400 y300 white']
        there = grads('\n'.join(text) % (0, 0, 'there'))
        without = grads('\n'.join(text) % (4, 6, 'without'))
        self.assertNotIn('rror', there)
        self.assertEqual(without.count('Error opening stroke character data set'), 2, without)
        self.assertIn('Text in font 4 is drawn in font 0', without)
        self.assertIn('Text in font 6 is drawn in font 0', without)
        self.assertEqual((ROOT/'there.png').read_bytes(), (ROOT/'without.png').read_bytes())
        # one that the user made, in this directory
        (ROOT/'font7.dat').write_bytes((Path(sys.argv[4]).parent/'cola'/'data'/'font5.dat').read_bytes())
        self.assertNotIn('rror', grads('\n'.join(text) % (5, 0, 'five')) + grads('\n'.join(text) % (7, 0, 'seven')))
        self.assertEqual((ROOT/'five.png').read_bytes(), (ROOT/'seven.png').read_bytes())
        self.assertNotEqual((ROOT/'five.png').read_bytes(), (ROOT/'there.png').read_bytes())

    def test_long_titles(self):
        words = 'word '*70
        text = grads('open grid.ctl\nd a\ndraw title '+words+'\ndraw xlab '+words+'\ndraw ylab '+words
                     + '\ndraw string 1 1 '+words+'\ndraw title one\\'+words+'\ngxprint long.png\nq undef')
        self.assertIn('Output undef value', text)
        self.assertTrue((ROOT/'long.png').exists())

    def test_bars_of_a_profile(self):
        """gxout bar with the levels varying drew the frame only."""
        def red(kind):
            pixel, (left, right, top, bottom) = self.picture(
                'profile_'+kind, 'set x 3\nset y 3\nset z 1 6\nset gxout '+kind+'\nset ccolor 2\nd a*a+1')
            return sum(pixel(x, y)[0] > 200 and pixel(x, y)[1] < 120
                       for y in range(top, bottom+1) for x in range(left, right+1))
        self.assertGreater(red('bar'), 2000)

    def test_error_bars(self):
        """The axis has room for both ends. The range was that of the first value, and the bars were cut off."""
        for ends in 'a;a+30', 'a+30;a':
            pixel, (left, right, top, bottom) = self.picture('errors', 'set gxout errbar\nset y 3\nset ccolor 2\nset cthick 6\nd '+ends)
            rows = [y for y in range(top, bottom+1) for x in range(left+3, right-2)
                    if pixel(x, y)[0] > 200 and pixel(x, y)[1] < 120]
            self.assertGreater(len(rows), 1000)
            self.assertGreater(min(rows), top+3, ends)
            self.assertLess(max(rows), bottom-3, ends)

    def test_corners_of_the_frame(self):
        """What crosses a corner of a frame that does not lie on grid points: colors were in the wrong place there,
        or the corner was left white, and lines were missing."""
        low, high = 2.4, 4.3
        setup = 'set mproj off\nset lon %g %g\nset lat %g %g\nset z 1\nset grid off\n' % (low, high, low, high)
        levels = [-8.7+0.5*n for n in range(7)]
        palette = {2: (250, 60, 60), 3: (0, 220, 0), 4: (30, 60, 255), 5: (0, 200, 200), 6: (240, 0, 130), 7: (230, 220, 50),
                   8: (240, 130, 40), 9: (160, 0, 200)}
        for kind in 'shaded', 'shade1', 'shade2', 'shade2b':
            pixel, (left, right, top, bottom) = self.picture('corners_'+kind, setup+'set gxout %s\nset clevs %s\nset ccols %s\nd a+b/2' % (
                kind, ' '.join('%g' % level for level in levels), ' '.join(map(str, range(2, 10)))))
            looked = 0
            for row in range(top+3, bottom-2, 3):
                for column in range(left+3, right-2, 3):
                    x = low+(high-low)*(column+0.5-left)/(right-left)
                    y = high-(high-low)*(row+0.5-top)/(bottom-top)
                    value = x+y-14                      # that is what a+b/2 is there
                    if min(abs(value-level) for level in levels) < 0.03:
                        continue
                    want = palette[2+sum(value > level for level in levels)]
                    self.assertEqual(tuple(pixel(column, row)[:3]), want, (kind, x, y))
                    looked += 1
            self.assertGreater(looked, 20000)
        for level in -8.9, -5.7:                        # across the lower left and the upper right corner
            pixel, (left, right, top, bottom) = self.picture(
                'corner_line', setup+'set gxout contour\nset clevs %g\nset clab off\nset ccolor 2\nset cthick 6\nd a+b/2' % level)
            red = sum(pixel(x, y)[0] > 200 and pixel(x, y)[1] < 120 for y in range(top, bottom+1) for x in range(left, right+1))
            self.assertGreater(red, 100)

    def test_logarithmic_axes(self):
        """Labels at the powers of ten. They were at even steps, all in the last one, and a line to a zero left the frame."""
        def rows(pixel, box, wanted):
            left, right, top, bottom = box
            lines = [y for y in range(top-2, bottom+3) if sum(wanted(pixel(x, y)) for x in range(left+5, right-5)) > 0.8*(right-left)]
            return [y for y in lines if y-1 not in lines]
        def red(point):
            return point[0] > 200 and point[1] < 120 and point[2] < 120
        def blue(point):
            return point[2] > point[0]+40                       # also when it lies between two rows
        line = 'if(lon>5.5,pow(10,lon/4-3),%s)'                     # 0.05 to 56
        for low in '0', '-3':
            # with a range, and without one, which is found from what is positive
            for setting, count in ('set vrange 1e-3 1e2', 6), ('', 5):
                pixel, box = self.picture('log', 'set y 3\nset grid on 1 4\nset frame off\nset log1d logv\n%s\nset ccolor 2\nset cmark 0\nd %s'
                                          % (setting, line % low))
                left, right, top, bottom = box
                places = rows(pixel, box, blue)
                self.assertEqual(len(places), count, (low, setting, places))
                for one, next_ in zip(places, places[1:]):
                    self.assertAlmostEqual(next_-one, (places[-1]-places[0])/(count-1), delta=1.5)
                outside = [(x, y) for y in range(850) for x in range(1100)
                           if red(pixel(x, y)) and not (left-3 <= x <= right+3 and top-3 <= y <= bottom+3)]
                self.assertEqual(outside, [], (low, setting))
        # a small range is not lost between two powers of ten: 4.1 to 12, and 9.2 to 14.2 in even steps
        for low, high in (4.1, 12), (9.2, 14.2), (0.03, 0.2), (700, 1300):
            for swap in 'off', 'on':
                pixel, box = self.picture('narrow', 'set y 3\nset grid off\nset frame off\nset xyrev %s\nset log1d logv\nset ccolor 2\nset cmark 0\nd %g+%g*lon'
                                          % (swap, low, (high-low)/20))
                left, right, top, bottom = box
                at = [(x, y)[swap == 'off'] for y in range(top-4, bottom+5) for x in range(left-4, right+5) if red(pixel(x, y))]
                size = bottom-top if swap == 'off' else right-left
                self.assertGreater(max(at)-min(at), 0.55*size, (low, high, swap))
        text = grads('open grid.ctl\nset y 3\nset log1d logv\nd %s\nset log1d loglog\nset lon 1 19\nd lon\nset log1d logv\nd -lon' % (line % '0'))
        self.assertEqual(text.count('Linear scaling used'), 1)      # nothing to take the logarithm of

    def test_scatter_with_a_range(self):
        """Points beyond the range that was asked for are not in the plot."""
        pixel, (left, right, top, bottom) = self.picture(
            'scatter', 'set gxout scatter\nset ccolor 2\nset cmark 3\nset vrange -4 4\nset vrange2 -4 4\nd a;b')
        margin = 8                                     # half a mark
        outside = inside = 0
        for y in range(0, 850):
            for x in range(0, 1100):
                red, green, blue = pixel(x, y)[:3]
                if red > 200 and green < 120 and blue < 120:
                    if left-margin <= x <= right+margin and top-margin <= y <= bottom+margin:
                        inside += 1
                    else:
                        outside += 1
        self.assertGreater(inside, 100)
        self.assertEqual(outside, 0)

    def test_border_of_a_page(self):
        """gxprint -e below one inch."""
        for border in 0.2, 0.5, 1.0:
            grads('set line 1 1 6\ndraw line 0 0 0 8.5\ngxprint border.pdf -e %g' % border)
            content = pdf_content(ROOT/'border.pdf').decode('latin1')
            heights = [float(y) for y in re.findall(r'-?[\d.]+ (-?[\d.]+) [ml] ', content)]
            self.assertAlmostEqual(min(heights), 72*border, delta=1, msg='border %g' % border)
            self.assertAlmostEqual(max(heights), 72*(8.5-border), delta=1, msg='border %g' % border)

    def test_names_of_printed_files(self):
        (ROOT/'deep.er').mkdir()
        """The extension is looked for in the name alone, and .jpeg is .jpg."""
        text = grads('open grid.ctl\nd a\nprintim deep.er/noextension\nq undef\ngxprint photo.jpeg\ngxprint photo.jpg')
        first, second = text.split('Output undef value')
        self.assertRegex(first, 'deep.er/noextension')
        replies = [part.splitlines()[1] for part in second.split('ga-> gxprint ')[1:]]
        self.assertEqual(replies[0], replies[1])       # Cairo writes neither, and says the same of both

    def test_long_paths(self):
        """Folders on clusters can be deep; names over 255 characters were cut off."""
        deep = ROOT/('d'*200)/('e'*200)/('f'*200)
        deep.mkdir(parents=True)
        for name in 'grid.ctl', 'grid.dat':
            (deep/name).write_bytes((ROOT/name).read_bytes())
        text = grads('open %s/grid.ctl\nset gxout stat\nd a\nset gxout contour\nd a\ngxprint %s/plot.png' % (deep, deep))
        self.assertIn('Valid count = 200', text)
        self.assertTrue((deep/'plot.png').exists(), text)
        # an image to print on, or on top, with a long name or one before it
        text = grads('open grid.ctl\nd a\ngxprint short.png x200 y150\n!cp short.png %s\n'
                     'gxprint on.png x200 y150 -b %s/short.png\ngxprint both.png x200 y150 -b short.png -f %s/short.png\n'
                     'gxprint no.png x200 y150 -b %s.png\n' % (deep, deep, deep, 'n'*4200))
        self.assertIn('Created PNG file on.png ; bgImage = %s/short.png\n' % deep, text)
        self.assertIn('Created PNG file both.png ; bgImage = short.png ; fgImage = %s/short.png\n' % deep, text)
        self.assertIn('Background image file name is too long', text)
        self.assertFalse((ROOT/'no.png').exists())
        # the name of the data in full, and a descriptor without its suffix
        (deep/'full.ctl').write_text((ROOT/'grid.ctl').read_text().replace('^', str(deep)+'/'))
        self.assertIn('Valid count = 200', grads('open %s/full\nset gxout stat\nd a' % deep))

    def test_long_lines(self):
        """A line of a descriptor may have any length: levels cut in two were other levels."""
        levels = ['%.3f' % (1000-7.3*k-0.013*k*k) for k in range(100)]
        head = 'dset ^long.dat\noptions little_endian\nundef -9.99e8\nxdef 1 linear 0 1\nydef 1 linear 0 1\n'
        tail = 'tdef 1 linear 00z01jan2020 1hr\nvars 1\nq 100 99 %s\nendvars\n'
        (ROOT/'long.dat').write_bytes(struct.pack('<100f', *range(100)))
        words = 'more than enough words '*60
        for name, text in [('one%d' % n, head+'zdef 100 levels '+' '*n+' '.join(levels)+'\n'+tail % 'q') for n in range(9)] + [
                ('two', head+'zdef 100 levels '+' '.join(levels[:90])+'\n  '+' '.join(levels[90:])+'\n'+tail % 'q'),
                ('words', '* '+words+'\n'+head+'title '+words+'\nzdef 100 levels\n'+'\n'.join(levels)+'\n'
                          + tail % words+'@ global String history '+words+'\n')]:
            (ROOT/(name+'.ctl')).write_text(text)
            said = grads('open %s.ctl\nset z 1 100\nset gxout print\nset prnopts %%.3f 100 1\nd lev' % name)
            self.assertIn('\n'+' '.join(levels)+' \n', said, name+said[:1500])
        # so have the name in the file, before =>, the one in GrADS, and the description
        (ROOT/'name.ctl').write_text(head+'zdef 1 linear 1 1\n'+(tail % words).replace('q 100', 'n'*600+'=>'+'q'*700+' 0'))
        said = grads('open name.ctl\nq ctlinfo\nset gxout stat\nd %s+1\nd %s' % ('q'*700, 'q'*699))
        self.assertIn('\n'+'n'*600+'=>'+'q'*700+'  0  99  '+words.rstrip()+'\n', said)
        self.assertEqual(said.count('Valid count = 1\n'), 1, said)

    def test_formats(self):
        """A format for a number may be %d, may have text and a percent sign, and is refused when it is not one."""
        setup = 'open grid.ctl\nset gxout print\nset x 1 4\nset y 5\n'
        for given, line in ('%d', '-9 -8 -7 -6'), ('%5.1f', ' -9.5  -8.5  -7.5  -6.5'), ('%03d', '-09 -08 -07 -06'), \
                           ('%g%', '-9.5% -8.5% -7.5% -6.5%'), ('%ld', '-9 -8 -7 -6'), ('%5lli', '   -9    -8    -7    -6'), \
                           ('%.3d', '-009 -008 -007 -006'), ('%.1lf', '-9.5 -8.5 -7.5 -6.5'), ('%1.2.3f', '%1.2.3f '*4):
            self.assertIn('\n'+line, grads(setup+'set prnopts '+given+' 4 1\nd a'), given)
        self.assertIn('\n100000000000000000000 \n', grads(setup+'set x 1\nset prnopts %d\nd const(a,1e20)'))
        for command in 'xlab', 'ylab', 'clab', 'prnopts':
            for given in '%s', '%g%g', '%n', '%99999f':
                text = grads(setup+'set '+command+' '+given+'\nset gxout contour\nset y 1 10\nd a\nq undef')
                self.assertIn('is not a format for one number', text, command+' '+given)
                self.assertIn('Output undef value', text, command+' '+given)
        text = grads(setup+'set gxout contour\nset y 1 10\nset xlabs 50%|%s|%d|%n\nset clab %g m\nd a\nq undef')
        self.assertIn('Substitution string is: %g m', text)
        self.assertIn('Output undef value', text)

    def test_more_places_than_labels(self):
        """set xaxis may ask for more labels than set xlabs gives, and set mpdset may name eight sets."""
        text = grads('open grid.ctl\nset xaxis 1 30 1\nset xlabs a|b\nd a\nc\nset mpdset'+' lowres'*8+'\nd a\nq undef')
        self.assertIn('Output undef value', text)

    def test_after_a_failed_animation(self):
        """The second time is cut short. Contours drawn after that had no labels."""
        values = [10*math.sin(i/3)+j for j in range(10) for i in range(20)]
        (ROOT/'step1.dat').write_bytes(struct.pack('<200f', *values))
        (ROOT/'step2.dat').write_bytes(struct.pack('<50f', *values[:50]))
        (ROOT/'steps.ctl').write_text('dset ^step%d1.dat\noptions template little_endian\nundef -9.99e8\n'
                                      'xdef 20 linear 0 1\nydef 10 linear 0 1\nzdef 1 levels 1000\n'
                                      'tdef 2 linear 00z01jan2020 1dy\nvars 1\na 0 99 a\nendvars\n')
        text = grads('open steps.ctl\nset grads off\nset timelab off\nd a\nprintim before.png\nc\n'
                     'set t 1 2\nset looping on\nd a\nset looping off\nc\nset t 1\nset grads off\nd a\nprintim after.png')
        self.assertIn('Low Level I/O Error', text)
        self.assertEqual((ROOT/'before.png').read_bytes(), (ROOT/'after.png').read_bytes())

    def test_station_models(self):
        """From one variable to more than a model has; those not given are missing, not whatever was in memory."""
        data = b''.join(struct.pack('<8sfffiif', b'%-8d' % k, -60+k*12, 20+k*30, 0.0, 1, 1, 21.0+k) for k in range(11))
        (ROOT/'model.dat').write_bytes(data+struct.pack('<8sfffii', b'end     ', 0, 0, 0, 0, 0))
        (ROOT/'model.map').write_bytes(b'GrADS_stnmapV002'+struct.pack('>4i', 1, 1, 0, 11))
        (ROOT/'model.ctl').write_text('dset ^model.dat\ndtype station\nstnmap ^model.map\noptions little_endian\n'
                                      'undef -999\ntdef 1 linear 00z01jan2020 6hr\nvars 1\nv 0 99 v\nendvars\n')
        draw = 'c\nset timelab off\nset gxout model\nd '
        for n in 2, 6, 9, 10, 16:
            grads('open model.ctl\n'+draw+';'.join('v'*n)+'\nprintim one%d.png x600 y450\n' % n      # after others, too
                  + draw+'v;v;v*9;v*7;v*5;v*3;v+1;v*0+80;v*0+3;v\n'+draw+';'.join('v'*n)+'\nprintim two%d.png x600 y450' % n)
            self.assertEqual((ROOT/('one%d.png' % n)).read_bytes(), (ROOT/('two%d.png' % n)).read_bytes(), n)
        self.assertNotEqual((ROOT/'one6.png').read_bytes(), (ROOT/'one9.png').read_bytes())
        self.assertEqual((ROOT/'one10.png').read_bytes(), (ROOT/'one16.png').read_bytes())

    def test_no_display(self):
        """An image needs a window; without one it says so, or draws nothing, but does not hang."""
        self.assertIn('Output undef value', grads('open grid.ctl\nset gxout imap\nd a\nq undef', printing='gxdummy'))

    def test_long_messages_in_color(self):
        for color in '0', '1', '2':
            text = grads('open grid.ctl\nq file\nq undef', color=color)
            self.assertIn(TITLE, text, 'color '+color)


unittest.main(argv=['TestPlotDetails'])
PY
python3 "$test_root/check.py" "$launcher" "$build_root" "$test_root" "$repo_root/pytests"
