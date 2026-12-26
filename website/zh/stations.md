# 測站資料

測站資料有位置和數值，但沒有網格。範例是虛構的資料：臺灣 17 個地點、八個時間。

## 在地圖上寫數值 {#values-on-a-map}

```grads
open stations.ctl
set lon 119 123
set lat 21.5 26
set mpdset hires
set map 15 1 4
set gxout value
set ccolor 1
set digsiz 0.14
d t
```

![臺灣各地的溫度](img/stations-values.webp){ width="420" loading=lazy }

## 風標 {#wind-barbs}

```grads
open stations.ctl
set lon 119 123
set lat 21.5 26
set mpdset hires
set map 15 1 4
set t 5
set gxout barb
set digsiz 0.09
set ccolor 4
set cthick 6
d u*1.944;v*1.944
```

![臺灣各地的風標](img/stations-barbs.webp){ width="420" loading=lazy }

第三個變數會寫在風標旁邊：`d u*1.944;v*1.944;t`。`set stid on` 會加上站名。

## 單一測站的時間序列 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span> {#one-station-over-time data-toc-label="單一測站的時間序列"}

```grads
open stations.ctl
set lon 121.51
set lat 25.04
set t 1 last
d t(stid=TAIPEI)
draw title Temperature in Taipei [C]
```

![單一測站兩天的溫度](img/stations-series.webp){ width="640" loading=lazy }

## 由測站內插成網格 {#from-stations-to-a-grid}

`oacres` 需要另一個檔案的網格來放結果。後面的數字是每一輪的影響半徑，以那個網格的格距為單位，由大到小。

```text title="taiwan.ctl"
dset ^monthly.dat
undef -9.99e8
xdef 41 linear 119 0.1
ydef 46 linear 21.5 0.1
zdef 1 levels 1000
tdef 1 linear 00z01dec2024 6hr
vars 1
grid 0 99 only its grid is used
endvars
```

```grads
open stations.ctl
open taiwan.ctl
set dfile 2
set lon 119.4 122.4
set lat 21.6 25.8
set mpdset hires
set gxout shaded
d oacres(grid.2,t.1,10,7,4,2)
cbarn
set gxout value
set ccolor 1
set digsiz 0.1
d t.1
```

![測站溫度與內插出來的場](img/stations-oacres.webp){ width="420" loading=lazy }

## 自己做測站檔 {#make-a-station-file}

測站檔是二進位檔：每筆報告有一個標頭（名稱、緯度、經度、時間、層數、旗標），接著是數值；每個時間結束時放一個層數為 0 的標頭。另一個 map 檔記錄每個時間從哪裡開始，平常用 `stnmap -i stations.ctl` 產生，它附在 OpenGrADS 和 GrADS 裡，這個下載版沒有。用 Python 的話，兩個檔案幾行就能寫好：

```python title="stations.py"
import struct

times = [[('TAIPEI', 25.04, 121.51, 21.3), ('HUALIEN', 23.98, 121.61, 23.0)],    # name, lat, lon, value
         [('TAIPEI', 25.04, 121.51, 22.8), ('HUALIEN', 23.98, 121.61, 24.1)]]
data, starts = b'', []
for reports in times:
    starts.append(len(data))
    for name, lat, lon, value in reports:
        data += struct.pack('<8sfffii', name.encode().ljust(8), lat, lon, 0.0, 1, 1)
        data += struct.pack('<f', value)                       # one value for each variable
    data += struct.pack('<8sfffii', b' '*8, 0, 0, 0, 0, 0)     # the end of this time
open('obs.dat', 'wb').write(data)
n = len(times)
open('obs.map', 'wb').write(b'GrADS_stnmapV002' + struct.pack('>%di' % (2+2*n), n, 1,   # 1: values in a report
                                                              *starts, *map(len, times)))
open('obs.ctl', 'w').write("""dset ^obs.dat
dtype station
stnmap ^obs.map
options little_endian
undef -999
tdef %d linear 00z01dec2024 6hr
vars 1
t 0 99 temperature [C]
endvars
""" % n)
```

用 `python3 stations.py` 執行，然後：

```grads
open obs.ctl
set lon 120 122
set lat 23 26
d t
```
