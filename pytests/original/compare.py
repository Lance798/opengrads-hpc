#!/usr/bin/env python3
"""What this program calculates, draws, and says beside OpenGrADS 2.2.1.oga.1. Added in 2026. GPLv2; see COPYING.

The answers of the original are stored here, in calculations.txt, pictures.txt, and texts.txt. So they can be
compared on every platform, and nothing has to be downloaded. README.md tells how to read these files, and how
record.py makes them.

    compare.py WORK [PART...]    asks the program in OPENGRADS_BUILD_ROOT the same, and compares
"""
import concurrent.futures
import os
from pathlib import Path
import random
import re
import shutil
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent
PARTS = 'calculations', 'pictures', 'texts'
MISSING = -9.99e8


# The data. The numbers come from arithmetic that gives the same on every computer: no sine or logarithm.

def wave(p):
    """Like a sine whose period is one."""
    p %= 1.0
    return 16*p*(0.5-p) if p < 0.5 else 16*(p-0.5)*(p-1.0)


def noise(seed):
    draw = random.Random(seed).random
    return lambda: draw()-0.5


# The same variables with names of more than fifteen letters, of which some are alike in the first fifteen, and one that
# begins with a digit
LONG = {'u': 'component_of_the_wind_along_x', 'v': 'component_of_the_wind_along_y', 'q': '2m_specific_humidity',
        'ps': 'pressure_at_the_surface'}


def in_long_names(asked):
    """A command for these variables. The last argument of const() is no name but an option: const(v,0,-u)"""
    return re.sub(r',-u\)|(?<![\w.])(u|v|q|ps)\b', lambda m: LONG[m.group(1)] if m.group(1) else m.group(0), asked)


def descriptor(name, dset, axes, variables, options='little_endian', more=()):
    lines = ['dset ^'+dset, 'options '+options, 'undef %.1f' % MISSING, 'title data of '+name, *axes, *more,
             'vars %d' % len(variables), *('%s %d 99 %s' % v for v in variables), 'endvars', '']
    (Path(name+'.ctl')).write_text('\n'.join(lines))


def world(e, noises):
    """All steps of a global grid with missing data, for one ensemble member: a list of the variables' levels."""
    nx, ny, nz, nt = 36, 19, 6, 26
    steps = []
    for t in range(nt):
        fields = []
        for name in 'uvtq':
            size, start, phase = {'u': (10, 2, 0.05), 'v': (8, -1, 0.31), 't': (6, 0, 0.62), 'q': (4, 6, 0.17)}[name]
            for z in range(nz):
                for y in range(ny):
                    lat = (y-9)/9
                    for x in range(nx):
                        value = start+size*(wave(x/18+0.05*t+phase)*(1-lat*lat)+0.2*z*lat*(1-abs(lat))
                                            + 0.1*wave(t/19)+0.05*e+0.04*noises[name]())
                        if name == 't':
                            value += 300-14*z-30*lat*lat
                            value = MISSING if y == 5 and z == 2 else value
                        elif name == 'q':
                            value = MISSING if 3 <= y < 6 and 10 <= x < 14 else abs(value)*0.001
                        elif name == 'u' and t+z+y+x+e == 0:
                            value = MISSING
                        fields.append(value)
        for y in range(ny):
            for x in range(nx):
                fields.append(1000+20*wave(x/12+0.03*t)*(y-9)/9+noises['ps']())
        steps.append(fields)
    return steps


