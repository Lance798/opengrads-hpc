#!/usr/bin/env bash
# The suites, with a program that is checked for memory errors. Added in 2026.
# GPLv2; see COPYING.
#
#   pytests/memory-checks.sh BUILD [SUITE...]
#
# builds GrADS in the directory BUILD with AddressSanitizer and
# UndefinedBehaviorSanitizer, or brings it up to date, and runs the suites
# below, or those named (TestIf, or TestTimeRoll:bp5 for one of its file
# formats). Reading or writing outside of what belongs to it, using memory
# that was released, or an overflow of a whole number ends the program at that
# place, and with it the suite. What was wrong is printed at the end.
#
# OPENGRADS_ADIOS2_ROOT is the directory of ADIOS2, such as adios2 in the one
# that release/build-dependencies.sh fills. Without it, BP5 files are left out.
set -euo pipefail

if (( $# < 1 )); then
  sed -n '5p' "$0" | cut -c5- >&2
  exit 2
fi
repo_root="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
mkdir -p "$1"
build_root="$(CDPATH= cd -- "$1" && pwd)"
shift
adios2_root="${OPENGRADS_ADIOS2_ROOT:-}"
jobs="${OPENGRADS_BUILD_JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || printf 2)}"

# What takes long or watches the clock is left to the other builds: TestInterrupt,
# TestProgress, TestTermDisplay, and TestNetCDFTimeWorkers.
suites=(TestOriginal TestSDFOpen TestOpenMP TestIf TestRoll TestVersion TestAveSection TestUndo TestPrompt TestHelp
  TestGscript TestVVMTopo TestClearCanvas TestVectorExport TestDefineNames TestDimensions TestSetCommand
  TestQueryCommand TestCommands TestDrawCommand TestDescriptor TestSelfDescribing TestCubedSphere TestAxisScale TestExtremeValues TestScriptLanguage TestFunctionResults TestPlotDetails TestPictureCommands
  TestSpatialReductions:binary TestSpatialReductions:h5 TestTimeSpatialFunctions:h5 TestTimeFileInputs:h5
  TestTimeRoll:h5 TestPerformance:h5)
if [[ -n "$adios2_root" ]]; then
  suites+=(TestBP5 TestZSlice TestZInt TestReductionIO TestSaturation TestSpatialReductions:bp5
    TestTimeSpatialFunctions:bp5 TestTimeFileInputs:bp5 TestTimeRoll:bp5 TestPerformance:bp5)
  export LD_LIBRARY_PATH="$adios2_root/lib:$adios2_root/lib64${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi
if (( $# )); then
  suites=("$@")
fi

if [[ ! -f "$build_root/src/Makefile" ]]; then
  # shellcheck source=../release/system-libraries.sh
  source "$repo_root/release/system-libraries.sh"
  checks=-fsanitize=address,undefined
  mkdir -p "$build_root/src" "$build_root/lib"
  (cd "$build_root" &&
     CFLAGS="-O1 -g $checks -fno-sanitize-recover=undefined -fno-omit-frame-pointer" \
     LDFLAGS="${LDFLAGS:+$LDFLAGS }$checks" \
       "$repo_root/cola/configure" --enable-dyn-supplibs --enable-openmp --enable-sdfopen \
         --with-opengrads --without-gadap ${adios2_root:+--with-adios2="$adios2_root"})
fi
make -C "$build_root/src" --jobs "$jobs" \
  grads libgxdummy.la libgxdX11.la libgxdCairo.la libgxdTerm.la libgxpCairo.la

# GrADS leaves releasing its memory to the system when it ends, and asks what
# it gets from malloc, so neither is an error.
export ASAN_OPTIONS=detect_leaks=0:allocator_may_return_null=1:verify_asan_link_order=0:detect_stack_use_after_return=1
export UBSAN_OPTIONS=print_stacktrace=1
export OPENGRADS_BUILD_ROOT="$build_root"
logs="$build_root/memory-checks"
rm -rf -- "$logs"
mkdir -p "$logs"
export logs repo_root

run_suite()
{
  local suite="${1%%:*}" format="" name="${1/:/-}" begun=$SECONDS
  [[ "$1" == *:* ]] && format="${1#*:}"
  if env ${format:+GA_TEST_TIME_FORMAT="$format"} ASAN_OPTIONS="$ASAN_OPTIONS:log_path=$logs/$name.report" \
       bash "$repo_root/pytests/$suite.sh" > "$logs/$name.log" 2>&1; then
    printf 'ok      %4d s  %s\n' $((SECONDS - begun)) "$1"
  else
    printf 'FAILED  %4d s  %s\n' $((SECONDS - begun)) "$1"
    touch "$logs/$name.failed"
  fi
}
export -f run_suite

printf '%s\n' "${suites[@]}" | xargs -P "$jobs" -I{} bash -c 'run_suite "$1"' _ {}

shopt -s nullglob
bad=0
for failed in "$logs"/*.failed; do
  suite="$(basename -- "$failed" .failed)"
  bad=$((bad + 1))
  printf '\n=== %s\n' "$suite"
  tail -n 60 "$logs/$suite.log"
done
# A suite may pass although a program in it ended early.
for report in "$logs"/*.report.*; do
  bad=$((bad + 1))
  printf '\n=== %s\n' "$(basename -- "$report")"
  head -n 60 "$report"
done
if (( bad )); then
  exit 1
fi
printf 'Memory checks passed: %d suites\n' "${#suites[@]}"
