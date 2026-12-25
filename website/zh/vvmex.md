# VVMex 輸出

[VVMex](https://github.com/Aaron-Hsieh-0129/VVMex) 是雲解析模式。這一頁整理跑完一個個案之後最常畫的圖。其他模式換掉變數名稱也能用。

圖來自真正的模擬。前半是 VVMex 的 `p3_bubble_shear` 個案，有垂直風切的對流風暴，512 個 500 公尺的網格、31 個時間。想照著畫，把 [vvmex-samples.zip](vvmex-samples.zip) 解壓縮，在那個資料夾執行 `opengrads -l`。畫自己的個案時，改成開啟自己的 `vvm.ctl`。

## 開啟輸出 {#open-a-run}

不管輸出是 HDF5、SST 還是 BP5，VVMex 都會在旁邊寫一個 `vvm.ctl`：

```grads
open storm/vvm.ctl
q file
```

| 變數 | 單位 | 說明 |
| --- | --- | --- |
| `th` | K | 位溫 |
| `qv` `qc` `qr` `qi` | kg/kg | 水氣、雲水、雨水、冰 |
| `u` `v` `w` | m/s | 風 |
| `precip_liq_surf` | kg/m²/s | 地面降雨，乘 3600 就是 mm/h |
| `thbar` `pibar` `rhobar` | K、1、kg/m³ | 只隨高度變化的位溫、Exner 函數、密度 |

`vvm.ctl` 裡的名稱一律小寫，最多 15 個字，所以 `precip_liq_surf_mass` 要用 `precip_liq_surf`，`Tg` 要用 `tg`。

## 雲的垂直剖面 {#clouds-in-a-section}

`vvm.ctl` 的橫軸單位是度，縱軸是公尺。用 `set xaxis` 和 `set yaxis` 可以標成公里：240 格、每格 500 公尺，就是 120 公里。

```grads
open storm/vvm.ctl
set mpdraw off
set y 1
set x 140 380
set lev 0 14000
set t 19
set parea 1 10.5 1.7 7.8
set xaxis 0 120 20
set yaxis 0 14 2
color -levs 0.01 0.5 1 2 3 4 6 8 -kind white->(150,200,245)->(20,60,160)
d qi*1000
xcbar 2 9.5 0.6 0.8 -edge triangle
set gxout contour
set clab off
set ccolor 3
set cthick 8
set clevs 0.1 1
d qc*1000
set ccolor 2
set cthick 8
set clevs 0.1 1
d qr*1000
set ccolor 15
set arrscl 0.4 20
set arrlab off
d skip(u,10,2);w
draw title Ice (shaded), cloud water (green), and rain (red) [g/kg]
draw xlab x [km]
draw ylab Height [km]
```

![風暴剖面：冰、雲水、雨水與風](img/vvmex-clouds.webp){ width="640" loading=lazy }

`set parea` 在下方多留空間，色標才不會蓋到橫軸的文字。

## 垂直風 {#vertical-wind}

間隔在 0 附近取密一點，弱風和強風就能在同一張圖看清楚。黑線是雲水加冰達到 0.01 g/kg 的位置。

```grads
open storm/vvm.ctl
set mpdraw off
set y 1
set x 140 380
set lev 0 14000
set t 19
set parea 1 10.5 1.7 7.8
set xaxis 0 120 20
set yaxis 0 14 2
color -levs -10 -5 -3 -2 -1 1 2 3 5 10 -kind blue->white->red
d w
xcbar 2 9.5 0.6 0.8 -edge triangle -line on
set gxout contour
set clab off
set ccolor 1
set cthick 8
set clevs 0.01
d (qc+qi)*1000
draw title Vertical wind [m/s] and the outline of the clouds
draw xlab x [km]
draw ylab Height [km]
```

![垂直風與雲的輪廓](img/vvmex-updraft.webp){ width="640" loading=lazy }

## 冷池 {#cold-pool}

`th-thbar` 是和初始時相比冷或暖了多少。風暴下方的空氣因為雨水蒸發而變冷。

```grads
open storm/vvm.ctl
set mpdraw off
set y 1
set x 200 300
set lev 0 3000
set t 16
set parea 1 10.5 1.7 7.8
set xaxis 0 50 10
set yaxis 0 3 0.5
color -5 5 1 -kind blue->white->red
d th-thbar
xcbar 2 9.5 0.6 0.8 -edge triangle -line on
set arrscl 0.4 15
set arrlab off
d skip(u,4,1);w
draw title Potential temperature minus that of the start [K], and wind
draw xlab x [km]
draw ylab Height [km]
```

![風暴下方的冷空氣與風](img/vvmex-coldpool.webp){ width="640" loading=lazy }

## 平均垂直分布 {#mean-profiles}

固定 x 和 y 之後，`aave(…,g)` 就是每一層的全域平均：

```grads
open storm/vvm.ctl
set x 1
set y 1
set lev 0 14000
set t 19
set yaxis 0 14 2
plot -v aave(qc,g)*1000 aave(qr,g)*1000 aave(qi,g)*1000 -t qc qr qi -c 3 2 4 -m 0 -k 8 -r 0 0.8
legend -xo 2.6
draw xlab Mean of the domain [g/kg]
draw ylab Height [km]
```

![雲水、雨水、冰的平均垂直分布](img/vvmex-profiles.webp){ width="640" loading=lazy }

質量通量只算上升（或下沉）超過 1 m/s 的地方：

```grads
open storm/vvm.ctl
set x 1
set y 1
set lev 0 14000
set t 19
set yaxis 0 14 2
set vrange -0.5 0.5
set cmark 0
set cthick 8
set ccolor 2
d aave(if(w>1,w,0)*rhobar,g)
set cmark 0
set cthick 8
set ccolor 4
d aave(if(w<-1,w,0)*rhobar,g)
draw title Mass flux: updrafts (red), downdrafts (blue)
draw xlab [kg/m`a2`n/s]
draw ylab Height [km]
```

![上升與下沉氣流的質量通量](img/vvmex-massflux.webp){ width="640" loading=lazy }

## 高度與時間 {#height-and-time}

同樣的平均，畫出所有時間。時間軸原本會標 `vvm.ctl` 裡的日期，用 `set xlabs` 換成分鐘。

```grads
open storm/vvm.ctl
set x 1
set y 1
set lev 0 14000
set t 1 last
set parea 1 10.5 1.7 7.8
set yaxis 0 14 2
set xlabs 0 | 30 | 60 | 90 | 120 | 150 | 180
color 0 0.8 0.1 -kind white->(150,200,245)->(20,60,160)
d aave(qi,g)*1000
xcbar 2 9.5 0.6 0.8 -edge triangle
set gxout contour
set clab off
set ccolor 2
set cthick 8
set clevs 0.03 0.06
d aave(qr,g)*1000
draw title Mean ice (shaded) and rain (red) [g/kg]
draw xlab Time [min]
draw ylab Height [km]
```

![平均的冰與雨隨時間和高度的變化](img/vvmex-timeheight.webp){ width="640" loading=lazy }

## 降雨的位置與時間 {#rain-along-x-and-time}

Hovmöller 圖可以看出風暴往哪裡移動。如果個案的 y 方向也有變化，就取 y 方向平均：`d ave(precip_liq_surf,y=1,y=last)*3600`。

```grads
open storm/vvm.ctl
set y 1
set x 1 512
set t 1 last
set parea 1 10.5 1.7 7.8
set xaxis 0 256 32
set ylabs 0 | 30 | 60 | 90 | 120 | 150 | 180
color -levs 1 2 5 10 20 30 50 -kind white->(120,200,255)->(0,90,220)->(255,210,0)->(230,40,30)
d precip_liq_surf*3600
xcbar 2 9.5 0.6 0.8 -edge triangle
draw title Rain [mm/h]
draw xlab x [km]
draw ylab Time [min]
```

![降雨隨位置與時間的變化](img/vvmex-hovmoller.webp){ width="640" loading=lazy }

## 降雨隨時間的變化 {#rain-over-time}

```grads
open storm/vvm.ctl
set x 1
set y 1
set t 1 last
set xlabs 0 | 30 | 60 | 90 | 120 | 150 | 180
set gxout bar
set bargap 20
set barbase 0
set vrange 0 2.5
set ccolor 4
d aave(precip_liq_surf,g)*3600
draw title Mean rain [mm/h]
draw xlab Time [min]
```

![全域平均降雨隨時間的變化](img/vvmex-series.webp){ width="640" loading=lazy }

## 風暴的動畫 {#a-movie-of-the-storm}

先把其中一個時間畫成想要的樣子，再輸入 `animate` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span>，所有圖層就會逐個時間重畫。`animate 3 last -mp4 storm white` 會存成影片，見[動畫](animation.md)。

```grads
open storm/vvm.ctl
set mpdraw off
set y 1
set x 100 420
set lev 0 14000
set t 19
set parea 1 10.5 1.7 7.8
set xaxis 0 160 20
set yaxis 0 14 2
color -levs 0.01 0.5 1 2 3 4 6 8 -kind white->(150,200,245)->(20,60,160)
d qi*1000
xcbar 2 9.5 0.6 0.8 -edge triangle
set gxout contour
set clab off
set ccolor 2
set cthick 8
set clevs 0.1 1
d qr*1000
draw title Ice (shaded) and rain [g/kg]
draw xlab x [km]
draw ylab Height [km]
animate 3 last
```

![風暴三小時的發展：冰與雨水](img/vvmex-movie.webp){ width="640" loading=lazy }

## 台灣：地形上的雲 {#taiwan-clouds-over-the-terrain}

從這裡開始是另一個個案 `taiwanvvm`：夏季的一天，當地時間 05:00 到 12:30，網格 4 公里，每 30 分鐘輸出一次。`vvm.ctl` 的日期固定是 1998 年 1 月 1 日，小時則是當地時間。

模式各層的高度固定，山會佔掉下面幾層。`topo` 是地面上第一層的編號，`zslice(lev,topo)` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> 就是它的高度。`set rgb` 的第四個數字是透明度，所以薄雲底下看得到地形。

```grads
open taiwan/vvm.ctl
set mpdset hires
set lon 119 123
set lat 21.5 25.8
set z 1
set xlint 1
set ylint 1
set t 16
color -levs 130 400 800 1200 1600 2000 2500 -kind (70,120,170)->(120,170,110)->(210,190,130)->(120,80,50)
d zslice(lev,topo)
set rgb 60 255 255 255 0
set rgb 61 255 255 255 80
set rgb 62 255 255 255 140
set rgb 63 255 255 255 200
set rgb 64 255 255 255 250
set clevs 0.02 0.05 0.1 0.3
set ccols 60 61 62 63 64
d zint((qc+qi)*rhobar)
draw title Clouds over the terrain
animate 6 last
```

![台灣山區上午的雲](img/vvmex-taiwan-clouds.webp){ width="640" loading=lazy }

## 台灣：近地面 {#taiwan-near-the-ground}

`u` 和 `v` 在網格的邊上，`vvmtopo topo` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.15+</span> 會算出它們在地面上的第一層：`topou` 和 `topov`。

```grads
open taiwan/vvm.ctl
set mpdset hires
set lon 119 123
set lat 21.5 25.8
set z 1
set xlint 1
set ylint 1
set t 16
color 14 32 2
d zslice(th*pibar,topo)-273.15
cbarn
vvmtopo topo
set arrscl 0.5 10
set cthick 6
d skip(zslice(u,topou),4,4);zslice(v,topov)
draw title Temperature [`ao`nC] and wind at the lowest level
```

![台灣近地面的溫度與風](img/vvmex-taiwan-wind.webp){ width="640" loading=lazy }

## 台灣：穿過山區的剖面 {#taiwan-through-the-mountains}

最後一個 `d` 把地面以下塗成灰色。

```grads
open taiwan/vvm.ctl
set mpdraw off
set t 16
set lat 24.5
set lon 120 122.2
set lev 0 14000
set parea 1 10.5 1.7 7.8
set xlint 0.5
set yaxis 0 14 2
color -levs 0.01 0.1 0.5 1 2 3 -kind white->(150,200,245)->(20,60,160)
d (qc+qi)*1000
xcbar 2 9.5 0.6 0.8 -edge triangle
set gxout contour
set clab off
set ccolor 2
set cthick 8
set clevs 0.1 1
d qr*1000
set ccolor 1
set arrscl 0.4 15
set arrlab off
d skip(u,2,2);w
set gxout grfill
set clevs -9999
set ccols 15 15
d maskout(lev,zslice(lev,topo)-lev-1)
draw title Cloud (shaded), rain (red) [g/kg], and wind at 24.5N
draw ylab Height [km]
```

![穿過山區積雨雲的剖面](img/vvmex-taiwan-section.webp){ width="640" loading=lazy }

## 台灣：累積雨量 {#taiwan-rain-so-far}

`precip_liq_surf` 是從上一次輸出到這一次的平均，乘上 1800 秒就是這 30 分鐘的雨量。

```grads
open taiwan/vvm.ctl
set mpdset hires
set lon 119 123
set lat 21.5 25.8
set z 1
set xlint 1
set ylint 1
set t 1
color -levs 1 2 5 10 20 30 40 -kind white->(120,200,255)->(0,90,220)->(255,210,0)->(230,40,30)
d sum(precip_liq_surf,t=1,t=last)*1800
cbarn
set gxout contour
set clab off
set ccolor 15
set clevs 1000 2000
d zslice(lev,topo)
draw title Rain until 12:30 [mm], and terrain
```

![台灣的累積雨量與地形](img/vvmex-taiwan-rain.webp){ width="640" loading=lazy }

## 台灣：地表熱通量 {#taiwan-heat-fluxes}

`hfx` 乘 1004、`le` 乘 2.5e6 就是 W/m²。VVMex 只有陸地有這些值，海面是 0，所以只留下中午有通量的格點來平均。

```grads
open taiwan/vvm.ctl
set z 1
set lon 121
set lat 23.5
set t 1 15
set xlabs 05 | 06 | 07 | 08 | 09 | 10 | 11 | 12
plot -v aave(maskout(hfx,abs(hfx(t=15))-0.001),g)*1004 aave(maskout(le,abs(hfx(t=15))-0.001),g)*2.5e6 -t Sensible Latent -c 2 4 -m 0 -k 8 -r 0 400
legend -xo 0.5
draw title Heat fluxes over land [W/m`a2`n]
draw xlab Local time
```

![上午陸地的可感熱與潛熱通量](img/vvmex-taiwan-fluxes.webp){ width="640" loading=lazy }

## 其他常用的量 {#other-quantities}

| 要看什麼 | 指令 | 單位 |
| --- | --- | --- |
| 溫度 | `d th*pibar` | K |
| 氣壓 | `d 1000*pow(pibar,3.5)` | hPa |
| 相對濕度 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> | `d qv/qvsat(th*pibar,1e5*pow(pibar,3.5))*100` | % |
| 雲水加冰的垂直累積量 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> | `d zint((qc+qi)*rhobar)` | kg/m² |
| 整層水氣量 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> | `d zint(qv*rhobar)` | mm |
| 每一層有雲的比例 | `d aave(if(qc+qi>1e-5,1,0),g)*100` | % |
| 紊流熱通量 | `d aave(w*th,g)-aave(w,g)*aave(th,g)` | K m/s |
| 累積雨量，每 360 秒輸出一次時 | `d sum(precip_liq_surf,t=1,t=last)*360` | mm |
| 兩個個案的差，兩個都要先開啟 | `d qi.2-qi.1` | kg/kg |
