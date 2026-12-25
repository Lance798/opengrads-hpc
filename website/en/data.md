# Open your data

Which command opens a file depends on how much the file says about itself.

| Data | Open it with |
| --- | --- |
| NetCDF with longitude, latitude, time | `sdfopen file.nc` |
| Other NetCDF or HDF5 | `open file.ctl`, a descriptor that you write |
| Plain binary | `open file.ctl` |
| ADIOS2 BP5 <span class="since" title="Only in opengrads-hpc, since this version">1.0.0+</span> | `bpopen run.bp`, or `open file.ctl` |
| GRIB1 | `open file.ctl`, with an index file from `gribmap`. Run it again after each change of the descriptor |
| Stations | `open file.ctl`, see [Station data](stations.md) |
| OPeNDAP | `sdfopen http://...` |

After opening, `q file` lists the variables and `q ctlinfo` shows the whole
description, also of a file opened with `sdfopen`.

```grads
sdfopen cloud.nc
q file
```

```text title="Output"
File 1 : Made-up cumulus clouds for the documentation of opengrads-hpc
  Descriptor: cloud.nc
  Binary: cloud.nc
  Type = Gridded
  Xsize = 48  Ysize = 48  Zsize = 40  Tsize = 7  Esize = 1
  Number of Variables = 8
     w  40  t,z,y,x  vertical wind
     th  40  t,z,y,x  potential temperature
     qv  40  t,z,y,x  water vapor mixing ratio
     qc  40  t,z,y,x  cloud water mixing ratio
     u  40  z  mean eastward wind
     v  40  z  mean northward wind
     rho  40  z  air density
     p  40  z  pressure
```

Names can have any length, and begin with a digit: `2m_temperature` <span class="since" title="Only in opengrads-hpc, since this version">1.0.18+</span>.
Capital letters make no difference, and a sign that means something in an expression
becomes an underscore: `T-surface` is `t_surface`.

What `sdfopen` does not find in a file it counts, and says so: `X counts grid points`,
`T counts its steps`. The axis has grid numbers then instead of degrees or dates. So it
is with times that are less than a minute apart, or in units that GrADS does not know
<span class="since" title="Only in opengrads-hpc, since this version">1.0.18+</span>: choose them with `set t 5`. For the right axes write a descriptor.

## Write a descriptor

A descriptor is a small text file that says where the data are and what the axes
mean. This one belongs to a plain binary file:

```text title="monthly.ctl"
dset ^monthly.dat
title ten years of monthly surface temperature
options little_endian
undef -9.99e8
xdef 72 linear 0 5
ydef 37 linear -90 5
zdef 1 levels 1000
tdef 120 linear jan2011 1mo
vars 1
sst 0 99 surface temperature [K]
endvars
```

| Line | What it says |
| --- | --- |
| `dset ^file.dat` | The data file. `^` means: in the folder of the descriptor |
| `undef -9.99e8` | The value that stands for missing data |
| `xdef 72 linear 0 5` | 72 columns, the first at 0, 5 degrees apart |
| `ydef 37 levels -90 -85 ...` | Uneven rows: every value listed |
| `zdef 40 linear 25 50` | Levels, in hPa from large to small, or in metres |
| `tdef 24 linear 00z01jul2024 1hr` | First time and step: `mn`, `hr`, `dy`, `mo`, `yr` |
| `options little_endian` | Also `big_endian`, `yrev` (first row in the north), `zrev`, `sequential` (Fortran records) |
| `sst 0 99 text` | Name, number of levels (0: a surface field), 99, description |

## NetCDF and HDF5 with a descriptor

Add `dtype netcdf` and tell for each variable its name in the file and the order of
its dimensions. A reference profile has only `z`.

```text title="cloud.ctl"
dset ^cloud.nc
title small cumulus clouds
dtype netcdf
undef -9.99e8
xdef 48 linear 0.0625 0.125
ydef 48 linear 0.0625 0.125
zdef 40 linear 25 50
tdef 7 linear 04:00z01jul2024 10mn
vars 4
w=>w     40 t,z,y,x vertical wind [m/s]
th=>th   40 t,z,y,x potential temperature [K]
qc=>qc   40 t,z,y,x cloud water [kg/kg]
rho=>rho 40 z       air density [kg/m^3]
endvars
```

Left of `=>` is the name in the file, right of it the one to use in GrADS. For HDF5
the first lines are `dtype hdf5_grid`, and names can have a path: `/group/qc=>qc`.

A variable with one more dimension, say forecast steps or soil layers, needs the number
of the one to use in that place, counted from 0: `swc=>swc1 0 t,0,y,x`.

## Many files as one

When every file holds a part of the time, put the date into the name and add
`options template`. GrADS then opens the right one.

```text
dset ^run.%y4%m2%d2_%h2.nc
options template
tdef 72 linear 00z01jul2024 1hr
```

| Code | Stands for |
| --- | --- |
| `%y4` `%m2` `%d2` `%h2` `%n2` | Year, month, day, hour, minute |
| `%t6` | Number of the time, six digits: 000001 |
| `%tm1` | The same, beginning with 0 |
| `%e` | Name of the ensemble member |

Each file is read with its own `scale_factor`, `add_offset`, and missing value
<span class="since" title="Only in opengrads-hpc, since this version">1.0.18+</span>, which differ from month to month in a reanalysis such as ERA5.

For NetCDF files that `sdfopen` can read, three lines are enough. Open them with
`xdfopen run.xdf`; `time` is the name of the dimension in the files:

```text title="run.xdf"
dset ^run.%y4%m2%d2.nc
options template
tdef time 72 linear 00z01jul2024 1hr
```

If the files hold an ensemble, all its members are there, and the first file may be
missing <span class="since" title="Only in opengrads-hpc, since this version">1.0.18+</span>. When each member has files of its own, put `%e` into
their name, and list the members <span class="since" title="Only in opengrads-hpc, since this version">1.0.18+</span>:

```text title="members.xdf"
dset ^%e.%y4%m2%d2.nc
options template
tdef time 72 linear 00z01jul2024 1hr
edef %nodim% 3 names c00 p01 p02
```

## Model grids

| Model | How |
| --- | --- |
| VVM, other models with x and y in metres | `sdfopen` <span class="since" title="Only in opengrads-hpc, since this version">1.0.9+</span> turns metres into degrees, so that areas and gradients are right. The middle of the domain is at 0 degrees |
| WRF | `sdfopen` <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span> for a quick look at `wrfout`, with grid numbers as axes and without the staggered winds. For maps convert the files first, for example with ARWpost |
| BP5 | `bpopen` finds variables, axes, and times itself. See [BP5.md](https://github.com/Lance798/opengrads-hpc/blob/main/docs/BP5.md) |
