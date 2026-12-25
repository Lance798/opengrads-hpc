#!/usr/bin/env bash
# NetCDF sdfopen/xdfopen regression test. GPLv2; see COPYING.

set -euo pipefail

repo_root="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_root="${OPENGRADS_BUILD_ROOT:-/tmp/opengrads-build-cpu}"
grads_binary="$build_root/src/grads"
launcher="${OPENGRADS_LAUNCHER:-$repo_root/opengrads}"
netcdf_fixture="$repo_root/pytests/data/model.nc"
test_root="$(mktemp -d /tmp/opengrads-sdf-test.XXXXXX)"
trap 'rm -rf -- "$test_root"' EXIT
xdf_fixture="$test_root/model.xdf"
printf 'dset %s\n' "$netcdf_fixture" > "$xdf_fixture"

if [[ ! -x "$grads_binary" && -x "$grads_binary.exe" ]]; then
  grads_binary="$grads_binary.exe"
fi
if [[ ! -x "$grads_binary" ]]; then
  printf 'NetCDF-enabled GrADS binary not found: %s\n' "$grads_binary" >&2
  exit 1
fi
if ! find "$build_root/src/.libs" -maxdepth 1 \
  \( -name 'libgxdummy*.so' -o -name 'libgxdummy*.dylib' -o -name 'libgxdummy*.dll' \) \
  -print -quit | grep -q .; then
  printf 'Headless GrADS plug-in not found in: %s\n' \
    "$build_root/src/.libs" >&2
  exit 1
fi

output="$(
  OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 \
    "$launcher" -bl -d gxdummy -h gxdummy <<GRADS_COMMANDS
q config
sdfopen $netcdf_fixture
q file
set gxout print
set x 1
set y 1
set z 1
set t 1
d ps
reinit
xdfopen $xdf_fixture
q file
quit
GRADS_COMMANDS
)"

check_text()
{
  local expected="$1"
  if ! grep -Fq -- "$expected" <<< "$output"; then
    printf 'SDF regression test did not find expected text: %s\n' "$expected" >&2
    printf '%s\n' "$output" >&2
    exit 1
  fi
}

check_text 'netcdf'
check_text "SDF file $netcdf_fixture is open as file 1"
check_text 'Surface pressure [hPa]'
check_text "Scanning Descriptor File:  $xdf_fixture"
open_count="$(grep -Fc "SDF file $netcdf_fixture is open as file 1" <<< "$output")"
if [[ "$open_count" -ne 2 ]]; then
  printf 'SDF regression test expected two successful opens, found %s.\n%s\n' \
    "$open_count" "$output" >&2
  exit 1
fi
if grep -Fq 'Unknown command' <<< "$output"; then
  printf 'SDF regression test encountered an unknown command.\n%s\n' "$output" >&2
  exit 1
fi

# Files sdfopen used to refuse: no X (or no Y) coordinate, Cartesian axes in
# metres, dimensions without coordinate variables, and 365-day calendars.
# The fixtures' CDL sources sit next to them in pytests/data/sdf.
sdf_fixtures="$repo_root/pytests/data/sdf"
cat > "$test_root/times.gs" <<'GRADS_SCRIPT'
function main(args)
'q file'
size=sublin(result,5)
nt=subwrd(size,12)
'q calendar'
cal=sublin(result,1)
out=''
t=1
while(t<=nt)
  'set t 't
  'q time'
  out=out' 'subwrd(result,3)
  t=t+1
endwhile
say args': 'cal' |'out
GRADS_SCRIPT

output="$(
  OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 \
    "$launcher" -bl -d gxdummy -h gxdummy <<GRADS_COMMANDS
