# Titles, axes, maps, and panels

## Titles and labels

```grads
open model.ctl
set lat 34
set lon 60 240
set lev 1000 100
set gxout shaded
set grads off
set timelab off
set xlopts 1 5 0.16
set ylopts 1 5 0.16
set ylint 200
d ua
cbarn
set string 1 c 6
set strsiz 0.2
draw title Zonal wind at 34N [m/s]
draw ylab Pressure [hPa]
```

![A section with larger axis labels and a title](img/axes-labels.webp){ width="640" loading=lazy }

| Setting | What it does |
| --- | --- |
| `draw title text` | Title above the plot. A backslash starts a second line: `one\two` |
| `draw xlab text`, `draw ylab text` | Names of the axes |
| `set grads off` | Leaves out "GrADS/COLA" in the corner; for the next plot |
| `set timelab off` | Leaves out the time of day in the corner; stays |
| `set xlopts 1 5 0.16` | X axis: color, thickness, size of the labels |
| `set xlint 30`, `set ylint 200` | Distance between labels |
| `set xlevs 90 120 150` | Labels exactly there |
| `set xlabs a \| b \| c` | Your own text, spread evenly |
| `set ylab %.1f` | Format of the numbers |
| `set xlab off` | No labels on this axis |
| `set grid off` | No dotted lines. `horizontal`, `vertical` for some of them |
| `set frame off` | No frame |

## Text, lines, and boxes

Places on the page are in inches from the lower left corner. A landscape page is
11 by 8.5 inches. To mark a place on the map, ask for its position first:

```grads
open model.ctl
set lon 100 150
set lat 10 45
set gxout shaded
d ts-273.15
q w2xy 121.5 25
```

```text title="Output"
X = 4.91667  Y = 3.75
```

```grads
set line 0
draw mark 3 4.92 3.75 0.2
set line 1 1 6
draw mark 2 4.92 3.75 0.2
set string 1 l 6
set strsiz 0.18
draw string 5.06 3.75 Taipei
```

![A map with a labeled circle at Taipei](img/axes-mark.webp){ width="640" loading=lazy }

| Command | What it draws |
| --- | --- |
| `draw string x y text` | Text. `set string color position thickness angle` and `set strsiz size` before |
| `draw line x1 y1 x2 y2` | A line. `set line color style thickness` before |
| `draw rec x1 y1 x2 y2` | A box; `recf` a filled one |
| `draw mark type x y size` | A symbol: 1 cross, 2 open circle, 3 closed circle, 4 open square, 5 closed square |

## The map

<!-- grads: open model.ctl ; set lev 500 ; set gxout shaded -->

<div class="gallery" markdown>
<figure markdown>
![mres and hires are finer than the default lowres](img/axes-hires.webp){ loading=lazy }
<figcaption markdown>
**Finer coastlines** `mres` and `hires` are finer than the default `lowres`.

```grads
set lon 116 126
set lat 20 28
set mpdset hires
set map 1 1 6
d ta-273.15
```
</figcaption>
</figure>
<figure markdown>
![North pole in the center; sps for the south](img/axes-polar.webp){ loading=lazy }
<figcaption markdown>
**Polar** North pole in the center; `sps` for the south.

```grads
set mproj nps
set lon 0 360
set lat 20 90
d zg
```
</figcaption>
</figure>
<figure markdown>
![Needs these ranges. mollweide is another one](img/axes-robinson.webp){ loading=lazy }
<figcaption markdown>
**Whole globe** Needs these ranges. `mollweide` is another one.

```grads
set mproj robinson
set lon -180 180
set lat -90 90
d ta-273.15
```
</figcaption>
</figure>
<figure markdown>
![Half of the globe, 180 degrees wide](img/axes-orthogr.webp){ loading=lazy }
<figcaption markdown>
**From space** Half of the globe, 180 degrees wide.

```grads
set mproj orthogr
set lon 30 210
set lat -90 90
d ta-273.15
```
</figcaption>
</figure>
</div>

| Setting | What it does |
| --- | --- |
| `set mpdset hires` | Coastline data; stays on |
| `set map 15 1 3` | Color, style, and thickness of the coastlines |
| `set mpt 1 off` | Leaves out one kind of line: 0 coasts, 1 countries, 2 US states |
| `set mpdraw off` | No map at all |
| `set mproj scaled` | Fills the page, without keeping the shape of the map |
| `basemap L 15` | Fills land with color 15, `basemap O 15` the ocean. Draw it last |

## Several plots on a page

`subplot` <span class="since" title="Only in opengrads-hpc, since this version">1.0.9+</span> divides the page: how many plots there are, which one comes next,
and in how many columns. `-rowmajor 1` goes row by row. Set the region first.

```grads
open model.ctl
set lon 60 180
set lat 0 60
set gxout shaded
subplot 4 1 2 -rowmajor 1
set lev 850
d ta-273.15
draw title 850 hPa
subplot 4 2 2 -rowmajor 1
set lev 700
d ta-273.15
draw title 700 hPa
subplot 4 3 2 -rowmajor 1
set lev 500
d ta-273.15
draw title 500 hPa
subplot 4 4 2 -rowmajor 1
set lev 200
d ta-273.15
draw title 200 hPa
```

![Four maps on one page](img/axes-panels.webp){ width="640" loading=lazy }

By hand, `set vpage` makes a part of the page act as a whole one, and `set parea` sets
where the frame of the plot goes:

```grads
open model.ctl
set vpage 0 5.5 0 8.5
set gxout shaded
set lev 850
d ta
set vpage 5.5 11 0 8.5
set lev 200
d ta
set vpage off
draw string 4 7.2 Two pages side by side
```
