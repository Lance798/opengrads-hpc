#!/usr/bin/env bash
# Results of expressions and functions, added in 2026. GPLv2; see COPYING.
#
# Every number here is worked out in Python as well. These are cases where the
# functions returned a wrong value without a word, read outside of their data,
# or crashed: averages every day, extremes over a box in grid numbers, sums and
# divergences next to missing data, division by small numbers, station data,
# constants in area averages, and variables without levels in height sections.
set -euo pipefail
repo_root="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_root="${OPENGRADS_BUILD_ROOT:-$repo_root/build}"
launcher="${OPENGRADS_LAUNCHER:-$repo_root/opengrads}"
test_root="$(mktemp -d /tmp/opengrads-function-results.XXXXXX)"
trap 'rm -rf -- "$test_root"' EXIT
cat > "$test_root/check.py" <<'PY'
import datetime
import math
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import sys
import unittest

LAUNCHER, BUILD = sys.argv[1:3]
ROOT = Path(sys.argv[3])
MISSING = -9.99e8
NX, NY, NZ, NT = 12, 7, 4, 5


def f4(value):
    return struct.unpack('<f', struct.pack('<f', value))[0]


def write_grid(name, axes, variables, values):
    """A binary file: values(variable, t, z, y, x) counts from zero; None is missing."""
    nx, ny, nz, nt = axes['x'][0], axes['y'][0], axes['z'][0], axes['t'][0]
    data = []
    for t in range(nt):
        for variable, levels in variables:
            for z in range(max(levels, 1)):
                for y in range(ny):
                    for x in range(nx):
                        value = values(variable, t, z, y, x)
                        data.append(MISSING if value is None else value)
    (ROOT/(name+'.dat')).write_bytes(struct.pack('<%df' % len(data), *data))
    text = ['dset ^%s.dat' % name, 'options little_endian', 'undef %g' % MISSING, 'title '+name,
            'xdef %d %s' % axes['x'], 'ydef %d %s' % axes['y'], 'zdef %d %s' % axes['z'], 'tdef %d %s' % axes['t'],
            'vars %d' % len(variables)]
    text += ['%s %d 99 %s' % (variable, levels, variable) for variable, levels in variables]
    (ROOT/(name+'.ctl')).write_text('\n'.join(text+['endvars', '']))


def write_stations(name, times):
    """A station file and its map; times is a list of lists of (id, lat, lon, value)."""
    data, starts, counts = b'', [], []
    for reports in times:
        starts.append(len(data))
        counts.append(len(reports))
        for station, lat, lon, value in reports:
            data += struct.pack('<8sfffiif', station.encode().ljust(8), lat, lon, 0.0, 1, 1, value)
        data += struct.pack('<8sfffii', b'end     ', 0, 0, 0, 0, 0)
    (ROOT/(name+'.dat')).write_bytes(data)
    n = len(times)
    (ROOT/(name+'.map')).write_bytes(b'GrADS_stnmapV002'+struct.pack('>%di' % (2+2*n), n, 1, *(starts+counts)))
    (ROOT/(name+'.ctl')).write_text('dset ^%s.dat\ndtype station\nstnmap ^%s.map\noptions little_endian\nundef %g\n'
                                    'title %s\ntdef %d linear 00z01jan2020 6hr\nvars 1\nv 0 99 value\nendvars\n'
                                    % (name, name, MISSING, name, n))


