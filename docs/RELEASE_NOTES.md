## opengrads-hpc 1.0.19

Open gVVMex cubed-sphere output and switch between the six native faces
and a global map in one session.

The GrADS baseline remains `2.2.1.oga.1`.

### Cubed-sphere data

- Use `sdfopen cube_000001.h5` for one HDF5 snapshot, `bpopen cube.bp` for
  a BP5 series, or `open vvm.ctl` for a series of HDF5 snapshots.
- Try `set csview faces`, then `d theta`. Use `clear`, `set csview map`
  and `d theta` to plot the same field on a map. See the
  [cubed-sphere guide](CUBED_SPHERE.md) for projections and interface levels.
- Model time includes fractional seconds. A run that starts from a restart
  retains its elapsed model time when the file supplies it.

### Drawing

- Large maps build the nearest-cell lookup in parallel and reuse it across
  view changes. Shaded plots also prepare colour boundaries in parallel.
- On Linux, the source launcher can start the Term display when a compiler
  module on the library path supplies an older C++ runtime.

<!-- end of the release page -->

### Details

The map uses the nearest native cell for each longitude and latitude.
Use the native data for area integrals. A BP5 file without a usable uniform
clock opens with a warning and one-minute step labels. A descriptor can
provide an explicit time axis.

## opengrads-hpc 1.0.18.1

Several lines can be pasted at the prompt, and all of them run.

The GrADS baseline remains `2.2.1.oga.1`.

### Corrected