def make_data():
    """Writes the files into the current directory."""
    axes = ['xdef 36 linear 0 10', 'ydef 19 linear -90 10', 'zdef 6 levels 1000 850 700 500 300 200',
            'tdef 26 linear 00z01jan2020 6hr']
    variables = [('u', 6, 'zonal wind [m/s]'), ('v', 6, 'meridional wind [m/s]'), ('t', 6, 'temperature [K]'),
                 ('q', 6, 'humidity [kg/kg]'), ('ps', 0, 'surface pressure [hPa]')]
    noises = {name: noise(name) for name in ('u', 'v', 't', 'q', 'ps')}
    members = [world(e, noises) for e in range(3)]
    level = 36*19
    whole = struct.Struct('<%df' % (25*level))
    row, words = struct.Struct('>%df' % level), struct.pack('>i', 4*level)
    with open('ens.dat', 'wb') as all_members, open('grid.dat', 'wb') as grid, open('reversed.dat', 'wb') as turned:
        for e, steps in enumerate(members):
            for t, fields in enumerate(steps):
                data = whole.pack(*fields)
                all_members.write(data)
                if e:
                    continue
                grid.write(data)
                Path('part%03d.dat' % (t+1)).write_bytes(data)
                for first, count in (0, 6), (6, 6), (12, 6), (18, 6), (24, 1):
                    for z in reversed(range(first, first+count)):
                        values = []
                        for y in reversed(range(19)):
                            values += fields[z*level+y*36:z*level+(y+1)*36]
                        turned.write(words+row.pack(*values)+words)
    descriptor('grid', 'grid.dat', axes, variables)
    descriptor('ens', 'ens.dat', axes, variables, more=['edef 3 names e1 e2 e3'])
    # the same numbers, stored in other ways
    descriptor('reversed', 'reversed.dat', axes, variables, 'big_endian sequential yrev zrev')
    descriptor('parts', 'part%t3.dat', axes, variables, 'template little_endian')
    descriptor('longnames', 'grid.dat', axes, [(LONG.get(name, name), levels, title) for name, levels, title in variables])

    # A region: uneven latitudes, heights in meters, months
    lats = '10 11.5 13.4 15.6 18 20.3 22.4 24.1 25.6 27 28.2'
    grain, values = noise('region'), []
    for t in range(24):
        for z in range(5):
            for y in range(11):
                for x in range(16):
                    value = 280-6*z+4*wave(t/12+0.1)*(y+3)/11+2*wave(x/9+y/7)+grain()
                    values.append(MISSING if (x+2*y+z+t) % 23 == 0 else value)
        values += [500*abs(wave(x/16+y/11))+10*grain() for y in range(11) for x in range(16)]
    Path('region.dat').write_bytes(struct.pack('<%df' % len(values), *values))
    descriptor('region', 'region.dat',
               ['xdef 16 linear 110.5 1.25', 'ydef 11 levels '+lats, 'zdef 5 levels 10 500 1500 3000 6000',
                'tdef 24 linear 00z01jan2019 1mo'], [('t', 5, 'temperature [K]'), ('h', 0, 'height [m]')])

    # Another global grid, for functions that go from one grid to another
    grain = noise('fine')
    values = [wave(x/36+t/8)*(1-((y-36)/36)**2)*10+y*0.1+grain()*0.1 for t in range(4) for y in range(73) for x in range(72)]
    Path('fine.dat').write_bytes(struct.pack('<%df' % len(values), *values))
    descriptor('fine', 'fine.dat', ['xdef 72 linear 2.5 5', 'ydef 73 linear -90 2.5', 'zdef 1 levels 1000',
                                    'tdef 4 linear 00z01jan2020 6hr'], [('g', 0, 'a field')])

    # Stations: two variables at the ground, three on levels
    grain, data, starts, counts = noise('stations'), b'', [], []
    for t in range(8):
        starts.append(len(data))
        reports = [n for n in range(60) if (n*7+t*3) % 11]
        for n in reports:
            lat, lon = -78+(n*37 % 157)+grain(), (n*53 % 360)+grain()
            tail = struct.pack('<fff', lat, lon, 0.0)
            levels = [1000, 850, 700, 500][:1+n % 4]
            data += struct.pack('<8s', ('S%03d' % n).encode())+tail+struct.pack('<ii', 1+len(levels), 1)
            data += struct.pack('<ff', 1010+10*wave(lon/360)+grain(), 290-lat*lat/200+3*grain())
            for k, lev in enumerate(levels):
                data += struct.pack('<ffff', lev, 5+k*4+3*wave(lon/180)+grain(), 3*wave(lat/90)+grain(), 288-9*k+grain())
        data += struct.pack('<8sfffii', b'end', 0, 0, 0, 0, 0)
        counts.append(len(reports))
    Path('stations.dat').write_bytes(data)
    Path('stations.map').write_bytes(b'GrADS_stnmapV002'+struct.pack('>%di' % (2+2*8), 8, max(counts), *starts, *counts))
    Path('stations.ctl').write_text('dset ^stations.dat\ndtype station\nstnmap ^stations.map\nundef %.1f\n'
                                    'title stations\noptions little_endian\ntdef 8 linear 00z01jan2020 6hr\nvars 5\n'
                                    'slp 0 99 pressure\nts 0 99 temperature\nsu 1 99 wind\nsv 1 99 wind\nst 1 99 '
                                    'temperature\nendvars\n' % MISSING)


