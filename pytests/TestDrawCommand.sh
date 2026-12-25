#!/usr/bin/env bash
# The draw command: a mistake leaves the picture as it is, lines of a title, places of a string,
# and shapes of a shapefile. GPLv2; see COPYING.
set -euo pipefail
repo_root="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_root="${OPENGRADS_BUILD_ROOT:-$repo_root/build}"
launcher="${OPENGRADS_LAUNCHER:-$repo_root/opengrads}"
test_root="$(mktemp -d /tmp/opengrads-draw.XXXXXX)"
trap 'rm -rf -- "$test_root"' EXIT
if ! find "$build_root/src/.libs" -maxdepth 1 -name 'libgxpCairo*' -print -quit | grep -q .; then
  printf 'The draw command: skipped, as this build has no Cairo\n'
  exit 0
fi
python3 - "$launcher" "$build_root" "$test_root" <<'PY'
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

launcher,build,directory=sys.argv[1:]
root=Path(directory)
values=[10*y+x for y in range(5) for x in range(6)]
(root/'data.dat').write_bytes(struct.pack('<%df'%len(values),*values))
(root/'data.ctl').write_text('dset ^data.dat\noptions little_endian\nundef -9999\nxdef 6 linear 100 10\nydef 5 linear 0 10\n'
                             'zdef 1 levels 1000\ntdef 1 linear 00z01jan2000 6hr\nvars 1\nq 0 99 Fixture\nendvars\n')
env=dict(os.environ,OPENGRADS_BUILD_ROOT=build,OPENGRADS_COLOR='0',OPENGRADS_HISTORY='0')
scale=('open data.ctl','set grads off','set timelab off','set clevs 100','d q')

def pictures(*scenes):
    """For each list of commands what is printed for the last of them, and the picture"""
    commands=[]; ends=[]
    for i,scene in enumerate(scenes):
        commands+=['reinit',*scene]; ends.append(len(commands)); commands.append('gxprint %d.svg white'%i)
    p=subprocess.run([launcher,'-bl','-d','gxdummy','-h','Cairo'],input='\n'.join(commands+['quit','']),
                     universal_newlines=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,env=env,cwd=directory,timeout=120)
    assert p.returncode==0 and 'GX Package Terminated' in p.stdout,p.stdout[-3000:]
    out=[part.partition('\n')[2] for part in re.split(r'^ga-> ',p.stdout,flags=re.M)[1:]]
    assert len(out)==len(commands)+1,(len(out),p.stdout[-3000:])
    # the picture without the names that Cairo gives to its parts
    return [(out[end-1].strip(),re.sub(r'(id="|#)[\w-]+','',(root/('%d.svg'%i)).read_text())) for i,end in enumerate(ends)]

# With a mistake nothing is drawn, whatever was right before it
mistakes={'draw line 1 1 5 5 6':'Missing Y coordinate','draw line 1 1 5 5 x 6':'Invalid LINE coordinate','draw line x':'Syntax is DRAW LINE',
    'draw rec 5 5 1 1':'Syntax is DRAW REC xlo','draw rec 1 1 5':'Syntax is DRAW REC xlo','draw recf 1 1 5 x':'Syntax is DRAW RECF',
    'draw polyf 1 1 5 5':'Syntax is DRAW POLYF','draw polyf 1 1 5 5 5 x':'Invalid polyf coordinate','draw mark 3 5 5':'Syntax is DRAW MARK',
    'draw wxsym 44 5 5 1':'Syntax is DRAW WXSYM','draw wxsym 5 5 5 1 red':'Syntax is DRAW WXSYM','draw string 5 5':'Syntax is DRAW STRING',
    'draw string 5 x Text':'Syntax is DRAW STRING','draw title':'Missing character string','draw':'Missing operand','draw circle 5 5':'Invalid operand',
    'draw button 1 5 5 1':'Syntax is DRAW BUTTON','draw dropmenu 1 5':'Syntax is DRAW DROPMENU'}
shapes=re.search('^#define USESHP 1$',Path(build,'src/config.h').read_text(),re.M)
mistakes['draw shp'] = 'Syntax is DRAW SHP' if shapes else 'does not support drawing shapefiles'
empty,*shown=pictures(scale,*(scale+(command,) for command in mistakes))
for (command,said),(told,picture) in zip(mistakes.items(),shown): assert said in told and picture==empty[1],(command,told)

# What is right is drawn: the same in other words, and capitals count for texts only
def same(one,other):
    (a,b),(c,d)=pictures(scale+one,scale+other)
    assert b==d and b!=empty[1] and a==c=='',(one,other,a,c)
same(('draw line 1 1 5 5 6 2',),('DRAW Line 1.0 1 5e0 5 6 +2',))
same(('draw polyf 1 1 5 1 3 4',),('DRAW POLYF 1 1 5 1 3 4 1 1',))
same(('draw title Of two\\  lines',),('draw title Of two\\lines',))
same(('set string 1 c 4 0','set strsiz 0.2 0.25','draw string 5 4 Text'),('set strsiz 0.2 0.25','set string 1 c 4 0','DRAW STRING 5.0 4e0 Text'))
a,b,c=pictures(*(scale+('draw title '+text,) for text in ('one\\two\\three','one\\two','ONE\\two')))
assert len({a[1],b[1],c[1]})==3

# All shapes of a file, by numbers that go beyond the last as well, and what comes outside of the frame after
# them, which was cut off then. A number that no shape has is told.
if shapes:
    pictures(scale+('set gxout shp','set shp -ln contours','set clevs 12 25 38','d q'))
    # one ring that is open, and goes around the date line
    ring=[(170,-10),(170,20),(200,20),(200,-10)]; box=(170,-10,200,20)
    record=struct.pack('<i4d2ii',5,*box,1,len(ring),0)+b''.join(struct.pack('<2d',*p) for p in ring)
    head=lambda length: struct.pack('>7i',9994,0,0,0,0,0,length)+struct.pack('<2i8d',1000,5,*box,0,0,0,0)
    (root/'ring.shp').write_bytes(head(50+4+len(record)//2)+struct.pack('>2i',1,len(record)//2)+record)
    (root/'ring.shx').write_bytes(head(54)+struct.pack('>2i',50,len(record)//2))
    label=('draw title Outside of the frame',)
    same(('draw shp contours',)+label,('draw shp contours -1',)+label)
    same(('draw shp contours',)+label,('draw shp contours 0 999',)+label)
    (told,picture),(_,plain)=pictures(scale+('draw shp contours 999',),scale+label)
    assert 'There is no shape 999' in told and picture==empty[1],told
    (_,after),=pictures(scale+('draw shp contours 999',)+label)
    assert after==plain
    # where the ring is there twice, as it is on two worlds, the outline of the second went somewhere else
    worlds=('open data.ctl','set grads off','set timelab off','set lon 0 720','set lat -90 90','set clevs 100','set map 5 1 1','d q')
    (_,plain),(_,rings)=pictures(worlds,worlds+('draw shp ring',))
    lines=lambda picture: re.findall(r' d="M ([^"]*)"',picture)
    outlines=[[p.split() for p in line.split(' L ')] for line in lines(rings) if line not in lines(plain)]
    assert len(outlines)==2 and all(o[0]==o[-1] and len(o)==5 for o in outlines),outlines
PY
printf '%s\n' '--> The draw command: mistakes, lines of a title, places of a string, and shapes - passed'
