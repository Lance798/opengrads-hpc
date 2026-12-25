#!/usr/bin/env bash
# What is calculated, drawn, and said, beside OpenGrADS 2.2.1.oga.1. Added in
# 2026. GPLv2; see COPYING.
#
# Thousands of expressions, pictures, and commands are given to the program of
# OPENGRADS_BUILD_ROOT, and its answers have to be those that are stored in
# pytests/original. Where they are not the original's, the reason is stored
# with them. See pytests/original/README.md, also for how to store new ones.
set -euo pipefail
repo_root="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_root="${OPENGRADS_BUILD_ROOT:-$repo_root/build}"
test_root="$(mktemp -d /tmp/opengrads-original.XXXXXX)"
trap 'rm -rf -- "$test_root"' EXIT

OPENGRADS_BUILD_ROOT="$build_root" PYTHONDONTWRITEBYTECODE=1 \
  python3 "$repo_root/pytests/original/compare.py" "$test_root" "$@"
printf 'Original checks passed: calculations, pictures, and texts\n'
