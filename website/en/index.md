# opengrads-hpc

opengrads-hpc draws and analyzes weather, climate, and model data from a command
line. It is GrADS as you know it, based on OpenGrADS 2.2.1: descriptors, commands, and
scripts work as before. Added are calculations on several processor cores, a reader for
ADIOS2/BP5, pictures in the terminal, and corrections of functions that gave wrong
numbers.

[First plots](quickstart.md){ .md-button .md-button--primary } [Gallery](gallery.md){ .md-button } [Install](install.md){ .md-button }

```grads
open model.ctl
set lon 60 180
set lat 0 60
set lev 500
set gxout shaded
d mag(ua,va)
cbarn
set gxout contour
set ccolor 1
set cint 60
d zg
draw title Wind speed [m/s] and height at 500 hPa
```

![Map of the wind speed in colors with contours of the height](img/index-first.webp){ width="640" loading=lazy }

The commands on these pages run with a few small [sample files](samples.zip). Unpack
them and start `opengrads -l` in their folder. A label such as <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span> marks what
OpenGrADS does not have, with the first version of opengrads-hpc that does.

## What do you want to do?

<div class="cards" markdown>
<div markdown>
[![First plots](img/quickstart-overlay.webp){ loading=lazy }](quickstart.md)

**[First plots](quickstart.md)**<br>Open a file, choose a region, draw, save.
</div>
<div markdown>
[![Plot types](img/plots-shaded.webp){ loading=lazy }](plots.md)

**[Plot types](plots.md)**<br>Everything `set gxout` can draw, with pictures.
</div>
<div markdown>
[![Wind](img/vectors-arrows.webp){ loading=lazy }](vectors.md)

**[Wind](vectors.md)**<br>Arrows, barbs, and streamlines: size, density, color.
</div>
<div markdown>
[![Colors and levels](img/colors-named.webp){ loading=lazy }](colors.md)

**[Colors and levels](colors.md)**<br>Color scales, your own colors, color bars.
</div>
<div markdown>
[![Averages](img/averages-anomaly.webp){ loading=lazy }](averages.md)

**[Averages](averages.md)**<br>Over time, longitude, an area, height; anomalies and climate.
</div>
<div markdown>
[![LWP and more](img/recipes-lwp.webp){ loading=lazy style="object-position: 20% 84%" }](recipes.md)

**[LWP and more](recipes.md)**<br>Liquid water path, humidity, vorticity, fluxes, advection.
</div>
<div markdown>
[![Lines and profiles](img/lines-several.webp){ loading=lazy }](lines.md)

**[Lines and profiles](lines.md)**<br>Time series, vertical profiles, bars, legends.
</div>
<div markdown>
[![Scripts](img/scripts-panels.webp){ loading=lazy }](scripts.md)

**[Scripts](scripts.md)**<br>Loops, arguments, several panels, batch jobs.
</div>
<div markdown>
[![Station data](img/stations-barbs.webp){ loading=lazy }](stations.md)

**[Station data](stations.md)**<br>Values, barbs, time series, and interpolation to a grid.
</div>
</div>

Coming from OpenGrADS? [What is different](compare.md) lists every change, with the
version it came with.
