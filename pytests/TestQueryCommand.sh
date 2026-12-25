#!/usr/bin/env bash
# The query command: files by number, positions there and back, kinds of output, attributes of
# templates, and help for each question. GPLv2; see COPYING.
set -euo pipefail
repo_root="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_root="${OPENGRADS_BUILD_ROOT:-$repo_root/build}"
launcher="${OPENGRADS_LAUNCHER:-$repo_root/opengrads}"
test_root="$(mktemp -d /tmp/opengrads-query-command.XXXXXX)"
trap 'rm -rf -- "$test_root"' EXIT
python3 - "$launcher" "$build_root" "$test_root" "$repo_root" <<'PY'
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

launcher,build,directory,repo=sys.argv[1:]
root=Path(directory)
values=[10*y+x+z+t for t in range(4) for z in range(3) for y in range(5) for x in range(6)]
(root/'data.dat').write_bytes(struct.pack('<%df'%len(values),*values))
def descriptor(name,zdef='levels 1000 850 500',title='first'):
    path=root/name
    path.write_text('dset ^data.dat\ntitle '+title+'\noptions little_endian\nundef -9999\nxdef 6 linear 100 1\nydef 5 linear 10 1\n'
                    'zdef 3 '+zdef+'\ntdef 4 linear 00z01jan2000 6hr\nvars 1\nq 3 99 Fixture\nendvars\n')
    return str(path)
ctl=descriptor('data.ctl')
other=descriptor('other.ctl',title='second')
depth=descriptor('depth.ctl','levels -5000 -1000 0')
env=dict(os.environ,OPENGRADS_BUILD_ROOT=build,OPENGRADS_COLOR='0',OPENGRADS_HISTORY='0')

def run(*commands):
    """What is printed for each of the commands"""
    p=subprocess.run([launcher,'-bl','-d','gxdummy','-h','gxdummy'],input='\n'.join(commands+('quit','')),
                     universal_newlines=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,env=env,cwd=directory,timeout=120)
    assert p.returncode==0 and 'GX Package Terminated' in p.stdout,p.stdout
    out=[part.partition('\n')[2] for part in re.split(r'^ga-> ',p.stdout,flags=re.M)[1:]]
    assert len(out)==len(commands)+1,(len(out),p.stdout)
    return out[:-1]

# Files by their number; none is number 0, -1, or 3
asked=('attr','cache','ctlinfo','file','ens','ens_name','ens_length','ens_tinit','vars')
for q in asked:
    one,two,default,zero,below,beyond,word=run('open '+ctl,'open '+other,'set dfile 2','q %s 1'%q,'q %s 2'%q,'q '+q,'q %s 0'%q,
                                               'q %s -1'%q,'q %s 3'%q,'q %s x'%q)[3:]
    assert default.replace('File 2','File 1').replace('second','first').replace('other.ctl','data.ctl')==one,(q,one,default)
    assert two==default and one.strip(),(q,two,default)
    for number,said in ((0,zero),(-1,below),(3,beyond)): assert 'QUERY %s Error: file %d not open'%(q.upper(),number) in said,(q,said)
    assert 'Invalid QUERY %s argument: x'%q.upper() in word,(q,word)

# What set gxout takes is what q gxout tells, so that a script can set it back
names=['contour','shaded','shade1','shade2b','grid','fgrid','fwrite','grfill','kml']
if re.search(r'^#define GEOTIFF 1$',Path(build,'src/config.h').read_text(),re.M): names.append('geotiff')
out=run(*sum((('set gxout '+n,'q gxout') for n in names),()))
told=[re.search(r'2D Graphic, 1 expr = (\S+)',o).group(1) for o in out[1::2]]
assert [t.lower() for t in told]==names,told
out=run(*sum((('set gxout '+n,'q gxout') for n in ('value','barb','findstn','model','wxsym','vector','stnmark')),()))
assert [re.search(r'Station data = (\S+)',o).group(1) for o in out[1::2]]==['Value','Barb','Findstn','Model','Wxsym','Vector','Stnmark'],out

# A position on the page, in the coordinates of the data, and in those of the grid, and back
def numbers(text): return [float(x) for x in re.findall(r'= (-?[\d.]+(?:e[-+]\d+)?)(?=\s)',text)]
def close(a,b,by): return len(a)==len(b) and all(abs(p-q)<=by for p,q in zip(a,b))
scenes={'map':('open '+ctl,'d q'),
        'polar map':('open '+ctl,'set lon -180 180','set lat 10 14','set mproj nps','d q'),
        'heights':('open '+ctl,'set lat 12','set lev 1000 500','d q'),
        'log heights':('open '+ctl,'set lat 12','set lev 1000 500','set zlog on','d q'),
        'depths':('open '+depth,'set lat 12','set lev -5000 0','d q'),
        'times':('open '+ctl,'set lat 12','set t 1 4','d q'),
        'times upward':('open '+ctl,'set lat 12','set t 1 4','set xyrev on','d q')}