sdfopen $sdf_fixtures/zonal_mean.nc
q file
set gxout print
set prnopts %g 4 1
set lev 1000 200
set t 2
d u
close 1
sdfopen $sdf_fixtures/cartesian.nc
q dims
set gxout print
set prnopts %g 4 1
set t 2
set z 2
d th
close 1
sdfopen $sdf_fixtures/no_coords.nc
q dims
close 1
sdfopen $sdf_fixtures/profile.nc
q file
set gxout print
set prnopts %g 3 1
set z 1 3
d t
close 1
sdfopen $sdf_fixtures/calendar_noleap.nc
run $test_root/times.gs noleap
sdfopen $sdf_fixtures/calendar_standard.nc
close 1
sdfopen $sdf_fixtures/calendar_standard.nc
run $test_root/times.gs standard
quit
GRADS_COMMANDS
)"

# No X: a single point, and the data reads along Y and Z.
check_text 'SDF file has no X coordinate -- X is a single point, as with XDEF 1 LINEAR 0 1.'
check_text 'Xsize = 1  Ysize = 4  Zsize = 3  Tsize = 2  Esize = 1'
check_text '101 102 103 104'
check_text '109 110 111 112'

# Cartesian X and Y in metres become degrees, as bpopen and a descriptor
# for a Cartesian model give them.
check_text "X and Y are Cartesian; mapped to degrees on GrADS's 6370 km sphere, centred on 0"
check_text 'X is varying   Lon = -0.00269839 to 0.00269839   X = 1 to 4'
check_text 'Y is varying   Lat = -0.00179893 to 0.00179893   Y = 1 to 3'
check_text '113 114 115 116'
check_text '121 122 123 124'

# Dimensions without coordinate variables count grid points.
check_text 'SDF file has no coordinate variable for X dimension x -- X counts grid points, 1 to 4.'
check_text 'X is varying   Lon = 1 to 4   X = 1 to 4'
check_text 'Y is varying   Lat = 1 to 3   Y = 1 to 3'

# A single column: neither X nor Y.
check_text 'SDF file has no Y coordinate -- Y is a single point, as with YDEF 1 LINEAR 0 1.'
check_text 'Xsize = 1  Ysize = 1  Zsize = 3  Tsize = 2  Esize = 1'
check_text '290 280 260'

# The same day numbers land on different dates in the two calendars, and a
# standard file opens once the 365-day one is closed.
check_text 'noleap: 365-day calendar in effect | 00Z28FEB2000 00Z01MAR2000 00Z02MAR2000'
check_text 'SDF Error: this file uses the standard calendar, but the open files use the 365-day one.'
check_text 'standard: standard calendar in effect | 00Z28FEB2000 00Z29FEB2000 00Z01MAR2000'

if grep -Fq 'not evenly spaced' <<< "$output"; then
  printf 'SDF regression test: an even time axis was called uneven.\n%s\n' "$output" >&2
  exit 1
fi

# Which file of a template has which day was counted in the standard calendar, so
# that from March of a leap year on each day had the values of the one before.
for month in 02 03; do
  cp "$sdf_fixtures/calendar_noleap.nc" "$test_root/month_2000$month.nc"
done
printf '%s\n' 'dset ^month_%y4%m2.nc' 'options template 365_day_calendar' \
  'tdef time 6 linear 26feb2000 1dy' > "$test_root/months.ctl"
output="$(
  printf 'xdfopen %s\nset gxout print\nset prnopts %%g 6 1\nset lon 0\nset lat 0\nset t 1 6\nd v\nquit\n' "$test_root/months.ctl" |
    OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 "$launcher" -bl -d gxdummy -h gxdummy 2>&1
)"
check_text '1 7 13 1 7 13 '

# An attribute missing_value with two numbers was written past the end of one.
output="$(
  printf 'sdfopen %s/two_missing.nc\nset gxout print\nset prnopts %%g 3 1\nd v\nq undef\nquit\n' "$sdf_fixtures" |
    OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 "$launcher" -bl -d gxdummy -h gxdummy 2>&1
)"
check_text '2 -9.99e+08 6 '
check_text '-9.99e+08 10 12 '
check_text 'Output undef value'

