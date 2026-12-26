#!/usr/bin/env bash
# Descriptor files: small numbers in sequential files, headers, blanks and tabs, toff, ensembles
# in templates, and indexes that do not belong to the descriptor. GPLv2; see COPYING.
set -euo pipefail
repo_root="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_root="${OPENGRADS_BUILD_ROOT:-$repo_root/build}"
launcher="${OPENGRADS_LAUNCHER:-$repo_root/opengrads}"
test_root="$(mktemp -d /tmp/opengrads-descriptor.XXXXXX)"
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
env=dict(os.environ,OPENGRADS_BUILD_ROOT=build,OPENGRADS_COLOR='0',OPENGRADS_HISTORY='0')
nx,ny,nz,nt=4,3,2,5

def run(*commands):
    """What is printed for each of the commands"""
    p=subprocess.run([launcher,'-bl','-d','gxdummy','-h','gxdummy'],input='\n'.join(commands+('quit','')),
                     universal_newlines=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,env=env,cwd=directory,timeout=120)
    assert p.returncode==0 and 'GX Package Terminated' in p.stdout,p.stdout[-3000:]
    out=[part.partition('\n')[2] for part in re.split(r'^ga-> ',p.stdout,flags=re.M)[1:]]
    assert len(out)==len(commands)+1,(len(out),p.stdout[-3000:])
    return out[:-1]

def descriptor(name,options='',tdef='tdef %d linear 00z01jan2000 1dy'%nt,more='',units='99',variables=None,dset='^data.dat'):
    if variables is None: variables='a %d %s first\nb 0 %s second\n'%(nz,units,units)
    (root/name).write_text('dset %s\noptions little_endian %s\nundef -999\nxdef %d linear 0 1\nydef %d linear 0 1\nzdef %d levels 1000 500\n%s\n%svars %d\n%sendvars\n'
                           %(dset,options,nx,ny,nz,tdef,more,variables.count('\n'),variables))
    return name

def numbers(text): return [float(x) for x in text.split('\n',1)[1].split()]

# Each number tells its variable, level, time, and place. One byte holds them, too.
def value(v,z,t,i): return 6*t+3*v+2*z+i
kinds={'1':('<%dB',1,'-1,40,1'),'2':('<%dh',2,'-1,40,2,-1'),'4':('<%df',4,'99'),'integer':('<%di',4,'-1,40,4')}
for sequential in (False,True):
    for name,(code,size,units) in kinds.items():
        for header,xyheader,xytrailer,trailer in ((0,0,0,0),(4*size,2*size,3*size,5*size)):
            out=b''
            def record(data):
                mark=struct.pack('<i',len(data)) if sequential else b''
                return mark+data+mark
            for t in range(nt):
                if header: out+=record(b'\x55'*header)
                for v,levels in ((0,nz),(1,1)):
                    for z in range(levels):
                        data=struct.pack(code%(nx*ny),*[value(v,z,t,i) for i in range(nx*ny)])
                        out+=record(b'\x66'*xyheader+data+b'\x77'*xytrailer)
                out+=b'\x33'*trailer
            (root/'data.dat').write_bytes(b'\x11'*7+out)
            more='fileheader 7\n'+''.join('%s %d\n'%(k,n) for k,n in (('headerbytes',header),('xyheader',xyheader),('xytrailer',xytrailer),('trailerbytes',trailer)) if n)
            descriptor('kind.ctl','sequential' if sequential else '',more=more,units=units)
            asked=[(t,z,v) for t in (0,1,nt-1) for z,v in ((0,0),(1,0),(0,1))]
            commands=['open kind.ctl','set gxout print','set prnopts %g 12 1']
            for t,z,v in asked: commands+=['set t %d'%(t+1),'set z %d'%(z+1),'d '+'ab'[v]]
            shown=run(*commands)[5::3]
            for (t,z,v),text in zip(asked,shown):
                assert numbers(text)==[value(v,z,t,i) for i in range(nx*ny)],(name,sequential,header,t,z,v,text)

# Blanks or tabs between the words; a directory that has the name without .ctl
(root/'data.dat').write_bytes(struct.pack('<%df'%(nx*ny*(nz+1)*nt),*[value(v,z,t,i) for t in range(nt) for v,z in ((0,0),(0,1),(1,0)) for i in range(nx*ny)]))
descriptor('tabs.ctl'); (root/'tabs.ctl').write_text((root/'tabs.ctl').read_text().replace(' ','\t'))
(root/'folder').mkdir(); descriptor('folder.ctl')
out=run('open tabs.ctl','q file','open folder','d b')
assert 'is open as file 1' in out[0] and 'is open as file 2' in out[2] and 'Contouring' in out[3],out
assert re.search(r'^ +a +2 +99 +first\n +b +0 +99 +second$',out[1],re.M),out[1]          # the name was a_2_99_first

