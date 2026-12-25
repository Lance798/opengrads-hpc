# 平均

幾乎所有平均都用兩種函數完成。`ave` 沿一個維度平均：`d ave(ta,t=1,t=5)`。`aave` 對一塊區域平均：`d aave(ta,lon=100,lon=150,lat=0,lat=40)`。

| 平均 | 指令 | 先設定 |
| --- | --- | --- |
| 時間平均的平面圖 | `d ave(ts,t=1,t=5)` | `set t 1` |
| 沿經度（緯向平均） | `d ave(ua,lon=0,lon=355)` | `set lon 0` |
| 區域平均，一個數字 | `d aave(ts,g)` | 固定一個時間和層次 |
| 區域平均的剖面 | `d aave(ta,g)` | `set x 1`、`set y 1`、`set z 1 last` |
| 區域平均的時間序列 | `d aave(ts,g)` | `set x 1`、`set y 1`、`set t 1 last` |
| 垂直平均 | `d ave(ta,lev=850,lev=500)` | `set z 1` |

被平均的那個維度要固定成單一值，不要設成範圍，否則每一點都會重算同樣的結果。

## 時間平均 {#over-time}

```grads
open model.ctl
set t 1
set gxout shaded
d ave(ts,t=1,t=5)-273.15
cbarn
draw title Mean surface temperature of five days [C]
```

![平均地面溫度圖](img/averages-time.webp){ width="640" loading=lazy }

| 例子 | 結果 |
| --- | --- |
| `ave(ts,time=01jan1987,time=05jan1987)` | 用日期指定 |
| `ave(ts,t=1,t=last)` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span> | 全部時間 |
| `ave(ts,t=last-11,t=last)` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span> | 最後十二個 |
| `ave(ts,t=1,t=120,12)` | 每 12 個取一個：月資料的所有一月 |
| `ave(h,t=1,t=240,1dy)` | 每天同一個時刻 |
| `max(ts,t=1,t=5)`, `min(...)` | 最大與最小值 |
| `sum(pr,t=1,t=5)` | 總和 |

## 緯向平均 {#over-longitude}

```grads
open model.ctl
set lon 0
set lat -90 90
set lev 1000 100
set gxout shaded
d ave(ua,lon=0,lon=355)
cbarn
draw title Zonal mean wind [m/s]
```

![緯向平均風的緯度–高度剖面](img/averages-zonal.webp){ width="640" loading=lazy }

要寫 0 到 355，不是 360：每 5 度一格時，360 和 0 是同一點，會算兩次。

## 區域平均 {#over-an-area}

`g` 代表整個網格。`aave` 依網格面積加權（越靠近極區越小），`amean` 則每格一樣重。

```grads
open model.ctl
set lev 850
d aave(ta,g)
d aave(ta,lon=100,lon=150,lat=0,lat=40)
```

```text title="輸出"
Result value = 279.631 
Result value = 285.145
```

層次或時間設成範圍時，同一個指令就會畫出剖面或時間序列。所有檔案格式、任何算式裡都可以 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span>；其他版本的時間序列要在外面加 `tloop( )`。

```grads
open cloud.ctl
set x 1
set y 1
set z 1 last
set t 4
set ccolor 2
set cmark 0
d aave(th,g)
draw title Mean potential temperature [K]
```

![平均位溫剖面](img/averages-profile.webp){ width="420" loading=lazy }

## 減掉平均之後 {#what-is-left-without-the-mean}

在同一個指令裡減掉平均就好 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span>。下面是東西向剖面的位溫，減掉每一層的平均：

```grads
open cloud.ctl
set t 4
set y 24
set z 1 30
color -0.6 0.6 0.1 -kind blue->white->red
d th-aave(th,g)
xcbar -edge triangle
draw title Potential temperature minus the mean of each level [K]
```

![位溫距平剖面](img/averages-anomaly.webp){ width="640" loading=lazy }

| 距平 | 指令 |
| --- | --- |
| 減掉緯向平均 | `d zg-ave(zg,lon=0,lon=355)` |
| 減掉時間平均 | `d zg-ave(zg,t=1,t=5)` |

## 氣候平均與距平 {#climate-and-anomaly}

氣候平均是所有一月的平均、所有二月的平均……。用 `define` 存起來，再用 `modify ... seasonal` 告訴 GrADS 它每年重複。

```grads
open monthly.ctl
set lon 0 355
set lat -90 90
set t 1 12
define clim=ave(sst,t+0,t=120,1yr)
modify clim seasonal
set lat -60 60
set time jan2015
color -2 2 0.5 -kind blue->white->red
d sst-clim
xcbar -edge triangle
draw title Anomaly in January 2015 [K]
```

![單月溫度距平圖](img/averages-climate.webp){ width="640" loading=lazy }

用同一個 `clim` 畫熱帶太平洋距平的時間序列：

```grads
c
set x 1
set y 1
set t 1 120
set gxout bar
set barbase 0
set ccolor 4
d aave(sst-clim,lon=190,lon=240,lat=-5,lat=5)
draw title Anomaly, 170W-120W, 5S-5N [K]
```

<!-- gallery: open monthly.ctl ; set t 1 12 ; define clim=ave(sst,t+0,t=120,1yr) ; modify clim seasonal -->

![2011 到 2020 年距平的長條圖](img/averages-index.webp){ width="640" loading=lazy }

## 滑動平均 {#running-mean}

範圍寫成相對於目前時間，例如 `t-6` 和 `t+6`，就會跟著移動，`tloop` 則讓它對每個時間各算一次。開頭和結尾幾個會是缺值。

```grads
open monthly.ctl
set x 1
set y 19
set t 1 120
set cmark 0
set vrange 298 304
set ccolor 15
d sst(lon=225)
set cmark 0
set ccolor 2
set cthick 8
d tloop(ave(sst(lon=225),t-6,t+6))
draw title Monthly values and running mean of 13 months
```

![灰色逐月值與紅色滑動平均](img/averages-running.webp){ width="640" loading=lazy }

## 只平均符合條件的地方 {#only-where-a-condition-holds}

`maskout(x,m)` 只保留 `m` 大於等於 0 的地方。下面是雲內的平均垂直風，以及有雲的面積比例：

```grads
open cloud.ctl
set x 1
set y 1
set z 24
set t 4
d aave(maskout(w,qc-1e-5),g)
d aave(if(qc>1e-5,1,0),g)*100
```

```text title="輸出"
Result value = 0.413298 
Result value = 11.0774
```

## 垂直平均 {#over-height}

氣壓座標，從地面到 500 hPa，依質量加權：

```grads
open model.ctl
set gxout shaded
d vint(ps,ta,500)/vint(ps,ta*0+1,500)-273.15
cbarn
draw title Mass-weighted mean temperature below 500 hPa [C]
```

![低對流層平均溫度圖](img/averages-column.webp){ width="640" loading=lazy }

`vint(ps,x,top)` 的氣壓單位是 hPa。高度座標（公尺）則用 `zint`：`zint(th*rho,0,1000)/zint(rho,0,1000)` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span>。

## 更快 {#faster}

計算較久時會用四個執行緒並顯示進度。`set threads 8` 用更多，`set threads 1` 只用一個（例如在共用的登入節點）。大範圍的平均剖面用 `d aave(th,g)` 或 `d ave(ave(th,x=1,x=nx),y=1,y=ny)`，每一層只會讀一次。