# The number types that came with NetCDF-4, in the data, in the missing value,
# and in "q attr"; a long list of whole numbers used to overrun its memory.
commands="sdfopen $sdf_fixtures/netcdf4_types.nc
q attr
set gxout stat"
for name in ub us ui il ul in; do
  commands+=$'\n'"q undef"$'\n'"d $name"
done
output="$(printf '%s\nquit\n' "$commands" |
  OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 \
    "$launcher" -bl -d gxdummy -h gxdummy 2>&1)"
if [[ "$(grep -c '^Undef count = 1  Valid count = 5$' <<< "$output")" -ne 6 ]]; then
  printf 'SDF regression test: a missing value was taken for data.\n%s\n' "$output" >&2
  exit 1
fi
if grep -Fq 'not supported' <<< "$output"; then
  printf 'SDF regression test: a NetCDF-4 type was not read.\n%s\n' "$output" >&2
  exit 1
fi
check_text 'ub Byte list 1 2 '
check_text 'us UInt16 _FillValue 65535'
check_text 'us UInt16 list 40000,2'
check_text 'ui UInt32 list 4000000000,2'
check_text 'il Int64 list -5000000000,2'
check_text 'ul UInt64 list 18446744073709551615,2'
check_text 'in Int32 many 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20'
check_text 'in String words alpha'
check_text 'in String words beta gamma'

# The same file through the HDF5 interface: "q attr" before and after data
# were read. It used to crash before, and to find nothing after.
if grep -Eq '^#define USEHDF5 1$' "$build_root/src/config.h" 2> /dev/null; then
  cat > "$test_root/hdf5.ctl" <<CTL
dset $sdf_fixtures/netcdf4_types.nc
dtype hdf5_grid
undef 65535 _FillValue
xdef 3 linear 100 10
ydef 2 linear 10 10
zdef 1 levels 1000
tdef 1 linear 00z01jan2020 1hr
vars 1
us 0 y,x us
endvars
CTL
  output="$(
    OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 \
      "$launcher" -bl -d gxdummy -h gxdummy 2>&1 <<GRADS_COMMANDS
open $test_root/hdf5.ctl
q attr
set gxout stat
d us
q attr
quit
GRADS_COMMANDS
  )"
  check_text 'Undef count = 1  Valid count = 5'
  if [[ "$(grep -c '^us UInt16 list 40000 2' <<< "$output")" -ne 2 ]]; then
    printf 'SDF regression test: the HDF5 attributes are not there.\n%s\n' "$output" >&2
    exit 1
  fi
fi

# Names of up to 256 characters, and a time axis with uneven steps, which
# GrADS does not have: it says that its times are not the ones of the file.
output="$(
  OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 \
    "$launcher" -bl -d gxdummy -h gxdummy 2>&1 <<GRADS_COMMANDS
sdfopen $sdf_fixtures/long_names.nc
q attr
set gxout stat
d a_variable_name
close 1
sdfopen $sdf_fixtures/uneven_times.nc
set t 3
q time
quit
GRADS_COMMANDS
)"
check_text 'found by its long name'
check_text 'the long attribute'
check_text 'Undef count = 0  Valid count = 6'
check_text 'Warning: the times in this file are not evenly spaced, and GrADS counts from the first two.'
check_text 't=3 is labelled 02:00Z01JAN2020, but is 05:00Z01JAN2020 in the file.'

# Levels and times without coordinate variables count, as X and Y do. A file
# that is cut short reads as zeros beyond its end, which is said, and one that
# is whole is not suspected. A descriptor with fewer dimensions than the file
# has for a variable used to write past the end of a list, and crash.
head -c 1200000 "$netcdf_fixture" > "$test_root/cut.nc"
cat > "$test_root/dimensions.ctl" <<CTL
dset $netcdf_fixture
dtype netcdf
undef 1e+20
xdef 72 linear 0 5
ydef 46 linear -90 4
zdef 1 levels 1000
tdef 5 linear 00z02jan1987 1dy
vars 2
ta=>few 0 y,x temperature
ps=>ps 0 t,y,x pressure
endvars
CTL
output="$(
  OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 \
    "$launcher" -bl -d gxdummy -h gxdummy 2>&1 <<GRADS_COMMANDS
