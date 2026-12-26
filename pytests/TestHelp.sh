#!/usr/bin/env bash
# Added in 2026 for help <name>. GPLv2; see COPYING.
#
# 1. Every entry of the tables in gahelp.c says what it does, and the page it
#    names is there: one of the GrADS documentation (cola/doc) or of docs/.
#    The language of scripts has the statements and functions of gscrpt.c.
# 2. help <name> finds commands, settings, functions, parts of the language,
#    and scripts, by any case and with an argument list after the name; a word
#    that goes with a setting (shaded); the closest name, or what has to do
#    with a word that nothing is called by. help <part> lists a part.
# 3. A script tells about itself: its function help or usage, the comments it
#    begins with, or the usage it prints. All the bundled ones have a line in
#    help scripts. A script of the user's comes first, by its path too.
# 4. The text reaches the result of a script.

set -euo pipefail
export LC_ALL=C                          # the output has bytes that are no characters

repo_root="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_root="${OPENGRADS_BUILD_ROOT:-/tmp/opengrads-build-cpu}"
launcher="${OPENGRADS_LAUNCHER:-$repo_root/opengrads}"

tmp="${TMPDIR:-/tmp}"
work="$(mktemp -d "${tmp%/}/opengrads-help-test.XXXXXX")"
work="$(CDPATH= cd -P -- "$work" && pwd)"
trap 'rm -rf -- "$work"' EXIT

fail()
{
  printf 'FAIL: %s\n' "$1" >&2
  [[ -n "${2:-}" ]] && printf '%s\n' "$2" >&2
  exit 1
}

# 1. The tables
python3 - "$repo_root" "$work" <<'PYTHON'
import os, re, sys
root, work = sys.argv[1:3]
text = open(root + '/cola/src/gahelp.c').read()
field = r'(NULL|(?:"(?:[^"\\]|\\.)*"\s*)+)'
names = {}
for table in ('cmds', 'sets', 'qrys', 'funcs', 'draws', 'lang'):
    body = text[text.index('static const struct gahelp %s[] = {' % table):]
    body = body[:body.index('\n};')]
    rows = re.findall(r'\n  \{' + r',\s*'.join([field] * 6) + r'\}', body)
    rows = [[''.join(re.findall(r'"((?:[^"\\]|\\.)*)"', cell)) for cell in row] for row in rows]
    assert rows.pop() == [''] * 6, table + ' does not end with NULL'
    assert len(rows) == body.count('\n  {') - 1, table + ' has a row that is not as the others'
    for name, usage, example, words, what, page in rows:
        assert usage, name + ' has no usage'
        assert what and what[-1] in '.?', '%s %s: %s' % (table, name, what)
        assert len(what) <= 200, name + ' says too much'
        assert not page or os.path.exists('%s/cola/doc/%s.html' % (root, page)) or \
            os.path.exists('%s/%s' % (root, page)), '%s %s: no page %s' % (table, name, page)
    names[table] = [row[0] for row in rows]
    assert len(set(names[table])) == len(rows), table + ' has a name twice'
script = open(root + '/cola/src/gscrpt.c').read()
functions = set(re.findall(r'cmpwrd ?\(name,"(\w+)"\)', script))
missing = (functions | set('if while break continue return exit say prompt pull function'.split())) - set(names['lang'])
assert not missing, 'the language lacks %s' % sorted(missing)
for table, listed in names.items():
    open(work + '/' + table, 'w').write('\n'.join(listed) + '\n')
PYTHON

grads()
{
  OPENGRADS_BUILD_ROOT="$build_root" OPENGRADS_COLOR=0 GA_PROGRESS=off HOME="$work/home" \
    "$launcher" -bl -d gxdummy -h gxdummy 2>&1
}

# What follows a command in the output, up to the next prompt
block()
{
  awk -v a="ga-> $1" '$0==a {on=1; next} on && /^ga-> / {exit} on' <<< "$out"
}