def make_descriptors():
    """Writes those of descriptors.txt into the current directory. Returns their names."""
    given = {}
    for line in (HERE/'descriptors.txt').read_text().splitlines():
        if line.startswith('=== '):
            lines = given[line[4:]] = []
        elif not line.startswith('#'):
            lines.append(line)
    plain = given['plain']
    last = next(n for n, line in enumerate(plain) if line.startswith('vars'))
    for name, lines in given.items():
        if any(line[:2] in ('+ ', '- ') for line in lines):
            first, variables = plain[:last], plain[last:]
            for line in lines:
                if line == '- vars':
                    variables = []
                elif line.startswith('- '):
                    first = [old for old in first if old.split()[0] != line[2:]]
                else:
                    first.append(line[2:])
            lines = first+variables
        Path(name+'.ctl').write_text(''.join(line+'\n' for line in lines))
    return list(given)


# These hold the same numbers; what is calculated from the first is calculated from each
STORED_ALIKE = {'open grid.ctl': ['open reversed.ctl', 'open parts.ctl', 'open longnames.ctl']}

# Averages and the like are calculated point by point, or from whole sections that are read at once. The program
# chooses, unless it is told to do the one or the other.
ONE_BY_ONE = {'GA_SPATIAL_BATCH': 'off', 'GA_TIME_WORKERS': 'off', 'GA_NUM_THREADS': '1'}
AT_ONCE = {'GA_SPATIAL_BATCH': 'force', 'GA_NUM_THREADS': '4'}


def ways(part, opened):
    """In what ways the items of a section are asked: the command that opens the file, and the settings."""
    if part != 'calculations':
        return [(opened, {})]
    return [(opened, {}), (opened, ONE_BY_ONE), (opened, AT_ONCE), *((o, {}) for o in STORED_ALIKE.get(opened, []))]

SCRIPT = """* Gives the commands in a file, and says what each prints. Added in 2026. GPLv2; see COPYING.
function main(name)
  while (1)
    rc = read(name)
    if (sublin(rc,1) != 0); break; endif
    line = sublin(rc,2)
    if (substr(line,1,2) = '@ ')
      say line
    else
      line
      say result
    endif
  endwhile
  say '@ end'
return
"""


