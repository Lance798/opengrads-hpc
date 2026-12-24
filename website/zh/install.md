# 安裝

從[最新的 release](https://github.com/Lance798/opengrads-hpc/releases/latest) 下載符合你電腦的壓縮檔，解開就能用。需要的東西都包在裡面，不需要管理者權限。

| 電腦 | 檔案 |
| --- | --- |
| Linux（Intel 或 AMD）、Windows 的 WSL | `opengrads-hpc-%VERSION%-linux-x86_64.tar.gz` |
| Linux（ARM） | `opengrads-hpc-%VERSION%-linux-aarch64.tar.gz` |
| Mac（Apple 晶片） | `opengrads-hpc-%VERSION%-macos-arm64.tar.gz` |

以 Linux 叢集為例：

```bash
curl -LO https://github.com/Lance798/opengrads-hpc/releases/download/v%VERSION%/opengrads-hpc-%VERSION%-linux-x86_64.tar.gz
tar -xzf opengrads-hpc-%VERSION%-linux-x86_64.tar.gz
cd opengrads-hpc-%VERSION%-linux-x86_64
./opengrads -l
```

出現 `ga->` 就可以開始用了，接著看[五分鐘畫出第一張圖](quickstart.md)。`quit` 離開。

## 在任何資料夾啟動 {#start-it-from-anywhere}

在 `~/.bashrc`（Mac 是 `~/.zshrc`）把資料夾加進 `PATH`，再開一個新的終端機：

```bash
export PATH="$HOME/opengrads-hpc-%VERSION%-linux-x86_64:$PATH"
```

從 1.0.17 起也可以用連結：`ln -s ~/opengrads-hpc-%VERSION%-linux-x86_64/opengrads ~/bin/`。

## 視窗，或在終端機看圖 {#a-window-or-pictures-in-the-terminal}

| 工作環境 | 結果 |
| --- | --- |
| Linux 桌面、Windows 11 的 WSL、`ssh -X` | 圖顯示在視窗裡 |
| 用 iTerm2、kitty、WezTerm、Windows Terminal 等 `ssh` 加上 tmux | 圖顯示在命令列旁邊，見[在終端機看圖](terminal.md) |
| Mac | 裝了 [XQuartz](https://www.xquartz.org) 會用視窗，否則在終端機裡 |
| 以上都不是 | 不顯示圖，但可以用 `gxprint` 存檔 |

## 啟動選項 {#options}

| 選項 | 作用 |
| --- | --- |
| `-l`, `-p` | 橫式或直式，不再詢問 |
| `-b` | 不開視窗，批次用 |
| `-c "run plot.gs"` | 啟動後先執行這個指令 |
| `-x` | 執行完就離開 |
| `-j 8` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.0+</span> | 計算用的核心數，預設四個 |
| `-d Term` <span class="since" title="只有 opengrads-hpc 有，從這一版開始">1.0.10+</span> | 在終端機顯示圖 |
| `-g 1200x900` | 視窗大小 |

可以合在一起寫，例如 `opengrads -blc "run plot.gs"`。

## 更新 {#update}

有新版本時，啟動時會提醒。更新只要一行：

```bash
opengrads --update
```

資料夾的名稱和位置不變，前一版會留在旁邊（名稱加上 `.previous`）。`opengrads --update 1.0.16` 可以指定版本。

## 自行編譯 {#build-it-yourself}

其他平台，或想修改原始碼，請看[編譯說明](https://github.com/Lance798/opengrads-hpc/blob/main/docs/INSTALL.md)（英文）。