# after a command there is this line, or for has: this text in one
line()
{
  local text; text="$(block "$1")"
  grep -Fqx -- "$2" <<< "$text" || fail "after \"$1\" no line \"$2\"" "$text"
}
has()
{
  local text; text="$(block "$1")"
  grep -Fq -- "$2" <<< "$text" || fail "after \"$1\" there is no \"$2\"" "$text"
}
hasnot()
{
  local text; text="$(block "$1")"
  if grep -Fq -- "$2" <<< "$text"; then fail "after \"$1\" there is \"$2\"" "$text"; fi
}

# 2. Names
mkdir -p "$work/home" "$work/run"
cd "$work/run"
{
  for part in commands functions language; do printf 'help %s\n' "$part"; done
  for part in set query draw; do printf 'help %s\n' "$part"; done
  for name in $(cat "$work/cmds" "$work/funcs" "$work/lang"); do printf 'help %s\n' "$name"; done
  for name in $(cat "$work/sets"); do printf 'help set %s\n' "$name"; done
  for name in $(cat "$work/qrys"); do printf 'help q %s\n' "$name"; done
  for name in $(cat "$work/draws"); do printf 'help draw %s\n' "$name"; done
  cat <<'CMDS'
help
HELP Set GxOut
help ave(ts, t=1
help query dims now
help gxout
help shaded
help canvas
help set gxot
help q fiel
help gxot
help cbran
help histogram
help seasonal
help nosuchthingatall
help set
help sub
quit
CMDS
} > "$work/names.cmds"
out="$(grads < "$work/names.cmds")"
count=0
while read -r table before; do
  before="${before:+$before }"
  while read -r name; do
    text="$(block "help $before$name")"
    shown="$name"
    case "$table:$name" in
      cmds:q) shown=query;;                          # the command by its full name
      sets:* | qrys:* | draws:*) shown="$before$name";;
    esac
    grep -Fq -- "$shown:  " <<< "$text" && grep -Fq '  Usage: ' <<< "$text" ||
      fail "help $before$name does not describe it" "$text"
    count=$((count+1))
  done < "$work/$table"
done <<'TABLES'
cmds
funcs
lang
sets set
qrys q
draws draw
TABLES
line help 'Basic Commands:'
line help '   help set gxout     help ave     help animate'
line 'HELP Set GxOut' '  e.g.   set gxout shaded'
line 'help ave(ts, t=1' '  Usage: ave(expr, dim1, dim2 <,tinc> <,-b>)'
line 'help query dims now' '  Usage: q dims'
has 'help gxout' 'set gxout:  '
has 'help gxout' 'q gxout:  '
line 'help shaded' 'shaded is a word for:  set gxout'
line 'help shaded' '  e.g.   set gxout shaded'
line 'help canvas' 'canvas is a word for:  c, clear'
line 'help set gxot' 'set has no option gxot.'
has 'help set gxot' '  Did you mean: gxout'
has 'help q fiel' '  Did you mean: file, files?'
line 'help gxot' 'There is no command, setting, function, or script gxot.'
line 'help gxot' 'Did you mean: set gxout?'
line 'help cbran' 'Did you mean: cbarn?'
line 'help histogram' 'These have to do with it:'
has 'help histogram' '  bhist  '
line 'help nosuchthingatall' 'There is no command, setting, function, or script nosuchthingatall.'
hasnot 'help nosuchthingatall' 'These have to do'
hasnot 'help gxot' 'Usage: help'
[[ "$(block 'help set' | grep -c '^  set ')" -ge "$(grep -c . "$work/sets")" ]] || fail 'help set does not list all settings'

# 3. Scripts
mkdir "$work/run/dir.gs" "$work/home/gs"
printf '* mine - Does what I need.\r\n*\r\n* mine <expr>\r\n\r\nsay "hello"\r\n' > mine.gs
printf '%s\n' '* 畫雲的個案，每個時間一張圖' '* 作者 我' "'d w'" > cloud.gs
printf '%s\n' "_v='2.5'" 'function mytool(args)' '* get the arguments' 'if (args="")' '  usage()' '  return' 'endif' "'d 'args" \
  'return' 'function usage()' "  say 'mytool '_v' - Draws it.'" '  say ""' "  say '  Usage: mytool expr'" 'return' > mytool.gs
