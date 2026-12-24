# 腳本

腳本是一個文字檔，把 GrADS 指令放在引號裡，再加上一些邏輯。打檔名就會執行：`map` 會執行目前資料夾的 `map.gs`。

## 第一個腳本 {#a-first-script}

```grads title="map.gs"
* everything in quotes is a command; a star begins a comment
'reinit'
'open model.ctl'
'set lon 60 180'
'set lat 0 60'
'set lev 500'
'set gxout shaded'
'd ta-273.15'
'cbarn'
'draw title Temperature at 500 hPa [C]'
'gxprint map.png white'
```

```grads
map
```

`gxprint map.gs` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span> 可以讓 GrADS 替畫面上的圖寫出這樣的腳本。

## 變數與迴圈 {#variables-and-loops}

引號外面是變數，寫在一起就會接成一個字串。下面對每一層各畫一張圖並存檔：

```grads title="levels.gs"
'reinit'
'open model.ctl'
'set gxout shaded'
z = 1
while (z <= 7)
  'c'
  'set grads off'
  'set z 'z
  lev = subwrd(result,4)
  'd ta-273.15'
  'cbarn'
  'draw title Temperature at 'lev' hPa'
  'gxprint ta_'lev'.png white'
  z = z + 1
endwhile
say 'done'
```

```grads
levels
```

![迴圈畫出的最後一張：100 hPa 溫度](img/scripts-levels.webp){ width="640" loading=lazy }

`result` 是上一個指令印出的文字。`subwrd(result,4)` 取第四個字，`sublin(result,2)` 取第二行，`subwrd(sublin(result,2),4)` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span> 兩個一起用。想知道某個指令會印出什麼，先在命令列打一次。

## 引數 {#arguments}

腳本名稱後面的文字會放進 `args`：

```grads title="section.gs"
function main(args)
lat = subwrd(args,1)
var = subwrd(args,2)
if (var = '')
  say 'Usage: section latitude variable'
  return
endif
'open model.ctl'
'set lat 'lat
'set lev 1000 100'
'set zlog on'
'set gxout shaded'
'd 'var
'cbarn'
'draw title 'var' at 'lat' degrees'
return
```

```grads
section 34 ua
```

![用有引數的腳本畫出的剖面](img/scripts-section.webp){ width="640" loading=lazy }

| 要寫 | 這樣寫 |
| --- | --- |
| 比較：等於、不等於、且、或 | `=`、`!=`、`&`、`\|` |
| 印出文字 | `say 'level 'lev` |
| 請使用者輸入 | `pull answer` |
| 數字格式 | `math_format('%.1f',x)` |
| 四捨五入、取整數、開根號、次方 | `math_nint(x)`、`math_int(x)`、`math_sqrt(x)`、`math_pow(x,2)` |
| 是不是數字 | `valnum(x)`：0 不是、1 整數、2 小數 |
| 讀寫檔案 | `rec=read('list.txt')` 後，`sublin(rec,2)` 是內容；`write('out.txt',text)` |
| 用編號存很多值 | `v.1 = 5`，`v.i` 會代入 `i` 的值 |

## 多張圖共用一個色標 {#panels-with-one-color-bar}

先固定間隔和顏色，一個色標才能適用每一張。`set parea` 決定每張圖的圖框位置。

```grads title="panels.gs"
'reinit'
'open model.ctl'
'set lon 60 180'
'set lat 0 60'
'set xlopts 1 3 0.09'
'set ylopts 1 3 0.09'
t = 1
while (t <= 4)
* two columns and two rows, in inches from the lower left corner
  x = 0.8 + 5.1 * math_mod(t-1,2)
  y = 4.7 - 3.4 * math_int((t-1)/2)
  'set parea 'x' 'x+4.6' 'y' 'y+2.6
  'set t 't
  'q time'
  date = subwrd(result,3)
  day = substr(date,4,5)
  'color -40 40 10 -kind blue->white->red'
  'set grads off'
  'd ts-273.15'
  'draw title 'day
  t = t + 1
endwhile
'xcbar 2.5 8.5 0.5 0.7 -edge triangle'
```

```grads
panels
```

![一頁四天，共用一個色標](img/scripts-panels.webp){ width="640" loading=lazy }

## 內插到某個高度 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span> {#interpolate-to-a-height data-toc-label="內插到某個高度"}

`pinterp`、`zinterp` 等內附函數要先在開頭寫一次 `rc = gsfallow('on')`，它們會傳回結果的變數名稱。

```grads title="height.gs"
rc = gsfallow('on')
'reinit'
'open model.ctl'
'set lon 60 180'
'set lat 0 60'
'set gxout shaded'
'set grads off'
'd 'zinterp('ta','zg',3000)'-273.15'
'cbarn'
'draw title Temperature at 3000 m [C]'
```

```grads
height
```

![內插到 3000 m 的溫度](img/scripts-height.webp){ width="640" loading=lazy }

## 腳本放在哪裡 {#where-grads-looks-for-scripts}

先找目前的資料夾，再找 `GASCRP` 裡的資料夾，最後是內附的腳本。把自己的腳本放在同一個資料夾，並在 `~/.bashrc` 加上：

```bash
export GASCRP="$HOME/grads-scripts"
```

`help scripts` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.18+</span> 會列出全部，`help subplot` 會顯示單一腳本的用法。自己的腳本只要在第一行寫 `* section - 沿緯度的剖面：section 34 ua`，也查得到。

| 內附腳本 | 作用 |
| --- | --- |
| `cbarn`, `xcbar` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> | 色標 |
| `color` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> | 用名稱設定間隔與顏色 |
| `subplot` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.9+</span> | 一頁多張圖 |
| `plot`, `legend` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.9+</span> | 多條線加圖例 |
| `animate` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span> | 讓畫面上的圖動起來 |
| `basemap` | 塗滿陸地或海洋 |
| `hatch` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.13+</span> | 在符合條件的地方畫斜線 |
| `zoom` | 用滑鼠框選放大 |
| `windrose`, `hist` | 風花圖、直方圖 |
| `plotskew` | 斜溫圖 |
| `vvmtopo` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.15+</span> | VVM 交錯網格風場用的地形高度 |
