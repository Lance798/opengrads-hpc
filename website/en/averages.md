# Averages

Two kinds of functions do nearly all of it. `ave` averages along one dimension:
`d ave(ta,t=1,t=5)`. `aave` averages over an area: `d aave(ta,lon=100,lon=150,lat=0,lat=40)`.

| Average | Command | Set before |
| --- | --- | --- |
| Over time, as a map | `d ave(ts,t=1,t=5)` | `set t 1` |
| Over longitude | `d ave(ua,lon=0,lon=355)` | `set lon 0` |
| Over an area, one number | `d aave(ts,g)` | one time and level |
| Over an area, as a profile | `d aave(ta,g)` | `set x 1`, `set y 1`, `set z 1 last` |
| Over an area, as a time series | `d aave(ts,g)` | `set x 1`, `set y 1`, `set t 1 last` |
| Over height | `d ave(ta,lev=850,lev=500)` | `set z 1` |

The dimension that is averaged has to be fixed, not a range. Otherwise the same
result is computed for each of its points.

## Over time

```grads
open model.ctl
set t 1
set gxout shaded
d ave(ts,t=1,t=5)-273.15
cbarn
draw title Mean surface temperature of five days [C]
```

![Map of the mean surface temperature](img/averages-time.webp){ width="640" loading=lazy }

| Example | What it gives |
| --- | --- |
| `ave(ts,time=01jan1987,time=05jan1987)` | Dates instead of numbers |
| `ave(ts,t=1,t=last)` <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span> | All times |
| `ave(ts,t=last-11,t=last)` <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span> | The last twelve |
| `ave(ts,t=1,t=120,12)` | Every 12th time: all Januaries of monthly data |
| `ave(h,t=1,t=240,1dy)` | Every day at the same hour |
| `max(ts,t=1,t=5)`, `min(...)` | Highest and lowest instead of the mean |
| `sum(pr,t=1,t=5)` | Sum |

## Over longitude

```grads
open model.ctl
set lon 0
set lat -90 90
set lev 1000 100
set gxout shaded
d ave(ua,lon=0,lon=355)
cbarn
draw title Zonal mean wind [m/s]
```

![Latitude-height section of the zonal mean wind](img/averages-zonal.webp){ width="640" loading=lazy }

From 0 to 355, not to 360: with a step of 5 degrees, 360 is the same place as 0 and
would count twice.

## Over an area

`g` stands for the whole grid. `aave` weights by the area of the grid boxes, which
get smaller towards the poles; `amean` counts every box the same.

```grads
open model.ctl
set lev 850
d aave(ta,g)
d aave(ta,lon=100,lon=150,lat=0,lat=40)
```

```text title="Output"
Result value = 279.631 
Result value = 285.145
```

With a range of levels or times the same command gives a profile or a time series.
For all kinds of files, and inside other expressions, that is so <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span>; with
other versions put `tloop( )` around it for a time series.

```grads
open cloud.ctl
set x 1
set y 1
set z 1 last
set t 4
set ccolor 2
set cmark 0
d aave(th,g)
draw title Mean potential temperature [K]
```

![Mean profile of potential temperature](img/averages-profile.webp){ width="420" loading=lazy }

## What is left without the mean

Subtract the mean in the same command <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span>. This is the potential temperature in
a section from west to east, without the mean of each level:

```grads
open cloud.ctl
set t 4
set y 24
set z 1 30
color -0.6 0.6 0.1 -kind blue->white->red
d th-aave(th,g)
xcbar -edge triangle
draw title Potential temperature minus the mean of each level [K]
```

![Section of the potential temperature anomaly](img/averages-anomaly.webp){ width="640" loading=lazy }

| What is left | Command |
| --- | --- |
| Without the zonal mean | `d zg-ave(zg,lon=0,lon=355)` |
| Without the time mean | `d zg-ave(zg,t=1,t=5)` |

## Climate and anomaly

A climatology is the mean of all Januaries, all Februaries, and so on. `define` keeps
it, and `modify ... seasonal` says that it repeats every year.

```grads
open monthly.ctl
set lon 0 355
set lat -90 90
set t 1 12
define clim=ave(sst,t+0,t=120,1yr)
modify clim seasonal
set lat -60 60
set time jan2015
color -2 2 0.5 -kind blue->white->red
d sst-clim
xcbar -edge triangle
draw title Anomaly in January 2015 [K]
```

![Map of the temperature anomaly in one month](img/averages-climate.webp){ width="640" loading=lazy }

The time series of the anomaly in the tropical Pacific, with the same `clim`:

```grads
c
set x 1
set y 1
set t 1 120
set gxout bar
set barbase 0
set ccolor 4
d aave(sst-clim,lon=190,lon=240,lat=-5,lat=5)
draw title Anomaly, 170W-120W, 5S-5N [K]
```

<!-- gallery: open monthly.ctl ; set t 1 12 ; define clim=ave(sst,t+0,t=120,1yr) ; modify clim seasonal -->

![Bars of the anomaly from 2011 to 2020](img/averages-index.webp){ width="640" loading=lazy }

## Running mean

Limits relative to the present time, such as `t-6` and `t+6`, move along. `tloop`
computes it for one time after the other. The first and last few are missing.

```grads
open monthly.ctl
set x 1
set y 19
set t 1 120
set cmark 0
set vrange 298 304
set ccolor 15
d sst(lon=225)
set cmark 0
set ccolor 2
set cthick 8
d tloop(ave(sst(lon=225),t-6,t+6))
draw title Monthly values and running mean of 13 months
```

![Grey monthly values with a red running mean](img/averages-running.webp){ width="640" loading=lazy }

## Only where a condition holds

`maskout(x,m)` keeps `x` where `m` is 0 or more. Here the mean vertical wind within
clouds, and the part of the area that is cloudy:

```grads
open cloud.ctl
set x 1
set y 1
set z 24
set t 4
d aave(maskout(w,qc-1e-5),g)
d aave(if(qc>1e-5,1,0),g)*100
```

```text title="Output"
Result value = 0.413298 
Result value = 11.0774
```

## Over height

In pressure, weighted by mass, between the surface and 500 hPa:

```grads
open model.ctl
set gxout shaded
d vint(ps,ta,500)/vint(ps,ta*0+1,500)-273.15
cbarn
draw title Mass-weighted mean temperature below 500 hPa [C]
```

![Map of the mean temperature of the lower troposphere](img/averages-column.webp){ width="640" loading=lazy }

`vint(ps,x,top)` wants the pressure in hPa. With heights in metres use `zint`:
`zint(th*rho,0,1000)/zint(rho,0,1000)` <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span>.

## Faster

Long averages use four threads and show a progress line. `set threads 8` takes more,
`set threads 1` one, for example on a shared login node. For a profile of a large
domain, `d aave(th,g)` or `d ave(ave(th,x=1,x=nx),y=1,y=ny)` read each level once.
