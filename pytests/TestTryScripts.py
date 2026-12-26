#!/usr/bin/env python3
"""Verify the tool that runs scripts with two versions. Two small programs stand in for GrADS."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parent.parent
TOOL = ROOT/'release/try-scripts.py'
# Writes the pictures of a list beside the script: name, width, height, how the rows are
# written, and the points that are not white. The time is in the corner.
PROGRAM = '''#!%s
import struct, sys, zlib
from pathlib import Path
number = %d
def png(name, width, height, filters, points):
    rows = [bytearray(b'\\xff'*3*width) for _ in range(height)]
    for x, y, color in points: rows[y][3*x:3*x+3] = bytes([color]*3)
    raw, above = b'', bytearray(3*width)
    for y, row in enumerate(rows):
        kind = filters[y %% len(filters)]
        left = lambda x: row[x-3] if x>2 else 0
        corner = lambda x: above[x-3] if x>2 else 0
        def paeth(x):
            a, b, c = left(x), above[x], corner(x); p = a+b-c
            return min((abs(p-a), 0, a), (abs(p-b), 1, b), (abs(p-c), 2, c))[2]
        guess = {0: lambda x: 0, 1: left, 2: lambda x: above[x], 3: lambda x: (left(x)+above[x])//2, 4: paeth}[kind]
        raw += bytes([kind])+bytes((row[x]-guess(x)) & 255 for x in range(3*width))
        above = row
    part = lambda kind, data: struct.pack('>I', len(data))+kind+data+struct.pack('>I', zlib.crc32(kind+data))
    Path(name).write_bytes(b'\\x89PNG\\r\\n\\x1a\\n'+part(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0))+
                           part(b'IDAT', zlib.compress(raw))+part(b'IEND', b''))
assert sys.argv[1]=='-blxc' and sys.argv[2].startswith('run ')
print('version', number)
exec(Path(sys.argv[2][4:]).read_text())
sys.exit(99)
'''


class TryScripts(unittest.TestCase):
    def setUp(self):
        self.place = tempfile.TemporaryDirectory(prefix='try-scripts-')
        self.addCleanup(self.place.cleanup)
        self.root = Path(self.place.name)
        for number, name in enumerate(('old', 'new')):
            folder = self.root/('version '+name)
            folder.mkdir()
            (folder/'opengrads').write_text(PROGRAM % (sys.executable, number))
            (folder/'opengrads').chmod(0o755)
        (self.root/'mine').mkdir()

    def tool(self, *scripts, options=()):
        for name, text in scripts:
            (self.root/'mine'/name).write_text(text)
        process = subprocess.run([sys.executable, str(TOOL), 'version old', 'version new', *('mine/'+name for name, _ in scripts), *options],
                                 cwd=self.place.name, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
        return process.returncode, process.stdout

    def test_what_is_the_same(self):
        """However the rows are written, and whatever the time is."""
        (self.root/'mine/data.txt').write_text('7')
        (self.root/'mine/map.png').write_text('of my own')
        code, text = self.tool(('same.gs', '''
shade = int(Path('data.txt').read_text())
some = [(x, y, shade*x*y % 251) for x in range(40) for y in range(20)]
png('map.png', 100, 60, [0, 1, 2, 3, 4] if number else [4, 0, 3], some)
png('dated.png', 100, 60, [1], some+[(95, 59, number)])
Path('list.txt').write_text('1 2 3')
'''))
        self.assertEqual(code, 0, text)
        self.assertRegex(text, r'map\.png +the same\n')
        self.assertRegex(text, r'dated\.png +the same but for the time in the corner\n')
        self.assertRegex(text, r'list\.txt +the same\n')
        self.assertIn('No picture has changed.', text)
        self.assertNotIn('code', text)
        self.assertEqual((self.root/'mine/map.png').read_text(), 'of my own')
        self.assertEqual(sorted(p.name for p in (self.root/'trial/new/1-same').iterdir()), ['dated.png', 'list.txt', 'map.png'])
        self.assertEqual((self.root/'trial/old/1-same.txt').read_text(), 'version 0\n')

    def test_what_is_not(self):
        figures = self.root/'mine/figures'
        figures.mkdir()
        (figures/'one.png').write_text('of my own')
        code, text = self.tool(('point.gs', "png('figures/one.png', 100, 60, [2], [(30, 40+number, 0)])\npng('size.png', 100, 60+number, [0], [])\n"),
                               ('extra.gs', "png('extra%d.png' % number, 9, 9, [0], [])\nif number: sys.exit(3)\n"))
        self.assertEqual(code, 1, text)
        self.assertRegex(text, r'figures/one\.png +DIFFERENT: 2 of 6000 points, from 30,40 to 30,41\n')
        self.assertRegex(text, r'size\.png +DIFFERENT: 100 x 60 points before, 100 x 61 now\n')
        self.assertRegex(text, r'extra0\.png +ONLY BY THE OLD VERSION\n')
        self.assertRegex(text, r'extra1\.png +ONLY BY THE NEW VERSION\n')
        self.assertIn('the new version ended with the code 3', text)
        self.assertIn('5 changed.', text)
        self.assertEqual((figures/'one.png').read_text(), 'of my own')
        # again: the results of the first time go, but no other folder of this name
        self.assertEqual(self.tool(('same.gs', 'pass\n'))[0], 0)
        self.assertFalse((self.root/'trial/old/1-point').exists())
        for name in 'old', 'new':
            (self.root/'trial'/name).rename(self.root/'trial'/(name+'er'))
        code, text = self.tool(('same.gs', 'pass\n'))
        self.assertNotEqual(code, 0)
        self.assertIn('is something else', text)
        self.assertTrue((self.root/'trial/older').is_dir())

    def test_crashes(self):
        """A crash of both versions is no success, and one of only one is a change."""
        crash = "import os\npng('first.png', 9, 9, [0], [])\nsys.stdout.flush()\n%sos.kill(os.getpid(), 11)\n"
        code, text = self.tool(('both.gs', crash % ''), ('good.gs', "png('a.png', 9, 9, [0], [])\n"))
        self.assertEqual(code, 1, text)
        self.assertIn('the old version CRASHED with the code -11', text)
        self.assertIn('1 of 2 scripts crashed with both versions', text)
        self.assertNotIn('changed.', text)
        code, text = self.tool(('one.gs', crash % 'if number: '))
        self.assertEqual(code, 1, text)
        self.assertIn('the new version CRASHED with the code -11', text)
        self.assertIn('the old version ended with the code 99', text)
        self.assertIn('1 changed.', text)

    def test_programs_stay_programs(self):
        """What a script runs with ! is a copy as well."""
        tool = self.root/'mine/helper.sh'
        tool.write_text('#!/bin/sh\necho made > made.txt\n')
        tool.chmod(0o555)
        code, text = self.tool(('runs.gs', "import os, subprocess\nsubprocess.run(['./helper.sh'], check=True)\nassert os.access('helper.sh', os.W_OK)\n"))
        self.assertEqual(code, 0, text)
        self.assertRegex(text, r'made\.txt +the same')
        self.assertEqual(tool.stat().st_mode & 0o777, 0o555)

    def test_your_files_stay(self):
        """Whatever a script does to the files beside it, and to those in folders and behind links."""
        mine, away = self.root/'mine', self.root/'away'
        (mine/'out/deep').mkdir(parents=True)
        (mine/'.git').mkdir()
        away.mkdir()
        names = ['result.nc', 'data.txt', 'out/result.nc', 'out/deep/only.dat', 'gone.txt', 'linked/there.nc', 'one.nc', '.git/config']
        (mine/'linked').symlink_to(away)
        (mine/'up').symlink_to(mine)
        for name in names[:-2]+names[-1:]:
            (mine/name).write_text('of my own')
        (away/'one.nc').write_text('of my own')
        (mine/'one.nc').symlink_to(away/'one.nc')
        (mine/'data.txt').chmod(0o444)
        before = {name: ((mine/name).read_text(), (mine/name).stat().st_mtime_ns) for name in names}
        code, text = self.tool(('writes.gs', """
