#!/usr/bin/env python3
"""Run your scripts with two versions of GrADS, and tell which pictures differ.

    python3 release/try-scripts.py OLD NEW SCRIPT.gs [SCRIPT.gs ...]

OLD and NEW are the folders of two unpacked archives. Each script runs with both,
without a window, in a folder of its own with copies of the files that are beside the
script. So a script finds its data as ever, what it writes goes to trial/old and
trial/new in the present folder, and your files stay as they are. Only what a script
writes somewhere else, by a full path, goes there, and is written twice.

Large files are not copied without asking. If no script writes to them, name them:

    python3 release/try-scripts.py OLD NEW SCRIPT.gs --link model.nc --link run.bp

PNG pictures are compared point by point. The time in the lower right corner, which
is that of the run, does not count. Needs Python 3 and nothing else. GPLv2; see
COPYING.
"""
import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import zlib

LARGE = 1000000000         # bytes beside a script: what is copied without asking


def launcher(path):
    """The program in the folder of an archive, or the program itself."""
    path = Path(path).expanduser().resolve()
    program = path/'opengrads' if path.is_dir() else path
    if not program.is_file():
        raise SystemExit('There is no opengrads in '+str(path))
    return program


def read_png(path):
    """Width, height, bytes for each point, and the rows of a picture."""
    data, at, packed = path.read_bytes(), 8, []
    if data[:8] != b'\x89PNG\r\n\x1a\n':
        raise ValueError('not a PNG picture')
    while at+8 <= len(data):
        length, kind = struct.unpack('>I4s', data[at:at+8])
        part = data[at+8:at+8+length]
        if kind == b'IHDR':
            width, height, bits, color, _, _, laced = struct.unpack('>IIBBBBB', part)
        elif kind == b'IDAT':
            packed.append(part)
        at += 12+length
    if bits != 8 or laced or color not in (0, 2, 3, 6):
        raise ValueError('a kind of PNG picture that GrADS does not write')
    size = {0: 1, 2: 3, 3: 1, 6: 4}[color]
    raw, wide = zlib.decompress(b''.join(packed)), width*size
    rows, above = [], bytearray(wide)
    for y in range(height):
        kind, row = raw[y*(wide+1)], bytearray(raw[y*(wide+1)+1:(y+1)*(wide+1)])
        if kind == 2:
            row = bytearray((a+b) & 255 for a, b in zip(row, above))
        elif kind:
            for x in range(wide):
                left = row[x-size] if x >= size else 0
                if kind == 1:
                    guess = left
                elif kind == 3:
                    guess = (left+above[x])//2
                else:
                    corner = above[x-size] if x >= size else 0
                    near = left+above[x]-corner
                    guess = min((abs(near-left), 0, left), (abs(near-above[x]), 1, above[x]), (abs(near-corner), 2, corner))[2]
                row[x] = (row[x]+guess) & 255
        rows.append(bytes(row))
        above = row
    return width, height, size, rows


def compare(old, new):
    """What to say of two files, and whether they are the same."""
    if old.read_bytes() == new.read_bytes():
        return True, 'the same'
    if old.suffix.lower() != '.png':
        return None, 'not the same file, please look at both'
    try:
        a, b = read_png(old), read_png(new)
    except (ValueError, KeyError, zlib.error, struct.error) as error:
        return None, 'could not be compared: '+str(error)
    if a[:3] != b[:3]:
        return False, 'DIFFERENT: %d x %d points before, %d x %d now' % (a[0], a[1], b[0], b[1])
    width, height, size = a[:3]
    count, dated, box = 0, 0, None
    for y, (p, q) in enumerate(zip(a[3], b[3])):
        if p == q:
            continue
        for x in range(width):
            if p[x*size:(x+1)*size] != q[x*size:(x+1)*size]:
                if x > 0.8*width and y > 0.95*height:       # the time of the run
                    dated += 1
                    continue
                count += 1
                box = (min(box[0], x), min(box[1], y), max(box[2], x), y) if box else (x, y, x, y)
    if not count:
        return True, 'the same but for the time in the corner' if dated else 'the same'
    return False, 'DIFFERENT: %d of %d points, from %d,%d to %d,%d' % ((count, width*height)+box)


def beside(folder, trial, linked, inside=(), prefix=''):
    """The files in a folder and below it, as (path there, name from here), and the folders."""
    files, folders = [], []
    here = folder.resolve()
    for path in sorted(folder.iterdir()):
        name = prefix+path.name
        if path.resolve() == trial or path.resolve() == here or path.resolve() in inside:   # a link to a folder further up
            continue
        if name in linked:
            files.append((path, name))
        elif path.is_dir():
            if path.name.startswith('.'):
                continue
            folders.append(name)
            more = beside(path, trial, linked, inside+(here,), name+'/')
            files += more[0]
            folders += more[1]
        elif path.is_file():
            files.append((path, name))
    return files, folders


