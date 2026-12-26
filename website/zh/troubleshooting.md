# 疑難排解

## 沒有圖，或圖不對 {#no-picture-or-not-the-right-one}

| 看到的情形 | 怎麼辦 |
| --- | --- |
| 圖上寫 Entire Grid Undefined | 這個時間、層次或位置沒有資料。用 `q dims` 看目前的設定，用 `q file` 看檔案有什麼 |
| 出現 Constant field | 每一點都一樣，例如沒有雲的高度的雲水。換一層或換個時間 |
| 只印出 Result value = 283.5 | 經緯度、層次、時間都固定成一個值了。讓其中一個變成範圍：`set lon 100 150` |
| Too many varying dimensions | 同時有三個以上的範圍。固定其中一個：`set z 1` |
| 存檔的背景是黑色 | `gxprint plot.png white` |
| 新圖疊在舊圖上 | 先用 `c` 清掉 |
| 上一張圖的顏色或間隔不見了 | `c` 會一起清掉。在 `d` 前重新設定，或改用 `cc` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> 清畫面 |
| `cbarn`、`xcbar` 說 No shading information | 前面要先畫一張填色圖：`set gxout shaded`，再 `d` |
| 地圖比例很怪，或沒有地圖 | `set mproj scaled` 會填滿圖框。也檢查座標是不是經緯度：`q ctlinfo` |

## 錯誤訊息 {#errors}

| 訊息 | 意思 |
| --- | --- |
| `'temp' not a variable or function name` | 用 `q file` 查名稱。ctl 檔裡 `=>` 左邊是檔案內的名稱，不是在 GrADS 用的 |
| `Can't open description file` | 檔案不在啟動 GrADS 的資料夾裡，請寫出路徑 |
| `X counts grid points`、`T counts its steps` | `sdfopen` 在檔案裡找不到看得懂的座標或日期，改用編號，見[沒有經緯度的檔案](data.md#files-without-coordinates) |
| `Incompatable grids` | 兩個場的網格不同。先內插：`lterp(a.2,b.1)` |
| `Attempt to set or modify varying dimension` | X 是範圍時不能寫 `ts(x=3)`。先固定：`set x 3` |
| `Cannot use an offset value with a varying dimension` | T 是範圍時不能直接寫 `t-1`。外面加 `tloop( )`，或先用 `define` |

## 數字不對 {#wrong-numbers}

| 看到的情形 | 檢查這裡 |
| --- | --- |
| 圖上出現 1e20、-999 這種數字 | 不知道缺值是多少。在 ctl 檔寫 `undef -999`，或遮掉：`d maskout(x,x+900)` |
| 南北顛倒 | 在 ctl 檔加 `options yrev` |
| 畫出來是一片雜訊 | 位元組順序或 Fortran 記錄的問題：`options big_endian`、`options sequential` |
| 平均值和 Python 不同 | `aave` 依面積加權，`np.mean` 不會。`amean(x,g)` 依度數加權，`asumg` 只是相加 |
| 新舊版本結果不同 | 見[修正了什麼](compare.md) |

## 很慢 {#slow}

| 慢的地方 | 改快的方法 |
| --- | --- |
| 很多時間的平均 | `set threads 8`，或 `opengrads -j 8` |
| 好幾張圖用到同一個計算 | 先 `define` 一次 |
| 幾百萬格點的等值線 | `set gxout grfill` |
| 用 `ssh -X` 時什麼都慢 | 改用[終端機看圖](terminal.md) |

指令跑完後打 `q performance` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.16+</span> 可以看時間花在哪裡。跑太久就按 ++ctrl+c++ 停掉。

## 回報問題 {#report-a-problem}

到 [Issues](https://github.com/Lance798/opengrads-hpc/issues) 回報，附上指令、錯誤訊息和 `q config` 的內容。能附一個會出問題的小檔案最好。
