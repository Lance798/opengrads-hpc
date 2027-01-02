# Self-contained binary releases

The modern release path produces archives that users unpack and run directly.
ADIOS2, Blosc2, ncurses, Readline, Cairo/X11, OpenMP runtime support, and every other
non-glibc shared-library dependency discovered at build time are included.
Users do not install ADIOS2 or set library paths.

The Linux and macOS builders compile shared Blosc2 with its BloscLZ, LZ4/LZ4HC,
zlib, and Zstd codecs, then build serial ADIOS2 with Blosc2 enabled. Each archive
includes `libblosc2` and the codec licenses. It does not require the VVMex
writer's dependency directory. Packaging verifies actual compressed BP5 reads
with all five codecs, both descriptors, and `bpopen` in a clean environment
before creating the archive. The Linux and macOS packagers also open
cubed-sphere HDF5 and BP5 fixtures with the packaged launcher in a clean
environment. They check model time, both views, the bundled example
script and the Term display.

When UDUNITS is supplied by a cluster module, set `UDUNITS2_XML_PATH` to
that installation's `udunits2.xml` when packaging. Linux and macOS packages require a copy
of the UDUNITS XML database and select it by default. Linux packages also
ship the ncurses terminfo database for the interactive prompt.
Non-glibc library resolution is checked for every executable, graphics
plug-in, and bundled shared library; a path outside the archive fails the
package build.

## End-user workflow

Download the archive matching the machine architecture, verify its adjacent
`.sha256` file, and run:

```bash
sha256sum -c opengrads-hpc-1.0.0-linux-ARCH.tar.gz.sha256
tar -xzf opengrads-hpc-1.0.0-linux-ARCH.tar.gz
cd opengrads-hpc-1.0.0-linux-ARCH
./opengrads
```

With an X display, the launcher selects the Cairo graphical plug-ins. Without
an X display it uses the bundled noninteractive device. `./opengrads -j N`
selects the calculation CPU count; the default remains four.

### Updating

From 1.0.11 an archive says, when GrADS starts in a terminal, that a newer
release is out:

```text
opengrads-hpc 1.0.12 is out (this is 1.0.11); to update: /home/me/opengrads-hpc-1.0.11-linux-x86_64/opengrads --update
```

Once a day the launcher asks GitHub which release is the latest, in the
background, so it never holds up the start; the answer is kept in
`~/.cache/opengrads-hpc/latest` and shown from the next start. With no
network, as on most compute nodes, the asking quietly fails and is not
repeated that day. Batch jobs, pipes and anything else without a terminal
see nothing. `OPENGRADS_UPDATE_CHECK=0` turns the notice and the asking off.
Nothing is installed unless asked:

```bash
./opengrads --update --check   # only say whether a newer release is out
./opengrads --update           # install the latest release
./opengrads --update 1.0.10    # install that release instead, older too
```

`--update` downloads the archive for this machine, checks it against its
`.sha256`, starts it once (`-bl -d gxdummy -c quit`), and only then puts it
in place of the install. The directory keeps its path, and its name, so
aliases and `PATH` entries still work; `VERSION` and the start-up banner
say which release it holds. The old install is kept beside it as
`<directory>.previous` until the next update: move it back to return to
it, or delete it. If anything fails on the way (no network, a checksum
that does not match, an archive that does not start here), nothing is
changed. Files you added inside the install directory go with the old
version to `.previous`.

`--update` stops, and says so, when GrADS is still running from the install
(`--force` updates anyway; a session that then loads a plug-in would load
the new one), and when the install cannot be written, as with a shared one
installed by an administrator: it then prints the commands to download and
unpack the new release by hand. A source checkout is updated with git.
`OPENGRADS_UPDATE_URL` names another place to take releases from, laid out
as GitHub's (`URL/latest` redirects to `URL/tag/vX.Y.Z`, archives under
`URL/download/vX.Y.Z/`). The download uses `curl` or `wget`, which follow
`https_proxy`.

On a cluster where only the login nodes reach the internet, run
`--update` there.

The release matrix is:


- Linux x86_64, built natively on Ubuntu 22.04;
- Linux aarch64, built natively on Ubuntu 22.04 ARM64;
- macOS arm64, built natively on macOS 15.

macOS x86_64 is not published. The `macos-15-intel` runner has bottles for
few of the formulas this build needs, so Homebrew falls back to building them
from source: one observed run spent over ninety minutes installing
prerequisites without reaching the compile step. An Intel Mac can still build
from source with [INSTALL.md](INSTALL.md); an arm64 archive will not run on it.

### glibc baseline

