# GrADS in Jupyter notebooks

[繁體中文](README.zh-TW.md)

Cells that begin with `%%grads` run in GrADS, and the picture appears below them. GrADS
stays open between the cells, and fields go to Python and back as xarray.

## Install

GrADS itself is not part of this package: unpack a
[release](https://github.com/Lance798/opengrads-hpc/releases) first. Then, in the Python
environment of the notebook (3.9 or later, Linux or macOS):

```bash
pip install "git+https://github.com/Lance798/opengrads-hpc.git@claude/adoring-volta-r1kca8#subdirectory=python"
```

## Use

```python
%env GRADS_EXE=/path/to/opengrads-hpc/opengrads
%load_ext opengrads_hpc
```

`GRADS_EXE` is not needed if `opengrads` is on your `PATH`.

```text
%%grads
sdfopen in.nc
set gxout shaded
d t2m
cbarn
```

```python
from opengrads_hpc import ga

t2m = ga.get("t2m")                       # xarray.DataArray, in the present dimensions
ga.put("anom", t2m - t2m.mean("lon"))     # then, in GrADS: d anom
```

| | |
| --- | --- |
| `%grads q dims` | One command. `{name}` and `$name` are replaced by Python variables. |
| `%grads run plot.gs` | A script of yours. |
| `%%grads` | A cell of commands, or of the script language if a line begins with a quote. |
| `%%grads --gs` | The script language, in any case. |
| `%%grads -n`, `-w 900`, `-k` | No picture; its width; a black background. |
| `%grads_restart -p -j 8` | Start anew with options of the command line: portrait, 8 threads. |
| `ga("set t 2")` | The same GrADS from Python. Returns the text; an error is a `GradsError`. |
| `ga.get("ave(t2m,t=1,t=4)")` | An expression as `xarray.DataArray`, missing values as NaN. |
| `ga.put("name", field)` | Define a variable from an `xarray.DataArray`. |
| `ga.show()` | The picture, for a cell in Python. |

## Good to know

- The Stop button ends the command that runs. Files and settings stay.
- A script with `'quit'` ends GrADS, so its files are closed and there is no picture to
  show. What it saved with `gxprint` is there.
- A script that asks with `pull` opens an input box on Linux. On macOS it waits: press Stop.
- `put` leaves a file open in GrADS, which has the next number. A field without a time can
  be used at any time. A field with levels needs the levels of its file:
  `set dfile <number>` first.
- Around the globe, `get` leaves out the longitude 360, which repeats 0.
- GrADS starts in the current directory and stays there; after `%cd`, use full names or
  `%grads_restart`.
- There is no clicking on the picture, and an animation shows its last frame.

## Tests

`pytests/TestNotebook.py` runs real notebooks; how is said at its top.