# A circular file, with toff in front of tdef or behind it, and wrong ones
tdef='tdef %d linear 00z01jan2000 1dy'%nt
for lines,wrong in ((['toff 2',tdef],0),([tdef,'toff 2'],0),(['toff 9',tdef],1),([tdef,'toff 5'],1),([tdef,'toff -1'],1),([tdef,'toff x'],1)):
    descriptor('toff.ctl',tdef='\n'.join(lines)); out=run('open toff.ctl','set gxout print','set prnopts %g 12 1','set t 1','d b')
    assert ('Invalid toff value' in out[0] and 'was not opened' in out[0])==bool(wrong),(lines,out)
    if not wrong: assert numbers(out[4])==[value(1,0,2,i) for i in range(nx*ny)],out

# Members of an ensemble: one that begins in front of the time axis, or ends behind it
def members(*lines): return 'edef %d\n%s\nendedef\n'%(len(lines),'\n'.join(lines))
for lines,wrong in ((('c0 5 00z01jan2000','p1 3 00z02jan2000'),''),(('c0 5 00z01jan2000','p1 3 00z30dec1999'),'begins beyond'),
                    (('c0 5 00z01jan2000','p1 9 00z02jan2000'),'extends beyond'),(('c0 5 00z01jan2000','p1 -9 00z09jan2000'),'begins beyond')):
    descriptor('members.ctl','template',more=members(*lines),dset='^%d2.%e.dat'); out=run('open members.ctl','q ens')
    if wrong: assert wrong in out[0] and 'was not opened' in out[0],(lines,out)
    else: assert 'is open as file 1' in out[0] and 'p1 has 3 timesteps and begins at 00Z02JAN2000 (t=2)' in out[1],out

# Which variables are the parts of a vector
descriptor('pairs.ctl',variables='u 2 33,100 u\nv 2 34,100 v\nux 0 99 x\nuy 0 99 y\n',more='vectorpairs ux,uy one a,nosuch\n')
out=run('open pairs.ctl','q vars')
assert 'one is not a pair' in out[0] and 'a,nosuch were not found' in out[0],out
pairs=dict(re.findall(r'^(\w+)\n(?: .*\n)*? vecpair=(-?\d+)',out[1],re.M)); assert pairs['ux']==pairs['uy']!=pairs['u']==pairs['v'] and pairs['u']!='-999',(pairs,out)

# The index of a GRIB file that was made before the descriptor was changed: the levels of the new
# variable would be taken for those of the others from the second time on
gribmap=Path(build,'src/gribmap')
if gribmap.exists():
    data=Path(repo,'pytests/data')
    text=(data/'model.ctl').read_text().replace('^model.grb',str(data/'model.grb'))
    (root/'model.ctl').write_text(text)
    made=subprocess.run([str(gribmap),'-i','model.ctl'],cwd=directory,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,universal_newlines=True)
    assert (root/'model.gmp').exists(),made.stdout            # its exit status is 1 if anything matched
    (root/'more.ctl').write_text(re.sub(r'(?m)^vars 8$','vars 9',text).replace('endvars','extra 0 130,1,0 One more\nendvars'))
    for name,times in (('longer',9),('shorter',3)): (root/(name+'.ctl')).write_text(re.sub('(?m)^tdef 5',('tdef %d'%times),text))
    right=run('open model.ctl','set gxout stat','set t 3','d ts')[-1]
    out=run('open more.ctl','open longer.ctl','open shorter.ctl','set gxout stat','set t 3','d ts')
    for said in out[:2]: assert 'was made for another descriptor' in said and 'gribmap -i' in said and 'was not opened' in said,said
    assert 'is open as file 1' in out[2] and out[5]==right,out
    whole=(root/'model.gmp').read_bytes()
    for size in (0,10,40,100,len(whole)-4):
        (root/'model.gmp').write_bytes(whole[:size]); assert 'was not opened' in run('open model.ctl')[0],size
    (root/'model.gmp').write_bytes(whole)
    made=subprocess.run([str(gribmap),'-u','-i','longer.ctl'],cwd=directory,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,universal_newlines=True)
    assert 'from 5 to 9' in made.stdout and run('open longer.ctl','set gxout stat','set t 3','d ts')[-1]==right,made.stdout
PY
printf '%s\n' '--> Descriptors: sequential files of small numbers, headers, tabs, toff, ensembles, pairs, and indexes that do not fit - passed'
