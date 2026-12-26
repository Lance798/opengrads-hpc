# Vectors, barbs, and streamlines

Give the two components, separated by a semicolon: `d ua;va`. The plot type set
with `set gxout` decides how they are drawn.

## Arrows

```grads
open model.ctl
set lon 60 180
set lat 0 60
set lev 200
set gxout vector
d ua;va
```

![Arrows of the wind at 200 hPa over Asia](img/vectors-arrows.webp){ width="640" loading=lazy }

The arrow below the map is the scale: this long is that many m/s.

## Fewer arrows

`skip(ua,2)` leaves out every other point in both directions. One of the two
components is enough. `skip(ua,4,2)` skips differently along x and y.

```grads
open model.ctl
set lev 850
set gxout vector
d skip(ua,3,2);va
```

![Fewer arrows on a map of the globe](img/vectors-skip.webp){ width="640" loading=lazy }

## Length of the arrows

`set arrscl 0.5 20` draws 20 m/s half an inch long. Use it whenever two plots are
to be compared, since GrADS picks another scale for each plot otherwise.

```grads
open model.ctl
set lon 60 180
set lat 0 60
set lev 850
set gxout vector
set arrscl 0.5 20
set arrowhead 0.08
set ccolor 4
set cthick 6
d ua;va
```

![Thick blue arrows of a fixed length](img/vectors-scale.webp){ width="640" loading=lazy }

| Setting | What it does |
| --- | --- |
| `set arrscl 0.5 20` | 20 m/s are 0.5 inch long. `set arrscl 0.3` alone: all arrows are 0.3 inch long |
| `set arrowhead 0.08` | Size of the head in inches. 0: none. Negative, as -0.3: that part of the arrow's length |
| `set arrlab off` | No scale below the plot |
| `set ccolor 4` | One color for all |
| `set cthick 6` | Thickness of the lines |

## Color by speed

A third variable colors the arrows. It can be anything, such as the wind speed or
the temperature.

```grads
open model.ctl
set lon 60 180
set lat 0 60
set lev 200
set gxout vector
set clevs 10 20 30 40 50 60
d ua;va;mag(ua,va)
cbarn
```

![Arrows colored by wind speed with a color bar](img/vectors-speed.webp){ width="640" loading=lazy }

## Arrows over colors

What is drawn later goes on top. Draw the shading first, then the arrows in one
dark color.

```grads
open model.ctl
set lon 60 180
set lat 0 60
set lev 850
set gxout shaded
d hus*1000
cbarn
set gxout vector
set ccolor 1
set arrscl 0.5 20
set arrlab off
d ua;va
draw title Specific humidity [g/kg] and wind, 850 hPa
```

![Humidity in colors with wind arrows on top](img/vectors-over.webp){ width="640" loading=lazy }

## Wind barbs

Barbs expect knots: a long line is 10, a short one 5, a triangle 50. Multiply m/s
by 1.944.

```grads
open model.ctl
set lon 90 150
set lat 10 50
set lev 500
set gxout barb
set digsiz 0.06
set barbopts filled
d ua*1.944;va*1.944
```

![Wind barbs at 500 hPa over East Asia](img/vectors-barbs.webp){ width="640" loading=lazy }

`set digsiz` sets the length of the barbs. South of the equator they point the
other way; `set hempref nhem` draws them all as in the north.

## Streamlines

```grads
open model.ctl
set lon 60 180
set lat 0 60
set lev 200
set gxout stream
set strmden 6
d ua;va;mag(ua,va)
cbarn
```

![Streamlines colored by wind speed](img/vectors-stream.webp){ width="640" loading=lazy }

`set strmden` goes from 1, few lines, to 10. The third variable is optional: it
colors the lines, as with arrows.

## In a vertical section

The axes of a section have different units, so arrows only show the direction as
seen on the plot. Enlarge the vertical wind until the arrows are readable, and
say so in the title.

```grads
open cloud.ctl
set t 4
set y 24
set z 1 40
set gxout shaded
set clevs 0.02 0.1 0.2 0.3 0.4 0.5
set ccols 0 11 5 13 3 10 7
d qc*1000
cbarn
set gxout vector
set ccolor 1
set arrscl 0.4 3
d skip(u*0,2,2);w
draw title Cloud water [g/kg] and vertical wind
```

![Vertical wind and cloud water in a vertical section](img/vectors-section.webp){ width="640" loading=lazy }
