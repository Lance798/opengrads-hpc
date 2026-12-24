# LWP and other calculations

Any expression works after `d`. To use a result again, give it a name with `define`:
`define wspd=mag(ua,va)`, or shorter `wspd=mag(ua,va)`. It is computed for the
region, levels, and times that are set at that moment.

## Liquid water path (LWP)

LWP is cloud water times air density, summed over height. With levels in metres,
`zint` <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> does the sum. `qc` in kg/kg and `rho` in kg/m³ give kg/m²; times
1000 it is g/m².

```grads
open cloud.ctl
set mpdraw off
set t 4
color 0 400 50 -kind white->(30,90,160)
d zint(qc*rho)*1000
xcbar -edge triangle
draw title LWP [g/m`a2`n]
```

![Map of the liquid water path of small clouds](img/recipes-lwp.webp){ width="640" loading=lazy }

| Situation | Command |
| --- | --- |
| Levels in metres, density in the file | `d zint(qc*rho)*1000` |
| Only from 500 to 1500 m | `d zint(qc*rho,500,1500)*1000` |
| Levels in hPa, surface pressure `ps` in hPa | `d vint(ps,qc,100)*1000` |
| Surface pressure in Pa | `d vint(ps/100,qc,100)*1000` |
| No density, but temperature and pressure (Pa) | `d zint(qc*p/(287*t))*1000` |
| Ice water path (IWP) | `d zint(qi*rho)*1000` |
| Rain water path (RWP) | `d zint(qr*rho)*1000` |

The mean LWP of the domain over time <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span>, and the cloud cover, taken as the part
with more than 5 g/m²:

```grads
open cloud.ctl
set x 1
set y 1
set t 1 last
d aave(zint(qc*rho),g)*1000
draw title Mean LWP [g/m`a2`n]
```

![Mean LWP during the hour](img/recipes-lwpt.webp){ width="640" loading=lazy }

```grads
open cloud.ctl
set t 4
define lwp=zint(qc*rho)*1000
d aave(if(lwp>5,1,0),g)*100
```

```text title="Output"
Result value = 17.1587
```

## Column water vapor

```grads
open model.ctl
set lon 60 180
set lat -20 50
set gxout shaded
d vint(ps,hus,100)
cbarn
draw title Column water vapor [mm]
```

![Map of the column water vapor](img/recipes-cwv.webp){ width="640" loading=lazy }

1 kg/m² of water is a layer of 1 mm.

## Temperature, humidity, and wind

| What | Command | Units |
| --- | --- | --- |
| Celsius | `d ta-273.15` | `ta` in K |
| Rain per day | `d pr*86400` | from kg/m²/s to mm/day |
| Potential temperature | `d ta*pow(1000/lev,0.286)` | `lev` in hPa |
| Temperature from potential temperature | `d th*pow(p/100000,0.286)` | `p` in Pa |
| Relative humidity <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> | `d hus/qvsat(ta,lev*100)*100` | % |
| Saturation vapor pressure <span class="since" title="Only in opengrads-hpc, since this version">1.0.13+</span> | `d esat(ta)` | Pa |
| Virtual temperature | `d ta*(1+0.61*hus)` | K |
| Wind speed | `d mag(ua,va)` | m/s |
| Wind direction | `define a=atan2(-ua,-va)*57.2958` ; `d if(a<0,a+360,a)` | degrees, where it comes from |
| Vorticity | `d hcurl(ua,va)*1e5` | 10⁻⁵ s⁻¹ |
| Divergence | `d hdivg(ua,va)*1e5` | 10⁻⁵ s⁻¹ |
| Wind shear 200-850 hPa | `d mag(ua(lev=200)-ua(lev=850),va(lev=200)-va(lev=850))` | m/s |
| Thickness | `d zg(lev=500)-zg(lev=850)` | m |

```grads
open model.ctl
set lon 60 180
set lat 0 60
set lev 500
color -8 8 1 -kind blue->white->red
d hcurl(ua,va)*1e5
xcbar -edge triangle
set gxout contour
set ccolor 1
set cint 60
d zg
draw title Vorticity [10`a-5`n s`a-1`n] and height at 500 hPa
```

![Vorticity in colors with height contours](img/recipes-vorticity.webp){ width="640" loading=lazy }

## Fluxes and variance

The turbulent flux is the mean of w'θ', where the prime is what is left without the
horizontal mean. As a profile <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span>:

```grads
open cloud.ctl
set t 4
set x 1
set y 1
set z 1 last
set cmark 0
set ccolor 2
set xlint 0.02
d aave(w*th,g)-aave(w,g)*aave(th,g)
draw title Turbulent heat flux [K m/s]
```

![Profile of the turbulent heat flux](img/recipes-flux.webp){ width="420" loading=lazy }

| What | Command |
| --- | --- |
| Variance of w | `d aave(w*w,g)-aave(w,g)*aave(w,g)` |
| Standard deviation over time | `define m=ave(x,t=1,t=30)` ; `d sqrt(ave(pow(x-m,2),t=1,t=30))` |
| Correlation with a time series | `d tcorr(series,sst,t=1,t=120)`, as below |
| Correlation over an area | `d scorr(ua,va,g)` |

The first argument of `tcorr` is a series with one value for each time, for example
the mean of a region. This shows where the temperature varies with that of the
tropical Pacific:

```grads
open monthly.ctl
set t 1
set lat -60 60
color -1 1 0.2 -kind blue->white->red
d tcorr(aave(sst,lon=190,lon=240,lat=-5,lat=5),sst,t=1,t=120)
xcbar -edge triangle
draw title Correlation with the tropical Pacific
```

![Map of the correlation with the tropical Pacific](img/recipes-correlation.webp){ width="640" loading=lazy }

## Gradients and advection

`cdiff(ta,x)` is the difference between the neighbors on both sides. Divided by the
distance it is the gradient. Temperature advection in K per day:

```grads
open model.ctl
set lon 60 180
set lat 10 60
set lev 500
define r=6.371e6*3.14159/180
define tx=cdiff(ta,x)/(cdiff(lon,x)*r*cos(lat*3.14159/180))
define ty=cdiff(ta,y)/(cdiff(lat,y)*r)
color -16 16 2 -kind blue->white->red
d -(ua*tx+va*ty)*86400
xcbar -edge triangle
draw title Temperature advection at 500 hPa [K/day]
```

![Map of the temperature advection](img/recipes-advection.webp){ width="640" loading=lazy }

## Leave out, replace, compare

| What | Command |
| --- | --- |
| Only where it rains more than 1 mm | `d maskout(ts,pr*86400-1)` |
| One value or another | `d if(ts>273.15,1,0)` |
| Missing values as 0 | `d const(ta,0,-u)` |
| Difference of two files | `d ta.2-ta.1` |
| The same, on different grids | `d lterp(ta.2,ta.1)-ta.1` |
| Difference in percent | `d 100*(pr.2-pr.1)/pr.1` |
| Smooth a field | `d smth9(ta)` |
| Values at a height of 1500 m | `run` a script with `zinterp(ta,zg,1500)`, see [Scripts](scripts.md) |
