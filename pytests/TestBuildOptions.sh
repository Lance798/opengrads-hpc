#!/usr/bin/env bash
# The parts of GrADS that a build leaves out have to compile, too: HDF4 and GRIB2,
# which the downloads do not have, and what is there without NetCDF, HDF5, and
# other libraries. Only the compiler looks at them, with headers that declare what
# they use, so that the libraries are not needed. GPLv2; see COPYING.

set -euo pipefail

build_root="${OPENGRADS_BUILD_ROOT:-/tmp/opengrads-build-cpu}"
if [[ ! -f "$build_root/src/Makefile" ]]; then
  printf 'No Makefile in %s/src\n' "$build_root" >&2
  exit 1
fi
# where the Makefile has the source, which may be a relative path
source_root="$(sed -n 's/^srcdir = *//p' "$build_root/src/Makefile" | head -n 1)"
test_root="$(mktemp -d /tmp/opengrads-options-test.XXXXXX)"
trap 'rm -rf -- "$test_root"' EXIT

cat > "$test_root/mfhdf.h" <<'HEADER'
/* What GrADS uses of the HDF4 library */
#pragma once
#include <stdint.h>
typedef int8_t int8; typedef uint8_t uint8; typedef int16_t int16; typedef uint16_t uint16;
typedef int32_t int32; typedef uint32_t uint32; typedef float float32; typedef double float64;
typedef char char8; typedef unsigned char uchar8; typedef int intn; typedef void *VOIDP;
enum {DFNT_UCHAR8=3, DFNT_CHAR8=4, DFNT_FLOAT32=5, DFNT_FLOAT64=6, DFNT_INT8=20, DFNT_UINT8=21, DFNT_INT16=22,
      DFNT_UINT16=23, DFNT_INT32=24, DFNT_UINT32=25, DFACC_READ=1};
#define FAIL (-1)
#define H4_MAX_VAR_DIMS 32
#define H4_MAX_NC_DIMS 5000
#define H4_MAX_NC_NAME 256
intn Hishdf (const char *);
intn Hgetlibversion (uint32 *, uint32 *, uint32 *, char *);
int32 SDstart (const char *, int32);
intn SDend (int32);
intn SDfileinfo (int32, int32 *, int32 *);
int32 SDselect (int32, int32);
intn SDendaccess (int32);
intn SDgetinfo (int32, char *, int32 *, int32 *, int32 *, int32 *);
int32 SDnametoindex (int32, const char *);
int32 SDgetdimid (int32, intn);
intn SDdiminfo (int32, char *, int32 *, int32 *, int32 *);
intn SDattrinfo (int32, int32, char *, int32 *, int32 *);
int32 SDfindattr (int32, const char *);
intn SDreadattr (int32, int32, VOIDP);
intn SDreaddata (int32, int32 *, int32 *, int32 *, VOIDP);
HEADER
cat > "$test_root/grib2.h" <<'HEADER'
/* What GrADS uses of the GRIB2 library */
#pragma once
#define G2_VERSION "none"
typedef int g2int; typedef unsigned int g2intu; typedef float g2float;
typedef struct gribfield {
  g2int version,discipline,*idsect,idsectlen; unsigned char *local; g2int locallen,ifldnum,griddef,ngrdpts,numoct_opt,interp_opt,num_opt,
    *list_opt,igdtnum,igdtlen,*igdtmpl,ipdtnum,ipdtlen,*ipdtmpl,num_coord; g2float *coord_list; g2int ndpts,idrtnum,idrtlen,*idrtmpl,
    unpacked,expanded,ibmap,*bmap; g2float *fld;
} gribfield;
g2int g2_info (unsigned char *, g2int *, g2int *, g2int *, g2int *);
g2int g2_getfld (unsigned char *, g2int, g2int, g2int, gribfield **);
void g2_free (gribfield *);
void gbit (unsigned char *, g2int *, g2int, g2int);
void seekgb (FILE *, g2int, g2int, g2int *, g2int *);
HEADER

# check NAME 'MACRO=VALUE ...' FILE.c ...: compile them with another config.h
check()
{
  local name="$1" macros="$2" macro file line expression='' failed=0
  shift 2
  for macro in $macros; do
    expression+="s/^#define ${macro%=*} .*/#define ${macro%=*} ${macro#*=}/;s,^/\\* #undef ${macro%=*} \\*/,#define ${macro%=*} ${macro#*=},;"
  done
  sed "$expression" "$build_root/src/config.h" > "$test_root/config.h"
  for macro in $macros; do
    grep -q "^#define ${macro%=*} ${macro#*=}\$" "$test_root/config.h" || printf '#define %s %s\n' "${macro%=*}" "${macro#*=}" >> "$test_root/config.h"
  done
  for file in "$@"; do
    line="$(cd "$build_root/src" && make -n -W "$source_root/$file.c" "$file.o" 2> /dev/null | grep -m 1 -- " -c -o $file.o" || true)"
    if [[ -z "$line" ]]; then
      printf 'No command to compile %s.c with in %s/src/Makefile\n' "$file" "$build_root" >&2
      exit 1
    fi
    # the compiler, and what comes before the name of the object; config.h and the headers above are found first
    line="$(sed -E "s/^.*(AM_V_[A-Z]+\)|;) *//; s/ -c -o $file\\.o.*//; s/ -MT [^ ]+//; s/ -M[DP]( |\$)/ /g; s/ -MF [^ ]+//" <<< "$line")"
    if ! (cd "$build_root/src" && eval "${line%% *} -I'$test_root' ${line#* } -Werror=implicit-function-declaration -Werror=int-conversion \
          -Werror=incompatible-pointer-types -fsyntax-only '$source_root/$file.c'") > "$test_root/$file.log" 2>&1; then
      printf '%s.c does not compile %s:\n' "$file" "$name" >&2
      grep -m 5 'error' "$test_root/$file.log" >&2 || head -5 "$test_root/$file.log" >&2
      failed=1
    fi
  done
  [[ "$failed" -eq 0 ]]
  printf 'compiles %s: %s\n' "$name" "$*"
}

check 'with HDF4' 'USEHDF=1' gacfg gaddes gaio gaquery gasdf gauser
check 'with GRIB2' 'GRIB2=1' gacfg gaddes gagmap gahelp gaio gauser gautil grib2scan gribmap
check 'with HDF4 alone' 'USEHDF=1 USENETCDF=0 HAVENETCDF4=0 USEHDF5=0 USEADIOS2=0' gaddes gaio gaquery gasdf gauser gahelp
if grep -q '^#define USEADIOS2 1' "$build_root/src/config.h"; then
  check 'with BP5 but without HDF5' 'USEHDF5=0' gacube gaadios gaddes gaio gauser
fi
check 'without the libraries' 'USENETCDF=0 HAVENETCDF4=0 USEHDF5=0 USEADIOS2=0 GEOTIFF=0 USESHP=0 READLINE=0' \
  gacfg gacube gaddes gadraw gaexpr gafunc gagx gahelp gaio gapict gaquery gaset gasdf gatime gauser gautil grads gscrpt
printf 'Build options passed\n'
