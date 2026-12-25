# 設定總覽

全部都以 `set` 開頭。打完 `set` 加空白後按 `Tab` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.12+</span> 也會列出。出現 `SET error` 時什麼都不會改 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.18+</span>，並會顯示正確的寫法。

和單張圖有關的設定，多半在清掉畫面後失效；頁面、地圖、座標軸的設定則會保留到 `reset`。`reset settings` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.18+</span> 只把設定回到預設，不清掉畫面，適合一張接一張畫的腳本。

## 範圍 {#region}

| 設定 | 作用 |
| --- | --- |
| `set lon 100 150` | 經度，一個或兩個值。`lat`、`lev` 用法相同 |
| `set x 1 nx` | 格點編號。`y`、`z`、`t`、`e` 用法相同。可用名稱、`last` 和算式 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.16+</span> |
| `set time 00z01jan2024 00z05jan2024` | 日期 |
| `set ens name` | 用名稱選系集成員 |
| `set dfile 2` | 把第二個檔案設為預設 |

## 間隔與顏色 {#levels-and-colors}

| 設定 | 作用 |
| --- | --- |
| `set gxout shaded` | 圖的種類，見[圖的種類](plots.md) |
| `set cint 5` | 間隔 |
| `set clevs 0 1 2 5` | 直接指定間隔值 |
| `set ccols 0 5 4 9 6` | 對應的顏色，比間隔值多一個 |
| `set cmin 0`, `set cmax 30` | 最低與最高的間隔值 |
| `set black -1 1` | 這個範圍不畫等值線 |
| `set rbrange 0 30` | 彩虹色對應的數值範圍 |
| `set rbcols 9 4 3 7 2` | 用這些顏色取代彩虹色；`auto` 還原 |
| `set rgb 20 30 90 160 128` | 定義 20 號色：紅、綠、藍、不透明度（0 到 255） |
| `set tile 1 5 8 8 3 2` | 定義花紋：編號、種類、寬、高、粗細、顏色 |
| `set csmooth on` | 等值線更平滑。`linear` 只加密網格 |

## 線條與記號 {#lines-and-symbols}

| 設定 | 作用 |
| --- | --- |
| `set ccolor 4` | 線、等值線、箭頭的顏色。`rainbow`、`revrain` |
| `set cstyle 2` | 0 不畫、1 實線、2 長虛線、3 短虛線、4 長短虛線、5 點線、6 點虛線、7 兩點一虛線 |
| `set cthick 6` | 粗細，1 到 12 |
| `set lwid 13 9` | 把 13 號粗細定義成 9 點，可以比 12 更粗 |
| `set cmark 3` | 0 不畫、1 十字、2 空心圓、3 實心圓、4 空心方、5 實心方、6 X、7 菱形、8 三角形 |
| `set digsiz 0.1` | 記號、數字、風標的大小 |
| `set dignum 1` | 圖上數字的小數位數 |
| `set clab off` | 等值線的數值：`on`、`off`、`forced`、`masked` 或格式 |
| `set clopts 1 3 0.08` | 這些數值的顏色、粗細、大小 |
| `set clskip 2` | 每兩條標一次 |
| `set vrange 0 50` | 折線圖的數值範圍 |
| `set log1d logv` | 折線圖的對數座標：`logv`、`logh`、`loglog`、`off` |
| `set missconn on` | 線跨過缺值 |
| `set bargap 40`, `set barbase 0`, `set baropts outline` | 長條圖：間隙、起點、只畫外框 |
| `set lfcols 5 5` | `linefill` 上下方的顏色 |

## 風 {#wind}

| 設定 | 作用 |
| --- | --- |
| `set arrscl 0.5 20` | 箭頭：20 對應 0.5 英寸 |
| `set arrowhead 0.08` | 箭頭頭部大小 |
| `set arrlab off` | 不畫比例尺 |
| `set strmden 5` | 流線疏密：1 疏到 10 密 |
| `set barbopts filled` | 風標三角形實心，或 `outline` |
| `set hempref nhem` | 全部照北半球畫風標；`shem`、`auto` |

## 座標軸與文字 {#axes-and-labels}

