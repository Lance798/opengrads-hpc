#!/usr/bin/env python3
"""Run the commands on the pages of the documentation, and compare the two languages.

    python3 website/check.py                      all pages, with ./opengrads
    python3 website/check.py vectors save         these pages
    python3 website/check.py --pictures vectors   and draw their pictures again (needs Pillow)

Every section (##) is a new GrADS session. It runs the grads blocks one after the other; a block with a title
is a script or a descriptor, and is written to a file first. A picture shows what the commands before it draw.
Comments in a page say what is different:

    <!-- grads: skip -->                  the next block is not run
    <!-- grads: plain -->                 the section without "set grads off" and "set timelab off"
    <!-- grads: keep -->                  the next picture does not come from the commands
    <!-- grads: open a.ctl ; set z 1 -->  commands before each plot of the next gallery, or those that "..." in
                                          the next block stands for
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
WRONG = re.compile(r'\b[Ee]rror|Undefined|undefined|[Uu]nknown|[Ii]nvalid|not found|[Cc]annot|Unable|Did you mean|Usage|incomplete')
DRAWS = re.compile(r'(d|display|plot|run)\b')


def blocks(text):
    """('code', language, title, lines), ('note', text), ('picture', name), ('heading',), ('gallery', on), ('plot',)"""
    lines = iter(text.split('\n'))
    for line in lines:
        fence = re.match(r'```(\w+)(?: title="([^"]+)")?$', line)
        if fence:
            body = []
            for inner in lines:
                if inner == '```':
                    break
                body.append(inner)
            yield 'code', fence[1], fence[2], body
            continue
        note = re.match(r'<!-- grads: (.*) -->$', line)
        if note:
            yield 'note', note[1]
        elif line.startswith('## '):
            yield 'heading',
        elif line.startswith('<div class="gallery"'):
            yield 'gallery', True
        elif line == '</div>':
            yield 'gallery', False
        elif line == '</figure>':
            yield 'plot',
        else:
            for name in re.findall(r'\]?\(img/([\w-]+)\.webp\)', line):
                yield 'picture', name


class Session:
    """The commands of one section, or of one plot of a gallery."""

    def __init__(self, page):
        self.page, self.commands, self.files, self.pictures, self.shown, self.plain = page, [], {}, [], [], False

    def add(self, lines):
        if self.commands and lines and lines[0].startswith(('open ', 'sdfopen ')):
            self.commands.append('reinit')
        self.commands += [line for line in lines if line.strip()]


def sessions(page, text):
    """The sessions of a page."""
    current, base, gallery, note, skip, keep = Session(page), [], False, None, False, False
    for kind, *rest in blocks(text):
        if kind == 'heading':
            yield current
            current = Session(page)
        elif kind == 'note':
            note = rest[0]
            if note == 'skip':
                skip = True
            elif note == 'keep':
                keep = True
            elif note == 'plain':
                current.plain = True
            else:
                base = note.split(' ; ')
        elif kind == 'gallery':
            if gallery and not rest[0]:
                base = []
            gallery = rest[0]
            if gallery:
                yield current
                current = Session(page)
        elif kind == 'plot':
            current.commands[:0] = base
            yield current
            current = Session(page)
        elif kind == 'picture':
            if not keep:
                current.pictures.append((None if gallery else len(current.commands), rest[0]))
            keep = False
        elif kind == 'code':
            language, title, lines = rest
            if title and '.' in title:
                current.files[title] = '\n'.join(lines)+'\n'
            elif language == 'grads' and not skip:
                if '...' in lines:
                    at = lines.index('...')
                    lines, base = lines[:at]+base+lines[at+1:], []
                current.add(lines)
            elif title:                       # what the commands print
                current.shown.append((len(current.commands), lines))
            skip = False
    yield current


def run(session, number, options, samples, scratch):
    """Run a session; gives the faults, and the pictures that it drew."""
    if not session.commands:
        return []
    folder = scratch/('%s-%d' % (session.page, number))
    folder.mkdir()
    for path in samples.iterdir():
        (folder/path.name).symlink_to(path)
    for name, text in session.files.items():
        (folder/name).unlink(missing_ok=True)
        (folder/name).write_text(text, encoding='utf-8')
        if name.endswith('.py'):
            subprocess.run([sys.executable, name], cwd=str(folder), check=True)
    commands, place, fresh = [], [], True
    pictures = {at if at is not None else len(session.commands): name for at, name in session.pictures}
    for at, command in enumerate(session.commands+['q undef']):
        if at in pictures:
            commands.append('printim %s.png x1100 y850 white' % pictures[at])
        if (DRAWS.match(command) or command.split()[0]+'.gs' in session.files) and fresh and not session.plain:
            commands += ['set grads off', 'set timelab off']
            fresh = False
        if command.split()[0] in ('c', 'clear', 'reset', 'reinit', 'cc', 'x', 'subplot') or command.startswith('set vpage'):
            fresh = True
        place.append(len(commands))
        commands.append(command)
    env = dict(os.environ, OPENGRADS_COLOR='0', OPENGRADS_HISTORY='0', OPENGRADS_UPDATE_CHECK='0', GA_PROGRESS='off',
               GASCRP=str(folder))
    result = subprocess.run([str(options.grads), '-blu', '-d', 'gxdummy', '-h', 'Cairo'], input='\n'.join(commands+['quit', '']),
                            cwd=str(folder), env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300,
                            encoding='utf-8', errors='replace')
    printed = [part.split('\n', 1)[1] if '\n' in part else '' for part in re.findall(r'<IPC>(.*?)\n<RC>', result.stdout, re.S)]
    printed = printed[1:len(commands)+1]                           # the first is from the start of the program
    where = '%s, part %d' % (session.page, number)
    if result.returncode or len(printed) < len(commands):
        return ['%s: GrADS ended early (%d)\n%s' % (where, result.returncode, result.stdout[-600:])]
    faults, output = [], [printed[at] for at in place]
    shown = '\n'.join(line for _, lines in session.shown for line in lines)
    for command, text in zip(session.commands, output):
        if WRONG.search(text) and not command.startswith('q ') and text.strip().split('\n')[0] not in shown:
            faults.append('%s: %s\n    %s' % (where, command, '\n    '.join(text.strip().split('\n')[:6])))
    for at, lines in session.shown:
        text = '\n'.join(output[:at])
        faults += ['%s: the page shows "%s", which GrADS does not print' % (where, line) for line in lines
                   if ' '.join(line.split()) not in ' '.join(text.split())]
    for name in pictures.values():
        path = folder/(name+'.png')
        if not path.exists() or path.stat().st_size < 3000:
            faults.append('%s: no picture %s' % (where, name))
        elif options.pictures:
            shrink(path, HERE/'img'/(name+'.webp'), 760 if session.pictures[0][0] is None else None)
    return faults


def shrink(source, target, width):
    """Cut off the white around a plot, and save it with few colors: small, and the lines stay sharp."""
    from PIL import Image, ImageChops
    image = Image.open(source).convert('RGB')
    box = ImageChops.difference(image, Image.new('RGB', image.size, 'white')).getbbox()
    image = image.crop((max(0, box[0]-16), max(0, box[1]-16), min(image.width, box[2]+16), min(image.height, box[3]+16)))
    if width and image.width > width:
        image = image.resize((width, round(image.height*width/image.width)), Image.LANCZOS)
    counted = sorted(image.getcolors(1 << 24), reverse=True)       # the common colors as they are,
    colors, rest = [color for _, color in counted[:40]], counted[40:]
    if rest:                                                       # and as many again for the others
        pixels = [color for count, color in rest for _ in range(min(count, 8))]
        strip = Image.new('RGB', (len(pixels), 1))
        strip.putdata(pixels)
        strip = strip.quantize(88)
        flat = strip.getpalette()
        colors += [tuple(flat[3*n:3*n+3]) for n in range(len(strip.getcolors()))]
    palette = Image.new('P', (1, 1))
    flat = [value for color in colors for value in color]
    palette.putpalette(flat+flat[:3]*(256-len(colors)))
    image = image.quantize(palette=palette, dither=Image.Dither.NONE).convert('RGB')
    image.point(lambda value: 255 if value >= 250 else value).save(target, 'WEBP', lossless=True, quality=70, method=4)


def compare(name):
    """The two languages have the same commands, pictures, tables, and sections."""
    def outline(language):
        text = (HERE/language/(name+'.md')).read_text(encoding='utf-8')
        parts = [part if part[0] != 'code' or not part[2] or '.' in part[2] else ('code', part[1], 'Output', part[3])
                 for part in blocks(text)]
        return parts, len(re.findall(r'(?m)^\|', text)), len(re.findall(r'(?m)^#+ ', text))
    english, chinese = outline('en'), outline('zh')
    if english == chinese:
        return []
    for one, other in zip(english[0], chinese[0]):
        if one != other:
            return ['%s: en has %s where zh has %s' % (name, str(one)[:160], str(other)[:160])]
    return ['%s: en and zh have not the same number of tables, headings, or blocks' % name]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('pages', nargs='*')
    parser.add_argument('--grads', type=Path, default=HERE.parent/'opengrads', help='the launcher to use')
    parser.add_argument('--samples', type=Path, help='a folder with the sample data; made with samples/make.py without it')
    parser.add_argument('--pictures', action='store_true', help='write the pictures into img/')
    parser.add_argument('--text-only', action='store_true', help='only compare the two languages')
    options = parser.parse_args()
    options.grads = options.grads.resolve()
    english, chinese = ({path.stem for path in (HERE/language).glob('*.md')} for language in ('en', 'zh'))
    faults = ['%s: only in one language' % name for name in sorted(english ^ chinese)]
    names = options.pages or sorted(english & chinese)
    for name in names:
        faults += compare(name)
    count = 0
    if not options.text_only:
        scratch = Path(tempfile.mkdtemp(prefix='opengrads-website-'))
        try:
            samples = options.samples
            if samples is None:
                samples = scratch/'samples'
                samples.mkdir()
                subprocess.run([sys.executable, str(HERE/'samples/make.py'), str(samples)], check=True, stdout=subprocess.DEVNULL)
            jobs = [(session, number) for name in names if name != 'compare'          # these need both programs
                    for number, session in enumerate(sessions(name, (HERE/'en'/(name+'.md')).read_text(encoding='utf-8')))]
            count = sum(len(session.commands) for session, _ in jobs)
            with ThreadPoolExecutor(min(4, os.cpu_count() or 1)) as pool:
                for result in pool.map(lambda job: run(job[0], job[1], options, samples.resolve(), scratch), jobs):
                    faults += result
        finally:
            shutil.rmtree(scratch)
    print('\n'.join(faults) if faults else 'Website: %d pages, the same in both languages' % len(names)
          + (', %d commands work' % count if count else ''))
    return 1 if faults else 0


if __name__ == '__main__':
    sys.exit(main())
