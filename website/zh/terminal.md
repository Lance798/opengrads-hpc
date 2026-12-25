# 終端機與命令列

## 在終端機看圖 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.10+</span> {#pictures-in-the-terminal data-toc-label="在終端機看圖"}

在遠端主機上不需要 `ssh -X`。先開 tmux 再啟動 GrADS，圖會顯示在命令列旁邊的窗格，每下一個指令就更新。

```bash
ssh cluster
tmux
opengrads -l
```

終端機要能顯示圖片：iTerm2、WezTerm、kitty、Ghostty、Konsole、foot、Windows Terminal。如果 GrADS 開了視窗，或說找不到顯示裝置，用 `opengrads -l -d Term` 指定。

| 啟動前的設定 | 作用 |
| --- | --- |
| `export GA_TERM_PANE=60%` | 圖片窗格的寬度 |
| `export GA_TERM_SCALE=1` | 圖檔較小，連線慢時較快 |
| `export GA_TERM_ANIM=gif` | 動畫播完留成循環 GIF（iTerm2） |
| `export GA_TERM_MODE=inline` | 圖印在指令下方，不用 tmux |
| `export OPENGRADS_TERM=1` | 一律用終端機，不開視窗 |

Windows Terminal 配 tmux 3.4 時還要設 `export GA_TERM_PROTOCOL=sixel`。各種終端機、tmux 的細節，以及看不到圖時怎麼辦，見[TERMINAL.md](https://github.com/Lance798/opengrads-hpc/blob/main/docs/TERMINAL.md)（英文）。

## 命令列的操作 {#at-the-prompt}

| 按鍵或指令 | 作用 |
| --- | --- |
| ++tab++ <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.12+</span> | 補全指令、設定、變數、函數、檔名 |
| ++up++ <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.16+</span> | 找出上一個以目前文字開頭的指令 |
| ++ctrl+r++ | 搜尋以前的指令 |
| ++ctrl+c++ <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.10+</span> | 停止計算或腳本，1.0.17 起畫圖、存檔途中也能停；正在打字時則清掉這一行。不會結束 GrADS |
| `undo` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.8+</span> | 復原上一個改變畫面的指令，包括 `c`；1.0.18 起也包括動畫 |
| `history` | 列出下過的指令。`repeat 12` 再執行第 12 個 |
| `help set clevs` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.18+</span> | 查用法，見[下面](#look-something-up) |
| `!ls` | 執行 shell 指令 |
| `open ~/data/run.ctl` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.12+</span> | `~` 代表家目錄 |

指令打錯時會顯示用法 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.12+</span>：

```grads
open model.ctl
d aave(ts,x=1,x=5)
set gxot shaded
```

```text title="輸出"
Error from AAVE:  Too many or too few args
                  5 arguments expected 
Operation Error:  Error from aave function
  Error ocurred at column 1
DISPLAY error:  Invalid expression 
  Expression = aave(ts,x=1,x=5)
  Usage: aave(expr, xdim1, xdim2, ydim1, ydim2)  or  aave(expr, g)    (weighted by latitude)
  e.g.   aave(ts, lon=0, lon=360, lat=-90, lat=90)
SET error: Invalid operand
  Operand = gxot shaded

  Did you mean: gxout, wxopt?
  Usage: set gxout contour|shaded|grfill|line|bar|vector|stream|barb|grid|print|stat|...
  e.g.   set gxout shaded
```

## 查用法 <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.18+</span> {#look-something-up data-toc-label="查用法"}

不記得怎麼打時，用 `help` 查指令、設定、函數或腳本：

```grads
help set clevs
```

```text title="輸出"
set clevs:  The contour levels, one by one. For one plot.
  Usage: set clevs level1 level2 ... levelN
  e.g.   set clevs 270 280 290 300
  More:  http://cola.gmu.edu/grads/gadoc/gradcomdsetclevs.html
```

| 輸入 | 會看到 |
| --- | --- |
| `help ave`, `help set gxout`, `help q dims` | 函數、設定、查詢 |
| `help color`, `help animate` | 腳本自己的說明，自己寫的也可以 |
| `help shaded` | 這個字是哪個設定的選項 |
| `help pressure`, `help wind speed` | 找不到同名的，就列出說明裡提到它的 |
| `help scripts`, `help functions`, `help set`, `help draw`, `help query`, `help commands` | 列出該類全部，每項一行說明 |
| `help language` | 腳本語言有什麼：`while`、`subwrd`、`math_format` 等 |

## 滑鼠 {#the-mouse}

打 `zoom` 後在圖上拖曳出一個方框就會放大，視窗和 tmux <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.17+</span> 都可以。`q pos` 會等你點一下並傳回頁面座標，`q xy2w` 再換成經緯度。
