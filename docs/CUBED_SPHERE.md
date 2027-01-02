# Cubed-sphere HDF5 and BP5 data

## Open gVVMex output directly

Choose the command that matches your output. Run `q config` to check
for `hdf5` or `adios2-bp5` support.

| Output | Command | Time axis |
| --- | --- | --- |
| One HDF5 snapshot, including SST output | `sdfopen cube_000001.h5` | The snapshot's model time |
| Several HDF5 snapshots | `open vvm.ctl` | The series defined by `TDEF` |
| One BP5 dataset | `bpopen cube.bp` | All recorded BP steps |

Both direct commands detect the pair of `lon` and `lat` arrays shaped
`[6,N,N]` and start on a global map of 4N by 2N + 1 points. The
optional arguments are `[faces|map] [interface]`. The following example
starts on the six faces, selects the second BP step and draws that same
step on a Robinson map.

```text
bpopen cube.bp faces
q file
set t 2
q time
set gxout shaded
d theta
clear
set csview map
set mproj robinson
set gxout shaded
d theta
```

For a single snapshot, use `sdfopen cube_000001.h5 faces` and omit
`set t 2`. To display vertical velocity, open the interface levels
in a fresh session with `bpopen cube.bp interface` or
`sdfopen cube_000001.h5 interface`, then use `d w`. Run `q csview`
for the active view and `q ctlinfo` for the inferred descriptor.

The BP5 reader uses the scalar `model_time_s` at each step, including
a nonzero restart time. It also recognizes `time` in seconds. The axis
must increase with a uniform spacing representable in nanoseconds. If
the time coordinate is missing or uneven, the reader warns and labels
steps at one-minute intervals. These fallback labels are indices.
A BP5 descriptor can set explicit times and map resolution with
`DTYPE bp5` and `PDEF N N cubed_sphere map`. Use one BP5 dataset per
descriptor. Each step holds a slab for each requested height.

## Switch views with one open file

Open the [map descriptor](examples/cube_map.ctl) once. In a fresh session,
try the following commands at the GrADS prompt.

```text
open cube_map.ctl
set t 2
set z 1
set csview faces
set gxout shaded
d theta
clear
set csview map
set mproj robinson
set gxout shaded
d theta
q csview
```

Use `clear`, `set csview faces`, and another display command to return to
the six native panels. The same commands work after `sdfopen`, `bpopen` and `csopen`. The choice
applies to the default file. Inspect it with `q csview` or `q csview 2` for
file 2. Each view keeps its own lookup until the file closes.

- `PDEF` selects the initial view. To specify map resolution in advance,
  start with a map descriptor. A faces descriptor defaults to a global
  map of 4N by 2N + 1 points when you switch to `map`.
- Each `set csview` selects the full X/Y extent for the requested grid,
  using −180 to 180 degrees for wrapping maps. Set a regional subset
  afterwards. Z, time and ensemble selections stay in effect.
- `set mproj` controls the map projection. It has no effect on the six
  panels. Use `clear` between plots to avoid overlaying the two views.
- A variable created with `define` retains the grid on which it was
  computed. Recompute it after switching views to use the new grid.
- To keep the VVMex command `d th` for a 20-level `theta` field, declare
  `/Step0/theta=>th 20 z,f,y,x Potential temperature [K]` under `VARS`.

## Choose the initial view in a CTL file

The [C128 faces descriptor](examples/cube_faces.ctl) and
[C128 map descriptor](examples/cube_map.ctl) assume 13 snapshots at six-hour
intervals, numbered 000000 to 000012. Put the descriptors beside the HDF5
files or edit `DSET`. Adjust the start date, spacing, number of times and
heights to your model. For this example the date is an arbitrary origin.

```text
DSET ^cube_%tm6.h5
TITLE C128 cubed sphere faces
DTYPE hdf5_grid
OPTIONS template
PDEF 128 128 cubed_sphere faces
XDEF 515 LINEAR 1 1
YDEF 386 LINEAR 1 1
ZDEF 16 LINEAR 500 1000
TDEF 13 LINEAR 00Z01JAN2000 6hr
UNDEF -9.99e8
VARS 2
Step0/theta=>theta 16 z,f,y,x Potential temperature [K]
Step0/cell_area=>area 0 f,y,x Cell area [m2]
ENDVARS
```