printf '%s\n' 'function late(args)' '* get the argument' 'if (args="")' "  say 'usage: late expr'" "  say '  as in: late ts'" 'endif' > late.gs
: > empty.gs
printf "'d ts'\n" > plain.gs
head -c 3000 /dev/zero | tr '\0' 'x' > long.gs
python3 -c 'import random; random.seed(3); open("noise.gs", "wb").write(b"* " + bytes(random.randrange(256) for i in range(4000)))'
printf '* hist - My own histogram.\n' > hist.gs
cp mytool.gs "$work/home/gs/faraway.gs"
printf '%s\n' "'help ave'" 'say "LINES "sublin(result,1)"|"sublin(result,2)' "'help mine'" 'say "MINE "sublin(result,2)' > inside.gs
{
  printf 'help scripts\n'
  for name in mine mine.gs cloud mytool late empty plain long noise hist dir ./mytool '~/gs/faraway' color subplot cbarn; do
    printf 'help %s\n' "$name"
  done
  for script in "$repo_root"/lib/scripts/*.gs "$repo_root"/lib/scripts/gscript/*.gs; do
    name="${script##*/}"; printf 'help %s\n' "${name%.gs}"
  done
  printf 'run inside.gs\nquit\n'
} > "$work/scripts.cmds"
out="$(grads < "$work/scripts.cmds" | tr -d '\000')"
line 'help mine' 'mine:  a script, mine.gs'
line 'help mine' '  mine <expr>'
line 'help mine.gs' 'mine:  a script, mine.gs'
line 'help cloud' '  畫雲的個案，每個時間一張圖'
line 'help mytool' '  mytool 2.5 - Draws it.'
line 'help mytool' '    Usage: mytool expr'
hasnot 'help mytool' 'get the arguments'
line 'help late' '  usage: late expr'
line 'help late' '    as in: late ts'
hasnot 'help late' 'get the argument'
line 'help empty' '  It has no description.'
line 'help plain' '  It has no description.'
has 'help noise' 'noise:  a script, noise.gs'
has 'help long' 'long:  a script, long.gs'
line 'help hist' '  hist - My own histogram.'
line 'help ./mytool' 'mytool:  a script, ./mytool.gs'
line 'help ~/gs/faraway' "faraway:  a script, $work/home/gs/faraway.gs"
line 'help dir' 'There is no command, setting, function, or script dir.'
has 'help color' '    color 0.08r2 - Set color table for drawing.'
has 'help color' '      -xcbar xcbar-args: Run xcbar.gs to draw color bar.'
has 'help subplot' 'USAGE: subplot <ntot> <idx>'
has 'help cbarn' 'run cbarn sf vert xmid ymid'
grep -Fqx 'LINES ave:  Mean along a dimension, weighted by the grid spacing. tinc takes every so many steps; -b keeps to the exact ends.|  Usage: ave(expr, dim1, dim2 <,tinc> <,-b>)' <<< "$out" &&
  grep -Fqx 'MINE   mine - Does what I need.' <<< "$out" || fail "a script does not get the text of help" "$(tail -5 <<< "$out")"
list="$(block 'help scripts')"
own="$(sed '/^Scripts that come with/,$d' <<< "$list")"
theirs="$(sed '1,/^Scripts that come with/d' <<< "$list")"
grep -Eq '^  mine +Does what I need\.$' <<< "$own" && grep -Eq '^  cloud +畫雲的個案，每個時間一張圖$' <<< "$own" &&
  grep -Eq '^  mytool +Draws it\.$' <<< "$own" || fail 'help scripts does not list the scripts of this directory' "$own"
scripts=0
for script in "$repo_root"/lib/scripts/*.gs; do
  name="${script##*/}"; name="${name%.gs}"
  text="$(grep -E "^  $name +[^ ]" <<< "$theirs" || true)"
  [[ $(grep -c . <<< "$text") == 1 ]] || fail "help scripts does not say what $name does" "$text"
  has "help $name" "$name:  a script, "
  hasnot "help $name" 'It has no description.'
  scripts=$((scripts+1))
done
printf 'Help checks passed: %d names in the tables, %d scripts, scripts of the user, words and lists\n' "$count" "$scripts"
