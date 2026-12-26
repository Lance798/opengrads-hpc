#!/usr/bin/env bash
# The set command: a mistake changes nothing, and each option has its help. GPLv2; see COPYING.
set -euo pipefail
repo_root="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_root="${OPENGRADS_BUILD_ROOT:-$repo_root/build}"
launcher="${OPENGRADS_LAUNCHER:-$repo_root/opengrads}"
test_root="$(mktemp -d /tmp/opengrads-set-command.XXXXXX)"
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
ctl=root/'data.ctl'
ctl.write_text('dset ^data.dat\noptions little_endian\nundef -9999\nxdef 6 linear 100 1\nydef 5 linear 10 1\n'
               'zdef 3 levels 1000 850 500\ntdef 4 linear 00z01jan2000 6hr\nvars 1\nq 3 99 Fixture\nendvars\n')
env=dict(os.environ,OPENGRADS_BUILD_ROOT=build,OPENGRADS_COLOR='0',OPENGRADS_HISTORY='0')

def run(*commands):
    """What is printed for each of the commands"""
    p=subprocess.run([launcher,'-bl','-d','gxdummy','-h','gxdummy'],input='\n'.join(('open '+str(ctl),)+commands+('quit','')),
                     universal_newlines=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,env=env,cwd=directory,timeout=120)
    assert p.returncode==0 and 'GX Package Terminated' in p.stdout,p.stdout
    out=[part.partition('\n')[2] for part in re.split(r'^ga-> ',p.stdout,flags=re.M)[1:]]
    assert len(out)==len(commands)+2,(len(out),p.stdout)
    return out[1:-1]

# A mistake anywhere in a command leaves everything as it was. In front: the settings; then
# what goes wrong, and what tells how things are.
cases=[
    ('set gxout stat','set gxout contuor','q gxout'),
    ('set gxout stat','set gxout','q gxout'),
    ('set clevs 11 13 15','set clevs 12 x','d q'),
    ('set clevs 11 13 15 ; set ccols 2 3 4 5','set ccols 9 9 x','q commands'),
    ('set t 2','set time 00z02jan2000 nonsense','q dims'),
    ('set lon 101 103','set lon 100 x','q dims'),
    ('set x 2 3','set x 1 4 5','q dims'),
    ('set z 2','set lev 500 1000 850','q dims'),
    ('set z 2','set z 1+','q dims'),
    ('set dfile 1','set dfile 0','q dims'),
    ('set dfile 1','set dfile 2','q dims'),
    ('set lat 10 ; set vrange 0 40','set vrange 10','d q ; q gxinfo ; q xy2w 5 4'),
    ('set lat 10 ; set vrange 0 40','set vrange 10 x','d q ; q xy2w 5 4'),
    ('set string 3 r 5 20','set string','q string x'),
    ('set mproj off ; set parea 1 5 1 5','set parea 1 5 x','d q ; q gxinfo'),
    ('set undef 7','set undef x','q undef'),
    ('set line 3 2 7','set line','q pp2xy 1 1'),
    ('set xlopts 3 4 0.2','set xlopts 5 6 x','q xinfo'),
    ('set mpvals 1 2 3 4','set mpvals 5 6 x','q dims'),
    ('set fwrite -be -sq first.dat','set fwrite -le -st','q fwrite'),
    ('set fwrite -ap first.dat','set fwrite -cl','q fwrite'),
    # each of these prints what holds for all that it is not given
    ('set grid on 3 5 2','set grid off 7 8 x','set grid on'),
    ('set button 1 2 3 4 5 6 7 8 9','set button 9 9 9 x','set button 1'),
    ('set dialog 1 2 3 4 5','set dialog 6 7 x','set dialog 1'),
    ('set strmden 3 0.5 0.1 2','set strmden 7 0.9 0.2 x','set strmden 3'),
    ('set strmden 3 0.5 0.1 2','set strmden 7 0.9 x','set strmden 3'),
    ('set gxout print ; set prnopts %.2f 3 2','set prnopts %.1f 5 x','d q'),
    ('set gxout print ; set prnopts %.2f 3 2','set prnopts %.1f x','d q'),
    ('set lat 10 ; set xaxis 0 10 2','set xaxis 5 50 x','d q ; q commands'),
    ('set fill line 3 45','set fill line 4 44','set fill line 3 45'),
]
if re.search(r'^#define HAVENETCDF4 1$',Path(build,'src/config.h').read_text(),re.M):
    cases.append(('set chunksize 5 4 2 1','set chunksize 7 8 x','q sdfwrite'))
