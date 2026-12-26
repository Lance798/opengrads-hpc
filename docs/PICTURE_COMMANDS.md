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
| `q commands 60` | Take up to 60 seconds to try; without a number, 10. |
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
line by line, colours and fonts included. What the picture took to calculate it
gets from the first one, which kept it, so this is quick even if a `d` took a
minute: a few tenths of a second for most pictures.

It takes longer if the picture has very many lines, or if a command can only be
judged by reading and calculating again. There is a limit of 10 seconds, and you
get the list as far as it is known then, with a remark. Ctrl-C ends it without a
list.

Nothing else is done over again: commands that write files, run programs, or
wait for a click are never part of a trial.

| Remark | Meaning |
| --- | --- |
| It takes all of them | Without any one of them the picture is a different one. |
| No time to try doing without *n* of them | They draw the picture, but perhaps not all are needed. |
| May not be needed, but to try means to calculate again | The same, for the commands it names. `q commands 60` tries them. |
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
| `-sec 0.5` | Show each frame for half a second. `-fps 2` is the same. |
| `-png name` | Also write the frames, as `name001.png`, `name002.png`, ... |
| `-mp4 name` | Also make a movie of them, `name.mp4`. |
| `white`, `x1600 y1200` | Background and size of these pictures, as for `gxprint`. |
| `-gs name` | Do not show it, but write a script that does, `name.gs`. |

Each frame is shown when all of it is drawn, with its time in the lower right
corner. The last one stays as the picture. Ctrl-C stops the animation, and the
frame it had come to stays. Either way, one `undo` brings back the picture from
before.

`set t 1 last` and then `d` animates one variable by itself. With two variables
that does not work, because each `d` runs through all the times on its own.

### As a movie

```text
ga-> animate -mp4 clouds white
Created MP4 file clouds.mp4 (7 frames, 1.17 s)
```

It has 6 frames a second, unless `-fps 10` or `-sec 0.5` say otherwise, and
players for H.264 take it: PowerPoint, Keynote, browsers, phones. It works in
batch mode, too: `opengrads -blc "run movie.gs"`.

The movie is made by [ffmpeg](https://ffmpeg.org), which is not part of GrADS:
`apt install ffmpeg`, `brew install ffmpeg`, `conda install -c conda-forge
ffmpeg`, or a module of your cluster. Without it, `animate` says so, keeps the
frames in `clouds.frames/001.png`, `002.png`, ..., and prints the command that
makes the movie of them, for a computer that has ffmpeg.

With `-png frame -mp4 clouds` the frames are `frame001.png` and so on, and stay.
Otherwise they are in `clouds.frames` until the movie is made. Ctrl-C on the way
leaves the ones up to then there; the next `animate -mp4 clouds` begins anew.

### As a script with a loop

`animate -gs movie` writes the animation as a script, `movie.gs`, for you to
change. It opens the files, goes through the times in a `while` loop, and calls
a function that draws the picture for one of them:

```text
'reinit'
'open cloud.ctl'

'set dbuff on'
t = 1
while (t <= 7)
  rc = frame(t)
  'swap'
  t = t + 1
endwhile

* Leaving double buffering clears the page, so draw the last one to stay
'set dbuff off'
rc = frame(7)
'set timelab on'
return

* The picture for one time
function frame(t)
  'reset settings'
  'set t 't
  'set timelab off'
  'set gxout shaded'
  'set clevs 0 50 100 150 200 250 300'
  'd zint(qc*rho)*1000'
  'cbarn'
  ...
```

`reset settings` gives all options their defaults, so that nothing is left from the
frame before. What you add belongs into `frame`, too, after that line.

Range and options go along: `animate 1 last 6 -png frame -gs movie` has a loop
over every sixth time that also writes the files, and with `-mp4 clouds` the
script makes the movie at its end. As with `gxprint`, only a
script that `animate` wrote itself is replaced; give yours another name before
you change it.

`q commands` after an animation lists the commands of its last frame.
