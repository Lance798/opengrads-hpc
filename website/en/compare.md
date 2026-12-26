---
search:
  boost: 0.3
---

# What is different from OpenGrADS

opengrads-hpc continues OpenGrADS 2.2.1.oga.1. Scripts and descriptor files keep working, with the few exceptions under [When you switch](#switch), and ordinary calculations give the same digits.

The label at each item is the version that brought it.

## Most results are the same {#same}

The same commands were run in the official program and in opengrads-hpc, and what they print was compared as text.

- **6,716 of 7,280** calculations give the same digits. In 532 others the original only reports an error where opengrads-hpc has a result: area means along height or time, and `fndlvl` for a number. 32 end the original program (`if()` along a line).
- **1,936 of 2,000** plots are the same in every pixel. The other 64 come from seven changes: bars of a profile, error bars, logarithmic axes, `csmooth linear`, streamlines of a weak flow, `white` over `set background`, and plots saved after an animation, which the original leaves empty.
- **778 of 1,000** random formulas give the same digits. 86 end the original program. The other 136 differ for reasons on this page. None ends opengrads-hpc.

## Results that OpenGrADS gets wrong or leaves out {#numbers}

Each row was run in both programs. The right answers can be worked out by hand. Most of these faults are in GrADS 2.2.1 as well.

### Reading

| What | Command | OpenGrADS | opengrads-hpc | Since |
| --- | --- | --- | --- | --- |
| Packed files opened as one with `options template`, where each has its own scale<br><small>As the months of a reanalysis. NetCDF and HDF5.</small> | `d t2m` | 280 &nbsp;271 | **280 &nbsp;281** | <span class="since" title="Since this version">1.0.18+</span> |
| A profile that depends on height only, read along longitude<br><small>NetCDF, and HDF5 since 1.0.13. The other values are whatever was in memory.</small> | `d rho` | 0.843 &nbsp;0 &nbsp;0 &nbsp;0 &nbsp;0 | **0.843 &nbsp;0.843 &nbsp;0.843 &nbsp;0.843 &nbsp;0.843** | <span class="since" title="Since this version">1.0.14+</span> |
| The same with dimensions in the descriptor that the variable does not have<br><small>`rho=>rho 40 z,y,x` for a profile. NetCDF and HDF5.</small> | `d rho` | 1 &nbsp;0 &nbsp;999 &nbsp;999 &nbsp;1001 | **1 &nbsp;1 &nbsp;1 &nbsp;1 &nbsp;1** | <span class="since" title="Since this version">1.0.18+</span> |
| Terrain without a time dimension, read along time<br><small>NetCDF only.</small> | `d topo` | 900 &nbsp;0 &nbsp;0 &nbsp;0 &nbsp;0 | **900 &nbsp;900 &nbsp;900 &nbsp;900 &nbsp;900** | <span class="since" title="Since this version">1.0.14+</span> |
| Surface temperature in a height section<br><small>A variable without levels now counts at every level, as it does after `define`.</small> | `d ta-ts` | missing | **−9.3 &nbsp;−16.9 &nbsp;−30.3** | <span class="since" title="Since this version">1.0.17+</span> |
| Heights written on one long line<br><small>A line of a ctl file was cut after 511 characters, in the middle of a number. All levels after it are wrong.</small> | `set z 63`<br>`q dims` | Lev = 7 | **Lev = 497.428** | <span class="since" title="Since this version">1.0.17+</span> |
| Largest value of byte data, where 255 means missing<br><small>NetCDF-4 with unsigned or 64-bit whole numbers.</small> | `sdfopen cloud.nc`<br>`d cloud` | 255 | **49** | <span class="since" title="Since this version">1.0.17+</span> |
| The level of a file with a single one in Pa<br><small>Such as `plev = 50000`. All that was drawn from it was undefined. Evenly spaced levels were wrong, too.</small> | `sdfopen t500.nc`<br>`q dims` | 500.99 | **500** | <span class="since" title="Since this version">1.0.18+</span> |
| Numbers of two bytes in a file with `options sequential`<br><small>201 to 206 at the second time. From there on, values came from the place beside.</small> | `set t 2`<br>`d n` | 202 &nbsp;203 &nbsp;204 &nbsp;205 &nbsp;206 &nbsp;12 | **201 &nbsp;202 &nbsp;203 &nbsp;204 &nbsp;205 &nbsp;206** | <span class="since" title="Since this version">1.0.18+</span> |
| A GRIB descriptor that got or lost a variable after `gribmap`<br><small>Temperature at 500 hPa, 266.4 K. From the second time on, values came from another level or variable.</small> | `set t 2`<br>`d ta` | 288.7 | **`open` says to run `gribmap` again** | <span class="since" title="Since this version">1.0.18+</span> |
| The second member of an ensemble in files that `xdfopen` takes as one | `set e 2`<br>`d v` | missing | **1210** | <span class="since" title="Since this version">1.0.18+</span> |
| Levels that a descriptor names for `xdfopen`<br><small>`zdef plev`, with 1000, 850, and 500 hPa in the file. They were upside down.</small> | `set z 1`<br>`q dims` | Lev = 500 | **Lev = 1000** | <span class="since" title="Since this version">1.0.18+</span> |
| Levels of a file without units, 1000 to 500<br><small>With the attribute `axis`; without it the original does not open the file. They were upside down.</small> | `set z 1`<br>`q dims` | Lev = 500 | **Lev = 1000** | <span class="since" title="Since this version">1.0.18+</span> |
| Numbers written with `set fwex`, for a region in degrees<br><small>5 by 6 grid points. The rest came from beside the grid.</small> | `set lon 101 120`<br>`d ts` | 230 numbers | **30 numbers** | <span class="since" title="Since this version">1.0.18+</span> |
| Title of a NetCDF-4 file, if it is of the type string<br><small>So are the descriptions of the variables, which were empty.</small> | `q file` | M | **Monthly rainfall** | <span class="since" title="Since this version">1.0.18+</span> |

### Functions

| What | Command | OpenGrADS | opengrads-hpc | Since |
| --- | --- | --- | --- | --- |
| Daily mean of hourly data<br><small>`1dy` was counted as 19 hours. `24hr` was right.</small> | `d ave(h,t=1,t=241,1dy)` | 114 | **120** | <span class="since" title="Since this version">1.0.17+</span> |
| Time mean of 1, 2, 3, 4 with `-b`<br><small>Each time counts by how much of it lies between the limits.</small> | `d ave(h,t=1.5,t=5.5,-b)` | 2 | **2.5** | <span class="since" title="Since this version">1.0.10+</span> |
| Mean of every second value of 1, 4, 9, … 81 with `-b`<br><small>The increment counted for nothing.</small> | `d ave(h,t=1,t=9,2,-b)` | 16.85 | **31** | <span class="since" title="Since this version">1.0.18+</span> |
| Row where a zonal mean is largest<br><small>X and Y were mixed up for a field that lacks one of them.</small> | `d amaxlocy(ave(u,x=1,x=4),g)` | −8 | **3** | <span class="since" title="Since this version">1.0.18+</span> |
| Boxes beside the source grid with `lterp` and `aave`<br><small>They got the value of the first column of the source.</small> | `d lterp(a,b,aave)` | 1 | **missing** | <span class="since" title="Since this version">1.0.18+</span> |
| Ratio of small fields, such as cloud water<br><small>Every divisor below 1e-8 was taken for zero.</small> | `d (q*1e-8)/(q*2e-8)` | missing | **0.5** | <span class="since" title="Since this version">1.0.17+</span> |
| Maximum in a box given as `x=`, `y=`<br><small>One more row and column on each side was included.</small> | `d amax(u,x=5,x=8,y=3,y=5)` | 10.29 | **1.18** | <span class="since" title="Since this version">1.0.17+</span> |
| Mean over `g` on a grid from −20 to 20 degrees<br><small>`g` took only the part east of longitude 0. It now is the whole grid.</small> | `d amean(v,g)` | 10.24 | **0** | <span class="since" title="Since this version">1.0.17+</span> |
| `sumg` of 1, missing, 3, 4, 5<br><small>A gap in the second place spoiled the sum.</small> | `d sumg(r,x=1,x=5)` | missing | **13** | <span class="since" title="Since this version">1.0.17+</span> |
| Sum over the globe, `g`, of a grid of 72 × 46 points<br><small>Longitude 0 was counted again as 360. `asum` was right.</small> | `d asumg(ts*0+1,g)` | 3358 | **3312** | <span class="since" title="Since this version">1.0.17+</span> |
| Height at which a trace gas reaches a value<br><small>The original does not interpolate where the field changes by less than 1e-5.</small> | `d fndlvl(q*1e-3,5e-6,lev=0,lev=11000)` | 2000 | **2178** | <span class="since" title="Since this version">1.0.10+</span> |
| Divergence next to missing data<br><small>The missing value itself was used in the difference.</small> | `d hdivg(m,v)` | −150 | **missing** | <span class="since" title="Since this version">1.0.17+</span> |
| Values beyond 9.99e35<br><small>The original counts them as missing and cannot draw them.</small> | `d exp(lev/100)` | missing | **1.2e39** | <span class="since" title="Since this version">1.0.10+</span> |
| Day of the week after 2020 or before 1950 | `set time 00z05jul2024`<br>`q time` | ??? to ??? | **Fri to Fri** | <span class="since" title="Since this version">1.0.17+</span> |
| Statistics at one missing point<br><small>`set gxout stat` printed what was in memory.</small> | `d maskout(ta,-1)` | −1 | **missing** | <span class="since" title="Since this version">1.0.17+</span> |
| Cubic interpolation, exact answer −2.5996<br><small>The cubic term was left out.</small> | `d lterp(c,g.2,bessel)` | −2.6055 | **−2.5996** | <span class="since" title="Since this version">1.0.17+</span> |

### Station data

| What | Command | OpenGrADS | opengrads-hpc | Since |
| --- | --- | --- | --- | --- |
| `atan2(1,2)` at a station<br><small>The arguments could be swapped.</small> | `d atan2(v.1,v.2)` | 1.107 | **0.464** | <span class="since" title="Since this version">1.0.17+</span> |
| Mask with a negative constant<br><small>The data was tested instead of the mask.</small> | `d maskout(v,-1)` | data kept | **all missing** | <span class="since" title="Since this version">1.0.17+</span> |
| Nearest grid point with a missing neighbor<br><small>Only the nearest point matters for `-n`.</small> | `d gr2stn(m,v.2,-n)` | missing | **−4.73** | <span class="since" title="Since this version">1.0.17+</span> |
| First report in a box that holds 1 and 2<br><small>The original gives the mean.</small> | `d oabin(u,v.2,-f)` | 1.5 | **1** | <span class="since" title="Since this version">1.0.17+</span> |
| Time series of one station<br><small>The documented way always failed.</small> | `d v(stid=s1)` | error | **100 &nbsp;101 &nbsp;102 …** | <span class="since" title="Since this version">1.0.17+</span> |

### Scripts

| What | Command | OpenGrADS | opengrads-hpc | Since |
| --- | --- | --- | --- | --- |
| Inverse hyperbolic cosine | `math_acosh(2)` | 2 | **1.317** | <span class="since" title="Since this version">1.0.17+</span> |
| A whole number as text | `math_format('%d',5)` | a random number | **5** | <span class="since" title="Since this version">1.0.17+</span> |
| Long names of compound variables<br><small>Names were cut after 16 characters. The limit is now 255.</small> | `temp.202301010010`<br>`temp.202301010019` | share one value | **two values** | <span class="since" title="Since this version">1.0.17+</span> |
| A function call inside of another<br><small>Only when the inner one has several arguments.</small> | `subwrd(sublin(result,2),8)` | “Unmatched parens” | **works** | <span class="since" title="Since this version">1.0.17+</span> |
| Saving a picture after `swap`<br><small>Also after an animation.</small> | `'swap'`<br>`'printim plot.png'` | an empty page | **the picture on the screen** | <span class="since" title="Since this version">1.0.17+</span> |
| Last line without a line end, or a tab before a command | `say 'last line'` | not run, garbled | **works** | <span class="since" title="Since this version">1.0.17+</span> |
| Grid numbers of a place on the page, after certain plots<br><small>With `set xyrev on`, time by height, or a line on top of a map.</small> | `q xy2gr 5 4` | Zdim = 131 | **Zdim = 3.25** | <span class="since" title="Since this version">1.0.18+</span> |

## Plots that were empty or wrong {#plots}

Left the official program, right opengrads-hpc, with the same commands.

**Moisture in a height section,** `q` times the density `rho`, from a NetCDF file. `rho` depends on height only. The original reads it for the first column and leaves the others at zero. <span class="since" title="Since this version">1.0.14+</span>

```grads
set lat 0
set lev 0 8000
set gxout shaded
d q*rho*1000
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: moisture in the first column only, zero elsewhere](img/compare-profile-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: moisture along the whole section](img/compare-profile-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**A surface field in a height section.** The original finds no value at any level. Here the surface temperature counts at every level. <span class="since" title="Since this version">1.0.17+</span>

```grads
set lat 22
set lev 1000 100
set gxout shaded
d ta-ts
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: an empty page that says Entire Grid Undefined](img/compare-nolev-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: a shaded height section](img/compare-nolev-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**Bars of a vertical profile.** The original draws only the frame. <span class="since" title="Since this version">1.0.17+</span>

```grads
set lon 120
set lat 22
set lev 1000 100
set gxout bar
d ua
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: an empty frame](img/compare-bar-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: seven horizontal bars](img/compare-bar-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**Streamlines of a weak flow**, such as currents in m/s. The original draws none where the speed is below 0.1. <span class="since" title="Since this version">1.0.10+</span>

```grads
set lev 850
set gxout stream
d ua/100;va/100
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: streamlines in a few patches](img/compare-stream-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: streamlines over the whole map](img/compare-stream-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**Specific humidity as numbers.** The original rounds every value to 0. <span class="since" title="Since this version">1.0.10+</span>

```grads
set lev 850
set gxout grid
d hus
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: 0 in every box](img/compare-grid-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: values from 0.0039 to 0.013](img/compare-grid-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**A line of values around 1e-10.** The original leaves out the vertical axis. Labels of very small and very large values now share one power of ten. <span class="since" title="Since this version">1.0.10+</span>

```grads
set lat 0
set lev 8000
d q*1e-6
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: a line without labels on the vertical axis](img/compare-axis-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: the same line with labels from 1.8 to 4.5 and 1e-10 above them](img/compare-axis-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**Small changes on a large value.** Every label of the original reads 101325. <span class="since" title="Since this version">1.0.10+</span>

```grads
set lat 0
set lev 8000
d 101325+q
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: the same label at every tick](img/compare-axis2-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: labels with enough digits to tell them apart](img/compare-axis2-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**A logarithmic axis.** The original takes the lower end of the axis to be below 0 and falls back to a linear one, with labels on top of each other. <span class="since" title="Since this version">1.0.17+</span>

```grads
set lon 120
set lat 22
set lev 1000 100
set log1d logv
d hus
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: a linear axis with labels that overlap](img/compare-log-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: powers of ten from 1e-4 to 1e-1](img/compare-log-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**Contours of values around 1e-16.** The original takes the field for a constant. <span class="since" title="Since this version">1.0.10+</span>

```grads
set lat 0
set lev 0 8000
set gxout contour
d q*1e-14
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: one colour everywhere](img/compare-small-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: contour lines](img/compare-small-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**`set csmooth linear`.** The original leaves gaps along the last row and column. Look at the upper edge. <span class="since" title="Since this version">1.0.17+</span>

```grads
set lev 300
set csmooth linear
set gxout shaded
d ua
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: white gaps along the upper edge](img/compare-csmooth-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: no gaps](img/compare-csmooth-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**A scatter plot with a fixed range.** The original draws points outside the frame. <span class="since" title="Since this version">1.0.17+</span>

```grads
set gxout scatter
set vrange 0 15
set vrange2 0 15
d ua;va
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: points outside the frame](img/compare-scatter-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: points inside the frame only](img/compare-scatter-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**A landscape plot saved as PDF.** The original turns the page to portrait. <span class="since" title="Since this version">1.0.16+</span>

```grads
gxprint plot.pdf white
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: the map lies on its side](img/compare-pdf-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: the map is upright](img/compare-pdf-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

Lines and colors that cross a corner of the frame are drawn up to it. The original leaves out the piece at the corner, or puts the color in the wrong place. <span class="since" title="Since this version">1.0.18+</span>

SVG and PDF files of filled plots are far smaller: `grfill` of 1440 × 721 boxes takes 2.2 MB as SVG instead of 209, and 0.4 MB as PDF instead of 4.5. <span class="since" title="Since this version">1.0.16+</span>

## Commands that end or hang OpenGrADS {#crashes}

In opengrads-hpc all of these give a result or a message.

| What | Example | In OpenGrADS | Fixed in |
| --- | --- | --- | --- |
| `if()` in a line plot: along longitude, a profile, or a time series | `d if(ta>280,ta,0)` | the program ends | <span class="since" title="Since this version">1.0.15+</span> |
| `vint` with a constant surface pressure on a map, or with a top inside the lowest layer | `d vint(1000,hus,300)` | the program ends | <span class="since" title="Since this version">1.0.17+</span> |
| A mistake in the first argument of `lterp` or `stnave`, behind another field | `d ts-lterp(tss,ps)` | the program ends | <span class="since" title="Since this version">1.0.18+</span> |
| A script that runs itself, or a function in a script that calls itself without an end | `run loop.gs` | the program ends | <span class="since" title="Since this version">1.0.18+</span> |
| An average with the increment 0 | `d ave(h,t=1,t=9,0)` | never comes back | <span class="since" title="Since this version">1.0.18+</span> |
| A NetCDF file with more than 100 dimensions | `sdfopen many.nc` | the program ends | <span class="since" title="Since this version">1.0.18+</span> |
| `aave`, `asum` and the like of a constant or of a zonal mean | `d aave(ave(ts,x=1,x=72),g)` | the program ends | <span class="since" title="Since this version">1.0.17+</span> |
| `asum(x,g)`, `aave(x,g)` and the like on a model grid in steps of metres | `d asum(th,g)` | the program ends | <span class="since" title="Since this version">1.0.17+</span> |
| `ave`, `sum`, `min`, `aave` and the like while the default file holds station data | `d ave(v,x=1,x=3)` | the program ends | <span class="since" title="Since this version">1.0.17+</span> |
| Attributes of a file opened with `dtype hdf5_grid` | `q attr` | the program ends | <span class="since" title="Since this version">1.0.17+</span> |
| A NetCDF-4 variable with more dimensions than the descriptor lists | `d ta` | the program ends | <span class="since" title="Since this version">1.0.17+</span> |
| Wind barbs of values from 1e15 on | `set gxout barb` | never comes back | <span class="since" title="Since this version">1.0.10+</span> |
| A shapefile of contours or shading when the field has one value everywhere | `set gxout shp` | the program ends | <span class="since" title="Since this version">1.0.17+</span> |
| The station model with twelve variables or more | `set gxout model` | the program ends | <span class="since" title="Since this version">1.0.17+</span> |
| A function argument over 1,000 characters |  | the program ends | <span class="since" title="Since this version">1.0.17+</span> |
| A number for `repeat` or `history` that is not in the list of commands | `repeat 12` | the program ends | <span class="since" title="Since this version">1.0.17+</span> |
| A label format that is not one for a number, or eight map sets | `set xlab %s` | the program ends | <span class="since" title="Since this version">1.0.17+</span> |
| `exec` of a file whose last line has no line end, or with a line over 299 characters | `exec commands.txt` | the program ends | <span class="since" title="Since this version">1.0.17+</span> |
| Scripts that are empty or hold only comments, and `pull` or `if` without an argument |  | the program ends | <span class="since" title="Since this version">1.0.17+</span> |

## Speed {#speed}

Averages and station analysis are faster; short commands take about the same time.

| Calculation | OpenGrADS | opengrads-hpc | Since |
| --- | --- | --- | --- |
| Mean profile over the domain, compressed NetCDF-4 | over 10 min | **0.10 s** | <span class="since" title="Since this version">1.0.17+</span> |
| The same profile, plain binary | 1.7 s | **0.05 s** | <span class="since" title="Since this version">1.0.10+</span> |
| Station analysis `oacres`, 3,000 stations on 0.5° | 14 s | **0.04 s** | <span class="since" title="Since this version">1.0.17+</span> |
| Opening a NetCDF file with 3,000 variables | 6.9 s | **0.32 s** | <span class="since" title="Since this version">1.0.18+</span> |
| Height-time section of the domain mean, NetCDF-4 | 5.6 s | **0.80 s** | <span class="since" title="Since this version">1.0.14+</span> |
| Time mean of a vertical section, NetCDF-4 | 3.3 s | **0.52 s** | <span class="since" title="Since this version">1.0.14+</span> |
| Time mean of the whole volume, NetCDF-4 | 4.6 s | **2.0 s** | <span class="since" title="Since this version">1.0.14+</span> |
| Covariance of w and qv over 48 times, NetCDF-4 | 0.41 s | **0.19 s** | <span class="since" title="Since this version">1.0.14+</span> |
| `grfill` of 1440 × 721 boxes to PNG | 1.4 s | **0.52 s** | <span class="since" title="Since this version">1.0.17+</span> |
| Long formula on 1440 × 721 points | 2.6 s | **1.0 s** | <span class="since" title="Since this version">1.0.0+</span> |
| Time mean of a map, plain binary | 0.02 s | **0.04 s** |  |

256 × 256 points, 48 levels, and 48 times unless noted; four processor cores, default settings, files already in memory, median of five runs, start of the program included. Both give the same results.

## What is new {#new}

No built-in command, function, or option was removed.

**Pictures in the terminal.** Over ssh, without an X server, the picture appears beside the prompt in tmux, in iTerm2, WezTerm, kitty, Ghostty, Konsole, Windows Terminal, and others. See [Terminal and prompt](terminal.md). <span class="since" title="Since this version">1.0.10+</span>

![A terminal split in two: GrADS commands on the left, the map they draw on the right](img/compare-terminal.webp){ loading=lazy }

### Data

| Command | What it does | Since |
| --- | --- | --- |
| `bpopen run.bp`<br>`dtype bp5` | Opens ADIOS2 BP5 output, with or without a descriptor file. Data compressed with Blosc works since 1.0.13. Since 1.0.17 it also reads a dataset whose model run has not ended. | <span class="since" title="Since this version">1.0.0+</span> |
| `sdfopen` | Opens files without longitude or latitude, 365-day calendars, and model grids in metres. Since 1.0.17 it also opens files without values for levels or times, WRF output for example, and says when the times are uneven or a file is cut short. Since 1.0.18 also times written as dates (`yyyymmddhhmmss`), and steps of less than a minute or unknown units, where T counts the steps. Dimensions can have any name, no longitudes and latitudes are needed, and variables can be in groups. | <span class="since" title="Since this version">1.0.9+</span> |
| `d mass_mixing_ratio_of_rain`<br>`d 2m_temperature` | Names of variables, of what `define` makes, and of ensemble members can have any length. The original cuts them after 15 letters, so that only the first of two that begin alike can be had. Variables whose names begin with a digit, or have a sign in them such as `T-surface`, can be used, too, the second as `t_surface`. | <span class="since" title="Since this version">1.0.18+</span> |
| `dtype hdf5_grid` | Also reads files in the format of HDF5 1.10 and later. | <span class="since" title="Since this version">1.0.4+</span> |
| `open ~/data/run.ctl` | `~` stands for the home directory. Since 1.0.17 paths may have 4,095 characters. | <span class="since" title="Since this version">1.0.12+</span> |

### Calculating

| Command | What it does | Since |
| --- | --- | --- |
| `zint(qv*rho,0,5000)` | Integral over height, for example column water vapor. | <span class="since" title="Since this version">1.0.13+</span> |
| `zslice(u,topo)` | The value at another level index for each point, for example just above the terrain. | <span class="since" title="Since this version">1.0.13+</span> |
| `esat(t)`<br>`qvsat(t,p)` | Saturation vapor pressure and mixing ratio over water or ice. | <span class="since" title="Since this version">1.0.13+</span> |
| `roll(q,5,x)` | Moves a field along x or y and wraps around. | <span class="since" title="Since this version">1.0.15+</span> |
| `aave(ta,g)`<br>`th-aave(th,g)` | Area means give a profile, a time series, or a section in one command; from 1.0.14 for NetCDF, HDF5, and BP5, from 1.0.17 for every kind of file and within other expressions. The original needs a loop or `define`. | <span class="since" title="Since this version">1.0.14+</span><br><span class="since" title="Since this version">1.0.17+</span> |
| `ave(ts,t=1,t=last)`<br>`fndlvl(ta,273.15,lev=1000,lev=100)` | `last` and `nx` in the arguments of functions, and `fndlvl` for a number. | <span class="since" title="Since this version">1.0.17+</span> |
| `set threads 8`<br>`grads -j 8` | Uses more processor cores. Since 1.0.10 a line shows progress and the time left when a calculation takes longer than a second. Since 1.0.17 every `d` and `define` has it, since 1.0.18 also `gxprint`; reading BP5 files and drawing count as well. | <span class="since" title="Since this version">1.0.0+</span> |
| `q performance` | Reports how long the last command took and how the data was read. | <span class="since" title="Since this version">1.0.16+</span> |

### Plotting

| Command | What it does | Since |
| --- | --- | --- |
| `undo`<br>`undo 3` | Takes back the last commands that changed the picture. On from the start since 1.0.10, for ten steps, `clear` included. | <span class="since" title="Since this version">1.0.8+</span> |
| `cc`<br>`x` | Clears the picture and keeps the levels, colors, and other settings for the next one. | <span class="since" title="Since this version">1.0.13+</span><br><span class="since" title="Since this version">1.0.15+</span> |
| `set x 1 nx`<br>`set lev first last` | Limits can be given by name, also as `nx/2` or `last`. `dimsize(x)` gives the size. | <span class="since" title="Since this version">1.0.16+</span> |
| `animate`<br>`animate 1 24` | Repeats the picture on the screen for every time, however many variables it shows, and keeps the levels the same. Since 1.0.18 `animate -mp4 clouds` makes a movie, `animate -gs movie` a script with a loop, and `undo` goes back to the picture before. | <span class="since" title="Since this version">1.0.17+</span> |
| `set loopincr 3` | Draws every third time in an animation. | <span class="since" title="Since this version">1.0.16+</span> |
| `gxprint plot.svg transparent` | Leaves out the background. Filled plots in SVG and PDF use far fewer shapes. | <span class="since" title="Since this version">1.0.16+</span> |
| `gxprint plot.png x1600` | One size is enough, the other follows from the page. The original then writes 800 × 618 pixels. | <span class="since" title="Since this version">1.0.18+</span> |
| `set clevs 5 x` | A setting or a `draw` with a mistake changes nothing. The original keeps what stands in front of the mistake, here 5 as the first level. | <span class="since" title="Since this version">1.0.18+</span> |
| `set font 7` | Fonts 6 to 9 are files of your own, `font6.dat` to `font9.dat`. In the original such text, and all that follows it, is missing. So is text in font 4, which has no file; it is now drawn in font 0. | <span class="since" title="Since this version">1.0.18+</span> |

### At the prompt

| Command | What it does | Since |
| --- | --- | --- |
| `help set clevs`<br>`help cbarn`<br>`help scripts` | Tells what a command, a setting, a function, or a script does and how it is typed. The original lists eight commands, whatever is asked. | <span class="since" title="Since this version">1.0.18+</span> |
| `Tab` | Completes commands, options, variables, functions, scripts, and file names. | <span class="since" title="Since this version">1.0.12+</span> |
| ↑ and ↓ | Find earlier commands that start with what you typed. The history is saved between sessions. | <span class="since" title="Since this version">1.0.16+</span> |
| `q commands`<br>`gxprint fig.gs` | Lists the fewest commands that draw the picture on the screen, or writes them as a script. | <span class="since" title="Since this version">1.0.17+</span> |
| `d tss` | After an error GrADS shows how the command is used, and asks “Did you mean: ts?” | <span class="since" title="Since this version">1.0.12+</span> |
| `Ctrl-C` | Clears the line or stops the running command. GrADS stays open. Since 1.0.17 it also stops a picture or a file that is half done. | <span class="since" title="Since this version">1.0.10+</span> |

### Scripts and installing

| Command | What it does | Since |
| --- | --- | --- |
| `color`<br>`xcbar`<br>`hatch` | 76 scripts and functions from Chihiro Kodama’s gscript. | <span class="since" title="Since this version">1.0.13+</span> |
| `plot`<br>`shadcon`<br>`vcr`<br>`subplot` | 13 plotting scripts from Bin Guan’s bGASL, and since 1.0.15 `vvmtopo` for VVM terrain. | <span class="since" title="Since this version">1.0.9+</span> |
| `./opengrads --update` | Installs the newest release. GrADS says at the start when there is one. | <span class="since" title="Since this version">1.0.11+</span> |

## When you switch {#switch}

- **Four threads by default.** `set threads 1` or `-j 1` uses one core, for example on a shared login node. <span class="since" title="Since this version">1.0.0+</span>
- **`x`, `cc`, `undo`, and `bpopen` are commands** (since 1.0.15, 1.0.13, 1.0.8, and 1.0.0). Start a script of yours with one of these names as `run x`. 
- **`subplot` takes other arguments:** `subplot <panels> <index> [<columns>]`. It was `<rows> <columns> <index>`. <span class="since" title="Since this version">1.0.9+</span>
- **Ratios of two negligible fields have a value.** `qi/(qc+qi)` was missing where both are tiny. To leave such points out: `maskout(qi/(qc+qi),qc+qi-1e-8)`. <span class="since" title="Since this version">1.0.17+</span>
- **Model grids in metres become degrees** with `sdfopen`, so that areas and derivatives are right. Limits that you gave in metres need changing. <span class="since" title="Since this version">1.0.9+</span>
- **One calendar at a time.** A 365-day file and a standard one cannot be open together. <span class="since" title="Since this version">1.0.9+</span>
- **`printim plot.png white` is white,** also after `set background`. The original keeps the background color. <span class="since" title="Since this version">1.0.16+</span>
- **Powers of ten on an axis** go away with a format of your own, such as `set ylab %g`. <span class="since" title="Since this version">1.0.10+</span>
- **Ctrl-C no longer ends GrADS.** Use `quit`. <span class="since" title="Since this version">1.0.10+</span>

## What these archives do not include {#missing}

- **Formats:** GRIB2, HDF4, shapefiles, and OPeNDAP station data. GRIB1, NetCDF, HDF5, OPeNDAP grids, and GeoTIFF output are there.
- **Programs:** `gribmap`, `stnmap`, `gribscan`, `grib2scan`, and `bufrscan`. Index and map files made with the original work here.
- **Extension functions:** `re`, `shfilt`, `fish`, `mf`, `bjt`, `orb`, `tle`, `lats`, `gsudf` and its `.gsf` files, and `lats4d`.
- **Interface:** the Athena widgets of `gui` scripts, and the GD printing plug-in.
- **Systems:** Windows, 32-bit Linux, and Intel Macs. There are archives for Linux on x86_64 and aarch64, and for Macs with Apple silicon.

## How this was compared {#method}

OpenGrADS is the official Linux archive of 2.2.1.oga.1 for glibc 2.17, from SourceForge. opengrads-hpc is 1.0.17, or 1.0.18 where the label says so; the times are those of the 1.0.16 download, or of 1.0.17 and 1.0.18 where the label says so. Both ran on Ubuntu 24.04 from 23 to 25 December 2026. For the comparison of pixels, OpenGrADS was built from its source on the same machine, so that both use the same drawing library.

Most labels come from running the same checks in every release since 1.0.8, the others from the [release notes](changelog.md). Plots with `ta`, `ts`, `ua`, `va`, or `hus` use the sample file of OpenGrADS, those with `q` a small generated file.
