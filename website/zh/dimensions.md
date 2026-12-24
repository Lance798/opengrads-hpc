# 範圍、層次與時間

GrADS 的資料有五個維度：經度、緯度、高度、時間、系集成員。每個維度不是固定在一個值，就是有一個範圍。有幾個範圍，決定 `d` 會做什麼。

| 有範圍的維度 | `d` 的結果 |
| --- | --- |
| None | 印出一個數字 |
| One | 畫折線圖 |
| Two | 畫平面圖或剖面 |
| Three, one of them time | 如果其中一個是時間，會播放動畫 |

## 設定維度 {#set-a-dimension}

給一個值是固定，給兩個值是範圍。可以用真實座標（`lon`、`lat`、`lev`、`time`），也可以用格點編號（`x`、`y`、`z`、`t`），兩種可以混用。

```grads
open model.ctl
set lon 100 150
set lat 24
set lev 850
set time 03jan1987
q dims
```

```text title="輸出"
Default file number is: 1 
X is varying   Lon = 100 to 150   X = 21 to 31
Y is fixed     Lat = 26  Y = 30
Z is fixed     Lev = 850  Z = 2
T is fixed     Time = 00Z03JAN1987  T = 3
E is fixed     Ens = 1  E = 1
```

| 例子 | 作用 |
| --- | --- |
| `set lon 100 150` | 東經 100 到 150 度。西經用負數，或大於 180 |
| `set lev 1000 100` | 1000 到 100 hPa，中間有哪些層都包含 |
| `set z 1 last` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.16+</span> | 所有層次。也可以寫 `nx`、`ny`、`nz`、`nt` 或 `nx/2` |
| `set t 1 last` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.16+</span> | 所有時間 |
| `set time 00z01jul2024 00z05jul2024` | 一段日期 |

單一值會取最近的格點：這個檔案的緯度每 4 度一格，所以 24 變成 26。範圍則照你給的數字切。

## 各種組合畫出來的圖 {#what-each-choice-draws}

<!-- grads: open model.ctl -->

<div class="gallery" markdown>
<figure markdown>
![經度和緯度有範圍](img/dimensions-map.webp){ loading=lazy }
<figcaption markdown>
**Map** 經度和緯度有範圍。

```grads
set lon 0 360
set lat -90 90
set lev 500
set gxout shaded
d ta-273.15
```
</figcaption>
</figure>
<figure markdown>
![經度和高度](img/dimensions-xz.webp){ loading=lazy }
<figcaption markdown>
**West-east section** 經度和高度。

```grads
set lat 34
set lon 60 240
set lev 1000 100
set gxout shaded
d ua
cbarn
```
</figcaption>
</figure>
<figure markdown>
![緯度和高度。set zlog on 讓氣壓軸接近實際高度](img/dimensions-yz.webp){ loading=lazy }
<figcaption markdown>
**South-north section** 緯度和高度。`set zlog on` 讓氣壓軸接近實際高度。

```grads
set lon 120
set lat -90 90
set lev 1000 100
set zlog on
set gxout shaded
d ua
cbarn
```
</figcaption>
</figure>
<figure markdown>
![經度和時間。set yflip on 讓最早的時間在上面](img/dimensions-hov.webp){ loading=lazy }
<figcaption markdown>
**Hovmöller diagram** 經度和時間。`set yflip on` 讓最早的時間在上面。

```grads
set lat 42
set lev 500
set lon 0 355
set t 1 5
set gxout shaded
d zg
cbarn
```
</figcaption>
</figure>
<figure markdown>
![高度和時間](img/dimensions-tz.webp){ loading=lazy }
<figcaption markdown>
**Height and time** 高度和時間。

```grads
set lon 120
set lat 24
set lev 1000 200
set t 1 5
set gxout shaded
d hus*1000
cbarn
```
</figcaption>
</figure>
<figure markdown>
![只有經度](img/dimensions-line.webp){ loading=lazy }
<figcaption markdown>
**Line** 只有經度。

```grads
set lat 30
set lev 200
set lon 0 355
d ua
```
</figcaption>
</figure>
</div>

| 設定 | 作用 |
| --- | --- |
| `set xyrev on` | 交換兩個座標軸 |
| `set xflip on`, `set yflip on` | 把座標軸反過來 |
| `set zlog on` | 高度軸取對數 |

## 寫在算式裡 {#in-an-expression}

變數後面加括號可以指定自己的位置，一個 `d` 就能結合不同的層次或時間。

```grads
open model.ctl
set lon 60 180
set lat 0 60
set t 2
d zg(lev=500)-zg(lev=850)
```

![850 到 500 hPa 的厚度](img/dimensions-thickness.webp){ width="640" loading=lazy }

| 例子 | 意思 |
| --- | --- |
| `ta(t=1)` | 第一個時間 |
| `ta-ta(t-1)` | 和前一個時間的差 |
| `ta(z+1)-ta` | 和上一層的差 |
| `ta.2` | 第二個開啟的檔案裡的變數 |
| `ta.2(t=5)` | 兩個一起用 |

這裡的值必須剛好在格點上：格點是 26、30、34 度時，可以寫 `ta(lat=30)`，不能寫 `ta(lat=31)`。而且只能改目前固定的維度。

## 兩個檔案 {#two-files}

兩個都 `open`。第一個是預設檔案，用它的網格，變數也不用加編號。`set dfile 2` 把第二個改成預設。

```grads
open model.ctl
open monthly.ctl
q files
set lon 60 180
set lat 0 60
d ts-lterp(sst.2(t=1),ts)
```

網格不同的場不能直接相減。`lterp(sst.2,ts)` 會把第一個內插到第二個的網格。
