# 顏色與間隔

不設定時，GrADS 會依資料自動決定間隔，並用 13 種彩虹色。這一頁的設定除非另外說明，都只對下一個 `d` 有效，`c` 之後要重設。`cc` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> 清掉畫面但保留這些設定。

## 指定間隔 {#choose-the-levels}

```grads
open model.ctl
set lon 60 180
set lat 0 60
set lev 500
set gxout shaded
set cint 5
d ta-273.15
cbarn
```

![每 5 度一個間隔的溫度](img/colors-cint.webp){ width="640" loading=lazy }

| 設定 | 作用 |
| --- | --- |
| `set cint 5` | 每 5 一個間隔 |
| `set clevs -30 -20 -10 0` | 只用這些值，不必等距 |
| `set cmin 0`, `set cmax 30` | 低於或高於這個值就不畫 |
| `set rbrange 0 30` | 讓顏色對應 0 到 30，兩張圖的顏色才能比較 |
| `set black -1 1` | 只對等值線有效：-1 到 1 之間不畫 |

## 指定顏色 {#choose-the-colors}

`set ccols` 的顏色數要比間隔值多一個，第一個是低於第一個間隔值的顏色。下面的例子畫雨量，1 mm 以下不塗色。

```grads
open model.ctl
set lon 60 180
set lat -20 50
set gxout shaded
set clevs 1 5 10 20 30
set ccols 0 5 11 4 9 6
d pr*86400
cbarn
draw title Precipitation [mm/day]
```

![自訂間隔與顏色的雨量圖](img/colors-ccols.webp){ width="640" loading=lazy }

這些數字是 GrADS 內建的顏色：

<!-- grads: keep -->

![16 種顏色和編號](img/colors-table.webp){ width="560" loading=lazy }

## 用名稱選顏色 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> {#colors-by-name data-toc-label="用名稱選顏色"}

`color` 一個指令就設好間隔和顏色：最小值、最大值、間隔，再加上要經過的顏色。`xcbar` 畫出對應的色標。

```grads
open model.ctl
set lev 200
color -60 60 10 -kind blue->white->red
d ua
xcbar -line on -edge triangle
draw title Zonal wind at 200 hPa [m/s]
```

![由藍到白到紅的緯向風](img/colors-named.webp){ width="640" loading=lazy }

| 例子 | 結果 |
| --- | --- |
| `color 0 50 5 -kind white->blue` | 由淺到深的單色 |
| `color 0 50 5 -kind white-(0)->blue->red` | 只有第一個間隔以下是白色 |
| `color -levs 0 1 2 5 10 20 -kind white->green->blue` | 不等距的間隔 |
| `color 0 50 5 -kind white->(30,90,160)` | 用 RGB 指定顏色 |
| `color 0 50 5 -kind white->blue -gxout grfill` | 改用網格塗色 |
| `xcbar 9.5 9.7 1 7.5 -dir v` | 自訂色標位置：左、右、下、上（英寸） |

## 自訂顏色 {#your-own-colors}

16 號以後可以自己定義。`set rgb` 會一直有效，直到離開 GrADS 或 `reinit`。第四個數字是透明度：0 完全透明，255 不透明。

```grads
open model.ctl
set lon 60 180
set lat 0 60
set gxout shaded
set lev 500
d ta-273.15
set rgb 20 0 0 0 90
set clevs 50
set ccols -1 20
d hus/qvsat(ta,50000)*100
draw title Temperature, in gray: humidity over 50%
```

![溫度圖上疊一層半透明灰色](img/colors-alpha.webp){ width="640" loading=lazy }

## 等值線的樣子 {#contour-lines}

```grads
open model.ctl
set lon 60 180
set lat 0 60
set lev 500
set gxout contour
set ccolor 4
set cthick 6
set cint 60
set clab off
d zg
set ccolor 2
set cstyle 2
set clevs 5700
set cthick 12
d zg
```

![藍色等值線加一條紅色粗虛線](img/colors-lines.webp){ width="640" loading=lazy }

| 設定 | 作用 |
| --- | --- |
| `set ccolor 4` | 單一顏色，也可以用 `rainbow` 或 `revrain` |
| `set cthick 6` | 粗細，1 到 12 |
| `set cstyle 2` | 1 實線、2 長虛線、3 短虛線、5 點線、0 不畫 |
| `set clab off` | 不標數值。`set clab %.1f` 設定數值格式 |
| `set clskip 2` | 每隔一條才標數值 |
| `set csmooth on` | 線條更平滑，會一直有效 |

## 色標 {#color-bars}

`cbarn` 替最後一張填色圖畫色標，自動放在下方或旁邊。`cbarn 0.8 1 10.2` 是縮成 0.8 倍、直式、中心在 x = 10.2 英寸的位置。
