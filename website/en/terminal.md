# Terminal and prompt

## Pictures in the terminal <span class="since" title="Only in opengrads-hpc, since this version">1.0.10+</span> {#pictures-in-the-terminal data-toc-label="Pictures in the terminal"}

On a remote computer you don't need `ssh -X`. Start tmux, then GrADS: the picture
appears in a pane beside the prompt and changes with every command.

```bash
ssh cluster
tmux
opengrads -l
```

The terminal has to be one that shows pictures: iTerm2, WezTerm, kitty, Ghostty, Konsole,
foot, or Windows Terminal. If GrADS opens a window instead, or finds no display, ask for
it with `opengrads -l -d Term`.

| Setting, before you start GrADS | What it does |
| --- | --- |
| `export GA_TERM_PANE=60%` | Width of the picture pane |
| `export GA_TERM_SCALE=1` | Smaller pictures, faster over a slow connection |
| `export GA_TERM_ANIM=gif` | An animation stays as a repeating GIF, in iTerm2 |
| `export GA_TERM_MODE=inline` | Pictures below the commands, without tmux |
| `export OPENGRADS_TERM=1` | Always in the terminal, never a window |

Windows Terminal with tmux 3.4 also needs `export GA_TERM_PROTOCOL=sixel`. More on
terminals, tmux, and what to do when no picture appears is in
[TERMINAL.md](https://github.com/Lance798/opengrads-hpc/blob/main/docs/TERMINAL.md).

## At the prompt

| Key or command | What it does |
| --- | --- |
| ++tab++ <span class="since" title="Only in opengrads-hpc, since this version">1.0.12+</span> | Completes commands, settings, variables, functions, and file names |
| ++up++ <span class="since" title="Only in opengrads-hpc, since this version">1.0.16+</span> | The last command that begins with what you typed |
| ++ctrl+r++ | Searches earlier commands |
| ++ctrl+c++ <span class="since" title="Only in opengrads-hpc, since this version">1.0.10+</span> | Stops a calculation or a script, from 1.0.17 also a plot or a file that is half done; clears a line being typed. Never ends GrADS |
| `undo` <span class="since" title="Only in opengrads-hpc, since this version">1.0.8+</span> | Takes back the last command that changed the picture, also `c`, from 1.0.18 also an animation |
| `history` | Lists the commands so far. `repeat 12` runs number 12 again |
| `help` | Lists commands and where to read more |
| `!ls` | Runs a command of the shell |
| `open ~/data/run.ctl` <span class="since" title="Only in opengrads-hpc, since this version">1.0.12+</span> | `~` stands for your home folder |

A command that fails shows how it is used <span class="since" title="Only in opengrads-hpc, since this version">1.0.12+</span>:

```grads
open model.ctl
d aave(ts,x=1,x=5)
set gxot shaded
```

```text title="Output"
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

## The mouse

Type `zoom`, then drag a box on the picture, in a window or in tmux <span class="since" title="Only in opengrads-hpc, since this version">1.0.17+</span>. `q pos`
waits for a click and gives the place on the page; `q xy2w` turns it into longitude and
latitude.
