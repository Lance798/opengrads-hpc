#!/usr/bin/env bash
# The commands around set and query: files, clear, undo, gxprint and its options, disable,
# pdefwrite, and scripts that run themselves. GPLv2; see COPYING.
set -euo pipefail
repo_root="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_root="${OPENGRADS_BUILD_ROOT:-$repo_root/build}"
launcher="${OPENGRADS_LAUNCHER:-$repo_root/opengrads}"
test_root="$(mktemp -d /tmp/opengrads-commands.XXXXXX)"
trap 'rm -rf -- "$test_root"' EXIT
python3 - "$launcher" "$build_root" "$test_root" <<'PY'
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

launcher,build,directory=sys.argv[1:]
root=Path(directory)
values=[10*y+x+z+t for t in range(4) for z in range(3) for y in range(5) for x in range(6)]
(root/'data.dat').write_bytes(struct.pack('<%df'%len(values),*values))
def descriptor(name,x='6 linear 100 1',y='5 linear 10 1',more='',data='data.dat'):
    (root/name).write_text('dset ^'+data+'\noptions little_endian\nundef -9999\nxdef '+x+'\nydef '+y+'\n'+more+
                           'zdef 3 levels 1000 850 500\ntdef 4 linear 00z01jan2000 6hr\nvars 1\nq 3 99 Fixture\nendvars\n')
    return name
descriptor('one.ctl'); descriptor('two.ctl'); descriptor('profile.ctl','1 linear 100 1')
env=dict(os.environ,OPENGRADS_BUILD_ROOT=build,OPENGRADS_COLOR='0',OPENGRADS_HISTORY='0')

def run(*commands,printer='gxdummy'):
    """What is printed for each of the commands"""
    p=subprocess.run([launcher,'-bl','-d','gxdummy','-h',printer],input='\n'.join(commands+('quit','')),
                     universal_newlines=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,env=env,cwd=directory,timeout=120)
    assert p.returncode==0 and 'GX Package Terminated' in p.stdout,p.stdout[-3000:]
    out=[part.partition('\n')[2] for part in re.split(r'^ga-> ',p.stdout,flags=re.M)[1:]]
    assert len(out)==len(commands)+1,(len(out),p.stdout[-3000:])
    return out[:-1]

# What needs a file says which command it is, whatever short name was typed
commands={'d q':'DISPLAY','display q':'DISPLAY','a=1':'DEFINE','define a=1':'DEFINE','undefine a':'UNDEFINE','coll 1 q':'COLLECT',
          'modify a seasonal':'MODIFY','pdefwrite x':'PDEFWRITE'}
for (command,name),said in zip(commands.items(),run(*commands)): assert name+' error:  no file open yet' in said,(command,said)

# Files are closed from the last; the default file, if it was the one, becomes the first
out=run('close 1','open one.ctl','open two.ctl','open one.ctl','set dfile 3','close 2','close x','close','close 3','q dims','close 2','close 1','q files','d q',
        'open profile.ctl','q dims')
assert 'Only last' in out[0] and 'Only last' in out[5] and 'Invalid file number' in out[6] and 'Missing file number' in out[7],out
assert 'File 3 has been closed' in out[8] and 'Default file number is: 1' in out[9] and 'File 1 has been closed' in out[11],out
assert 'No files open' in out[12] and 'no file open yet' in out[13] and 'LEV set to 1000 500' in out[14] and 'Z is varying' in out[15],out
out=run('open one.ctl','a=q','open two.ctl','set t 3','reinit','q files','q define','open one.ctl','set t 3','set clevs 1 2','reset','q dims','q files')
assert 'All files closed' in out[4] and 'No files open' in out[5] and 'T is fixed     Time = 00Z01JAN2000' in out[11] and 'one.ctl' in out[12],out

# clear and its options. Clear Canvas draws again with the levels that were set, the others do not
def after(clear): return run('open one.ctl','set gxout shaded','set line 7 2 5','set loopincr 3','set clevs 11 14','d q',clear,'d q')
assert [('clevs' in after(clear)[-1]) for clear in ('clear','c','clear norset','cc','clear canvas','x')]==[False]*3+[True]*3
for clear in ('clear foo','clear button','clear button x','clear rband','clear dropmenu'): assert 'on clear command' in after(clear)[6],clear
for clear in ('cc 1','x 1','clear canvas 1'): assert 'Clear Canvas takes no arguments' in after(clear)[6],clear
for clear in ('clear norset','clear events','clear graphics','clear hbuff','clear button 1','clear rband 1','clear dropmenu 1','clear sdfwrite','clear mask',
              'clear shp','clear canvas','cc','x','c','C'): assert after(clear)[6].strip()=='',(clear,after(clear)[6])
out=run('open one.ctl','set undo off','undo','set undo 3','d q','d q+1','undo 0','undo x','undo','undo 5','undo')[1:]
assert 'undo is off' in out[1] and all('positive integer' in o for o in out[5:7]) and 'Undid 1 step; 1 more' in out[7],out
assert 'Undid 1 step; 0 more' in out[8] and 'Nothing to undo' in out[9],out
out=run('screen','screen zz 1','screen save','screen save x')
assert ['Missing keyword' in out[0],'Unknown keyword' in out[1],'Missing screen number' in out[2],'Invalid screen number' in out[3]]==[True]*4,out

