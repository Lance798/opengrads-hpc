# 存圖

`gxprint` 把畫面上的圖存成檔案，副檔名決定格式。

```grads
open model.ctl
set gxout shaded
d ts
gxprint map.png white
gxprint map.png x1600 y1200 white
gxprint map.pdf white
gxprint map.svg transparent
```

```text title="輸出"
Created PNG file map.png
Created PNG file map.png
Created PDF file map.pdf
Created SVG file map.svg
```

| 格式 | 適合 |
| --- | --- |
| `.png` | 簡報、網頁、快速查看 |
| `.pdf` | 論文。放大不會模糊，文字仍是文字 |
| `.svg` | 用 Inkscape 或 Illustrator 修圖 |
| `.eps`, `.ps` | 較舊的 LaTeX 或期刊 |
| `.gs` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span> | 畫出這張圖的指令，存成腳本 |

| 選項 | 作用 |
| --- | --- |
| `white`, `black` | 背景顏色。不寫就和畫面一樣 |
| `transparent` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.16+</span> | 沒有背景 |
| `x1600 y1200` | PNG 的像素大小。只給其中一個也可以 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.19+</span> |
| `-t 0` | 把 0 號色變透明，不論出現在哪裡 |
| `-b photo.png` | 在圖的後面放一張圖片 |
| `-e 0.2` | 向量格式的邊界寬度（英寸） |

`printim map.png x1600 y1200 white` 是較舊的 PNG 指令，效果相同。

## 大小與清晰度 {#how-large-and-how-sharp}

橫式頁面是 11 × 8.5 英寸，所以 `x3300 y2550` 就是 300 dpi，線條和文字會跟著放大。要更粗的線、更大的字，畫圖前先設 `set cthick`、`set xlopts`、`set strsiz`，見[標題、座標軸、地圖、多張圖](axes.md)。

## 不開視窗 {#without-a-window}

批次模式不會在螢幕上畫圖，但存圖照常：

```bash
opengrads -blc "run map.gs"
```

`-b` 是批次，`-l` 是橫式，`-c` 是第一個指令。腳本最後要加 `quit`。詳見[大量出圖與批次作業](batch.md)。

## 取回畫圖的指令 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span> {#the-commands-of-a-picture data-toc-label="取回畫圖的指令"}

試了很多設定之後，`q commands` 會列出畫出目前這張圖最少需要哪些指令，`gxprint fig.gs` 則存成腳本：

<!-- grads: plain -->

```grads
open model.ctl
set gxout grfill
d ts
c
set lon 60 180
set lat 0 60
set gxout shaded
set cint 4
d ts-273.15
cbarn
q commands
```

```text title="輸出"
open model.ctl
set lon 60 180
set lat 0 60
set gxout shaded
set cint 4
d ts-273.15
cbarn
* These draw the same picture, and it takes all of them.
```
