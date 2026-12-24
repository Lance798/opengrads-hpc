# Scripts

A script is a text file with GrADS commands in quotes and some logic around them.
Type its name to run it: `map` runs `map.gs` in the present folder.

## A first script

```grads title="map.gs"
* everything in quotes is a command; a star begins a comment
'reinit'
'open model.ctl'
'set lon 60 180'
'set lat 0 60'
'set lev 500'
'set gxout shaded'
'd ta-273.15'
'cbarn'
'draw title Temperature at 500 hPa [C]'
'gxprint map.png white'
```

```grads
map
```

With `gxprint map.gs` <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span> GrADS writes such a script for the picture on the
screen.

## Variables and loops

Outside of quotes are variables, next to each other they are joined. This draws and
saves one map for each level:

```grads title="levels.gs"
'reinit'
'open model.ctl'
'set gxout shaded'
z = 1
while (z <= 7)
  'c'
  'set grads off'
  'set z 'z
  lev = subwrd(result,4)
  'd ta-273.15'
  'cbarn'
  'draw title Temperature at 'lev' hPa'
  'gxprint ta_'lev'.png white'
  z = z + 1
endwhile
say 'done'
```

```grads
levels
```

![The last picture of the loop: temperature at 100 hPa](img/scripts-levels.webp){ width="640" loading=lazy }

`result` holds what the last command printed. `subwrd(result,4)` takes the fourth
word, `sublin(result,2)` the second line, and `subwrd(sublin(result,2),4)`
<span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span> both. To see what a command prints, type it at the prompt.

## Arguments

What follows the name of the script arrives in `args`:

```grads title="section.gs"
function main(args)
lat = subwrd(args,1)
var = subwrd(args,2)
if (var = '')
  say 'Usage: section latitude variable'
  return
endif
'open model.ctl'
'set lat 'lat
'set lev 1000 100'
'set zlog on'
'set gxout shaded'
'd 'var
'cbarn'
'draw title 'var' at 'lat' degrees'
return
```

```grads
section 34 ua
```

![A vertical section drawn by a script with arguments](img/scripts-section.webp){ width="640" loading=lazy }

| To write | Do it like this |
| --- | --- |
| Compare: equal, not equal, and, or | `=`, `!=`, `&`, `\|` |
| Print a text | `say 'level 'lev` |
| Ask the user | `pull answer` |
| Format a number | `math_format('%.1f',x)` |
| Round, integer part, root, power | `math_nint(x)`, `math_int(x)`, `math_sqrt(x)`, `math_pow(x,2)` |
| Is it a number? | `valnum(x)`: 0 no, 1 whole, 2 with decimals |
| Read and write a file | `rec=read('list.txt')`, then `sublin(rec,2)` is the line; `write('out.txt',text)` |
| Many values under numbered names | `v.1 = 5`, `v.i` with the value of `i` |

## Panels with one color bar

Fix levels and colors, so that one bar is right for all. `set parea` puts the frame
of each plot to its place.

```grads title="panels.gs"
'reinit'
'open model.ctl'
'set lon 60 180'
'set lat 0 60'
'set xlopts 1 3 0.09'
'set ylopts 1 3 0.09'
t = 1
while (t <= 4)
* two columns and two rows, in inches from the lower left corner
  x = 0.8 + 5.1 * math_mod(t-1,2)
  y = 4.7 - 3.4 * math_int((t-1)/2)
  'set parea 'x' 'x+4.6' 'y' 'y+2.6
  'set t 't
  'q time'
  date = subwrd(result,3)
  day = substr(date,4,5)
  'color -40 40 10 -kind blue->white->red'
  'set grads off'
  'd ts-273.15'
  'draw title 'day
  t = t + 1
endwhile
'xcbar 2.5 8.5 0.5 0.7 -edge triangle'
```

```grads
panels
```

![Four days on one page with a common color bar](img/scripts-panels.webp){ width="640" loading=lazy }

## Interpolate to a height <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span> {#interpolate-to-a-height data-toc-label="Interpolate to a height"}

`pinterp`, `zinterp`, and other bundled functions need `rc = gsfallow('on')` once at
the beginning. They return the name of the result.

```grads title="height.gs"
rc = gsfallow('on')
'reinit'
'open model.ctl'
'set lon 60 180'
'set lat 0 60'
'set gxout shaded'
'set grads off'
'd 'zinterp('ta','zg',3000)'-273.15'
'cbarn'
'draw title Temperature at 3000 m [C]'
```

```grads
height
```

![Temperature interpolated to 3000 m](img/scripts-height.webp){ width="640" loading=lazy }

## Where GrADS looks for scripts

In the present folder, then in those of `GASCRP`, then among the bundled ones. Put
your own collection into one folder and add to `~/.bashrc`:

```bash
export GASCRP="$HOME/grads-scripts"
```

`help scripts` <span class="since" title="Only in opengrads-hpc, since this version">1.0.18+</span> lists all of them, and `help subplot` tells how one is used. For
your own, a first line such as `* section - Section along a latitude: section 34 ua` is
enough.

| Bundled script | What it does |
| --- | --- |
| `cbarn`, `xcbar` <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> | Color bars |
| `color` <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> | Levels and colors by name |
| `subplot` <span class="since" title="Only in opengrads-hpc, since this version">1.0.9+</span> | Several plots on a page |
| `plot`, `legend` <span class="since" title="Only in opengrads-hpc, since this version">1.0.9+</span> | Several lines with a legend |
| `animate` <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span> | Animates the picture on the screen |
| `basemap` | Fills land or ocean |
| `hatch` <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> | Hatching where a condition holds |
| `zoom` | Zooms into the box you draw with the mouse |
| `windrose`, `hist` | Wind rose, histogram |
| `plotskew` | Skew-T diagram |
| `vvmtopo` <span class="since" title="Only in opengrads-hpc, since this version">1.0.15+</span> | Terrain heights for the staggered winds of VVM |
