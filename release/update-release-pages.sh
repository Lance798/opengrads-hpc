#!/usr/bin/env bash
# Writes the text of releases that are out already again, from docs/RELEASE_NOTES.md:
#
#   release/update-release-pages.sh 1.0.14 1.0.15
#
# Only the text changes, not the files, the date, or which release is the latest. The
# texts from before are kept in release-dist/old-release-pages. It needs gh, signed in to
# an account that may change the repository. On GitHub, the workflow "Release pages" runs it.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
repo="${GITHUB_REPOSITORY:-Lance798/opengrads-hpc}"
kept="$root/release-dist/old-release-pages"

if [[ $# -eq 0 ]]; then
  printf 'Usage: %s VERSION...\n' "$0" >&2
  exit 2
fi

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

# Every text and every release is there before the first page changes.
latest="$(gh api "repos/$repo/releases/latest" --jq .tag_name)"
for version in "$@"; do
  python3 "$root/release/release_notes.py" --version "$version" --output "$work/$version.new"
  gh api "repos/$repo/releases/tags/v$version" --jq .id > "$work/$version.id"
  gh api "repos/$repo/releases/tags/v$version" --jq .body > "$work/$version.old"
done

mkdir -p "$kept"
for version in "$@"; do
  if [[ "$(tr -d '\r' < "$work/$version.old")" == "$(cat "$work/$version.new")" ]]; then
    printf '%-11s is up to date\n' "$version"
    continue
  fi
  cp "$work/$version.old" "$kept/v$version.md"
  # GitHub makes a release that is changed the latest one, unless told otherwise
  is_latest=false
  if [[ "v$version" == "$latest" ]]; then is_latest=true; fi
  gh api -X PATCH "repos/$repo/releases/$(cat "$work/$version.id")" --silent \
    -F "body=@$work/$version.new" -f "make_latest=$is_latest"
  printf '%-11s https://github.com/%s/releases/tag/v%s\n' "$version" "$repo" "$version"
done

now="$(gh api "repos/$repo/releases/latest" --jq .tag_name)"
if [[ "$now" != "$latest" ]]; then
  printf 'The latest release was %s and is %s now. Set it again on its page.\n' "$latest" "$now" >&2
  exit 1
fi
