# Region, level, and time

Data in GrADS has five dimensions: longitude, latitude, level, time, and ensemble
member. A dimension is either fixed at one value or has a range. The number of
ranges decides what `d` does.

| Ranges | What `d` does |
| --- | --- |
| None | Prints one number |
| One | Draws a line |
| Two | Draws a map or a section |
| Three, one of them time | Shows an animation |

## Set a dimension

Give one value to fix it, or two for a range. Names of world coordinates (`lon`,
`lat`, `lev`, `time`) and grid numbers (`x`, `y`, `z`, `t`) can be mixed.

```grads
open model.ctl
set lon 100 150
set lat 24
set lev 850
set time 03jan1987
q dims
```

```text title="Output"
Default file number is: 1 
X is varying   Lon = 100 to 150   X = 21 to 31
Y is fixed     Lat = 26  Y = 30
Z is fixed     Lev = 850  Z = 2
T is fixed     Time = 00Z03JAN1987  T = 3
E is fixed     Ens = 1  E = 1
```

| Example | What it sets |
| --- | --- |
| `set lon 100 150` | 100°E to 150°E. West is negative, or beyond 180 |
| `set lev 1000 100` | From 1000 to 100 hPa, whatever the levels in between are |
| `set z 1 last` <span class="since" title="Only in opengrads-hpc, since this version">1.0.16+</span> | All levels. `nx`, `ny`, `nz`, `nt` work, too, also `nx/2` |
| `set t 1 last` <span class="since" title="Only in opengrads-hpc, since this version">1.0.16+</span> | All times |
| `set time 00z01jul2024 00z05jul2024` | A range of dates |

A single value goes to the nearest grid point: 24 became 26 here, as the rows of
this file are four degrees apart. A range ends exactly where you say.

## What each choice draws

<!-- grads: open model.ctl -->

<div class="gallery" markdown>
<figure markdown>
![Longitude and latitude vary](img/dimensions-map.webp){ loading=lazy }
<figcaption markdown>
**Map** Longitude and latitude vary.

```grads
set lon 0 360
set lat -90 90
set lev 500
set gxout shaded
d ta-273.15
```
</figcaption>
</figure>
<figure markdown>
![Longitude and level](img/dimensions-xz.webp){ loading=lazy }
<figcaption markdown>
**West-east section** Longitude and level.

```grads
set lat 34
set lon 60 240
set lev 1000 100
set gxout shaded
d ua
cbarn
```
</figcaption>
</figure>
<figure markdown>
![Latitude and level. set zlog on spaces pressure like height](img/dimensions-yz.webp){ loading=lazy }
<figcaption markdown>
**South-north section** Latitude and level. `set zlog on` spaces pressure like height.

```grads
set lon 120
set lat -90 90
set lev 1000 100
set zlog on
set gxout shaded
d ua
cbarn
```
</figcaption>
</figure>
<figure markdown>
![Longitude and time. set yflip on puts the first time on top](img/dimensions-hov.webp){ loading=lazy }
<figcaption markdown>
**Hovmöller diagram** Longitude and time. `set yflip on` puts the first time on top.

```grads
set lat 42
set lev 500
set lon 0 355
set t 1 5
set gxout shaded
d zg
cbarn
```
</figcaption>
</figure>
<figure markdown>
![Level and time](img/dimensions-tz.webp){ loading=lazy }
<figcaption markdown>
**Height and time** Level and time.

```grads
set lon 120
set lat 24
set lev 1000 200
set t 1 5
set gxout shaded
d hus*1000
cbarn
```
</figcaption>
</figure>
<figure markdown>
![Only longitude](img/dimensions-line.webp){ loading=lazy }
<figcaption markdown>
**Line** Only longitude.

```grads
set lat 30
set lev 200
set lon 0 355
d ua
```
</figcaption>
</figure>
</div>

| Setting | What it does |
| --- | --- |
| `set xyrev on` | Swaps the two axes |
| `set xflip on`, `set yflip on` | Turns an axis around |
| `set zlog on` | Logarithmic levels |

## In an expression

A variable can have a place of its own in parentheses, so that one `d` combines
several levels or times.

```grads
open model.ctl
set lon 60 180
set lat 0 60
set t 2
d zg(lev=500)-zg(lev=850)
```

![Thickness between 850 and 500 hPa](img/dimensions-thickness.webp){ width="640" loading=lazy }

| Example | What it means |
| --- | --- |
| `ta(t=1)` | The first time |
| `ta-ta(t-1)` | Change since the time before |
| `ta(z+1)-ta` | Difference to the next level |
| `ta.2` | The variable of the second open file |
| `ta.2(t=5)` | Both together |

Here the value has to be on the grid: `ta(lat=30)`, but not `ta(lat=31)` when the
rows are 26, 30, 34. Only a dimension that is fixed can be changed this way.

## Two files

`open` both. The first is the default one: its grid is used, and its variables need
no number. `set dfile 2` makes the second the default.

```grads
open model.ctl
open monthly.ctl
q files
set lon 60 180
set lat 0 60
d ts-lterp(sst.2(t=1),ts)
```

Fields on different grids cannot be subtracted directly. `lterp(sst.2,ts)`
interpolates the first to the grid of the second.