sdfopen $sdf_fixtures/no_levels.nc
q file
set gxout print
set prnopts %g 3 1
set y 2
set z 3
set t 2
d v
q time
close 1
sdfopen $netcdf_fixture
close 1
sdfopen $test_root/cut.nc
close 1
open $test_root/dimensions.ctl
set gxout stat
d few
d ps
quit
GRADS_COMMANDS
)"
check_text 'SDF file has no coordinate variable for Z dimension lev -- Z counts grid points, 1 to 3.'
check_text 'SDF file has no time values for dimension time -- T counts its steps, 1 to 2, labelled in 1-minute intervals from 00Z01JAN2000.'
check_text 'Xsize = 3  Ysize = 2  Zsize = 3  Tsize = 2  Esize = 1'
check_text '124 125 126'
check_text 'Time = 00:01Z01JAN2000'
check_text 'cut.nc is cut short: 1200000 bytes instead of 25'
if [[ "$(grep -c 'is cut short' <<< "$output")" -ne 1 ]]; then
  printf 'SDF regression test: a whole file was called short.\n%s\n' "$output" >&2
  exit 1
fi
check_text 'Error: Variable ta has 4 dimensions in the file, but 2 in the descriptor'
check_text 'Undef count = 0  Valid count = 3358'

# A single level in Pa was at 500.99 hPa instead of 500, so that nothing was there
# to draw, and levels of 1000, 900, and 800 hPa were at -8900 and so on. Which way
# levels without units go was left to chance.
for levels in 'level_pa:500 500:101' 'levels_pa:1000 800:101 201 301' 'levels_plain:1 3:101 201 301'; do
  IFS=: read -r levels range values <<< "$levels"
  output="$(
    printf 'sdfopen %s/%s.nc\nset gxout print\nset prnopts %%g 3 1\nset lat 10\nset lon 100\nset z 1 last\nd v\nquit\n' \
      "$sdf_fixtures" "$levels" | OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 \
      "$launcher" -bl -d gxdummy -h gxdummy 2>&1
  )"
  check_text "LEV set to $range "
  if ! grep -Eqx "$values *" <<< "$output"; then
    printf 'SDF regression test: the levels of %s are not in order: %s\n%s\n' "$levels" "$values" "$output" >&2
    exit 1
  fi
done

# A descriptor may fix a dimension (t,1,z,y,x), which 1.0.14 to 1.0.16 read
# wrongly and 1.0.17 not at all. Dimensions that it lists but the variable does
# not have, as z,y,x for a profile, are left out, by the lengths of the others:
# with a compressed file they were a division by zero, else numbers from anywhere.
# With pressure at one level, the reader has to go on with the right one, too.
for dtype in netcdf hdf5_grid; do
  if [[ "$dtype" == hdf5_grid ]] && ! grep -Eq '^#define USEHDF5 1$' "$build_root/src/config.h" 2> /dev/null; then
    continue
  fi
  cat > "$test_root/more.ctl" <<CTL
dset $sdf_fixtures/more_dims.nc
dtype $dtype
undef -999
xdef 5 linear 100 1
ydef 4 linear 10 1
zdef 3 linear 1 1
tdef 2 linear 00z01jan2020 1hr
vars 6
w=>w0 3 t,0,z,y,x wind
w=>w1 3 t,1,z,y,x wind
rho=>rho 3 z,y,x density
rho=>rhot 3 t,z,y,x density
ps=>ps 3 t,z,y,x pressure
ps=>ps2 0 t,y,x pressure
endvars
CTL
  output="$(
    OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 GA_PROGRESS=off \
      "$launcher" -bl -d gxdummy -h gxdummy 2>&1 <<GRADS_COMMANDS
