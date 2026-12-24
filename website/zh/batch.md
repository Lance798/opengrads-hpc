# 大量出圖與批次作業

## 不開視窗 {#without-a-window}

```bash
opengrads -blc "run plots.gs"
```

| 選項 | 作用 |
| --- | --- |
| `-b` | 不開視窗，用 `gxprint` 存圖 |
| `-l`, `-p` | 橫式或直式頁面 |
| `-c "command"` | 啟動後先執行這個指令 |
| `-x` | 執行完就離開 |
| `-j 8` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.0+</span> | 計算用八個執行緒，不寫是四個 |

沒有 `-x` 時，腳本最後要有 `'quit'`。用 `-c` 帶的指令執行到一半按 Ctrl-C，會連 GrADS 一起結束。

## 從檔案或管線餵指令 {#commands-from-a-file-or-a-pipe}

```bash
opengrads -bl < commands.txt

opengrads -bl << EOF
open model.ctl
set gxout shaded
d ts
gxprint ts.png white
EOF
```

輸入結束，GrADS 就會結束。

## 每個檔案或時間一張圖 {#a-plot-for-each-file-or-time}

```bash
for day in 01 02 03; do
  opengrads -blxc "run daily.gs run.202407$day.nc"
done
```

<!-- grads: skip -->

```grads title="daily.gs"
function main(args)
file = subwrd(args,1)
'sdfopen 'file
'set gxout shaded'
'd t2m-273.15'
'cbarn'
'gxprint 'file'.png white'
```

## 在叢集上 {#on-a-cluster}

申請的核心數要和 `-j` 一致。以 Slurm 為例：

```bash
#!/bin/bash
#SBATCH --job-name=plots
#SBATCH --cpus-per-task=8
#SBATCH --time=00:30:00
$HOME/opengrads-hpc-%VERSION%-linux-x86_64/opengrads -j $SLURM_CPUS_PER_TASK -blxc "run plots.gs"
```

很多張互不相關的圖，拆成幾個各用一兩個執行緒的作業，會比一個作業用很多執行緒快。在登入節點請用 `-j 1` 或 `-j 2`。

## 更快 {#faster}

| 作法 | 原因 |
| --- | --- |
| 要畫兩次的先 `define` | 只讀取和計算一次 |
| 平均剖面用 `d aave(th,g)` | 每一層只讀一次 |
| 細網格用 `set gxout grfill` | 比等值線快，PDF 也較小 |
| 長迴圈裡 `set undo off` | 不保留前面的圖 |
| `q performance` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.16+</span> | 告訴你時間花在哪裡 |
