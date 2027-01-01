# 在 Jupyter notebook 裡使用 GrADS

[English](README.md)

以 `%%grads` 開頭的 cell 會交給 GrADS 執行，圖直接顯示在下方。GrADS 在各個 cell 之間
保持開啟，資料可以用 xarray 在 Python 和 GrADS 之間互傳。

## 安裝

這個套件不含 GrADS 本身，請先下載並解開
[release](https://github.com/Lance798/opengrads-hpc/releases)。接著在 notebook 使用的
Python 環境（3.9 以上，Linux 或 macOS）執行：

```bash
pip install "git+https://github.com/Lance798/opengrads-hpc.git@claude/adoring-volta-r1kca8#subdirectory=python"
```

## 使用

```python
%env GRADS_EXE=/path/to/opengrads-hpc/opengrads
%load_ext opengrads_hpc
```

如果 `opengrads` 已經在 `PATH` 裡，就不用設 `GRADS_EXE`。

```text
%%grads
sdfopen in.nc
set gxout shaded
d t2m
cbarn
```

```python
from opengrads_hpc import ga

t2m = ga.get("t2m")                       # 目前維度範圍的資料，xarray.DataArray
ga.put("anom", t2m - t2m.mean("lon"))     # 之後在 GrADS 裡：d anom
```

| | |
| --- | --- |
| `%grads q dims` | 執行一個指令。`{name}`、`$name` 會換成 Python 變數的值。 |
| `%grads run plot.gs` | 執行你的 `.gs` 檔。 |
| `%%grads` | 整格都是 GrADS 指令；只要有一行以引號開頭，就當成 script 執行。 |
| `%%grads --gs` | 指定整格都是 script。 |
| `%%grads -n`、`-w 900`、`-k` | 不顯示圖、設定圖的寬度、黑色背景。 |
| `%grads_restart -p -j 8` | 用命令列選項重新啟動：直式頁面、8 個執行緒。 |
| `ga("set t 2")` | 從 Python 對同一個 GrADS 下指令，回傳文字；出錯時是 `GradsError`。 |
| `ga.get("ave(t2m,t=1,t=4)")` | 把運算式的結果取成 `xarray.DataArray`，缺測值是 NaN。 |
| `ga.put("name", field)` | 用 `xarray.DataArray` 在 GrADS 裡定義變數。 |
| `ga.show()` | 在 Python 的 cell 裡顯示目前的圖。 |

## 使用須知

- 按停止鍵只會中斷正在執行的指令，已開的檔案和設定都還在。
- script 裡有 `'quit'` 會結束 GrADS，檔案會關閉，也沒有圖可以顯示；它用 `gxprint` 存的檔案還在。
- script 用 `pull` 要求輸入時，Linux 上會出現輸入框；macOS 上會一直等待，請按停止鍵。
- `put` 會在 GrADS 裡多開一個檔案，佔用下一個編號。沒有時間軸的資料，在任何時間都能用。
  有多個高度層的資料，要先用 `set dfile <編號>` 切到它的檔案。
- 全球資料用 `get` 取回時，不含和 0 度重複的 360 度。
- GrADS 在啟動時的目錄工作；`%cd` 之後請用完整路徑，或執行 `%grads_restart`。
- 不能在圖上點選位置；動畫只會顯示最後一格。

## 測試

`pytests/TestNotebook.py` 會執行真的 notebook，做法寫在檔案開頭。
