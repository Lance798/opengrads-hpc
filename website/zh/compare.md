---
search:
  boost: 0.3
---

# 和 OpenGrADS 的差別

opengrads-hpc 是 OpenGrADS 2.2.1.oga.1 的延續。原本的腳本和 ctl 檔可以照用，少數例外列在[換過來時要注意](#switch)；一般計算的數字完全相同。

每一項旁邊的標籤是從哪一版開始有。

## 絕大多數結果相同 {#same}

同樣的指令分別在官方程式和 opengrads-hpc 執行，再逐字比對輸出。

- **6,716 ／ 7,280** 個計算的數字完全相同。另外 532 個原版只報錯，opengrads-hpc 有結果：沿高度或時間的區域平均，以及用 `fndlvl` 找一個數字。還有 32 個會讓原版當掉（沿著一條線計算 `if()`）。
- **1,936 ／ 2,000** 張圖的每個像素都相同。其餘 64 張來自七項改動：剖面的長條圖、誤差長條、對數座標、`csmooth linear`、弱流場的流線、`white` 優先於 `set background`，以及動畫播完後存的圖（原版是空白頁）。
- **778 ／ 1,000** 個隨機算式的數字完全相同。86 個讓原版當掉，其餘 136 個因這一頁列出的原因而不同。opengrads-hpc 沒有當掉過。

## OpenGrADS 會算錯或漏掉的結果 {#numbers}

每一列都在兩個程式實際跑過，正確答案可以手算。這些問題大多在 GrADS 2.2.1 也有。

### 讀檔

| 項目 | 指令 | OpenGrADS | opengrads-hpc | 版本 |
| --- | --- | --- | --- | --- |
| 用 `options template` 接起來的檔案，每個檔案的 `scale_factor` 不同<br><small>例如每月一檔的再分析資料。NetCDF 與 HDF5。</small> | `d t2m` | 280 &nbsp;271 | **280 &nbsp;281** | <span class="since" title="從這一版開始">1.0.18+</span> |
| 只隨高度變化的剖面，沿經度讀取<br><small>NetCDF；HDF5 從 1.0.13 起。其餘的值是記憶體裡剛好有的東西。</small> | `d rho` | 0.843 &nbsp;0 &nbsp;0 &nbsp;0 &nbsp;0 | **0.843 &nbsp;0.843 &nbsp;0.843 &nbsp;0.843 &nbsp;0.843** | <span class="since" title="從這一版開始">1.0.14+</span> |
| 同上，但 ctl 檔寫了變數沒有的維度<br><small>剖面寫成 `rho=>rho 40 z,y,x`。NetCDF 與 HDF5。</small> | `d rho` | 1 &nbsp;0 &nbsp;999 &nbsp;999 &nbsp;1001 | **1 &nbsp;1 &nbsp;1 &nbsp;1 &nbsp;1** | <span class="since" title="從這一版開始">1.0.18+</span> |
| 沒有時間維度的地形，沿時間讀取<br><small>只有 NetCDF。</small> | `d topo` | 900 &nbsp;0 &nbsp;0 &nbsp;0 &nbsp;0 | **900 &nbsp;900 &nbsp;900 &nbsp;900 &nbsp;900** | <span class="since" title="從這一版開始">1.0.14+</span> |
| 垂直剖面裡的地面溫度<br><small>沒有層次的變數現在每一層都有值，和先 `define` 的結果一致。</small> | `d ta-ts` | 缺值 | **−9.3 &nbsp;−16.9 &nbsp;−30.3** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 很多層的高度寫在同一行<br><small>ctl 檔的一行超過 511 個字元會被切斷，數字斷成兩個，之後的高度全錯。</small> | `set z 63`<br>`q dims` | Lev = 7 | **Lev = 497.428** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 位元組資料的最大值，255 代表缺值<br><small>NetCDF-4 的無號整數與 64 位元整數。</small> | `sdfopen cloud.nc`<br>`d cloud` | 255 | **49** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 只有一層、單位是 Pa 的檔案，那一層的高度<br><small>例如 `plev = 50000`，畫出來全是缺值。各層間隔相等時也會錯。</small> | `sdfopen t500.nc`<br>`q dims` | 500.99 | **500** | <span class="since" title="從這一版開始">1.0.18+</span> |
| 用 `options sequential` 讀兩個位元組的整數<br><small>第二個時間應該是 201 到 206。從第二個時間起，讀到的都是旁邊的值。</small> | `set t 2`<br>`d n` | 202 &nbsp;203 &nbsp;204 &nbsp;205 &nbsp;206 &nbsp;12 | **201 &nbsp;202 &nbsp;203 &nbsp;204 &nbsp;205 &nbsp;206** | <span class="since" title="從這一版開始">1.0.18+</span> |
| 跑過 `gribmap` 之後，GRIB 的 ctl 檔又增減了變數<br><small>500 hPa 的溫度應該是 266.4 K。從第二個時間起，讀到的是別層或別的變數。</small> | `set t 2`<br>`d ta` | 288.7 | **`open` 會提醒重跑 `gribmap`** | <span class="since" title="從這一版開始">1.0.18+</span> |
| 用 `xdfopen` 把多個檔案當成一個時，系集的第二個成員 | `set e 2`<br>`d v` | 缺值 | **1210** | <span class="since" title="從這一版開始">1.0.18+</span> |
| `xdfopen` 的描述檔指定了高度變數<br><small>`zdef plev`，檔案裡是 1000、850、500 hPa。原版上下顛倒。</small> | `set z 1`<br>`q dims` | Lev = 500 | **Lev = 1000** | <span class="since" title="從這一版開始">1.0.18+</span> |
| 高度沒寫單位的檔案，1000 到 500<br><small>有 `axis` 屬性時；沒有的話，原版打不開。原版上下顛倒。</small> | `set z 1`<br>`q dims` | Lev = 500 | **Lev = 1000** | <span class="since" title="從這一版開始">1.0.18+</span> |
| 用度數設範圍後，以 `set fwex` 寫出的數字<br><small>範圍有 5 × 6 個格點，多出來的是網格以外的記憶體內容。</small> | `set lon 101 120`<br>`d ts` | 230 個 | **30 個** | <span class="since" title="從這一版開始">1.0.18+</span> |
| NetCDF-4 檔的標題，類型是字串時<br><small>變數說明也一樣，原版是空的。</small> | `q file` | M | **Monthly rainfall** | <span class="since" title="從這一版開始">1.0.18+</span> |

### 函數

| 項目 | 指令 | OpenGrADS | opengrads-hpc | 版本 |
| --- | --- | --- | --- | --- |
| 逐時資料的日平均<br><small>`1dy` 被當成 19 小時；`24hr` 是對的。</small> | `d ave(h,t=1,t=241,1dy)` | 114 | **120** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 1、2、3、4 用 `-b` 做時間平均<br><small>每個時間依落在範圍內的比例計算。</small> | `d ave(h,t=1.5,t=5.5,-b)` | 2 | **2.5** | <span class="since" title="從這一版開始">1.0.10+</span> |
| 1、4、9…81 每隔一個取一個，用 `-b` 平均<br><small>原版同時用間隔和 `-b` 時，間隔沒有作用。</small> | `d ave(h,t=1,t=9,2,-b)` | 16.85 | **31** | <span class="since" title="從這一版開始">1.0.18+</span> |
| 緯向平均的最大值在第幾列<br><small>少了 X 或 Y 的場，原版會把兩個方向弄混。</small> | `d amaxlocy(ave(u,x=1,x=4),g)` | −8 | **3** | <span class="since" title="從這一版開始">1.0.18+</span> |
| `lterp` 用 `aave`，目標網格超出來源網格的格子<br><small>原版給它來源第一行的值。</small> | `d lterp(a,b,aave)` | 1 | **缺值** | <span class="since" title="從這一版開始">1.0.18+</span> |
| 很小的場相除，例如雲水<br><small>原版把小於 1e-8 的除數都當成 0。</small> | `d (q*1e-8)/(q*2e-8)` | 缺值 | **0.5** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 用 `x=`、`y=` 指定範圍的最大值<br><small>原版四周各多算了一排。</small> | `d amax(u,x=5,x=8,y=3,y=5)` | 10.29 | **1.18** | <span class="since" title="從這一版開始">1.0.17+</span> |
| −20 到 20 度的網格用 `g` 做平均<br><small>原版的 `g` 只算經度 0 以東，現在是整個網格。</small> | `d amean(v,g)` | 10.24 | **0** | <span class="since" title="從這一版開始">1.0.17+</span> |
| `sumg`：1、缺值、3、4、5<br><small>第二個值缺值就算不出來。</small> | `d sumg(r,x=1,x=5)` | 缺值 | **13** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 72 × 46 格的全球總和，範圍用 `g`<br><small>經度 0 被當成 360 又算了一次；`asum` 是對的。</small> | `d asumg(ts*0+1,g)` | 3358 | **3312** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 微量氣體達到某個值的高度<br><small>場的變化小於 1e-5 時，原版不做內插。</small> | `d fndlvl(q*1e-3,5e-6,lev=0,lev=11000)` | 2000 | **2178** | <span class="since" title="從這一版開始">1.0.10+</span> |
| 缺值旁邊的輻散<br><small>原版把缺值的代號拿去算差分。</small> | `d hdivg(m,v)` | −150 | **缺值** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 大於 9.99e35 的數值<br><small>原版當成缺值，也畫不出來。</small> | `d exp(lev/100)` | 缺值 | **1.2e39** | <span class="since" title="從這一版開始">1.0.10+</span> |
| 2020 年以後、1950 年以前的星期 | `set time 00z05jul2024`<br>`q time` | ??? to ??? | **Fri to Fri** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 單一缺值點的統計<br><small>`set gxout stat` 印出記憶體裡的殘值。</small> | `d maskout(ta,-1)` | −1 | **缺值** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 三次內插，正解 −2.5996<br><small>原版漏了三次項。</small> | `d lterp(c,g.2,bessel)` | −2.6055 | **−2.5996** | <span class="since" title="從這一版開始">1.0.17+</span> |

### 測站資料

| 項目 | 指令 | OpenGrADS | opengrads-hpc | 版本 |
| --- | --- | --- | --- | --- |
| 測站上的 `atan2(1,2)`<br><small>兩個引數可能被對調。</small> | `d atan2(v.1,v.2)` | 1.107 | **0.464** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 用負的常數遮罩<br><small>原版檢查的是資料，不是遮罩。</small> | `d maskout(v,-1)` | 資料還在 | **全部缺值** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 最近的格點，旁邊有缺值<br><small>`-n` 只該看最近的那一點。</small> | `d gr2stn(m,v.2,-n)` | 缺值 | **−4.73** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 格子裡第一筆報告（有 1 和 2）<br><small>原版給的是平均。</small> | `d oabin(u,v.2,-f)` | 1.5 | **1** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 單一測站的時間序列<br><small>說明文件上的寫法，原版一定失敗。</small> | `d v(stid=s1)` | 錯誤 | **100 &nbsp;101 &nbsp;102 …** | <span class="since" title="從這一版開始">1.0.17+</span> |

### 腳本

| 項目 | 指令 | OpenGrADS | opengrads-hpc | 版本 |
| --- | --- | --- | --- | --- |
| 反雙曲餘弦 | `math_acosh(2)` | 2 | **1.317** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 整數轉成文字 | `math_format('%d',5)` | 隨機的數字 | **5** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 很長的複合變數名稱<br><small>原版只看前 16 個字元，現在是 255 個。</small> | `temp.202301010010`<br>`temp.202301010019` | 共用同一個值 | **各自獨立** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 函數裡面再呼叫函數<br><small>裡面那個有兩個以上的引數時。</small> | `subwrd(sublin(result,2),8)` | 「Unmatched parens」錯誤 | **正常** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 在 `swap` 之後存圖<br><small>動畫播完之後也是。</small> | `'swap'`<br>`'printim plot.png'` | 空白頁 | **畫面上的圖** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 最後一行沒有換行，或指令前有 tab | `say 'last line'` | 不執行、內容錯亂 | **正常** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 畫了某些圖之後，查頁面上某一點的格點編號<br><small>用了 `set xyrev on`、畫時間對高度的圖，或在地圖上疊折線。</small> | `q xy2gr 5 4` | Zdim = 131 | **Zdim = 3.25** | <span class="since" title="從這一版開始">1.0.18+</span> |

## 畫不出來或畫錯的圖 {#plots}

左邊是官方程式，右邊是 opengrads-hpc，指令相同。

**NetCDF 檔裡的水氣剖面，** `q` 乘上密度 `rho`。`rho` 只隨高度變化，原版只讀到第一欄，其他欄都是 0。 <span class="since" title="從這一版開始">1.0.14+</span>

```grads
set lat 0
set lev 0 8000
set gxout shaded
d q*rho*1000
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: moisture in the first column only, zero elsewhere](img/compare-profile-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: moisture along the whole section](img/compare-profile-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**垂直剖面裡的地面變數。** 原版整張都是缺值。這裡每一層都用同一個地面溫度。 <span class="since" title="從這一版開始">1.0.17+</span>

```grads
set lat 22
set lev 1000 100
set gxout shaded
d ta-ts
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: an empty page that says Entire Grid Undefined](img/compare-nolev-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: a shaded height section](img/compare-nolev-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**垂直剖面的長條圖。** 原版只畫出外框。 <span class="since" title="從這一版開始">1.0.17+</span>

```grads
set lon 120
set lat 22
set lev 1000 100
set gxout bar
d ua
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: an empty frame](img/compare-bar-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: seven horizontal bars](img/compare-bar-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**弱流場的流線**，例如單位為 m/s 的海流。速度低於 0.1 的地方，原版不畫。 <span class="since" title="從這一版開始">1.0.10+</span>

```grads
set lev 850
set gxout stream
d ua/100;va/100
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: streamlines in a few patches](img/compare-stream-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: streamlines over the whole map](img/compare-stream-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**把比濕印成數字。** 原版全部四捨五入成 0。 <span class="since" title="從這一版開始">1.0.10+</span>

```grads
set lev 850
set gxout grid
d hus
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: 0 in every box](img/compare-grid-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: values from 0.0039 to 0.013](img/compare-grid-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**數值約 1e-10 的折線圖。** 原版沒有縱軸刻度。很小和很大的數值現在共用一個 10 的次方。 <span class="since" title="從這一版開始">1.0.10+</span>

```grads
set lat 0
set lev 8000
d q*1e-6
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: a line without labels on the vertical axis](img/compare-axis-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: the same line with labels from 1.8 to 4.5 and 1e-10 above them](img/compare-axis-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**大數值上的微小變化。** 原版每個刻度都寫 101325。 <span class="since" title="從這一版開始">1.0.10+</span>

```grads
set lat 0
set lev 8000
d 101325+q
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: the same label at every tick](img/compare-axis2-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: labels with enough digits to tell them apart](img/compare-axis2-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**對數座標。** 原版把座標軸的下限取到 0 以下，退回線性座標，刻度也疊在一起。 <span class="since" title="從這一版開始">1.0.17+</span>

```grads
set lon 120
set lat 22
set lev 1000 100
set log1d logv
d hus
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: a linear axis with labels that overlap](img/compare-log-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: powers of ten from 1e-4 to 1e-1](img/compare-log-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**數值約 1e-16 的等值線。** 原版把它當成常數場。 <span class="since" title="從這一版開始">1.0.10+</span>

```grads
set lat 0
set lev 0 8000
set gxout contour
d q*1e-14
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: one colour everywhere](img/compare-small-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: contour lines](img/compare-small-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**`set csmooth linear`。** 原版在最後一列和最後一行留下空白，請看圖的上緣。 <span class="since" title="從這一版開始">1.0.17+</span>

```grads
set lev 300
set csmooth linear
set gxout shaded
d ua
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: white gaps along the upper edge](img/compare-csmooth-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: no gaps](img/compare-csmooth-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**固定範圍的散布圖。** 原版把點畫到框外。 <span class="since" title="從這一版開始">1.0.17+</span>

```grads
set gxout scatter
set vrange 0 15
set vrange2 0 15
d ua;va
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: points outside the frame](img/compare-scatter-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: points inside the frame only](img/compare-scatter-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

**橫式的圖存成 PDF。** 原版把頁面轉成直式。 <span class="since" title="從這一版開始">1.0.16+</span>

```grads
gxprint plot.pdf white
```

<div class="pair" markdown>
<figure markdown>
![OpenGrADS: the map lies on its side](img/compare-pdf-original.webp){ loading=lazy }
<figcaption>OpenGrADS</figcaption>
</figure>
<figure markdown>
![opengrads-hpc: the map is upright](img/compare-pdf-hpc.webp){ loading=lazy }
<figcaption>opengrads-hpc</figcaption>
</figure>
</div>

線條和顏色跨過圖框的角落時，會一直畫到框邊。原版會漏掉角落那一小段，或把顏色塗錯地方。<span class="since" title="從這一版開始">1.0.18+</span>

填色圖的 SVG 和 PDF 檔小很多：`grfill` 1440 × 721 格的 SVG 從 209 MB 變成 2.2 MB，PDF 從 4.5 MB 變成 0.4 MB。 <span class="since" title="從這一版開始">1.0.16+</span>

## 會讓 OpenGrADS 當掉的指令 {#crashes}

這些在 opengrads-hpc 都會給出結果或訊息。

| 項目 | 例子 | 在 OpenGrADS | 修好的版本 |
| --- | --- | --- | --- |
| 折線圖裡用 `if()`：沿經度、垂直剖面或時間序列 | `d if(ta>280,ta,0)` | 程式當掉 | <span class="since" title="從這一版開始">1.0.15+</span> |
| `vint` 在平面圖上用常數地面氣壓，或頂端落在最低一層裡 | `d vint(1000,hus,300)` | 程式當掉 | <span class="since" title="從這一版開始">1.0.17+</span> |
| `lterp`、`stnave` 的引數打錯，而且前面還有別的場 | `d ts-lterp(tss,ps)` | 程式當掉 | <span class="since" title="從這一版開始">1.0.18+</span> |
| 腳本執行自己，或腳本裡的函數不停呼叫自己 | `run loop.gs` | 程式當掉 | <span class="since" title="從這一版開始">1.0.18+</span> |
| 間隔是 0 的平均 | `d ave(h,t=1,t=9,0)` | 一直算不完 | <span class="since" title="從這一版開始">1.0.18+</span> |
| 超過 100 個維度的 NetCDF 檔 | `sdfopen many.nc` | 程式當掉 | <span class="since" title="從這一版開始">1.0.18+</span> |
| `aave`、`asum` 等函數用在常數或緯向平均 | `d aave(ave(ts,x=1,x=72),g)` | 程式當掉 | <span class="since" title="從這一版開始">1.0.17+</span> |
| `asum(x,g)`、`aave(x,g)` 等函數用在以公尺為間距的模式網格 | `d asum(th,g)` | 程式當掉 | <span class="since" title="從這一版開始">1.0.17+</span> |
| 預設檔案是測站資料時用 `ave`、`sum`、`min`、`aave` 等函數 | `d ave(v,x=1,x=3)` | 程式當掉 | <span class="since" title="從這一版開始">1.0.17+</span> |
| 用 `dtype hdf5_grid` 開啟的檔案，查詢屬性 | `q attr` | 程式當掉 | <span class="since" title="從這一版開始">1.0.17+</span> |
| NetCDF-4 變數的維度比 ctl 檔裡寫的多 | `d ta` | 程式當掉 | <span class="since" title="從這一版開始">1.0.17+</span> |
| 數值 1e15 以上的風標 | `set gxout barb` | 一直不結束 | <span class="since" title="從這一版開始">1.0.10+</span> |
| 整個場只有一個值時，把等值線或填色存成 shapefile | `set gxout shp` | 程式當掉 | <span class="since" title="從這一版開始">1.0.17+</span> |
| `gxout model` 一次給十二個以上的變數 | `set gxout model` | 程式當掉 | <span class="since" title="從這一版開始">1.0.17+</span> |
| 超過 1,000 個字元的函數引數 |  | 程式當掉 | <span class="since" title="從這一版開始">1.0.17+</span> |
| `repeat`、`history` 的編號不在指令清單裡 | `repeat 12` | 程式當掉 | <span class="since" title="從這一版開始">1.0.17+</span> |
| 不是數字用的標籤格式，或一次設八組地圖 | `set xlab %s` | 程式當掉 | <span class="since" title="從這一版開始">1.0.17+</span> |
| `exec` 的檔案最後一行沒有換行，或有一行超過 299 個字元 | `exec commands.txt` | 程式當掉 | <span class="since" title="從這一版開始">1.0.17+</span> |
| 空的或只有註解的腳本，以及沒有引數的 `pull`、`if` |  | 程式當掉 | <span class="since" title="從這一版開始">1.0.17+</span> |

## 速度 {#speed}

平均和測站內插變快，短指令時間差不多。

| 計算 | OpenGrADS | opengrads-hpc | 版本 |
| --- | --- | --- | --- |
| 整個範圍平均的垂直剖面，壓縮的 NetCDF-4 | 超過 10 分鐘 | **0.10 s** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 同一個剖面，一般二進位檔 | 1.7 s | **0.05 s** | <span class="since" title="從這一版開始">1.0.10+</span> |
| 測站內插 `oacres`，3,000 站到 0.5° 網格 | 14 s | **0.04 s** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 開啟有 3,000 個變數的 NetCDF 檔 | 6.9 s | **0.32 s** | <span class="since" title="從這一版開始">1.0.18+</span> |
| 範圍平均的高度-時間圖，NetCDF-4 | 5.6 s | **0.80 s** | <span class="since" title="從這一版開始">1.0.14+</span> |
| 垂直剖面的時間平均，NetCDF-4 | 3.3 s | **0.52 s** | <span class="since" title="從這一版開始">1.0.14+</span> |
| 整個三維場的時間平均，NetCDF-4 | 4.6 s | **2.0 s** | <span class="since" title="從這一版開始">1.0.14+</span> |
| w 與 qv 在 48 個時間的共變異數，NetCDF-4 | 0.41 s | **0.19 s** | <span class="since" title="從這一版開始">1.0.14+</span> |
| `grfill` 1440 × 721 格存成 PNG | 1.4 s | **0.52 s** | <span class="since" title="從這一版開始">1.0.17+</span> |
| 1440 × 721 格點的長算式 | 2.6 s | **1.0 s** | <span class="since" title="從這一版開始">1.0.0+</span> |
| 平面圖的時間平均，一般二進位檔 | 0.02 s | **0.04 s** |  |

除另外註明外，資料是 256 × 256 格、48 層、48 個時間；四個處理器核心、預設設定、檔案已在記憶體中，取五次的中位數，包含程式啟動。兩邊的結果相同。

## 新增的功能 {#new}

內建的指令、函數、選項一個都沒有拿掉。

**在終端機看圖。** 透過 ssh、不需要 X server，圖直接出現在 tmux 的命令列旁邊，支援 iTerm2、WezTerm、kitty、Ghostty、Konsole、Windows Terminal 等。見[終端機與命令列](terminal.md)。 <span class="since" title="從這一版開始">1.0.10+</span>

![終端機分成兩半：左邊是 GrADS 指令，右邊是畫出來的地圖](img/compare-terminal.webp){ loading=lazy }

### 資料

| 指令 | 作用 | 版本 |
| --- | --- | --- |
| `bpopen run.bp`<br>`dtype bp5` | 直接開 ADIOS2 BP5 輸出，有沒有 ctl 檔都可以，Blosc 壓縮的從 1.0.13 起也行。1.0.17 起連模式還沒跑完的資料也能讀。 | <span class="since" title="從這一版開始">1.0.0+</span> |
| `sdfopen` | 能開沒有經度或緯度的檔案、365 天曆法、以公尺為座標的模式網格。1.0.17 起還能開沒有高度或時間數值的檔案（例如 WRF 輸出），並在時間不等間距或檔案不完整時提醒。 1.0.18 起，時間寫成日期（`yyyymmddhhmmss`）的檔案能開；間隔不到一分鐘、或單位看不懂的檔案也能開，T 直接數步數。維度可以叫任何名稱，不需要經緯度，變數也可以放在群組裡。 | <span class="since" title="從這一版開始">1.0.9+</span> |
| `d mass_mixing_ratio_of_rain`<br>`d 2m_temperature` | 變數、`define` 的名稱、系集成員的名稱都不限長度。原版只取前 15 個字母，開頭相同的兩個變數只能讀到第一個。名稱以數字開頭，或含有運算符號（例如 `T-surface`，要寫成 `t_surface`）的變數也能用，原版讀不到。 | <span class="since" title="從這一版開始">1.0.18+</span> |
| `dtype hdf5_grid` | 也能讀 HDF5 1.10 之後的新格式。 | <span class="since" title="從這一版開始">1.0.4+</span> |
| `open ~/data/run.ctl` | `~` 代表家目錄。1.0.17 起路徑長度可到 4,095 個字元。 | <span class="since" title="從這一版開始">1.0.12+</span> |

### 計算

| 指令 | 作用 | 版本 |
| --- | --- | --- |
| `zint(qv*rho,0,5000)` | 對高度積分，例如整層水氣量。 | <span class="since" title="從這一版開始">1.0.13+</span> |
| `zslice(u,topo)` | 每個格點各取不同層的值，例如地形上方第一層。 | <span class="since" title="從這一版開始">1.0.13+</span> |
| `esat(t)`<br>`qvsat(t,p)` | 水面或冰面的飽和水氣壓與混合比。 | <span class="since" title="從這一版開始">1.0.13+</span> |
| `roll(q,5,x)` | 沿 x 或 y 循環平移。 | <span class="since" title="從這一版開始">1.0.15+</span> |
| `aave(ta,g)`<br>`th-aave(th,g)` | 區域平均一個指令就能得到剖面、時間序列或剖面距平：1.0.14 起用於 NetCDF、HDF5、BP5，1.0.17 起所有格式都行，也能放在算式裡。原版要用迴圈或 `define`。 | <span class="since" title="從這一版開始">1.0.14+</span><br><span class="since" title="從這一版開始">1.0.17+</span> |
| `ave(ts,t=1,t=last)`<br>`fndlvl(ta,273.15,lev=1000,lev=100)` | 函數的引數可以用 `last`、`nx`，`fndlvl` 可以直接找一個數字。 | <span class="since" title="從這一版開始">1.0.17+</span> |
| `set threads 8`<br>`grads -j 8` | 使用更多處理器核心。1.0.10 起，計算超過一秒會顯示進度和剩餘時間；1.0.17 起，所有的 `d` 和 `define` 都會顯示；1.0.18 起 `gxprint` 也會，讀 BP5 檔和畫圖也算得出百分比。 | <span class="since" title="從這一版開始">1.0.0+</span> |
| `q performance` | 回報上一個指令花了多久、資料怎麼讀的。 | <span class="since" title="從這一版開始">1.0.16+</span> |

### 繪圖

| 指令 | 作用 | 版本 |
| --- | --- | --- |
| `undo`<br>`undo 3` | 復原前幾個改變圖的指令。1.0.10 起預設開啟、保留十步，也能復原 `clear`。 | <span class="since" title="從這一版開始">1.0.8+</span> |
| `cc`<br>`x` | 清空畫面，但保留等值線、顏色等設定給下一張圖。 | <span class="since" title="從這一版開始">1.0.13+</span><br><span class="since" title="從這一版開始">1.0.15+</span> |
| `set x 1 nx`<br>`set lev first last` | 範圍可以用名稱指定，也能寫 `nx/2`、`last`。`dimsize(x)` 會給出維度大小。 | <span class="since" title="從這一版開始">1.0.16+</span> |
| `animate`<br>`animate 1 24` | 把畫面上的圖對每個時間重畫成動畫，幾個變數疊在一起都可以，色階保持一致。1.0.18 起 `animate -mp4 clouds` 可以存成影片，`animate -gs movie` 可以寫成有迴圈的腳本，`undo` 會回到播放前的圖。 | <span class="since" title="從這一版開始">1.0.17+</span> |
| `set loopincr 3` | 動畫每三個時間畫一張。 | <span class="since" title="從這一版開始">1.0.16+</span> |
| `gxprint plot.svg transparent` | 不輸出背景。填色圖存成 SVG 和 PDF 時，圖形數量少很多。 | <span class="since" title="從這一版開始">1.0.16+</span> |
| `gxprint plot.png x1600` | 只給一個大小就好，另一個依頁面比例決定。原版這時會存成 800 × 618。 | <span class="since" title="從這一版開始">1.0.18+</span> |
| `set clevs 5 x` | `set` 或 `draw` 打錯時，什麼都不會改。原版會留下打錯之前的部分，這裡是把第一個間隔值改成 5。 | <span class="since" title="從這一版開始">1.0.18+</span> |
| `set font 7` | 6 到 9 號字型可以用自己的 `font6.dat` 到 `font9.dat`。原版畫不出這種字，後面的文字也跟著不見。4 號字型沒有檔案，原版同樣畫不出來，現在會改用 0 號。 | <span class="since" title="從這一版開始">1.0.18+</span> |

### 命令列

| 指令 | 作用 | 版本 |
| --- | --- | --- |
| `help set clevs`<br>`help cbarn`<br>`help scripts` | 說明指令、設定、函數、腳本的作用和寫法。原版不管問什麼，都只列出八個指令。 | <span class="since" title="從這一版開始">1.0.18+</span> |
| `Tab` | 補完指令、選項、變數、函數、腳本和檔名。 | <span class="since" title="從這一版開始">1.0.12+</span> |
| ↑ 和 ↓ | 找出開頭相同的舊指令，歷史紀錄會保留到下次。 | <span class="since" title="從這一版開始">1.0.16+</span> |
| `q commands`<br>`gxprint fig.gs` | 列出畫出目前這張圖最少需要哪些指令，或存成腳本。 | <span class="since" title="從這一版開始">1.0.17+</span> |
| `d tss` | 出錯時會顯示用法，並提示「Did you mean: ts?」。 | <span class="since" title="從這一版開始">1.0.12+</span> |
| `Ctrl-C` | 清掉整行，或中斷正在跑的指令，不會離開 GrADS。1.0.17 起連畫到一半的圖、存到一半的檔案也能馬上停。 | <span class="since" title="從這一版開始">1.0.10+</span> |

### 腳本與安裝

| 指令 | 作用 | 版本 |
| --- | --- | --- |
| `color`<br>`xcbar`<br>`hatch` | Chihiro Kodama 的 gscript，共 76 個腳本和函數。 | <span class="since" title="從這一版開始">1.0.13+</span> |
| `plot`<br>`shadcon`<br>`vcr`<br>`subplot` | Bin Guan 的 bGASL 繪圖腳本 13 個，以及 1.0.15 起 VVM 地形用的 `vvmtopo`。 | <span class="since" title="從這一版開始">1.0.9+</span> |
| `./opengrads --update` | 安裝最新版。有新版時，啟動會提醒。 | <span class="since" title="從這一版開始">1.0.11+</span> |

## 換過來時要注意 {#switch}

- **預設用四個執行緒。** 在共用的登入節點上，可以用 `set threads 1` 或 `-j 1` 限制成一個核心。 <span class="since" title="從這一版開始">1.0.0+</span>
- **`x`、`cc`、`undo`、`bpopen` 變成指令了**（分別從 1.0.15、1.0.13、1.0.8、1.0.0 起）。如果你有同名的腳本，請用 `run x` 執行。 
- **`subplot` 的引數不同：** 現在是 `subplot <panels> <index> [<columns>]`，原本是 `<rows> <columns> <index>`。 <span class="since" title="從這一版開始">1.0.9+</span>
- **兩個極小的場相除會有值。** `qi/(qc+qi)` 在兩者都很小的地方，原版是缺值。想排除這些點：`maskout(qi/(qc+qi),qc+qi-1e-8)`。 <span class="since" title="從這一版開始">1.0.17+</span>
- **以公尺為座標的模式網格**用 `sdfopen` 開啟後會換算成度，面積和微分才會正確。原本用公尺設的範圍要改。 <span class="since" title="從這一版開始">1.0.9+</span>
- **一次只能用一種曆法。** 365 天曆法和標準曆法的檔案不能同時開。 <span class="since" title="從這一版開始">1.0.9+</span>
- **`printim plot.png white` 一定是白底，** 即使設過 `set background`。原版會保留背景色。 <span class="since" title="從這一版開始">1.0.16+</span>
- **座標軸上的 10 的次方**：自己指定格式（例如 `set ylab %g`）就會關掉。 <span class="since" title="從這一版開始">1.0.10+</span>
- **Ctrl-C 不再離開 GrADS，** 請用 `quit`。 <span class="since" title="從這一版開始">1.0.10+</span>

## 這裡的下載檔沒有的東西 {#missing}

- **格式：** GRIB2、HDF4、shapefile、OPeNDAP 測站資料。GRIB1、NetCDF、HDF5、OPeNDAP 網格資料和 GeoTIFF 輸出都有。
- **工具程式：** `gribmap`、`stnmap`、`gribscan`、`grib2scan`、`bufrscan`。用原版做好的索引檔和測站對照檔，這裡可以直接用。
- **外掛函數：** `re`、`shfilt`、`fish`、`mf`、`bjt`、`orb`、`tle`、`lats`、`gsudf` 和它的 `.gsf` 檔，以及 `lats4d`。
- **介面：** `gui` 腳本用的 Athena 視窗元件，以及 GD 輸出外掛。
- **系統：** Windows、32 位元 Linux、Intel Mac。目前提供 Linux x86_64、Linux aarch64、Apple 晶片的 Mac。

## 怎麼比對的 {#method}

OpenGrADS 用的是 SourceForge 上官方的 2.2.1.oga.1 Linux 版（glibc 2.17）。opengrads-hpc 是 1.0.17，標 1.0.18 的則是 1.0.18；時間是用下載的 1.0.16 量的，標 1.0.17 或 1.0.18 的則是用那一版量的。兩者都在 Ubuntu 24.04 上執行，日期是 2026 年 12 月 23 到 25 日。逐像素比對時，OpenGrADS 是在同一台機器上從原始碼編譯，兩邊才會用同一個繪圖函式庫。

標籤大多是把同樣的檢查在 1.0.8 之後的每一版都跑過得來的，其餘依[版本說明](changelog.md)。用到 `ta`、`ts`、`ua`、`va`、`hus` 的圖，資料是 OpenGrADS 附的範例檔；用到 `q` 的是自製的小檔案。
