# The commands behind a picture

After trying things out for a while, `q commands` tells which commands the
picture on the screen really needs:

```text
ga-> q commands
open model.ctl
set lev 500
set lon 60 200
set lat 0 65
set gxout shaded
d mag(ua,va)
cbarn
set gxout contour
d zg
draw title 500 hPa wind speed and height
* These draw the same picture, and it takes all of them.
```

What was drawn before the last `clear`, or undone, is not in the list. Neither
are settings that were replaced later or made no difference (`set cint 100`
where GrADS picks 100 by itself), nor files and variables that the picture does
not use.

| Command | Effect |
| --- | --- |
| `q commands` | List the fewest commands that draw the picture. |
| `q commands quick` | List them at once, without trying which ones are needed. |
| `q commands 120` | Take up to 120 seconds to try; without a number, 20. |
| `gxprint fig.gs` | Write them as a script that draws the picture anew. `printim fig.gs` is the same. |

`gxprint` replaces a script that it wrote itself, but never another one.

## Scripts

A script that only sets things and draws, such as `cbarn` or one of your own
that adds a frame, stays one command. So does any script that comes with GrADS.
A script that opens files or displays data is given by the commands it ran, with
their final values: after `run plot.gs`, the list shows what that run did.

In a script, `result` after `'q commands'` has the commands, a line each. A line
that starts with `*` says that something is amiss (below); there is none
otherwise.

## How it finds out

GrADS notes the commands that can matter to a picture as they are given. To see
which ones do, it starts another GrADS without a window, which draws the picture
with one command left out at a time, and compares the result with the original
line by line, colours and fonts included. This is quick for most pictures: a few
tenths of a second. One that takes long to draw takes longer to try, and there
is a limit of 20 seconds; Ctrl-C ends it at once. Either way you get the list as
far as it is known, with a remark.

Nothing else is done over again: commands that write files, run programs, or
wait for a click are never part of a trial.

| Remark | Meaning |
| --- | --- |
| It takes all of them | Without any one of them the picture is a different one. |
| No time to try doing without *n* of them | They draw the picture, but perhaps not all are needed. |
| Not tried out | The list should draw the picture; it was not drawn again to check. |
| But for the GrADS label in the corner | A display that gave numbers (`gxout stat`) came before the plot, and with it the label had gone. |
| Did not draw quite the same picture | Something that is not a command played a part, or a data file has changed since. |

Data are read from the same files, by the names you gave. Run the script from
the same directory, or put full names in.

## Animating a picture

`animate` repeats the picture on the screen for other times, whatever it is made
of. Draw it for one time as usual, then:

```text
ga-> set t 1
ga-> set gxout shaded
ga-> d qc
ga-> cbarn
ga-> set gxout contour
ga-> d w
ga-> animate
```

| Command | Effect |
| --- | --- |
| `animate` | All times of the file. |
| `animate 1 24` | Times 1 to 24. |
| `animate 1 last 6` | Every sixth time. |
| `animate z 1 20` | Levels instead of times; also `x`, `y`, and `e`. |

| Option, at the end | Effect |
| --- | --- |
| `-free` | Every frame picks its own levels and colours. Without it they are those of the picture you drew. |
| `-sec 0.5` | Wait half a second after each frame. |
| `-png name` | Also write the frames, as `name001.png`, `name002.png`, ... |

Each frame is shown when all of it is drawn, with its time in the lower right
corner. The last one stays as the picture. Ctrl-C stops the animation, and the
frame it had come to stays.

`set t 1 last` and then `d` animates one variable by itself. With two variables
that does not work, because each `d` runs through all the times on its own.