Linux archives are built inside `manylinux_2_28` (AlmaLinux 8, **glibc 2.28**)
rather than on the Ubuntu 22.04 runner (glibc 2.35). glibc is forward
compatible only: a binary built against 2.35 will not start on anything older,
and the RHEL 8 family that HPC clusters still run is on 2.28. Building on the
runner produced archives that failed on exactly the machines this project
targets.

glibc, the dynamic loader, and the UDUNITS unit database are bundled too, so
the archive depends on nothing but the kernel. The launcher compares the
host's glibc against `glibc-required.txt` and starts through the bundled
loader only when the host is older; otherwise it uses the host's glibc.

That preference matters. glibc's NSS `dlopen`s the host's `libnss_*` modules
at runtime, and a much newer bundled glibc cannot load them, which breaks
network name resolution and therefore OPeNDAP. Local data is unaffected.
Tested on glibc 2.28, 2.27, and 2.24: everything works on all three except
OPeNDAP on 2.24.

The bundled glibc is never exported through `LD_LIBRARY_PATH`; it is passed to
the loader as `--library-path` so it cannot leak into subprocesses such as
shell escapes, which would fail to relocate against the host loader.

macOS archives are native builds, not cross-compiled Linux archives, and
start with `./opengrads`.

macOS packaging uses the CI-selected Python 3.11 interpreter to supervise
signing and the packaged application's smoke tests. Each command reports its
label, elapsed time and log path, with progress every 15 seconds. Signing is
limited to 60 seconds per binary; smoke tests allow 30–90 seconds, and the
compression regression and archive creation allow 300 seconds each. Expected
no-X-server exits are accepted, but their timeouts still fail the build.
On timeout, the supervisor records the process group and macOS `sample`
stacks before terminating that group. Logs remain outside the archive under
`release-dist/packaging-logs/`; failed CI jobs upload them as
`packaging-diagnostics-macos-arm64`. This helper is used during builds and
adds no Python dependency to the downloaded archive.

### Graphics drivers per platform

GrADS graphics plug-ins are loaded with `dlopen()` and call back into
symbols defined in the `grads` executable, which constrains what each
platform can carry:

| Platform | Display (`-d`) | Hardcopy (`-h`) |
| --- | --- | --- |
| Linux | `Cairo`, `X11`, `Term`, `gxdummy` | `Cairo`, `gxdummy` |
| macOS | `Cairo`, `X11` (with XQuartz), `Term`, `gxdummy` | `Cairo`, `gxdummy` |

On macOS the X displays draw in a window through XQuartz. They are loaded
only when asked for, with X libraries bundled in the archive, so the archive
needs XQuartz only for a window: without it, it runs headless and keeps the
full Cairo hardcopy path, so `printim` and `print` produce PNG, PS, PDF, and
SVG output. The terminal display, `Term`, needs no X server: it draws in a
terminal that shows pictures, as on Linux, and its tmux pane viewer is
bundled as `libexec/grads-termview`. The macOS launcher opens a window when `DISPLAY`
is set, which XQuartz does for the login session, draws in the terminal in
one that shows pictures otherwise, and runs headless elsewhere. Both
launchers pass the drivers their archive actually carries, so `./opengrads`
and `opengrads.cmd` work without extra flags; anything the caller passes
still wins.

### Windows status

Windows is **not built by CI and not published**. The builder scripts
(`release/build-release-windows.sh`, `release/package-windows.sh`) are kept
because the work is mostly done, but two things remain:

- The MSYS2 package is named `mingw-w64-x86_64-libgeotiff`, not
  `mingw-w64-x86_64-geotiff`. The scripts are correct; the CI install list was
  not, which is what stopped the first run.
- A native MinGW build of GrADS is unproven. `cola/src` has few `_WIN32`
  guards, and the historical port went through Cygwin, so portability errors
  beyond the package name are likely, such as the CPU limit signal in `grads.c`.

