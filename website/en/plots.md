# Plot types

`set gxout` chooses how the next `d` is drawn. It stays until you change it. What
is possible depends on how many dimensions vary: two make a map or a section, one
makes a line. See [Region, level, and time](dimensions.md).

## Maps and sections

<!-- grads: open model.ctl ; set lon 60 180 ; set lat 0 60 ; set lev 500 -->

<div class="gallery" markdown>
<figure markdown>
![Lines of equal value. The default](img/plots-contour.webp){ loading=lazy }
<figcaption markdown>
**Contour** Lines of equal value. The default.

```grads
set gxout contour
d zg
```
</figcaption>
</figure>
<figure markdown>
![Filled contours](img/plots-shaded.webp){ loading=lazy }
<figcaption markdown>
**Shaded** Filled contours.

```grads
set gxout shaded
d ta-273.15
cbarn
```
</figcaption>
</figure>
<figure markdown>
![One color for each grid box, nothing smoothed. Shows the data as they are](img/plots-grfill.webp){ loading=lazy }
<figcaption markdown>
**Grid boxes** One color for each grid box, nothing smoothed. Shows the data as they are.

```grads
set gxout grfill
d ta-273.15
cbarn
```
</figcaption>
</figure>
<figure markdown>
![Draw one over the other](img/plots-both.webp){ loading=lazy }
<figcaption markdown>
**Both** Draw one over the other.

```grads
set gxout shaded
d ta-273.15
cbarn
set gxout contour
set ccolor 1
d zg
```
</figcaption>
</figure>
<figure markdown>
![The values themselves. set dignum 1 for a decimal](img/plots-grid.webp){ loading=lazy }
<figcaption markdown>
**Numbers** The values themselves. `set dignum 1` for a decimal.

```grads
set lon 102.5 137.5
set lat 10 42
set digsiz 0.12
set gxout grid
d ta-273.15
```
</figcaption>
</figure>
<figure markdown>
![Colors for certain whole numbers, such as land use classes](img/plots-fgrid.webp){ loading=lazy }
<figcaption markdown>
**Chosen values** Colors for certain whole numbers, such as land use classes.

```grads
set gxout fgrid
set fgvals -10 4 -9 5 -8 11 -7 3 -6 7 -5 8
d ta-273.15
```
</figcaption>
</figure>
</div>

`shaded` is the same as `shade2`. With very fine grids, `grfill` is faster and
`gxprint` to PDF or SVG makes smaller files.

## Two variables

<!-- grads: open model.ctl ; set lon 60 180 ; set lat 0 60 ; set lev 500 -->

<div class="gallery" markdown>
<figure markdown>
![More in [Vectors](vectors.md)](img/plots-vector.webp){ loading=lazy }
<figcaption markdown>
**Arrows** More in [Vectors](vectors.md).

```grads
set gxout vector
d ua;va
```
</figcaption>
</figure>
<figure markdown>
![In knots](img/plots-barb.webp){ loading=lazy }
<figcaption markdown>
**Barbs** In knots.

```grads
set gxout barb
d ua*1.944;va*1.944
```
</figcaption>
</figure>
<figure markdown>
![set strmden for more or fewer](img/plots-stream.webp){ loading=lazy }
<figcaption markdown>
**Streamlines** `set strmden` for more or fewer.

```grads
set gxout stream
d ua;va
```
</figcaption>
</figure>
<figure markdown>
![One point for each grid point](img/plots-scatter.webp){ loading=lazy }
<figcaption markdown>
**Scatter** One point for each grid point.

```grads
set gxout scatter
set cmark 3
set digsiz 0.1
d ta-273.15;zg
```
</figcaption>
</figure>
</div>

## Lines

<!-- grads: open model.ctl ; set lon 120 ; set lat 24 -->

<div class="gallery" markdown>
<figure markdown>
![The default when one dimension varies](img/plots-line.webp){ loading=lazy }
<figcaption markdown>
**Line** The default when one dimension varies.

```grads
set lon 0 355
set lev 500
d zg
```
</figcaption>
</figure>
<figure markdown>
![Good for rainfall. set bargap 30 leaves 30% between them](img/plots-bar.webp){ loading=lazy }
<figcaption markdown>
**Bars** Good for rainfall. `set bargap 30` leaves 30% between them.

```grads
set lon 90 180
set gxout bar
set bargap 30
set vrange 0 16
set ccolor 4
d pr*86400
```
</figcaption>
</figure>
<figure markdown>
![From one value to the other](img/plots-errbar.webp){ loading=lazy }
<figcaption markdown>
**Range** From one value to the other.

```grads
set lon 90 180
set lev 850
set gxout errbar
d min(ta,t=1,t=5);max(ta,t=1,t=5)
```
</figcaption>
</figure>
<figure markdown>
![The area between two lines](img/plots-linefill.webp){ loading=lazy }
<figcaption markdown>
**Filled range** The area between two lines.

```grads
set lon 90 180
set lev 850
set gxout linefill
set lfcols 5 5
d min(ta,t=1,t=5);max(ta,t=1,t=5)
```
</figcaption>
</figure>
</div>

Colors, symbols, axes, and more than one line are in
[Lines, profiles, and time series](lines.md).

## Numbers and files instead of a plot

| Setting | What `d` does then |
| --- | --- |
| `set gxout stat` | Prints minimum, maximum, mean, and more |
| `set gxout print` | Prints every value. `set prnopts %.3f 8 1` sets the format and how many in a line |
| `set gxout fwrite` | Writes plain binary to the file of `set fwrite name.dat`; `disable fwrite` closes it |
| `set gxout geotiff` | Writes a GeoTIFF, named with `set geotiff name` |
| `set gxout kml` | Writes KML for Google Earth, named with `set kml name` |
| `set gxout shp` | Writes a shapefile, named with `set shp name` |

```grads
open model.ctl
set lev 500
set gxout stat
d ta-273.15
```

```text title="Output"
Undef count = 3  Valid count = 3355
Min, Max = -46.2315 -3.23151
```

The mean is the first number of the last line: the sum divided by the number of
values. It is not weighted by area. For that, see [Averages](averages.md).

## Station data

Values, barbs, and station models are in [Station data](stations.md).