open $test_root/more.ctl
set gxout print
set prnopts %g 5 1
set z 1 3
set y 2
set x 3
set t 2
d w1
d rho*2
d rhot*3
set z 3
set y 1 4
set x 1 5
d w0
d w1
d ave(w1,t=1,t=2)+0.5
d rho+w1*0
d ps
d ps-ps2
set gxout stat
d rhot
q file
quit
GRADS_COMMANDS
  )"
  check_text '11012 11112 11212'
  check_text '24 22 20'
  check_text '36 33 30'
  check_text '10230 10231 10232 10233 10234'
  check_text '11200 11201 11202 11203 11204'
  check_text '11230 11231 11232 11233 11234'
  check_text '6200.5 6201.5 6202.5 6203.5 6204.5'
  check_text '10 10 10 10 10'
  check_text '130 131 132 133 134'
  check_text '0 0 0 0 0'
  check_text 'Min, Max = 10 10'
  check_text 'rhot  3  t,z,y,x  density'
done

# The files of a template: each has its own scale factor, offset, and missing
# value, as monthly files of a reanalysis do, and here also another order of the
# variables, one of them without the time. What the first file had was used for
# all of them, in OpenGrADS too. A missing attribute is said once.
for dtype in netcdf hdf5_grid; do
  if [[ "$dtype" == hdf5_grid ]] && ! grep -Eq '^#define USEHDF5 1$' "$build_root/src/config.h" 2> /dev/null; then
    continue
  fi
  cat > "$test_root/packed.ctl" <<CTL
dset $sdf_fixtures/packed_%t1.nc
options template
dtype $dtype
undef -999 _FillValue
unpack scale_factor add_offset
xdef 3 linear 100 1
ydef 2 linear 10 1
zdef 1 linear 1 1
tdef 2 linear 00z01jan2020 1hr
vars 2
u=>u 0 t,y,x wind
v=>v 0 t,y,x wind
endvars
CTL
  sed 's/_FillValue/no_such_attribute/' "$test_root/packed.ctl" > "$test_root/unmarked.ctl"
  cat > "$test_root/packed.xdf" <<XDF
dset $sdf_fixtures/packed_%t1.nc
options template
xdef lon 3 linear 100 1
ydef lat 2 linear 10 1
tdef time 2 linear 00z01jan2020 1hr
XDF
  output="$(
    OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 GA_PROGRESS=off \
      "$launcher" -bl -d gxdummy -h gxdummy 2>&1 <<GRADS_COMMANDS
open $test_root/packed.ctl
set gxout print
set prnopts %g 6 1
set t 1
d u
d v
set t 2
d u
d v
set t 1
d v+0.5
d ave(u,t=1,t=2)
set x 2
set y 1
set t 1 2
d u*10
d v*10
close 1
open $test_root/unmarked.ctl
set t 1
d u
d ave(u,t=1,t=2)
set t 2
d u
close 1
xdfopen $test_root/packed.xdf
set t 2
d u+0.25
quit
GRADS_COMMANDS
  )"
  check_text '1 2 3 4 5 -9.99e+08'
  check_text '2.25 3.25 4.25 5.25 6.25 -9.99e+08'
  check_text '101 102 103 104 105 -9.99e+08'
  check_text '2 3 4 5 6 -9.99e+08'
  check_text '102 103 104 105 106 -9.99e+08'
  check_text '101.5 102.5 103.5 104.5 105.5 -9.99e+08'
  check_text '1.5 2.5 3.5 4.5 5.5 -9.99e+08'
  check_text '20 30'
  check_text '1020 1030'
  if [[ "$(grep -c 'arning.*"no_such_attribute"' <<< "$output")" -ne 1 ]] ||
     [[ "$(grep -c '"no_such_attribute" does not exist' <<< "$output")" -gt 1 ]]; then
    printf 'SDF regression test: a missing attribute was not said once.\n%s\n' "$output" >&2
    exit 1
  fi
done

# More than a hundred dimensions, one whose name has more than 128 letters, and a variable that has them all.
python3 - "$test_root/dimensions.nc" <<'PY'
import struct
import sys

