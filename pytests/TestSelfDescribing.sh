#!/usr/bin/env bash
# What sdfopen and xdfopen find out about a file: times of all kinds, texts, members of an
# ensemble in many files, and mistakes in a descriptor. GPLv2; see COPYING.

set -euo pipefail

repo_root="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_root="${OPENGRADS_BUILD_ROOT:-/tmp/opengrads-build-cpu}"
launcher="${OPENGRADS_LAUNCHER:-$repo_root/opengrads}"
test_root="$(mktemp -d /tmp/opengrads-self-describing-test.XXXXXX)"
trap 'rm -rf -- "$test_root"' EXIT

python3 - "$launcher" "$build_root" "$test_root" "$repo_root/pytests/data/sdf" <<'PYTHON'
import os,re,shutil,struct,subprocess,sys
from pathlib import Path
launcher,build,directory,fixtures=sys.argv[1:]
root=Path(directory); fixtures=Path(fixtures)
env=dict(os.environ,OPENGRADS_BUILD_ROOT=build,OPENGRADS_COLOR='0',OPENGRADS_HISTORY='0')

def run(*commands):
    """What is printed for each of the commands"""
    p=subprocess.run([launcher,'-bl','-d','gxdummy','-h','gxdummy'],input='\n'.join(commands+('quit','')),
                     universal_newlines=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,env=env,cwd=directory,timeout=120)
    assert p.returncode==0 and 'GX Package Terminated' in p.stdout,p.stdout
    out=[part.partition('\n')[2] for part in re.split(r'^ga-> ',p.stdout,flags=re.M)[1:]]
    assert len(out)==len(commands)+1,(len(out),p.stdout)
    return out[:-1]
def times(opened,n):
    """The label of each of the first n times"""
    out=run(opened,*sum((('set t %d'%t,'q dims') for t in range(1,n+1)),()))
    return out[0],[re.search(r'T is fixed +Time = (\S+)',o).group(1) for o in out[2::2]]
def values(opened,places):
    """The numbers at these members and times, or None"""
    out=run(opened,'set gxout print','set prnopts %g 1 1','set x 1','set y 1',*sum((('set e %d'%e,'set t %d'%t,'d v') for e,t in places),()))
    found=[re.search(r'^(-?[\d.e+]+) *$',o,re.M) for o in out[7::3]]
    return out[0],[None if m is None or float(m.group(1))<-1e8 else float(m.group(1)) for m in found]

for p in fixtures.glob('*.nc'): shutil.copy(str(p),directory)

# Times as NOAA had them were refused, with an error of the program that took a success for a failure
said,labels=times('sdfopen times_as_dates.nc',3)
assert labels==['12Z30DEC1989','12Z31DEC1989','12Z01JAN1990'],(said,labels)
# Steps under a minute, and units that nobody knows, are counted
said,labels=times('sdfopen times_in_seconds.nc',3)
assert labels==['00Z01JAN2000','00:01Z01JAN2000','00:02Z01JAN2000'],(said,labels)
assert 'the times in this file are less than a minute apart -- T counts its steps, 1 to 3, labelled in 1-minute' in said,said
(root/'units.ctl').write_text('dset ^times_in_seconds.nc\n@ time String units steps\ntdef time\n')
said,labels=times('xdfopen units.ctl',2)
assert labels==['00Z01JAN2000','00:01Z01JAN2000'] and 'the times in this file have units that are not known' in said,(said,labels)
# Years in seconds, by an attribute of the type string; of such texts only the first letter was there, or nothing
if re.search(r'^#define HAVENETCDF4 1$',Path(build,'src/config.h').read_text(),re.M):
    said,labels=times('sdfopen strings.nc',3)
    assert labels==['00Z01JAN2020','00Z01JAN2021','00Z01JAN2022'],(said,labels)
    _,about=run('sdfopen strings.nc','q file')
    assert 'File 1 : A title of several words\n' in about and re.search(r'^ +v +0 +t,y,x +Air temperature$',about,re.M),about
# An axis without different values has no scale
said,dims=run('sdfopen flat_axis.nc','q dims')
assert 'Warning: the values of lon are all the same in this file -- X counts grid points, 1 to 3.' in said,said
assert re.search(r'X is varying +Lon = 1 to 3 +X = 1 to 3$',dims,re.M),dims

