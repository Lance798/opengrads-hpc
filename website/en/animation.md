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

![The last frame: cloud water path with contours of vertical wind](img/animation-whole.webp){ width="640" loading=lazy }

| Command | What it shows |
| --- | --- |
| `animate` | All times |
| `animate 1 24` | Times 1 to 24 |
| `animate 1 last 6` | Every sixth |
| `animate z 1 20` | Goes up through the levels instead |
| `animate -sec 0.5` | Waits half a second after each frame |
| `animate -free` | Each frame with levels of its own |

## As a movie

`-png` also writes every frame. Other programs put them together:

<!-- grads: skip -->

```grads
animate -png frame
```

```bash
ffmpeg -framerate 6 -i frame%03d.png -pix_fmt yuv420p clouds.mp4
magick -delay 15 frame*.png clouds.gif
```

In a terminal that shows pictures, the animation also stays as a repeating GIF
beside the prompt. See [Pictures in the terminal](terminal.md).