class Program:
    """A GrADS that is given commands. Its answers are texts."""

    def __init__(self, name, binary, environment, libraries, work, dummy):
        self.name, self.binary, self.work = name, str(binary), Path(work)
        table = self.work/('udpt-'+name)
        table.write_text('gxdisplay gxdummy %s\ngxprint drawn %s\n' % (dummy, self.work/'drawn.so'))
        variable = 'DYLD_LIBRARY_PATH' if sys.platform == 'darwin' else 'LD_LIBRARY_PATH'
        old = os.environ.get(variable)
        self.env = dict(os.environ, GAUDPT=str(table), **environment)
        self.env[variable] = ':'.join([str(p) for p in libraries]+([old] if old else []))
        for name in 'GA2UDXT', 'GAUDFT', 'GAUDXT', 'GADSET':
            self.env.pop(name, None)

    @classmethod
    def here(cls, build, work):
        plugins = Path(build)/'src'/'.libs'
        dummy = next(plugins.glob('libgxdummy.dylib'), plugins/'libgxdummy.so')
        scripts = REPO/'lib'/'scripts'
        libraries = [p for p in (os.environ.get('OPENGRADS_RUNTIME_LIBRARY_PATH'), plugins) if p]
        return cls('here', Path(build)/'src'/'grads',
                   {'GADDIR': str(REPO/'cola'/'data'), 'GASCRP': str(scripts), 'GA_ROOT': str(plugins),
                    'OPENGRADS_SCRIPTS': str(scripts), 'OPENGRADS_COLOR': '0', 'OPENGRADS_UPDATE_CHECK': '0',
                    'OPENGRADS_HISTORY': '0', 'GA_PROGRESS': 'off'}, libraries, work, dummy)

    @classmethod
    def original(cls, contents, work):
        """contents: the directory of this name in the archive of OpenGrADS 2.2.1.oga.1 for Linux"""
        contents = Path(contents).resolve()
        version = contents/'Linux'/'Versions'/'2.2.1.oga.1'/'x86_64'
        return cls('original', version/'grads',
                   {'GADDIR': str(contents/'Resources'/'SupportData'),
                    'GASCRP': str(contents/'Resources'/'Scripts')}, [version/'gex'], work, version/'gex'/'libgxdummy.so')

    def give(self, name, commands, settings):
        """Returns what it printed, and whether it came to the end of the commands."""
        path = self.work/('%s-%s.txt' % (self.name, name))
        path.write_text('\n'.join(commands)+'\n')
        try:
            run = subprocess.run([self.binary, '-bl', '-d', 'gxdummy', '-h', 'drawn', '-c',
                                  'run %s %s' % (self.work/'give.gs', path)],
                                 cwd=str(self.work), env=dict(self.env, **settings), stdin=subprocess.DEVNULL, timeout=600,
                                 stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        except subprocess.TimeoutExpired as late:
            return (late.stdout or b'').decode('latin1'), False
        text = run.stdout.decode('latin1')
        return text, '\n@ end' in text

    def answers(self, part, name, setup, items, settings={}, before=()):
        """The answer to each item, as a list of lines. What a program printed before it crashed can be lost, so that
        half of the items are asked at a time then, until the one that it was is alone. before: items asked first."""
        commands = []
        if part != 'pictures':
            commands = [c for one in (*setup, *before) for c in one.split(' ; ')]
        for n, item in enumerate(items):
            commands.append('@ %d' % n)
            if part == 'pictures':                           # each starts from the beginning
                commands += ['reinit', *setup]
            commands += item.split(' ; ')
            if part == 'pictures':
                commands.append('gxprint %s-%s-%d.svg' % (self.name, name, n))
        text, ended = self.give(name, commands, settings)
        if ended:
            given = re.split(r'(?:^|\n)@ (?=\d+\n|end)', text)[1:-1]
            if len(given) != len(items):
                raise SystemExit('%s gave %d answers to %d items of %s' % (self.name, len(given), len(items), setup))
            return [READ[part](self, answer.partition('\n')[2], '%s-%s-%d.svg' % (self.name, name, n))
                    for n, answer in enumerate(given)]
        if len(items) == 1:
            if self.name == 'here':
                print('CRASH:', ' ; '.join(setup), '>', items[0], '\n', text[-3000:], flush=True)
            return [['crashes']]
        half = len(items)//2
        first = self.answers(part, name, setup, items[:half], settings, before)
        if part == 'texts':
            before = [*before, *(item for item, answer in zip(items, first) if answer != ['crashes'])]
        return first+self.answers(part, name, setup, items[half:], settings, before)


# What is kept of an answer

FAILED = re.compile(r'(DISPLAY|DEFINE|Syntax|Operation|Data Request) [Ee]rror', re.S)


def numbers(program, text, picture):
    """How many values, how many of them missing, the least, the greatest, the mean, and one where each place counts
    differently, so that values in the wrong place are found as well."""
    found = re.search(r'Printing (Grid|Stations) --\s+(\d+) \w+\s+-- Undef = (\S+)', text)
    if found:
        count, undef, rows = int(found.group(2)), float(found.group(3)), text[found.end():].split('\n')[1:]
        if found.group(1) == 'Grid':
            values = [float(v) for row in rows for v in row.split()][:count]
        else:                                                # four letters of the station, and right after them its value
            values = [float(row[4:].split()[0]) for row in rows[:count]]
        if len(values) != count:
            return ['incomplete']
    else:
        found = re.search(r'Result value = (\S+)', text)
        if not found:
            return ['fails'] if FAILED.search(text) else ['nothing']
        undef, values = MISSING, [float(found.group(1))]
    valid = [(n, v) for n, v in enumerate(values) if abs(v-undef) > abs(undef)*1e-5]
    if not valid:
        return ['%d %d' % (len(values), len(values))]
    mean = sum(v for n, v in valid)/len(valid)
    mixed = sum(v*(n*7919 % 1009) for n, v in valid)/1009/len(valid)
    least, most = min(v for n, v in valid), max(v for n, v in valid)
    return ['%d %d %.6g %.6g %.6g %.6g' % (len(values), len(values)-len(valid), least, most, mean, mixed)]


def drawn(program, text, picture):
    """The lines that drawn.c wrote: what is drawn in each color."""
    path = program.work/picture
    if not path.exists():
        return ['fails']
    lines = path.read_text().splitlines()
    path.unlink()
    return (['fails'] if FAILED.search(text) else [])+lines


def said(program, text, picture):
    """The text itself, without the directory of the data."""
    text = text.replace(str(program.work)+'/', '')
    return [' '.join(line.split()) for line in text.split('\n') if line.strip()] or ['nothing']


READ = {'calculations': numbers, 'pictures': drawn, 'texts': said}


# When two answers are the same

NUMBER = re.compile(r'[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?')


def near(a, b, tolerance):
    return abs(a-b) <= tolerance


def same_numbers(a, b, asked):
    a, b = a[0].split(), b[0].split()
    if a == b or len(a) != len(b) or len(a) < 6:
        return a == b
    scale = max(abs(float(a[2])), abs(float(a[3])))
    return a[:2] == b[:2] and all(near(float(p), float(q), 2e-5*scale) for p, q in zip(a[2:], b[2:]))


def same_picture(a, b, asked):
    """In what is seen, a few dots may change their color: a line can fall on either side of the middle of one.
    Where a streamline ends hangs on the last digit, which is not the same on each kind of processor."""
    part = 2e-3 if 'gxout stream' in asked else 2e-5
    kinds = []
    for lines in a, b:
        kind = {}
        for line in lines:
            words = line.split()
            keys = {'line': 3, 'fill': 2, 'seen': 2}.get(words[0], len(words))
            kind[' '.join(words[:keys])] = [float(w) for w in words[keys:]]
        kinds.append({k: v for k, v in kind.items() if not v or v[0] > 0.01})
    a, b = kinds
    if a.keys() != b.keys():
        return False
    for key, p in a.items():
        q = b[key]
        if not p:
            continue
        if key.startswith('seen'):
            if not near(p[0], q[0], 6+0.005*p[0]):
                return False
            places = 0.05 if p[0] >= 200 else 100
        else:
            if not near(p[0], q[0], 0.002+part*p[0]):
                return False
            places = 0.002 if p[0] >= 1 else 0.02 if p[0] >= 0.1 else 100
        if not (near(p[1], q[1], places) and near(p[2], q[2], places)):
            return False
    return True


def same_text(a, b, asked):
    a, b = '\n'.join(a), '\n'.join(b)
    if a == b:
        return True
    if NUMBER.sub('#', a) != NUMBER.sub('#', b):
        return False
    return all(near(float(p), float(q), 1e-5*abs(float(p))+1e-12) for p, q in zip(NUMBER.findall(a), NUMBER.findall(b)))


SAME = {'calculations': same_numbers, 'pictures': same_picture, 'texts': same_text}


# The files

class Item:
    """A command, or several, and the answers to it."""
    def __init__(self, asked, original=None, here=None, why=''):
        self.asked, self.original, self.here, self.why = asked, original, here, why


def load(part):
    """A list of pairs: the commands that come first, and the items asked then."""
    sections, item = [], None
    for number, line in enumerate((HERE/(part+'.txt')).read_text().splitlines(), 1):
        mark, rest = line[:1], line[2:] if line[:1] in '@>!' else line[1:]
        if mark == '#' or not line:
            continue
        if mark == '@':
            sections.append((rest.split(' ; '), []))
        elif mark == '>':
            item = Item(rest, [], [])
            sections[-1][1].append(item)
        elif mark == '!':
            item.why = rest
        elif mark in ' -+':
            if mark != '+':
                item.original.append(rest)
            if mark != '-':
                item.here.append(rest)
        else:
            raise SystemExit('%s.txt, line %d: what is this?\n%s' % (part, number, line))
    return sections


def prepare(work):
    """Makes the data, the script, and the plug-in in the directory."""
    work = Path(work).resolve()
    os.chdir(str(work))
    make_data()
    make_descriptors()
    for path in [*(REPO/'pytests'/'data').glob('sdf/*.nc'), *(REPO/'pytests'/'data').glob('model*.*')]:
        shutil.copy(str(path), '.')
    (work/'give.gs').write_text(SCRIPT)
    shared = ['-dynamiclib', '-undefined', 'dynamic_lookup'] if sys.platform == 'darwin' else ['-shared', '-fPIC']
    subprocess.run([*os.environ.get('CC', 'cc').split(), '-O2', '-Wall', '-Werror', *shared, '-I', str(REPO/'cola'/'src'),
                    str(HERE/'drawn.c'), '-lm', '-o', str(work/'drawn.so')], check=True)
    return work


def workers():
    return concurrent.futures.ThreadPoolExecutor(min(4, os.cpu_count() or 1))


def main():
    if len(sys.argv) < 2 or not all(p in PARTS for p in sys.argv[2:]):
        raise SystemExit(__doc__)
    work = prepare(sys.argv[1])
    program = Program.here(os.environ.get('OPENGRADS_BUILD_ROOT') or REPO/'build', work)
    bad = 0
    for part in sys.argv[2:] or PARTS:
        jobs, asked, other = [], 0, 0
        with workers() as pool:
            for n, (setup, items) in enumerate(load(part)):
                for k, (opened, settings) in enumerate(ways(part, setup[0])):
                    how = ' '.join('%s=%s' % one for one in settings.items())
                    name = in_long_names if opened == 'open longnames.ctl' else str
                    first = [opened, *map(name, setup[1:])]
                    jobs.append((first, how, items, pool.submit(
                        program.answers, part, '%s%d-%d' % (part[0], n, k), first,
                        [name(item.asked) for item in items], settings)))
            for setup, how, items, job in jobs:
                for item, got in zip(items, job.result()):
                    asked += 1
                    other += item.original != item.here
                    if SAME[part](item.here, got, item.asked):
                        continue
                    bad += 1
                    if bad <= 40:
                        print('DIFFERENT, %s: %s > %s %s' % (part, ' ; '.join(setup), item.asked, how and '('+how+')'))
                        print('\n'.join(['  stored: '+line for line in item.here]+['  now:    '+line for line in got]),
                              flush=True)
        print('%s: %d asked, %d of them answered in another way by the original, which is meant' % (part, asked, other),
              flush=True)
    if bad:
        raise SystemExit('%d answers are not what they were. If they should be, see pytests/original/README.md.' % bad)


if __name__ == '__main__':
    main()