To start in `map` mode, change these three records. The following grid has 0.5-degree
spacing and includes both poles.

```text
PDEF 128 128 cubed_sphere map
XDEF 720 LINEAR 0 0.5
YDEF 361 LINEAR -90 0.5
```

- Both numbers in `PDEF N N cubed_sphere faces|map` give the size of **one**
  square face. Write this record before `VARS`.
- For `faces`, set X and Y sizes to 4N + 3 and 3N + 2 and use `LINEAR 1 1`.
  For `map`, give increasing, linear longitude and latitude axes in degrees.
  Regional grids are supported, including ones crossing the date line.
  A longitude axis with size times spacing equal to 360 wraps.
- `f` denotes the six faces in file order. Use `f,y,x` for a surface field
  and `z,f,y,x` for a field with levels. Use the exact HDF5 dataset path
  before `=>` and the desired GrADS alias after it. Drop `Step0/` for
  datasets at the file root. The [vertical velocity example](examples/cube_w_map.ctl)
  uses 15 interface heights for `Step0/w` and `Step0/W` on this C128 grid.
- `%tm6` gives `000000` at T=1 and `%t6` gives `000001`. Use one HDF5
  snapshot per time on a fixed mesh. A missing snapshot gives missing
  values. GrADS uses the time axis from `TDEF`. For a single file give its
  literal path, omit `OPTIONS template`, and use `TDEF 1`.
- A CTL map reads `lon` and `lat` on the first available data request
  and reuses the lookup for all times. A CTL faces view needs only the
  selected data arrays. The file shapes are checked at read time.

### Model time and fractional seconds

For a gVVMex SST or HDF5 series, open the generated `vvm.ctl` for cell
fields such as `th` or `theta`. Use `vvm_w.ctl` for interface fields such
as `w`. Both descriptors allow switching views. The calendar date
`00Z01JAN2000` represents model time zero. A restart keeps the elapsed
time and original snapshot numbers. The selected time or time range
appears in the lower right of both views. Use `set timelab off` to hide it.

A linear CTL time axis accepts `sec` or `s` increments with up to nine
decimal places, including `30sec` and `0.025sec`. Give an absolute time
as `HH:MM:SS[.fraction]ZDDMMMYYYY`. For example, three frames starting
at 50 milliseconds use this record.

```text
TDEF 3 LINEAR 00:00:00.05Z01JAN2000 0.025sec
```

Select the middle frame by index or by its timestamp. The following
commands select the same frame twice, then plot the three-frame mean.

```text
open vvm.ctl
set t 2
q time
set time 00:00:00.075Z01JAN2000
q dims
d ave(th,t=1,t=3)
```

For a series, GrADS uses the descriptor's `TDEF` even when the snapshots
contain `model_time_s`. This requires a uniform output interval. To inspect
the timestamp of a particular snapshot independently, use `csopen`.

### Plot, average and animate

For a [terminal display](TERMINAL.md) without X, start a fresh session
with `./opengrads -l -d Term`. The same CTL files work in a tmux pane,
inline on a graphics terminal and in a desktop window. This example plots all six panels
for the first snapshot, then a time mean on the Robinson projection.

```text
open cube_map.ctl
set csview faces
set gxout shaded
set grid off
d theta
clear
set csview map
set mproj robinson
set gxout shaded
define thmean = ave(theta,t=1,t=13)
d thmean
```

For an interactive animation with the current view, enter

```text
clear
set gxout shaded
set loopdim t
set t 1 nt
d theta
```

`q ctlinfo` shows the selected view and variable dimensions. To return to
a single time, use `set t 1`.

## Open a single snapshot without a CTL file

```text
csopen path.h5 faces [interface]
csopen path.h5 map [nx ny] [interface]
```

In a fresh landscape session, the [example script](cubed_sphere.gs) writes
`faces.png` and `map.png` in the current directory. Pass a file, variable,
one-based Z index and optional unit label. For example, from the source tree
with a gVVMex history file, run `./opengrads -l` and enter

```text
run docs/cubed_sphere.gs cube_000006.h5 theta 1 K
```

## Inspect all six faces

```text
csopen cube_000006.h5 faces
q file
set z 1
set grid off
set gxout shaded
d theta
```

