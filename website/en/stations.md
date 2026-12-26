# Station data

Station data have a place and values, but no grid. The sample is made up: 17 places
in Taiwan, eight times.

## Values on a map

```grads
open stations.ctl
set lon 119 123
set lat 21.5 26
set mpdset hires
set map 15 1 4
set gxout value
set ccolor 1
set digsiz 0.14
d t
```

![Temperatures at places in Taiwan](img/stations-values.webp){ width="420" loading=lazy }

## Wind barbs

```grads
open stations.ctl
set lon 119 123
set lat 21.5 26
set mpdset hires
set map 15 1 4
set t 5
set gxout barb
set digsiz 0.09
set ccolor 4
set cthick 6
d u*1.944;v*1.944
```

![Wind barbs at places in Taiwan](img/stations-barbs.webp){ width="420" loading=lazy }

A third variable is written beside each barb: `d u*1.944;v*1.944;t`. `set stid on`
adds the names of the stations.

## One station over time <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span> {#one-station-over-time data-toc-label="One station over time"}

```grads
open stations.ctl
set lon 121.51
set lat 25.04
set t 1 last
d t(stid=TAIPEI)
draw title Temperature in Taipei [C]
```

![Temperature at one station over two days](img/stations-series.webp){ width="640" loading=lazy }

## From stations to a grid

`oacres` needs a grid from a second file to put the result on. The numbers are the
radii of its passes in grid lengths of that grid, from large to small.

```text title="taiwan.ctl"
dset ^monthly.dat
undef -9.99e8
xdef 41 linear 119 0.1
ydef 46 linear 21.5 0.1
zdef 1 levels 1000
tdef 1 linear 00z01dec2024 6hr
vars 1
grid 0 99 only its grid is used
endvars
```

```grads
open stations.ctl
open taiwan.ctl
set dfile 2
set lon 119.4 122.4
set lat 21.6 25.8
set mpdset hires
set gxout shaded
d oacres(grid.2,t.1,10,7,4,2)
cbarn
set gxout value
set ccolor 1
set digsiz 0.1
d t.1
```

![Station temperatures and the field made from them](img/stations-oacres.webp){ width="420" loading=lazy }

## Make a station file

A station file is binary: for each report a header with name, latitude, longitude,
time, number of levels, and a flag, then the values; after each time a header with
zero levels. A second file, the map, says where each time begins. It is made with
`stnmap -i stations.ctl`, which comes with OpenGrADS and GrADS but not with this
archive. In Python both take a few lines:

```python title="stations.py"
import struct

times = [[('TAIPEI', 25.04, 121.51, 21.3), ('HUALIEN', 23.98, 121.61, 23.0)],    # name, lat, lon, value
         [('TAIPEI', 25.04, 121.51, 22.8), ('HUALIEN', 23.98, 121.61, 24.1)]]
data, starts = b'', []
for reports in times:
    starts.append(len(data))
    for name, lat, lon, value in reports:
        data += struct.pack('<8sfffii', name.encode().ljust(8), lat, lon, 0.0, 1, 1)
        data += struct.pack('<f', value)                       # one value for each variable
    data += struct.pack('<8sfffii', b' '*8, 0, 0, 0, 0, 0)     # the end of this time
open('obs.dat', 'wb').write(data)
n = len(times)
open('obs.map', 'wb').write(b'GrADS_stnmapV002' + struct.pack('>%di' % (2+2*n), n, 1,   # 1: values in a report
                                                              *starts, *map(len, times)))
open('obs.ctl', 'w').write("""dset ^obs.dat
dtype station
stnmap ^obs.map
options little_endian
undef -999
tdef %d linear 00z01dec2024 6hr
vars 1
t 0 99 temperature [C]
endvars
""" % n)
```

Run it with `python3 stations.py`, then:

```grads
open obs.ctl
set lon 120 122
set lat 23 26
d t
```
