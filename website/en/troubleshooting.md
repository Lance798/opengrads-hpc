# When something goes wrong

## No picture, or not the right one

| What you see | What to do |
| --- | --- |
| "Entire Grid Undefined" on the page | There is no data at this time, level, or place. `q dims` shows what is set, `q file` what the file has |
| "Constant field" | Every value is the same, for example cloud water at a level without clouds. Choose another level or time |
| "Result value = 283.5" and no picture | Longitude, latitude, level, and time are all fixed. Give one of them a range: `set lon 100 150` |
| "Too many varying dimensions" | Three or more ranges at once. Fix one: `set z 1` |
| A black background in the saved file | `gxprint plot.png white` |
| The new plot lies on top of the old one | `c` clears the page first |
| Colors or levels of the last plot are gone | `c` clears them, too. Set them again before `d`, or clear with `cc` <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> |
| "No shading information" from `cbarn` or `xcbar` | They need a plot with colors before them: `set gxout shaded`, then `d` |
| A map of strange size, or none | `set mproj scaled` fills the frame. Is the grid in degrees? `q ctlinfo` tells |

## Errors

| Message | What it means |
| --- | --- |
| `'temp' not a variable or function name` | Look up the name with `q file`. Names on the left of `=>` in a descriptor are those of the file |
| `Can't open description file` | The file is not in the folder where GrADS was started. Give its path |
| `X counts grid points`, `T counts its steps` | `sdfopen` finds no coordinates or dates in the file that it knows, and uses numbers, see [Files without coordinates](data.md#files-without-coordinates) |
| `Incompatable grids` | The two fields have different grids. Bring one to the other: `lterp(a.2,b.1)` |
| `Attempt to set or modify varying dimension` | `ts(x=3)` while X has a range. Fix it first: `set x 3` |
| `Cannot use an offset value with a varying dimension` | `t-1` while T has a range. Put `tloop( )` around it, or `define` it |

## Wrong numbers

| What you see | Look at this |
| --- | --- |
| Values such as 1e20 or -999 in colors | The missing value is not known. Put `undef -999` into the descriptor, or leave them out: `d maskout(x,x+900)` |
| North and south are swapped | `options yrev` in the descriptor |
| Noise instead of a map | Wrong byte order, or Fortran records: `options big_endian`, `options sequential` |
| The mean differs from Python | `aave` weights by area, `np.mean` does not. `amean(x,g)` weights by degrees, `asumg` just adds |
| Old and new version differ | See [what was corrected](compare.md) |

## Slow

| What takes long | Faster |
| --- | --- |
| Averages over many times | `set threads 8`, or `opengrads -j 8` |
| The same calculation in several plots | `define` it once |
| Contours of a grid with millions of points | `set gxout grfill` |
| Everything, over `ssh -X` | [Pictures in the terminal](terminal.md) |

`q performance` <span class="since" title="Only in opengrads-hpc, since this version">1.0.16+</span> after a command tells where its time went. ++ctrl+c++ stops
what takes too long.

## Report a problem

Open an [issue](https://github.com/Lance798/opengrads-hpc/issues) with the commands, the
message, and what `q config` prints. A small data file that shows the problem helps most.
