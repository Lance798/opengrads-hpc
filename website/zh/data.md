# 開啟資料

用哪個指令開檔，取決於檔案本身帶了多少說明。

| 資料 | 開啟方式 |
| --- | --- |
| 有經緯度和時間座標的 NetCDF | `sdfopen file.nc` |
| 其他 NetCDF 或 HDF5 | `open file.ctl`，要自己寫一個 ctl 檔 |
| 一般二進位檔 | `open file.ctl` |
| ADIOS2 BP5 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.0+</span> | `bpopen run.bp`，或 `open file.ctl` |
| GRIB1 | `open file.ctl`，另外要有 `gribmap` 產生的索引檔。每次改了 ctl 檔都要重跑一次 |
| 測站資料 | `open file.ctl`，見[測站資料](stations.md) |
| OPeNDAP | `sdfopen http://...` |

開啟後，`q file` 列出變數，`q ctlinfo` 顯示完整的描述，用 `sdfopen` 開的檔案也可以。

```grads
sdfopen cloud.nc
q file
```

```text title="輸出"
File 1 : Made-up cumulus clouds for the documentation of opengrads-hpc
  Descriptor: cloud.nc
  Binary: cloud.nc
  Type = Gridded
  Xsize = 48  Ysize = 48  Zsize = 40  Tsize = 7  Esize = 1
  Number of Variables = 8
     w  40  t,z,y,x  vertical wind
     th  40  t,z,y,x  potential temperature
     qv  40  t,z,y,x  water vapor mixing ratio
     qc  40  t,z,y,x  cloud water mixing ratio
     u  40  z  mean eastward wind
     v  40  z  mean northward wind
     rho  40  z  air density
     p  40  z  pressure
```

變數名稱不限長度，也可以用數字開頭，例如 `2m_temperature` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.18+</span>。大小寫都可以。名稱裡有運算符號時會換成底線：`T-surface` 要寫成 `t_surface`。

`sdfopen` 在檔案裡找不到的座標會改用編號，並顯示訊息，例如 `X counts grid points`、`T counts its steps`。這時座標軸是格點編號，不是度數或日期。時間間隔不到一分鐘、或時間單位 GrADS 看不懂時也一樣 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.18+</span>，用 `set t 5` 選時間就好。要有正確的座標，就寫一個 ctl 檔。

## 寫 ctl 檔 {#write-a-descriptor}

ctl 檔是一個小文字檔，說明資料在哪裡、座標軸代表什麼。下面這個對應一般的二進位檔：

```text title="monthly.ctl"
dset ^monthly.dat
title ten years of monthly surface temperature
options little_endian
undef -9.99e8
xdef 72 linear 0 5
ydef 37 linear -90 5
zdef 1 levels 1000
tdef 120 linear jan2011 1mo
vars 1
sst 0 99 surface temperature [K]
endvars
```

| 這一行 | 意思 |
| --- | --- |
| `dset ^file.dat` | 資料檔。`^` 表示和 ctl 檔同一個資料夾 |
| `undef -9.99e8` | 代表缺值的數字 |
| `xdef 72 linear 0 5` | 72 行，從 0 度開始，間隔 5 度 |
| `ydef 37 levels -90 -85 ...` | 不等距時，把每個值都列出來 |
| `zdef 40 linear 25 50` | 高度，hPa 由大到小，或用公尺 |
| `tdef 24 linear 00z01jul2024 1hr` | 第一個時間和間隔：`mn`、`hr`、`dy`、`mo`、`yr` |
| `options little_endian` | 也可以用 `big_endian`、`yrev`（第一列在北邊）、`zrev`、`sequential`（Fortran 記錄） |
| `sst 0 99 text` | 名稱、層數（0 代表地面場）、99、說明 |

## 用 ctl 檔開 NetCDF 與 HDF5 {#netcdf-and-hdf5-with-a-descriptor}

加上 `dtype netcdf`，並寫出每個變數在檔案裡的名稱和維度順序。只隨高度變化的參考剖面只要寫 `z`。

```text title="cloud.ctl"
dset ^cloud.nc
title small cumulus clouds
dtype netcdf
undef -9.99e8
xdef 48 linear 0.0625 0.125
ydef 48 linear 0.0625 0.125
zdef 40 linear 25 50
tdef 7 linear 04:00z01jul2024 10mn
vars 4
w=>w     40 t,z,y,x vertical wind [m/s]
th=>th   40 t,z,y,x potential temperature [K]
qc=>qc   40 t,z,y,x cloud water [kg/kg]
rho=>rho 40 z       air density [kg/m^3]
endvars
```

`=>` 左邊是檔案裡的名稱，右邊是在 GrADS 裡用的名稱。HDF5 用 `dtype hdf5_grid`，名稱可以帶路徑：`/group/qc=>qc`。

變數多了一個維度（例如預報時效或土壤層）時，在那個位置寫要用第幾個，從 0 算起：`swc=>swc1 0 t,0,y,x`。

## 很多檔案當成一個 {#many-files-as-one}

每個檔案只有一段時間時，把日期寫進檔名並加上 `options template`，GrADS 會自己開對的檔案。

```text
dset ^run.%y4%m2%d2_%h2.nc
options template
tdef 72 linear 00z01jul2024 1hr
```

| 代碼 | 代表 |
| --- | --- |
| `%y4` `%m2` `%d2` `%h2` `%n2` | 年、月、日、時、分 |
| `%t6` | 第幾個時間，六位數：000001 |
| `%tm1` | 同上，從 0 開始 |
| `%e` | 系集成員名稱 |

每個檔案都用自己的 `scale_factor`、`add_offset` 和缺值來換算 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.18+</span>。ERA5 這類再分析資料，每個月的檔案都不一樣。

`sdfopen` 能讀的 NetCDF 只要寫三行，再用 `xdfopen run.xdf` 開啟。`time` 是檔案裡時間維度的名稱：

```text title="run.xdf"
dset ^run.%y4%m2%d2.nc
options template
tdef time 72 linear 00z01jul2024 1hr
```

檔案裡有系集時，所有成員都會開啟；第一個檔案不在也沒關係 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.18+</span>。每個成員各有檔案時，檔名裡用 `%e`，再列出成員 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.18+</span>：

```text title="members.xdf"
dset ^%e.%y4%m2%d2.nc
options template
tdef time 72 linear 00z01jul2024 1hr
edef %nodim% 3 names c00 p01 p02
```

## 模式網格 {#model-grids}

| 模式 | 作法 |
| --- | --- |
| VVM 等以公尺為座標的模式 | `sdfopen` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.9+</span> 會把公尺換算成度，面積和梯度才會正確。模式範圍的中心在 0 度 |
| WRF | `sdfopen` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span> 可以快速看 `wrfout`，座標軸是格點編號，不含交錯網格上的風。要畫地圖請先轉檔，例如用 ARWpost |
| BP5 | `bpopen` 會自己找出變數、座標和時間。見 [BP5.md](https://github.com/Lance798/opengrads-hpc/blob/main/docs/BP5.md) |