assert Path('data.txt').read_text() == 'of my own' and not Path('.git').exists() and not Path('up').exists()
for name in 'result.nc', 'out/result.nc', 'linked/there.nc', 'one.nc', 'new.nc': Path(name).write_text('%d' % number)
Path('gone.txt').unlink()
"""))
        self.assertEqual({name: ((mine/name).read_text(), (mine/name).stat().st_mtime_ns) for name in names}, before)
        self.assertEqual(sorted(str(p.relative_to(self.root/'trial/new/1-writes')) for p in (self.root/'trial/new/1-writes').rglob('*') if p.is_file()),
                         ['linked/there.nc', 'new.nc', 'one.nc', 'out/result.nc', 'result.nc'])
        self.assertFalse((self.root/'trial/new/1-writes/out/deep').exists())
        self.assertRegex(text, r'result\.nc +not the same file, please look at both')
        self.assertEqual(code, 0, text)

    def test_large_files(self):
        """They are not copied without asking, and used themselves if they are named."""
        with open(str(self.root/'mine/large.dat'), 'wb') as large:
            large.truncate(1200000000)                      # takes no room on the disk
        script = ('large.gs', "assert Path('large.dat').is_symlink() and Path('large.dat').stat().st_size == 1200000000\npng('a.png', 9, 9, [0], [])\n")
        code, text = self.tool(script)
        self.assertNotEqual(code, 0)
        self.assertIn('--link large.dat', text)
        self.assertFalse((self.root/'trial').exists())
        code, text = self.tool(script, options=['--link', 'large.dat'])
        self.assertEqual(code, 0, text)
        self.assertRegex(text, r'a\.png +the same')
        self.assertTrue((self.root/'mine/large.dat').is_file())

    def test_what_is_missing(self):
        for arguments, said in ((['nowhere', 'version new', 'a.gs'], 'There is no opengrads'), (['version old', 'version new', 'a.gs'], 'There is no script')):
            process = subprocess.run([sys.executable, str(TOOL)]+arguments, cwd=self.place.name,
                                     stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
            self.assertNotEqual(process.returncode, 0)
            self.assertIn(said, process.stdout)


if __name__ == '__main__':
    unittest.main()