for name,commands in scenes.items():
    *_,info=run(*commands,'q gxinfo')
    if name=='polar map': continue
    lo,hi=(re.search(axis+r' Limits = (\S+) to (\S+)',info).groups() for axis in 'XY')
    place=['%g'%(float(a)+f*(float(b)-float(a))) for (a,b),f in zip((lo,hi),(0.3,0.6))]
    world,grid=run(*commands,'q xy2w '+' '.join(place),'q xy2gr '+' '.join(place))[-2:]
    given=[w for w in re.findall(r'= (\S+)',world)]
    index=numbers(grid)
    assert len(given)==2 and len(index)==2 and all(0.5<=i<=6.5 for i in index),(name,world,grid)
    back,backgrid,fromgrid,worldgrid=run(*commands,'q w2xy '+' '.join(given),'q gr2xy %g %g'%tuple(index),'q gr2w %g %g'%tuple(index),
                                         'q w2gr '+' '.join(given))[-4:]
    assert close(numbers(back),[float(p) for p in place],0.02),(name,world,back,place)
    assert close(numbers(backgrid),[float(p) for p in place],0.02),(name,grid,backgrid,place)
    assert close(numbers(worldgrid),index,0.02),(name,worldgrid,grid)
    assert re.findall(r'(\S+) = ',fromgrid)==re.findall(r'(\S+) = ',world),(name,fromgrid,world)
# On an axis of values, or of stations, grid and world are the same. It took the grid of a map drawn before it
for lines in (('set lat 12','d q'),('set lat 12','set xyrev on','d q'),('set gxout scatter','d q;q'),('set lat 12','set lon 101','set t 1 4','d q')):
    ask=('q gxinfo','q xy2gr 5 4','q gr2w 2 0.5','q w2gr 2 0.5') if 'set t 1 4' not in lines else ('q gxinfo','q xy2gr 5 4')
    alone=run('open '+ctl,*lines,*ask)[-len(ask)+1:]
    after=run('open '+ctl,'d q','c norset','d q',*lines,*ask)[-len(ask)+1:]
    assert alone==after,(lines,alone,after)
out=run('q xy2w','open '+ctl,'q w2xy 1 1','d q','q xy2w a b','q w2gr 100','q gr2xy','q pp2xy 1','q ll2xy')
for o,said in zip(out[4:],('QUERY XY2W x y','QUERY W2GR Lon Lat','QUERY GR2XY Xdim Ydim','QUERY PP2XY ppx ppy','QUERY LL2XY lon lat')):
    assert 'Syntax is '+said in o,(o,said)
assert 'No scaling environment' in out[2],out[2]

# The settings of sdfwrite
if re.search(r'^#define HAVENETCDF4 1$',Path(build,'src/config.h').read_text(),re.M):
    out=run('set sdfwrite -nc4 -zip out.nc','set chunksize 10 5 2 7 3','q sdfwrite')
    assert 'chunk dimensions: 10 5 2 7 3\n' in out[-1],out

# A template of which the first files are missing: the attributes of the first that is there, and no
# pages of messages from the library of HDF5
for dtype,switch in (('netcdf','USENETCDF'),('hdf5_grid','USEHDF5')):
    if not re.search('^#define %s 1$'%switch,Path(build,'src/config.h').read_text(),re.M): continue
    (root/'some.ctl').write_text('dset %s/pytests/data/sdf/packed_%%h1.nc\noptions template\ndtype %s\nundef -999 _FillValue\n'
        'unpack scale_factor add_offset\nxdef 3 linear 100 1\nydef 2 linear 10 1\nzdef 1 linear 1 1\ntdef 4 linear 00z01jan2020 1hr\n'
        'vars 2\nu=>u 0 t,y,x wind\nv=>v 0 t,y,x wind\nendvars\n'%(repo,dtype))
    out=run('open some.ctl','q attr','d u','set t 2','d u','q attr')
    assert re.search(r'^u Float64 scale_factor 0\.5',out[1],re.M) and out[1]==out[5],out
    assert 'all undefined values' in out[2] and 'HDF5-DIAG' not in ''.join(out),out
    assert re.search(r'Contouring: ',out[4]),out

# Each question that is listed has its help, and what help tells of is a question
table=re.findall(r'^  \{"(\w+)", +q\w+, +("|NULL)',Path(repo,'cola/src/gaquery.c').read_text(),re.M)
listed=[name for name,what in table if what=='"']
assert len(listed)>35 and len(table)>50,table
out=run('q',*('help q '+name for name in listed))
assert re.findall(r'^  q (\w+)',out[0],re.M)==listed,out[0]
for name,text in zip(listed,out[1:]): assert re.search(r'Usage: q %s\b'%name,text),(name,text)
told=re.findall(r'^  \{"(\w+)", +"q \1\b',Path(repo,'cola/src/gahelp.c').read_text(),re.M)
assert len(told)>35 and not set(told)-{name for name,what in table},told
PY
printf '%s\n' '--> The query command: files by number, positions there and back, kinds of output, templates, help for each question - passed'