for before,wrong,asked in cases:
    before=before.split(' ; '); asked=asked.split(' ; ')
    plain=run(*before,*asked); after=run(*before,wrong,*asked)
    said=after[len(before)]
    if not wrong.startswith(('set undef','set fill')):
        assert re.search('error',said,re.I),(wrong,said)
        name=wrong.split()[1].upper()
        assert 'dfile' in wrong or 'for %s option'%name in said,(wrong,said)
    assert plain==after[:len(before)]+after[len(before)+1:],(wrong,plain,after)

# A thickness and the like that is wrong is left out, and what was in front of it counts, as ever: this is told
out=run('set grid on 3 5','set grid on','set line 4 x 7','set xlpos 0.2 t','set ylpos 0.3 right','set ylpos -0.1')
assert 'style 3 color 5' in out[1],out
assert 'color = 4  style = 1  thickness = 3' in out[2] and 'Invalid linestyle' in out[2],out
assert 'Offset = 0.2  Side = Top' in out[3] and 'Offset = 0.3  Side = Right' in out[4] and 'Offset = -0.1  Side = Right' in out[5],out

# Numbers in dates that no whole number can hold, and times out of reach
out=run('set time 99999999999','set time 10:99999999999z1jan2000','set time 1jan99999999999','set t 99999999999','set t -99999999999',
        'set time jan5 6feb7','d ave(q,t=1,t=2,99999999999hr)','set time 06z01jan2000','q time')
assert all('too large' in o for o in out[:3]),out
assert 'Time values set: 2005:1:1:0 2007:2:6:0' in out[5],out
assert '06Z01JAN2000' in out[-1],out

# The exact fwrite leaves out the grid points around limits that lie in between, if these are grid numbers.
# With set lon, the limits from opening the file were taken, and what lay beside the grid in memory was written
def written(limits,*commands):
    run(*limits,'set gxout fwrite',*(commands+('d q','disable fwrite')))
    return struct.unpack('<%df'%((root/'f.dat').stat().st_size//4),(root/'f.dat').read_bytes())
part=('set x 2.4 4.6','set y 2 4'); lonlat=('set lon 101.4 103.6','set lat 11 13')
exact=tuple(10*y+x for y in (1,2,3) for x in (1,2,3))
assert written(part,'set fwrite f.dat')==tuple(10*y+x for y in (1,2,3) for x in (1,2,3,4))
for commands in (('set fwex','set fwrite f.dat'),('set fwrite -ex f.dat',)):
    assert written(part,*commands)==exact,commands
    assert written(lonlat,*commands)==written(lonlat,'set fwrite f.dat'),commands
    assert written(('set x 3','set y 1.5 3.5'),*commands)==(2,12,22),commands
    assert written(('set y 3','set x 1.5 3.5'),*commands)==(20,21,22),commands

# Letters stay as they are typed in the names of files and in texts
(root/'Say.gs').write_text("say 'a script with a capital'\n")
out=run('set imprun Say.gs','d q','set imprun off','set mpdset '+directory+'/Lines HIRES','SET CLAB %gKm','set xlab %gE|x')
assert 'a script with a capital' in out[1],out
assert directory+'/Lines\n' in out[3] and '= hires\n' in out[3],out
assert '%gKm' in out[4],out

# Each option has its help, and what help tells of is an option. Without help are what does nothing
# any more, and what is for programs only.
options=re.findall(r'^  \{"(\w+)", +set\w+,',Path(repo,'cola/src/gaset.c').read_text(),re.M)
assert len(options)>120 and options==sorted(options),options
out=run(*('help set '+o for o in options))
assert 'Did you mean' not in run('set fill line 9')[0] and 'Did you mean: fill' not in run('set fil 9')[0]
without=[o for o,text in zip(options,out) if not re.search(r'^\s*(Usage: +)?set (digsiz\b|%s\b)'%o,text,re.M)]
assert without==['fill','fwex','writegds'],(without,out)
table=Path(repo,'cola/src/gahelp.c').read_text()
told=re.findall(r'^  \{"(\w+)", +"set \1\b',table,re.M)
assert told and not set(told)-set(options),set(told)-set(options)
PY
printf '%s\n' '--> The set command: mistakes change nothing, dates out of range, names with capitals, help for each option - passed'