# Two files with two members and two times each
template='dset ^%s\noptions template\nchsub 1 2 1\nchsub 3 4 2\ntdef time 4 linear 1jan2020 1dy\n'
every=[(1,1),(1,2),(1,3),(1,4),(2,1),(2,4)]; right=[110,120,210,220,1110,1220]
for name,edef,members in (('found',None,['low','High']),('named','edef ens',['low','High']),('sized','edef ens 2',['low','High']),
                          ('listed','edef ens 2 names a Bb',['a','Bb'])):
    (root/(name+'.ctl')).write_text(template%'members_%ch.nc'+(edef+'\n' if edef else ''))
    said,got=values('xdfopen %s.ctl'%name,every)
    assert got==right,(name,got,said)
    _,ens=run('xdfopen %s.ctl'%name,'q ens')
    assert re.findall(r'^ *\d+ +(\S+)',ens,re.M)==members or all(re.search(r'\b%s\b'%m,ens) for m in members),(name,ens)
(root/'one.ctl').write_text(template%'members_%ch.nc'+'edef ens 1 names only\n')
said,got=values('xdfopen one.ctl',every[:4]); assert got==right[:4],(got,said)
# A file for each member, by its name with its capitals
for member,first,second in (('low',1,2),('High',2,1)):
    shutil.copy(str(fixtures/('members_%d.nc'%first)),str(root/('of_%s_1.nc'%member)))
    shutil.copy(str(fixtures/('members_%d.nc'%second)),str(root/('of_%s_2.nc'%member)))
(root/'each.ctl').write_text(template%'of_%e_%ch.nc'+'edef ens 2 names low High\n')
said,got=values('xdfopen each.ctl',[(1,1),(1,4),(2,1),(2,4)]); assert got==[110,220,210,120],(got,said)
# The descriptor has the members, and the file no variable for them; or each member has files of its own
for name,dset,edef in (('bare','members_bare.nc','edef ens 2 names low High'),('sized_bare','members_bare.nc','edef ens 2'),
                       ('own','member_%e.nc\noptions template','edef %nodim% 2 names low High\ntdef time 2 linear 1jan2020 1dy')):
    (root/(name+'.ctl')).write_text('dset ^'+dset+'\n'+edef+'\n')
    said,got=values('xdfopen %s.ctl'%name,[(1,1),(1,2),(2,1),(2,2)])
    assert got==([310,320,1310,1320] if name=='own' else [110,120,1110,1120]),(name,got,said)
(root/'lacks.ctl').write_text('dset ^member_low.nc\nedef ens 2 names low High\n')
said=run('xdfopen lacks.ctl')[0]
assert 'Ensemble dimension ens is not an SDF dimension' in said and 'have %nodim% in place of its name' in said,said
# Levels that the descriptor names are like those that sdfopen finds: in hPa, and from the ground up
(root/'levels.ctl').write_text('dset ^levels_pa.nc\nzdef plev\n')
found=[]
for opened in ('sdfopen levels_pa.nc','xdfopen levels.ctl'):
    out=run(opened,'set z 1 3','q dims','set gxout print','set prnopts %g 3 1','set x 1','set y 1','d v')
    found.append((re.search(r'Lev = .*',out[2]).group(0),out[-1]))