- **Pasting several commands** ran only the first one, without a word on the others,
  since the line editor in the archives hands over what is pasted as one line. Now each
  line is a command: press Return after pasting, and they run one after the other. See
  [PROMPT.md](PROMPT.md#paste-several-lines).
- `d u;v` drew nothing after `set gxout geotiff`, `kml`, or `shp` if X and Y count grid
  points in the file. A grid is refused for such a file by where it comes from, `d v.2`
  too, and no longer by the default file.

<!-- end of the release page -->

### Details

- **Pasted lines.** Each is shown with the prompt above what it prints, and is an entry
  of its own in the history. Blank lines, blanks in front, and remarks that begin with `*`
  are left out. A script that asks something with `pull` waits for the keyboard and does
  not take the next line. After Ctrl-C the lines that are left do not run, and it is said
  how many there were.

## opengrads-hpc 1.0.18

Commands, settings, functions, and scripts can be looked up at the prompt, and an
animation can be saved as a movie. Names can have any length, and `sdfopen` opens more
files. The largest parts of the program were written anew in small pieces, and what
turned out to be wrong on the way is corrected.

Please update if you use one of these, since the values were wrong without a message.
In OpenGrADS, too:

- Many packed files opened as one, such as the months of a reanalysis: the scale of
  the first file was used for all of them.
- `sdfopen` and a file with a single level in Pa, or with evenly spaced ones.
- Binary files with `options sequential` and numbers of one or two bytes, from the
  second time on.
- A GRIB descriptor that got or lost variables or levels after `gribmap` had been run
  for it.
- `ave`, `sum`, and the like with an increment and `-b`, as in
  `ave(ts,t=1,t=9,2,-b)`: every time was taken.
- `lterp` with `aave` or `amean` to a grid that reaches beyond the source.
- `amaxlocx`, `amaxlocy`, `aminlocx`, and `aminlocy` of a field without X or Y, such
  as a zonal mean.
- `set fwex` together with `set lon` or `set lat`: numbers from beside the grid were
  written.

Only in opengrads-hpc:

- A descriptor that fixes a dimension by its number, as in `t,0,z,y,x`: wrong in
  1.0.14 to 1.0.16, and refused by 1.0.17.
- Many files opened as one by `xdfopen` with `options template 365_day_calendar`: from
  March of a leap year on, the values were those of the day before, in 1.0.9 to 1.0.17.
- `animate` with several layers in 1.0.17: a level, region, or option that was set
  between two `d` was in effect for the first of them, too, in every frame.
- `aave`, `ave` over Y, and the like for files without latitudes: the numbers of the
  grid points were taken for degrees, so that rows counted less and less.

The GrADS baseline remains `2.2.1.oga.1`.

### New

- **`help`** tells how something is used: `help set clevs`, `help ave`,
  `help cbarn`. `help scripts` lists the scripts with a line on each. See
  [PROMPT.md](PROMPT.md#help).
- **`animate -mp4 clouds`** saves the animation as a movie, with the program
  `ffmpeg`. Without it, the frames are kept as pictures. See
  [PICTURE_COMMANDS.md](PICTURE_COMMANDS.md#as-a-movie).
- **`animate -gs movie`** writes the animation as a script with a loop, for you to
  change. In it, **`reset settings`** gives the options and dimensions their defaults
  for each frame and leaves the page as it is. See
  [PICTURE_COMMANDS.md](PICTURE_COMMANDS.md#as-a-script-with-a-loop).
- **Names of any length** for variables, for what `define` makes, and for members of
  an ensemble. They were cut after 15 letters, so that `mass_mixing_ratio_of_cloud`
  and `mass_mixing_ratio_of_rain` had the same name. The short names still work.
- **`sdfopen` needs no longitudes and latitudes.** Dimensions can have any name, such as
  `nx` or `ROW`, and count grid points if the file has no values for them. Variables can
  be in groups, as in the files of satellites, and times can be dates
  (`yyyymmddhhmmss`), or have steps of seconds or unknown units, where T counts them.
- **Many NetCDF files as one with `xdfopen`:** an ensemble in the files has all its
  members, each member can have files of its own, and the first file may be missing.

### Improved

- **A mistake in `set` or `draw` changes nothing.** `set clevs 5 x` used to change
  the first level, and `set gxout` with a misspelled word ended `stat`.
- **`undo` after an animation** brings back the picture from before.
- **`q commands` and `gxprint fig.gs`** no longer calculate anything again, so they
  are quick also for pictures that took long.
- **The progress line** knows how much is left in more cases: reading BP5 files,
  `vint`, `fndlvl`, `oacres`, statistics over time, drawing large grids, and
  `gxprint`. It used to show only the time that had passed. Ctrl-C stops long reads
  of BP5 files, too.
- **`open` tells when a GRIB file needs `gribmap` again,** as its descriptor got or
  lost variables or levels. Files with thousands of variables open in a moment.
- `gxprint plot.png x1600` is enough; the height follows from the page.

### Corrected results

- What is listed at the top.
- NetCDF and HDF5 variables for which the descriptor lists dimensions that they do
  not have, such as `rho=>rho 40 z,y,x` for a profile. The numbers beside the first
  were from anywhere.
- Levels without units with `sdfopen`, and pressures that `zdef` names for `xdfopen`:
  they could be upside down.
- Colors and lines where they cross a corner of the frame, and arrows and error bars
  that lie on the frame (ARM and macOS).
- `q w2gr`, `q xy2gr`, and the like after a plot of time by height or with
  `set xyrev on`, for a line on top of a map, and after the data of the plot were
  closed or undefined.

### Fixed

- These no longer end GrADS: a NetCDF variable whose `missing_value` has more than one
  number; a mistake in the first argument of `lterp` or `stnave`, behind another field,
  as in `d ts-lterp(tss,ps)`; a script that runs itself, or a function in a script that
  calls itself without an end; an increment of 0; numbers in dates that are too large;
  and a damaged index.
- Text in font 4, which has no file, and in fonts of your own, 6 to 9, was missing,
  and so was what came after it. So were titles after `draw shp` with a number that no
  shape has.
- Titles and descriptions of NetCDF-4 files that are of the type string had one letter,
  or none.
- With tabs between them, the number of levels and the rest of the line were taken for a
  part of a variable's name, and a descriptor with `dtype netcdf` did not open.
- `undo` brings back all labels of `set xlabs` and `set ylabs`. It was the first one
  only, and the next plot read memory beyond it.

<!-- end of the release page -->

### Everything added in 1.0.18

- **`help` with a name.** `help set gxout`, `help ave`, `help q dims`,
  `help draw title`, `help cbarn`, or just `help gxout`: what it does, how it is
  typed, an example, and the page that says more. `help commands`, `set`, `query`,
  `draw`, `functions`, `language` (that of scripts), and `scripts` list all of one
  kind. `help shaded` tells which setting a word belongs to; for a word that nothing
  is called by, `help pressure`, everything that mentions it is listed, and for a
  misspelled one the closest names. A script is told by what its own function `help`
  or `usage` prints, by the comments that it begins with, or by the usage it prints
  when an argument is missing, so this works for your own scripts as well. Tab
  completes the names. See [PROMPT.md](PROMPT.md#help).
- **Movies.** `animate 1 24 -mp4 clouds` makes `clouds.mp4` (H.264) of the frames,
  6 a second unless `-fps` or `-sec` say otherwise, for presentations and the web.
  `white` and `x1600 y1200` set the background and size of the pictures, also for
  `-png`. The movie is made by the `ffmpeg` of your computer. Where there is none,
  the frames stay in `clouds.frames`, with the command that makes the movie of them
  elsewhere. See [PICTURE_COMMANDS.md](PICTURE_COMMANDS.md#as-a-movie).
- **Animations as scripts.** `animate -gs movie` writes `movie.gs`, which opens the
  files and goes through the times in a `while` loop, with the picture in a function
  of its own. See
  [PICTURE_COMMANDS.md](PICTURE_COMMANDS.md#as-a-script-with-a-loop).
- **Names of any length.** The name of a variable in a file or after `define`, and that
  of a member of an ensemble, had 15 letters at most. `sdfopen` cut the names of a file
  there, without a word, so that only one of two long ones that begin alike could be
  had, and `define` refused longer names. A template with `%e` did not find the files
  of members with longer names. A name can begin with a digit if the file has such a
  variable (`2m_temperature`). Signs that mean something else in an expression become
  underscores, so that `T-surface` is `t_surface`; letters of other scripts are
  letters. Scripts that use the names with 15 letters work as before.
- **Times of NetCDF files.** Those written as dates, `yyyymmddhhmmss`, were refused: a
  success was taken for a failure. If the attribute `delta_t` is missing, the increment
  is the difference of the first two. Files with steps of less than a minute, such as
  those of large-eddy simulations, with units that are not known, or without units open
  with T counting the steps. Years in seconds or minutes are years.
- **Dimensions with other names.** `sdfopen` ended with "does not have any non-coordinate
  variables" unless the dimensions were called `lon`, `x`, and so on, or had a variable of
  the same name. Now the values are also those of a variable with another name, as in
  `lon(nlon)`, or of `lon(ny,nx)` on a grid that is not turned, so that WRF output on a
  Mercator grid has its map. Otherwise the dimensions count, as X, Y, Z, T, or E by their
  names, or else by their places: the last one is X. Levels are also known by a unit of
  pressure, or by one of length if the variable is called like a height, such as `zlev`.
  Months, days, and hours by the name of the dimension are steps of that length. Files that
  could be opened keep their axes. A descriptor for `xdfopen` can say which is which: with
  `xdef nx` the dimension, also without values, or with `xdef lon` the variable that has
  them, whatever its dimension is called. If there is nothing to plot, the message tells
  what the file has. Variables `lon`, `lat`, and `lev` that are not axes are called `lons`,
  `lats`, and `levs`.
- **Axes that count are no degrees.** Where X or Y count grid points, also with `bpopen`,
  the rows of an average were weighted as if their numbers were latitudes, and those from
  the 91st on were left out. Now there is no map, the labels are plain numbers, each grid
  box counts the same in averages and sums, and `hdivg`, `hcurl`, `gint`, and `grarea` are
  in units of grid boxes. A plot has the shape of the grid, or fills the page if that is
  long and narrow. The same goes for X and Y with values of the unit `1`, such as the
  pixels in files of TROPOMI. `sdfwrite` writes them as numbers and not as degrees, and
  there is an error instead of a GeoTIFF, a KML file, or a shapefile at a wrong place.
- **Groups of NetCDF-4 files.** If there are no variables outside of groups, `sdfopen` and
  `xdfopen` take those of the first group that has some. `sdfopen file.nc/PRODUCT` opens
  another. The output of VVMex in HDF5 files can be opened one by one like that.
- **Ensembles and templates of `xdfopen`.** With `options template`, an ensemble in the
  files had its first member only, and with `edef` and one name its first time only. The
  names in `edef` keep their capitals, which file names with `%e` need. If the first
  file is missing, the axes are taken from the next one that is there. If each member
  has files of its own, `edef %nodim% 3 names c00 p01 p02` and `%e` in the name of the
  files take them as one, and an `edef` with the size needs no variable for the members
  in the files. The records are read by the same functions as those of `open`, so that
  `ydef` knows `gaust62`, and a list of names can go on in the next line.
- **`reset settings`** gives the options and the dimensions their defaults, as `reset`
  does, but leaves the page as it is and double buffering on. In a script it is the
  first command of each frame. With `reset settings keep` what was set before comes
  back when the script ends.
- **`undo` takes an animation back as one step,** with the settings from before:
  one by `animate`, by a script with double buffering, or by `d` through a range of
  times, also one that Ctrl-C stopped.
- **`q commands` and `gxprint name.gs` keep what a picture calculated** and use it
  when they try which commands it needs. For a picture that takes 20 seconds the
  list is there in less than one; before, it gave up and said that there may be
  shorter ones. Clears that were undone are not listed. Ctrl-C ends them without a
  list. See [PICTURE_COMMANDS.md](PICTURE_COMMANDS.md#how-it-finds-out).
- **Progress with a percentage** for BP5 reads, expressions with several parts,
  `fndlvl`, `vint`, `tcorr`, `tregr`, `tmave`, `stnave`, `stnmin`, `stnmax`,
  `oacres`, drawing large grids, `gxprint`, and frames of an animation. See
  [PERFORMANCE.md](PERFORMANCE.md#how-long-it-will-take).
- **Ctrl-C during long reads of BP5 files,** such as a mean over many times, stops
  at the next part instead of after all of it. It also ends the pause between the
  frames of `animate -sec`.
- The hints after an error know the short commands `r` and `his`; `r 99` with fewer
  commands to repeat was followed by the usage of `clear`.
- **`set`:** all that an option is given is read first, and takes effect if it is right;
  after a `SET error` everything is as it was. `set line`, `set string`, `set strsiz`,
  `set annot`, `set map`, and `set shpopts` still take what stands in front of a wrong
  thickness or the like, and say what they took.
  Messages name the option. `set mpdset` and `set imprun` keep capital letters in the
  names of files.
- **`draw`:** the same; `draw line 1 1 5 5 x` drew the part in front of the mistake.
- **`open` compares the index of a GRIB1 file with the descriptor.** One that was made
  before the descriptor was changed gave other variables, such as pressure for
  temperature, from the second time on. Now `open` says to run `gribmap` again if the
  number of variables, levels, or times is another one. It can't tell that variables
  only changed places.
- **`gxprint` and `printim` with `x1600` or `y1200` alone** take the other size from the
  shape of the page. It was the usual one. A size of 0 or below, or with letters behind
  it, is told and left out.
- **Opening files:** 3,000 variables with ten attributes each take 0.3 instead of 4.5
  seconds, and opening the same file many times no longer takes 70 kB each time.
- **Messages** of any length come out whole; they were cut after 1,255 letters.
- `pdefwrite` closes its file and says why it could not write.

### Everything fixed in 1.0.18

- **Files of a template that differ,** with NetCDF and HDF5. `scale_factor`,
  `add_offset`, the missing value, and the place of a variable in the file were read
  from the first file that was opened, and used for all others. Reanalyses are packed
  with another scale in each file, so that 281 K in the second month could be drawn as
  271. In a calculation with several workers it depended on them which file came
  first. Each file is now read by its own. A variable that is missing in one file no
  longer counts as missing in the others.
- **Animations of several layers.** Each frame of `animate`, also with `-mp4`, went on
  with the settings that the frame before had ended with. A picture of wind at 1000 hPa
  with heights at 500 hPa had the wind at 500 hPa in all frames, and after
  `set xlab off` in front of the second `d` the axis had no labels. Now every frame is
  what the same commands draw by hand, whatever has been set after the picture, and
  the settings of yours are as before when it ends. `animate -gs ab`, a name of one or
  two letters, ended with an error.
- **A dimension fixed by its number in a NetCDF descriptor,** as in
  `w=>w1 40 t,1,z,y,x` for the second of several forecast steps. Since 1.0.14 the
  last dimension after such a number was not read, so that every X had the value of
  the first; 1.0.17 said that the variable has more dimensions than the descriptor
  and did not read it. HDF5 and BP5 were not affected, nor was `sdfopen`.
- **Dimensions that a variable does not have,** as when `rho=>rho 40 z,y,x` or
  `t,z,y,x` is written for a profile. NetCDF gave the first number of each row and
  others from anywhere in memory, HDF5 those of the wrong levels, and a compressed
  NetCDF-4 file ended 1.0.17. The dimensions that the file does not have are now
  left out, by the other variables and the lengths, and the variable is the same along
  them.
- **Templates of `xdfopen` with `365_day_calendar`.** Since 1.0.9 the days were counted
  in the standard calendar to find out which file has which of them. From March of a
  leap year on, each had the values of the day before, or none on the first of March.
  `open` was not affected, nor was `sdfopen`.
- **Levels in Pa with `sdfopen`,** in the original program too. A file with a single
  level, such as `plev = 50000`, had it at 500.99 hPa instead of 500, so that everything
  drawn from it was undefined; evenly spaced levels, such as 1000, 900, and 800 hPa, were
  at -8900, -18900, and -28900. Unevenly spaced ones were right.
- **Levels without units with `sdfopen`** were upside down at random, as was the vertical
  axis then. They now go up, and those that are pressures go down from the ground: by
  the name of the variable, such as `plev`, or because the file has 1000 first and 500
  after it. The attribute `positive` still decides where there is one.
- **Binary files.** `options sequential` with numbers of one or two bytes gave values from
  places beside, from the second time on. So did headers and trailers that are no
  multiple of four bytes with such numbers.
- **Averages.** With `-b`, the increment counted for nothing. An increment of 0 ended
  GrADS; the original program never comes back from it.
- **`lterp(...,aave)` and `lterp(...,amean)`** gave a box beside the source grid the
  value of its first column. It has no value now.
- **`amaxlocx`, `amaxlocy`, `aminlocx`, `aminlocy`, `amax`, `amin`, and `scorr`** take a
  field that lacks X or Y as `aave` does. `amaxlocy(ave(ts,x=1,x=36),g)` was 1.
- **The frame.** An edge that crosses a corner of the frame has both ends outside, and
  was left out, or colors went to the wrong place there. What lies on the frame, such as
  arrows at the lowest level, was missing on ARM processors.
- **Levels that `zdef` names for `xdfopen`,** as in `zdef plev`, were upside down if they
  are pressures, and stayed in Pa, in the original program too. They are as with
  `sdfopen` now: in hPa, and from the ground up.
- **The exact fwrite,** `set fwex`, leaves out the grid points around limits that lie in
  between. It is for `set x` and `set y`; after `set lon` or `set lat` it took the limits
  from before, and wrote what lay beside the grid in memory. `set fwrite -ex` did
  nothing, and is now the same as `set fwex`.
- **Positions.** After a plot with exchanged axes, `q w2gr` and `q xy2gr` gave wrong
  numbers. So did `q xy2gr` and `q gr2xy` for the axis of values of a line that was
  drawn on top of a map, and for stations there. After `undefine`, `close`, a new `define`, or undo, and always after a time
  series of a station, `q gr2w`, `q xy2gr`, and the like read memory that had been given
  back. `q xy2gr` left heights of -999 and below as they were.
- `q w2gr` after `tloop` or `eloop` returned the coordinate itself instead of the
  grid number.
- **`undo` with labels of your own.** `set xlabs Jan | Feb | Mar` came back as `Jan` only
  after `c` and `undo`, or after a script that sets others, and the next plot read memory
  beyond it for the rest.
- **`eloop(s2g1d(...))`** used the time axis of the first member after it was given back.
- **`options pascals`** (GRIB2, which the downloads do not have) with `zdef linear`
  changed memory that is not its own.
- **An attribute `missing_value` with several numbers** could end GrADS as soon as the
  variable was used, as there was room in memory for one of them only. The
  first two of them count now; the original program knew the first at best.
- **`lterp` and `stnave` with a mistake in an argument** behind another operand, such
  as `ts-lterp(tss,ps)`, ended GrADS, in the original program too. `coll2gr` with a
  number beyond 31 read past its list.
- **Descriptors.** `vars 0` and a negative number; a member of an ensemble that begins in
  front of the time axis; `toff` in front of `tdef`; a date without a month; a tab behind
  the size of an axis, or behind the name of a variable; the seconds of BUFR times; a
  directory with the name of the descriptor. A damaged index or station map is told
  instead of being read beyond its end.
- **NetCDF.** Files with more than 100 dimensions, or with names of dimensions longer than
  128 letters, ended GrADS. An attribute of the type string was cut to one letter in the
  title, and to nothing in the description of a variable. An axis whose values are all the
  same counts the grid points.
- **`query`.** A file number 0 or below was the first file. `q gxout` told numbers that
  `set gxout` does not take, which `hist.gs` and `v2s` tried to set back. `q attr` of a
  template of HDF5 files told the attributes of another file, and a missing one brought
  fifteen lines of messages for each time. Scripts get the answer of `q vars`.
  `q sdfwrite` told the chunk size of E for that of T.
- **Scripts.** One that runs itself, a list for `exec` that does, a function that calls
  itself without an end, and a script of `set imprun` that displays something ended GrADS.
  Now there is a limit, with a message.
- **Fonts.** Text in a font without a file, such as font 4, printed an error for each
  letter and drew nothing. It is drawn in font 0 now, and said once. Files of your own
  for fonts 6 to 9 (`font6.dat` to `font9.dat`) work. What followed such
  text in the same string was lost.
- **`draw shp`** with a number that no shape has left the page cut off at the frame, so
  that titles after it were missing. The outline of a polygon that its file leaves open
  went astray where the map shows it twice.
- **`set`.** `set time 00z02jan2000 nonsense` made T run backward, `set dfile 0` was
  accepted, `set ylpos` told a wrong offset, and `set rgb ... tile` passed on whatever was
  in memory. Numbers in dates that are too large ended GrADS.
- `set xyrev on` with `d coll2gr(1)` ended GrADS. `DISABLE FWRITE` in capital letters was
  an invalid keyword, and `outxwd` with a name over 255 letters wrote over memory.
- The source compiles without NetCDF, HDF5, and the other libraries, and with HDF4.

## opengrads-hpc 1.0.17

This release comes from a check of the whole source, of OpenGrADS as well as of
what was added here. Several functions gave wrong numbers without a message,
most of them in the original program too, so it is worth updating for that
alone. The GrADS baseline remains `2.2.1.oga.1`.

### New

- **[A documentation website](https://lance798.github.io/opengrads-hpc/)** with
  examples to paste, in English and Chinese.
- **`q commands`** lists the fewest commands that draw the picture on the
  screen, and `gxprint fig.gs` saves them as a script. See
  [PICTURE_COMMANDS.md](PICTURE_COMMANDS.md).
- **`animate`** draws the whole picture again, with all its variables, for
  every time.
- **Area means as a profile or a time series** with one `d`, for every kind of
  file: `d aave(ta,g)` where height or time varies, and `d th-aave(th,g)` for
  what is left without the mean of each level.
- **`last` in the arguments of functions,** as in `d ave(ts,t=1,t=last)`.
- **Clicks in the terminal display:** `q pos` and the zoom scripts work in
  tmux as in a window.
- **`sdfopen`** opens files without values for levels or times, such as WRF
  output, and says when times are uneven or a file is cut short.
- **Scripts** may have function calls within function calls, and names of
  compound variables may have 255 characters.

### Improved

- **Ctrl-C stops GrADS at once,** also while it draws, prints, reads a large
  file, or waits for input. See [TERMINAL.md](TERMINAL.md#ctrl-c).
- **Every `d` and `define` that takes over a second shows its progress.**
- **Faster:** profiles and height-time sections of horizontal means (10 to 100
  times), `oacres` (100 times and more with thousands of stations), compressed
  NetCDF-4 and HDF5 files, and `grfill` of large grids (twice).

### Corrected results

- `ave` and its relatives with the time increment `1dy` took every 19th hour of
  hourly data.
- `g` in `aave(x,g)`, `asum(x,g)`, and the like was only the part of a limited
  grid east of longitude 0. `asumg(x,g)` of the globe counted one or two columns
  twice.
- `amax` and `amin` with a box as `x=`, `y=` took one more row and column on
  each side.
- Ratios of small fields, such as cloud water, were missing: every divisor below
  1e-8 counted as zero.
- Variables without levels, as in `d theta/ts` in a height section, were mostly
  missing.
- 255 or 65535 in NetCDF-4 files whose missing values are unsigned was drawn as
  data, and a line of a descriptor over 511 characters, such as a long list of
  levels, was cut in the middle of a number.
- Also `sumg`, `hdivg`, `gr2stn -n`, `lterp`, and area means of a constant;
  `atan2`, `maskout`, and `oabin -f` of station data; station files with a
  report in several records; `math_acosh` and `math_format('%d')` in scripts.

### Fixed

- Crashes with `asum(x,g)` on model grids in metres, `repeat 12` with fewer
  commands to repeat, commands from a pipe that end without `quit`, `exec`,
  `vint` with a constant, long commands and titles, and files that are broken or
  incomplete.
- `ts(stid=...)`, bars of a vertical profile, logarithmic axes, `gxprint` after
  `swap` or an animation, `undo` after commands that draw nothing, and more.

### When you update

Scripts run as before. Numbers from the functions above change. A ratio such as
`qi/(qc+qi)` has a value where both are next to nothing, too; leave those points
out with `maskout(qi/(qc+qi),qc+qi-1e-8)`.

<!-- end of the release page -->

### Everything added in 1.0.17

- **[A documentation website](https://lance798.github.io/opengrads-hpc/),** in
  English and Traditional Chinese: first plots, plot types, wind vectors, colors,
  averages, liquid water path and other calculations, scripts, settings, and what
  is different from OpenGrADS. Its commands run with the sample files that it
  offers for download.
- **The commands behind a picture.** `q commands` lists the fewest commands
  that draw the picture on the screen: without what was cleared or undone, and
  without settings, files, and variables that make no difference to it.
  `gxprint fig.gs` writes them as a script. See
  [PICTURE_COMMANDS.md](PICTURE_COMMANDS.md).
- **Animations of a whole picture.** Draw it for one time, with as many
  variables as you like, and type `animate`, or `animate 1 24`: all of it is
  drawn for each time before the frame is shown, with the levels of the picture
  you drew. `set t 1 last` and then `d` does this for one variable only. See
  [PICTURE_COMMANDS.md](PICTURE_COMMANDS.md#animating-a-picture).
- **Area functions along height and time.** `aave`, `amean`, `asum`, `asumg`,
  `atot`, `amin`, `amax`, their `loc` functions, `scorr`, and `sregr` give one
  number for each level, time, or both when these vary: a profile, a time
  series, or a height-time section. `d` did this since 1.0.14 for some of them,
  by themselves and in NetCDF, HDF5, and BP5 files. Now it works for every kind
  of file and inside of other expressions, as in `sqrt(aave(w*w,g))`, and the
  result combines with a section: `d th-aave(th,g)` with longitude and height
  varying shows what is left without the mean of each level. `define` and
  `tloop` still do the same.
- **`last` and `nx`, `ny`, `nz`, `nt`, `ne` in functions,** as `set` has them
  since 1.0.16: `ave(ts,t=1,t=last)`, `ave(ts,t=last-11,t=last)`,
  `aave(ts,x=1,x=nx,y=1,y=ny/2)`, `ts(t=last)-ts(t=1)`. See
  [DIMENSIONS.md](DIMENSIONS.md#in-functions-and-after-a-variable).
- **`fndlvl` looks for a number,** as in `fndlvl(ta,273.15,lev=1000,lev=100)` for
  the height of the freezing level. It wanted a field, such as `ts*0+273.15`, and
  said "Incompatible grids". Points missing in that field are left out.
- **Clicks in the terminal display.** In tmux, a script waiting on `q pos`
  takes a click in the picture pane, and a drag inside a rubber band
  (`set rband`), so the zoom scripts (`zoom`, `zoomin`, `zoomout`) work in
  `-d Term` as with a window. The point is good to a character cell; Enter
  still answers as before. See [TERMINAL.md](TERMINAL.md#limits).
- **Uneven time axes are reported.** GrADS counts times from the first two of
  a file. `sdfopen` now says so when the file's own times do not follow that
  count, with the first time that is labelled wrongly. Months of different
  length and a few minutes of jitter are not reported.
- **More warnings when a file is opened:** a NetCDF-3 file that is cut short,
  as after a download that stopped, which reads as zeros beyond its end; and
  latitudes beyond 90 degrees, as in a descriptor in metres, where averages
  and sums over Y leave out all that is beyond. Remarks about a file now
  follow the usual lines, so that scripts which take the number of the file
  from the second line of the result keep working.
- **`sdfopen` opens files without values for levels or times.** Such a
  dimension counts from 1, as X and Y already did. WRF output opens this way
  for a quick look, without its variables on staggered points.
- **Function calls within function calls in scripts.** The inner one may have
  several arguments, as in `subwrd(sublin(result,2),8)`. This used to end with
  "Unmatched parens on function call".
- **`zinterp` and `pinterp` in scripts.** After `rc=gsfallow('on')` a script
  calls these functions, which interpolate to a height or a pressure, without a
  copy of them in its own text: `'d 'zinterp('ta','zg',3000)`.
- **Longer names in scripts.** A compound variable such as `temp.id` may have
  up to 255 characters once `id` is filled in. Names over 16 characters used
  to be cut off, so that `temp.202301010010` and `temp.202301010019` shared
  one value. In the text of the script, 16 characters remain the limit.

### Everything improved in 1.0.17

- **Ctrl-C stops GrADS at once, also while it draws.** Only calculations used
  to look for it. A picture was finished first, and so were `gxprint`, a large
  section of a file, and the numbers of `set gxout print`: for streamlines of a
  fine grid that took 20 seconds. A script that waited for input (`pull`), or in
  a window for a click (`q pos`), did not stop at all. `undo` takes a half-drawn
  picture back. No part of a file is left, an animation keeps its last complete
  frame, and instead of the errors that followed there is one line that says
  what was interrupted. See [TERMINAL.md](TERMINAL.md#ctrl-c).
- **The progress line shows for every `display` and `define` that takes more
  than a second.** Before, it needed a loop that reports: it did not show for a
  long cross-section, nor for many short averages in one expression, and came
  late when the first step took long. While data are read ahead it now counts
  them, instead of standing at 4% and then finishing. For a long section of a
  NetCDF or HDF5 file, such as a Hovmöller diagram of a year, it tells how much
  has been read. See [PERFORMANCE.md](PERFORMANCE.md#how-long-it-will-take).
- **Averages over the whole horizontal plane** read each level once.
  `ave(ave(th,x=1,x=nx),y=1,y=ny)` as a profile, over time, or as a
  height-time section went through all levels again for every row. For
  1024x1024x50 points a profile takes 0.6 seconds instead of 8 with BP5 in 16
  blocks, and less than one instead of over two minutes in a single block;
  for compressed NetCDF-4 with 256x256x48 points 0.1 seconds instead of 11.
  The results are the same to the last bit.
- **Compressed NetCDF-4 and HDF5 files** get a cache that suits the way each
  variable is stored. `CACHESIZE` and `set cachesf` did nothing for the first
  NetCDF file, and made the cache of later ones too small. See
  [PERFORMANCE.md](PERFORMANCE.md#chunk-cache-of-netcdf-4-and-hdf5-files).
- **`oacres` looks at the stations within reach of a grid point** instead of
  all of them, and uses the calculation threads. For 3000 stations on a
  0.25-degree global grid it takes 0.3 seconds instead of 46, with the same
  result.
- **Plots of large grids are drawn faster.** GrADS kept a list of every piece
  of memory for debugging, and searched it from the start each time. The list
  is now off unless `GA_MEMTRACK=1` is set. `grfill` of 3600x1801 boxes takes
  5 seconds instead of 11, with the same picture.

### Everything fixed in 1.0.17

These come from a check of the whole source, OpenGrADS as well as the parts
added here. Most of them are in the original program too.

Results that were wrong without a message:

- `1dy` as the time increment of `ave`, `mean`, `sum`, `min`, `max`, and
  `stnave` counted 1140 minutes instead of 1440. An average every day of
  hourly data took every 19th hour. `24hr` was right.
- `g` in the area functions, as in `aave(x,g)` and `asum(x,g)`, stood for
  longitude 0 to 360. On a grid of a limited area with negative longitudes
  that was the eastern part only: half of a model domain centred on 0, or of
  a globe from -180 to 180 with both ends. `g` is now every grid box of such
  a grid. The first column also counts in full where the grid starts at longitude
  0 and does not go around: a limited area, or longitudes written as a list
  (`XDEF 144 LEVELS ...`). On other grids nothing changes.
- `asumg(x,g)` of a global grid counted longitude 0 again as 360, and on a grid
  whose first point is half a step from 0 two columns: 0.6% too much with 360
  columns, 2.8% with 72. Now each grid point counts once. `amin(lat,g)` and
  `amaxlocx(x,g)` could name a latitude or a column beyond such a grid.
- `amin`, `amax`, and their `loc` functions included one more row and column
  on each side when the box was given as `x=`, `y=`.
- `sumg` with a missing second value, `hdivg` next to missing data, `s2g1d`,
  and `gr2stn(...,-n)` used the missing value as data or lost good points.
- Division treated every number below 1e-8 as zero, so ratios of small fields
  such as cloud water were missing. Now a divisor is zero when it is 0, or
  when it is below 1e-8 and more than 1e8 times smaller than the dividend,
  as the cosine of the latitude is at a pole. A number typed in the
  expression, as in `q/1e-9`, always counts as itself. A ratio such as
  `qi/(qc+qi)` therefore has a value where both fields are only noise, too;
  `maskout(qi/(qc+qi),qc+qi-1e-8)` leaves those points out, as before.
- `aave` and its relatives of a constant or of a field already averaged over
  X or Y used the wrong weights, or crashed.
- For station data, `atan2` could swap its arguments, `maskout` tested the
  data instead of a constant mask, and `oabin(...,-f)` averaged the first two
  reports.
- A station file with `options sequential` whose reports take more than one
  record after the header, such as one for each level: no level was found.
- `lterp(...,bessel)` left out the cubic term.
- A line of a descriptor was cut in two after 511 characters. With all levels
  of a `ZDEF ... LEVELS` on one long line, one level became two and those after
  it were wrong, without a message; a long title or comment was an error. Lines
  may have any length now, and may end as in Windows.
- In a NetCDF-4 file whose missing values are all unsigned or 64-bit whole
  numbers, they were not recognized: 255 or 65535 was drawn as data.
- A variable without levels, such as surface pressure, has its value at every
  level when height varies, also in an expression like `d theta/ts`. It was
  missing or not depending on the file format, the number of times, and the
  number of threads. A `define` always worked this way.
- An average over the time or height that is displayed, such as `ave(ts,t=1,t=12)`
  after `set t 1 12`, gave its one value for every time or level with NetCDF,
  HDF5, and BP5. It is a single value, as in the original and for binary files.
- `q time` gave `???` as the day of the week for years after 2020 and before
  1950.
- `q pos` without a mouse, as in batch mode, printed whatever was in memory.
- In a script: `math_acosh` returned another number, `math_format('%d',5)`
  returned 0, and a last line without a line end was not run. The bundled
  `mconv` and `sweat_index` therefore drew nothing. `math_format` cut off
  numbers after 23 characters, and `read()` and `pull` gave a long line in
  pieces.
- `set gxout model` with fewer than nine variables drew symbols from whatever
  was in memory, and for a station without a cloud cover that of the one before.
- After an animation of contours was interrupted, or came to a time that could
  not be read, all later contours were without labels.

Crashes, and commands that never came back:

- GrADS reading its commands from a pipe or a file kept running for ever when
  they ended without `quit` (new in 1.0.16). The commands after the answer to
  "Landscape mode?" or to `pull` in a script were lost.
- `repeat 12` and `history -30` with fewer commands in the history, and `history`
  with a file that cannot be written. They say so now.
- Station data with a longer report than there was when `stnmap` was run.
- `sdfopen` of a file with a variable or attribute name over 128 characters,
  `q attr` of a long list of whole numbers and of HDF5 files, and `bpopen` of
  a dataset with a text over 4095 characters.
- A command over 1023 characters typed or pasted at the prompt overwrote other
  data; the limit is now 8191, and a longer one is refused. With `-E`, the end
  of the input was not noticed on aarch64.
- `asum(x,g)` and the other area functions with `g`, for a grid in steps of
  metres: with a point every 35 m the globe has 6x10^11 points. A request of
  that size in any other form, as `set lon 0 360` for such a file, now ends
  with a message instead of the program.
- `exec` of a file whose last line has no line end, with a line over 299
  characters, or with long arguments. It also finds files whose name has more
  than 49 characters now, and takes `~` for the home directory.
- Titles and labels over 250 characters, function arguments over 1000
  characters, `vint` with a constant surface pressure or a top within the
  lowest layer, grid functions while the default file holds station data,
  `define` with `set looping on`, `set gxout imap` without a window, `set gxout
  model` with more than ten variables, and a shapefile of contours or shading
  when the field has one value everywhere.
- Descriptors with a Gaussian `YDEF` that starts at row 0 or below, and
  `define` with any Gaussian `YDEF`, which read past the table of latitudes.
- Descriptors with `XVAR` before `DTYPE bufr`, with a `DTYPE` that names no
  type, with a blank inside a `VECTORPAIRS` pair, as in `u, v`, or with a name
  over 256 characters before `=>`.
- `set sdfattr` with a value over 511 characters, `set mpdset` with eight map
  sets, and `set xaxis` that asks for more labels than `set xlabs` gives.
- `set xlab`, `ylab`, `clab`, and `prnopts` with a format that is not one for a
  number, such as `%s`, which they now refuse; `%d` gives whole numbers.
  Labels of `set xlabs` and `ylabs` may contain a percent sign.
- Scripts that are empty or hold only comments, and `pull`, `if`, and `while`
  without their argument.
- A script waiting for a click in the terminal display when its picture pane
  was closed.
- A BP5 dataset without any step yet. One whose data files hold less than its
  index promises, such as a copy of a run that has not ended, made GrADS wait
  for good. It now says how many steps are complete, and reads those.
- A descriptor that lists fewer dimensions than the NetCDF-4 file has for a
  variable. The error names both numbers now.

Functions and commands that did not do what they say:

- `ts(lon=...)`, `ts(lat=...)`, and `ts(lev=...)` take a coordinate as `q dims`
  prints it. With six digits it missed the grid point of a fine grid by a
  trace, and was refused.
- `ts(stid=...)` and `ts(r=...)` of station data, the documented way to draw
  the time series of a station, always failed.
- Height-time plots of `min`, `max`, or `sum` over X or Y of an expression
  failed for HDF5 and BP5 with fewer than 32 times or one thread.
- `set gxout bar` draws vertical profiles; the axis of `set gxout errbar` has
  room for both ends of the bars; `set csmooth linear` reaches the last row and
  column, which had gaps; `set gxout scatter` leaves out the
  points beyond `set vrange`; `gxprint -e` accepts a border below one inch;
  `oacres` accepts its 30 radii; `q gxout` reports the general type.
- A field that has one value everywhere is drawn from 5 below it to 5 above,
  as in the original, also when the value is over 500; since 1.0.10 the range
  was 1% of the value. `set gxout stat` prints a missing value at a single
  point as missing instead of what was in memory.
- `set log1d` labels its axes at the powers of ten, and between them when there
  are few. The labels were at even steps, so that all of them crowded into the
  last power of ten. The range is found from the values when `set vrange` does
  not give it, also when some are 0 or negative, which have no place on such an
  axis: a line to them drew across the page, or the axis was not logarithmic.
- `gxprint` and `printim` right after `swap`, or after an animation, wrote an
  empty page. They print the picture on the screen now.
- `undo` counted `set rgb` and a `display` that gives numbers (`gxout stat`) as
  steps, so that it seemed to do nothing. As documented, only what shows counts.
- A `display` that fails no longer leaves its automatic color and mark to the
  next one, and `q gxconfig` still names the plug-ins after a `reset`.
- After `clear canvas` (`cc`, `x`) or `clear norset`, a line plot had its Y axis
  too far to the left if the plot before it had two.
- Long messages in color were cut off after about 245 characters, and paths
  after 255 or 511. Paths may have 4095 characters now, in commands as well as
  after `DSET`, and with averages that several processes share. `gxprint -b` and
  `-f` left the image out, without a word, when 255 characters or more followed.
  `pdefwrite` keeps capital letters in the name of its file.
- In scripts, a tab counts as a blank, `run plot` finds `plot.gs` next to a
  folder named `plot`, a stray `break` is ignored as its message says, and
  `read()` and `write()` return nothing after the status and the record.
- Two sessions that run at the same time both keep their command history.
- The hints after an error reach programs that send GrADS its commands (`-u`)
  without suggesting the name that was typed, and the examples for `tcorr`,
  `tregr`, and `fndlvl` work as they stand.
- `opengrads` starts through a link to it, as in `~/bin`.
- The bundled scripts are found when the install folder has a blank in its
  name. In `GASCRP`, a backslash before a blank, comma, semicolon, or colon
  makes it part of a name.
- The Windows launcher keeps the user's `GASCRP` and includes `gscript`.
- The launcher of the source tree no longer runs a program it finds under
  `/tmp` when there is no build.

## opengrads-hpc 1.0.16

This release finds earlier commands by their first letters, completes more with
Tab, and takes `last` and `nx` when you set dimensions. PDF, SVG, and other vector
files are smaller. The GrADS baseline remains `2.2.1.oga.1`.

### New

- **Up and Down find earlier commands by their first letters:** type `set`, then
  press Up. See [PROMPT.md](PROMPT.md).
- **Tab** shows all commands, scripts, files, variables, and functions that fit,
  in colored groups.
- **`set z 1 last`,** also with `nx`, `ny`, `nz`, `nt`, and expressions such as
  `nx/2+1`. See [DIMENSIONS.md](DIMENSIONS.md).
- **`set loopincr 3`** draws every third time of an animation.
- **`q performance`** tells how long the last `d` or `define` took, and how it
  read the data. See [QUERY_PERFORMANCE.md](QUERY_PERFORMANCE.md).
- **`gxprint plot.svg transparent`** leaves out the background. See
  [VECTOR_OUTPUT.md](VECTOR_OUTPUT.md).

### Improved

- The commands of earlier sessions are kept, and GrADS starts with color.
  `OPENGRADS_HISTORY=0` and `OPENGRADS_COLOR=0` turn these off.
- PDF, SVG, PS, and EPS files of filled grids, shaded contours, and text have
  fewer objects, so they are smaller and easier to edit.

### Fixed

- PDF, PS, and EPS files have the orientation of the page, and their background
  covers all of it.
- `vvmtopo` leaves the dimensions as they were.
- `color` says when a palette does not exist, before it changes any settings.

<!-- end of the release page -->

### Added in 1.0.16

- **Prefix history search.** Up/Down recall commands matching the text from
  the line start to the cursor, retaining the prefix across repeated arrows
  and restoring the original draft at the newer end. Empty input keeps
  ordinary recall. Ctrl-C clears input and search state, and `.inputrc`
  arrow bindings keep priority. System inputrc defaults no longer restore
  ordinary arrows over the application default. See [PROMPT.md](PROMPT.md).

- **Dimension endpoints and animation steps.** Indexed SET dimensions accept
  the corresponding `nx/ny/nz/nt/ne`, `last`, and checked arithmetic expressions
  with decimal coefficients, rounded once to the nearest integer grid index.
  `set lon/lat/lev` accept `first` and `last` in file grid order. The expression
  and script function `dimsize(axis <,file#>)` returns full descriptor sizes.
  `set loopincr N` samples built-in animation every N grid steps; `c` resets
  it to 1, while `cc` and `swap` retain it. See [DIMENSIONS.md](DIMENSIONS.md).

- **Last-command diagnostics.** `q performance` reports the last DISPLAY or
  DEFINE's wall/evaluation/output time, observed input backends and read paths,
  actual time-worker dispatch and pool reuse, and labeled worker-workspace
  estimates and parent lifetime RSS. Recording adds no ordinary output and
  leaves progress/graphics behavior unchanged. See [QUERY_PERFORMANCE.md](QUERY_PERFORMANCE.md).

- **Context-aware completion.** The first Tab offers all matching commands,
  scripts, directories, files, variables and functions in colored groups.
  Completion supports scripts along `GASCRP`, shell commands and paths,
  nested directories and explicit paths, and caches directory listings.
  Custom Tab bindings remain supported. See [PROMPT.md](PROMPT.md).

- **Background-only transparency.** `gxprint plot.svg transparent` omits the
  page background while retaining black/white data and text. It also works
  with PDF, PS, EPS and Cairo PNG. The existing `-t color#` continues to make
  that color transparent wherever it is drawn. See [VECTOR_OUTPUT.md](VECTOR_OUTPUT.md).

### Improved in 1.0.16

- Interactive terminal sessions load and save history automatically, including
  on Ctrl-D, and start with color enabled. `OPENGRADS_HISTORY=0` and
  `OPENGRADS_COLOR=0` opt out; explicit history paths retain priority.
- GitHub release descriptions contain only the matching version's notes.
  The complete changelog remains in this repository.
- Release regressions use a four-core budget, and terminal checks wait for
  prompt output rather than depending on short fixed startup delays.
- macOS packaging reports signing and smoke-test progress, limits their run
  time, and retains logs and timeout stack samples as CI failure artifacts.
  Terminal smoke tests use nonblocking position queries.
- Vector `grfill` combines adjacent same-color cells and groups disconnected
  regions into compound paths. `shaded`/`shade2` and `shade2b` group regions
  and unite shared interior boundaries into outer/hole rings, removing only
  exactly collinear vertices while preserving contour shape. PDF/SVG also compact
  positive partial-alpha fills within each display pass. Unsupported states
  retain their original rendering; PNG and screen plotting are unchanged.
- Each complete coordinate gridline uses one stroked vector path, preserving
  its dashed segments, projected curve vertices and clipped gaps. Different
  gridlines remain separate, including when their colors are partially transparent.
- Hershey vector text uses one path per visible character, with disconnected
  strokes as subpaths. Partially transparent crossing strokes within a
  character share one opacity. Native Cairo fonts retain their representation.

### Fixed in 1.0.16

- `vvmtopo` restores the caller's X/Y/Z/T/E selection after creating terrain
  fields, including when explicit grid dimensions were supplied.
- Ctrl-C clears both visible input and saved history-search state. It does
  not restore cancelled drafts or consume the next key.
- Source and out-of-tree build launchers support color-disabled startup with
  macOS system Bash 3.2, including the headless release regressions.
- Editing a recalled prefix and searching again preserves earlier history
  entries with Readline 8.3, including Homebrew builds on macOS. Prefix recall
  reads matching entries independently of Readline's editable history cursor.
- PDF, PS and EPS follow the canvas orientation. Page margins scale both axes
  uniformly and center the figure; PS/EPS bounds include transparent margins.
- Export backgrounds cover the full page, including margins. Explicit white
  or black overrides custom backgrounds, and failed exports restore temporary
  transparency and drawing state. Interactive output supports separate
  display and printing contexts.
- `color.gs` reports invalid palettes, including `-kind shaded`, before
  changing plot settings. Use a gradient such as `-kind black->white` with
  `-alpha 125` for partially transparent shading.

Linux x86_64, Linux aarch64 and macOS arm64 remain supported. Existing
numeric coordinate selections and data calculations keep their behavior;
animation steps affect the built-in display loop only.

## opengrads-hpc 1.0.15

This release extends the time workers to BP5 files and to expressions over several
files, makes averages over space faster, and adds `roll()` and `vvmtopo`. The
GrADS baseline remains `2.2.1.oga.1`.

### New

- **Time workers for more expressions:** BP5 files, operands from several files as
  in `zint(qv.3*rhobar.4)`, and 47 of the 67 built-in functions. See
  [TIME_WORKERS.md](TIME_WORKERS.md).
- **`roll(expr,shift,x|y)`** shifts a field in X or Y and wraps it around at the
  ends. See [ROLL.md](ROLL.md).
- **`vvmtopo topo`** makes the terrain fields `topou`, `topov`, and `topow` for
  VVM. See [VVMTOPO.md](VVMTOPO.md).
- **`x`** at the prompt clears the canvas as `cc` does. A script called `x.gs`
  needs `run x.gs` now. See [CLEAR_CANVAS.md](CLEAR_CANVAS.md).

### Improved

- **Averages, sums, and extremes over X, Y, and Z** read BP5 and HDF5 files in
  larger pieces. See [SPATIAL_REDUCTIONS.md](SPATIAL_REDUCTIONS.md).

### Fixed

- `if()` with a number or a profile as its condition, where the result has more
  dimensions.
- A `define` with several files that fails or is stopped leaves the variable as it
  was.

<!-- end of the release page -->

### Added in 1.0.15

- **Broader time-worker support.** The shared expression allowlist now covers
  47 of 67 built-ins, including IF, spatial neighbors, extrema and their
  locations, pressure integrals, indexed vertical slices and ROLL. Eligible
  BP5 expressions can use the same isolated pool as NetCDF/HDF5 expressions.
  Native file-qualified operands such as `zint(qv.3*rhobar.4)` retain each
  descriptor's coordinates, clock, ensemble and open method. Bounded static
  DEFINE inputs remain supported. See [TIME_WORKERS.md](TIME_WORKERS.md).
- **Circular X/Y shifts.** `roll(expr, integer_shift, x|y)` wraps values and
  missing masks within the evaluated grid without changing coordinates or
  performing interpolation. Positive shifts move values toward larger
  indices; arbitrarily large signed decimal shifts are reduced modulo the
  axis length. ROLL supports eligible time workers and OpenMP row copies.
  See [ROLL.md](ROLL.md).
- **Bundled `vvmtopo`.** `vvmtopo topo` creates VVM terrain obstruction fields
  `topou`, `topov` and `topow` through whole-grid operations, replacing per-cell
  script loops. X/Y boundaries are periodic by default; `vvmtopo topo 0 0`
  uses closed boundaries. The launcher and release archives include the
  script library. It selects the full native X/Y domain at Z=1, T=1 and
  leaves that environment active. See [VVMTOPO.md](VVMTOPO.md).
- **`x` as a Clear Canvas alias.** Enter `x` at `ga->` and press Enter to
  reuse `cc` / `clear canvas`, including remembered plot settings and undo.
  `set x`, `d x` and definitions named `x` retain their existing meanings.
  Bare `x` now takes precedence over an implicit `x.gs` script; use
  `run x.gs` explicitly. Registered user-defined commands retain priority.
  See [CLEAR_CANVAS.md](CLEAR_CANVAS.md).

### Improved in 1.0.15

- **Fixed-time X/Y/Z reductions.** A shared planner batches eligible expression
  sections and bounded XYZ reads through the existing evaluator and numerical
  kernels. It covers 19 outer reductions with 18 pointwise built-ins inside
  their expressions, including DEFINE across Z and displayed XZ/YZ sections.
  Fractional weights, missing masks and first-hit extrema rules are preserved.
  Axis folds retain their addition order; area kernels retain existing OpenMP
  rounding behavior. See [SPATIAL_REDUCTIONS.md](SPATIAL_REDUCTIONS.md).
- The XYZ producer defaults to eligible BP5/HDF5 inputs and budgets 128 MiB
  for prefetched values, masks and expression slabs; reader buffers,
  evaluator temporaries and final results are additional. Small full-plane
  Z/area reductions and NetCDF XYZ requests retain their preceding reader
  paths because staging did not improve the tested cases. Eligible X/Y
  expression sections can still batch. `GA_SPATIAL_BATCH=off` disables the
  new planner for comparison.

### Fixed in 1.0.15

- IF gives scalar and profile conditions independent storage, preventing
  aliasing when the result expands across other axes.
- Parent-side fallback retains original file ordinals; worker-local `.N`
  remapping is applied only after dispatch succeeds. Cross-file failures,
  cancellation and recovery preserve an existing DEFINE.

### Scope and verification

The default remains four calculation threads. Time workers keep their
existing shape, work, time-count and memory eligibility checks; adding a
function to the allowlist does not make every expression eligible. Each BP5
worker uses one ADIOS2 data reader thread and one metadata reader thread;
parent-process ADIOS2 defaults and unqualified bare-field batching are unchanged.
Fixed-time reductions use OpenMP and batched reads, without spatial worker
processes. Neighbor-dependent expressions, nested reductions, unsupported
modifiers and unsafe batch shapes retain their established evaluator.

Validation on the development Linux host used 1/4/8 cores, with no test using
more than 16. The spatial five-format matrix checked 2,176,263 positions with
finite maximum difference zero, plus masks and nonfinite values. Three supplied
BP5/HDF5/NetCDF datasets checked 14,476,299 complete float32 spatial outputs
bitwise against the preceding executable. A separate nonlinear T=17 check
compared 4,613,465 printed double positions with agreeing masks and maximum
absolute difference 2.7755575615628914e-17. Supplementary X averages matched
another 1,271,808 exported float32 positions bitwise.

Twenty existing numerical and worker regression suites passed during spatial
integration, alongside ASan/UBSan and optional-feature compilation checks.
ROLL has an independent NumPy oracle and multi-format worker checks; canvas
alias checks cover images, names, undo, prompts and scripts. Version metadata
checks cover source and Linux/macOS archive launchers. These development
checks do not replace release-archive validation on the target platforms.
Workload-specific measurements, reference commits and numerical limits are
recorded in [PERFORMANCE.md](PERFORMANCE.md); more cores do not always reduce
runtime.

## opengrads-hpc 1.0.14

This release makes large averages and sums faster, and calculates expressions of
NetCDF and HDF5 files for several times in parallel. The GrADS baseline remains
`2.2.1.oga.1`.

### New

- **Time workers** calculate a `define` or a profile over time in several
  processes, as many as `set threads` allows. Averages, sums, and extremes over
  time use them, too. See [TIME_WORKERS.md](TIME_WORKERS.md).
- **`opengrads --version`** prints the version, which GrADS also shows when it
  starts.

### Improved

- **Large averages and sums** of BP5, HDF5, NetCDF, and binary files read and
  decompress less.
- **`zint`** of HDF5 files reads the density as a profile, and decompresses with
  several threads where HDF5 is 2.0 or later.

### Fixed

- Surface fields and profiles from NetCDF and HDF5 files in expressions with 3-D
  fields, and packed values.
- Averages over space that are drawn over time.
- In tmux, the pane for pictures opens beside GrADS even if another window is on
  the screen.

<!-- end of the release page -->

### Added in 1.0.14

- **Distribution version at startup and `opengrads --version`.** The launchers
  read the source or archive version metadata automatically, including after
  an update. The CLI reports the distribution and GrADS baseline without
  requiring a completed build or loading runtime libraries.
- **Whole-expression NetCDF/HDF5 time workers.** Supported native fields, arithmetic,
  powers, trigonometric functions, masks, `esat` and `qvsat` can be evaluated
  at different output times in persistent worker processes. Each worker uses
  one calculation thread; the main process owns DEFINE results, progress,
  cancellation and graphics. Eligible direct T/Z-T profile DISPLAY also
  uses this pool, including outer AAVE, AMEAN and ASUM. XY animations retain
  their existing path. See [TIME_WORKERS.md](TIME_WORKERS.md).
- **Input-time expression workers for SUM and other reductions.** NetCDF/HDF5
  `sum(expr,t=...,t=...)` can dispatch complete input expressions even when
  the output has only one time. The shared producer also serves AVE, MEAN,
  SUMG, MIN, MAX, MINLOC and MAXLOC. Initialization, chronological
  accumulation, fractional weights, masks and location tie rules retain
  their existing behavior; DEFINE and direct DISPLAY are supported.
- **Bounded CPU and memory scheduling.** `set threads N` supplies the total
  calculation CPU budget. Time workers are capped at 128 and further bounded
  by input count, batch size and available-memory estimates. Unsupported
  requests retain their earlier evaluator. Failed or cancelled workers
  discard incomplete results and preserve an existing DEFINE.
- **Static DEFINE inputs in time workers.** Stored scalars, Z profiles,
  XY maps and XYZ cubes with a single T/E position can accompany supported
  native inputs. Each command sends fresh saved values, masks and coordinates;
  later edits are visible even when worker PIDs are reused. Combined payloads
  are limited to 128 MiB and 32 definitions; unsupported or oversized inputs
  retain ordinary evaluation.

### Improved in 1.0.14

- **Fewer repeated reads and decompressions.** Spatial slabs, defined-array
  views, shared coordinate weights, bounded time batches and contiguous
  binary boundary reads improve eligible reductions across BP5, HDF5,
  NetCDF and binary data. A strict same-field threshold MASKOUT can reuse
  its input instead of reading it twice.
- **Native HDF5 ZINT.** Vertical density factors can be read as a profile.
  With HDF5 2.0 or later, supported native float/double chunk layouts and
  shuffle/deflate/Fletcher32 filters can use bounded OpenMP decompression
  within a single time. Checksums remain verified; other library versions,
  filters and layouts retain the native reader.

### Fixed in 1.0.14

- Packaged Linux time workers reuse the bundled loader and its library path
  when the host glibc is too old. They no longer mistake the loader for the
  GrADS executable when restarting workers. Native and packaged loader paths
  have dedicated numerical, graphics, cancellation and recovery regressions.
- Linux release builds preserve the additional HDF5 linker search path on
  Debian/Ubuntu instead of overwriting it with the private dependency prefix.
- HDF5 bulk reads preserve native-rank memory selections, surface/profile
  broadcasts, packed values and scalar or single-element numeric attributes.
- Spatial reductions with a remaining T/E result axis no longer call a
  spatial-only coordinate converter.
- Linux worker memory estimates include reclaimable file cache through
  `MemAvailable`, while retaining conservative concurrency and batch limits.
- Native NetCDF surface/profile reads broadcast from their actual axes,
  preserving missing masks and unpacking. Workers retain the original
  OPEN/SDFOPEN/XDFOPEN method, including time templates.
- Linux packaging preserves the LOAD-segment alignment required by RHEL
  libraries when patching runtime search paths, checks loader-inspection
  failures, and preserves the dependency search path needed by packaged
  loader regressions.
- The terminal display creates its picture pane beside its originating GrADS
  pane even if another tmux window is active. Terminal regressions use an
  explicit simulated image protocol and short private socket paths.

### Scope and verification

Whole-expression time workers currently require native fields of the default
NetCDF/HDF5 descriptor and supported syntax. Classic and compressed NetCDF-4
share the HDF5 worker contract; BP5 retains its existing OpenMP and batch-reader
acceleration. Static DEFINE inputs are supported within the bounds above.
Time/ensemble-varying definitions, file/dimension qualifiers, plug-ins and
unsupported dimension combinations retain their earlier paths.
More workers do not guarantee lower latency, and DEFINE still allocates its
complete output separately from worker memory estimates.

Sixteen regression suites and ASan/UBSan checks passed on the development
Linux host, including masks, broadcasts, cyclic boundaries, packed/template
inputs, progress, cancellation, worker failure/recovery and graphics. The
production SUM sweep matched 7,407,008 output positions exactly against the
preceding one-CPU evaluator. Performance measurements and their warm-cache,
workload and hardware limits are recorded in [PERFORMANCE.md](PERFORMANCE.md);
they are not universal speedups or a direct benchmark against 1.0.13.

## opengrads-hpc 1.0.13

This release adds functions for integrals over height, levels that follow the
terrain, and saturation, 76 scripts, and BP5 files compressed with Blosc.

### New

- **`zint(qc*rho)`** integrates over height in metres, for example for the liquid
  water path. See [ZINT.md](ZINT.md).
- **`zslice(th,topo)`** takes the level that `topo` gives for each grid point,
  such as the first one above the terrain. See [ZSLICE.md](ZSLICE.md).
- **`esat` and `qvsat`** give the saturation vapor pressure and mixing ratio. See
  [SATURATION.md](SATURATION.md).
- **`cc`** clears the picture, but keeps levels, colors, and other plot settings
  for the next one. See [CLEAR_CANVAS.md](CLEAR_CANVAS.md).
- **76 scripts from gscript** by Chihiro Kodama, such as `color` for levels and
  colors in one command, and `xcbar` for color bars. See [the notes on
  them](../lib/scripts/gscript/README.md).
- **BP5 files compressed with Blosc** open on Linux and macOS. See
  [BP5.md](BP5.md).
- **Underscores in the names of defined variables,** as in `define qs_sat=...`.

### Fixed

- With several directories in `GASCRP`, separated by colons, GrADS searched only
  the first.
- macOS: your own scripts in `GASCRP` come before bundled ones with the same name,
  as on Linux.

<!-- end of the release page -->

### Added in 1.0.13

- **Blosc-compressed BP5 on Linux and macOS.** Both release archives build
  ADIOS2 with Blosc2 enabled and bundle its runtime. They read BP5 data
  compressed with BloscLZ, LZ4, LZ4HC, zlib, and Zstd without requiring the
  writer's Blosc2 installation. See [BP5.md](BP5.md).
- **Scripts from gscript.** 76 scripts and script functions from Chihiro
  Kodama's gscript (GPLv3) ship in `lib/scripts/gscript`, which the
  launchers put on `GASCRP` after `lib/scripts`: `color` sets shading
  levels and colours in one command (`color 220 280 -kind bluered
  -xcbar`), `xcbar` draws a colour bar anywhere, with `hatch`, `drawpoly`,
  `draws`, `dshade`, `tbox` and more, and functions such as `strrep()`,
  `chcase()`, `printf()` and `cmonth()` for scripts with
  `gsfallow('on')`. Four gscript files share names with bGASL scripts
  already here and seven depend on one of them, so those eleven are left
  out; `lib/scripts/gscript/README.md` lists them.

- **Underscores in defined variable names.** Both `define qs_sat=...` and
  `qs_sat=...` accept letters, digits, and underscores after the initial letter,
  matching expression parsing and existing file variables. Querying, replacing,
  and undefining these variables use the full name.

- **P3 saturation diagnostics (`esat`, `qvsat`).** Compute saturation vapor
  pressure in Pa and mixing ratio in kg/kg from temperature in K and pressure
  in Pa. Phase defaults to `auto`: ice below 273.15 K and liquid at or above
  it, following P3. Explicit numeric modes, logical expressions, and compatible
  phase grids are also supported. Scalar and shared-axis expansion follow
  GrADS grid rules. The original P3 low-temperature branches and pressure floor
  are retained. Direct display and define work, with OpenMP acceleration. Help
  describes the input and output units; the former `es` and `qvs` names are
  now `esat` and `qvsat`. See [SATURATION.md](SATURATION.md).

- **Height-coordinate column integrals (`zint`).** Integrate expressions with
  inferred layer thickness, scalar or 2-D bounds, default 0 m bottom/full-column
  top, and missing-value skipping. Direct display and define work. BP5 writer
  blocks and HDF5 compression chunks are reduced directly, including field
  times vertical-profile products. HDF5 profiles now broadcast correctly
  across horizontal rows in ordinary expressions too. See [ZINT.md](ZINT.md).

- **Terrain-indexed vertical slices (`zslice`).** `d zslice(u,topo)` selects
  one Z index at each horizontal grid point; `define` works too.
  `zslice(lev,topo)` returns the height of the selected atmospheric cell.
  BP5 gathers by writer block to avoid repeated decompression; HDF5 groups
  sparse reads by compression chunk. NetCDF and ordinary binary fields read
  contiguous indexed row segments. Time-file templates are supported. See
  [ZSLICE.md](ZSLICE.md).

- **Clear Canvas (`clear canvas` / `cc`).** Clear the whole picture, including
  annotations and color bars, while retaining plot settings. Explicit contour
  levels, colors, intervals, line styles, vector scales, and fills used by the
  last display can be reused on the next one. Automatic levels and colors
  remain automatic; later `set` commands take precedence. Existing `c` and
  `clear norset` keep their behavior. `cc` participates in undo and command
  completion. See [CLEAR_CANVAS.md](CLEAR_CANVAS.md).

### Fixed in 1.0.13

- **`GASCRP` with directories separated by colons.** GrADS split the list
  at colons, semicolons and commas as well as spaces, but went on to the
  next directory only after a space, so with `dir1:dir2` it searched
  `dir1` alone, for scripts and for `.gsf` functions. The macOS archive's
  launcher writes `GASCRP` with colons, so a `GASCRP` of the user's own,
  which it puts after `lib/scripts`, was not searched there. All four
  separators now work.
- **Your own scripts come first on macOS.** The macOS archive's launcher put
  the bundled `lib/scripts` before the user's `GASCRP`, so a script of the
  user's own with the same name as a bundled one (`color.gs`, `plot.gs`)
  never ran. The user's directories now come first there too, as they
  already did on Linux: the current directory, then the user's `GASCRP`,
  then `lib/scripts` and `lib/scripts/gscript`.

## opengrads-hpc 1.0.12

This release helps more at the prompt, and repairs pictures in kitty and Konsole.

### New

- **Help after an error:** a command that fails is followed by how to use it, with
  an example. A name that is not known gets the nearest ones, as in "Did you mean:
  ts?" See [PROMPT.md](PROMPT.md).
- **Tab completes more:** the options of `set` and `q` with their values,
  variables, functions, scripts, and file names.
- **`~` in file names,** as in `open ~/data/model.ctl`.

### Fixed

- kitty in tmux: pictures went black and flickered during an animation.
- Konsole in tmux: the picture disappeared bit by bit while a script printed text.
- A function without anything in its parentheses, such as `d coll2gr()`, could
  crash GrADS.

<!-- end of the release page -->

### Added in 1.0.12

- **Usage after an error.** A command typed at the prompt that fails is
  followed by how it is used: a line of syntax and an example, for
  functions (`d mean(ts)` gives `mean(expr, dim1, dim2 <,tinc> <,-b>)` and
  `mean(ts, t=1, t=12)`), set and query options (`set gxout` lists the
  kinds), `draw`, and the commands. A name that is not known gets the
  nearest that are: `d tss` asks "Did you mean: ts?", `set gxot` suggests
  `gxout`. Commands run by scripts print what they did, so scripts that
  read `result` see no change. See [PROMPT.md](PROMPT.md).
- **Tab completes more.** After `set` the options, and after an option its
  keywords (`on`/`off`, the kinds of `gxout`, the `mpdset` resolutions,
  the `sdfwrite` flags); the query options; in `d` and `define` the
  variables, defined variables and functions, and the dimensions inside a
  function's parentheses; scripts along `GASCRP` after `run`; open file
  numbers, defined variables, and file names where they go. Before, Tab
  knew only the commands and a few options, and offered the current
  directory's files after `d`.
- **`~` in file names.** `open ~/data/model.ctl`, `printim ~/plot.png`,
  `run ~/gs/plot.gs` and the like read `~` as the home directory, as a
  shell does, as do a script's `read` and `write` and a descriptor's
  `DSET`, `INDEX` and `PDEF` files.

### Fixed in 1.0.12

- **kitty in tmux: the picture went black during an animation, then
  flickered.** Each picture took the same image id, and the one shown was
  deleted before the next was sent; kitty also drops an image's placements
  as soon as another with its id starts to come in. So the pane stayed
  blank while each picture was on its way, which during an animation over
  ssh was nearly all the time, and flickered once frames came more slowly.
  The pane's pictures now take two ids in turn: the one shown stays until
  the next has all come in, and its placeholders then take over.
- **Konsole in tmux: the picture was wiped a band at a time.** Konsole
  drops a sixel picture at any erase in the rows it covers, even one in
  the pane beside it, and tmux makes such erases for the GrADS pane as it
  scrolls, so while a loop printed its output the picture in the pane
  beside lost one band after another. Konsole now gets kitty pictures,
  which it keeps, placed straight at the pane (it has no placeholders);
  GrADS takes the picture away while the pane is not on the screen and
  draws it again when it comes back, and the pane's viewer takes it away
  should GrADS end without doing so. With tmux before 3.4, which cannot
  pass that on from a hidden pane, Konsole gets sixel as before.
- **A function called with empty parentheses could crash GrADS.**
  `d coll2gr()` and others read their first argument without checking
  that there was one, and got whatever the previous call had left; after
  some commands that was enough to end GrADS with a segmentation fault.
  They now get an empty argument and report the error.

## opengrads-hpc 1.0.11

With this release opengrads-hpc can update itself. It also repairs pictures in
Windows Terminal.

### New

- **`./opengrads --update`** installs the newest release in place of this one, and
  a line at the start says when there is one. Nothing is installed unless you ask.
  `OPENGRADS_UPDATE_CHECK=0` turns the daily check off. See
  [RELEASES.md](RELEASES.md#updating).

Versions up to 1.0.10 do not have this command: update them once by hand.

### Fixed

- Windows Terminal with tmux: the picture filled only a part of its pane. With
  tmux 3.4, also set `GA_TERM_PROTOCOL=sixel`. See [TERMINAL.md](TERMINAL.md).

<!-- end of the release page -->

### Added in 1.0.11

- **Updates.** When GrADS starts in a terminal, the launcher says when a
  newer release is out, and `./opengrads --update` installs it: the archive
  for this machine is downloaded, checked against its `.sha256`, started
  once, and only then put in place of the install, which keeps its path;
  the old one stays beside it as `<directory>.previous`. Nothing is
  installed unless asked. The launcher asks GitHub which release is the
  latest once a day, in the background, so the start is not held up and a
  machine without network (a compute node) loses nothing;
  `OPENGRADS_UPDATE_CHECK=0` turns that off. `--update --check` only says
  whether there is a newer one, and `--update 1.0.10` installs that release,
  older too. `--update` stops while GrADS runs from the install, and in an
  install the user cannot write (a shared one), where it prints the
  commands to update by hand. 1.0.10 and earlier have neither: update them
  once by hand. See [RELEASES.md](RELEASES.md#updating).

### Fixed in 1.0.11

- **Sixel pictures fill their pane in Windows Terminal.** In tmux in Windows
  Terminal, `-d Term` drew the picture at six tenths of its pane. Windows
  Terminal draws sixel by cells of 10 x 20 pixels whatever its font, but
  from Windows (over ssh, or in WSL) no cell size reaches the kernel, and
  tmux before 3.6 does not ask the terminal, so GrADS knew none and made
  the picture for cells of 6 x 12. It now takes 10 x 20 when no size is
  known. `GA_TERM_CELL=WxH` (`GA_TERM_CELL=9x18`) sets the size for a
  terminal where a sixel picture still comes out too small or too large.
  tmux 3.4 does not see that Windows Terminal shows sixel at all; there,
  set `GA_TERM_PROTOCOL=sixel`. See [TERMINAL.md](TERMINAL.md).
- **Sixel pictures that tmux draws itself fill their pane.** A tmux built
  with sixel takes a picture into the pane by the cell size it gave the
  pane, which tmux 3.6 and later, when they had to ask the terminal for its
  own, leave at 16 x 32 until the pane is resized; the picture came out at
  10/16 of the pane in Windows Terminal. GrADS now sizes it by the pane's
  cells.

## opengrads-hpc 1.0.10

This release draws plots in the terminal, without X, and shows how long a
calculation will take.

### New

- **Plots in the terminal:** `-d Term` shows pictures and animations beside the
  prompt in tmux. It works in iTerm2, kitty, WezTerm, Ghostty, and terminals that
  show sixel pictures, and GrADS chooses it by itself where there is no `DISPLAY`.
  See [TERMINAL.md](TERMINAL.md).
- **macOS:** windows through XQuartz, and plots in the terminal.
- **A progress line** with the time left for `ave`, `sum`, `define`, and other
  calculations that take over a second. `GA_PROGRESS=off` turns it off. See
  [PERFORMANCE.md](PERFORMANCE.md).

### Improved

- **Undo** is on from the start, for the last ten commands, and also brings back a
  picture that `c` cleared. See [UNDO.md](UNDO.md).
- **Averages over X, Y, and Z** are faster. The profile of horizontal means of a
  256 × 256 × 100 BP5 variable takes 0.6 s instead of 12.8 s.
- **Axes of very small or large values** show the power of ten once, at the end.
- **Ctrl-C** clears a half-typed command, and no longer ends GrADS.

### Corrected results

- `ave`, `mean`, and `sum` over time with `-b` gave the times wrong weights. GrADS
  2.2.1 and 2.2.3 do so as well.

### Fixed

- Very small and very large values crashed or hung GrADS, or drew nothing:
  contours, shading, lines, wind barbs, streamlines, `fndlvl`, `gxout stat`, and
  `gxout grid`.
- After `undo`, the next plot kept the axis range and other settings of the one
  that was undone.
- Linux: an older OpenGrADS in the same directory kept GrADS from starting.
- The names of displays and printers may be typed in small letters, as in
  `-d x11`.

<!-- end of the release page -->

### Added in 1.0.10

- **Plots in the terminal, without X.** A new display, `-d Term`, draws GrADS
  pictures inside the terminal (iTerm2, WezTerm, kitty, Ghostty, and sixel
  terminals such as foot and mlterm), so a session on a cluster needs no X
  server and no `ssh -X`. It runs inside tmux: GrADS splits a pane off
  beside the prompt and draws each picture there, sized to the pane.
  Outside tmux `-d Term` says so and stops, unless printing each picture
  below its command (`GA_TERM_MODE=inline`) or only writing the pictures
  (`GA_TERM_MODE=file`) is asked for. Pictures are encoded in a background
  thread, so the prompt comes back at once. The launcher picks this display
  when there is no `DISPLAY`, GrADS runs inside tmux, and the terminal says
  it shows pictures (iTerm2 through
  `LC_TERMINAL`, which ssh forwards; kitty, Ghostty, WezTerm and others
  through `TERM` or `TERM_PROGRAM`); `OPENGRADS_TERM=1` or `0` overrides the
  choice. Both ordinary tmux and iTerm2's tmux integration (`tmux -CC`)
  work, tmux before 3.3 (3.2a, as on RHEL 9 and many clusters) included:
  there, since such a tmux throws away output a slow terminal cannot take,
  each picture goes in small parts. tmux may also skip a picture without a
  word while it waits to redraw; GrADS sets `allow-passthrough all` on its
  pane where tmux has it (3.4 and later), checks with any tmux that each
  picture was passed on, and sends it again if not. A picture drawn while
  its pane is in another tmux window waits until the pane is shown.
  `GA_TERM_LOG=file` records which kind of tmux GrADS found and how each
  picture was sent, for tracking down a picture that does not appear.
  Linux and macOS archives. See [TERMINAL.md](TERMINAL.md).
- **The terminal display finds out what the terminal shows.** It asks the
  terminal (a kitty graphics query, its name, its cell size, and Device
  Attributes), or inside tmux goes by what tmux learnt of it, and draws with
  iTerm2's inline images, kitty graphics, or sixel accordingly. kitty gets
  the picture at the size of the cells it fills, often a tenth of the data,
  and inside tmux draws it in place of placeholder characters, which tmux
  keeps with the pane as it switches windows. Sixel goes in up to 256
  colours; a tmux built with sixel draws it in the pane itself. In a
  terminal that shows none (a plain xterm, the macOS Terminal) `-d Term`
  says so and stops, instead of filling the screen with escape codes; when
  the launcher chose it, the pictures go to files instead.
  `GA_TERM_PROTOCOL=iterm2`, `kitty` or `sixel` names the kind and skips the
  asking.
- **Animations play frame by frame in the terminal.** `set looping on`, or a
  `set dbuff on` loop, shows every frame in order as it is drawn, as an X
  window does. On a slow link the drawing waits for it rather than piling
  pictures up, and Ctrl-C stops the animation and sends nothing more.
  `GA_TERM_ANIM=gif` also leaves a looping GIF, which iTerm2 plays on its
  own (other terminals keep the last frame).
- **How long a calculation will take.** A calculation that runs for more
  than a second shows a progress line on the terminal: what runs, how far
  along it is, the calculation threads at work, the time taken and about
  how long is left, as in
  `ave [██████░░░░]  35%  1022/2920  4 threads  0:41, about 1:16 left`. It follows
  `ave`, `mean`, `sum`, `sumg`, `min`, `max`, `minloc`, `maxloc`, `tloop`,
  `eloop`, `gint`, and `define`; one inside another counts as part of its
  step (`define > ave`). The line goes away before any other output and when
  the command ends, and never appears in a file, a pipe, or a script's
  `result`. iTerm2 also shows it in its own progress bar. `GA_PROGRESS=off`
  turns it off; a number sets the delay in seconds. Ctrl-C now also stops a
  BP5 time average between the batches of times it reads at once. See
  [PERFORMANCE.md](PERFORMANCE.md).
- **A progress bar for slow pictures.** With iTerm2, a picture over 1 MiB,
  or every picture once the link has proved slow, shows iTerm2's progress
  bar. It is updated between the parts of the picture, so it follows what
  has actually arrived rather than what has left the server.

- **macOS: an X window with XQuartz.** The macOS archive now carries the
  `Cairo` and `X11` displays, so with XQuartz installed `./opengrads` opens
  a GrADS window as on Linux, and `-d X11` picks the classic one. They are
  plug-ins, loaded only when asked for: without XQuartz (no `DISPLAY`) the
  archive runs headless as before, and `printim` and `print` still need
  nothing. Before, `-d X11` stopped at start-up with `Could not find a
  record for the display plug-in`. The packager checks that both load from
  the archive, and draws with them on XQuartz's virtual X server.
- **macOS: plots in the terminal.** The macOS archive also carries the
  terminal display, `-d Term`, so in tmux in iTerm2, WezTerm, kitty or
  Ghostty on a Mac pictures appear in the terminal without XQuartz. The
  launcher picks it when there is no `DISPLAY`, GrADS runs inside tmux, and
  the terminal shows pictures;
  with XQuartz installed the X window wins, and `-d Term` or
  `OPENGRADS_TERM=1` asks for the terminal instead. The terminal display's
  tests, tmux included, now run on macOS too.

### Changed in 1.0.10

- **Undo is on from the start.** GrADS starts as after `set undo 10`: the
  last ten commands that changed the picture can be undone without turning
  undo on first. `set undo <steps>` keeps another number, now without
  dropping the steps already stored (the newest stay when the number is
  smaller), and `set undo off` turns it off. `undo` and `q undo` say how
  many steps can still be undone: `Undid 1 step; 4 more can be undone (up
  to 10 kept)`. A step costs a few KB; a `clear` keeps the
  cleared picture (at least 1 MB) until its step is undone or dropped. See
  [UNDO.md](UNDO.md).
- **Averages over x, y and z read once.** `ave`, `mean`, `sum`, `sumg`,
  `min`, `max`, `minloc`, and `maxloc` over x, y or z of a plain variable,
  when the result varies in one dimension at most (a horizontal-mean
  profile, a zonal-mean line, a single value), now read every position as
  one section instead of a read per position. A horizontal-mean profile of
  a 256 × 256 × 100 BP5 variable, `ave(ave(th,x=1,x=256),y=1,y=256)`, read a
  column 65,536 times and took 12.8 s whatever `set threads` said; it now
  takes 0.6 s. Results are the same to the last bit, for every file format.
  See [PERFORMANCE.md](PERFORMANCE.md).
- **Axes of very small or large values carry one power of ten.** As in
  matplotlib, a plain numeric axis whose labels would have gone to
  e-notation (below 1e-4, or from 1e6) now shows them as plain numbers with
  the power of ten once at its end: `2.741` to `2.747` and `1e-10` rather
  than `2.741e-10` on every label. On a Y axis it stands above the top label,
  over the label column; on an X axis under the labels at the right end, above
  where `draw xlab` writes, so it stays clear of `draw title`, `draw xlab`,
  and `draw ylab`. Labels also get as many digits as it takes to tell them
  apart, so a small range on a large value (1.0000000000002 to
  1.0000000000006) no longer labels every tick `1`. Ordinary values are
  labeled as before; a label format (`set ylab %g`, `set xlab %.2e`) turns
  the power of ten off, as do log axes and map longitudes and latitudes.

- **`clear` can be undone.** With undo on, `clear` (`c`, also `c norset` and
  `c graphics`) is a step of its own: `undo` brings the cleared picture back,
  along with the options the clear reset (`set vrange`, `set xlint`, and the
  like) unless they have been set since, and the steps taken on that picture
  can then be undone in turn. A script that starts with `c` is undone back to
  the picture from before it. Before, a clear dropped every stored step.
  `reset`, `reinit`, and double buffering still do. A clear keeps the
  picture's buffers, at least 1 MB, until its step is undone or dropped.
- **Ctrl-C no longer ends GrADS.** At the prompt it now throws away a
  half-typed command and starts a fresh line, as a shell does. Before, the
  next line was appended to the half-typed one (`d ts`, Ctrl-C, `q dims` ran
  `d tsqdims`), and a second Ctrl-C ended GrADS. While a command or script
  runs, Ctrl-C interrupts it, as before. To force GrADS to stop, use Ctrl-\\.

### Fixed in 1.0.10

- **Line graphs of very small values stopped with `gaaxis internal logic
  check 25`.** A time series of values around 1e-10 drew no axis: the label
  interval, about 1e-11, was taken for zero because it was compared with zero
  to within 1e-8, whatever the size of the data. Any interval above zero now
  counts. The test for an interval too small for the data's precision,
  used for axes, contours, and shading, was likewise fixed at 1e-16 and now
  goes with the data's size, so shading of values around 1e-25, which drew
  nothing, finds its levels. The fault is in GrADS 2.2.1.
- **Very small and very large values crashed, hung, or drew nothing.**
  More places in GrADS 2.2.1 took the size of the data for granted, with
  tolerances and starting values fixed in its units. Each is now checked
  against the same field at its own size, at scales from 1e-30 to 1e35:
  - Contours of values below 1e-15 crashed GrADS: every level was rounded
    to 0, so the level loop never ended and overran its table.
  - Wind barbs of very large values hung GrADS: a barb counts off its
    speed 50 at a time, and 50 taken from 1e20 leaves 1e20. A barb now
    shows 20 pennants at most.
  - Lines and bars of values around 1e-14 were drawn up to a fifth of
    their range out of place, and of values below about 1e-16 not at all:
    placing each value took 1 from it and added 1 back, which loses
    everything below 2e-16.
  - Streamlines of a flow below 0.1 (1e-12, or currents in m/s) drew
    nothing. A streamline now stops below 0.1 or a hundredth of the
    field's strongest component, whichever is less, so a flow looks the
    same in any units; flows whose strongest component is 10 or more draw
    as before.
  - A field beyond 9.99e35 read as all undefined, and contours and shading
    of values beyond 1e33 drew none, against the defaults of `set cmin` and
    `set cmax`. With `set csmooth on`, values beyond 9.99e8 already read as
    all undefined.
  - A constant series of a large value (1e20) stopped with `gaaxis internal
    logic check 24`, since 1e20 plus or minus 5 is 1e20.
  - `gxout stat` called a field whose interval came under 1e-12 a constant
    and gave `Cmin, cmax, cint = -5 5 1`.
  - `fndlvl` returned the lower level instead of interpolating wherever the
    field changed by less than 1e-5 across a layer, as trace gas mixing
    ratios do.
  - `gxout grid` and station values printed a field of 1e-12, or specific
    humidity in kg/kg with the default `set dignum 0`, as all zeros, and
    values of 1e20 cut short. Such a field now shows every value in two
    or three significant digits (`2.7e-12`, `0.0012`, `2.59e+22`); fields
    of ordinary size print as before.

- **Plug-in names now match whatever the case.** `-d x11` found no `X11`
  display, and `-h cairo` no `Cairo` printer; display and print plug-in
  names are now compared without regard to case. The error for a display
  that cannot be found also named the print plug-in (`Cairo`) instead of
  the display asked for.

- **Undo left the undone plot's state behind.** Undo rewound the picture but
  not what GrADS knew about it, so after undoing a plot the next one was laid
  out as if it were still there: a line plot kept the undone plot's y-axis
  range, an overlay counted it, `q gxinfo` and `q xy2w` described it, and
  `q shades` (read by `cbarn`) gave its colors. Undo now puts these back as
  the shorter command sequence left them: the overlay count, axis ranges,
  scaling environment, plot area, shading and contour levels, vector
  scaling, coordinate transforms, and the contour-label mask. The options a
  display uses up (`set cint`, `set clevs`, `set ccolor`, ...) come back too,
  so an undone display can be issued again as it was; a setting made after
  the step keeps its new value. See [UNDO.md](UNDO.md).
- **Linux: an old OpenGrADS install next to the archive broke it.** The
  launcher looked beside itself for a legacy `opengrads-2.2.1.oga.1` bundle,
  a convenience meant for a source checkout, and in a packaged archive it
  adopted that install's plug-ins and extensions in place of its own. Those
  were built for other libraries, so GrADS stopped at start-up with
  `dlopen failed to get a handle on gxprint plug-in named "Cairo"` and
  `libpng15.so.15: cannot open shared object file`. A packaged archive now
  uses only its own plug-ins; `OPENGRADS_BUNDLE_ROOT` still selects a bundle
  explicitly. The packager checks this by starting the archive beside a
  decoy install. With 1.0.9, move the archive (or the old install) so the two
  are not in the same directory.
- **`-b` over time weighted every time but the last wrongly.** `ave`, `mean`,
  and `sum` with the boundary flag are meant to count each time by how much
  of its cell lies between the two bounds: times inside fully, the first and
  last in part, as they already did over longitude, latitude, and level. Over
  time, every time instead got the weight `gr2 + 0.5 - t`, larger the further
  it lay from the end. On six times, `sum(var,t=1.5,t=5.5,-b)` weighted times
  2 to 5 by 4, 3, 2, 1 instead of 1, 1, 1, 1, so the sum of a constant came
  out two and a half times too large and `ave` leaned toward the early
  times. Each time now counts by its overlap with the bounds, in the
  step-by-step path and in the many-steps-at-once path for BP5 alike. Without
  `-b`, and for `sumg`, `min`, `max`, `minloc`, and `maxloc`, which do not
  weight, nothing changes. The fault is in GrADS 2.2.1 and is still there in
  2.2.3, so results from those versions with `-b` over time differ from these.
  This fix was listed under 1.0.9, but it came after that release was
  built; the 1.0.9 archives still have the old weights.

## opengrads-hpc 1.0.9-term

This is [1.0.9](https://github.com/Lance798/opengrads-hpc/releases/tag/v1.0.9)
with a first version of plots in the terminal.
[1.0.10](https://github.com/Lance798/opengrads-hpc/releases/tag/v1.0.10) has the
complete one.

### New

- **Plots in the terminal:** `-d Term` shows pictures and animations in iTerm2 and
  WezTerm without X, beside the prompt in tmux. See [TERMINAL.md](TERMINAL.md).

### Corrected results

- `ave`, `mean`, and `sum` over time with `-b` gave the times wrong weights. GrADS
  2.2.1 and 2.2.3 do so as well.

## opengrads-hpc 1.0.9

This release opens more kinds of NetCDF and BP5 files, averages BP5 data over time
much faster, and adds 13 plotting scripts.

### New

- **13 plotting scripts from bGASL** by Bin Guan: `plot`, `shadcon`, `vector`,
  `vcr`, `subplot`, `legend`, `save`, and more. `subplot` takes other arguments
  than before: `subplot <panels> <index> [<columns>]`.
- **`sdfopen`** opens files without an X or Y coordinate, such as zonal means and
  single columns, and files with a 365-day calendar.
- **`bpopen`** reads 1-D data, such as a reference profile. A field written once,
  such as terrain, holds for every time.

### Improved

- **Averages of BP5 data over time** are faster: an x-z section over 241 times
  takes 0.06 s instead of 5.5 s. See
  [PERFORMANCE.md](PERFORMANCE.md#time-averages-of-bp5-data).
- **Model grids in metres or kilometres** are converted to degrees by `bpopen` and
  `sdfopen`, so that area means and map labels are right.
- **`bpopen`** takes the times from the file.
- A file with another calendar than the open ones is refused, instead of getting
  wrong dates.

### Fixed

- Linux: GrADS crashed at the start if the machine did not have the locale that
  `LANG` or `LC_CTYPE` names, such as the one the macOS Terminal sends over ssh.
- Linux: libraries in `LD_LIBRARY_PATH`, for example from modules or conda,
  replaced those of the archive.

<!-- end of the release page -->

### Added in 1.0.9

- **Plotting scripts from bGASL.** Thirteen scripts from Bin Guan's GrADS
  Script Library (BSD 2-Clause) now ship in `lib/scripts`: `plot` for 1-D
  graphs and profiles, `shadcon` for shading and contours, `vcr` for vertical
  cross-sections, `vector`, `subplot` for multi-panel figures, `legend`,
  `drawstr`, `drawline`, `drawbox`, `drawmark`, `ppp` for cropped
  publication output (needs ghostscript), `save`, and `bhist` (bGASL's
  histogram calculator, renamed to leave the existing `hist` plotter in
  place). `subplot` replaces the earlier, much smaller script of that name and
  takes different arguments: `subplot <panels> <index> [<columns>]` instead of
  `subplot <rows> <columns> <index>`. See `THIRD_PARTY_NOTICES.md`.
- **`sdfopen` opens files without an X or a Y coordinate.** A zonal mean
  (`time, lev, lat`), a y-z section, or a single column used to fail with
  `SDF file has no discernable X coordinate` and a pointer to writing a
  descriptor. The missing axis is now a single point, as `XDEF 1 LINEAR 0 1`
  would make it, and the open says so. X and Y are also found where the file
  marks them less formally: by a CF `standard_name` (`longitude`,
  `projection_x_coordinate`, and the Y equivalents), or by a dimension named
  `x`, `xc`, `lon`, `longitude`, `west_east` (`y`, `yc`, `lat`, `latitude`,
  `south_north` for Y). A dimension without a coordinate variable counts grid
  points, 1 to its size.
- **`sdfopen` and `xdfopen` read 365-day calendars.** A time coordinate with
  `calendar = "noleap"` (or `365_day`, `no_leap`) used to be refused. Its dates
  are now decoded with every year 365 days long and GrADS switches to its
  365-day calendar, so `days since 2000-01-01` values 58, 59, 60 read as 28 Feb,
  1 Mar, 2 Mar rather than landing on 29 Feb. Standard and Gregorian files work
  as before. This also lets `sdfopen` read back what `sdfwrite` writes from a
  365-day dataset. The 360-day, 366-day, and all-leap calendars, which GrADS
  cannot represent, are refused with a message naming the calendar instead of
  being misread as standard.
- **`bpopen` reads 1-D data.** A 1-D array whose length matches one axis is
  now a field: a reference profile such as `thbar(z)` opens as a Z profile
  that is the same at every X and Y, so `d th - thbar` works in any section.
  A global value written every step opens as a time series. A length that
  fits two axes is skipped with a warning rather than guessed, and a dataset
  that is a single column opens on its Z coordinate. Descriptors can say the
  same: a dimension list may leave out X or Y (`thbar=>thbar 300 z`), and
  `t` describes a per-step global value.
- **Fields written once hold for every time.** A BP5 variable written at one
  step, in a dataset whose other variables have more, such as terrain or a
  reference profile, used to read as undefined after the first time. It is
  now the same at every time, and the open names such variables.
- **Time averages of BP5 data run in parallel.** `ave`, `mean`, `sum`,
  `sumg`, `min`, `max`, `minloc`, and `maxloc` over time used to read a BP5
  variable one step at a time, and a vertical section one level at a time
  within each step. When the expression is a plain variable of the default
  file, the steps now go to ADIOS2 in batches its reader threads serve in
  parallel, and they are accumulated on the calculation threads in the same
  order as before; the regression checks the results are exactly those of
  the step-by-step path. Vertical sections and profiles are one read per step
  for every BP5 request. On a
  96 x 96 x 300, 241-step dataset an x-z section average went from 5.5 s to
  0.06 s and a 3-D `define` of the time mean from 13.6 s to 3.3 s. See
  [PERFORMANCE.md](PERFORMANCE.md#time-averages-of-bp5-data).

### Changed in 1.0.9

- **`bpopen` now behaves like opening a descriptor.** On a VVM-shaped dataset
  the two paths now print the same results for every command checked and draw
  byte-identical plots:
  - **Cartesian X and Y.** A model on a metre grid needs its X and Y written as
    degrees, because GrADS has only longitude and latitude; read as degrees,
    metres wrap the map labels round the globe and throw `aave` off by 70 %.
    `bpopen` now maps X and Y in a length unit onto GrADS's 6370 km sphere,
    centred on 0, as descriptors for Cartesian models do. A 35 m grid gives
    `xdef 96 linear -0.0149536 0.000314812`.
  - **Time.** T was always labelled from 00Z01JAN2000 in one-minute steps,
    whatever the data. It now comes from a CF time coordinate (`time`, units
    `<unit> since <date>`), and the open says when it has to fall back.
- **`sdfopen` maps Cartesian X and Y the same way.** An X or Y coordinate in
  metres or kilometres becomes degrees on the same sphere, centred on 0, so a
  VVM NetCDF file, its BP5 output through `bpopen`, and a hand-written
  descriptor all give the same grid. Before, such a file either failed to open
  or, when its axis carried `axis = "X"`, used the metres as degrees.
- **One calendar at a time, enforced for `sdfopen` too.** GrADS keeps a single
  calendar for all open files. Descriptors already enforced that, but
  `sdfopen` never set it, so a 365-day descriptor and a standard NetCDF file
  could be open together with one of them dated wrongly. Opening a file whose
  calendar differs from the open files' is now refused with a message saying
  which is which. Closing every file clears the calendar, so the next file may
  use either; before, only `reinit` did.

### Fixed in 1.0.9

- **Linux: GrADS crashed on start when the locale was not installed.** With
  `LC_ALL`, `LC_CTYPE` or `LANG` naming a locale the machine does not have --
  `LC_CTYPE=UTF-8`, which macOS Terminal sends over ssh, or a language pack
  that is not installed -- every start, batch or interactive, died with a
  segmentation fault right after `GX Package Initialization`. The bundled GNU
  Readline 8.2 did not check that the locale could be set; the upstream fix
  is its official patch 001. The Linux archive now builds Readline 8.2 with
  the full official patch series, 001 to 013, and the packager starts it under
  an uninstalled locale before it ships. With 1.0.8, start GrADS as
  `LC_ALL=C ./opengrads`, or set `LANG` to a locale `locale -a` lists.
- **1.0.8 let `LD_LIBRARY_PATH` replace the bundled libraries.** It embedded
  the bundle's library paths as RUNPATH, which the loader searches *after*
  `LD_LIBRARY_PATH`, so the libraries an environment module or conda had put
  there -- their own cairo, freetype, HDF5 and so on -- were loaded in place
  of the bundled ones and mixed with them. That is the likely cause of a
  segmentation fault reported on a RHEL 8 cluster right after `GX Package
  Initialization`. The paths are now embedded as RPATH, which the loader searches first,
  so the bundle wins whatever the shell carries; like RUNPATH it stays inside
  the binaries, so shell escapes still see the user's own `LD_LIBRARY_PATH`.
  The packager now refuses an archive that a decoy `LD_LIBRARY_PATH` can
  override. With 1.0.8, start GrADS as `env -u LD_LIBRARY_PATH ./opengrads`.

## opengrads-hpc 1.0.8

This release adds undo.

### New

- **Undo:** after `set undo 10`, `undo` takes back the last command that changed
  the picture, up to ten times. See [UNDO.md](UNDO.md).

### Fixed

- `bpopen` divided coordinates in metres by 1000, so that the levels differed from
  those of a descriptor.
- `bpopen` could hang with very many similar names, and did not open files whose
  variable names have spaces or a `~`. It leaves such variables out now, and says
  so.
- Programs started from GrADS, as with `!ls`, used the libraries of the archive.

### Removed

- There is no archive for Macs with an Intel processor any more.
  [INSTALL.md](INSTALL.md) tells how to build GrADS from source.

<!-- end of the release page -->

### Added in 1.0.8

- **Undo for the plot.** `set undo 10` turns undo on and keeps ten steps,
  `undo` steps the picture back one command, `undo <n>` steps back several,
  and `q undo` reports the state. It is off by default, so nothing changes
  for anyone who does not ask for it. A step is a command that changed the
  picture — settings and opens cost nothing — and a whole script counts as
  one step. Undo rewinds GrADS's graphics buffer and replays what is left,
  so an image exported after an undo is byte-for-byte the image the shorter
  command sequence exports, and on screen it redraws exactly as GrADS does
  when a window is exposed. It rewinds graphics only: settings, the dimension environment, open
  files, and anything written to disk are untouched, and `clear`, `reinit`,
  and double buffering drop the stored steps. See [docs/UNDO.md](UNDO.md).

### Changed in 1.0.8

- **macOS x86_64 archives are no longer published.** GitHub's `macos-15-intel`
  runner has bottles for few of the formulas this build needs, so Homebrew
  builds them from source and the job spent over ninety minutes installing
  prerequisites without reaching the compile step. Intel Macs can still build
  from source following [INSTALL.md](INSTALL.md); the arm64 archive will not
  run on them. Linux x86_64 and aarch64 and macOS arm64 are unaffected.

### Fixed in 1.0.8

- **`bpopen` now reports the same levels as a descriptor.** A coordinate array
  whose `units` attribute said meters was silently divided by 1000, so a
  descriptor-free open of a dataset with `z_mid` in meters showed `lev` in
  kilometers while the same dataset opened through a CTL showed it in meters:
  `zdef 2 levels 1000 500` became `zdef 2 levels 1 0.5`, and the same scaling
  hit X and Y. Coordinates are now used exactly as the dataset stores them, in
  the dataset's own units, so both paths agree.
- **`bpopen` no longer leaks the ADIOS2 variable list, hangs on crowded name
  stems, or writes descriptors GrADS cannot parse.** Three defects found while
  reviewing the backend: the name array `adios2_available_variables` allocates
  was never freed, so every `bpopen` leaked it along with one string per
  variable; the alias de-duplicator trimmed its own numeric suffix once it
  passed 999, repeating a candidate it had already rejected and looping
  forever; and a BP variable name holding whitespace, a `~`, an `=>`, or a
  leading character the descriptor parser reads as a comment produced a
  descriptor that failed to open, with an error naming a variable nobody
  wrote. Such fields are now skipped with a warning that names them.
- **The bundled libraries no longer leak into other programs.** The launcher
  exported `LD_LIBRARY_PATH`, which every subprocess GrADS spawns inherited,
  so a shell escape such as `!ls` ran the host's `ls` against the bundled
  libraries and warned `no version information available`. Each binary now
  carries its own `$ORIGIN`-relative RUNPATH instead, which cannot be
  inherited, and the launcher exports nothing.

## opengrads-hpc 1.0.7

### Fixed in 1.0.7

- **1.0.6 did not start on modern Linux.** It bundled glibc alongside the
  other libraries, so any host with a glibc newer than 2.28 loaded the bundled
  2.28 `libc.so.6` with its own loader and died with SIGILL before printing
  anything. The bundled glibc now lives in its own directory that is never
  placed on `LD_LIBRARY_PATH`; it is reached only through the bundled loader,
  where loader and libc match. Verified on glibc 2.39, 2.28, 2.27, and 2.24.

## opengrads-hpc 1.0.6

### Fixed in 1.0.6

- **The Linux archive now carries everything but the kernel.** glibc, the
  dynamic loader, and the UDUNITS unit database are bundled alongside the 65
  libraries already included. The launcher uses the host's glibc when it is
  new enough and the bundled one only when it is not, so archives now start on
  systems older than the build machine. Verified on glibc 2.28, 2.27, and
  2.24; the previous archive failed to start on the latter two.
- **`sdfopen` no longer needs udunits2 installed on the host.** The archive
  shipped `libudunits2.so` without its unit database, which UDUNITS-2 reads
  from a path compiled into the library. On a machine without udunits2 that
  path does not exist and `sdfopen` failed with `UDUNITS package
  initialization failure`. This affected 1.0.5 and earlier.

## opengrads-hpc 1.0.5

### Fixed in 1.0.5

- **Line editing no longer corrupts the display.** The coloured prompt handed
  readline 15 bytes for something 5 columns wide, so it counted the ANSI
  escapes as visible width and every cursor calculation on a wrapped line was
  off by ten columns, leaving stray spaces and fragments of the previous
  command. The escapes are now marked non-printing with readline's
  `RL_PROMPT_START_IGNORE`/`RL_PROMPT_END_IGNORE`.

## opengrads-hpc 1.0.4

### Fixed in 1.0.4

- **`dtype hdf5_grid` now reads data.** 1.0.3 could open an HDF5 file but
  failed on every variable with `invalid object ID` and `H5Dopen2 failed`.
  GrADS stored HDF5 object ids in a 32-bit `gaint`, but HDF5 widened `hid_t`
  to 64 bits in version 1.10, so every id was truncated. The ids are now held
  in a 64-bit type. Verified against hdf5-1.10.5.

## opengrads-hpc 1.0.3

### Fixed in 1.0.3

- **Linux archives now run on RHEL 8 era systems, including HPC clusters.**
  Earlier releases were built on Ubuntu 22.04 (glibc 2.35) and failed to start
  on anything older with `version 'GLIBC_2.xx' not found`. Linux archives are
  now built in AlmaLinux 8 (glibc 2.28), so they require glibc 2.28 or newer.
- **Restored `-ldl` and `-lpthread` at link time.** A missing automake
  substitution meant `host_runtime_libs` expanded to nothing, so these were
  silently dropped. It went unnoticed because glibc 2.34 merged both into
  libc; on older systems the link fails outright.
- **`sdfopen` on RHEL-family builds.** UDUNITS headers live in
  `/usr/include/udunits2/` there rather than `/usr/include`, so the probe
  missed them.
- **HDF5 was disabled in every earlier Linux archive.** Debian hides its
  headers under `/usr/include/hdf5/serial/`, which the configure probe does
  not search, so `USEHDF5` was 0 and the descriptor
  keyword was rejected with `Data file type invalid`. The AlmaLinux build
  finds HDF5 in the standard location, and source builds on Debian now add
  the multiarch path explicitly.

## opengrads-hpc 1.0.2

### Fixed in 1.0.2

- **Prompt colour and Tab completion.** 1.0.0 and 1.0.1 linked BSD libedit,
  which mangles the ANSI escape sequences in the coloured prompt (printing
  `[32mga-> [39m` as literal text) and appends a space after ambiguous
  completions. GNU Readline is restored, so the green prompt and Tab
  behaviour match the earlier `bp5.*` releases again.

## opengrads-hpc 1.0.1

### Fixed in 1.0.1

- **Terminal handling at the `ga->` prompt.** The bundled ncurses carried the
  build machine's terminfo path compiled into it. That directory does not
  exist on your machine, so terminal lookup failed and the prompt fell back to
  dumb terminal settings, printing `No entry for terminal type ...`. The
  launcher now points `TERMINFO_DIRS` at the usual system locations. An
  explicit `TERMINFO` or `TERMINFO_DIRS` you set yourself still wins.

## opengrads-hpc 1.0.0

The first release under the `opengrads-hpc` name and its own version line. Earlier
`v2.2.1.oga.1-bp5.*` tags remain available and are unaffected.

**Based on GrADS 2.2.1 / OpenGrADS 2.2.1.oga.1.** Descriptor files, `.gs`
scripts, and command syntax are unchanged, and `grads` still reports the GrADS
baseline it was built from. Each archive carries a `VERSION` file naming both
the distribution version and that baseline.

"HPC" here means the ADIOS2/BP5 engine plus OpenMP threading on a single node.
There is no MPI or GPU support, and none is planned — ADIOS2 is deliberately
built with `ADIOS2_USE_MPI=OFF`.

### What's in it

- **ADIOS2 BP5 input.** `bpopen` opens a BP5 dataset without a descriptor and
  behaves as a descriptor for it would; a descriptor with `dtype bp5` gives
  exact control. Handles partial `TDEF` from a run that did not finish, 1-D
  profiles and fields written once, dataset attributes, and descriptor
  precedence. Time averages read many steps at once, in parallel.
- **OpenMP-threaded calculations.** Defaults to 4 threads; `-j N` or
  `GA_NUM_THREADS` override it, and `q threads` reports the active count.
- **`sdfopen` / `xdfopen`** against NetCDF-4 and HDF5.
- **Plots in the terminal** over plain ssh, from iTerm2, WezTerm, kitty,
  Ghostty or a sixel terminal, in a tmux pane beside the prompt; no X server
  needed (Linux and macOS).
- **Three native archives**, each self-contained: Linux x86_64 and aarch64,
  and macOS arm64. No dependency installation and no library paths to set.

### Graphics drivers per platform

Plug-ins are loaded with `dlopen()` and call back into the `grads` executable,
which constrains what each platform can carry:

| Platform | Display (`-d`) | Hardcopy (`-h`) |
| --- | --- | --- |
| Linux | `Cairo`, `X11`, `Term`, `gxdummy` | `Cairo`, `gxdummy` |
| macOS | `Cairo`, `X11` (with XQuartz), `Term`, `gxdummy` | `Cairo`, `gxdummy` |

On macOS the `Cairo` and `X11` displays draw in a window through XQuartz,
and `Term` draws in a terminal that shows pictures (iTerm2, WezTerm, kitty,
Ghostty). Without either the archive runs
headless but keeps the full Cairo hardcopy path, so `printim` and `print`
produce PNG, PS, PDF, and SVG.

A native Windows build is not published yet; see `docs/RELEASES.md` for its
status.

### Verifying and running

```bash
sha256sum -c opengrads-hpc-1.0.12-linux-x86_64.tar.gz.sha256
tar -xzf opengrads-hpc-1.0.12-linux-x86_64.tar.gz
cd opengrads-hpc-1.0.12-linux-x86_64
./opengrads
```

A 1.0.11 install updates to this release with `./opengrads --update`;
1.0.10 and earlier are updated once by hand. See
[RELEASES.md](RELEASES.md#updating).

On macOS start `./opengrads`. The launcher opens a GrADS window when
XQuartz is installed (it sets `DISPLAY`), draws in the terminal inside tmux
in iTerm2, WezTerm, kitty or Ghostty otherwise, and runs headless elsewhere,
so no extra flags are needed. `./opengrads -l -d Term` in tmux draws in the
terminal even with XQuartz.

### Known limitations

- No Windows build in this release.
- Linux archives are built on AlmaLinux 8 (glibc 2.28). They use the host's
  glibc when it is 2.28 or newer and their bundled glibc and loader otherwise.
- Reading BP5 written by a multi-rank MPI job is supported by ADIOS2's format
  but is not yet covered by the regression suite.
- The terminal display is tested through tmux 3.2a, 3.4, 3.5a and 3.7c, plain and
  `-CC`, with a terminal emulator standing in for iTerm2, not yet on iTerm2
  itself; kitty, xterm (`-ti vt340`) and mlterm were checked on screen, by
  themselves and in tmux 3.2a, 3.4 and 3.7c. Konsole is checked with a
  terminal that answers as Konsole 26.08 does, not on Konsole itself. If no picture appears, `GA_TERM_LOG=/tmp/grads-term.log` records
  what happened; `GA_TERM_PROGRESS=off` sends each picture in the oldest form
  of the protocol. Pictures in parts, which tmux before 3.3 and `tmux -CC`
  always use, need iTerm2 3.5 or newer.