Even once it builds, Windows would be compute-and-query only. On PE targets a
DLL cannot leave symbols undefined at link time, so the Cairo plug-ins — which
call `gxdb*` routines that live in `grads.exe` — do not link natively under
MinGW; only the self-contained `gxdummy` driver does. Adding Windows hardcopy
means exporting the executable's symbols (`-Wl,--export-all-symbols
-Wl,--out-implib`) and linking the plug-ins against that import library, or
returning to a Cygwin port as the historical OpenGrADS Windows builds did.

## Two version numbers

Archives are named for the distribution, not for GrADS:

- `release/VERSION` holds the **distribution version** (`1.0.0`). It names the
  archives and must match the release tag — the publish job fails if
  `vX.Y.Z` and `release/VERSION` disagree. A release that only corrects something can
  have a fourth number, `1.0.18.1`.
- `AC_INIT` in `cola/configure.ac` holds the **GrADS baseline**
  (`2.2.1.oga.1`). It feeds `GRADS_VERSION`, so `grads` keeps reporting the
  GrADS release its behaviour matches. Do not repurpose it as a fork version:
  a bare `1.0.0` there would make the banner read "GrADS Version 1.0.0", and
  GrADS 1.x genuinely existed.

The launcher prints the distribution version at startup. `./opengrads --version`
prints both identities and exits before loading GrADS, runtime libraries or the
update checker. A source checkout reads `release/VERSION` and
`cola/src/VERSION`; an archive reads its own `VERSION`. Bumping the distribution
metadata therefore updates both startup and `--version` output automatically.
`pytests/TestVersion.sh` checks this with changed metadata and no GrADS binary.

Every archive carries a `VERSION` file recording both.

## Preparing a release

On a branch, for example `release/1.0.17`:

1. Set `release/VERSION`.
2. Give the version its section at the top of `docs/RELEASE_NOTES.md`, the
   changelog of all versions: `## opengrads-hpc 1.0.17`. It begins with what a
   user should know, which goes on the release page. The line
   `<!-- end of the release page -->` ends that part. The details below it stay
   in the changelog, to which the page links.
3. Look at the page with `python3 release/release_notes.py`, and check it with
   `python3 pytests/TestReleaseNotes.py`. A missing, duplicate, or empty section
   makes publication fail.
