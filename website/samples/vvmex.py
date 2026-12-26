#!/usr/bin/env python3
"""Keep the output of VVMex small enough for the repository, and write it again as VVMex does.

    python3 website/samples/vvmex.py RUN website/samples/storm.xz --every 3 --rows 1

RUN is the output directory of a run with HDF5 files. The fields are rounded, see STEPS, and stored
as differences between neighbors. --every 3 takes every third time. --rows 1 is for a run that is the
same in all rows, and keeps one of them. --at 18 keeps the fields named in --only-at at that time only,
counted from 0 among those that are taken. make.py calls unpack().

storm.xz     the case p3_bubble_shear with 4 rows and time steps of 4 s: a storm in sheared wind

taiwan.xz    the case taiwanvvm with 128 x 128 columns of 4 km, 42 levels (dz 600, dz1 250), and time steps of
             10 s, from 05 to 12:30 local time; fix_lonlat is false. The run ended at 12:54, since these time
             steps are too long for its strongest storm. --at 15 --only-at u v w th qv

Both were made with VVMex at commit 4882956.
"""
import argparse
import json
import lzma
from pathlib import Path
import re

import netCDF4
import numpy as np

STEPS = {'u': 0.05, 'v': 0.05, 'w': 0.05, 'th': 0.02, 'qv': 1e-5, 'qc': 2e-6, 'qr': 2e-6, 'qi': 2e-6, 'zeta': 1e-5, 'eta': 1e-5,
         'precip_liq_surf_mass': 1e-6, 'precip_ice_surf_mass': 1e-6, 'Tg': 0.05, 'hfx': 1e-3, 'le': 4e-7, 'swdn_sfc': 1, 'lwup_toa': 0.2,
         'topo': 1, 'lon': 1e-4, 'lat': 1e-4}


def pack(run, target, every, rows, at, only_at):
    files = sorted(Path(run).glob('vvm_output_*.h5'))[::every]
    ctl = (Path(run)/'vvm.ctl').read_text()
    kind = re.search(r'(?m)^TDEF (\d+) LINEAR (\S+) (\d+)(\w+)', ctl)
    ctl = ctl.replace(kind[0], 'TDEF %d LINEAR %s %d%s' % (len(files), kind[2], int(kind[3])*every, kind[4]))
    head, data = {'ctl': ctl, 'times': len(files), 'fields': []}, []
    for name in re.findall(r'(?m)^/Step0/([^=]+)=>', ctl):
        values, text = [], {}
        for number, file in enumerate(files):
            if name in only_at and number != at:
                continue
            with netCDF4.Dataset(file) as h5:
                variable = h5['Step0'][name]
                values.append(np.asarray(variable[:], 'f8'))
                text = {key: variable.getncattr(key) for key in ('units', 'long_name') if key in variable.ncattrs()}
                size = variable.shape
        values = np.stack(values)
        if (values == values[0]).all():                 # the same at all times
            values = values[:1]
        if rows and values.ndim > 2:
            assert np.abs(values-values[..., :1, :]).max() < 1e-3*max(1e-9, np.abs(values).max()), name+' is not the same in all rows'
            values = values[..., :rows, :]
        if values.ndim == 2:                            # a profile
            head['fields'].append({'name': name, 'size': size, 'text': text, 'profile': values[0].tolist()})
            continue
        whole = np.rint(values/STEPS[name]).astype('i8')
        best = None
        for axes in (-1,), (-1, -2), (-1, -3), (-1, -2, -3), (-1, 0):
            steps = whole
            for axis in axes:
                steps = np.diff(steps, axis=axis, prepend=0)
            steps = np.where(steps < 0, -2*steps-1, 2*steps)
            assert steps.max() < 65536, name
            split = (steps & 255).astype('u1').tobytes()+(steps >> 8).astype('u1').tobytes()
            length = len(lzma.compress(split, preset=6))
            if best is None or length < best[0]:
                best = length, axes, split
        head['fields'].append({'name': name, 'size': size, 'text': text, 'step': STEPS[name], 'shape': values.shape, 'axes': best[1],
                               'at': at if name in only_at else None})
        data.append(best[2])
        print('%-22s %-20s %7.1f KB' % (name, values.shape, best[0]/1000))
    Path(target).write_bytes(lzma.compress(json.dumps(head).encode()+b'\n'+b''.join(data), preset=9 | lzma.PRESET_EXTREME))
    print('%s: %.2f MB' % (target, Path(target).stat().st_size/1e6))


def unpack(source, folder):
    """Writes vvm.ctl and vvm_output_000000.h5, ... into a folder."""
    first, data = lzma.decompress(Path(source).read_bytes()).split(b'\n', 1)
    head, start, fields = json.loads(first), 0, []
    for field in head['fields']:
        if 'profile' in field:
            fields.append((field, np.array(field['profile'], 'f4')[None]))
            continue
        shape, count = field['shape'], int(np.prod(field['shape']))
        low, high = (np.frombuffer(data, 'u1', count, start+part*count).astype('i8') for part in (0, 1))
        start += 2*count
        steps = low+256*high
        steps = np.where(steps % 2, -(steps+1)//2, steps//2).reshape(shape)
        for axis in reversed(field['axes']):
            steps = np.cumsum(steps, axis=axis)
        fields.append((field, (steps*field['step']).astype('f4')))
    folder.mkdir(parents=True, exist_ok=True)
    (folder/'vvm.ctl').write_text(head['ctl'])
    for time in range(head['times']):
        with netCDF4.Dataset(folder/('vvm_output_%06d.h5' % time), 'w') as h5:
            step = h5.createGroup('Step0')
            for field, values in fields:
                if field.get('at') not in (None, time):
                    continue
                names = 'zyx'[-len(field['size']):] if len(field['size']) > 1 else 'z'
                for name, size in zip(names, field['size']):
                    if name not in step.dimensions:
                        step.createDimension(name, size)
                chunks = (1,)+tuple(field['size'][1:]) if len(names) == 3 else None
                variable = step.createVariable(field['name'], 'f4', tuple(names), zlib=len(names) > 1, shuffle=True, complevel=4, chunksizes=chunks)
                variable.setncatts(field['text'])
                variable[:] = np.broadcast_to(values[0 if len(values) == 1 else time], field['size'])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('run')
    parser.add_argument('target')
    parser.add_argument('--every', type=int, default=1)
    parser.add_argument('--rows', type=int, default=0)
    parser.add_argument('--at', type=int)
    parser.add_argument('--only-at', nargs='*', default=[])
    options = parser.parse_args()
    pack(options.run, options.target, options.every, options.rows, options.at, options.only_at)