def text(s):
    s = s.encode()
    return struct.pack('>i', len(s))+s.ljust((len(s)+3)//4*4, b'\0')

dimensions = [('d%03d' % n, 1) for n in range(150)]+[('pressure_'+'of_the_level_'*15, 2), ('time', 2), ('lat', 3), ('lon', 4)]
z, t, y, x = range(150, 154)
variables = [('lon', [x], 'degrees_east', [0, 10, 20, 30]), ('lat', [y], 'degrees_north', [0, 10, 20]),
             (dimensions[z][0], [z], 'hPa', [1000, 850]), ('time', [t], 'hours since 2020-01-01 00:00', [0, 6]),
             ('v', [t, z, y, x], 'm', range(48)), ('all', range(154), 'm', range(48))]
# names: more than fifteen letters, a digit in front, signs that mean something else in an expression, and another script
variables += [(name, [t, y, x], str(n), [100*n+k for k in range(24)]) for n, name in enumerate((
    'Mass_Mixing_Ratio_of_Cloud', 'Mass_Mixing_Ratio_of_Rain', '2m_temperature', 'T-surface', '水氣'), 1)]
def header(begin):
    out = b'CDF\1'+struct.pack('>3i', 0, 10, len(dimensions))+b''.join(text(name)+struct.pack('>i', size) for name, size in dimensions)
    out += struct.pack('>4i', 0, 0, 11, len(variables))
    for name, shape, units, values in variables:
        out += text(name)+struct.pack('>%di' % (len(shape)+1), len(shape), *shape)+struct.pack('>2i', 12, 1)+text('units')
        out += struct.pack('>i', 2)+text(units)+struct.pack('>3i', 5, 4*len(values), begin)
        begin += 4*len(values)
    return out
with open(sys.argv[1], 'wb') as out:
    out.write(header(len(header(0))))
    for variable in variables:
        out.write(struct.pack('>%df' % len(variable[3]), *variable[3]))
PY
output="$(
  OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 \
    "$launcher" -bl -d gxdummy -h gxdummy 2>&1 <<GRADS_COMMANDS
sdfopen $test_root/dimensions.nc
q file
q attr
q dims
set gxout print
set prnopts %g 4 1
set lev 850
set t 2
d v
quit
GRADS_COMMANDS
)"
check_text 'Xsize = 4  Ysize = 3  Zsize = 2  Tsize = 2  Esize = 1'
check_text '36 37 38 39'
check_text '44 45 46 47'
check_text 'v String units m'

# The names are asked for as they are in the file, in capitals or not. With 15 letters, as names were cut before,
# the first one that begins with them is found.
names=(mass_mixing_ratio_of_cloud Mass_Mixing_Ratio_of_Rain 2m_temperature t_surface 水氣 mass_mixing_rat)
commands="sdfopen $test_root/dimensions.nc
q ctlinfo"
again="open $test_root/names.ctl"
for name in "${names[@]}"; do
  commands+=$'\n'"d $name"$'\n'"d ave($name,x=1,x=2)*2e0"
  again+=$'\n'"d $name"$'\n'"d ave($name,x=1,x=2)*2e0"
done
for round in 1 2; do
  output="$(printf 'set gxout print\nset prnopts %%g 4 1\n%s\nset y 1\n%s\nq file\nquit\n' "${commands%%$'\n'*}" "${commands#*$'\n'}" |
    OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 "$launcher" -bl -d gxdummy -h gxdummy 2>&1)"
  for value in 100 200 300 400 500; do
    check_text "$value $((value+1)) $((value+2)) $((value+3))"
    check_text "$((2*value+1))"
  done
  if [[ "$(grep -c '^100 101 102 103' <<< "$output")" -ne 2 ]]; then
    printf 'SDF regression test: a name of 15 letters does not find its variable.\n%s\n' "$output" >&2
    exit 1
  fi
  check_text '     mass_mixing_ratio_of_rain  0  t,y,x  Mass_Mixing_Ratio_of_Rain'
  check_text '     t_surface  0  t,y,x  T-surface'
  # what q ctlinfo gives is a descriptor with the same names
  if [[ "$round" -eq 1 ]]; then
    sed -n '/^dset /,/^endvars/p' <<< "$output" > "$test_root/names.ctl"
    commands="$again"
  fi
