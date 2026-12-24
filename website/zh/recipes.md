# LWP 與常用計算

`d` 後面可以是任何算式。結果要重複使用時，用 `define` 取個名字：`define wspd=mag(ua,va)`，或簡寫 `wspd=mag(ua,va)`。它只會算當下設定的範圍、層次與時間。

## 雲水路徑（LWP） {#liquid-water-path-lwp}

LWP 是雲水乘上空氣密度，再對高度積分。高度座標（公尺）用 `zint` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> 積分。`qc` 用 kg/kg、`rho` 用 kg/m³ 時，結果是 kg/m²，乘 1000 就是 g/m²。

```grads
open cloud.ctl
set mpdraw off
set t 4
color 0 400 50 -kind white->(30,90,160)
d zint(qc*rho)*1000
xcbar -edge triangle
draw title LWP [g/m`a2`n]
```

![小積雲的 LWP 平面圖](img/recipes-lwp.webp){ width="640" loading=lazy }

| 情況 | 指令 |
| --- | --- |
| 高度座標，檔案裡有密度 | `d zint(qc*rho)*1000` |
| 只算 500 到 1500 m | `d zint(qc*rho,500,1500)*1000` |
| 氣壓座標，`ps` 單位 hPa | `d vint(ps,qc,100)*1000` |
| `ps` 單位是 Pa | `d vint(ps/100,qc,100)*1000` |
| 沒有密度，有溫度和氣壓（Pa） | `d zint(qc*p/(287*t))*1000` |
| 冰水路徑（IWP） | `d zint(qi*rho)*1000` |
| 雨水路徑（RWP） | `d zint(qr*rho)*1000` |

整個範圍的平均 LWP 隨時間的變化 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span>，以及雲覆蓋率（LWP 大於 5 g/m² 的比例）：

```grads
open cloud.ctl
set x 1
set y 1
set t 1 last
d aave(zint(qc*rho),g)*1000
draw title Mean LWP [g/m`a2`n]
```

![一小時內平均 LWP 的變化](img/recipes-lwpt.webp){ width="640" loading=lazy }

```grads
open cloud.ctl
set t 4
define lwp=zint(qc*rho)*1000
d aave(if(lwp>5,1,0),g)*100
```

```text title="輸出"
Result value = 17.1587
```

## 整層水氣量 {#column-water-vapor}

```grads
open model.ctl
set lon 60 180
set lat -20 50
set gxout shaded
d vint(ps,hus,100)
cbarn
draw title Column water vapor [mm]
```

![整層水氣量平面圖](img/recipes-cwv.webp){ width="640" loading=lazy }

1 kg/m² 的水就是 1 mm 厚的一層水。

## 溫度、濕度與風 {#temperature-humidity-and-wind}

| 變數 | 指令 | 單位 |
| --- | --- | --- |
| 攝氏 | `d ta-273.15` | `ta` 用 K |
| 日雨量 | `d pr*86400` | kg/m²/s 換成 mm/day |
| 位溫 | `d ta*pow(1000/lev,0.286)` | `lev` 用 hPa |
| 由位溫算溫度 | `d th*pow(p/100000,0.286)` | `p` 用 Pa |
| 相對濕度 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> | `d hus/qvsat(ta,lev*100)*100` | % |
| 飽和水氣壓 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> | `d esat(ta)` | Pa |
| 虛溫 | `d ta*(1+0.61*hus)` | K |
| 風速 | `d mag(ua,va)` | m/s |
| 風向 | `define a=atan2(-ua,-va)*57.2958` ; `d if(a<0,a+360,a)` | 度，風的來向 |
| 渦度 | `d hcurl(ua,va)*1e5` | 10⁻⁵ s⁻¹ |
| 輻散 | `d hdivg(ua,va)*1e5` | 10⁻⁵ s⁻¹ |
| 200–850 hPa 風切 | `d mag(ua(lev=200)-ua(lev=850),va(lev=200)-va(lev=850))` | m/s |
| 厚度 | `d zg(lev=500)-zg(lev=850)` | m |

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

![渦度填色疊高度等值線](img/recipes-vorticity.webp){ width="640" loading=lazy }

## 通量與變異數 {#fluxes-and-variance}

紊流通量是 w'θ' 的平均，撇號代表減掉水平平均後剩下的部分。畫成剖面 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span>：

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

![紊流熱通量剖面](img/recipes-flux.webp){ width="420" loading=lazy }

| 變數 | 指令 |
| --- | --- |
| w 的變異數 | `d aave(w*w,g)-aave(w,g)*aave(w,g)` |
| 時間上的標準差 | `define m=ave(x,t=1,t=30)` ; `d sqrt(ave(pow(x-m,2),t=1,t=30))` |
| 和時間序列的相關 | `d tcorr(series,sst,t=1,t=120)`，見下方例子 |
| 空間相關 | `d scorr(ua,va,g)` |

`tcorr` 的第一個引數是每個時間一個值的序列，例如某個區域的平均。下圖是各地溫度和熱帶太平洋溫度的時間相關：

```grads
open monthly.ctl
set t 1
set lat -60 60
color -1 1 0.2 -kind blue->white->red
d tcorr(aave(sst,lon=190,lon=240,lat=-5,lat=5),sst,t=1,t=120)
xcbar -edge triangle
draw title Correlation with the tropical Pacific
```

![和熱帶太平洋的相關圖](img/recipes-correlation.webp){ width="640" loading=lazy }

## 梯度與平流 {#gradients-and-advection}

`cdiff(ta,x)` 是左右兩個鄰點的差，除以距離就是梯度。溫度平流（K/day）：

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

![溫度平流圖](img/recipes-advection.webp){ width="640" loading=lazy }

## 遮罩、取代、比較 {#leave-out-replace-compare}

| 目的 | 指令 |
| --- | --- |
| 只留雨量大於 1 mm 的地方 | `d maskout(ts,pr*86400-1)` |
| 依條件取值 | `d if(ts>273.15,1,0)` |
| 缺值當成 0 | `d const(ta,0,-u)` |
| 兩個檔案的差 | `d ta.2-ta.1` |
| 網格不同時 | `d lterp(ta.2,ta.1)-ta.1` |
| 百分比差異 | `d 100*(pr.2-pr.1)/pr.1` |
| 平滑 | `d smth9(ta)` |
| 內插到 1500 m 高 | 在腳本裡用 `zinterp(ta,zg,1500)`，見[腳本](scripts.md) |
