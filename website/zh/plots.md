# 圖的種類

`set gxout` 決定接下來的 `d` 畫成什麼，設定後一直有效，直到再改。能畫哪些圖取決於有幾個維度在變化：兩個是平面圖或剖面，一個是折線圖。見[範圍、層次與時間](dimensions.md)。

## 平面圖與剖面 {#maps-and-sections}

<!-- grads: open model.ctl ; set lon 60 180 ; set lat 0 60 ; set lev 500 -->

<div class="gallery" markdown>
<figure markdown>
![等值線，預設值](img/plots-contour.webp){ loading=lazy }
<figcaption markdown>
**Contour** 等值線，預設值。

```grads
set gxout contour
d zg
```
</figcaption>
</figure>
<figure markdown>
![填色等值線](img/plots-shaded.webp){ loading=lazy }
<figcaption markdown>
**Shaded** 填色等值線。

```grads
set gxout shaded
d ta-273.15
cbarn
```
</figcaption>
</figure>
<figure markdown>
![每個網格塗一種顏色，不做平滑，看得到原始資料](img/plots-grfill.webp){ loading=lazy }
<figcaption markdown>
**Grid boxes** 每個網格塗一種顏色，不做平滑，看得到原始資料。

```grads
set gxout grfill
d ta-273.15
cbarn
```
</figcaption>
</figure>
<figure markdown>
![兩種疊在一起](img/plots-both.webp){ loading=lazy }
<figcaption markdown>
**Both** 兩種疊在一起。

```grads
set gxout shaded
d ta-273.15
cbarn
set gxout contour
set ccolor 1
d zg
```
</figcaption>
</figure>
<figure markdown>
![直接寫出數值。set dignum 1 顯示一位小數](img/plots-grid.webp){ loading=lazy }
<figcaption markdown>
**Numbers** 直接寫出數值。`set dignum 1` 顯示一位小數。

```grads
set lon 102.5 137.5
set lat 10 42
set digsiz 0.12
set gxout grid
d ta-273.15
```
</figcaption>
</figure>
<figure markdown>
![只替指定的整數值上色，適合土地利用這類分類資料](img/plots-fgrid.webp){ loading=lazy }
<figcaption markdown>
**Chosen values** 只替指定的整數值上色，適合土地利用這類分類資料。

```grads
set gxout fgrid
set fgvals -10 4 -9 5 -8 11 -7 3 -6 7 -5 8
d ta-273.15
```
</figcaption>
</figure>
</div>

`shaded` 就是 `shade2`。網格很細時，`grfill` 比較快，存成 PDF 或 SVG 的檔案也比較小。

## 兩個變數 {#two-variables}

<!-- grads: open model.ctl ; set lon 60 180 ; set lat 0 60 ; set lev 500 -->

<div class="gallery" markdown>
<figure markdown>
![詳見[風場](vectors.md)](img/plots-vector.webp){ loading=lazy }
<figcaption markdown>
**Arrows** 詳見[風場](vectors.md)。

```grads
set gxout vector
d ua;va
```
</figcaption>
</figure>
<figure markdown>
![單位要用 knot](img/plots-barb.webp){ loading=lazy }
<figcaption markdown>
**Barbs** 單位要用 knot。

```grads
set gxout barb
d ua*1.944;va*1.944
```
</figcaption>
</figure>
<figure markdown>
![用 set strmden 調整疏密](img/plots-stream.webp){ loading=lazy }
<figcaption markdown>
**Streamlines** 用 `set strmden` 調整疏密。

```grads
set gxout stream
d ua;va
```
</figcaption>
</figure>
<figure markdown>
![每個格點畫一點](img/plots-scatter.webp){ loading=lazy }
<figcaption markdown>
**Scatter** 每個格點畫一點。

```grads
set gxout scatter
set cmark 3
set digsiz 0.1
d ta-273.15;zg
```
</figcaption>
</figure>
</div>

## 折線 {#lines}

<!-- grads: open model.ctl ; set lon 120 ; set lat 24 -->

<div class="gallery" markdown>
<figure markdown>
![只有一個維度變化時的預設](img/plots-line.webp){ loading=lazy }
<figcaption markdown>
**Line** 只有一個維度變化時的預設。

```grads
set lon 0 355
set lev 500
d zg
```
</figcaption>
</figure>
<figure markdown>
![適合雨量。set bargap 30 讓長條之間留 30% 空隙](img/plots-bar.webp){ loading=lazy }
<figcaption markdown>
**Bars** 適合雨量。`set bargap 30` 讓長條之間留 30% 空隙。

```grads
set lon 90 180
set gxout bar
set bargap 30
set vrange 0 16
set ccolor 4
d pr*86400
```
</figcaption>
</figure>
<figure markdown>
![從一個值畫到另一個值](img/plots-errbar.webp){ loading=lazy }
<figcaption markdown>
**Range** 從一個值畫到另一個值。

```grads
set lon 90 180
set lev 850
set gxout errbar
d min(ta,t=1,t=5);max(ta,t=1,t=5)
```
</figcaption>
</figure>
<figure markdown>
![兩條線之間塗色](img/plots-linefill.webp){ loading=lazy }
<figcaption markdown>
**Filled range** 兩條線之間塗色。

```grads
set lon 90 180
set lev 850
set gxout linefill
set lfcols 5 5
d min(ta,t=1,t=5);max(ta,t=1,t=5)
```
</figcaption>
</figure>
</div>

顏色、記號、座標軸和多條線的畫法，見[折線圖、剖面與時間序列](lines.md)。

## 不畫圖，要數字或檔案 {#numbers-and-files-instead-of-a-plot}

| 設定 | `d` 會做什麼 |
| --- | --- |
| `set gxout stat` | 印出最小、最大、平均等統計 |
| `set gxout print` | 印出每個數值。`set prnopts %.3f 8 1` 設定格式和每行幾個 |
| `set gxout fwrite` | 以二進位寫到 `set fwrite name.dat` 指定的檔案，用 `disable fwrite` 關檔 |
| `set gxout geotiff` | 寫成 GeoTIFF，用 `set geotiff name` 命名 |
| `set gxout kml` | 寫成 Google Earth 用的 KML，用 `set kml name` 命名 |
| `set gxout shp` | 寫成 shapefile，用 `set shp name` 命名 |

```grads
open model.ctl
set lev 500
set gxout stat
d ta-273.15
```

```text title="輸出"
Undef count = 3  Valid count = 3355
Min, Max = -46.2315 -3.23151
```

最後一行的第一個數字是平均值（總和除以個數），沒有依面積加權。要加權請看 [平均](averages.md)。

## 測站資料 {#station-data}

數值、風標和測站填圖見[測站資料](stations.md)。
