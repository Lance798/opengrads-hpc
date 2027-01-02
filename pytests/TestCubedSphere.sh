#!/usr/bin/env bash
# Native panels, spherical projection, vertical axes and lifecycle. GPL-2.0-only.
set -euo pipefail
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
launcher="${OPENGRADS_LAUNCHER:-$repo_root/opengrads}"
docs="$repo_root/docs"
runner=(env)
if [[ "${1:-}" == --package ]]; then
    launcher="$2/opengrads"
    docs="$2/docs"
    # Only the fixture writers may use the build tree's library paths.
    runner+=(-i PATH=/usr/bin:/bin)
elif [[ -z "${GA_TEST_HDF5_LIBS:-}" ]] && ! pkg-config --exists hdf5 &&
     ! grep -q '^#define USEHDF5 1$' "${OPENGRADS_BUILD_ROOT:-$repo_root/build}/src/config.h" 2>/dev/null; then
    echo 'SKIP: no HDF5 development files'
    exit 0
fi
# EL8 has no hdf5.pc. Reuse the flags from configure in that case.
GA_TEST_TIME_FORMAT=h5 source "$repo_root/pytests/time_worker_format.sh"
work="$(mktemp -d /tmp/opengrads-cube.XXXXXX)"
trap 'rm -rf -- "$work"' EXIT
cd "$work"
cflags=(-std=gnu99 -Wall -Wextra -Werror ${hflags[@]+"${hflags[@]}"})
libs=("${hlibs[@]}")
adios_config="$(command -v adios2-config || true)"
if [[ -n "${OPENGRADS_ADIOS2_ROOT:-}" ]]; then
    adios_config="$OPENGRADS_ADIOS2_ROOT/bin/adios2-config"
fi
if [[ -x "$adios_config" ]] && "${runner[@]}" "$launcher" -bl </dev/null 2>&1 | grep 'adios2-bp5' >/dev/null; then
    read -r -a flags <<<"$("$adios_config" --serial --c-flags)"
    cflags+=(-DCUBE_BP5 "${flags[@]}")
    read -r -a flags <<<"$("$adios_config" --serial --c-libs)"
    libs+=("${flags[@]}")
elif [[ "${1:-}" == --package ]]; then
    echo 'Packaged cubed-sphere checks require ADIOS2 and a BP5-enabled GrADS' >&2
    exit 1
fi
"${CC:-cc}" "${cflags[@]}" "$repo_root/pytests/cubed_sphere_writer.c" "${libs[@]}" -lm -o writer
./writer
./writer cube_000000.h5 0
./writer cube_000001.h5 200
./writer cube_000002.h5 400
# C81 exceeds the OpenMP threshold for the source and both target grids.
"${CC:-cc}" -DN=81 "${cflags[@]}" "$repo_root/pytests/cubed_sphere_writer.c" "${libs[@]}" -lm -o large
./large large.h5 0
if [[ "${1:-}" == --package ]]; then
    mkdir term
    cp "$repo_root/pytests/data/model.nc" .
    "${runner[@]}" HOME="$work" GA_TERM_MODE=file GA_TERM_DIR="$work/term" GA_TERM_SYNC=1 \
        "$launcher" -lu -d Term >term.log 2>&1 <<'GRADS'
sdfopen model.nc
q time
reinit
sdfopen Cube.h5 faces
set gxout shaded
d theta
reinit
bpopen cube.bp
set mproj robinson
set gxout shaded
d theta
quit
GRADS
    if [[ ! -s term/plot.png ]] || ! grep -q 'Time = 00Z01JAN1987' term.log ||
       grep -Eq '<RC> [1-9]|GX Package Error' term.log; then
        cat term.log >&2
        exit 1
    fi
    echo 'Packaged Term display drew cubed-sphere data'
fi
"${runner[@]}" HOME="$work" OPENGRADS_COLOR=0 "$(command -v python3)" - "$launcher" "$repo_root" "$docs" <<'PY'
import math
from pathlib import Path
import re
import subprocess
import sys

