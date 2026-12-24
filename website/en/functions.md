# Functions

Functions can be nested, and used wherever an expression is: after `d`, `define`, in
other functions. A function typed without its arguments shows how it is used
<span class="since" title="Only in opengrads-hpc, since this version">1.0.12+</span>.

## Averages and sums

| Function | Result |
| --- | --- |
| `ave(x,t=1,t=30)` | Mean along one dimension, weighted by the grid spacing. A step as in `ave(x,t=1,t=30,2)` |
| `mean(x,t=1,t=30)` | The same without weights |
| `sum(x,t=1,t=30)`, `sumg(...)` | Sum with and without weights |
| `max(x,t=1,t=30)`, `min(...)` | Largest and smallest value |
| `maxloc(x,z=1,z=40)`, `minloc(...)` | Where along the dimension it is, as a grid number |
| `aave(x,g)`, `aave(x,lon=..,lon=..,lat=..,lat=..)` | Mean over an area, weighted by the size of the boxes |
| `amean(...)` | The same without weights |
| `asumg(...)` | Sum of the values in an area |
| `atot(...)`, `asum(...)` | Sum times the area of the boxes: on a sphere of radius 1, and in degrees |
| `amax(...)`, `amin(...)` | Largest and smallest value in an area |
| `amaxlocx(...)`, `amaxlocy(...)` | Its place as grid numbers. Also `aminlocx`, `aminlocy` |
| `tloop(...)` | Computes an expression for one time after the other |
| `eloop(...)` | The same for ensemble members |

## In the vertical

| Function | Result |
| --- | --- |
| `vint(ps,x,100)` | Mass-weighted integral from the surface to 100 hPa, `ps` in hPa |
| `zint(x,0,5000)` <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> | Integral over height in metres; limits optional |
| `zslice(x,k)` <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> | The value at level number `k`, which may differ from point to point |
| `fndlvl(ta,273.15,lev=1000,lev=100)` | The level at which `ta` reaches 273.15. Before 1.0.17 write `ts*0+273.15` |
| `gint(x,z=1,z=10)` | Integral along any dimension: like `ave`, without dividing |

## Weather

| Function | Result |
| --- | --- |
| `mag(u,v)` | Wind speed |
| `hcurl(u,v)`, `hdivg(u,v)` | Vorticity and divergence |
| `esat(t)` <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> | Saturation vapor pressure in Pa, `t` in K; over water, ice, or by temperature |
| `qvsat(t,p)` <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> | Saturation mixing ratio, `p` in Pa |
| `tvrh2q(tv,rh)`, `tvrh2t(tv,rh)` | Mixing ratio and temperature from virtual temperature and relative humidity |

## Neighbors and grids

| Function | Result |
| --- | --- |
| `cdiff(ts,x)` | Difference of the two neighbors along `x`, `y`, `z`, or `t` |
| `smth9(x)` | Smoothed with nine points |
| `skip(x,2,2)` | Leaves out points, for arrows |
| `roll(x,5,x)` <span class="since" title="Only in opengrads-hpc, since this version">1.0.15+</span> | Moves a field by five columns, around the edge |
| `lterp(x.2,y)` | Interpolates `x.2` to the grid of `y` |
| `dimsize(x)` <span class="since" title="Only in opengrads-hpc, since this version">1.0.16+</span> | Number of grid points along `x`, `y`, `z`, `t`, or `e` |
| `grarea(x)` | Area of the grid boxes on a sphere of radius 1. Times `6.371e6*6.371e6` it is in m² |

## Conditions and missing values

| Function | Result |
| --- | --- |
| `maskout(x,m)` | `x` where `m` is 0 or more, missing elsewhere |
| `if(a>0,x,y)` | `x` where the condition holds, `y` elsewhere |
| `const(x,0,-u)` | 0 in place of missing values. `-a`: everywhere. Without: where there is data |
| `(a>5)&(b<3)`, `(a>5)\|(b<3)` | 1 where true, -1 where not, as `maskout` needs it. Each condition in parentheses |

## Correlation and regression

| Function | Result |
| --- | --- |
| `tcorr(s,x,t=1,t=120)`, `tregr(...)` | Correlation and regression over time of a series `s`, one value for each time, with `x` at every point |
| `scorr(a,b,g)`, `sregr(...)` | Correlation and regression of two fields over an area |
| `tmave(w,x,t=1,t=120)` | Time mean of `x` with the weights `w`, one value for each time. Times without a weight are left out |

## Stations

| Function | Result |
| --- | --- |
| `oacres(grid,stn,10,7,4,2)` | Grid from station data, by successive corrections |
| `oabin(grid,stn)` | Mean of the stations in each grid box. `-c` counts them |
| `gr2stn(grid,stn)` | Grid values at the places of the stations |
| `stnave(stn,t=1,t=8)`, `stnmin`, `stnmax` | Mean, minimum, maximum over time |
| `s2g1d(stn)` | A time series or profile of one station as a line |

## Mathematics

`abs`, `sqrt`, `exp`, `log`, `log10`, `sin`, `cos`, `tan`, `asin`, `acos`, `pow(x,2)`,
`atan2(y,x)`. Angles are in radians. `lon`, `lat`, and `lev` stand for the coordinates.
