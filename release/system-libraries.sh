# shellcheck shell=bash
# Read with "source" by the scripts that configure GrADS. Adds the directories
# to CPPFLAGS and LDFLAGS that configure does not look in by itself.

# RHEL-family packages put the UDUNITS headers in a subdirectory, unlike
# Debian which installs them straight into /usr/include.
if [[ -r /usr/include/udunits2/udunits.h ]]; then
  export CPPFLAGS="${CPPFLAGS:+$CPPFLAGS }-I/usr/include/udunits2"
fi
# Debian hides HDF5 under a serial/parallel multiarch subdirectory, so the
# configure probe misses it and dtype hdf5_grid is silently unavailable.
if [[ ! -r /usr/include/hdf5.h && -r /usr/include/hdf5/serial/hdf5.h ]]; then
  export CPPFLAGS="${CPPFLAGS:+$CPPFLAGS }-I/usr/include/hdf5/serial"
  hdf5_libdir="/usr/lib/$(uname -m)-linux-gnu/hdf5/serial"
  if [[ -d "$hdf5_libdir" ]]; then
    export LDFLAGS="${LDFLAGS:+$LDFLAGS }-L$hdf5_libdir -Wl,-rpath,$hdf5_libdir"
  fi
fi
