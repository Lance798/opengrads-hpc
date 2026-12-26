# 風場：向量、風標、流線

風要給兩個分量，中間用分號隔開：`d ua;va`。畫成什麼樣子由 `set gxout` 決定。

## 箭頭 {#arrows}

```grads
open model.ctl
set lon 60 180
set lat 0 60
set lev 200
set gxout vector
d ua;va
```

![亞洲 200 hPa 風場的箭頭](img/vectors-arrows.webp){ width="640" loading=lazy }

圖下方的箭頭是比例尺：這個長度代表多少 m/s。

## 箭頭太密 {#fewer-arrows}

`skip(ua,2)` 讓兩個方向都每隔一點才畫，只要寫在其中一個分量就好。x 和 y 要不同時用 `skip(ua,4,2)`。

```grads
open model.ctl
set lev 850
set gxout vector
d skip(ua,3,2);va
```

![全球圖上較疏的箭頭](img/vectors-skip.webp){ width="640" loading=lazy }

## 箭頭長度 {#length-of-the-arrows}

`set arrscl 0.5 20` 表示 20 m/s 畫成 0.5 英寸。要比較兩張圖時一定要設，否則每張圖的比例都不同。

```grads
open model.ctl
set lon 60 180
set lat 0 60
set lev 850
set gxout vector
set arrscl 0.5 20
set arrowhead 0.08
set ccolor 4
set cthick 6
d ua;va
```

![固定比例的藍色粗箭頭](img/vectors-scale.webp){ width="640" loading=lazy }

| 設定 | 作用 |
| --- | --- |
| `set arrscl 0.5 20` | 20 m/s 畫 0.5 英寸。只寫 `set arrscl 0.3` 時所有箭頭一樣長 |
| `set arrowhead 0.08` | 箭頭頭部大小（英寸）。0 是不畫，負數（如 -0.3）表示占箭身長度的比例 |
| `set arrlab off` | 不畫下方的比例尺 |
| `set ccolor 4` | 全部同一種顏色 |
| `set cthick 6` | 線的粗細 |

## 依風速上色 {#color-by-speed}

第三個變數決定箭頭的顏色，可以是任何變數，例如風速或溫度。

```grads
open model.ctl
set lon 60 180
set lat 0 60
set lev 200
set gxout vector
set clevs 10 20 30 40 50 60
d ua;va;mag(ua,va)
cbarn
```

![依風速上色的箭頭，附色標](img/vectors-speed.webp){ width="640" loading=lazy }

## 疊在填色圖上 {#arrows-over-colors}

後畫的會蓋在上面。先畫填色，再用一種深色畫箭頭。

```grads
open model.ctl
set lon 60 180
set lat 0 60
set lev 850
set gxout shaded
d hus*1000
cbarn
set gxout vector
set ccolor 1
set arrscl 0.5 20
set arrlab off
d ua;va
draw title Specific humidity [g/kg] and wind, 850 hPa
```

![比濕填色疊上風的箭頭](img/vectors-over.webp){ width="640" loading=lazy }

## 風標 {#wind-barbs}

風標的單位是 knot：長線 10、短線 5、三角形 50。m/s 要乘以 1.944。

```grads
open model.ctl
set lon 90 150
set lat 10 50
set lev 500
set gxout barb
set digsiz 0.06
set barbopts filled
d ua*1.944;va*1.944
```

![東亞 500 hPa 的風標](img/vectors-barbs.webp){ width="640" loading=lazy }

`set digsiz` 控制風標長度。南半球的羽會在另一側；`set hempref nhem` 讓全部照北半球畫。

## 流線 {#streamlines}

```grads
open model.ctl
set lon 60 180
set lat 0 60
set lev 200
set gxout stream
set strmden 6
d ua;va;mag(ua,va)
cbarn
```

![依風速上色的流線](img/vectors-stream.webp){ width="640" loading=lazy }

`set strmden` 從 1（很疏）到 10（很密）。第三個變數可省略，用來上色，和箭頭一樣。

## 垂直剖面裡的風 {#in-a-vertical-section}

剖面的兩個軸單位不同，箭頭只代表圖上看起來的方向。把垂直風速放大到看得清楚，並寫在標題裡。

```grads
open cloud.ctl
set t 4
set y 24
set z 1 40
set gxout shaded
set clevs 0.02 0.1 0.2 0.3 0.4 0.5
set ccols 0 11 5 13 3 10 7
d qc*1000
cbarn
set gxout vector
set ccolor 1
set arrscl 0.4 3
d skip(u*0,2,2);w
draw title Cloud water [g/kg] and vertical wind
```

![垂直剖面的雲水與垂直風](img/vectors-section.webp){ width="640" loading=lazy }
