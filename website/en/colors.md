# Colors and levels

Without any setting GrADS picks the levels from the data and uses a rainbow of 13
colors. The settings on this page hold for the next `d` only, unless noted, so give
them again after `c`. `cc` <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> clears the picture and keeps them.

## Choose the levels

```grads
open model.ctl
set lon 60 180
set lat 0 60
set lev 500
set gxout shaded
set cint 5
d ta-273.15
cbarn
```

![Temperature in steps of 5 degrees](img/colors-cint.webp){ width="640" loading=lazy }

| Setting | What it does |
| --- | --- |
| `set cint 5` | One level every 5 |
| `set clevs -30 -20 -10 0` | Exactly these levels, evenly spaced or not |
| `set cmin 0`, `set cmax 30` | No levels below or above |
| `set rbrange 0 30` | The colors span 0 to 30, so that two plots have the same ones |
| `set black -1 1` | Contours only: none between -1 and 1 |

## Choose the colors

`set ccols` takes one color more than there are levels: the first is for what is
below the first level. This shows rainfall with nothing drawn below 1 mm.

```grads
open model.ctl
set lon 60 180
set lat -20 50
set gxout shaded
set clevs 1 5 10 20 30
set ccols 0 5 11 4 9 6
d pr*86400
cbarn
draw title Precipitation [mm/day]
```

![Rainfall with chosen levels and colors](img/colors-ccols.webp){ width="640" loading=lazy }

The numbers are the colors that GrADS knows from the start:

<!-- grads: keep -->

![The 16 colors with their numbers](img/colors-table.webp){ width="560" loading=lazy }

## Colors by name <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> {#colors-by-name data-toc-label="Colors by name"}

`color` sets levels and colors in one command: lowest, highest, step, and the
colors to pass through. `xcbar` draws the bar for it.

```grads
open model.ctl
set lev 200
color -60 60 10 -kind blue->white->red
d ua
xcbar -line on -edge triangle
draw title Zonal wind at 200 hPa [m/s]
```

![Zonal wind from blue through white to red](img/colors-named.webp){ width="640" loading=lazy }

| Example | What it gives |
| --- | --- |
| `color 0 50 5 -kind white->blue` | One color getting darker |
| `color 0 50 5 -kind white-(0)->blue->red` | White below the first level only |
| `color -levs 0 1 2 5 10 20 -kind white->green->blue` | Uneven levels |
| `color 0 50 5 -kind white->(30,90,160)` | A color by red, green, blue |
| `color 0 50 5 -kind white->blue -gxout grfill` | Grid boxes instead of filled contours |
| `xcbar 9.5 9.7 1 7.5 -dir v` | The bar at a place of your choice: left, right, bottom, top in inches |

## Your own colors

Numbers from 16 on are free. `set rgb` stays until GrADS ends or `reinit`. A fourth
number makes the color transparent: 0 is invisible, 255 solid.

```grads
open model.ctl
set lon 60 180
set lat 0 60
set gxout shaded
set lev 500
d ta-273.15
set rgb 20 0 0 0 90
set clevs 50
set ccols -1 20
d hus/qvsat(ta,50000)*100
draw title Temperature, in gray: humidity over 50%
```

![Temperature with a transparent gray layer on top](img/colors-alpha.webp){ width="640" loading=lazy }

## Contour lines

```grads
open model.ctl
set lon 60 180
set lat 0 60
set lev 500
set gxout contour
set ccolor 4
set cthick 6
set cint 60
set clab off
d zg
set ccolor 2
set cstyle 2
set clevs 5700
set cthick 12
d zg
```

![Blue contours with one thick red dashed line](img/colors-lines.webp){ width="640" loading=lazy }

| Setting | What it does |
| --- | --- |
| `set ccolor 4` | One color. `rainbow` and `revrain` are possible, too |
| `set cthick 6` | Thickness, 1 to 12 |
| `set cstyle 2` | 1 solid, 2 long dashes, 3 short dashes, 5 dots, 0 none |
| `set clab off` | No labels. `set clab %.1f` sets their format |
| `set clskip 2` | A label on every other line |
| `set csmooth on` | Smoother lines; stays on |

## Color bars

`cbarn` draws one for the last shaded plot, below or beside it. `cbarn 0.8 1 10.2`
makes it 0.8 times as large, vertical, and centered at x = 10.2 inches.
