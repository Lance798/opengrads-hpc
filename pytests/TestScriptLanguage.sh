#!/usr/bin/env bash
# Script language regression, added in 2026. GPLv2; see COPYING.
#
# What a script used to get wrong without a word, or crash on: names of array
# variables longer than 16 characters, a last line without a line end, tabs,
# empty scripts, commands without their argument, math_format and math_acosh,
# the text that read() and write() return, script folders with a blank in
# their name, and function calls with several arguments within another call.
set -euo pipefail
repo_root="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_root="${OPENGRADS_BUILD_ROOT:-$repo_root/build}"
launcher="${OPENGRADS_LAUNCHER:-$repo_root/opengrads}"
test_root="$(mktemp -d /tmp/opengrads-script-language.XXXXXX)"
trap 'rm -rf -- "$test_root"' EXIT
cat > "$test_root/check.py" <<'PY'
import math
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
import unittest

LAUNCHER, BUILD, ROOT = sys.argv[1:4]


class Scripts(unittest.TestCase):
    def setUp(self):
        self.folder = Path(tempfile.mkdtemp(dir=ROOT))

    def grads(self, commands, *options, **settings):
        env = dict(os.environ, HOME=str(self.folder), OPENGRADS_BUILD_ROOT=BUILD, OPENGRADS_COLOR='0',
                   OPENGRADS_UPDATE_CHECK='0', OPENGRADS_HISTORY='0', **settings)
        run = subprocess.run([LAUNCHER, '-bl', '-d', 'gxdummy', '-h', 'gxdummy', *options], input=commands.encode(),
                             cwd=str(self.folder), env=env, timeout=60,
                             stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        text = run.stdout.decode('latin1')
        self.assertEqual(run.returncode, 0, text)
        return text

    def script(self, text, args='', **settings):
        """The lines that a script says, between two marks around it."""
        (self.folder/'test.gs').write_bytes(text.encode('latin1'))
        text = self.grads('q undef\nrun test.gs '+args+'\nq undef\nquit\n', **settings)
        lines = text.split('Output undef value')[1].splitlines()[1:]
        return [line for line in lines if line.strip() and not line.startswith('ga-> ')]

    def test_long_names(self):
        """Names keep their whole length once their parts have been filled in."""
        said = self.script("""id=202301010010
temp.id=5
id=202301010019
temp.id=7
id=202301010010
say temp.id
name='with a blank, and a comma'
_all.name.id=9
other='with a blank, and a commb'
_all.other.id=8
say _all.name.id' '_all.other.id
say nothing.name.id
""")
        self.assertEqual(said, ['5', '9 8', 'nothing.with a blank, and a comma.202301010010'])
        said = self.script("""k='x'
i=1
while(i<9);k=k''k;i=i+1;endwhile
k=substr(k,1,250)
a.k=3
say 'kept 'a.k
k=k'yyyyyyyyyy'
a.k=4
say 'not reached'
""")
        self.assertEqual(said[0], 'kept 3')
        self.assertIn('longer than 255 characters', '\n'.join(said))
        self.assertNotIn('not reached', '\n'.join(said))

    def test_last_line_without_line_end(self):
        self.assertEqual(self.script("say 'first'\nsay 'last'"), ['first', 'last'])
        self.assertEqual(self.script("say f(2)\nfunction f(x)\nreturn(x*3)"), ['6'])
        self.assertEqual(self.script("if(1)\nsay 'in'\nendif"), ['in'])

    def test_tabs(self):
        """A tab is a blank, but not inside quotes."""
        said = self.script("function main(args)\n\ti\t=\t1\n\twhile\t(i<=2)\n\t\tif\t(i=2)\n\t\t\tsay 'two\t'i\n"
                           "\t\telse\n\t\t\tsay\t'one 'i\n\t\tendif\n\t\ti=i+1\n\tendwhile\n\tsay\tadd(1,\t2)\nreturn\n"
                           "\nfunction\tadd(a,\tb)\n\treturn\ta+b\n")
        self.assertEqual(said, ['one 1', 'two\t2', '3'])

    def test_nothing_to_run(self):
        for text in ('', '\n', '* only a comment\n', '* only a comment', '\n\n   \n'):
            with self.subTest(text=text):
                self.script(text)

    def test_missing_arguments(self):
        for text in ('pull\n', 'if\nendif\n', 'while\nendwhile\n', 'if ()\nendif\n'):
            with self.subTest(text=text):
                self.script("say 'started'\n"+text)

    def test_stray_break(self):
        """The message says that it is ignored, so the script goes on."""
        for word in ('break', 'continue'):
            said = self.script("say 'one'\n"+word+"\nsay 'two'\n")
            self.assertEqual([line for line in said if line in ('one', 'two')], ['one', 'two'], said)

    def test_numbers(self):
        said = self.script("say math_acosh(2)\nsay math_format('%d',5)\nsay math_format('%5.2f',3.14159)\n"
                           "say math_format('%03i',7)\nsay math_format('%x',255)\nsay math_format('%.1f%%',12.34)\n"
                           "say math_format('t%2.0fh',6)\nsay math_format('%d',-2.6)\nsay math_format('%ld',5)\n")
        self.assertAlmostEqual(float(said[0]), math.acosh(2), places=5)
        self.assertEqual(said[1:], ['5', ' 3.14', '007', 'ff', '12.3%', 't 6h', '-3', '5'])
        self.assertIn('math_format', '\n'.join(self.script("say math_format('%s',5)\nsay 'not reached'\n")))
        # more than an integer holds, and more characters than there was room for
        said = self.script("say math_format('%d',1e20)\nsay math_format('%d',-9.99e33)\nsay math_format('%x',-1)\n"
                           "say math_format('%.3d',5)\nsay math_format('%.2f',1e25)\n")
        self.assertEqual(said, ['100000000000000000000', '%.0f' % -9.99e33, 'f'*16, '005', '%.2f' % 1e25])

    def test_calls_within_calls(self):
        text = self.script("""function main(args)
r='one two three'
say subwrd(sublin(r,1),2)
say 'a, 'subwrd(sublin(r,1),2)', b'subwrd(sublin(r,1),3)', (c'
say f(f(2,3),f(math_mod(7,4),(1+1)*2))
say subwrd(substr('(x, y) z',5,4),2)subwrd('p, q)',2)
i=2
if(subwrd(sublin(r,1),i)='two' & math_int(math_pow(2,3))=8)
say 'nested in if'
endif
return
function f(a,b)
return(a*10+b)
""")
        self.assertEqual(text, ['two', 'a, two, bthree, (c', '264', 'zq)', 'nested in if'])

    def test_read_and_write(self):
        """The status is a line, the record is the next one, and nothing follows them."""
        said = self.script("""rc=write('out.txt','a line')
say '['rc']'
rc=close('out.txt')
rec=read('out.txt')
say '['rec']'
rec=read('out.txt')
say '['rec']'
rec=read('absent.txt')
say '['rec']'
""")
        self.assertEqual(said, ['[0', ']', '[0', 'a line', ']', '[2', ']', '[1', ']'])

    def test_long_records(self):
        """read gives all of a line, however long."""
        (self.folder/'long.txt').write_text('a'*300+'\n'+'b'*20000+'\n'+'c'*3596+'\n'+'d'*3597)
        said = self.script("while(1)\n rec=read('long.txt')\n if(sublin(rec,1)!=0);break;endif\n rec=sublin(rec,2)\n"
                           " say substr(rec,1,1)' 'math_strlen(rec)\nendwhile\n")
        self.assertEqual(said, ['a 300', 'b 20000', 'c 3596', 'd 3597'])

    def test_pull(self):
        (self.folder/'ask.gs').write_text("pull a\nsay math_strlen(a)\npull b\nsay '['b']'\n")
        for n in 2000, 4500, 20000:
            self.assertIn('\n%d\n[next one]\n' % n, self.grads('run ask.gs\n'+'x'*n+'\nnext one\nquit\n'))
        self.assertIn('\n5\n[last]\n', self.grads('run ask.gs\nfirst\r\nlast'))
        # what follows is for the command line again
        self.assertRegex(self.grads('run ask.gs\none\ntwo\nset undef 77\nquit\n'), 'undef value is set to +77')

    def test_exec(self):
        """Commands from a file: long lines, long names, arguments, and a last line without its end."""
        levels = ' '.join('%.3f' % (n*0.013) for n in range(150))
        folder = self.folder/('a folder with a long name'.replace(' ', '-')*3)
        folder.mkdir()
        (folder/'commands').write_text('* &0\nset clevs '+levels+'\nset undef &1&1\r\nset undef 3')
        text = self.grads('exec %s/commands one 12\nexec ~/%s/commands ~two words~ 7\nq undef\nquit\n'
                          % (folder, folder.name))
        self.assertEqual(text.count('Number of clevs = 150'), 2, text)
        values = [float(value) for value in re.findall(r'Output undef value is set to +(\S+)', text)]
        self.assertEqual(values, [1212, 3, 77, 3, 3], text)
        (folder/'one').write_text('set undef 5')
        text = self.grads('exec %s/one ~/data\nexec %s/one %s\nexec absent\nq undef\nquit\n' % (folder, folder, '&0 '*200))
        self.assertEqual(text.count('EOF EXECuting'), 2, text)
        self.assertIn("Can't open file", text)

    def test_folder_of_the_same_name(self):
        (self.folder/'plot').mkdir()
        (self.folder/'plot.gs').write_text("say 'the script'\n")
        self.assertIn('\nthe script\n', self.grads('run plot\nquit\n'))

    def test_script_folders(self):
        """Folders on GASCRP; a backslash keeps a blank or a comma in a name."""
        folders = [self.folder/'one', self.folder/'My own, new scripts']
        for folder in folders:
            folder.mkdir()
        (folders[1]/'mine.gs').write_text("rc=gsfallow('on')\nsay 'mine says 'twice(4)\n")
        (folders[1]/'twice.gsf').write_text('function twice(n)\nreturn(n*2)\n')
        name = str(folders[1])
        for character in ' ,':
            name = name.replace(character, '\\'+character)
        for separator in ' ', ':', ';', ',':
            with self.subTest(separator=separator):
                text = self.grads('run mine.gs\nmine\nquit\n', GASCRP=str(folders[0])+separator+name)
                self.assertEqual(text.count('\nmine says 8\n'), 2, text)

    def test_interpolation_functions(self):
        """zinterp is linear in height, pinterp in the logarithm of the pressure."""
        def height(k, j, i):
            return 100+20*i-10*j+k*(900+15*j)
        values = [300-0.0065*height(k, j, i) for k in range(8) for j in range(3) for i in range(4)]
        values += [height(k, j, i) for k in range(8) for j in range(3) for i in range(4)]
        (self.folder/'a.dat').write_bytes(struct.pack('<%df' % len(values), *values))
        (self.folder/'a.ctl').write_text(
            'dset ^a.dat\noptions little_endian\nundef -999\nxdef 4 linear 0 1\nydef 3 linear 0 1\n'
            'zdef 8 levels 1000 900 800 700 600 500 400 300\ntdef 1 linear 00z01jan2020 1hr\n'
            'vars 2\nt 8 99 t\nh 8 99 h\nendvars\n')
        said = ' '.join(self.script("""rc=gsfallow('on')
'open a.ctl'
'set gxout print'
'set prnopts %.3f 12 1'
name=zinterp('t','h',2500)
'd 'name
say sublin(result,2)
name=pinterp('h','lev',650)
'd 'name
say sublin(result,2)
"""))
        numbers = [float(number) for number in re.findall(r'-?[0-9]+\.[0-9]{3}', said)]
        part = math.log(700/650)/math.log(700/600)
        wanted = [300-0.0065*2500]*12+[(1-part)*height(3, j, i)+part*height(4, j, i) for j in range(3) for i in range(4)]
        self.assertEqual(len(numbers), 24, said)
        for got, want in zip(numbers, wanted):
            self.assertAlmostEqual(got, want, delta=0.01)

    def test_commands_by_number(self):
        """history and repeat with numbers that are not there: a message, and the session goes on."""
        for wrong in ('repeat 12', 'repeat -30', 'repeat 12 14', 'repeat -1', 'history 12', 'history -30', 'history 30 40',
                      'history -30 out.gs', 'history /nosuch/out.gs', 'repeat out.gs'):
            with self.subTest(command=wrong):
                text = self.grads('set undef 3\nset undef 4\n'+wrong+'\nq undef\nquit\n')
                self.assertRegex(text, 'Repeat Error|History Error')
                self.assertRegex(text, 'undef value is set to +4')
        self.assertFalse((self.folder/'out.gs').exists())
        text = self.grads('repeat\nrepeat 1\nhistory\nq undef\nquit\n')            # nothing to repeat yet
        self.assertIn('[3] history', text)
        text = self.grads('set undef 3\nset undef 4\nrepeat 1\nq undef\nrepeat -4\nq undef\nrepeat 1 2\nq undef\n'
                          'history 1 2\nhistory 2 2 out.gs\nquit\n')
        self.assertEqual([float(value) for value in re.findall(r'Output undef value is set to +(\S+)', text)][-3:], [3, 4, 4], text)
        self.assertRegex(text, r'\[1\] set undef 3\n +\[2\] set undef 4')
        self.assertEqual((self.folder/'out.gs').read_text(), "'set undef 4'\n")

    def test_end_of_the_commands(self):
        """Commands from a pipe or a file may end without a quit, with and without line editing."""
        for options in (), ('-E',):
            for commands in 'q undef\n', 'q undef':
                with self.subTest(options=options, commands=commands):
                    self.assertIn('Output undef value', self.grads(commands, *options))

    def test_long_commands(self):
        """A line longer than the limit is refused, not cut off or written over other data."""
        for options in (), ('-E',):
            with self.subTest(options=options):
                text = self.grads('set undef 1'+' '*4000+'\nq undef\nset undef 2'+' '*20000+'\nq undef\n', *options)
                values = [float(value) for value in re.findall(r'Output undef value is set to +(\S+)', text)]
                self.assertEqual(values, [1, 1, 1], text[-3000:])      # the first SET says it as well
                self.assertIn('Command too long', text)


unittest.main(argv=['TestScriptLanguage'])
PY
python3 "$test_root/check.py" "$launcher" "$build_root" "$test_root"
