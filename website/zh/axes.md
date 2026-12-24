# 標題、座標軸、地圖、多張圖

## 標題與軸標籤 {#titles-and-labels}

```grads
open model.ctl
set lat 34
set lon 60 240
set lev 1000 100
set gxout shaded
set grads off
set timelab off
set xlopts 1 5 0.16
set ylopts 1 5 0.16
set ylint 200
d ua
cbarn
set string 1 c 6
set strsiz 0.2
draw title Zonal wind at 34N [m/s]
draw ylab Pressure [hPa]
```

![座標字較大、有標題的剖面](img/axes-labels.webp){ width="640" loading=lazy }

| 設定 | 作用 |
| --- | --- |
| `draw title text` | 圖上方的標題。反斜線換行：`one\two` |
| `draw xlab text`, `draw ylab text` | 座標軸名稱 |
| `set grads off` | 不印左下角的 GrADS/COLA，只對下一張圖有效 |
| `set timelab off` | 不印右下角的時間，會一直有效 |
| `set xlopts 1 5 0.16` | X 軸標示：顏色、粗細、字的大小 |
| `set xlint 30`, `set ylint 200` | 標示的間隔 |
| `set xlevs 90 120 150` | 只標這些位置 |
| `set xlabs a \| b \| c` | 自訂文字，平均分布 |
| `set ylab %.1f` | 數字格式 |
| `set xlab off` | 這個軸不標 |
| `set grid off` | 不畫虛線格線。`horizontal`、`vertical` 只畫一種 |
| `set frame off` | 不畫外框 |

## 文字、線、方框 {#text-lines-and-boxes}

頁面上的位置以英寸計算，從左下角起算，橫式頁面是 11 × 8.5 英寸。要在地圖上標記某個地點，先查它在頁面上的位置：

```grads
open model.ctl
set lon 100 150
set lat 10 45
set gxout shaded
d ts-273.15
q w2xy 121.5 25
```

```text title="輸出"
X = 4.91667  Y = 3.75
```

```grads
set line 0
draw mark 3 4.92 3.75 0.2
set line 1 1 6
draw mark 2 4.92 3.75 0.2
set string 1 l 6
set strsiz 0.18
draw string 5.06 3.75 Taipei
```

![標出臺北的地圖](img/axes-mark.webp){ width="640" loading=lazy }

| 指令 | 畫什麼 |
| --- | --- |
| `draw string x y text` | 文字。先用 `set string 顏色 對齊 粗細 角度` 和 `set strsiz 大小` |
| `draw line x1 y1 x2 y2` | 線。先用 `set line 顏色 線型 粗細` |
| `draw rec x1 y1 x2 y2` | 方框；`recf` 是實心 |
| `draw mark type x y size` | 記號：1 十字、2 空心圓、3 實心圓、4 空心方、5 實心方 |

## 地圖 {#the-map}

<!-- grads: open model.ctl ; set lev 500 ; set gxout shaded -->

<div class="gallery" markdown>
<figure markdown>
![mres 和 hires 比預設的 lowres 精細](img/axes-hires.webp){ loading=lazy }
<figcaption markdown>
**Finer coastlines** `mres` 和 `hires` 比預設的 `lowres` 精細。

```grads
set lon 116 126
set lat 20 28
set mpdset hires
set map 1 1 6
d ta-273.15
```
</figcaption>
</figure>
<figure markdown>
![以北極為中心，sps 是南極](img/axes-polar.webp){ loading=lazy }
<figcaption markdown>
**Polar** 以北極為中心，`sps` 是南極。

```grads
set mproj nps
set lon 0 360
set lat 20 90
d zg
```
</figcaption>
</figure>
<figure markdown>
![一定要用這個範圍。另一種是 mollweide](img/axes-robinson.webp){ loading=lazy }
<figcaption markdown>
**Whole globe** 一定要用這個範圍。另一種是 `mollweide`。

```grads
set mproj robinson
set lon -180 180
set lat -90 90
d ta-273.15
```
</figcaption>
</figure>
<figure markdown>
![半個地球，寬 180 度](img/axes-orthogr.webp){ loading=lazy }
<figcaption markdown>
**From space** 半個地球，寬 180 度。

```grads
set mproj orthogr
set lon 30 210
set lat -90 90
d ta-273.15
```
</figcaption>
</figure>
</div>

| 設定 | 作用 |
| --- | --- |
| `set mpdset hires` | 海岸線資料，會一直有效 |
| `set map 15 1 3` | 海岸線的顏色、線型、粗細 |
| `set mpt 1 off` | 不畫某一種線：0 海岸、1 國界、2 美國州界 |
| `set mpdraw off` | 完全不畫地圖 |
| `set mproj scaled` | 填滿頁面，不維持地圖比例 |
| `basemap L 15` | 陸地塗 15 號色，`basemap O 15` 塗海洋。最後再畫 |

## 一頁多張圖 {#several-plots-on-a-page}

`subplot` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.9+</span> 會切割頁面：總共幾張、現在是第幾張、排成幾欄。`-rowmajor 1` 是一列一列排。要先設好範圍。

```grads
open model.ctl
set lon 60 180
set lat 0 60
set gxout shaded
subplot 4 1 2 -rowmajor 1
set lev 850
d ta-273.15
draw title 850 hPa
subplot 4 2 2 -rowmajor 1
set lev 700
d ta-273.15
draw title 700 hPa
subplot 4 3 2 -rowmajor 1
set lev 500
d ta-273.15
draw title 500 hPa
subplot 4 4 2 -rowmajor 1
set lev 200
d ta-273.15
draw title 200 hPa
```

![一頁四張地圖](img/axes-panels.webp){ width="640" loading=lazy }

自己切割時，`set vpage` 把頁面的一部分當成一整頁，`set parea` 設定圖框的位置：

```grads
open model.ctl
set vpage 0 5.5 0 8.5
set gxout shaded
set lev 850
d ta
set vpage 5.5 11 0 8.5
set lev 200
d ta
set vpage off
draw string 4 7.2 Two pages side by side
```