def run(*cmds, errors=0):
    p = subprocess.run([sys.argv[1], '-blu', '-d', 'gxdummy', '-h', 'Cairo'],
                       input='\n'.join((*cmds,'quit','')), universal_newlines=True,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30)
    assert p.returncode == 0 and 'GX Package Terminated' in p.stdout, p.stdout
    codes = [int(n) for n in re.findall(r'<RC> (-?\d+) </RC>',p.stdout)]
    assert sum(n>0 for n in codes) == errors, p.stdout
    grids = []
    lines = iter(p.stdout.splitlines())
    for line in lines:
        m = re.match(r'Printing Grid -- (\d+) Values -- Undef = (\S+)',line)
        if m:
            values = []
            while len(values)<int(m[1]):
                values.extend(map(float,next(lines).split()))
            grids.append([None if v==float(m[2]) else v for v in values])
    return p.stdout, grids

pr = ('set gxout print','set prnopts %.16g 20 1')
out, grids = run('csopen Cube.h5 faces','q file','q time',*pr,'d theta','d packed',
                 'set x 7','set y 7','set z 1 2','d theta','d lev',
                 'close 1','csopen Cube.h5 faces interface','set x 7','set y 7',
                 'd w','d w_integral','d lev')
assert 'Time = 00:00:00.025Z02JAN2000' in out, out
assert 'Xsize = 23  Ysize = 17' in out, out
net = [None]*(23*17)
for f,(x,y) in enumerate([(6,6),(18,6),(12,6),(0,6),(6,12),(6,0)]):
    for j in range(5):
        for i in range(5):
            net[(y+j)*23+x+i] = f*25+j*5+i
assert grids[0] == net, out
assert grids[1] == [None if v in (None,0,1) else 2*v+5 for v in net], out
assert grids[2:] == [[0,1000],[100,350],[0],[1000],[200]], out

# Compare every projected sample to exhaustive nearest-center search in 3D.
points = []
for f in range(6):
    for j in range(-2,3):
        for i in range(-2,3):
            a,b = math.tan(i*math.pi/10),math.tan(j*math.pi/10)
            xyz = [(1,a,b),(-1,-a,b),(-a,1,b),(a,-1,b),(-b,a,1),(b,a,-1)][f]
            points.append([v/math.sqrt(1+a*a+b*b) for v in xyz])
out, grids = run('csopen Cube.h5 map 36 19',*pr,'set z 2','d theta',
                 'set lon -20 20','set lat 0','d theta')
world,wrap = grids
assert len(world)==37*19 and wrap==world[9*37+34:9*37+36]+world[9*37:9*37+3], out
for pos,value in enumerate(world):
    j,i = divmod(pos,37)
    lon,lat = math.radians(i*10),math.radians(j*10-90)
    q = (math.cos(lat)*math.cos(lon),math.cos(lat)*math.sin(lon),math.sin(lat))
    dots = [sum(a*b for a,b in zip(q,p)) for p in points]
    assert 1000<=value<1150 and max(dots)-dots[int(value)-1000]<1.e-12, (i,j,value)
    if i==36: assert value==world[pos-36]

out,_ = run('csopen bad.h5 faces','csopen Cube.h5 map 20 1','csopen Cube.h5 faces',
            'pdefwrite impossible','set gxout shaded','d theta','printim net.png',
            'reinit','csopen Cube.h5 map','set mproj robinson','set gxout shaded',
            'd theta','printim world.png','close 1',errors=3)
for name in ('net.png','world.png'):
    assert Path(name).read_bytes().startswith(b'\x89PNG'), out
out,_ = run('run '+sys.argv[3]+'/cubed_sphere.gs Cube.h5 theta 1 K')
for name in ('faces.png','map.png'):
    assert Path(name).read_bytes().startswith(b'\x89PNG'), out
