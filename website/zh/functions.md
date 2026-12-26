# 函數

函數可以一層包一層，凡是能寫算式的地方都能用：`d`、`define` 或其他函數裡。引數寫錯時會顯示用法 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.12+</span>。

## 平均與加總 {#averages-and-sums}

| 函數 | 結果 |
| --- | --- |
| `ave(x,t=1,t=30)` | 沿一個維度的平均，依格距加權。可加間隔：`ave(x,t=1,t=30,2)` |
| `mean(x,t=1,t=30)` | 不加權的平均 |
| `sum(x,t=1,t=30)`, `sumg(...)` | 加權與不加權的總和 |
| `max(x,t=1,t=30)`, `min(...)` | 最大與最小值 |
| `maxloc(x,z=1,z=40)`, `minloc(...)` | 最大、最小值在第幾格 |
| `aave(x,g)`, `aave(x,lon=..,lon=..,lat=..,lat=..)` | 區域平均，依網格面積加權 |
| `amean(...)` | 不加權的區域平均 |
| `asumg(...)` | 區域內數值的總和 |
| `atot(...)`, `asum(...)` | 數值乘網格面積的總和：前者用半徑為 1 的球面，後者用度 |
| `amax(...)`, `amin(...)` | 區域內最大與最小值 |
| `amaxlocx(...)`, `amaxlocy(...)` | 位置（格點編號）。也有 `aminlocx`、`aminlocy` |
| `tloop(...)` | 對每個時間各算一次 |
| `eloop(...)` | 對每個系集成員各算一次 |

## 垂直方向 {#in-the-vertical}

| 函數 | 結果 |
| --- | --- |
| `vint(ps,x,100)` | 從地面到 100 hPa 的質量積分，`ps` 單位 hPa |
| `zint(x,0,5000)` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> | 對高度（公尺）積分，上下限可省略 |
| `zslice(x,k)` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> | 每個格點取第 `k` 層的值，`k` 可以各點不同 |
| `fndlvl(ta,273.15,lev=1000,lev=100)` | `ta` 等於 273.15 的層次。1.0.17 以前要寫成 `ts*0+273.15` |
| `gint(x,z=1,z=10)` | 沿任一維度積分：和 `ave` 一樣，只是不除以總長 |

## 氣象 {#weather}

| 函數 | 結果 |
| --- | --- |
| `mag(u,v)` | 風速 |
| `hcurl(u,v)`, `hdivg(u,v)` | 渦度與輻散 |
| `esat(t)` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> | 飽和水氣壓（Pa），`t` 單位 K；可選水面、冰面或依溫度 |
| `qvsat(t,p)` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> | 飽和混合比，`p` 單位 Pa |
| `tvrh2q(tv,rh)`, `tvrh2t(tv,rh)` | 由虛溫與相對濕度求混合比、溫度 |

## 鄰點與網格 {#neighbors-and-grids}

| 函數 | 結果 |
| --- | --- |
| `cdiff(ts,x)` | 沿 `x`、`y`、`z` 或 `t` 前後兩個鄰點的差 |
| `smth9(x)` | 九點平滑 |
| `skip(x,2,2)` | 略過部分格點，畫箭頭用 |
| `roll(x,5,x)` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.15+</span> | 沿 x 平移五格，超出邊緣從另一側接回 |
| `lterp(x.2,y)` | 把 `x.2` 內插到 `y` 的網格 |
| `dimsize(x)` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.16+</span> | `x`、`y`、`z`、`t`、`e` 方向的格點數 |
| `grarea(x)` | 半徑為 1 的球面上的網格面積，乘上 `6.371e6*6.371e6` 就是 m² |

## 條件與缺值 {#conditions-and-missing-values}

| 函數 | 結果 |
| --- | --- |
| `maskout(x,m)` | `m` 大於等於 0 的地方保留 `x`，其他變缺值 |
| `if(a>0,x,y)` | 條件成立取 `x`，否則取 `y` |
| `const(x,0,-u)` | 缺值改成 0。`-a` 是全部，不寫則是有資料的地方 |
| `(a>5)&(b<3)`, `(a>5)\|(b<3)` | 成立是 1，不成立是 -1，可直接給 `maskout` 用。每個條件都要加括號 |

## 相關與迴歸 {#correlation-and-regression}

| 函數 | 結果 |
| --- | --- |
| `tcorr(s,x,t=1,t=120)`, `tregr(...)` | 時間序列 `s`（每個時間一個值）和每個格點上 `x` 的相關與迴歸係數 |
| `scorr(a,b,g)`, `sregr(...)` | 兩個場在一個區域內的相關與迴歸係數 |
| `tmave(w,x,t=1,t=120)` | 用 `w`（每個時間一個值）加權的時間平均，沒有權重的時間不算 |

## 測站 {#stations}

| 函數 | 結果 |
| --- | --- |
| `oacres(grid,stn,10,7,4,2)` | 由測站資料逐次修正內插成網格 |
| `oabin(grid,stn)` | 每格內測站的平均。`-c` 是個數 |
| `gr2stn(grid,stn)` | 測站位置上的網格值 |
| `stnave(stn,t=1,t=8)`, `stnmin`, `stnmax` | 時間平均、最小、最大 |
| `s2g1d(stn)` | 把單站的時間序列或剖面變成一維網格 |

## 數學 {#mathematics}

`abs`、`sqrt`、`exp`、`log`、`log10`、`sin`、`cos`、`tan`、`asin`、`acos`、`pow(x,2)`、`atan2(y,x)`。角度用弧度。`lon`、`lat`、`lev` 代表座標值。
