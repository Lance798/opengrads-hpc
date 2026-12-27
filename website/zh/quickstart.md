# 五分鐘畫出第一張圖

這裡的每個指令都可以照著試。先下載[範例資料](samples.zip)（3 MB），解開後在那個資料夾啟動 GrADS：

```bash
unzip samples.zip
cd opengrads-samples
opengrads -l
```

`-l` 是橫式頁面，`-p` 是直式。在 `ga->` 提示符號後，一行打一個指令。除了檔名以外，大小寫都一樣。

## 畫一張地圖 {#a-map}

```grads
open model.ctl
d ts
```

![全球地面溫度等值線](img/quickstart-first.webp){ width="640" loading=lazy }

這些頁面上的圖都省略了角落的 GrADS 標記和時間，作法是 `set grads off` 和 `set timelab off`。

`d` 是 `display` 的簡寫，畫什麼取決於目前設定的範圍、層次與時間。剛 `open` 之後是整張地圖、最低層、第一個時間。

## 填色、選範圍、加標題 {#colors-a-region-and-a-title}

`c` 清掉畫面。設定要寫在對應的 `d` 之前。

```grads
open model.ctl
c
set lon 60 180
set lat 0 60
set lev 500
set gxout shaded
d ta-273.15
cbarn
draw title Temperature at 500 hPa [C]
```

![亞洲溫度填色圖，附色標](img/quickstart-region.webp){ width="640" loading=lazy }

## 再疊一個變數 {#one-more-variable-on-top}

<!-- grads: set lon 60 180 ; set lat 0 60 ; set lev 500 ; set gxout shaded ; d ta-273.15 ; cbarn -->

```grads
open model.ctl
...
set gxout contour
set ccolor 1
set cint 60
d zg
```

![溫度填色圖上疊黑色高度等值線](img/quickstart-overlay.webp){ width="640" loading=lazy }

中間沒有 `c`，下一個 `d` 就會疊上去。畫錯了可以用 `undo` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.8+</span> 復原。

## 剖面與時間序列 {#a-profile-and-a-time-series}

哪個維度有範圍，就決定畫出哪種圖：地圖要有經度和緯度的範圍，垂直剖面要有高度的範圍。

```grads
open model.ctl
set lon 120
set lat 24
set lev 1000 100
d ta-273.15
```

![單點溫度隨氣壓的變化](img/quickstart-profile.webp){ width="420" loading=lazy }

## 存檔 {#save-it}

<!-- grads: skip -->

```grads
gxprint map.png white
gxprint map.pdf
gxprint map.png x1600 y1200 white
```

副檔名決定格式，`white` 是白底。詳見[存圖](save.md)。

## 命令列小技巧 {#good-to-know-at-the-prompt}

| 按鍵或指令 | 作用 |
| --- | --- |
| `Tab` | 補完指令、設定、變數和檔名 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.12+</span> |
| `↑` `↓` | 叫出舊指令；先打幾個字母，就只找開頭相同的 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.16+</span> |
| 貼上多行，再按 `Enter` | 依序執行每一行 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.18.1+</span> |
| `Ctrl-C` | 中斷正在做的事，不會離開 GrADS |
| `c`, `cc` | 清掉畫面。`cc` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> 會保留間隔和顏色給下一張 |
| `reset` | 所有設定回到預設，檔案不會關 |
| `reinit` | 連檔案一起關掉 |
| `q dims` | 顯示目前的範圍、層次、時間 |
| `q file` | 列出檔案裡的變數 |
| `q commands` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span> | 列出畫出目前這張圖最少需要的指令 |
| `help set clevs` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.18+</span> | 查用法，也可以 `help ave`、`help cbarn`、`help scripts` |
| `quit` | 離開 |