done

# Scripts take the number of the file from the second line of the result, so
# that remarks about its axes come after the lines that all files have.
printf 'dset %s\n' "$sdf_fixtures/uneven_times.nc" > "$test_root/uneven.xdf"
cat > "$test_root/lines.gs" <<GRADS_SCRIPT
function main(args)
'sdfopen $sdf_fixtures/zonal_mean.nc'
say 'second line, 'subwrd(sublin(result,2),8)' ,'subwrd(sublin(result,8),1)' 'subwrd(sublin(result,8),6)
'sdfopen $sdf_fixtures/cartesian.nc'
say 'second line, 'subwrd(sublin(result,2),8)' ,'subwrd(sublin(result,3),1)' 'subwrd(sublin(result,3),5)
'sdfopen $sdf_fixtures/uneven_times.nc'
say 'second line, 'subwrd(sublin(result,2),8)' ,'subwrd(sublin(result,3),1)' 'subwrd(sublin(result,3),3)
'xdfopen $test_root/uneven.xdf'
say 'second line, 'subwrd(sublin(result,2),8)' ,'subwrd(sublin(result,3),1)' 'subwrd(sublin(result,3),3)
'quit'
GRADS_SCRIPT
output="$(
  OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 \
    "$launcher" -blc "run $test_root/lines.gs" -d gxdummy -h gxdummy 2>&1 < /dev/null
)"
check_text 'second line, 1 ,SDF coordinate'
check_text 'second line, 2 ,X Cartesian;'
check_text 'second line, 3 ,Warning: times'
check_text 'second line, 4 ,Warning: times'

# An attribute for sdfwrite may be as long as the command, and comes back
# from the file whole; over 511 characters it was written past its buffer.
long_text="$(printf 'start%01500dend' 0)"
output="$(
  OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 \
    "$launcher" -bl -d gxdummy -h gxdummy 2>&1 <<GRADS_COMMANDS
sdfopen $sdf_fixtures/uneven_times.nc
define a=u
set sdfattr a String note $long_text
set sdfattr $long_text String note x
set sdfwrite $test_root/written.nc
sdfwrite a
close 1
sdfopen $test_root/written.nc
q attr
quit
GRADS_COMMANDS
)"
check_text "a String note $long_text"
check_text 'the variable name of an attribute is too long'

# Mistakes in a descriptor are reported; these ended GrADS: a coordinate
# variable before DTYPE BUFR, a DTYPE without a type, and a blank in a pair.
descriptor()
{
  printf '%s\n' 'dset ^absent.dat' "$@" 'undef -999' 'title mistakes' \
    'xdef 3 linear 0 1' 'ydef 3 linear 0 1' 'zdef 1 levels 1000' 'tdef 1 linear 00z01jan2020 1hr' \
    'vars 2' 'u 0 99 u' 'v 0 99 v' 'endvars' > "$test_root/mistakes.ctl"
  output="$(printf 'open %s\nq undef\nquit\n' "$test_root/mistakes.ctl" |
    OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 \
      "$launcher" -bl -d gxdummy -h gxdummy 2>&1)"
  check_text 'Output undef value'
}
descriptor 'xvar lon' 'yvar lat' 'tvar hh' 'dtype bufr'
check_text 'a DTYPE BUFR entry must come first'
descriptor 'dtype'
check_text 'Assuming data file type is grid'
descriptor 'vectorpairs u, v'
check_text 'VECTORPAIRS entry v is not a pair, such as u,v without a blank'

printf 'SDF regression test passed: NetCDF sdfopen, data read, and xdfopen are available;\n'
printf '  files without X or Y, Cartesian axes, bare dimensions, and both calendars open;\n'
printf '  NetCDF-4 number types, long names, and uneven times are read or reported.\n'