4. Open a pull request to `main`. It runs the Linux x86_64, Linux aarch64, and
   macOS arm64 build and test matrix, as pushing a `release/**` branch does. CI
   keeps the archives for two weeks, [to try them](#try-it-before-the-release).

CI uses Python 3.11 explicitly: Linux selects the manylinux interpreter at
`/opt/python/cp311-cp311/bin`, and macOS uses `actions/setup-python`. Each
platform checks the active interpreter before running the regression suite.
Launcher argument checks run before compilation, using `/bin/bash` explicitly
on macOS to cover its system Bash 3.2 with color both enabled and disabled.
The release publish job also uses Python 3.11 for notes extraction.
Both release builders run the vector-output regressions with Python 3.11's
standard library after building the Cairo plug-ins.
Merging the pull request does not itself publish a release. CI can also be
started by manual dispatch; pushing a version tag starts the separate release
workflow and its gated publication step.

After merging, the maintainer tags the merged commit:

```bash
git switch main
git pull --ff-only upstream main
git tag -a "v$(cat release/VERSION)" -m "opengrads-hpc $(cat release/VERSION)"
git push upstream "v$(cat release/VERSION)"
```

Here `upstream` means the remote for the repository receiving the pull request;
use its actual remote name if different. The tag and `release/VERSION` have to
agree. The workflow builds and tests Linux x86_64, Linux aarch64 and macOS
arm64 archives, and puts them on the release page. Publication additionally
requires the existing `BINARY_REDISTRIBUTION_APPROVED=true` repository variable
described below. The GrADS baseline in `cola/configure.ac` remains
`2.2.1.oga.1`.

### Try it before the release

No compiler is needed. Each run of CI keeps the archives that it has built and tested,
for 14 days, if the repository variable `BINARY_REDISTRIBUTION_APPROVED` is `true`. Open
the run of the pull request (Checks > CI > Summary), sign in to GitHub, and download the
one for your computer under *Artifacts*. It has the program that the release will have,
unless something is merged after that run. To get archives of `main` or another branch,
choose Actions > CI > Run workflow.

Unpack it beside the version that you use; the two do not get in each other's way:

```bash
tar -xzf opengrads-hpc-1.0.18-linux-x86_64.tar.gz
./opengrads-hpc-1.0.18-linux-x86_64/opengrads --version
```

Then run scripts of your own with both. This tells which of their pictures are not the
same, and leaves all of them in `trial/old` and `trial/new`. The scripts run on copies of
the files beside them, so that yours stay as they are:

```bash
python3 release/try-scripts.py ~/opengrads-hpc-1.0.17-linux-x86_64 ~/opengrads-hpc-1.0.18-linux-x86_64 ~/scripts/*.gs
```

```text
plot.gs
  line.png                     the same
  map.png                      the same but for the time in the corner
levels.gs
  levels.png                   DIFFERENT: 6688 of 494400 points, from 35,115 to 764,515

1 changed. Look at trial/old and trial/new.
```

A picture that differs is no mistake if the release notes say why.

### Changing the text of a release

The release page is written when the tag is pushed. To change it later, edit the
section of the version in `docs/RELEASE_NOTES.md` on `main`. Then, on GitHub, choose
Actions > Release pages > Run workflow, and enter the versions with spaces between
them, such as `1.0.16 1.0.17`. Only the text changes, not the files, the date, or
which release is the latest. The texts from before are kept with the run for 90 days,
as `old-release-pages`. From a checkout, with `gh`,
`release/update-release-pages.sh 1.0.16 1.0.17` does the same.

## Maintainer one-command build

On Linux, install a compiler, CMake, curl, standard Autotools, and the Cairo,
X11, GeoTIFF, and optional HDF5 development headers. Then run:

```bash
./release/build-release.sh
```

The builder downloads checksum-pinned ADIOS2 2.11.0, ncurses 6.5, and Readline
8.2 source archives; builds them into `.release-work`; builds opengrads-hpc with
ADIOS2, OpenMP, and NetCDF/UDUNITS support required; runs the BP5, SDF,
OpenMP, and undo regressions; assembles the runtime closure; and writes the archive and
checksum to `release-dist`.
Nothing is installed system-wide.

For offline validation with existing private prefixes:

```bash
OPENGRADS_RELEASE_ADIOS2_ROOT=/path/to/adios2 \
OPENGRADS_RELEASE_DEPS_ROOT=/path/to/readline-and-ncurses \
  ./release/build-release.sh
```

`release/versions.env` is the dependency lock file. Update a version, URL, and
SHA-256 together and re-run both architecture jobs before accepting a change.

## Native macOS build

The macOS builder uses Homebrew for graphics and system libraries, and builds
the pinned ADIOS2 and Blosc2 dependencies itself. It must run on a Mac:

```bash
brew install autoconf automake cairo cmake coreutils gcc libgeotiff hdf5 \
  libomp libtool libx11 libxext libxmu netcdf pkgconf readline udunits
brew install tmux                # optional: runs the terminal display's tmux checks
brew install --cask xquartz      # optional: lets the packager draw with the X displays
./release/build-release-macos.sh
```

The Windows builder is not currently exercised; see **Windows status** above.

`sdfopen` and `xdfopen` need the legacy UDUNITS 1 API (`utInit`, `utScan`).
UDUNITS-2 ships that API and its `udunits.h` compatibility header, so every
platform uses UDUNITS-2 — `libudunits2-dev` on Linux, the `udunits` formula on
macOS. An earlier attempt to build UDUNITS 1.12.11 from source was dropped: it
fails against modern bison on Linux and on the Fortran probe on macOS, and it
was never necessary. The builders run the BP5, SDF, OpenMP, undo,
progress-line, axis-scale, and extreme-value regressions before packaging
their archive, and the terminal display's
checks where it is built (Linux and macOS).

The macOS packager rewrites every bundled Mach-O install name to `@rpath` and
re-signs the result, because editing a Mach-O header invalidates the ad-hoc
signature that arm64 macOS requires. Its smoke test runs the archive under
`env -i` and asserts that Cairo wrote a real PNG, which proves the bundle does
not reach back into the Homebrew prefix it was built from. It also starts
both X displays with no X server, which they must reach before failing, and,
where XQuartz is installed, draws with them on its `Xvfb`. The terminal
display draws a picture to a file and as an inline image, and is checked to
be the launcher's choice with `OPENGRADS_TERM=1`.

## Linux time-worker loader verification

The Linux builder and packager run `pytests/TestTimeLoader.sh`. The build
check starts workers through an explicit ELF loader. The package check runs
the actual archive launcher while simulating an older host glibc, which forces
the bundled-loader branch. Both checks cover input/output time workers,
numerical masks, graphics, progress, cancellation and worker failure recovery.
HDF5 fixture compilation can reuse the build's configured flags on systems
such as EL8 that do not supply an HDF5 pkg-config file.

The private ADIOS2, Blosc2, ncurses and Readline dependencies are built from
the pinned sources. HDF5, NetCDF, UDUNITS and graphics development packages
come from the build platform; their required runtime libraries are collected
into the archive. A release build therefore needs those development packages,
but an installed archive does not need the development environment. HDF5
versions older than 2.0 retain native ZINT decoding; HDF5 time workers remain
available when their normal eligibility checks pass.

## GitHub Actions and publication gate

`.github/workflows/release.yml` builds and tests all three native archives on
a version tag or manual dispatch. Binary artifact upload and GitHub Release
creation occur only when the repository variable
`BINARY_REDISTRIBUTION_APPROVED` is exactly `true`.

That variable is the deliberate control over binary publication. GrADS is
treated as GPL-2.0-only while ADIOS2 is Apache-2.0, a combination the FSF and
ASF both describe as incompatible, and this project publishes those binaries
with the question documented rather than resolved. GNU Readline is GPLv3 and
raises the same question independently. See
[THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) for the full position.

Turning the gate off is how you pause binary publication -- for example if a
copyright holder objects, or while a compatibility grant is pending. Builds
and tests still run on every platform when it is off; only upload and release
creation stop.
