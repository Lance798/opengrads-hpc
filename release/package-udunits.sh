#!/usr/bin/env bash
# A working sdfopen needs the UDUNITS database as well as libudunits2.
set -euo pipefail

target="$1/share/udunits"
candidates=()
if [[ -n "${UDUNITS2_XML_PATH:-}" ]]; then
  candidates+=("$(dirname -- "$UDUNITS2_XML_PATH")")
fi
if [[ "$(uname -s)" == Darwin ]]; then
  prefix="$(brew --prefix udunits)"
  while IFS= read -r xml; do
    candidates+=("$(dirname -- "$xml")")
  done < <(find -L "$prefix/share" -name udunits2.xml -print)
fi
candidates+=(/usr/share/udunits /usr/share/xml/udunits /usr/local/share/udunits
             /usr/local/share/xml/udunits)
for directory in "${candidates[@]}"; do
  [[ -r "$directory/udunits2.xml" ]] || continue
  mkdir -p "$target"
  # Copy regular files even when a module symlinks them outside its prefix.
  install -m 0644 "$directory"/udunits2*.xml "$target/"
  exit 0
done

printf 'Cannot bundle the UDUNITS database. Set UDUNITS2_XML_PATH to udunits2.xml.\n' >&2
exit 1
