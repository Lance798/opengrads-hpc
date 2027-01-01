"""Fields between GrADS and xarray, by way of NetCDF files."""
import os
import re
import warnings

MISSING = -9.99e8
NAMES = {
    "lon": ("lon", "longitude", "x"),
    "lat": ("lat", "latitude", "y"),
    "lev": ("lev", "level", "z", "plev", "pressure", "pressure_level", "isobaricinhpa", "height",
            "altitude", "depth"),
    "time": ("time", "t", "valid_time"),
}
UNITS = {"lon": "degrees_east", "lat": "degrees_north"}
AXES = {"lon": "X", "lat": "Y", "lev": "Z", "time": "T"}
SPELLED = {"lon": r"degrees?_?e(ast)?", "lat": r"degrees?_?n(orth)?"}     # as CF allows
ORDER = ("time", "lev", "lat", "lon")


def _dimensions(ga):
    """The default file and the grid ranges of X, Y, Z, T, E as `set` takes them; none
    without an open file."""
    if re.match(r"No files open", ga("q files"), re.I):
        return None, []
    text = ga("q dims")
    ranges = re.findall(r"\b([XYZTE]) = (\S+)(?: to (\S+))?\s*$", text, re.M)
    return int(re.search(r"file number is: (\d+)", text)[1]), \
        [f"set {axis} {first} {last}".lower().strip() for axis, first, last in ranges]


def get(ga, expression):
    import xarray
    path, name = ga._path(".nc"), "notebookvalues"
    ga(f"define {name}={expression}")
    try:
        ga(f"set sdfwrite -5d -dbl {path}\nsdfwrite {name}")
    finally:
        ga(f"undefine {name}")
    with xarray.open_dataset(path, decode_times=False) as file:
        data = file.load()
    os.unlink(path)
    if data.sizes["time"] == 1 and "since 0001-" in data.time.attrs.get("units", ""):
        data = data.drop_vars("time")       # the file has no time
    data = _dates(data)
    # Around the globe GrADS goes on to 360, which is the first longitude again
    number, _ = _dimensions(ga)
    columns = int(re.search(r"Xsize = (\d+)", ga(f"q file {number}"))[1])
    if data.sizes["lon"] > columns and abs(float(data.lon[columns]-data.lon[0])-360) < 1e-3:
        data = data.isel(lon=slice(0, columns))
    values = data[name].squeeze()
    return values.drop_vars("ens", errors="ignore").rename(expression)


def _dates(data):
    import numpy
    import xarray
    start = re.fullmatch(r"months since (\S+) (\S+)", data.time.attrs.get("units", "")) \
        if "time" in data.coords else None
    if start:       # how GrADS writes monthly data, and xarray does not read it
        first = numpy.datetime64(f"{start[1]}T{start[2]}")
        month = first.astype("datetime64[M]")
        dates = (month+data.time.values.round().astype(int)).astype("datetime64[m]")+(first-month)
        data = data.assign_coords(time=("time", dates.astype("datetime64[ns]")))
    return xarray.decode_cf(data)


def _degrees(kind, units):
    return kind in SPELLED and re.fullmatch(SPELLED[kind], str(units), re.I) is not None


def _kind(field, dim):
    """Which of lon, lat, lev, time a dimension is."""
    about = field[dim].attrs if dim in field.coords else {}
    for kind, axis in AXES.items():
        if about.get("axis") == axis or _degrees(kind, about.get("units")):
            return kind
    if dim in field.coords and field[dim].dtype.kind == "M":
        return "time"
    for kind, names in NAMES.items():
        if dim.lower() in names:
            return kind
    raise ValueError(f"Is {dim!r} a longitude, latitude, level, or time? "
                     f"Say so with field.rename({dim}='lev'), or whichever it is.")


def _global(lon):
    step = float(lon[-1]-lon[0])/max(lon.size-1, 1)
    return lon.attrs["units"] == UNITS["lon"] and abs(step*lon.size-360) < step/100