# Both CTL projections use the same snapshot data as csopen. A gap at
# time 4 and a second pass backwards exercise template close/reopen.
def ctl(name, mode, axes, pattern='cube_%tm6.h5', nt=4):
    text = f"""DSET ^{pattern}
DTYPE hdf5_grid
OPTIONS template
PDEF 5 5 cubed_sphere {mode}
{axes}
ZDEF 2 LEVELS 100 350
TDEF {nt} LINEAR 00Z01JAN2000 1hr
UNDEF -12345
VARS 2
Step0/Theta=>temp 2 z,f,y,x Temperature
Step0/packed=>surface 0 f,y,x Surface
ENDVARS
"""
    Path(name).write_text(text)
    return text

native = 'XDEF 23 LINEAR 1 1\nYDEF 17 LINEAR 1 1'
global_axes = 'XDEF 36 LINEAR 0 10\nYDEF 19 LINEAR -90 10'
descriptor = ctl('faces.ctl','faces',native)
ctl('map.ctl','map',global_axes)
for mode,expected,x,y,base in [('faces',net,7,7,0),('map',world,1,10,12)]:
    out,grids = run('open '+mode+'.ctl','q ctlinfo',*pr,
                    'set z '+('1' if mode=='faces' else '2'),'d temp',
                    f'set x {x}',f'set y {y}','set z 1','set t 1 4','d temp',
                    'set t 1 3','define saved=temp+3','d saved',
                    'set t 2','d ave(temp,t=1,t=4)','set t 1','d temp',
                    'set z 1 2','set t 1 3','d temp')
    assert 'pdef 5 5 cubed_sphere '+mode in out and 'options template' in out, out
    assert 'Step0/Theta=>temp  2  z,f,y,x' in out and 'surface  0  f,y,x' in out, out
    assert grids[0]==expected, out
    assert grids[1:]==[[base,base+200,base+400,None],[base+3,base+203,base+403],
                      [base+200],[base],[base,base+1000,base+200,base+1200,base+400,base+1400]], out

    animation,_=run('open '+mode+'.ctl','set gxout shaded','set loopdim t',
                    'set t 1 3','d temp')
    assert animation.count('Contouring:')==3,animation
    # The absolute shade level number can exceed a 32-bit integer.
    near,_=run('open '+mode+'.ctl','set gxout shaded',
               'd 300+ave(temp,t=1,t=3)*1e-12','q shades')
    assert re.search(r'Number of levels = ([2-9]|[1-9][0-9]+)',near), near

# A regional grid straddling Greenwich and a one-based template.
ctl('region.ctl','map','XDEF 5 LINEAR -20 10\nYDEF 3 LINEAR -10 10','cube_%t6.h5',2)
out,grids=run('open region.ctl',*pr,'set y 2','set z 2','d temp',
              'set t 2','d temp','set x 3','set z 1','d surface')
assert grids==[[v+200 for v in wrap],[v+400 for v in wrap],[2*(400+12)+5]],out

# Fractional model steps must survive both directions across midnight.
def time_ctl(start, step):
    Path('clock.ctl').write_text(descriptor.replace('4 LINEAR 00Z01JAN2000 1hr',
                                                    f'3 LINEAR {start} {step}'))

point = ('open clock.ctl','set x 7','set y 7')
time_ctl('23:59:59.975Z31DEC2000','0.025sec')
out,grids = run(*point,'q ctlinfo',*pr,'set t 1 3','d temp','set t 2','q time',
                'd temp(time+0.025sec)','d temp(time-0.025sec)',
                'd ave(temp,t=1,t=3,0.05sec)','set time 00:00:00.025Z01JAN2001',
                'q dims','d temp','set t 1 3','set gxout line','d temp','printim clock.png')
assert 'tdef 3 linear 23:59:59.975Z31DEC2000 0.025sec' in out, out
assert 'Time = 00Z01JAN2001' in out and '00:00:00.025Z01JAN2001  T = 3' in out, out
assert grids == [[0,200,400],[400],[0],[200],[400]], out
assert Path('clock.png').stat().st_size>1000
for start,step,expected in [('00Z01JAN2000','30sec','00:01Z01JAN2000'),
                            ('00:00:59.999999999Z01JAN2000','0.000000001sec',
                             '00:01:00.000000001Z01JAN2000')]:
    time_ctl(start,step)
    out,grids = run(*point,'set t 3','q time','set time '+expected,*pr,'d temp')
    assert 'Time = '+expected in out and grids==[[400]], out