# A command in capital letters, with blanks in front; and one that there is none
out=run('open one.ctl','  D Q','SET GXOUT FWRITE','set fwrite out.dat','d q','DISABLE FWRITE','q fwrite','nosuch thing','disable','disable zz')
assert 'Contouring' in out[1] and 'FWrite file is closed' in out[6] and (root/'out.dat').stat().st_size==4*30,out
assert 'Unknown command: nosuch' in out[7] and 'Missing keyword' in out[8] and 'Invalid keyword' in out[9],out

# gxprint: the format by the name or by the option, sizes, images, and what is wrong
def png(name): return struct.unpack('>II',(root/name).read_bytes()[16:24])
library=Path(build,'src/.libs/libgxpCairo.so')
if library.exists():
    kinds={'a.png':b'\x89PNG','b.PNG':b'\x89PNG','c.pdf':b'%PDF','d.ps':b'%!PS','e.eps':b'%!PS','f.svg':b'<?xml'}
    out=run('open one.ctl','d q',*('gxprint '+name for name in kinds),'gxprint g.xyz png x300 y200','printim h.png x200 white','gxprint','gxprint noformat',
            'gxprint .png','gxprint i.pdf x300 y200 -b a.png','gxprint j.png zz -t -e','gxprint k.png -b nosuch.png','gxprint l.png -b h.png x200 -f','gxprint nodir/m.png',printer='Cairo')
    for (name,begin),said in zip(kinds.items(),out[2:]):
        assert (root/name).read_bytes().startswith(begin) and 'Created %s file %s'%(name.split('.')[1].upper(),name) in said,(name,said)
    rest=out[2+len(kinds):]
    assert png('g.xyz')==(300,200) and png('h.png')==(200,155) and png('a.png')==(800,618),rest    # one size gives the other
    assert 'missing output file name' in rest[2] and 'Unable to determine output format' in rest[3] and 'Unable to determine output format' in rest[4],rest
    assert 'Image size specifications are incompatible with the PDF' in rest[5] and 'images are incompatible with the PDF' in rest[5] and 'Created PDF' in rest[5],rest
    assert 'Invalid option' in rest[6] and 'Invalid transparent color number' in rest[6] and 'Created PNG' in rest[6],rest
    assert 'background image' in rest[7] and not (root/'k.png').exists(),rest
    assert 'Foreground image file name not provided' in rest[8] and '; bgImage = h.png' in rest[8] and 'Created' not in rest[9],rest
    # A size is a number above 0, and nothing behind it.  Another one is told, and is as if it were not there
    out=run('open one.ctl','d q','gxprint n0.png x0','gxprint n1.png x-100','gxprint n2.png y300px','gxprint n3.png y0 x200',printer='Cairo')
    assert all('Invalid %s option; ignored'%letter in o for letter,o in zip('xxyy',out[2:])),out
    assert [png('n%d.png'%i) for i in range(4)]==[(800,618)]*3+[(200,155)],out

# pdefwrite writes the coordinates that pdef has made, for pdef bilin, which gives the same grid
pdef='pdef 6 5 lcc 11 102 3 3 5 20 100 100000 100000\n'
descriptor('lcc.ctl','8 linear 100 0.5','8 linear 10 0.4',pdef)
out=run('open one.ctl','pdefwrite x','close 1','open lcc.ctl','pdefwrite','pdefwrite nodir/x','pdefwrite Weights.dat')
assert 'does not use PDEF' in out[1] and 'name of output file is missing' in out[4] and 'failed to open' in out[5],out
line=re.search(r'^pdef 6 5 bilin stream binary-(little|big) \^Weights\.dat$',out[6],re.M)
assert line and (root/'Weights.dat').stat().st_size==3*4*64,out
descriptor('again.ctl','8 linear 100 0.5','8 linear 10 0.4',line.group(0)+'\n')
shown=[run('open '+name,'set gxout print','set prnopts %.5g 8 1','d q')[-1] for name in ('lcc.ctl','again.ctl')]
assert shown[0]==shown[1] and shown[0].count('\n')>8,shown

# Scripts that run themselves, lists of commands that do, a function without an end, and a script for
# each display that displays something: none of them takes the program down
(root/'self.gs').write_text("say 'again'\n'run self.gs'\nreturn\n")
(root/'self.exec').write_text("set t 1\nexec self.exec\n")
(root/'deep.gs').write_text("say f(1)\nfunction f(x)\nreturn f(x+1)\n")
(root/'fine.gs').write_text("function main(args)\nsay f(args,1)\nreturn\nfunction f(n,x)\n  if (x<n)\n    return f(n,x+1)\n  endif\nreturn x\n")
(root/'each.gs').write_text("say 'before'\n'd q+100'\nreturn\n")
out=run('open one.ctl','run self.gs','d q','exec self.exec','d q','run deep.gs','run fine.gs 1500','set imprun each.gs','d q','set imprun off','d q')
assert out[1].count('again')==100 and 'Does a script run itself?' in out[1],out[1][-500:]
assert 'Does a script run itself?' in out[3] and 'Does one call itself without an end?' in out[5] and out[5].count('Error occurred')<5,out[5]
assert out[6].strip()=='1500' and out[8].count('before')==1 and all('Contouring' in out[i] for i in (2,4,8,10)),out
PY
printf '%s\n' '--> Commands: files, clear, undo, screen, gxprint, disable, pdefwrite, and scripts that run themselves - passed'