def _even(times):
    """Whether a time axis has steps that GrADS knows: all of the same length, or months."""
    import numpy
    if times.size < 3 or times.dtype.kind != "M":
        return True
    months = times.astype("datetime64[M]")
    within = times-months
    steps = numpy.diff(months.astype(int))
    return len(set(numpy.diff(times))) == 1 or \
        bool(steps[0] > 0 and len(set(steps)) == 1 and len(set(within)) == 1)


def _prepare(name, field):
    import numpy
    import xarray
    if not isinstance(field, xarray.DataArray):
        raise TypeError("put takes an xarray.DataArray, for the coordinates. For an array of the "
                        "same shape as a field from get: field.copy(data=array)")
    field = field.squeeze([d for d in field.dims if field.sizes[d] == 1 and d.lower() in
                           ("ens", "member", "number", "realization")], drop=True)
    kinds = {dim: _kind(field, dim) for dim in field.dims}
    if len(set(kinds.values())) < len(kinds):
        raise ValueError(f"Two of the dimensions {tuple(field.dims)} are of the same kind.")
    coords = {}
    for dim, kind in kinds.items():
        values = field[dim].values      # 0, 1, 2, ... if it has none
        units = field[dim].attrs.get("units", UNITS.get(kind))
        units = UNITS[kind] if _degrees(kind, units) else units
        about = {"axis": AXES[kind], **({"units": units} if units and kind != "time" else {})}
        coords[kind] = (kind, values, about)
    values = field.values.astype("f4" if field.dtype == numpy.float32 else "f8")
    field = xarray.DataArray(values, dims=list(kinds.values()), coords=coords, name=name)
    for kind in ("lat", "lon"):         # GrADS wants both
        if kind not in field.dims:
            field = field.expand_dims({kind: [0.]})
            field[kind].attrs.update(units=UNITS[kind], axis=AXES[kind])
    if field.lon.size > 1 and field.lon[0] > field.lon[-1]:
        field = field.sortby("lon")
    if "time" in field.dims and not _even(field.time.values):
        warnings.warn("The times are not evenly spaced. GrADS has the values in their order, but "
                      "gives them other dates.", stacklevel=5)
    return field.transpose(*[kind for kind in ORDER if kind in field.dims])


def put(ga, name, field):
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9]*", name):
        raise ValueError(f"{name!r} is no name for a variable in GrADS: letters and digits only.")
    name = name.lower()
    field = _prepare(name, field)
    path = ga._path(".nc")
    encoding = {name: {"_FillValue": MISSING}}
    if "time" in field.dims and field.time.dtype.kind == "M":
        start = str(field.time.values[0].astype("datetime64[m]")).replace("T", " ")
        encoding["time"] = {"units": f"minutes since {start}", "dtype": "f8"}
    field.to_netcdf(path, format="NETCDF3_64BIT", encoding=encoding)

    default, ranges = _dimensions(ga)
    _close_old(ga, name, default)
    number = int(re.search(r"open as file (\d+)", ga(f"sdfopen {path}"))[1])
    ga._put[name] = (number, path)
    size = field.sizes
    try:
        ga(f"set dfile {number}")
        for axis, kind in (("x", "lon"), ("y", "lat"), ("z", "lev"), ("t", "time")):
            first, last = 1, size.get(kind, 1)
            if kind == "lon" and _global(field.lon):
                # A file goes on around the globe, a defined variable ends where it was
                # defined: half a globe more on both sides, for -180 to 180 and 0 to 360
                half = (last+1)//2
                first, last = first-half, last+half+1
            ga(f"set {axis} {first} {last}" if last > first else f"set {axis} {first}")
        ga(f"define {name}={name}.{number}")
    finally:
        if default is None:
            ga("set z 1\nset t 1")
        else:
            ga("\n".join([f"set dfile {default}", *ranges]))


def _close_old(ga, name, default):
    """Close the file that held this variable before, if it is the last one: GrADS closes
    no other. The name tells whether the number is still that of our file."""
    number, path = ga._put.pop(name, (None, None))
    if number in (None, default):
        return
    try:
        if path in ga(f"q file {number}"):
            ga(f"close {number}")
    except RuntimeError:
        pass
