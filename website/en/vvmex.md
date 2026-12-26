# VVMex output

[VVMex](https://github.com/Aaron-Hsieh-0129/VVMex) is a cloud-resolving model. Here are
the plots that are most often made of such a run. For another model, change the names
of the variables.

The pictures are from real runs. The first is the case `p3_bubble_shear` of VVMex: a
storm in sheared wind, with 512 columns of 500 m and 31 times. To try the commands, unpack
[vvmex-samples.zip](vvmex-samples.zip) and start `opengrads -l` in its folder. For a run
of your own, open its `vvm.ctl` instead.

## Open a run {#open-a-run}

VVMex writes `vvm.ctl` beside its output, with HDF5, SST, and BP5 alike:

```grads
open storm/vvm.ctl
q file
```

| Variable | Unit | What it is |
| --- | --- | --- |
| `th` | K | Potential temperature |
| `qv` `qc` `qr` `qi` | kg/kg | Vapor, cloud water, rain, ice |
| `u` `v` `w` | m/s | Wind |
| `precip_liq_surf` | kg/m²/s | Rain at the ground; times 3600 it is mm/h |
| `thbar` `pibar` `rhobar` | K, 1, kg/m³ | Profiles: potential temperature, Exner function, density |

`vvm.ctl` has the names in small letters, 15 of them at most: `precip_liq_surf_mass` is
`precip_liq_surf`, and `Tg` is `tg`.

## Clouds in a section {#clouds-in-a-section}

`vvm.ctl` has degrees along x and metres along z. `set xaxis` and `set yaxis` write
kilometres at the axes: 240 columns of 500 m are 120 km.

```grads
open storm/vvm.ctl
set mpdraw off
set y 1
set x 140 380
set lev 0 14000
set t 19
set parea 1 10.5 1.7 7.8
set xaxis 0 120 20
set yaxis 0 14 2
color -levs 0.01 0.5 1 2 3 4 6 8 -kind white->(150,200,245)->(20,60,160)
d qi*1000
xcbar 2 9.5 0.6 0.8 -edge triangle
set gxout contour
set clab off
set ccolor 3
set cthick 8
set clevs 0.1 1
d qc*1000
set ccolor 2
set cthick 8
set clevs 0.1 1
d qr*1000
set ccolor 15
set arrscl 0.4 20
set arrlab off
d skip(u,10,2);w
draw title Ice (shaded), cloud water (green), and rain (red) [g/kg]
draw xlab x [km]
draw ylab Height [km]
```

![Storm in a section: ice, cloud water, rain, and wind](img/vvmex-clouds.webp){ width="640" loading=lazy }

`set parea` leaves room at the bottom, so that the color bar is below the text of the
axis.

## Vertical wind {#vertical-wind}

Levels that are closer around zero show weak and strong wind in one plot. The line is
where cloud water and ice reach 0.01 g/kg.

```grads
open storm/vvm.ctl
set mpdraw off
set y 1
set x 140 380
set lev 0 14000
set t 19
set parea 1 10.5 1.7 7.8
set xaxis 0 120 20
set yaxis 0 14 2
color -levs -10 -5 -3 -2 -1 1 2 3 5 10 -kind blue->white->red
d w
xcbar 2 9.5 0.6 0.8 -edge triangle -line on
set gxout contour
set clab off
set ccolor 1
set cthick 8
set clevs 0.01
d (qc+qi)*1000
draw title Vertical wind [m/s] and the outline of the clouds
draw xlab x [km]
draw ylab Height [km]
```

![Vertical wind with the outline of the clouds](img/vvmex-updraft.webp){ width="640" loading=lazy }

## Cold pool {#cold-pool}

`th-thbar` is how much warmer or colder it is than at the start. Below the storm, rain
that evaporates has cooled the air.

```grads
open storm/vvm.ctl
set mpdraw off
set y 1
set x 200 300
set lev 0 3000
set t 16
set parea 1 10.5 1.7 7.8
set xaxis 0 50 10
set yaxis 0 3 0.5
color -5 5 1 -kind blue->white->red
d th-thbar
xcbar 2 9.5 0.6 0.8 -edge triangle -line on
set arrscl 0.4 15
set arrlab off
d skip(u,4,1);w
draw title Potential temperature minus that of the start [K], and wind
draw xlab x [km]
draw ylab Height [km]
```

![Cold air below the storm, and wind](img/vvmex-coldpool.webp){ width="640" loading=lazy }

## Mean profiles {#mean-profiles}

With x and y fixed, `aave(…,g)` is the mean of the whole domain at each level:

```grads
open storm/vvm.ctl
set x 1
set y 1
set lev 0 14000
set t 19
set yaxis 0 14 2
plot -v aave(qc,g)*1000 aave(qr,g)*1000 aave(qi,g)*1000 -t qc qr qi -c 3 2 4 -m 0 -k 8 -r 0 0.8
legend -xo 2.6
draw xlab Mean of the domain [g/kg]
draw ylab Height [km]
```

![Mean profiles of cloud water, rain, and ice](img/vvmex-profiles.webp){ width="640" loading=lazy }

The mass flux takes only where the air goes up, or down, by more than 1 m/s:

```grads
open storm/vvm.ctl
set x 1
set y 1
set lev 0 14000
set t 19
set yaxis 0 14 2
set vrange -0.5 0.5
set cmark 0
set cthick 8
set ccolor 2
d aave(if(w>1,w,0)*rhobar,g)
set cmark 0
set cthick 8
set ccolor 4
d aave(if(w<-1,w,0)*rhobar,g)
draw title Mass flux: updrafts (red), downdrafts (blue)
draw xlab [kg/m`a2`n/s]
draw ylab Height [km]
```

![Mass flux of updrafts and downdrafts](img/vvmex-massflux.webp){ width="640" loading=lazy }

## Height and time {#height-and-time}

The same means for all times. `set xlabs` names the time axis, which would have the
dates of `vvm.ctl`.

```grads
open storm/vvm.ctl
set x 1
set y 1
set lev 0 14000
set t 1 last
set parea 1 10.5 1.7 7.8
set yaxis 0 14 2
set xlabs 0 | 30 | 60 | 90 | 120 | 150 | 180
color 0 0.8 0.1 -kind white->(150,200,245)->(20,60,160)
d aave(qi,g)*1000
xcbar 2 9.5 0.6 0.8 -edge triangle
set gxout contour
set clab off
set ccolor 2
set cthick 8
set clevs 0.03 0.06
d aave(qr,g)*1000
draw title Mean ice (shaded) and rain (red) [g/kg]
draw xlab Time [min]
draw ylab Height [km]
```

![Mean ice and rain by time and height](img/vvmex-timeheight.webp){ width="640" loading=lazy }

## Rain along x and time {#rain-along-x-and-time}

A Hovmöller diagram shows where the storms go. For a run with a real y direction, take
the mean of it: `d ave(precip_liq_surf,y=1,y=last)*3600`.

```grads
open storm/vvm.ctl
set y 1
set x 1 512
set t 1 last
set parea 1 10.5 1.7 7.8
set xaxis 0 256 32
set ylabs 0 | 30 | 60 | 90 | 120 | 150 | 180
color -levs 1 2 5 10 20 30 50 -kind white->(120,200,255)->(0,90,220)->(255,210,0)->(230,40,30)
d precip_liq_surf*3600
xcbar 2 9.5 0.6 0.8 -edge triangle
draw title Rain [mm/h]
draw xlab x [km]
draw ylab Time [min]
```

![Rain by place and time](img/vvmex-hovmoller.webp){ width="640" loading=lazy }

## Rain over time {#rain-over-time}

```grads
open storm/vvm.ctl
set x 1
set y 1
set t 1 last
set xlabs 0 | 30 | 60 | 90 | 120 | 150 | 180
set gxout bar
set bargap 20
set barbase 0
set vrange 0 2.5
set ccolor 4
d aave(precip_liq_surf,g)*3600
draw title Mean rain [mm/h]
draw xlab Time [min]
```

![Mean rain of the domain over time](img/vvmex-series.webp){ width="640" loading=lazy }

## A movie of the storm {#a-movie-of-the-storm}

Draw one time as it should look, then type `animate` <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span>. It repeats all layers
for each time. `animate 3 last -mp4 storm white` makes a movie file of it, see
[Animations](animation.md).

```grads
open storm/vvm.ctl
set mpdraw off
set y 1
set x 100 420
set lev 0 14000
set t 19
set parea 1 10.5 1.7 7.8
set xaxis 0 160 20
set yaxis 0 14 2
color -levs 0.01 0.5 1 2 3 4 6 8 -kind white->(150,200,245)->(20,60,160)
d qi*1000
xcbar 2 9.5 0.6 0.8 -edge triangle
set gxout contour
set clab off
set ccolor 2
set cthick 8
set clevs 0.1 1
d qr*1000
draw title Ice (shaded) and rain [g/kg]
draw xlab x [km]
draw ylab Height [km]
animate 3 last
```

![Three hours of the storm: ice and rain](img/vvmex-movie.webp){ width="640" loading=lazy }

## Taiwan: clouds over the terrain {#taiwan-clouds-over-the-terrain}

From here on it is another run, the case `taiwanvvm`: a summer day from 05 to 12:30 local
time, with columns of 4 km and an output every 30 minutes. The date in `vvm.ctl` is
always 1 January 1998, and the hour is the local one.

The levels are at fixed heights, so that mountains take the place of the lower ones.
`topo` is the number of the first level in the air, and `zslice(lev,topo)` <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> its height. A
fourth number of `set rgb` makes a color transparent, so the terrain is seen through thin
clouds.

```grads
open taiwan/vvm.ctl
set mpdset hires
set lon 119 123
set lat 21.5 25.8
set z 1
set xlint 1
set ylint 1
set t 16
color -levs 130 400 800 1200 1600 2000 2500 -kind (70,120,170)->(120,170,110)->(210,190,130)->(120,80,50)
d zslice(lev,topo)
set rgb 60 255 255 255 0
set rgb 61 255 255 255 80
set rgb 62 255 255 255 140
set rgb 63 255 255 255 200
set rgb 64 255 255 255 250
set clevs 0.02 0.05 0.1 0.3
set ccols 60 61 62 63 64
d zint((qc+qi)*rhobar)
draw title Clouds over the terrain
animate 6 last
```

![Clouds over the mountains of Taiwan through the morning](img/vvmex-taiwan-clouds.webp){ width="640" loading=lazy }

## Taiwan: near the ground {#taiwan-near-the-ground}

`u` and `v` are at the edges of the cells. `vvmtopo topo` <span class="since" title="Only in opengrads-hpc, since this version">1.0.15+</span> finds their first levels in the
air, `topou` and `topov`.

```grads
open taiwan/vvm.ctl
set mpdset hires
set lon 119 123
set lat 21.5 25.8
set z 1
set xlint 1
set ylint 1
set t 16
color 14 32 2
d zslice(th*pibar,topo)-273.15
cbarn
vvmtopo topo
set arrscl 0.5 10
set cthick 6
d skip(zslice(u,topou),4,4);zslice(v,topov)
draw title Temperature [`ao`nC] and wind at the lowest level
```

![Temperature and wind near the ground of Taiwan](img/vvmex-taiwan-wind.webp){ width="640" loading=lazy }

## Taiwan: through the mountains {#taiwan-through-the-mountains}

The last `d` paints what is below the ground in gray.

```grads
open taiwan/vvm.ctl
set mpdraw off
set t 16
set lat 24.5
set lon 120 122.2
set lev 0 14000
set parea 1 10.5 1.7 7.8
set xlint 0.5
set yaxis 0 14 2
color -levs 0.01 0.1 0.5 1 2 3 -kind white->(150,200,245)->(20,60,160)
d (qc+qi)*1000
xcbar 2 9.5 0.6 0.8 -edge triangle
set gxout contour
set clab off
set ccolor 2
set cthick 8
set clevs 0.1 1
d qr*1000
set ccolor 1
set arrscl 0.4 15
set arrlab off
d skip(u,2,2);w
set gxout grfill
set clevs -9999
set ccols 15 15
d maskout(lev,zslice(lev,topo)-lev-1)
draw title Cloud (shaded), rain (red) [g/kg], and wind at 24.5N
draw ylab Height [km]
```

![Section through a storm over the mountains](img/vvmex-taiwan-section.webp){ width="640" loading=lazy }

## Taiwan: rain so far {#taiwan-rain-so-far}

Each value of `precip_liq_surf` is the mean since the output before, so times 1800 s it is
the rain of these 30 minutes.

```grads
open taiwan/vvm.ctl
set mpdset hires
set lon 119 123
set lat 21.5 25.8
set z 1
set xlint 1
set ylint 1
set t 1
color -levs 1 2 5 10 20 30 40 -kind white->(120,200,255)->(0,90,220)->(255,210,0)->(230,40,30)
d sum(precip_liq_surf,t=1,t=last)*1800
cbarn
set gxout contour
set clab off
set ccolor 15
set clevs 1000 2000
d zslice(lev,topo)
draw title Rain until 12:30 [mm], and terrain
```

![Accumulated rain on the terrain of Taiwan](img/vvmex-taiwan-rain.webp){ width="640" loading=lazy }

## Taiwan: heat fluxes {#taiwan-heat-fluxes}

`hfx` times 1004 and `le` times 2.5e6 are in W/m². VVMex has them
on land only and 0 on the sea, so the mask keeps the columns with a flux at noon.

```grads
open taiwan/vvm.ctl
set z 1
set lon 121
set lat 23.5
set t 1 15
set xlabs 05 | 06 | 07 | 08 | 09 | 10 | 11 | 12
plot -v aave(maskout(hfx,abs(hfx(t=15))-0.001),g)*1004 aave(maskout(le,abs(hfx(t=15))-0.001),g)*2.5e6 -t Sensible Latent -c 2 4 -m 0 -k 8 -r 0 400
legend -xo 0.5
draw title Heat fluxes over land [W/m`a2`n]
draw xlab Local time
```

![Sensible and latent heat flux over land through the morning](img/vvmex-taiwan-fluxes.webp){ width="640" loading=lazy }

## Other quantities {#other-quantities}

| What | Command | Unit |
| --- | --- | --- |
| Temperature | `d th*pibar` | K |
| Pressure | `d 1000*pow(pibar,3.5)` | hPa |
| Relative humidity <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> | `d qv/qvsat(th*pibar,1e5*pow(pibar,3.5))*100` | % |
| Cloud water and ice above each point <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> | `d zint((qc+qi)*rhobar)` | kg/m² |
| Column water vapor <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> | `d zint(qv*rhobar)` | mm |
| Part of each level with clouds | `d aave(if(qc+qi>1e-5,1,0),g)*100` | % |
| Heat flux of the turbulence | `d aave(w*th,g)-aave(w,g)*aave(th,g)` | K m/s |
| Rain since the start, with an output every 360 s | `d sum(precip_liq_surf,t=1,t=last)*360` | mm |
| Difference of two runs, both open | `d qi.2-qi.1` | kg/kg |
