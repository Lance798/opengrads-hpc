# Settings at a glance

All of them begin with `set`. After `set` and a blank, `Tab` <span class="since" title="Only in opengrads-hpc, since this version">1.0.12+</span> lists them,
too. After a `SET error` everything is as it was
<span class="since" title="Only in opengrads-hpc, since this version">1.0.18+</span>, and a message shows how the setting is typed.

Most settings of a plot hold until the picture is cleared; those of the page, the
map, and the axes stay until `reset`. `reset settings`
<span class="since" title="Only in opengrads-hpc, since this version">1.0.18+</span> gives them their defaults without
clearing the picture, for scripts that draw many frames.

## Region

| Setting | What it does |
| --- | --- |
| `set lon 100 150` | Longitudes, one or two. Also `lat`, `lev` |
| `set x 1 nx` | Grid numbers. Also `y`, `z`, `t`, `e`. Names, `last`, and arithmetic <span class="since" title="Only in opengrads-hpc, since this version">1.0.16+</span> |
| `set time 00z01jan2024 00z05jan2024` | Dates |
| `set ens name` | Ensemble member by name |
| `set dfile 2` | The second open file becomes the default |

## Levels and colors

| Setting | What it does |
| --- | --- |
| `set gxout shaded` | Kind of plot, see [Plot types](plots.md) |
| `set cint 5` | Distance between levels |
| `set clevs 0 1 2 5` | The levels themselves |
| `set ccols 0 5 4 9 6` | Colors for them, one more than levels |
| `set cmin 0`, `set cmax 30` | Lowest and highest level |
| `set black -1 1` | No contours in this range |
| `set rbrange 0 30` | Range that the rainbow colors span |
| `set rbcols 9 4 3 7 2` | Replaces the rainbow by these colors; `auto` |
| `set rgb 20 30 90 160 128` | Defines color 20: red, green, blue, and how solid (0 to 255) |
| `set tile 1 5 8 8 3 2` | Defines a pattern: number, kind, width, height, thickness, color |
| `set csmooth on` | Smoother contours. `linear` for a finer grid without curves |

## Lines and symbols

| Setting | What it does |
| --- | --- |
| `set ccolor 4` | Color of lines, contours, arrows. `rainbow`, `revrain` |
| `set cstyle 2` | 0 none, 1 solid, 2 long dashes, 3 short dashes, 4 long and short, 5 dots, 6 dot dash, 7 dot dot dash |
| `set cthick 6` | Thickness, 1 to 12 |
| `set lwid 13 9` | Defines thickness 13 as 9 points wide, for more than 12 |
| `set cmark 3` | 0 none, 1 cross, 2 open circle, 3 closed circle, 4 open square, 5 closed square, 6 X, 7 diamond, 8 triangle |
| `set digsiz 0.1` | Size of symbols, numbers, and barbs |
| `set dignum 1` | Decimals of numbers on a map |
| `set clab off` | Labels of contours: `on`, `off`, `forced`, `masked`, or a format |
| `set clopts 1 3 0.08` | Color, thickness, size of these labels |
| `set clskip 2` | Labels every second contour |
| `set vrange 0 50` | Range of the axis of a line plot |
| `set log1d logv` | Logarithmic axes of line plots: `logv`, `logh`, `loglog`, `off` |
| `set missconn on` | Connects lines across missing values |
| `set bargap 40`, `set barbase 0`, `set baropts outline` | Bars: space between, where they begin, outline only |
| `set lfcols 5 5` | Colors of `linefill` above and below |

## Wind

| Setting | What it does |
| --- | --- |
| `set arrscl 0.5 20` | Arrows: 0.5 inch for 20 |
| `set arrowhead 0.08` | Size of the heads |
| `set arrlab off` | No scale arrow |
| `set strmden 5` | Streamlines: 1 few to 10 many |
| `set barbopts filled` | Triangles of the barbs filled or `outline` |
| `set hempref nhem` | Barbs as in the north everywhere; `shem`, `auto` |

