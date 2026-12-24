# Many plots and batch jobs

## Without a window

```bash
opengrads -blc "run plots.gs"
```

| Option | What it does |
| --- | --- |
| `-b` | No window. Pictures are saved with `gxprint` |
| `-l`, `-p` | Landscape or portrait page |
| `-c "command"` | Runs this first |
| `-x` | Ends after that command |
| `-j 8` <span class="since" title="Only in opengrads-hpc, since this version">1.0.0+</span> | Eight threads for calculations; four without it |

Without `-x` the script needs `'quit'` as its last command. Ctrl-C ends a command
given with `-c` together with GrADS.

## Commands from a file or a pipe

```bash
opengrads -bl < commands.txt

opengrads -bl << EOF
open model.ctl
set gxout shaded
d ts
gxprint ts.png white
EOF
```

GrADS ends when the input does.

## A plot for each file or time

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

## On a cluster

Ask for as many cores as `-j` gets. This is for Slurm:

```bash
#!/bin/bash
#SBATCH --job-name=plots
#SBATCH --cpus-per-task=8
#SBATCH --time=00:30:00
$HOME/opengrads-hpc-%VERSION%-linux-x86_64/opengrads -j $SLURM_CPUS_PER_TASK -blxc "run plots.gs"
```

Many independent plots are faster as several jobs with one or two threads than as
one job with many. On a login node use `-j 1` or `-j 2`.

## Faster

| Tip | Why |
| --- | --- |
| `define x=...` before drawing it twice | It is read and computed once |
| `d aave(th,g)` for a mean profile | Each level is read once |
| `set gxout grfill` for fine grids | Faster than contours, smaller PDF |
| `set undo off` in long loops | Keeps no earlier pictures |
| `q performance` <span class="since" title="Only in opengrads-hpc, since this version">1.0.16+</span> | Tells where the time went |
