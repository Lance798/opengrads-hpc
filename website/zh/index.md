# opengrads-hpc

opengrads-hpc 是用指令畫圖、分析天氣、氣候與模式資料的工具。它以 OpenGrADS 2.2.1 為基礎，ctl 檔、指令和腳本都和原本的 GrADS 相同，另外加上多核心計算、ADIOS2/BP5 讀取、在終端機直接看圖，並修正了一些會算錯的函數。

[開始使用](quickstart.md){ .md-button .md-button--primary } [圖庫](gallery.md){ .md-button } [安裝](install.md){ .md-button }

```grads
open model.ctl
set lon 60 180
set lat 0 60
set lev 500
set gxout shaded
d mag(ua,va)
cbarn
set gxout contour
set ccolor 1
set cint 60
d zg
draw title Wind speed [m/s] and height at 500 hPa
```

![風速填色疊高度等值線的地圖](img/index-first.webp){ width="640" loading=lazy }

每頁的指令都可以用[範例資料](samples.zip)直接執行。解壓縮後，在該資料夾啟動 `opengrads -l` 即可。<span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span> 這種標籤代表 OpenGrADS 沒有的功能，數字是 opengrads-hpc 從哪一版開始有。

## 想做什麼？ {#what-do-you-want-to-do}

<div class="cards" markdown>
<div markdown>
[![第一次畫圖](img/quickstart-overlay.webp){ loading=lazy }](quickstart.md)

**[第一次畫圖](quickstart.md)**<br>開檔、選範圍、畫圖、存檔。
</div>
<div markdown>
[![圖的種類](img/plots-shaded.webp){ loading=lazy }](plots.md)

**[圖的種類](plots.md)**<br>`set gxout` 的各種畫法，附圖。
</div>
<div markdown>
[![風場](img/vectors-arrows.webp){ loading=lazy }](vectors.md)

**[風場](vectors.md)**<br>箭頭、風標、流線：大小、疏密、顏色。
</div>
<div markdown>
[![顏色與間隔](img/colors-named.webp){ loading=lazy }](colors.md)

**[顏色與間隔](colors.md)**<br>色階、自訂顏色、色標。
</div>
<div markdown>
[![平均](img/averages-anomaly.webp){ loading=lazy }](averages.md)

**[平均](averages.md)**<br>時間、緯向、區域、垂直平均；距平與氣候值。
</div>
<div markdown>
[![LWP 與常用計算](img/recipes-lwp.webp){ loading=lazy style="object-position: 20% 84%" }](recipes.md)

**[LWP 與常用計算](recipes.md)**<br>雲水路徑、濕度、渦度、通量、平流。
</div>
<div markdown>
[![折線與剖面](img/lines-several.webp){ loading=lazy }](lines.md)

**[折線與剖面](lines.md)**<br>時間序列、垂直剖面、長條圖、圖例。
</div>
<div markdown>
[![腳本](img/scripts-panels.webp){ loading=lazy }](scripts.md)

**[腳本](scripts.md)**<br>迴圈、引數、多張圖、批次作業。
</div>
<div markdown>
[![測站資料](img/stations-barbs.webp){ loading=lazy }](stations.md)

**[測站資料](stations.md)**<br>數值、風標、時間序列、內插成網格。
</div>
</div>

用過 OpenGrADS 的話，[和 OpenGrADS 的差別](compare.md)列出了所有不同之處，以及從哪個版本開始有。
