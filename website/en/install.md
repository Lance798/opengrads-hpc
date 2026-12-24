# Install

Download the archive for your computer from the
[latest release](https://github.com/Lance798/opengrads-hpc/releases/latest) and unpack
it. Everything it needs is inside; you don't need to be an administrator.

| Computer | File |
| --- | --- |
| Linux with an Intel or AMD processor, WSL on Windows | `opengrads-hpc-%VERSION%-linux-x86_64.tar.gz` |
| Linux with an ARM processor | `opengrads-hpc-%VERSION%-linux-aarch64.tar.gz` |
| Mac with an Apple chip | `opengrads-hpc-%VERSION%-macos-arm64.tar.gz` |

For example on a Linux cluster:

```bash
curl -LO https://github.com/Lance798/opengrads-hpc/releases/download/v%VERSION%/opengrads-hpc-%VERSION%-linux-x86_64.tar.gz
tar -xzf opengrads-hpc-%VERSION%-linux-x86_64.tar.gz
cd opengrads-hpc-%VERSION%-linux-x86_64
./opengrads -l
```

The `ga->` prompt appears. Go on with [First plots](quickstart.md); `quit` ends GrADS.

## Start it from anywhere

Add the folder to `PATH` in `~/.bashrc` (on a Mac `~/.zshrc`), then open a new terminal:

```bash
export PATH="$HOME/opengrads-hpc-%VERSION%-linux-x86_64:$PATH"
```

From 1.0.17 a link works as well: `ln -s ~/opengrads-hpc-%VERSION%-linux-x86_64/opengrads ~/bin/`.

## A window, or pictures in the terminal

| Where you work | What happens |
| --- | --- |
| Linux desktop, WSL on Windows 11, or `ssh -X` | Pictures appear in a window |
| `ssh` in iTerm2, kitty, WezTerm, Windows Terminal, and others, with tmux | Pictures appear beside the prompt, see [Pictures in the terminal](terminal.md) |
| Mac | In a window with [XQuartz](https://www.xquartz.org), otherwise in the terminal |
| None of these | GrADS works without a display. `gxprint` saves pictures |

## Options

| Option | What it does |
| --- | --- |
| `-l`, `-p` | Landscape or portrait, without being asked |
| `-b` | No display, for batch jobs |
| `-c "run plot.gs"` | Runs this command first |
| `-x` | Ends after it |
| `-j 8` <span class="since" title="Only in opengrads-hpc, since this version">1.0.0+</span> | Processor cores for calculations; four without it |
| `-d Term` <span class="since" title="Only in opengrads-hpc, since this version">1.0.10+</span> | Pictures in the terminal |
| `-g 1200x900` | Size of the window |

They can be joined, as in `opengrads -blc "run plot.gs"`.

## Update

GrADS says when a new version is out. It is installed with

```bash
opengrads --update
```

The folder keeps its name and place, and the version before is kept beside it, as
`.previous`. `opengrads --update 1.0.16` installs a certain version.

## Build it yourself

For other computers, or to change the source, see the
[build guide](https://github.com/Lance798/opengrads-hpc/blob/main/docs/INSTALL.md).