time_ctl('00:00:59.975Z01JAN2000','112.5sec')
out,grids = run(*point,'set t 3','q time',*pr,'d temp(time-112.5sec)')
assert 'Time = 00:04:44.975Z01JAN2000' in out and grids==[[200]], out
for start,step in [('00:00:60Z01JAN2000','1sec'),('00Z01JAN2000','0sec'),
                   ('00Z01JAN2000','0.0000000001sec')]:
    time_ctl(start,step)
    run('open clock.ctl',errors=1)

# A long fractional sequence must retain both its timestamp and its T index.
Path('long.ctl').write_text("""DSET ^Cube.h5
UNDEF -9999
XDEF 1 LINEAR 0 1
YDEF 1 LINEAR 0 1
ZDEF 1 LINEAR 1 1
TDEF 1000001 LINEAR 23:59:59.975Z28FEB2000 0.005sec
VARS 1
a 0 99 unused
ENDVARS
""")
out,_ = run('open long.ctl','set t 1000001','q time',
            'set time 01:23:19.975Z29FEB2000','q dims')
assert 'Time = 01:23:19.975Z29FEB2000  T = 1000001' in out, out

# One descriptor, two independent cached lookups. A switch resets an X/Y
# subset without changing time or height. Check every point on both grids.
hotnet = [v+1200 if v is not None else None for v in net]
hotmap = [world[j*37+(i+18)%36]+200 for j in range(19) for i in range(37)]
out,grids=run('open map.ctl',*pr,'set t 2','set z 2','set x 4','set y 3',
              'set csview faces','q csview','d temp','set csview map','q csview',
              'd temp','set csview faces','d temp','set csview map','d temp',
              'set csview wrong','set csview faces extra','d temp','q files',errors=2)
assert grids == [hotnet,hotmap,hotnet,hotmap,hotmap],out
assert 'File 1 C5 cubed sphere view: faces (23 x 17)' in out and 'File 1 C5 cubed sphere view: map (36 x 19)' in out,out
assert 'File 2 :' not in out,out

# Starting from a net synthesizes the same global sampling as csopen.
# Map axes are restored exactly, including non-wrapping regional grids.
out,grids=run('open faces.ctl',*pr,'d temp','set csview map','d temp',
              'set csview faces','d temp','reinit','csopen Cube.h5 map',*pr,
              'set lon -180 180','d theta','set csview faces','d theta')
assert grids[0]==grids[2]==grids[4]==net and len(grids[1])==21*11 and grids[1]==grids[3],out
out,grids=run('open region.ctl',*pr,'d temp','set csview faces','d temp',
              'set csview map','d temp','q ctlinfo','close 1')
assert len(grids[0])==15 and grids[0]==grids[2] and len(grids[1])==len(net),out
out,_=run('set csview faces','open '+sys.argv[2]+'/pytests/data/model.ctl',
          'set csview map','q csview','close 1',errors=3)
assert 'not a cubed sphere' in out,out

# Switching files must leave the other file alone, even before the first read.
out,_=run('open map.ctl','open faces.ctl','set csview faces','set dfile 2',
          'set csview map','q csview 1','q csview 2','set mproj robinson',
          'set gxout shaded','d temp','printim switched_map.png','clear',
          'set csview faces','set gxout shaded','d temp','printim switched_net.png')
assert 'File 1 C5 cubed sphere view: faces (23 x 17)' in out and 'File 2 C5 cubed sphere view: map (20 x 11)' in out,out
for name in ('switched_map.png','switched_net.png'):
    assert Path(name).read_bytes().startswith(b'\x89PNG'),out

# Both command paths must agree with the independently checked native net.
out,reference=run('sdfopen Cube.h5','q csview','q time',*pr,'d theta',
                  'set csview faces','d theta','d packed','close 1',
                  'sdfopen Cube.h5 faces interface','set x 7','set y 7','d w','d w_integral','d lev')