The axes count grid points. The unfolded cube uses gVVMex storage order
`+X -X +Y -Y +Z -Z`. Local i increases rightward and j upward on each face.
The figure below gives the face names and their zero-based storage indices.

```text
        +Z (4)
-Y (3)  +X (0)  +Y (2)  -X (1)
        -Z (5)
```

Each native cell occurs once. The grid is (4N + 3) by (3N + 2), with missing
values in unused areas and one missing row or column between adjacent
panels. For the +X face alone on C128, use `set x 130 257` and
`set y 130 257`. The first grid point of a panel in column c and row r,
counted from zero at the lower left, is (1 + c(N + 1), 1 + r(N + 1)).
GrADS has no cross-panel derivative or halo exchange in this view.

## Switch to a map

Continue the session above with the same file and level.

```text
clear
set csview map
set mproj robinson
set gxout shaded
d theta
```

Use `set mproj latlon` for a rectangular map. Other GrADS projections work
with their normal domain restrictions. To switch back, use `clear` and
`set csview faces`.

The default `csopen` map has 4N distinct longitudes starting at 0 degrees east
and 2N + 1 latitudes including both poles. Longitude wraps. The default
display includes the repeated meridian at 360 degrees. Use `set x 1 nx`
for a single copy. A custom grid needs nx >= 4 and ny >= 3.

GrADS builds a nearest-cell lookup from the supplied spherical coordinates
once per open file or template. For each source center it searches targets within 2.5/N
radians and keeps the largest unit-vector dot product at each target.
The lookup fails if any target remains uncovered. This works across the
antimeridian, panel boundaries and poles. Missing cells stay missing.
This sampling is intended for visualization. It does not conserve area
integrals. Each read uses one native horizontal slab at a time.

### Drawing repeated maps

The lookup stores the index of the nearest native cell for each map point.
Keep the file open and change `set t`, `set z` or the variable to reuse
it. A switch to `faces` and back also reuses it. Opening a different
snapshot with `sdfopen` creates a separate lookup. For a fixed mesh, use a
template CTL or a single BP5 dataset to share the lookup across times.

On an OpenMP build, try `set threads 16` before opening the file. Large
maps divide the latitude rows among workers. Workers also gather the
selected data and prepare the edges for `set gxout shaded`. Polygon drawing
remains ordered. `q performance` after `d theta` reports evaluation time
and display time separately. A lookup built during `sdfopen` is included
in the open time, outside that report.

## Input and vertical coordinates

- Supply datasets at the HDF5 root or under `Step0`. The latter takes
  precedence. `sdfopen` and `csopen` read the scalar `model_time_s` as seconds since
  `00Z01JAN2000`. Without that scalar the time defaults to `00Z01JAN2000`.
- `lon` and `lat` must have shape `[6,N,N]`. Angles default to radians.
  Units starting with `deg` select degrees. The map uses these positions
  regardless of face order. The net and its example labels assume the
  gVVMex convention above.
- Numeric cell fields have shape `[6,N,N]` or `[level,6,N,N]`. Names start
  with a letter and contain letters, numbers or underscores. Use `q file`
  to see available variables. Scalar `_FillValue`, `missing_value`,
  `scale_factor` and `add_offset` are supported. Nonfinite values are masked.
- Use `csopen cube_000006.h5 map interface` for fields with a
  `dimensions` attribute beginning with `interface `. For example, `d w`
  plots vertical velocity. The distinct uppercase integral `W` appears as
  `w_integral`. The corresponding `level` or `interface` axis supplies
  increasing physical heights when present. Otherwise Z counts layers.
- The reader skips restart buffers and unstructured edge and vertex
  arrays. It does not reconstruct wind vectors from edge integrals.
- Each HDF5 file holds one snapshot. A BP5 dataset may contain many
  steps on a fixed mesh. The BP5 reader uses root-level variable names
  and global arrays. Fields written once are shared across steps.

## Verification

`pytests/TestCubedSphere.sh` uses the HDF5 development library and Cairo.
It creates a C5 fixture, checks every native and projected grid point,
exercises masks, height selection, time templates, DEFINE and AVE, and renders both views.
With a BP5-enabled build and `adios2-config` on PATH or under
`$OPENGRADS_ADIOS2_ROOT/bin`, it also compares direct HDF5 and BP5
reads, including fractional times and interface heights.
