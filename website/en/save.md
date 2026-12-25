# Saving pictures

`gxprint` writes what is on the screen. The ending of the name decides the format.

```grads
open model.ctl
set gxout shaded
d ts
gxprint map.png white
gxprint map.png x1600 y1200 white
gxprint map.pdf white
gxprint map.svg transparent
```

```text title="Output"
Created PNG file map.png
Created PNG file map.png
Created PDF file map.pdf
Created SVG file map.svg
```

| Format | Good for |
| --- | --- |
| `.png` | Slides, web pages, quick looks |
| `.pdf` | Papers. Sharp at any size, text stays text |
| `.svg` | Editing in Inkscape or Illustrator |
| `.eps`, `.ps` | Older LaTeX and journals |
| `.gs` <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span> | The commands that draw the picture, as a script |

| Option | What it does |
| --- | --- |
| `white`, `black` | Color of the background. Without it, that of the screen |
| `transparent` <span class="since" title="Only in opengrads-hpc, since this version">1.0.16+</span> | No background |
| `x1600 y1200` | Size in pixels, for PNG. One of the two is enough <span class="since" title="Only in opengrads-hpc, since this version">1.0.18+</span> |
| `-t 0` | Makes color 0 transparent, wherever it is |
| `-b photo.png` | Puts an image behind the plot |
| `-e 0.2` | Border around vector formats, in inches |

`printim map.png x1600 y1200 white` is the older command for PNG and does the same.

## How large and how sharp

A landscape page is 11 by 8.5 inches, so `x3300 y2550` is 300 dots per inch. Lines
and letters grow with the picture. For thicker lines and larger letters set
`set cthick`, `set xlopts`, and `set strsiz` before drawing, see
[Titles, axes, maps, and panels](axes.md).

## Without a window

Batch mode draws nothing on the screen, but prints as usual:

```bash
opengrads -blc "run map.gs"
```

`-b` batch, `-l` landscape, `-c` the first command. Add `quit` at the end of the
script. More in [Many plots and batch jobs](batch.md).

## The commands of a picture <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span> {#the-commands-of-a-picture data-toc-label="The commands of a picture"}

After trying many settings, `q commands` lists the fewest commands that draw what is
on the screen now, and `gxprint fig.gs` saves them:

<!-- grads: plain -->

```grads
open model.ctl
set gxout grfill
d ts
c
set lon 60 180
set lat 0 60
set gxout shaded
set cint 4
d ts-273.15
cbarn
q commands
```

```text title="Output"
open model.ctl
set lon 60 180
set lat 0 60
set gxout shaded
set cint 4
d ts-273.15
cbarn
* These draw the same picture, and it takes all of them.
```