| 設定 | 作用 |
| --- | --- |
| `set xlab off` | X 軸標示：`on`、`off` 或 `%.1f` 這類格式。`ylab` 相同 |
| `set xlint 30` | 標示間隔。`ylint` 相同 |
| `set xlevs 90 120 150` | 標在這些位置。`ylevs` 相同 |
| `set xlabs Mon \| Tue \| Wed` | 自訂文字。`ylabs` 相同 |
| `set xlopts 1 5 0.14` | 顏色、粗細、大小。`ylopts` 相同 |
| `set xlpos 0 t` | X 軸標在上方；`set ylpos 0 r` 標在右邊 |
| `set xaxis 0 24 3` | 座標改標別的數字：起、迄、間隔。`yaxis` 相同 |
| `set xflip on`, `set yflip on` | 座標軸反向 |
| `set xyrev on` | X 和 Y 對調 |
| `set zlog on` | 高度軸取對數 |
| `set coslat on` | 緯度依面積分配間距 |
| `set grid off` | 格線：`on`、`off`、`horizontal`、`vertical`，後面可接線型與顏色 |
| `set frame off` | 外框：`on`、`off`、`circle` |
| `set annot 1 6` | 外框和座標軸的顏色、粗細 |
| `set grads off`, `set timelab off` | 角落不印標記、不印時間 |

## 地圖 {#map}

| 設定 | 作用 |
| --- | --- |
| `set mproj nps` | 投影：`latlon`、`scaled`、`nps`、`sps`、`robinson`、`mollweide`、`orthogr`、`lambert`、`off` |
| `set mpvals 90 150 20 60` | `nps`、`sps`、`lambert` 填滿頁面的範圍 |
| `set mpdset hires` | 海岸線：`lowres`、`mres`、`hires` |
| `set map 15 1 3` | 地圖線的顏色、線型、粗細；`auto` |
| `set mpt 1 off` | 單一種線：0 海岸、1 國界、2 美國州界 |
| `set mpdraw off` | 不畫地圖 |

## 頁面與繪製 {#page-and-drawing}

| 設定 | 作用 |
| --- | --- |
| `set parea 1 10 1 7.5` | 圖框位置：左、右、下、上（英寸）；`off` |
| `set vpage 0 5.5 0 8.5` | 把頁面的一部分當成一頁；`off` |
| `set clip 1 5 1 5` | 只在這個方框內繪圖 |
| `set background 1` | 頁面顏色：0 黑、1 白，之後要 `c` |
| `set string 1 c 6 90` | 文字：顏色、對齊（`l`、`c`、`r`、`tl` 等）、粗細、角度 |
| `set strsiz 0.2` | 文字大小 |
| `set font 5` | 字型 0 到 3 和 5；用 `set font 10 file name.ttf` 可載入其他字型 |
| `set hershey off` | 0 到 5 號字型改用平滑字型，不用線條畫 |
| `set line 1 2 6` | 線與方框：顏色、線型、粗細 |
| `set xsize 1200 900` | 視窗大小（像素） |

## 動畫、輸出與其他 {#animation-output-and-the-rest}

| 設定 | 作用 |
| --- | --- |
| `set loopincr 3` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.16+</span> | 每三個時間取一個 |
| `set loopdim z` | 改沿 `z` 播放 |
| `set dbuff on` | 腳本用：`swap` 時才顯示畫面 |
| `set prnopts %.3f 8 1` | `gxout print` 的格式、每行個數、空格數 |
| `set fwrite -le -st out.dat` | `gxout fwrite` 的檔案：`-le`/`-be` 位元組順序、`-st`/`-sq` 有無記錄、`-ap` 接續寫入 |
| `set sdfwrite -nc4 -zip out.nc` | `sdfwrite 變數` 的檔案，把 define 的變數寫成 NetCDF |
| `set threads 8` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.0+</span> | 計算用的執行緒數 |
| `set undo 20` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.8+</span> | `undo` 可以回復幾步；`off` |
| `set undef -999` | 印出或寫檔時代表缺值的數字 |
| `set datawarn off` | 空白圖上不寫 Entire Grid Undefined |