## Axes and labels

| Setting | What it does |
| --- | --- |
| `set xlab off` | X axis: `on`, `off`, or a format as `%.1f`. Also `ylab` |
| `set xlint 30` | Distance between labels. Also `ylint` |
| `set xlevs 90 120 150` | Labels at these places. Also `ylevs` |
| `set xlabs Mon \| Tue \| Wed` | Your own text. Also `ylabs` |
| `set xlopts 1 5 0.14` | Color, thickness, size. Also `ylopts` |
| `set xlpos 0 t` | X labels on top; `set ylpos 0 r` on the right |
| `set xaxis 0 24 3` | Other numbers on the axis: from, to, step. Also `yaxis` |
| `set xflip on`, `set yflip on` | Turns an axis around |
| `set xyrev on` | Swaps X and Y |
| `set zlog on` | Logarithmic levels |
| `set coslat on` | Latitudes spaced by area |
| `set grid off` | Grid lines: `on`, `off`, `horizontal`, `vertical`, then style and color |
| `set frame off` | Frame: `on`, `off`, `circle` |
| `set annot 1 6` | Color and thickness of the frame and the axes |
| `set grads off`, `set timelab off` | No label, no time in the corners |

## Map

| Setting | What it does |
| --- | --- |
| `set mproj nps` | Projection: `latlon`, `scaled`, `nps`, `sps`, `robinson`, `mollweide`, `orthogr`, `lambert`, `off` |
| `set mpvals 90 150 20 60` | Part that `nps`, `sps`, or `lambert` fills the page with |
| `set mpdset hires` | Coastlines: `lowres`, `mres`, `hires` |
| `set map 15 1 3` | Color, style, thickness of the map; `auto` |
| `set mpt 1 off` | One kind of line: 0 coast, 1 countries, 2 US states |
| `set mpdraw off` | No map |

## Page and drawing

| Setting | What it does |
| --- | --- |
| `set parea 1 10 1 7.5` | Place of the frame: left, right, bottom, top, in inches; `off` |
| `set vpage 0 5.5 0 8.5` | A part of the page as a page of its own; `off` |
| `set clip 1 5 1 5` | Draws inside this box only |
| `set background 1` | Page color: 0 black, 1 white; then `c` |
| `set string 1 c 6 90` | Text: color, position (`l`, `c`, `r`, `tl`, ...), thickness, angle |
| `set strsiz 0.2` | Size of the text |
| `set font 5` | Font, 0 to 3 and 5; more with `set font 10 file name.ttf` |
| `set hershey off` | Fonts 0 to 5 as smooth fonts instead of drawn with lines |
| `set line 1 2 6` | Lines and boxes: color, style, thickness |
| `set xsize 1200 900` | Window size in pixels |

## Animation, output, and the rest

| Setting | What it does |
| --- | --- |
| `set loopincr 3` <span class="since" title="Only in opengrads-hpc, since this version">1.0.16+</span> | Every third time |
| `set loopdim z` | Animates along `z` instead of `t` |
| `set dbuff on` | Shows a frame at `swap` only, for scripts |
| `set prnopts %.3f 8 1` | Format of `gxout print`, values per line, blanks |
| `set fwrite -le -st out.dat` | File for `gxout fwrite`: `-le`/`-be` byte order, `-st`/`-sq` with records, `-ap` append |
| `set sdfwrite -nc4 -zip out.nc` | File for `sdfwrite name`, which writes a defined variable as NetCDF |
| `set threads 8` <span class="since" title="Only in opengrads-hpc, since this version">1.0.0+</span> | Threads for calculations |
| `set undo 20` <span class="since" title="Only in opengrads-hpc, since this version">1.0.8+</span> | How many steps `undo` can go back; `off` |
| `set undef -999` | Value for missing data in printed and written output |
| `set datawarn off` | No words "Entire Grid Undefined" on an empty plot |
