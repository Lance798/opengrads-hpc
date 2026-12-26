# Animations

## One variable

Give a range of times to a map, and `d` runs through it:

```grads
open cloud.ctl
set mpdraw off
set gxout shaded
set clevs 1 50 100 200 300
set t 1 last
d zint(qc*rho)*1000
```

`set loopincr 3` <span class="since" title="Only in opengrads-hpc, since this version">1.0.16+</span> takes every third time.

## The whole picture <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span> {#the-whole-picture data-toc-label="The whole picture"}

Two variables on top of each other don't work that way, since each `d` would run
through all times by itself. Draw the picture for one time as it should look. Then
`animate` draws all of it again for every time, with the same levels and colors.

```grads
open cloud.ctl
set mpdraw off
set t 3
color 0 400 50 -kind white->(30,90,160)
d zint(qc*rho)*1000
xcbar -edge triangle
set gxout contour
set ccolor 2
set clevs 0.5 1 2
d w(z=12)
draw title Cloud water path and rising air
animate
```

![Cloud water path with contours of vertical wind, at all times](img/animation-whole.webp){ width="640" loading=lazy }

| Command | What it shows |
| --- | --- |
| `animate` | All times |
| `animate 1 24` | Times 1 to 24 |
| `animate 1 last 6` | Every sixth |
| `animate z 1 20` | Goes up through the levels instead |
| `animate -sec 0.5` | Shows each frame for half a second |
| `animate -free` | Each frame with levels of its own |
| `animate -mp4 clouds` <span class="since" title="Only in opengrads-hpc, since this version">1.0.18+</span> | Makes a movie, `clouds.mp4`, see [below](#as-a-movie) |
| `animate -gs movie` <span class="since" title="Only in opengrads-hpc, since this version">1.0.18+</span> | Writes a script with a loop instead |

Ctrl-C stops on the way. Afterwards `undo` <span class="since" title="Only in opengrads-hpc, since this version">1.0.18+</span> brings back the picture from
before the animation.

## A loop to change <span class="since" title="Only in opengrads-hpc, since this version">1.0.18+</span> {#a-loop-to-change data-toc-label="A loop to change"}

For what `animate` does not offer, let it write the script and go on from there.
Draw the picture for one time as above, then:

<!-- grads: skip -->

```grads
animate -gs movie
```

`movie.gs` opens the files, runs through the times with `while`, and draws the
picture in a function, `frame(t)`:

<!-- grads: skip -->

```grads title="movie.gs"
'set dbuff on'
t = 1
while (t <= 7)
  rc = frame(t)
  'swap'
  t = t + 1
endwhile
```

Add your own commands to `frame`: a second panel, or a title that changes. Options
belong there, too, since each frame begins with `reset settings`, which gives them their
defaults. At the end of `frame` the time is in `label`, so for a title with the time put
`'draw title Cloud water at 'label` before `return`. Save the script under another
name, since `animate` replaces the ones that it wrote itself.

## As a movie <span class="since" title="Only in opengrads-hpc, since this version">1.0.18+</span> {#as-a-movie data-toc-label="As a movie"}

Draw the picture for one time, then:

<!-- grads: skip -->

```grads
animate -mp4 clouds white
animate 1 last 2 -mp4 clouds -fps 10 white x1600 y1200
```

The movie has 6 frames a second, or as many as `-fps` says. PowerPoint, Keynote,
browsers, and phones play it. It also works without a display, in a batch job.

GrADS leaves this to the program ffmpeg: `apt install ffmpeg`, `brew install ffmpeg`,
`conda install -c conda-forge ffmpeg`, or a module of the cluster. Without it, the frames
stay as pictures in `clouds.frames`, and GrADS prints the command that makes the movie of
them on another computer.

`-png frame` writes every frame as a file of its own, for example for a GIF:

<!-- grads: skip -->

```grads
animate -png frame white
```

```bash
magick -delay 15 frame*.png clouds.gif
```

In a terminal that shows pictures, the animation also stays as a repeating GIF
beside the prompt. See [Pictures in the terminal](terminal.md).
