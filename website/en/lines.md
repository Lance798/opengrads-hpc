# Lines, profiles, and time series

When one dimension varies, `d` draws a line. Which one is up to the region: see
[Region, level, and time](dimensions.md).

## Color, symbol, and thickness

```grads
open model.ctl
set lat 30
set lev 200
set cmark 0
set cthick 8
set ccolor 4
d ua
draw ylab Zonal wind [m/s]
```

![A thick blue line without symbols](img/lines-style.webp){ width="640" loading=lazy }

| Setting | What it does |
| --- | --- |
| `set ccolor 4` | Color of the line |
| `set cmark 0` | No symbols. 1 cross, 2 open circle, 3 closed circle, 4 open square, 5 closed square |
| `set digsiz 0.1` | Size of the symbols |
| `set cstyle 2` | 1 solid, 2 long dashes, 3 short dashes, 5 dots, 0 symbols only |
| `set cthick 8` | Thickness, 1 to 12 |
| `set vrange 0 60` | Range of the axis. `set vrange2` is for the other axis of `scatter` |
| `set missconn on` | Connects the line across missing values |

## Several lines

Lines go on top of each other. Fix the range first with `set vrange`, otherwise each
line has its own axis. `plot` <span class="since" title="Only in opengrads-hpc, since this version">1.0.9+</span> does all of it, and `legend` explains the
lines.

```grads
open model.ctl
set lat 30
set lev 200
plot -v ua(lat=30) ua(lat=46) ua(lat=2) -t 30N 46N 2N -m 0 -k 8 -c 2 4 3
legend
```

![Three lines with a legend](img/lines-several.webp){ width="640" loading=lazy }

The same with plain commands:

```grads
open model.ctl
set lat 30
set lev 200
set vrange -20 80
set cmark 0
set ccolor 2
d ua(lat=30)
set cmark 0
set ccolor 4
d ua(lat=46)
```

## Vertical profile

```grads
open model.ctl
set lon 120
set lat 24
set lev 1000 100
set zlog on
set ccolor 2
d ta-273.15
draw title Temperature over Taiwan [C]
```

![A temperature profile with a logarithmic pressure axis](img/lines-profile.webp){ width="640" loading=lazy }

`set zlog on` spaces the pressure levels by their logarithm, which is close to
height. For a mean over an area, use `d aave(ta,lon=110,lon=130,lat=15,lat=30)`.

## Time series

The mean over an area for each time. Before 1.0.17 it needs `tloop( )` around it, as in
`d tloop(aave(sst,lon=190,lon=240,lat=-5,lat=5))`.

```grads
open monthly.ctl
set t 1 120
set x 1
set y 1
set cmark 0
set ccolor 4
d aave(sst,lon=190,lon=240,lat=-5,lat=5)-273.15
draw title Mean surface temperature, 170W-120W, 5S-5N
```

![Ten years of temperature in the tropical Pacific](img/lines-series.webp){ width="640" loading=lazy }

| Setting | What it does |
| --- | --- |
| `set tlsupp month` | Time labels without the month. `year`: without the year |
| `set xaxis 1 120 12` | The axis counts from 1 to 120, a label every 12 |
| `set xlabs 2011 \| 2012 \| 2013` | Labels of your own, spread evenly |

## Range and error bars

Two expressions give the lower and the upper end. Draw the mean on top.

```grads
open model.ctl
set lat 40
set lon 90 180
set lev 500
set vrange 5000 5800
set gxout linefill
set rgb 20 170 200 240
set lfcols 20 20
d min(zg,t=1,t=5);max(zg,t=1,t=5)
set gxout line
set cmark 0
set ccolor 4
set cthick 8
d ave(zg,t=1,t=5)
draw title Mean and range of five days
```

![A mean line within a light blue range](img/lines-range.webp){ width="640" loading=lazy }

## Bars

```grads
open model.ctl
set lat 0
set lon 60 180
set gxout bar
set bargap 40
set vrange 0 30
set ccolor 4
d pr*86400
draw ylab Rain [mm/day]
```

![Rain along the equator as bars](img/lines-bars.webp){ width="640" loading=lazy }

| Setting | What it does |
| --- | --- |
| `set bargap 40` | 40% of the space stays empty |
| `set baropts outline` | Only the outline |
| `set barbase 0` | Bars begin at 0, up or down. `bottom`: at the bottom of the frame |

## Logarithmic axes

`set log1d logv` makes the axis of the values logarithmic, `logh` the other one,
and `loglog` both. `set log1d off` ends it. The labels at powers of ten, and a range
that suits the values without `set vrange`, are new in <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span>.

```grads
open cloud.ctl
set t 4
set x 1
set y 1
set z 1 40
set log1d logv
set vrange 1e-5 1e-1
d aave(qc,g)*1000
draw xlab Mean cloud water [g/kg]
```

![Mean cloud water profile on a logarithmic axis](img/lines-log.webp){ width="640" loading=lazy }
