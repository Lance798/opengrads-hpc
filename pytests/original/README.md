# What the original program answers

`pytests/TestOriginal.sh` gives this program about 10,500 expressions, pictures,
and commands, and compares the answers with those stored here. So a change of the
source that should not change any result can be checked in less than a minute, on
every platform, against OpenGrADS 2.2.1.oga.1 as well as against this program as
it was before.

| File | What it holds |
|---|---|
| `calculations.txt` | `d` with expressions: every function, averages over every kind of range, grids with uneven latitudes, months, ensembles, stations, defined variables, and expressions made up at random |
| `pictures.txt` | Every kind of picture, with the settings that have to do with it |
| `texts.txt` | What `q`, `set`, `open`, `sdfopen`, and other commands print, also after mistakes |
| `descriptors.txt` | The descriptors that `texts.txt` opens, right ones and wrong ones |
| `compare.py` | Writes the data, asks, and compares |
| `record.py` | Asks the original program, and stores what it answers |
| `drawn.c` | A printing plug-in that writes what is drawn as numbers |

## How the answers read

    @ open grid.ctl ; set gxout print ; set lon 50 ; set lat 20 ; set t 3
    > d ave(u,t=1,t=8)
     1 0 2.31406 2.31406 2.31406 0
    > d fndlvl(t,250,lev=1000,lev=200)
    ! fndlvl looks for a number here
    -fails
    +1 0 445.703 445.703 445.703 0

`@` starts a section with the commands that come first, `>` is what is asked. A
line that starts with a blank is the answer of both programs. Where they differ,
`!` tells why, `-` is the answer of the original, and `+` that of this program.

- An expression has one line: how many values, how many of them missing, the
  least, the greatest, the mean, and a mean in which each place has its own
  weight, so that values in the wrong place are noticed.
- A picture has a line for each color and what was drawn in it: the length of the
  lines and where their middle is, the area of what is filled, and how much of it
  can be seen in the end. These numbers depend neither on Cairo nor on fonts.
- A text is as it was printed.

Calculations are asked in several ways: with the settings as they are, point by
point (`GA_SPATIAL_BATCH=off`, one thread), from whole sections
(`GA_SPATIAL_BATCH=force`, four threads), and from files that hold the same
numbers in another order, in one file for each time, or under long names, which
the original does not take. All have to give the same.

## When an answer changes

If it should not have changed, the change of the source is wrong. If it should,
store the new answers. This needs the original program, which is only there for
Linux on x86-64:

    https://sourceforge.net/projects/opengrads/files/grads2/2.2.1.oga.1/
    Linux (64 Bits)/opengrads-2.2.1.oga.1-bundle-x86_64-pc-linux-gnu-glibc_2.17.tar.gz
    SHA-256 b656d8ffccf5adcd9c54a9a437f9d50fdf1375dffa81fd4397cdd7d9464e8f86

Unpack it, build this program, and give the directory `Contents` of the archive:

    OPENGRADS_BUILD_ROOT=build python3 pytests/original/record.py /tmp/original \
      opengrads-2.2.1.oga.1/Contents

`record.py` has the lists of what is asked. Where the answers of the two programs
differ, it needs a reason, in the list `DIFFERENT`, and writes nothing without
one. Look at the difference of the files before committing them:
`git diff --stat pytests/original` shows how many answers changed.
