#!/usr/bin/env python3
"""Write one version's GitHub release description from the changelog.

docs/RELEASE_NOTES.md holds every version. The description has the section of
one version only, up to the line <!-- end of the release page --> if there is
one: what follows it in the section are the details, for which the description
refers to the changelog. Links to other files in docs/ are written out, as the
release page is not next to them, and paragraphs are put on one line.

    python3 release/release_notes.py            the page of the version in release/VERSION
"""
import argparse
from pathlib import Path
import re
import sys

REPOSITORY = 'https://github.com/Lance798/opengrads-hpc'
END = '<!-- end of the release page -->'


def without_code(lines):
    """The lines that are Markdown, not in a fenced block, with their numbers."""
    fence = None
    for index, line in enumerate(lines):
        marker = re.match(r'^ {0,3}(`{3,}|~{3,})', line)
        if fence:
            if marker and marker[1][0]==fence[0] and len(marker[1])>=len(fence) and not line[marker.end():].strip():
                fence = None
            continue
        if marker:
            fence = marker[1]
            continue
        yield index, line


def extract_release_notes(markdown, version):
    if not re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+(?:\.[0-9]+)?(?:[-+][0-9A-Za-z.-]+)?', version):
        raise ValueError('Invalid release version: '+version)
    lines = markdown.splitlines(keepends=True)
    sections = []
    for index, line in without_code(lines):
        heading = re.match(r'^ {0,3}##[ \t]+opengrads-hpc[ \t]+(\S+)[ \t]*$', line.rstrip('\r\n'))
        if heading:
            sections.append((heading[1], index))
    matches = [i for i, section in enumerate(sections) if section[0]==version]
    if len(matches)!=1:
        raise ValueError('Expected exactly one release section for '+version+', found '+str(len(matches)))
    selected = matches[0]
    start = sections[selected][1]
    end = sections[selected+1][1] if selected+1<len(sections) else len(lines)
    if not ''.join(lines[start+1:end]).strip():
        raise ValueError('Release section is empty: '+version)
    return ''.join(lines[start:end]).strip()+'\n'


def unwrap(text):
    """One line for each paragraph and list item. A release page shows every line end as a line break."""
    lines, out = text.splitlines(), []
    markdown = {index for index, line in without_code(lines)}
    for index, line in enumerate(lines):
        block = not line.strip() or re.match(r'\s*([#>|<]|[-*+] |[0-9]+[.)] |---$)', line)
        if (not block and index in markdown and index-1 in markdown and out[-1].strip()
                and not re.match(r'\s*([#|]|---$)', out[-1])):
            out[-1] += ' '+line.strip()
        else:
            out.append(line)
    return '\n'.join(out)


def release_page(notes, version, repository=REPOSITORY):
    """The description: the section without its details, and where to find them and the other versions."""
    lines = notes.splitlines(keepends=True)
    markdown = list(without_code(lines))
    ends = [index for index, line in markdown if line.strip()==END]
    if len(ends)>1:
        raise ValueError('The release page ends more than once: '+version)
    changelog = repository+'/blob/main/docs/RELEASE_NOTES.md'
    for index, line in markdown:
        # [name](FILE.md#part), [name](../README.md): from docs/, as of this version
        def absolute(match):
            path = match[2]
            path = path[3:] if path.startswith('../') else 'docs/'+path
            return match[1]+repository+'/blob/v'+version+'/'+path+')'
        lines[index] = re.sub(r'(\]\()(?![a-z]+:|#|/)([^)\s]+)\)', absolute, line)
    page = unwrap(''.join(lines[1:ends[0] if ends else len(lines)]).strip())   # its title has the version already
    anchor = re.sub(r'[^a-z0-9 -]', '', 'opengrads-hpc '+version).replace(' ', '-')
    if ends:
        page += '\n\n---\n\n[Everything in '+version+']('+changelog+'#'+anchor+') · [All versions]('+changelog+')\n'
    else:
        page += '\n\n---\n\n[All versions]('+changelog+')\n'
    return page


def main():
    root = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--version', help='distribution version (defaults to release/VERSION)')
    parser.add_argument('--notes-file', type=Path, default=root/'docs/RELEASE_NOTES.md')
    parser.add_argument('--output', type=Path, help='write to this file instead of stdout')
    args = parser.parse_args()
    try:
        version = args.version if args.version is not None else (root/'release/VERSION').read_text(encoding='utf-8').strip()
        notes = release_page(extract_release_notes(args.notes_file.read_text(encoding='utf-8'), version), version)
        if args.output:
            args.output.write_text(notes, encoding='utf-8')
        else:
            sys.stdout.write(notes)
    except (OSError, ValueError) as error:
        parser.exit(1, 'Release notes error: '+str(error)+'\n')
    return 0


if __name__=='__main__':
    sys.exit(main())