def grads(commands, threads='1'):
    env = dict(os.environ, OPENGRADS_BUILD_ROOT=BUILD, OPENGRADS_COLOR='0', OPENGRADS_UPDATE_CHECK='0',
               OPENGRADS_HISTORY='0', GA_NUM_THREADS=threads)
    run = subprocess.run([LAUNCHER, '-bl', '-d', 'gxdummy', '-h', 'gxdummy'], input=(commands+'\nquit\n').encode(),
                         cwd=str(ROOT), env=env, timeout=100, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    text = run.stdout.decode('latin1')
    if run.returncode:
        raise AssertionError('GrADS ended with %d:\n%s' % (run.returncode, text))
    return text


def show(setup, *expressions, **settings):
    """The numbers that each expression gives, None for a missing one; its message when it fails."""
    text = grads('\n'.join(['set prnopts %.9g 1 1', *setup, 'set gxout print']+
                           ['q undef\nd '+expression for expression in expressions]+['q undef']), **settings)
    results = []
    for part in text.split('Output undef value is set to')[1:-1]:
        lines = part.splitlines()[1:]
        head = [i for i, line in enumerate(lines) if line.startswith('Printing ')]
        if not head:
            results.append('\n'.join(lines))
            continue
        lines = lines[head[0]:]
        lines = [line for line in lines if not line.startswith('ga->')]
        if lines[0].startswith('Printing Stations'):
            results.append(lines)
        else:
            numbers = [float(word) for line in lines[1:] for word in line.split()]
            results.append([None if number == MISSING else number for number in numbers])
    return results


def field(variable, t, z, y, x):
    if variable == 'u':
        return f4(10*math.sin(0.7*x+0.3*y)+z-2*t+3)
    if variable == 'v':
        return f4(6*math.cos(0.4*x-0.9*y)-z+t)
    if variable == 'q':
        return f4((1+x+y)*1e-10*(z+1))
    if variable == 'm':        # like u, with holes
        return None if (x, y) in ((1, 0), (5, 3), (9, 4)) else field('u', t, z, y, x)
    if variable == 'n':        # like v, with other holes
        return None if (x, y) in ((3, 2), (7, 3)) else field('v', t, z, y, x)
    if variable == 'r':        # the example of the sums: 1, missing, 3, 4, 5, ...
        return None if x == 1 else x+1
    if variable == 'c':        # cubic along x
        return f4(((x-4)**3)/8.0)
    assert variable == 's'     # no levels
    return f4(1000+x-2*y+3*t)


write_grid('globe', {'x': (NX, 'linear 0 30'), 'y': (NY, 'linear -90 30'), 'z': (NZ, 'levels 1000 850 700 500'),
                     't': (NT, 'linear 00z01jan2020 6hr')},
           [('u', NZ), ('v', NZ), ('q', NZ), ('m', NZ), ('n', NZ), ('r', NZ), ('c', NZ), ('s', 0)], field)
OPEN = ['open globe.ctl']


class Functions(unittest.TestCase):
    def same(self, got, want, places=5):
        self.assertIsInstance(got, list, got)
        self.assertEqual(len(got), len(want), got)
        for number, (one, other) in enumerate(zip(got, want)):
            if one is None or other is None:
                self.assertEqual(one, other, 'value %d of %s, not %s' % (number, got, want))
            else:
                self.assertAlmostEqual(one, other, delta=10**-places*max(1, abs(other)),
                                       msg='value %d of %s, not %s' % (number, got, want))

    def test_averages_every_day(self):
        """1dy is 1440 minutes, not 1140."""
        for name, hours, times in ('hourly', 1, 96), ('three', 3, 40):
            write_grid(name, {'x': (2, 'linear 0 1'), 'y': (2, 'linear 0 1'), 'z': (1, 'levels 1000'),
                              't': (times, 'linear 00z01jan2020 %dhr' % hours)}, [('h', 0)],
                       lambda variable, t, z, y, x: (t*hours) % 24 + 100*(t*hours//24))
            last = 't=%d' % times
            days = times*hours//24
            want = [100*(days-1)/2.0, 100*(days-1)/2.0, 100*days*(days-1)/2.0, 0, 100*(days-1)]
            got = show(['open %s.ctl' % name, 'set x 1', 'set y 1', 'set t 1'],
                       *[f+'(h,t=1,'+last+',1dy)' for f in ('ave', 'mean', 'sum', 'min', 'max')])
            self.same([value for result in got for value in result], want)

    def test_increment_with_bounds(self):
        """An increment and -b together: the increment counted for nothing, whatever it was. One of zero never ended."""
        u = [field('u', t, 0, 2, 3) for t in range(5)]
        setup = OPEN+['set x 4', 'set y 3', 'set z 1', 'set t 1']
        got = show(setup, *['%s(u,t=1,t=5,2,-b)' % f for f in ('ave', 'mean', 'sum', 'sumg', 'max', 'minloc')],
                   'ave(u,t=1,t=5,12hr,-b)', 'ave(u,t=1.25,t=4.5,2,-b)')
        half = u[0]/2+u[2]+u[4]/2
        self.same([value for result in got for value in result],
                  [half/2, half/2, half, u[0]+u[2]+u[4], max(u[0::2]), min((u[t], t+1) for t in (0, 2, 4))[1], half/2,
                   (0.25*u[0]+u[2])/1.25])
        for wrong, message in (('ave(u,t=1,t=5,zz,-b)', 'Invalid time increment'), ('ave(u,t=1,t=5,0)', 'Invalid time increment'),
                               ('ave(u,x=1,x=5,2,-b)', 'Invalid usage of increment'), ('ave(u,t=1,t=5,-b,2)', 'Invalid option flags'),
                               ('ave(u,t=1,t=5,2,zz)', 'Invalid option flags')):
            self.assertIn(message, show(setup, wrong)[0], wrong)

    def test_extremes_of_what_lacks_a_dimension(self):
        """amaxlocy and its relatives of a zonal mean and the like: X and Y were mixed up."""
        zonal = [sum(field('u', 0, 0, y, x) for x in range(NX))/NX for y in range(NY)]
        along = [field('u', 0, 0, 3, x) for x in range(NX)]
        got = show(OPEN+['set x 1', 'set y 1', 'set z 1', 'set t 1'],
                   *['%s(mean(u,x=1,x=%d),x=3,x=6,y=2,y=6)' % (f, NX) for f in ('amax', 'amaxlocx', 'amaxlocy', 'amin', 'aminlocy')],
                   *['%s(ave(u,y=4,y=4),x=3,x=9,y=2,y=6)' % f for f in ('amaxlocx', 'amaxlocy', 'aminlocx')],
                   'amaxlocx(5,x=3,x=6,y=2,y=6)', 'amaxlocy(5,x=3,x=6,y=2,y=6)')
        part, row = zonal[1:6], along[2:9]
        self.same([value for result in got for value in result],
                  [max(part), 3, 2+part.index(max(part)), min(part), 2+part.index(min(part)),
                   3+row.index(max(row)), 2, 3+row.index(min(row)), 3, 2])

    def test_extremes_in_a_box(self):
        """x= and y= name the box itself, as lon= and lat= do."""
        box = [(field('u', 0, 0, y, x), x+1, y+1) for y in range(2, 5) for x in range(4, 8)]
        low, high = min(box), max(box)
        for limits in 'x=5,x=8,y=3,y=5', 'lon=120,lon=210,lat=-30,lat=30':
            got = show(OPEN, *['%s(u,%s)' % (f, limits) for f in
                               ('amin', 'amax', 'aminlocx', 'aminlocy', 'amaxlocx', 'amaxlocy')])
            self.same([value for result in got for value in result],
                      [low[0], high[0], low[1], low[2], high[1], high[2]])

    def test_sum_with_the_second_missing(self):
        self.same(show(OPEN+['set y 3'], 'sumg(r,x=1,x=5)')[0], [13])
        self.same(show(OPEN+['set y 3'], 'max(r,x=1,x=5)', 'min(r,x=1,x=5)')[0], [5])

    def test_divergence_next_to_missing_data(self):
        setup = OPEN+['set x 1 12', 'set y 1 7']
        full, u_only, v_only = show(setup, 'hdivg(u,v)', 'hdivg(m,v)', 'hdivg(u,n)')
        self.assertEqual(sum(value is not None for value in full), (NX-2)*(NY-2))
        for got, holes, axis in ((u_only, ((1, 0), (5, 3), (9, 4)), 0), (v_only, ((3, 2), (7, 3)), 1)):
            want = list(full)
            for x, y in holes:
                for step in -1, 1:
                    i, j = (x+step, y) if axis == 0 else (x, y+step)
                    if 0 <= i < NX and 0 <= j < NY:
                        want[j*NX+i] = None
            self.same(got, want, 9)

    def test_division(self):
        """Only zero is zero: small numbers divide like others."""
        setup = OPEN+['set x 5', 'set y 3']
        u, q = field('u', 0, 0, 2, 4), field('q', 0, 0, 2, 4)
        got = show(setup, 'u/1e-9', 'u/(1e-9*2)', '(q*2)/q', 'q/q', 'u/0', 'u/(u-u)', 'q/(u-u)')
        self.same([value for result in got for value in result],
                  [u/1e-9, u/2e-9, 2, 1, None, None, None], 5)
        # A cosine at the pole is 1e-9 instead of zero. That stays missing.
        got, = show(OPEN+['set x 5', 'set y 1 7'], 'u/cos(lat*3.14159265/180)')
        self.assertEqual([value is None for value in got], [True]+[False]*5+[True])

    def test_area_average_of_an_average(self):
        got = show(OPEN, 'aave(u,g)', 'aave(ave(u,x=1,x=12),g)', 'aave(5,g)', 'aave(lat*0+7,lon=0,lon=90,lat=0,lat=60)',
                   'asum(3,x=1,x=4,y=1,y=5)', 'asum(u*0+3,x=1,x=4,y=1,y=5)')
        self.assertTrue(all(isinstance(result, list) for result in got), got)
        self.same(got[1], got[0])
        self.same(got[2]+got[3], [5, 7])
        self.same(got[4], got[5])

    def test_global_area(self):
        """g is the globe, or the whole grid when that covers a part of the globe only."""
        self.same(show(OPEN, 'aave(u,g)')[0], show(OPEN, 'aave(u,lon=0,lon=360,lat=-90,lat=90)')[0], 9)
        grids = {'small': (24, 'linear -0.0036 0.000314812', 16, 'linear -0.0024 0.000314812'),   # a point every 35 m
                 'metre': (24, 'linear 0 35', 16, 'linear 0 35'),
                 'africa': (41, 'linear -20 1', 21, 'linear -10 1'),
                 'east': (30, 'linear 100 1', 21, 'linear -10 1')}
        for name, (nx, x, ny, y) in grids.items():
            write_grid(name, {'x': (nx, x), 'y': (ny, y), 'z': (3, 'levels 1000 850 700'),
                              't': (3, 'linear 00z01jan2020 1hr')}, [('v', 3), ('w', 0)], lambda variable, t, z, y, x: float(x+2*y))
            whole = 'x=1,x=%d,y=1,y=%d' % (nx, ny)
            functions = ['aave', 'amean', 'asum', 'asumg', 'atot', 'amin', 'amax', 'amaxlocx', 'amaxlocy']
            for setup, expressions in ([], ['v', 'v*w+1', '3']), (['define d=v*2'], ['d', 'd-v']), \
                                      (['set x 1', 'define d=ave(v,x=1,x=%d)' % nx], ['d']), \
                                      (['set y 1', 'define d=v'], ['d']):
                for expression in expressions:
                    with self.subTest(grid=name, expression=expression):
                        got = show(['open %s.ctl' % name]+setup+['set x 1', 'set y 1'],
                                   *['%s(%s,%s)' % (f, expression, region) for region in ('g', whole) for f in functions])
                        self.assertTrue(all(isinstance(result, list) for result in got), got)
                        half = len(functions)
                        self.same([result[0] for result in got[:half]], [result[0] for result in got[half:]], 9)
        # The date line at both ends, and the area that another open file needs
        write_grid('dateline', {'x': (361, 'linear -180 1'), 'y': (3, 'linear -1 1'), 'z': (1, 'levels 1000'),
                                't': (1, 'linear 00z01jan2020 1hr')}, [('v', 0)], lambda name, t, z, y, x: x-180.0)
        self.same(show(['open dateline.ctl'], 'amean(v,g)', 'amin(v,g)')[0], [0])
        self.same(show(['open small.ctl', 'open globe.ctl'], 'aave(u.2,g)')[0], show(OPEN, 'aave(u,g)')[0])

    def test_each_point_of_the_globe_once(self):
        """The plain sum and the extremes: 360 is 0 again, and there are no points beyond the grid."""
        def value(name, t, z, y, x):                             # the most in the last column, the least in the first
            return None if (x, y) == (4, 2) else f4(1+(x % 12)+0.01*y)
        rows = [-72+36*y for y in range(5)]
        for name, columns, axis in (('g0', 12, 'linear 0 30'), ('g15', 12, 'linear 15 30'), ('g20', 12, 'linear 20 30'),
                                    ('west', 12, 'linear -180 30'), ('both', 13, 'linear 0 30'), ('ends', 13, 'linear -180 30'),
                                    ('area', 12, 'linear 100 10'),
                                    ('uneven', 12, 'levels '+' '.join(str(30*x) for x in range(12))),
                                    ('uneven15', 12, 'levels '+' '.join(str(15+30*x) for x in range(12))),
                                    ('uneven20', 12, 'levels '+' '.join(str(20+30*x) for x in range(12)))):
            write_grid(name, {'x': (columns, axis), 'y': (5, 'linear -72 36'), 'z': (1, 'levels 1000'),
                              't': (1, 'linear 00z01jan2020 1hr')}, [('w', 0)], value)
            values = [value('w', 0, 0, y, x) for y in range(5) for x in range(12)]
            values = [v for v in values if v is not None]
            with self.subTest(grid=name):
                got = show(['open %s.ctl' % name, 'set x 3', 'set y 3'], 'asumg(w,g)', 'asumg(w*0+1,g)', 'amin(w,g)', 'amax(w,g)',
                           'asumg(2,g)', 'amin(lat,g)', 'amax(lat,g)', 'aminlocy(w,g)', 'amaxlocy(w,g)', 'asum(w*0+1,g)',
                           'asumg(w,x=1,x=12,y=1,y=5)')
                self.same([number for one in got for number in one],
                          [sum(values), 59, min(values), max(values), 120, rows[0], rows[-1], 1, 5, 59, sum(values)])
                place = show(['open %s.ctl' % name, 'set x 3', 'set y 3'], 'aminlocx(w,g)', 'amaxlocx(w,g)')
                self.assertEqual([(int(x[0])-1) % 12 for x in place], [0, 11], place)
                self.assertTrue(all(1 <= x[0] <= (18 if name == 'west' else 12) for x in place), place)
                if name != 'area':
                    for limits in '0 330', '0 360', '-180 150', '-180 180':
                        if name in ('both', 'uneven', 'uneven15', 'uneven20', 'ends') and (limits[0] == '-') != (name == 'ends'):
                            continue                             # GrADS does not take these around
                        got = show(['open %s.ctl' % name, 'set lon '+limits, 'set lat -90 90', 'define a=w*0+1', 'set x 3', 'set y 3'],
                                   'asumg(a,g)', 'amean(a,g)')
                        self.same([number for one in got for number in one], [59, 1])

    def test_areas_along_height_and_time(self):
        """One number for each level, for each time, or for both, in any expression. That took define or tloop."""
        some = 'x=2,x=9,y=2,y=6'
        expressions = ['%s(%s,%s)' % (function, variable, region)
                       for function in ('aave', 'amean', 'asum', 'atot', 'amin', 'amax', 'amaxlocx', 'aminlocy')
                       for variable, region in (('u', 'g'), ('m', some))]
        expressions += ['asumg(q*1e9,global)', 'sqrt(aave(u*u,g))', 'aave(u,g)*aave(v,g)-2', 'scorr(u,v,g)', 'sregr(m,n,'+some+')',
                        'aave(u,x-1,x+2,y-1,y+1)', 'aave(s,g)', 'aave(3,g)', 'aave(ave(u,t=1,t=4),g)']
        for dims in ['set z 1 4', 'set t 2'], ['set z 3', 'set t 1 5'], ['set z 1 4', 'set t 1 5'], ['set z 2 3', 'set t 2 4']:
            for expression in expressions:
                with self.subTest(dims=dims, expression=expression):
                    each, direct = show(OPEN+['set x 3', 'set y 4']+dims+['define p='+expression], 'p', expression)
                    self.same(direct, each, 8)
        # the numbers themselves
        def values(name, t, z, rows=range(NY)):
            return [field(name, t, z, y, x) for y in rows for x in range(NX)]
        def mean(t, z):                                        # without the rows at the poles, which count half
            return sum(values('u', t, z, range(1, NY-1)))/NX/(NY-2)
        whole = 'x=1,x=%d,y=2,y=%d' % (NX, NY-1)
        got = show(OPEN+['set x 1', 'set y 1', 'set z 1 4', 'set t 1 5'], 'amax(u,g)', 'amean(u,%s)' % whole)
        self.same(got[0], [max(values('u', t, z)) for t in range(NT) for z in range(NZ)])
        self.same(got[1], [mean(t, z) for t in range(NT) for z in range(NZ)])
        got = show(OPEN+['set x 1', 'set y 1', 'set z 1 4', 'set t 2'], 'ave(amax(u,g),t=1,t=4)')
        self.same(got[0], [sum(max(values('u', t, z)) for t in range(4))/4 for z in range(NZ)])
        # what is left without the mean of each level, in a section from west to east, and from south to north
        for dims, points in ((['set x 1 12', 'set y 3'], [(2, x) for x in range(NX)]),
                             (['set x 5', 'set y 1 7'], [(y, 4) for y in range(NY)])):
            got = show(OPEN+dims+['set z 1 4', 'set t 2'], 'u-amean(u,%s)' % whole, 'amean(u,%s)' % whole)
            self.same(got[0], [field('u', 1, z, y, x)-mean(1, z) for z in range(NZ) for y, x in points], 4)
            self.same(got[1], [mean(1, z) for z in range(NZ)])
        text = grads('open globe.ctl\nset x 1\nset y 1\nset z 1 4\nd aave(nosuch,g)\nd aave(u,g,g)\nset x 1 5\nd aave(u,x-1,x+1,y=1,y=3)\nq undef')
        self.assertEqual(text.count('DISPLAY error'), 3, text)

    def test_areas_that_are_too_large(self):
        """All longitudes of a grid with a point every 35 m are 10^11 points: refused, not a crash."""
        write_grid('tiny', {'x': (24, 'linear -0.0036 0.000314812'), 'y': (16, 'linear -0.0024 0.000314812'),
                            'z': (1, 'levels 1000'), 't': (2, 'linear 00z01jan2020 1hr')}, [('v', 0)],
                   lambda name, t, z, y, x: float(x+y))
        for commands in 'd aave(v,lon=0,lon=360,lat=-90,lat=90)', 'set lon 0 360\nset lat -90 90\nd v', \
                        'set lon 0 360\nset lat -90 90\ndefine q=v', 'set lon 0 360\nset lat -90 90\nd lon', \
                        'd amax(v,lon=-1e9,lon=1e9,lat=-90,lat=90)', 'set x -900000000 900000000\nset y 1 16\nd v':
            with self.subTest(commands=commands):
                text = grads('open tiny.ctl\nset x 1\nset y 1\n'+commands+'\nset x 3\nset y 2\nd v+100')
                self.assertIn('too many for', text)
                self.assertIn('Result value = 103', text)

    def test_latitudes_beyond_the_poles(self):
        """Averages stop at 90 degrees, which OPEN says after its usual lines, where scripts look for them."""
        for name, axis, expected in ('metres', 'linear 0 35', True), ('polar', 'linear -90 15', False), \
                                    ('halo', 'linear -105 15', False), ('levels', 'levels -89 0 89 120 500', True):
            ny = 5 if axis.startswith('levels') else 15 if name == 'halo' else 13
            write_grid(name, {'x': (4, 'linear 0 35'), 'y': (ny, axis), 'z': (1, 'levels 1000'),
                              't': (1, 'linear 00z01jan2020 1hr')}, [('v', 0)], lambda name, t, z, y, x: float(y))
            lines = grads('open %s.ctl' % name).splitlines()
            first = next(i for i, line in enumerate(lines) if line.startswith('Scanning'))
            with self.subTest(grid=name):
                self.assertTrue(lines[first+1].startswith('Data file %s.dat is open as file 1' % name), lines)
                self.assertTrue(lines[first+6].startswith('E set to'), lines)
                self.assertEqual(lines[first+7].startswith('Warning: latitude goes from'), expected, lines)

    def test_day_of_the_week(self):
        """The original knows the years 1950 to 2020 only."""
        write_grid('days', {'x': (2, 'linear 0 1'), 'y': (2, 'linear 0 1'), 'z': (1, 'levels 1000'),
                            't': (1, 'linear 00z01jan1850 1dy')}, [('v', 0)], lambda *place: 0.0)
        text = (ROOT/'days.ctl').read_text()
        (ROOT/'days.ctl').write_text(text.replace('tdef 1 ', 'tdef 150000 '))
        chosen = random.Random(3)
        days = [datetime.date(1850, 1, 1)+datetime.timedelta(chosen.randrange(150000)) for _ in range(20)]
        days += [datetime.date(*day) for day in ((1900, 2, 28), (1900, 3, 1), (2000, 2, 29), (2020, 12, 31), (2021, 1, 1), (2024, 2, 29))]
        text = grads('open days.ctl\n'+'\n'.join('set time 00z%s\nq time' % day.strftime('%d%b%Y').lower() for day in days))
        self.assertEqual(re.findall(r'^Time = (\S+) to \S+ +(\w+) to', text, re.M),
                         [(day.strftime('00Z%d%b%Y').upper(), day.strftime('%a')) for day in days])

    def test_box_averages_at_the_edge(self):
        """lterp(...,aave) and (...,amean): boxes that lie beside what is displayed of the source have no value."""
        def one_degree(variable, t, z, y, x):
            return f4(x+0.1*y*y)
        write_grid('ones', {'x': (60, 'linear 100 1'), 'y': (40, 'linear 0 1'), 'z': (1, 'levels 1000'),
                            't': (1, 'linear 00z01jan2020 6hr')}, [('o', 0)], one_degree)
        write_grid('tens', {'x': (36, 'linear 0 10'), 'y': (19, 'linear -90 10'), 'z': (1, 'levels 1000'),
                            't': (1, 'linear 00z01jan2020 6hr')}, [('w', 0)], lambda variable, t, z, y, x: 0)

        def length(low, high, sines):
            if high <= low:
                return 0
            return math.sin(math.radians(high))-math.sin(math.radians(low)) if sines else high-low

        def average(west, south, lons, lats, sines, percent):
            total = area = 0
            for lat in lats:
                for lon in lons:
                    part = (length(max(lat-0.5, south-5), min(lat+0.5, south+5), sines) *
                            length(max(lon-0.5, west-5), min(lon+0.5, west+5), False))
                    area += part
                    total += part*one_degree('o', 0, 0, lat, lon-100)
            whole = length(south-5, south+5, sines)*10
            return total/area if area > percent/100.0*whole else None

        for lons, lats, west, south in (((111, 121), (1, 21), (110, 120, 130), (0, 10, 20, 30)),
                                        ((119, 131), (6, 14), (110, 120, 130, 140), (0, 10, 20)),
                                        ((110, 130), (10, 30), (110, 120, 130), (10, 20, 30))):
            setup = ['open ones.ctl', 'open tens.ctl', 'set lon %d %d' % lons, 'set lat %d %d' % lats]
            got = show(setup, 'lterp(o.1,w.2,aave)', 'lterp(o.1,w.2,amean)', 'lterp(o.1,w.2,amean,20)')
            for result, sines, percent in zip(got, (True, False, False), (50, 50, 20)):
                self.same(result, [average(x, y, range(lons[0], lons[1]+1), range(lats[0], lats[1]+1), sines, percent)
                                   for y in south for x in west])

    def test_cubic_interpolation(self):
        """lterp(...,bessel) has a cubic term, so a cubic field comes back at the points in between."""
        write_grid('fine', {'x': (45, 'linear 0 7.5'), 'y': (NY, 'linear -90 30'), 'z': (1, 'levels 1000'),
                            't': (1, 'linear 00z01jan2020 6hr')}, [('g', 0)], lambda *place: 0.0)
        got, = show(OPEN+['open fine.ctl', 'set lon 0 330', 'set lat -90 90'], 'lterp(c.1,g.2,bessel)')
        self.assertEqual(len(got), 45*NY)
        inside = range(4, 40)                          # where there are two points on each side
        self.same([got[3*45+x] for x in inside], [((x/4.0-4)**3)/8.0 for x in inside], 4)

    def test_vertical_integral(self):
        """A constant for the surface pressure, and a top between the lowest levels."""
        setup = OPEN+['set x 5', 'set y 3']
        got = show(setup, 'vint(1000,q,500)', 'vint(s*0+1000,q,500)', 'vint(s*0+1000,q,900)')
        self.assertTrue(all(isinstance(result, list) for result in got), got)
        self.same([value*1e9 for value in got[0]], [value*1e9 for value in got[1]])

    def test_level_of_a_value(self):
        """fndlvl looks for a number, or for another one at each point, and leaves out the points without one."""
        levels = [1000, 850, 700, 500]
        def found(value, x, y, t=1):
            column = [field('u', t, z, y, x) for z in range(NZ)]
            for z in range(NZ-1):
                low, high = column[z:z+2]
                if min(low, high) <= value <= max(low, high):
                    return levels[z]+(levels[z+1]-levels[z])*(value-low)/(high-low)
            return None
        everywhere = [(x, y) for y in range(NY) for x in range(NX)]
        got = show(OPEN+['set x 1 12', 'set y 1 7', 'set t 2'], 'fndlvl(u,2.5,lev=1000,lev=500)', 'fndlvl(u,s*0+2.5,z=1,z=last)',
                   'fndlvl(u,maskout(s*0+2.5,lat),z=1,z=4)', 'fndlvl(u,lon/60,z=1,z=4)')
        self.same(got[0], [found(2.5, x, y) for x, y in everywhere], 3)
        self.assertGreater(len(set(got[0])), 5)
        self.same(got[1], got[0])
        self.same(got[2], [found(2.5, x, y) if y >= 3 else None for x, y in everywhere], 3)
        self.same(got[3], [found(x*30/60, x, y) for x, y in everywhere], 3)
        got = show(OPEN+['set x 3', 'set y 4', 'set t 1 5'], 'fndlvl(u,2.5,z=1,z=4)')
        self.same(got[0], [found(2.5, 2, 3, t) for t in range(NT)], 3)

    def test_last_of_a_dimension(self):
        """t=last and x=nx in the arguments, as in set t 1 last and set x 1 nx."""
        for dims in (['set x 1 12', 'set y 1 7', 'set t 2'], ['set x 2', 'set y 3', 'set t 1 5'], ['set x 2', 'set y 3', 'set z 1 4']):
            pairs = [('ave(u,t=1,t=last)', 'ave(u,t=1,t=5)'), ('sum(u,t=last-2,t=nt)', 'sum(u,t=3,t=5)'),
                     ('max(u,z=nz/2,z=last)', 'max(u,z=2,z=4)'), ('aave(u,x=1,x=last,y=1,y=ny)', 'aave(u,x=1,x=12,y=1,y=7)'),
                     ('ave(ave(u,x=1,x=nx),y=2,y=last-1)', 'ave(ave(u,x=1,x=12),y=2,y=6)')]
            pairs += [('u(t=last)-u(t=1)', 'u(t=5)-u(t=1)')] if 't 1 5' not in dims[-1] else []
            pairs += [('u(z=nz)', 'u(z=4)')] if 'z 1 4' not in dims[-1] else []
            got = show(OPEN+dims, *[expression for pair in pairs for expression in pair])
            for number, pair in enumerate(pairs):
                with self.subTest(dims=dims, pair=pair):
                    self.assertGreater(len([value for value in got[2*number+1] if value is not None]), 0)
                    self.same(got[2*number], got[2*number+1], 8)
        got = show(OPEN+['set x 1 12', 'set y 1 7'], 'ave(u,t=1,t=lastly)', 'ave(u,t=1,t=nx)', 'u(x=ny)', 'ave(u,t=1,t=last/0)',
                   'ave(u,t=1,t=last-)', 'ave(u,lev=1000,lev=last)', 'u(t+last)')
        self.assertTrue(all(isinstance(result, str) for result in got), got)

    def test_arguments(self):
        setup = OPEN+['set x 1 12', 'set y 1 7']
        got = show(setup, 'lterp(u,3)', 'u+'+'smth9('*4+'u'+')'*4, 'const(u,'+'1'*1200+')')
        self.assertIsInstance(got[0], str)
        self.assertIsInstance(got[1], list)

    def test_mistakes_behind_an_operand(self):
        """A function that fails may not take the operand before it for its own result: freed twice, it ended GrADS."""
        table = (Path(sys.argv[4])/'cola'/'src'/'gahelp.c').read_text()
        table = table[table.index('static const struct gahelp funcs[]'):]
        usages = re.findall(r'\n  \{"(\w+)",\s*"\w+\(([^)]*)\)', table[:table.index('\n};')])
        self.assertGreater(len(usages), 50)
        calls = ['u-lterp(nosuch,u)', 'u-lterp(u,nosuch)', 'u-stnave(nosuch,t=1,t=2,1)', 'u-coll2gr(99,1)']
        for name, usage in usages:
            words = [word.strip(' <>') for word in usage.split(',')]
            right = [{'dim1': 't=1', 'dim2': 't=2', 'xdim1': 'lon=0', 'xdim2': 'lon=90', 'ydim1': 'lat=-30',
                      'ydim2': 'lat=30'}.get(word, 'u') for word in words if word]
            for wrong in 'nosuch', '', '9', 't=1':
                calls += ['u-%s(%s)' % (name, ','.join(right[:n]+[wrong]+right[n+1:])) for n in range(len(right))]
        text = grads('\n'.join(OPEN+['set gxout stat']+['d '+call for call in calls]+['d u']))
        self.assertIn('Valid count', text[text.rindex('ga-> d u\n'):])

    def test_axes_of_a_loop(self):
        """tloop and eloop make a grid of their own, and queries convert with its axes, in both directions."""
        text = (ROOT/'globe.ctl').read_text()                  # the times of the file as members of an ensemble
        (ROOT/'members.ctl').write_text(re.sub('tdef 5 (.*)', r'tdef 1 \1\nedef 5 names a b c d e', text))
        for descriptor, loop, dim, at in ('globe', 'tloop', 't', '12z01jan2020'), ('members', 'eloop', 'e', '3'):
            text = grads('open %s.ctl\nset x 1 12\nset y 2\nset %s 1 5\nd %s(u)\nq w2gr 90 %s\nq w2xy 90 %s\nq gr2xy 4 3\n'
                         'c\nset x 4\nd %s(u)\nq w2gr %s 7' % (descriptor, dim, loop, at, at, loop, at))
            name = dim.upper()+'dim = 3'
            self.assertIn('Xdim = 4  '+name, text)
            places = re.findall(r'^X = .*Y = .*$', text, re.M)
            self.assertEqual(len(places), 2, text)
            self.assertEqual(places[0], places[1], text)
            self.assertIn(name+'  Val = 7', text)

    def test_axes_of_an_exchanged_plot(self):
        """Time by height has its time along X, and set xyrev on exchanges any axes: queries went by the ones before."""
        for setup, x, y in ((['set x 4', 'set y 2', 'set z 1 4', 'set t 1 5'], ('T', '12z01jan2020', 3), ('Z', '700', 3)),
                            (['set x 1 12', 'set y 2', 'set z 1 4', 'set t 2', 'set xyrev on'], ('Z', '700', 3), ('X', '90', 4)),
                            (['set x 1 12', 'set y 2', 'set z 1 4', 'set t 2'], ('X', '90', 4), ('Z', '700', 3))):
            for kind in 'contour', 'shaded', 'grfill':
                text = grads('\n'.join(OPEN+setup+['set gxout '+kind, 'd u', 'q w2gr %s %s' % (x[1], y[1]), 'q w2xy %s %s' % (x[1], y[1]),
                                                   'q gr2xy %d %d' % (x[2], y[2]), 'q gr2w %d %d' % (x[2], y[2])]))
                self.assertIn('%sdim = %d  %sdim = %d\n' % (x[0], x[2], y[0], y[2]), text)
                places = re.findall(r'^X = .*Y = .*$', text, re.M)
                self.assertEqual(places[:1], places[1:], text)
                self.assertIn({'T': 'Time = 12:00Z01JAN2020', 'Z': 'Lev = 700', 'X': 'Lon = 90'}[x[0]], text)

    def test_axes_when_the_data_are_gone(self):
        """The plot stays, and so do its coordinates: they were read from memory that had been given back."""
        write_stations('gone', [[('s%d' % k, 20+k, 120+k, 100*k+t) for k in range(3)] for t in range(6)])
        section = ['set x 4', 'set y 1 7', 'set z 1 4', 'set t 2']
        for name, setup, gone in (
                ('undefine', OPEN+section+['a=u*2', 'd a'], ['undefine a']), ('define', OPEN+section+['a=u*2', 'd a'], ['a=u*3']),
                ('close', OPEN+section+['d u'], ['close 1']),
                ('undo', OPEN+section+['a=u*2', 'd a', 'undefine a'], ['d v', 'undo']),
                ('series', ['open gone.ctl', 'set x 1', 'set y 1', 'set t 1 6', 'd v(stid=s1)'], []),
                ('grid', ['open gone.ctl', 'set x 1', 'set y 1', 'set t 1 6', 'd s2g1d(v(stid=s1))'], [])):
            with self.subTest(name=name):
                asked = ['q gr2w 3 2', 'q gr2xy 3 2', 'q w2gr %s' % ('12z01jan2020 2' if 'gone.ctl' in setup[0] else '0 850')]
                text = grads('\n'.join(setup+asked+gone+asked))
                got = re.findall(r'^((?:X|Lat|Time|[TY]dim) = .*)$', text, re.M)
                self.assertEqual(len(got), 6, text)
                self.assertEqual(got[:3], got[3:], text)
                self.assertIn('Time = 12:00Z01JAN2020  Val = 2' if 'gone.ctl' in setup[0] else 'Lev = 850', got[0])

    def test_axis_of_a_result_in_a_loop(self):
        """s2g1d makes a time axis of its own, which went away with the first member while eloop still used it."""
        write_stations('own', [[('s1', 20, 120, 100+t)] for t in range(4)])
        (ROOT/'loop.dat').write_bytes(struct.pack('<8f', *range(1, 9)))
        (ROOT/'loop.ctl').write_text('dset ^loop.dat\noptions little_endian\nundef -999\nxdef 1 linear 120 1\nydef 1 linear 20 1\nzdef 1 levels 1000\n'
                                     'tdef 4 linear 00z01jan2020 6hr\nedef 2 names a b\nvars 1\nw 0 99 w\nendvars\n')
        got = grads('open loop.ctl\nopen own.ctl\nset x 1\nset y 1\nset z 1\nset t 1 4\nset e 1 2\nset gxout print\nset prnopts %g 4 1\n'
                    'd eloop(s2g1d(v.2(stid=s1)))\nd eloop(w)\nset gxout contour\nd eloop(s2g1d(v.2(stid=s1)))\nq w2gr 12z01jan2020 2')
        self.assertEqual(re.findall(r'^((?:\d+ ){4})$', got, re.M), ['100 101 102 103 ']*2+['1 2 3 4 ', '5 6 7 8 '], got)
        self.assertIn('Tdim = 3  Edim = 2', got)

    def test_names_of_members(self):
        """The names of ensemble members have any length, and an expression, which is in small letters, finds them."""
        names = ['Member_With_A_Long_Name_01', 'Member_With_A_Long_Name_02', 'r1i1p1f1']
        for number, name in enumerate(names, 1):
            (ROOT/('member_%s.dat' % name)).write_bytes(struct.pack('<2f', 100*number, 100*number+1))
        text = 'dset ^member_%%e.dat\noptions template little_endian\nundef -999\nxdef 2 linear 0 1\nydef 1 linear 0 1\n' \
               'zdef 1 levels 1000\ntdef 1 linear 00z01jan2020 1hr\nedef 3%s\nvars 1\nu 0 99 u\nendvars\n'
        for given in (' names '+' '.join(names), '\n'+'\n'.join(name+' 1 00z01jan2020' for name in names)+'\nendedef'):
            (ROOT/'member.ctl').write_text(text % given)
            got = grads('open member.ctl\nset gxout print\nset prnopts %%g 2 1\n%s\nset e 1\nd u(ens=%s)-u(ens=%s)\nq ens' % (
                '\n'.join('set ens %s\nd u' % name for name in names), names[1], names[2]))
            self.assertEqual(re.findall(r'^(-?\d+) (-?\d+) $', got, re.M), [('100', '101'), ('200', '201'), ('300', '301'), ('-100', '-100')], got)
            for name in names:
                self.assertIn('named '+name+' has 1', got)

    def test_define_while_looping(self):
        text = grads('open globe.ctl\nset t 1 3\nset looping on\ndefine a=u\nset looping off\nset t 2\nset x 4\nset y 4\n'
                     'set gxout print\nset prnopts %.9g 1 1\nd a\nd u')
        values = [line.strip() for line in text.splitlines() if re.match(r'^ *-?[0-9.]+ *$', line)]
        self.assertEqual(len(values), 2, text)
        self.assertEqual(values[0], values[1], text)

    def test_variable_without_levels(self):
        """In a height section it has its value at every level, as it has in a DEFINE."""
        for axes in ('set x 5', 'set y 3', 'set z 1 4', 'set t 1 5'), ('set x 1 12', 'set y 3', 'set z 1 4', 'set t 2'), \
                    ('set x 5', 'set y 1 7', 'set z 2 4', 'set t 2'), ('set x 5', 'set y 3', 'set z 1 4', 'set t 2'):
            for threads in '1', '4':
                with self.subTest(axes=axes, threads=threads):
                    got = show(OPEN+list(axes)+['define a=u/s', 'define b=s'], 'u/s', 'a', 's', 'b', threads=threads)
                    self.same(got[0], got[1], 6)
                    self.same(got[2], got[3], 6)
                    self.assertNotIn(None, got[0]+got[2])


class Stations(unittest.TestCase):
    same = Functions.same

    @classmethod
    def setUpClass(cls):
        write_stations('a', [[('one', 10, 20, 1), ('two', 12, 100, -2), ('three', -15, 200, 3)]])
        write_stations('b', [[('one', 10, 20, 2), ('three', -15, 200, -4)]])
        write_stations('close', [[('one', 10, 20, 1), ('other', 10.5, 21, 2), ('far', -15, 200, 7)]])
        write_stations('series', [[('s%d' % k, 20+k, 120+k, 100*k+t) for k in range(3)] for t in range(6)])

    def values(self, listing):
        """The value of each station in a printed list, None when it is missing."""
        self.assertIsInstance(listing, list, listing)
        self.assertTrue(listing[0].startswith('Printing Stations'), listing)
        text = ' '.join(listing[1:])
        found = {}
        for name in 'one', 'two', 'three', 'other', 'far', 's0', 's1', 's2':
            match = re.search(r'(?<!\w)'+name+r' +(\S+) +(\S+) +(\S+) +(\S+)', text)
            if match:
                found[name] = None if float(match.group(4)) == MISSING else float(match.group(4))
        return found

    def test_functions_of_stations(self):
        both, positive, negative = show(['open a.ctl', 'open b.ctl', 'set lon 0 360', 'set lat -90 90'],
                                        'atan2(v.1,v.2)', 'maskout(v.1,1)', 'maskout(v.1,-1)')
        got = self.values(both)
        self.assertEqual(sorted(got), ['one', 'three'])
        self.assertAlmostEqual(got['one'], math.atan2(1, 2), places=3)
        self.assertAlmostEqual(got['three'], math.atan2(3, -4), places=3)
        self.assertEqual(self.values(positive), {'one': 1, 'two': -2, 'three': 3})
        self.assertEqual(self.values(negative), {'one': None, 'two': None, 'three': None})

    def test_first_report_in_a_box(self):
        got = show(OPEN+['open close.ctl', 'set x 1 12', 'set y 1 7'], 'oabin(u*0,v.2,-f)', 'oabin(u*0,v.2)')
        first, mean = ([value for value in result if value is not None] for result in got)
        self.assertEqual(sorted(first), [1, 7])
        self.assertEqual(sorted(mean), [1.5, 7])

    def test_nearest_grid_point(self):
        """gr2stn(...,-n) needs the nearest point only, not its neighbours."""
        write_stations('near', [[('one', 29, 179, 0), ('two', 1, 149, 0), ('three', 29, 271, 0)]])
        got, = show(OPEN+['open near.ctl', 'set x 1 12', 'set y 1 7'], 'gr2stn(m,v.2,-n)')
        got = self.values(got)
        self.assertAlmostEqual(got['one'], field('u', 0, 0, 4, 6), places=2)    # across from the hole at 5, 3
        self.assertIsNone(got['two'])                                           # in the holes
        self.assertIsNone(got['three'])

    def test_one_station_through_time(self):
        setup = ['open series.ctl', 'set lon 121', 'set lat 21', 'set t 1 6']
        got = show(setup, 'v(stid=s1)', 's2g1d(v(stid=s1))', 's2g1d(sqrt(v(stid=s1)-102))')
        self.assertNotIn('rror', str(got[0]))
        self.same(got[1], [100, 101, 102, 103, 104, 105])
        self.same(got[2], [None, None, 0, 1, math.sqrt(2), math.sqrt(3)])

    def test_arguments_of_a_station_variable(self):
        for given, said in ('v(stid=s1', 'is a ) missing?'), ('v(stid=', 'No stid provided'), ('v(r=1', 'is a ) missing?'), \
                           ('v(stid=abcdefghi)', 'longer than 8 characters'), ('v(stid=a,stid=b,stid=c)', 'more than twice'):
            self.assertIn(said, grads('open series.ctl\nset lon 121\nset lat 21\nset t 1 6\nd '+given), given)

    def test_reports_in_records(self):
        """A sequential file may have a report in one record or in several. The later ones went to the wrong place, so
        that its levels were not found. The buffer for it is as large as the map file says, but that may be older than
        the data: a longer report wrote past it."""
        def record(data):
            return struct.pack('<i', len(data))+data+struct.pack('<i', len(data))

        def write(name, records, sequential=True, longest=9, levels=(1000, 850, 500), count=None):
            data, starts = b'', []
            for t in range(3):
                starts.append(len(data))
                for n in 0, 1:
                    header = struct.pack('<8sfffii', (b's%d' % n).ljust(8), 20+n, 110+n, 0.0, count or 1+len(levels), 1)
                    groups = [struct.pack('<f', 1000+10*n+t)]
                    groups += [struct.pack('<3f', level, level+10*n+t, 2*level+10*n+t) for level in levels]
                    if records == 1:
                        groups = [b''.join(groups)]
                    elif records == 2:
                        groups = [groups[0], b''.join(groups[1:])]
                    data += b''.join(map(record, [header]+groups)) if sequential else header+b''.join(groups)
                end = struct.pack('<8sfffii', b'', 0, 0, 0, 0, 0)
                data += record(end) if sequential else end
            (ROOT/(name+'.dat')).write_bytes(data)
            (ROOT/(name+'.map')).write_bytes(b'GrADS_stnmapV002'+struct.pack('>8i', 3, longest, *starts, 2, 2, 2))
            (ROOT/(name+'.ctl')).write_text(
                'dset ^%s.dat\ndtype station\nstnmap ^%s.map\noptions little_endian%s\nundef %g\n'
                'tdef 3 linear 00z01jan2020 6hr\nvars 3\np 0 99 p\nt 1 99 t\nq 1 99 q\nendvars\n'
                % (name, name, ' sequential' if sequential else '', MISSING))

        for records in 1, 2, 4:
            write('records%d' % records, records)
        write('stream', 1, sequential=False)
        # the data were written again, with more levels than when the map was made
        write('longer', 4, longest=9, levels=(1000, *range(990, 490, -10), 500, 400))
        write('longer_stream', 1, sequential=False, longest=4, levels=(1000, *range(990, 490, -10), 500, 400))
        for name in 'records1', 'records2', 'records4', 'stream', 'longer', 'longer_stream':
            got = show(['open %s.ctl' % name, 'set lon 90 130', 'set lat 0 60', 'set t 2'],
                       'p', 't(lev=850)', 'q(lev=500)', 't(lev=500)-q(lev=500)')
            self.assertEqual([self.values(each) for each in got],
                             [{'s0': 1001, 's1': 1011}, {'s0': 851, 's1': 861}, {'s0': 1001, 's1': 1011},
                              {'s0': -500, 's1': -500}], name)
            got = show(['open %s.ctl' % name, 'set lon 110.5 130', 'set lat 0 60', 'set t 3'], 'q(lev=850)', 'p')
            self.assertEqual([self.values(each) for each in got], [{'s1': 1712}, {'s1': 1012}], name)
        # and one that is no station file any more, or not all of it
        write('broken', 4, count=-5)
        write('broken_stream', 1, sequential=False, count=123456789)
        for name in 'broken', 'broken_stream':
            text = grads('open %s.ctl\nset lon 90 130\nset lat 0 60\nd p\nq undef' % name)
            self.assertIn('Invalid station report header', text, name)
            self.assertIn('Output undef value', text, name)
        whole = (ROOT/'records4.dat').read_bytes()
        for cut, size in ((0, 5), (0, -40), (36, 1<<30), (48, -3), (48, 0), (48, 1<<30)):     # the length of a record
            (ROOT/'records4.dat').write_bytes(whole[:cut]+struct.pack('<i', size)+whole[cut+4:])
            text = grads('open records4.ctl\nset lon 90 130\nset lat 0 60\nd p\nset lon 0 10\nd p\nq undef')
            self.assertIn('Low Level I/O Error', text, (cut, size))
            self.assertIn('Output undef value', text, (cut, size))

    def test_grid_functions_on_a_station_file(self):
        """They need a grid, and say so."""
        for expression in 'ave(v,x=1,x=3)', 'aave(v,x=1,x=3,y=1,y=3)', 'amax(v,x=1,x=3,y=1,y=3)', 'sumg(v,x=1,x=3)':
            text = grads('open a.ctl\nd '+expression)
            self.assertIn('rror', text)

    def analysis(self, grid, reports, radii):
        """OACRES: a Cressman analysis with the mean of the reports as the first guess."""
        nx, ny = grid
        guess = sum(value for x, y, value in reports)/len(reports)
        field = [[guess]*nx for y in range(ny)]
        far = [[False]*nx for y in range(ny)]
        for number, radius in enumerate(radii):
            differences = []
            for x, y, value in reports:
                i, j = int(x), int(y)
                k, l = min(i+1, nx-1), min(j+1, ny-1)
                low = field[j][i]+(field[j][k]-field[j][i])*(x-i)
                high = field[l][i]+(field[l][k]-field[l][i])*(x-i)
                differences.append(value-(low+(high-low)*(y-j)))
            result = [list(row) for row in field]
            for j in range(ny):
                for i in range(nx):
                    top = weight = 0.0
                    for (x, y, value), difference in zip(reports, differences):
                        distance = math.hypot(i-x, j-y)
                        if distance <= radius:
                            w = (radius**2-distance**2)/(radius**2+distance**2)
                            top += w*difference
                            weight += w
                    if weight > 1e-6:
                        result[j][i] += top/weight
                    if number == 2:
                        far[j][i] = weight <= 1e-6
            field = result
        return [None if far[j][i] else field[j][i] for j in range(ny) for i in range(nx)]

    def test_objective_analysis(self):
        nx, ny = 24, 18
        write_grid('region', {'x': (nx, 'linear 110 0.5'), 'y': (ny, 'linear 15 0.5'), 'z': (1, 'levels 1000'),
                              't': (1, 'linear 00z01jan2020 6hr')}, [('g', 0)], lambda *place: 0.0)
        numbers = random.Random(5)
        places = [(numbers.uniform(0, nx-1.01), numbers.uniform(0, 11)) for k in range(30)]
        places += [(3, 4), (nx-1, 2), (5, ny-1), (nx-1, ny-1)]         # on grid points, the last ones too
        reports = [(f4(110+x/2), f4(15+y/2), f4(20+x-0.5*y+numbers.uniform(-2, 2))) for x, y in places]
        write_stations('net', [[('n%d' % k, lat, lon, value) for k, (lon, lat, value) in enumerate(reports)]])
        reports = [((lon-110)*2, (lat-15)*2, value) for lon, lat, value in reports]
        many = [10-0.35*k for k in range(25)]
        for arguments, radii in ('', (10, 7, 4, 2, 1)), (',6,3,1.5', (6, 3, 1.5)), \
                                (','+','.join('%g' % radius for radius in many), many):
            want = self.analysis((nx, ny), reports, radii)
            for threads in '1', '4':
                got, = show(['open region.ctl', 'open net.ctl', 'set x 1 %d' % nx, 'set y 1 %d' % ny],
                            'oacres(g,v.2'+arguments+')', threads=threads)
                with self.subTest(radii=radii, threads=threads):
                    self.same(got, want, 5)


unittest.main(argv=['TestFunctionResults'])
PY
python3 "$test_root/check.py" "$launcher" "$build_root" "$test_root" "$repo_root"
