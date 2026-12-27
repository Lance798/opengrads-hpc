# First plots

Every command on these pages can be tried. Get the
[sample data](samples.zip) (3 MB), unpack it, and start GrADS in that folder:

```bash
unzip samples.zip
cd opengrads-samples
opengrads -l
```

`-l` is a landscape page, `-p` portrait. At the prompt `ga->` type one command per
line. Upper and lower case are the same, except in file names.

## A map

```grads
open model.ctl
d ts
```

![Contours of surface temperature on a world map](img/quickstart-first.webp){ width="640" loading=lazy }

The pictures on these pages leave out the label and the time of day in the corners;
`set grads off` and `set timelab off` do that.

`d` is short for `display`. What it draws depends on the region, the level, and the
time that are set. After `open` that is the whole map, the lowest level, and the
first time.

## Colors, a region, and a title

`c` clears the picture. Settings are given before the `d` they are for.

```grads
open model.ctl
c
set lon 60 180
set lat 0 60
set lev 500
set gxout shaded
d ta-273.15
cbarn
draw title Temperature at 500 hPa [C]
```

![Colored temperature map of Asia with a color bar](img/quickstart-region.webp){ width="640" loading=lazy }

## One more variable on top

<!-- grads: set lon 60 180 ; set lat 0 60 ; set lev 500 ; set gxout shaded ; d ta-273.15 ; cbarn -->

```grads
open model.ctl
...
set gxout contour
set ccolor 1
set cint 60
d zg
```

![Black height contours over colored temperature](img/quickstart-overlay.webp){ width="640" loading=lazy }

Without a `c` in between, the next `d` goes on top of the picture. If it does not
look right, `undo` <span class="since" title="Only in opengrads-hpc, since this version">1.0.8+</span> takes it back.

## A profile and a time series

What varies decides the kind of plot: a map needs a range of longitudes and
latitudes, a profile a range of levels.

```grads
open model.ctl
set lon 120
set lat 24
set lev 1000 100
d ta-273.15
```

![Temperature against pressure at one place](img/quickstart-profile.webp){ width="420" loading=lazy }

## Save it

<!-- grads: skip -->

```grads
gxprint map.png white
gxprint map.pdf
gxprint map.png x1600 y1200 white
```

The ending of the name decides the format. `white` gives a white background. More in
[Saving pictures](save.md).

## Good to know at the prompt

| Key or command | What it does |
| --- | --- |
| `Tab` | Completes commands, settings, variables, and file names <span class="since" title="Only in opengrads-hpc, since this version">1.0.12+</span> |
| `↑` `↓` | Earlier commands; after typing a few letters, those that begin with them <span class="since" title="Only in opengrads-hpc, since this version">1.0.16+</span> |
| Paste several lines, then `Enter` | They run one after the other <span class="since" title="Only in opengrads-hpc, since this version">1.0.18.1+</span> |
| `Ctrl-C` | Stops what GrADS is doing. It never ends GrADS |
| `c`, `cc` | Clears the picture. `cc` <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> keeps levels and colors for the next one |
| `reset` | Puts all settings back, keeps the files open |
| `reinit` | Closes the files as well |
| `q dims` | Shows the region, level, and time that are set |
| `q file` | Lists the variables of the file |
| `q commands` <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span> | Lists the fewest commands that draw the present picture |
| `help set clevs` <span class="since" title="Only in opengrads-hpc, since this version">1.0.18+</span> | Tells how something is used; also `help ave`, `help cbarn`, `help scripts` |
| `quit` | Ends GrADS |