assert found[0]==found[1] and found[0][0].startswith('Lev = 1000 to 800 ') and '101 201 301' in found[0][1],found
# Without units, their name and their values tell which way they go. 1000 to 500 hPa was upside down
levels=lambda *v: struct.pack('>4f',*v)
bare=(fixtures/'levels_unnamed.nc').read_bytes(); assert bare.count(levels(1000,850,700,500))==1 and bare.count(b'mlev')==2
for name,given,shown,order in (('mlev',(1000,850,700,500),'1000 to 500','1 2 3 4'),('mlev',(500,700,850,1000),'500 to 1000','1 2 3 4'),
                               ('plev',(500,700,850,1000),'1000 to 500','4 3 2 1'),('plev',(1000,850,700,500),'1000 to 500','1 2 3 4'),
                               ('alti',(1000,850,700,500),'500 to 1000','4 3 2 1'),('mlev',(2000,1500,700,10),'10 to 2000','4 3 2 1'),
                               ('mlev',(100000,85000,70000,500),'100000 to 500','1 2 3 4'),('mlev',(4,3,2,1),'4 to 1','1 2 3 4')):
    (root/'bare_levels.nc').write_bytes(bare.replace(b'mlev',name.encode()).replace(levels(1000,850,700,500),levels(*given)))
    out=run('sdfopen bare_levels.nc','set z 1 4','q dims','set gxout print','set prnopts %g 4 1','set x 1','set y 1','d v')
    assert 'Lev = '+shown+' ' in out[2] and order in out[-1],(name,given,out[2],out[-1])
# Tabs around what a descriptor says of a variable: the file was not opened
(root/'tabs.ctl').write_text('dset ^bare_levels.nc\ndtype\tnetcdf\nundef -999\nxdef 2 linear 100 10\nydef 2 linear 10 10\n'
                             'zdef 4 levels 4 3 2 1\ntdef 1 linear 1jan2000 1dy\nvars 1\n\tv=>speed\t4\tz,y,x\tof the wind\nendvars\n')
out=run('open tabs.ctl','q file','set gxout print','set z 3','d speed')
assert re.search(r'^ +speed +4 +z,y,x +of the wind$',out[1],re.M) and '3 3 3 3' in re.sub(r'\s+',' ',out[-1]),out
# The first file is missing, or all of them
shutil.copy(str(fixtures/'members_2.nc'),str(root/'late_2.nc'))
(root/'late.ctl').write_text(template%'late_%ch.nc'); (root/'none.ctl').write_text(template%'none_%ch.nc')
said,got=values('xdfopen late.ctl',[(1,1),(1,3),(1,4)]); assert got==[None,210,220] and re.search(r'first file of the template is missing.*late_2\.nc',said),(got,said)
said,left=run('xdfopen none.ctl','q file')
assert 'None of the files of the template none_%ch.nc can be opened' in said and 'No Files Open' in left,(said,left)

# Mistakes in a descriptor.  Each is told, nothing is opened, and the file is closed again
line=lambda *lines: 'dset ^times_in_seconds.nc\n'+'\n'.join(lines)+'\n'
mistakes=((line('options sequential'),'Invalid options keyword'),(line('dtype grib'),'Data file type invalid'),(line('fileheader 4'),'Unknown keyword'),
    (line('xdef'),'Missing or invalid dimension name'),(line('xdef lon x linear 0 1'),'Missing or invalid dimension size'),
    (line('xdef nosuch'),"Can't find variable nosuch for X coordinate"),(line('tdef nosuch 3 linear 1jan2000 1dy'),'Time dimension nosuch is not an SDF dimension'),
    (line('edef ens'),"Can't find variable ens for Ensemble coordinate"),(line('undef'),'Missing undef value'),
    (line('options template','tdef time'),'template requires a complete TDEF entry'),(line('vars 1','v=>v 0 99 v'),'Unexpected EOF|Missing ENDVARS'),
    (line('vars 1','nosuch=>v 0 99 v','endvars'),'does not have any non-coordinate variables'),('title nothing else\n','missing DSET record'))
for i,(text,_) in enumerate(mistakes): (root/('m%d.ctl'%i)).write_text(text)
(root/'open.sh').write_text('test ! -d /proc/$1/fd || ls -l /proc/$1/fd | grep "[.]nc$" || true\n')
out=run(*sum((('xdfopen m%d.ctl'%i,'q file') for i in range(len(mistakes))),()),'sdfopen times_in_seconds.nc','q file','close 1',
        '!sh open.sh $PPID')
for i,(text,said) in enumerate(mistakes):
    assert re.search(said,out[2*i]) and 'No Files Open' in out[2*i+1],(text,out[2*i],out[2*i+1])
assert 'File 1 : ' in out[-3],out[-3]
assert out[-1].strip()=='',out[-1]
PYTHON

printf -- '--> Self-describing files: times of all kinds, texts, ensembles in templates, mistakes - passed\n'
