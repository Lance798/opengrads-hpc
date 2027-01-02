# Terminal display

The terminal display shows GrADS pictures inside the terminal instead of an
X window. It needs no X server and no `ssh -X`, so it suits work on a remote
cluster from iTerm2: the picture appears in a pane next to the `ga->` prompt
and updates after each command.

```text
┌──────────────────────────┬──────────────────────────┐
│ ga-> sdfopen model.nc    │                          │
│ ga-> set gxout shaded    │      (current plot)      │
│ ga-> d t                 │                          │
│ ga->                     │                          │
└──────────────────────────┴──────────────────────────┘
```

It works in terminals that show pictures: iTerm2 and WezTerm, kitty,
Ghostty and Konsole, and those that show sixel (foot, mlterm, Windows
Terminal, xterm started as `xterm -ti vt340`). GrADS finds out which kind the terminal is,
and in one that shows none, `-d Term` says so and stops. See
[Which terminals](#which-terminals).

## Quick start over ssh

```bash
ssh cluster
tmux                      # or: tmux attach, tmux -CC
./opengrads               # picks the terminal display by itself
```

GrADS splits a pane off to the right and shows the picture there. When
GrADS quits, the pane closes. Outside tmux, run `./opengrads -l -d Term`
in an interactive terminal to show each picture below its command.
For redirected output use `GA_TERM_MODE=file` with `GA_TERM_DIR` set to
a directory where you want to keep the PNG.

On Linux, `./opengrads -l` alone also tries Term in an interactive session
when `DISPLAY` is empty and the plug-in is installed. If the terminal
cannot display graphics, this automatic mode prints the location of the
image files. Explicit display options such as `-d X11` take precedence.

With no arguments the launcher picks the terminal display when there is no `DISPLAY`, GrADS
runs inside tmux, and the terminal says it shows pictures: iTerm2 sets `LC_TERMINAL`, which ssh
forwards along with the other `LC_*` variables; WezTerm, kitty, Ghostty,
mintty, foot and mlterm set `TERM_PROGRAM`, `TERM` or `KITTY_WINDOW_ID`. If
it then turns out to show none, the pictures go to files. If your ssh or
server configuration does not forward these, ask for the terminal display
explicitly:

```bash
OPENGRADS_TERM=1 ./opengrads     # or: ./opengrads -l -d Term
```

`OPENGRADS_TERM=0` turns the automatic choice off. With an X server
available (`ssh -X`), the launcher keeps using the X window unless
`OPENGRADS_TERM=1` is set.

## Which terminals

When it starts, the display works out which pictures the terminal shows,
and uses the first it can:

| Pictures | Terminals |
|---|---|
| iTerm2 inline images | iTerm2, WezTerm, mintty, VS Code (with images turned on) |
| kitty graphics | kitty, Ghostty, Konsole |
| sixel | foot, mlterm, Windows Terminal 1.22, xterm started as `xterm -ti vt340`, and others |

iTerm2 and WezTerm say who they are in the environment (`LC_TERMINAL`,
`TERM_PROGRAM`) and are not asked. Any other terminal is asked, with a
kitty graphics query, XTVERSION (the terminal's name), the size of a
character cell in pixels, and Device Attributes, which every terminal
answers and which tell whether it shows sixel. The answers take
milliseconds, two seconds at most over a very slow link, and nothing shows
on the screen. Only when the terminal does not answer does GrADS go by
`TERM` (`xterm-kitty`, `foot`, ...).

Inside tmux the terminal cannot be asked, but tmux has asked it already:
GrADS goes by the name tmux got back (tmux 3.2 and later), and by whether
the terminal told tmux it shows sixel. `tmux -CC` means iTerm2.

A terminal that shows none, such as a plain xterm, GNOME Terminal or the
macOS Terminal, gets no pictures: `-d Term` says why and stops. When the
launcher chose the terminal display by itself, the pictures go to files
instead (`GA_TERM_MODE=file`), and GrADS says where. `GA_TERM_PROTOCOL`
(`iterm2`, `kitty` or `sixel`) names the kind and skips the asking, for a
terminal that shows pictures but does not say so: `xterm -ti vt340` inside
a tmux without sixel, for one, which tmux cannot tell from a plain xterm.

**kitty and Ghostty.** The picture is sent at the size of the cells it
fills, often a tenth of the data. Inside tmux, kitty draws it wherever it
finds its placeholder character, which GrADS writes into the pane as text
(kitty 0.28 and later, Ghostty): tmux moves, hides and redraws it with the
pane, like any text. This needs tmux to run in a UTF-8 locale, as it
normally does. The pane's pictures take two image ids in turn, so the one
shown stays until the next has all come in.

**Konsole.** Konsole shows kitty pictures and sixel, but drops a sixel
picture at any erase in the rows it covers, even one beside it, and tmux
makes such erases for the GrADS pane whenever it scrolls: the picture in
the pane beside would be wiped a band at a time. A kitty picture Konsole
keeps, so in tmux that is what it gets, placed straight at the pane's top
left corner (Konsole has no placeholders). Konsole also keeps it over
whatever tmux draws later, so GrADS takes it away as soon as the pane is
not on the screen (another window, a zoomed pane) and draws it again when
the pane comes back or moves; should GrADS end without taking it away,
the pane's viewer does. That needs tmux 3.4 or later; with an older tmux,
and for pictures printed below the commands, Konsole gets sixel.

**sixel.** The picture goes in up to 256 colours, at the size of the cells
it fills. tmux built with sixel (3.5 and later say so) takes it into the
pane and draws it itself, again whenever it redraws the pane; otherwise it
goes through tmux to the terminal, as iTerm2's pictures do. tmux before 3.3 throws away
anything over 8 bytes a cell of the terminal, and a sixel picture cannot be
sent in parts, so through such a tmux it goes in fewer colours, or smaller,
until it is under 6.

The picture is made for the cells it fills, so GrADS needs their size in
pixels: from tmux, which has it from the terminal, or from the terminal
itself. When neither knows it, GrADS takes cells of 10 x 20 pixels, the
size Windows Terminal draws sixel by, whatever its font. That is the usual
case with Windows Terminal: no size reaches the kernel from Windows, over
ssh or in WSL, and tmux before 3.6 does not ask the terminal. tmux 3.4
does not see that Windows Terminal shows sixel at all; there, set
`GA_TERM_PROTOCOL=sixel`. If a sixel picture comes out too small or too
large for its pane in another terminal, `GA_TERM_CELL=WxH` gives the cell
size, as in `GA_TERM_CELL=9x18`.

The progress bar and looping GIFs are iTerm2's, so other terminals show
neither: an animation is shown frame by frame, and the last frame stays.
The viewer for `file` mode (`grads-termview`) draws iTerm2 inline images
only.

## On a Mac

The macOS archive carries the terminal display too, so in tmux in iTerm2,
WezTerm, kitty or Ghostty on the Mac itself `./opengrads` draws in the
terminal without XQuartz. XQuartz sets `DISPLAY` for the whole login
session, so once it is installed the launcher opens an X window instead;
ask for the terminal by name to keep the pictures in the terminal:

```bash
./opengrads -l -d Term           # or: OPENGRADS_TERM=1 ./opengrads
```

## tmux setup

Both ordinary tmux and iTerm2's tmux integration (`tmux -CC`, where tmux
panes become native iTerm2 splits) work; GrADS tells them apart by itself.
No `.tmux.conf` change is needed.

With ordinary tmux, GrADS draws into its pane through tmux to iTerm2. tmux
3.3 and later block this unless `allow-passthrough` is on; GrADS turns it on
for its pane only. tmux does not place such output at the pane by itself,
so each picture carries its own cursor movement to the pane's top-left
corner, worked out from tmux's layout (status line on top included).

tmux also skips such output, without saying so, while it waits for your
terminal to catch up before redrawing, which on a slow link is often. With
tmux 3.4 or later GrADS sets `allow-passthrough` to `all`, which passes it
on regardless. With any tmux, GrADS checks that tmux passed each picture on
(tmux counts what it sends your terminal) and sends it again if not. A
picture drawn while its pane is not on screen, in another tmux window or
behind a zoomed pane, waits until the pane is back.

**tmux before 3.3** (3.2a is common on clusters, RHEL 9 among them) throws
away everything it holds for your terminal once that is more than 8 bytes
per cell of the terminal, pictures included, and redraws the screen. GrADS
asks tmux which kind it is and, for an older one, sends each picture in
small parts, waiting for tmux to pass each on. On a slow link tmux can still
drop a part. It reports this, and GrADS then repairs the screen and sends the
picture again in smaller parts, which later pictures keep. A note at the
prompt says when this happened. tmux 3.3 or later, or `tmux -CC`, never
throws pictures away like that, and sends them faster.

With `tmux -CC`, iTerm2 draws each pane itself from what runs in it, so
GrADS puts the picture into its pane as a program outside tmux would. This
has been checked against tmux's output in that mode, not yet on iTerm2
itself.

To keep a shell under the picture, like the lower-right pane in Spyder,
split the picture pane once GrADS is running:

```bash
tmux split-window -v -d -t '{right}'
```

The picture is redrawn to fit the smaller pane.

## Settings

| Variable | Meaning | Default |
|---|---|---|
| `GA_TERM_MODE` | `tmux` (picture pane), `inline` (print under the command), `file` (only write the PNG), or `auto` | `inline` on a tty outside tmux, otherwise `auto` (the picture pane). Explicit `auto` and `tmux` require tmux |
| `GA_TERM_PROTOCOL` | `iterm2`, `kitty`, or `sixel`, to use those pictures without asking the terminal; see [Which terminals](#which-terminals) | `auto`: what the terminal shows |
| `GA_TERM_CELL` | A character cell in pixels, `WxH`, for a sixel picture too small or too large for its pane; see [Which terminals](#which-terminals) | what tmux or the terminal says, else `10x20` |
| `GA_TERM_PANE` | Width of the picture pane | `50%` |
| `GA_TERM_WIDTH` | Width of an inline image: `70%` of the terminal, or `80` cells; with iTerm2 also `600px` | `70%` |
| `GA_TERM_SCALE` | Pixels per point, 1 to 4. 2 keeps lines and text sharp on Retina screens | `2` |
| `GA_TERM_ANIM` | `live`, `gif`, or `off`; see [Animation](#animation) | `live` |
| `GA_TERM_PROGRESS` | `auto`, `on` (for every picture), or `off`; see [Progress bar](#progress-bar) | `auto` |
| `GA_TERM_ANIM_DELAY` | Seconds per frame of a looping GIF | `0.2` |
| `GA_TERM_ANIM_MAX` | Most frames kept in one looping GIF | `300` |
| `GA_TERM_ANIM_SCALE` | Size of looping-GIF frames relative to the page, 0.25 to 1 | `1` |
| `GA_TERM_DIR` | Directory that receives `plot.png` and `plot.gif` | a new temporary directory, removed at exit |
| `GA_TERM_VIEWER` | Program that holds the picture pane open, and shows pictures in `file` mode | `libexec/grads-termview`, set by the launcher |
| `GA_TERM_SYNC` | `1` finishes writing and sending each picture before GrADS goes on, for scripts that read `plot.png` at once | off |
| `GA_TERM_TMUX_STEP` | Bytes handed to tmux at a time before waiting for it to pass them on; `0` for no waiting within a picture | worked out from the tmux version and terminal size |
| `GA_TERM_LOG` | A file to log what tmux reported and how each picture was sent | off |

The page is 1000 points along its longer side. Change it with `-g`
(`./opengrads -l -d Term -g 1200x900`) or, while running, with
`set xsize 1200 900`.

In `file` mode, GrADS prints where the PNG goes and the viewer command for
it. Run that command in any pane or window that can read the file, for
example a second ssh session.

## When the picture updates

The picture is sent each time GrADS waits for you: at the prompt, at a
script's `pull`, and at a `q pos`. A command that draws nothing (`q dims`)
sends nothing. Drawing many times in one command sends one picture, unless
the command ends frames along the way; see [Animation](#animation).

Encoding happens in a background thread, so the prompt comes back while the
picture is still being written and sent.

## Animation

A frame ends where the picture is replaced: at each `swap` in
double-buffer mode, or when a page with something on it is cleared. As with
an X window, **every frame is shown, in order, as it is drawn**: the usual
GrADS idioms animate in the picture pane step by step.

```text
ga-> set looping on
ga-> set t 1 24
ga-> d t
```

This is for one variable. For a picture made of several, draw it for one time
and type [`animate`](PICTURE_COMMANDS.md#animating-a-picture).

Use `set loopincr 6` to draw every sixth grid step of the looping dimension.
For example, `set t 1 last` then `set loopincr 6` visits T=1,7,13,... without
exceeding the endpoint. `c` resets the step to 1; `cc` and `swap` keep it.
This controls the built-in DISPLAY loop, independently of a script's own
`while` loop. See [DIMENSIONS.md](DIMENSIONS.md).

```text
'set dbuff on'
t = 1
while (t <= 24)
  'set t 't
  'd t'
  'swap'
  t = t + 1
endwhile
```

When the link is slower than the drawing, the drawing waits for it, as it
would for a forwarded X window, instead of piling pictures up in tmux.

**Ctrl-C** stops the animation: the script ends, frames not yet sent are
dropped, and nothing more is sent for that command. The picture already on
its way finishes, so at most one more arrives. On a slow link, data already
inside ssh (up to its 2 MB window) still has to drain, about 1.6 s at
10 Mbit/s. The last frame that was complete is the page from then on, and
double buffering that the script turned on is off again.

`GA_TERM_ANIM` changes this:

| Value | Frames as they are drawn | Afterwards |
|---|---|---|
| `live` (default) | yes | the last frame stays |
| `gif` | yes | a command that swaps two or more frames also leaves a looping GIF, which iTerm2 plays on its own with nothing more sent over ssh (other terminals keep the last frame) |
| `off` | no | only the picture at the prompt |

Inline mode prints no frames as they are drawn, which would fill the
scrollback; it prints the last frame, or the looping GIF with `gif`.

A looping GIF keeps frames at the page size in points (1000 wide by
default), with up to 256 colours each, and stores only the part of a frame
that changed. As a guide, 100 frames of `d ts` from `pytests/data/model.ctl`
came to 5 MB shaded and 7 MB contoured. Shrink them with
`GA_TERM_ANIM_SCALE=0.5`, which roughly halves the size, or keep fewer with
`GA_TERM_ANIM_MAX`.

## Progress bar

With iTerm2, a picture that takes a while to arrive shows iTerm2's own
progress bar while it loads. The progress marks travel between the parts of
the picture, so the bar shows what has actually reached your Mac, not what
has left the server. Until the new picture is complete, the old one stays
up.

With `GA_TERM_PROGRESS=auto` the bar appears for pictures over 1 MiB, and
for every picture once the link has turned out to be slow (GrADS had to
wait for it); fast transfers do not flash a bar. `on` shows it for every
picture, and `off` never; `off` also sends each picture in one piece when
it fits, the oldest and most widely understood form of the protocol, which
is worth trying if pictures do not appear.

## Ctrl-C

Ctrl-C while typing a command throws the line away and starts a fresh one,
as a shell does. It never ends GrADS, however often it is pressed; use
`quit`, or Ctrl-\\ to force GrADS to stop.

While a command or script runs, Ctrl-C stops it at once, whatever it is doing:

| It was | What is left |
|---|---|
| calculating or reading | Nothing. The settings for the plot still hold, as if the command had not been given. |
| drawing | What was drawn so far. `undo` takes it back, `c` clears it. |
| running a script, also while that waits for a click or for input | What the script had drawn so far, again until `undo` or `c`. |
| showing an animation | The last frame that was complete. `undo` goes back to the picture before the animation. |
| writing with `gxprint`, `printim`, `sdfwrite`, `set gxout shp` or `kml` | No file. If there was one of that name before, an image is still there; other files are not. |

GrADS says so in one line. A few things can't be stopped halfway: plug-in
functions, commands of the shell (they get the Ctrl-C themselves), one request
to an OPeNDAP server, the piece of a file that is being read (much less than a
second as a rule), and the last step of a `gxprint` to PostScript or SVG.
For a PDF, that is only the short time in which the page is laid out; it
matters with millions of boxes.

A command given when GrADS starts, as in `opengrads -lbc "run plot.gs"`, is an
exception: until it is through, Ctrl-C ends GrADS.

This holds with any display, not only the terminal one.

## Speed over ssh

What limits a slow link is the amount of data. A full-page picture at the
default `GA_TERM_SCALE=2` is about 300 to 500 KB, sent base64-encoded, which
adds a third.

- Turn on ssh compression (`Compression yes` in `~/.ssh/config`, or
  `ssh -C`). It wins back the base64 overhead.
- `GA_TERM_SCALE=1` sends about 40% of the data, at the cost of softer
  lines on a Retina screen.

iTerm2 and tmux both refuse a single image sequence over 1 MiB, so with
iTerm2 pictures go in parts, which iTerm2 understands from version 3.5.

## When no picture appears

Start GrADS with a log, draw something, and look at the log:

```bash
GA_TERM_LOG=/tmp/grads-term.log ./opengrads
```

The `protocol:` line says which pictures GrADS chose and why, and the cell
size it found. The `start:` line gives the mode and which kind of tmux
GrADS found. A `pane` line says where the picture pane is and which
terminal shows it, and `tmux -CC` when iTerm2's integration is in use. Two
`picture:` lines per picture say how it was sent and how long the link
took. `tmux dropped` means
tmux threw part of it away, as tmux before 3.3 does on a slow link, and
`tmux passed on N bytes of the picture's M` that tmux skipped it; either way
GrADS sends it again. `not on screen` means the picture waits for its pane
to be shown.

If the log looks right and still nothing shows, try `GA_TERM_PROGRESS=off`,
which sends a picture in one piece when it fits, the oldest form of the
protocol. Pictures in parts need iTerm2 3.5 or newer.

## Limits

- **The mouse, in the tmux pane only.** When a script waits on `q pos`,
  click in the picture: GrADS reads the click in the picture pane and gives
  the point on the page, to the nearest character cell. A press inside a
  rubber band (`set rband`) gives both corners of the drag, though the band
  is not drawn while dragging. So `zoom`, `zoomin`, `zoomout` and the like
  work as with a window. Enter at the prompt answers too (position
  `-999.9 -999.9`), and is the only answer inline and in file mode, where
  there is no pane. With tmux's `mouse on` the click makes the picture pane
  active; GrADS gives the keyboard back to its own pane.
- **No other widgets.** Buttons, drop menus, dialog boxes, and the `screen`
  command need a window. They print a warning and do nothing, as they do
  with the Cairo X display.
- `gxout imap` is not supported, as with the Cairo X display.
- tmux redraws a pane from what it knows, and it does not know about an
  iTerm2 picture, or a sixel one it did not draw itself. After switching
  tmux windows or reattaching, the pane is blank until the next picture or
  a resize of the pane. kitty's pictures in tmux, and sixel drawn by tmux
  itself, come back with the pane.
- Inline mode (`GA_TERM_MODE=inline`) is for use outside tmux: inside tmux
  the picture is not anchored to the scrolling text.
- `gxprint` and `printim` work as usual and are not affected by the display.
