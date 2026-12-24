# 折線圖、剖面與時間序列

只有一個維度在變化時，`d` 畫的是折線圖。畫哪個方向由範圍決定，見[範圍、層次與時間](dimensions.md)。

## 顏色、記號與粗細 {#color-symbol-and-thickness}

```grads
open model.ctl
set lat 30
set lev 200
set cmark 0
set cthick 8
set ccolor 4
d ua
draw ylab Zonal wind [m/s]
```

![不加記號的藍色粗線](img/lines-style.webp){ width="640" loading=lazy }

| 設定 | 作用 |
| --- | --- |
| `set ccolor 4` | 線的顏色 |
| `set cmark 0` | 不畫記號。1 十字、2 空心圓、3 實心圓、4 空心方、5 實心方 |
| `set digsiz 0.1` | 記號大小 |
| `set cstyle 2` | 1 實線、2 長虛線、3 短虛線、5 點線、0 只畫記號 |
| `set cthick 8` | 粗細，1 到 12 |
| `set vrange 0 60` | 座標軸範圍。`set vrange2` 是 `scatter` 的另一個軸 |
| `set missconn on` | 跨過缺值繼續連線 |

## 多條線 {#several-lines}

多條線直接一條一條畫上去。要先用 `set vrange` 固定範圍，否則每條線的座標軸不同。`plot` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.9+</span> 可以一次畫好，再用 `legend` 加圖例。

```grads
open model.ctl
set lat 30
set lev 200
plot -v ua(lat=30) ua(lat=46) ua(lat=2) -t 30N 46N 2N -m 0 -k 8 -c 2 4 3
legend
```

![三條線加圖例](img/lines-several.webp){ width="640" loading=lazy }

用基本指令的寫法：

```grads
open model.ctl
set lat 30
set lev 200
set vrange -20 80
set cmark 0
set ccolor 2
d ua(lat=30)
set cmark 0
set ccolor 4
d ua(lat=46)
```

## 垂直剖面 {#vertical-profile}

```grads
open model.ctl
set lon 120
set lat 24
set lev 1000 100
set zlog on
set ccolor 2
d ta-273.15
draw title Temperature over Taiwan [C]
```

![氣壓取對數的溫度剖面](img/lines-profile.webp){ width="640" loading=lazy }

`set zlog on` 讓氣壓軸取對數，比較接近實際高度。要畫區域平均的剖面，用 `d aave(ta,lon=110,lon=130,lat=15,lat=30)`。

## 時間序列 {#time-series}

每個時間各算一次區域平均。1.0.17 以前要在外面加 `tloop( )`，例如 `d tloop(aave(sst,lon=190,lon=240,lat=-5,lat=5))`。

```grads
open monthly.ctl
set t 1 120
set x 1
set y 1
set cmark 0
set ccolor 4
d aave(sst,lon=190,lon=240,lat=-5,lat=5)-273.15
draw title Mean surface temperature, 170W-120W, 5S-5N
```

![熱帶太平洋十年的溫度](img/lines-series.webp){ width="640" loading=lazy }

| 設定 | 作用 |
| --- | --- |
| `set tlsupp month` | 時間標示不寫月份。`year` 是不寫年份 |
| `set xaxis 1 120 12` | 座標改標 1 到 120，每 12 標一次 |
| `set xlabs 2011 \| 2012 \| 2013` | 自訂標示，平均分布 |

## 範圍與誤差線 {#range-and-error-bars}

給兩個算式當下限和上限，再把平均值畫在上面。

```grads
open model.ctl
set lat 40
set lon 90 180
set lev 500
set vrange 5000 5800
set gxout linefill
set rgb 20 170 200 240
set lfcols 20 20
d min(zg,t=1,t=5);max(zg,t=1,t=5)
set gxout line
set cmark 0
set ccolor 4
set cthick 8
d ave(zg,t=1,t=5)
draw title Mean and range of five days
```

![淺藍色範圍中的平均線](img/lines-range.webp){ width="640" loading=lazy }

## 長條圖 {#bars}

```grads
open model.ctl
set lat 0
set lon 60 180
set gxout bar
set bargap 40
set vrange 0 30
set ccolor 4
d pr*86400
draw ylab Rain [mm/day]
```

![赤道雨量的長條圖](img/lines-bars.webp){ width="640" loading=lazy }

| 設定 | 作用 |
| --- | --- |
| `set bargap 40` | 每格留 40% 空白 |
| `set baropts outline` | 只畫外框 |
| `set barbase 0` | 長條從 0 開始，往上或往下。`bottom` 是從外框底部開始 |

## 對數座標 {#logarithmic-axes}

`set log1d logv` 讓數值軸取對數，`logh` 是另一個軸，`loglog` 兩個都取。用 `set log1d off` 取消。刻度標在 10 的次方，以及不設 `set vrange` 也會選出合適的範圍，是 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span> 新增的。

```grads
open cloud.ctl
set t 4
set x 1
set y 1
set z 1 40
set log1d logv
set vrange 1e-5 1e-1
d aave(qc,g)*1000
draw xlab Mean cloud water [g/kg]
```

![對數座標的平均雲水剖面](img/lines-log.webp){ width="640" loading=lazy }