assert 'view: map (20 x 11)' in out and 'Time = 00:00:00.025Z02JAN2000' in out,out
assert reference[1:]==[net,[None if v in (None,0,1) else 2*v+5 for v in net],
                       [0],[1000],[200]],out
if Path('cube.bp').is_dir():
    out,grids=run('bpopen cube.bp','q csview','q ctlinfo',*pr,'d theta',
                   'set csview faces','d theta','set t 3','d packed','q time',
                   'set x 7','set y 7','set t 1 3','d theta','set t 2',
                   'set z 1 2','d lev','d theta','set z 1','d ave(theta,t=1,t=3)',
                   'set csview map','set lon 0 360','d theta','close 1',
                   'bpopen cube.bp faces interface','set x 7','set y 7',
                   'set t 3','d w','d w_integral','d lev')
    assert 'dtype bp5' in out and 'dtype hdf5_grid' not in out and 'restart_theta' not in out,out
    assert 'tdef 3 linear 00:00:00.025Z02JAN2000 0.025sec' in out,out
    assert 'Time = 00:00:00.075Z02JAN2000' in out,out
    assert grids[:3]==reference[:3],out
    assert grids[3:]==[[0,200,400],[100,350],[200,1200],[200],
                       [v+200 for v in reference[0]],[400],[1400],[200]],out
    Path('steps.ctl').write_text(descriptor.replace('cube_%tm6.h5','cube.bp')
        .replace('hdf5_grid','bp5').replace('OPTIONS template','').replace('Step0/','')
        .replace('TDEF 4','TDEF 3'))
    out,grids=run('open steps.ctl','set x 7','set y 7','set t 1 3',*pr,'d temp')
    assert grids==[[0,200,400]],out
    print('BP5 cube checks passed for automatic and CTL opens, views, steps and interface heights')
else:
    print('SKIP: BP5 cube checks need ADIOS2 and a BP5-enabled GrADS')

# The nearest neighbour, pole tie order, missing panels and shaded paths
# must be independent of the number of workers.
if re.search(r'^Config: .*\bopenmp\b',run('q config')[0],re.M):
    for threads in (1,4):
        run(f'set threads {threads}','sdfopen large.h5','set gxout fwrite',
            f'set fwrite map{threads}.bin','d theta','disable fwrite',
            'set mproj robinson','set gxout shaded','d theta',f'printim globe{threads}.png',
            'clear','set csview faces','set gxout shaded','d packed',f'printim faces{threads}.png')
    for prefix,ext in [('map','bin'),('globe','png'),('faces','png')]:
        data=Path(f'{prefix}1.{ext}').read_bytes()
        assert len(data)>1000 and data==Path(f'{prefix}4.{ext}').read_bytes(),prefix
    print('Cubed-sphere serial and parallel grid and image bytes agree')

# A single file needs no OPTIONS template. Reject a descriptor with a
# different native shape before selecting a hyperslab. Recover on reopen.
one=descriptor.replace('cube_%tm6.h5','Cube.h5').replace('OPTIONS template','').replace('TDEF 4','TDEF 1')
Path('one.ctl').write_text(one.replace('-12345','12'))
Path('wrong.ctl').write_text(one.replace('5 5 cubed_sphere','4 4 cubed_sphere')
                             .replace('XDEF 23','XDEF 19').replace('YDEF 17','YDEF 14'))
out,grids=run('open wrong.ctl','d temp','close 1','open one.ctl',*pr,
              'set x 9','set y 9','d temp','set x 10','d temp',errors=1)
assert grids==[[None],[13]],out
for old,new in [('XDEF 23','XDEF 22'),('5 5 cubed','5 4 cubed'),('faces','other'),
                ('z,f,y,x','z,y,x'),('0 f,y,x','0 y,f,x'),('DTYPE hdf5_grid',''),
                ('TDEF 1','TDEF 2')]:
    Path('invalid.ctl').write_text(one.replace(old,new))
    out,_=run('open invalid.ctl','open faces.ctl','close 1',errors=1)
    assert 'is open as file 1' in out, out
print('Cubed sphere checks passed for csopen, CTL views, time series, DEFINE and AVE')
PY