def too_large(files, linked):
    """What to say if the files are too many to copy, or None."""
    sizes = sorted(((path.stat().st_size, name) for path, name in files if name not in linked), reverse=True)
    if sum(size for size, _ in sizes) <= LARGE:
        return None
    text = 'There is %.1f GB beside the script, which would be copied, as a script could write to it:\n' % (sum(size for size, _ in sizes)/1e9)
    for size, name in sizes[:5]:
        text += '  %8.2f GB  %s\n' % (size/1e9, name)
    return text+'If no script writes to them, give their names, or that of their folder: --link %s' % sizes[0][1]


def state(path):
    found = path.lstat()
    return found.st_size, found.st_mtime_ns, found.st_ino


def run(program, script, folder, files, folders, linked):
    """Run a script in a new folder; gives how it ended, and what it wrote there."""
    folder.mkdir(parents=True)
    for name in folders:
        (folder/name).mkdir()
    copies = {}
    for path, name in files:
        if name in linked:
            (folder/name).symlink_to(path.resolve(), target_is_directory=path.is_dir())
        else:
            shutil.copy2(str(path), str(folder/name))
            os.chmod(str(folder/name), path.stat().st_mode & 0o777 | 0o600)     # a program stays one
        copies[name] = state(folder/name)
    with open(str(folder)+'.txt', 'w') as said:
        ended = subprocess.run([str(program), '-blxc', 'run '+script.name], cwd=str(folder), stdin=subprocess.DEVNULL,
                               stdout=said, stderr=subprocess.STDOUT).returncode
    for name, before in copies.items():                    # what is as it was is no result
        path = folder/name
        if (path.is_symlink() or path.exists()) and state(path) == before:
            path.unlink()
    for name in reversed(folders):
        if (folder/name).is_dir() and not any((folder/name).iterdir()):
            (folder/name).rmdir()
    return ended, {str(path.relative_to(folder)) for path in folder.rglob('*') if path.is_file()}


def crashed(code):
    """Did it end by a signal, which a shell makes a number above 128, or not even start (126, 127)?"""
    return code < 0 or code > 125


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('old', metavar='OLD')
    parser.add_argument('new', metavar='NEW')
    parser.add_argument('scripts', metavar='SCRIPT.gs', nargs='+')
    parser.add_argument('--link', metavar='NAME', action='append', default=[], help='a file or folder beside the scripts to use itself, not a copy')
    args = parser.parse_args()
    programs = {'old': launcher(args.old), 'new': launcher(args.new)}
    scripts = [Path(name).expanduser().resolve() for name in args.scripts]
    for script in scripts:
        if not script.is_file():
            raise SystemExit('There is no script '+str(script))
    trial = Path('trial').resolve()
    linked = {name.rstrip('/') for name in args.link}
    found = {}
    for script in scripts:
        if script.parent not in found:
            found[script.parent] = beside(script.parent, trial, linked)
            problem = too_large(found[script.parent][0], linked)
            if problem:
                raise SystemExit(problem)
    if trial.exists():
        if not (trial/'old').is_dir() or not (trial/'new').is_dir():
            raise SystemExit('The folder trial is something else. Move it, or run this in another folder.')
        shutil.rmtree(str(trial))
    changed, unfinished = 0, 0
    for number, script in enumerate(scripts, 1):
        name = '%d-%s' % (number, script.stem)
        print(script.name)
        ended, wrote = {}, {}
        for which, program in programs.items():
            ended[which], wrote[which] = run(program, script, trial/which/name, *found[script.parent], linked)
        for which in programs:
            if crashed(ended[which]) or ended['old'] != ended['new']:
                print('  the %s version %s with the code %d, see trial/%s/%s.txt' %
                      (which, 'CRASHED' if crashed(ended[which]) else 'ended', ended[which], which, name))
        for path in sorted(wrote['old'] | wrote['new']):
            if path not in wrote['new'] or path not in wrote['old']:
                same, text = False, 'ONLY BY THE %s VERSION' % ('OLD' if path in wrote['old'] else 'NEW')
            else:
                same, text = compare(trial/'old'/name/path, trial/'new'/name/path)
            changed += same is False
            print('  %-28s %s' % (path, text))
        if not wrote['old'] and not wrote['new']:
            print('  no files; what GrADS said is in trial/old/%s.txt and trial/new/%s.txt' % (name, name))
            if '../' in script.read_text(errors='replace'):
                print('  It uses files with ../ in their name, which are not there for a copy of the script.')
        changed += ended['old'] != ended['new']
        unfinished += crashed(ended['old']) and crashed(ended['new'])
    print()
    if changed:
        print('%d changed. Look at trial/old and trial/new.' % changed)
    if unfinished:
        print('%d of %d scripts crashed with both versions, and could only be compared up to there.' % (unfinished, len(scripts)))
    if not changed and not unfinished:
        print('No picture has changed.')
    return 1 if changed or unfinished else 0


if __name__ == '__main__':
    sys.exit(main())
