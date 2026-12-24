# 動畫

## 一個變數 {#one-variable}

平面圖加上一段時間，`d` 就會一張一張播放：

```grads
open cloud.ctl
set mpdraw off
set gxout shaded
set clevs 1 50 100 200 300
set t 1 last
d zint(qc*rho)*1000
```

`set loopincr 3` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.16+</span> 每三個時間才畫一張。

## 整張圖一起動 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span> {#the-whole-picture data-toc-label="整張圖一起動"}

兩個變數疊在一起時不能這樣做，因為每個 `d` 會自己跑完所有時間。先把某一個時間的圖畫成想要的樣子，再打 `animate`，它會對每個時間重畫整張圖，間隔和顏色都相同。

```grads
open cloud.ctl
set mpdraw off
set t 3
color 0 400 50 -kind white->(30,90,160)
d zint(qc*rho)*1000
xcbar -edge triangle
set gxout contour
set ccolor 2
set clevs 0.5 1 2
d w(z=12)
draw title Cloud water path and rising air
animate
```

![最後一張：雲水路徑加垂直風等值線](img/animation-whole.webp){ width="640" loading=lazy }

| 指令 | 播放範圍 |
| --- | --- |
| `animate` | 所有時間 |
| `animate 1 24` | 第 1 到 24 個時間 |
| `animate 1 last 6` | 每 6 個取一張 |
| `animate z 1 20` | 改成一層一層往上 |
| `animate -sec 0.5` | 每張停 0.5 秒 |
| `animate -free` | 每張圖各自決定間隔 |
| `animate -gs movie` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.18+</span> | 不播放，改寫成有迴圈的腳本 |

中途可以按 Ctrl-C 停下來。播完或停下來之後，`undo` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.18+</span> 會回到播放前的圖。

## 變成自己的迴圈 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.18+</span> {#a-loop-to-change data-toc-label="變成自己的迴圈"}

想要 `animate` 沒有的功能，就讓它先寫好腳本，自己再改。先照上面畫好某一個時間的圖，然後：

<!-- grads: skip -->

```grads
animate -gs movie
```

`movie.gs` 會開檔、用 `while` 跑過每個時間，畫圖的部分放在函數 `frame(t)` 裡：

<!-- grads: skip -->

```grads title="movie.gs"
'set dbuff on'
t = 1
while (t <= 7)
  rc = frame(t)
  'swap'
  t = t + 1
endwhile
```

把自己的指令加進 `frame` 就好，例如再畫一張小圖，或會變的標題：函數最後時間已經放在變數 `label`，在 `return` 前加一行 `'draw title Cloud water at 'label`，標題就會跟著時間變。改過的請另存檔名，因為 `animate` 會覆蓋它自己寫的腳本。

## 存成影片 {#as-a-movie}

`-png` 會同時把每一張存成檔案，再用其他程式合成：

<!-- grads: skip -->

```grads
animate -png frame
```

```bash
ffmpeg -framerate 6 -i frame%03d.png -pix_fmt yuv420p clouds.mp4
magick -delay 15 frame*.png clouds.gif
```

在能顯示圖片的終端機裡，播完後會以循環 GIF 留在命令列旁邊。見[在終端機看圖](terminal.md)。
