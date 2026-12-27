#!/usr/bin/env python3
"""Verify that GitHub release descriptions have one version only, and say where the changelog is."""
import importlib.util
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parent.parent
SCRIPT = ROOT/'release/release_notes.py'
spec = importlib.util.spec_from_file_location('release_notes', SCRIPT)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
extract = module.extract_release_notes
page = module.release_page
CHANGELOG = module.REPOSITORY+'/blob/main/docs/RELEASE_NOTES.md'
# Stands in for gh: the releases are in releases.json beside it. As on GitHub, a release
# that is changed becomes the latest one, unless the request says that it is not.
GH = '''
import json, sys
from pathlib import Path
file = Path(__file__).resolve().parent/'releases.json'
state = json.loads(file.read_text())
arguments = sys.argv[1:]
path = next(a for a in arguments if a.startswith('repos/')).split('/releases/', 1)[1]
if 'PATCH' in arguments:
    fields = dict(a.split('=', 1) for a in arguments if '=' in a)
    state['texts'][path] = Path(fields['body'][1:]).read_text()
    if fields.get('make_latest')!='false':
        state['latest'] = path
    elif state['latest']==path:
        state['latest'] = min(state['texts'])
    state['changed'].append(path)
    file.write_text(json.dumps(state))
else:
    tag = state['latest'] if path=='latest' else path.split('/', 1)[1]
    if tag not in state['texts']:
        sys.exit('gh: Not Found (HTTP 404)')
    print({'.id': tag, '.tag_name': tag, '.body': state['texts'][tag]}[arguments[arguments.index('--jq')+1]])
'''


def number(version):
    """1.0.9-term came after 1.0.9, and 1.0.18.1 after 1.0.18."""
    match = re.match(r'(\d+)\.(\d+)\.(\d+)(?:\.(\d+))?(-\w+)?$', version)
    return tuple(int(part or 0) for part in match.groups()[:4])+(1 if match[5] else 0,)


class ReleaseNotesTests(unittest.TestCase):
    def test_current_release_metadata(self):
        version = (ROOT/'release/VERSION').read_text().strip()
        markdown = (ROOT/'docs/RELEASE_NOTES.md').read_text(encoding='utf-8')
        self.assertTrue(markdown.startswith('## opengrads-hpc '+version+'\n'))
        self.assertNotIn('not yet released', extract(markdown, version))

    def test_pages_of_all_releases(self):
        markdown = (ROOT/'docs/RELEASE_NOTES.md').read_text(encoding='utf-8')
        for version in re.findall(r'^## opengrads-hpc (\S+)$', markdown, re.M):
            if number(version)>=(1, 0, 8):         # the first one with a release on GitHub
                with self.subTest(version=version):
                    self.check_page(markdown, version)

    def check_page(self, markdown, version):
        """What goes on the release page: short, this version only, and where the rest is."""
        notes = extract(markdown, version)
        self.assertEqual(notes.count('\n## opengrads-hpc '), 0)
        short = page(notes, version)
        self.assertGreater(len(short.splitlines()), 5)
        self.assertLess(len(short.splitlines()), 60)
        self.assertIn('[All versions]('+CHANGELOG+')', short)
        for target in re.findall(r'\]\(([^)]+)\)', short):
            self.assertRegex(target, '^https://', short)
            local = re.match(re.escape(module.REPOSITORY)+r'/blob/[^/]+/([^#]+)', target)
            if local:
                self.assertTrue((ROOT/local[1]).is_file(), target)

    def test_every_version_has_its_heading(self):
        versions = re.findall(r'^## opengrads-hpc (\S+)$', (ROOT/'docs/RELEASE_NOTES.md').read_text(encoding='utf-8'), re.M)
        numbers = [number(version) for version in versions]
        self.assertEqual(numbers, sorted(set(numbers), reverse=True))
        self.assertEqual(versions[-1], '1.0.0')

    def test_release_page(self):
        text = ('## opengrads-hpc 1.2.3\n\nShort. See [A.md](A.md#part), [the README](../README.md), [there](https://x.org/a.md),\n'
                'and [below](#more).\n```\n[code](B.md)\nmore\n<!-- end of the release page -->\n```\n\n'
                '### New\n- One\n  item,\n  long.\n- Another\n\n| a | b |\n| - | - |\n| c | d |\n\n'
                '<!-- end of the release page -->\n\n### Details\nLong.\n')
        blob = module.REPOSITORY+'/blob/v1.2.3/'
        self.assertEqual(page(text, '1.2.3'),
            'Short. See [A.md]('+blob+'docs/A.md#part), [the README]('+blob+'README.md), [there](https://x.org/a.md), '
            'and [below](#more).\n```\n[code](B.md)\nmore\n<!-- end of the release page -->\n```\n\n'
            '### New\n- One item, long.\n- Another\n\n| a | b |\n| - | - |\n| c | d |\n\n---\n\n'
            '[Everything in 1.2.3]('+CHANGELOG+'#opengrads-hpc-123) · [All versions]('+CHANGELOG+')\n')
        self.assertEqual(page('## opengrads-hpc 1.2.3\nAll of it.\n', '1.2.3'),
                         'All of it.\n\n---\n\n[All versions]('+CHANGELOG+')\n')
        with self.assertRaises(ValueError):
            page('## opengrads-hpc 1.2.3\nA\n<!-- end of the release page -->\nB\n<!-- end of the release page -->\n', '1.2.3')

    def test_only_requested_version(self):
        text = 'Intro\n## opengrads-hpc 1.0.16\nNew changes\n\n## opengrads-hpc 1.0.15\nOld changes\n'
        self.assertEqual(extract(text, '1.0.16'), '## opengrads-hpc 1.0.16\nNew changes\n')
        self.assertEqual(extract(text, '1.0.15'), '## opengrads-hpc 1.0.15\nOld changes\n')

    def test_subheadings_and_examples(self):
        text = ('## opengrads-hpc 1.0.16\n### Added\nDetails\n'
                '```text\n## opengrads-hpc 1.0.16\n```\n'
                '~~~\n## opengrads-hpc 1.0.10\n~~~\n'
                '### Fixed\nA fix\n## opengrads-hpc 1.0.15\nOld\n')
        result = extract(text, '1.0.16')
        self.assertIn('### Fixed\nA fix', result)
        self.assertNotIn('1.0.15', result)

    def test_exact_version_and_crlf(self):
        text = '## opengrads-hpc 1.0.10\r\nNew\r\n## opengrads-hpc 1.0.1\r\nOld\r\n'
        self.assertIn('Old', extract(text, '1.0.1'))
        self.assertNotIn('New', extract(text, '1.0.1'))

    def test_invalid_sections_fail(self):
        for text, version in [
            ('## opengrads-hpc 1.0.15\nOld\n', '1.0.16'),
            ('## opengrads-hpc 1.0.16\nA\n## opengrads-hpc 1.0.16\nB\n', '1.0.16'),
            ('## opengrads-hpc 1.0.16\n\n## opengrads-hpc 1.0.15\nOld\n', '1.0.16'),
            ('## opengrads-hpc 1.0.16\nNew\n', '1.0'),
            ('## opengrads-hpc 1.0.16-extra\nNew\n', '1.0.16')]:
            with self.subTest(text=text, version=version):
                with self.assertRaises(ValueError):
                    extract(text, version)

    def test_cli_default_from_another_directory(self):
        with tempfile.TemporaryDirectory(prefix='release-notes-') as directory:
            output = Path(directory)/'notes.md'
            process = subprocess.run([sys.executable, str(SCRIPT), '--output', str(output)],
                                     cwd=directory, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            self.assertEqual(process.returncode, 0, process.stderr)
            version = (ROOT/'release/VERSION').read_text().strip()
            expected = page(extract((ROOT/'docs/RELEASE_NOTES.md').read_text(encoding='utf-8'), version), version)
            self.assertEqual(output.read_text(encoding='utf-8'), expected)

    def test_cli_failure_preserves_previous_output(self):
        with tempfile.TemporaryDirectory(prefix='release-notes-') as directory:
            output = Path(directory)/'notes.md'
            output.write_text('previous output')
            process = subprocess.run([sys.executable, str(SCRIPT), '--version', '999.0.0', '--output', str(output)],
                                     stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            self.assertNotEqual(process.returncode, 0)
            self.assertIn(b'exactly one release section', process.stderr)
            self.assertEqual(output.read_text(), 'previous output')

    def test_update_of_release_pages(self):
        """update-release-pages.sh changes the text of the releases it is given, and nothing else."""
        with tempfile.TemporaryDirectory(prefix='release pages-') as directory:
            root = Path(directory)
            for name in ('release/release_notes.py', 'release/update-release-pages.sh', 'docs/RELEASE_NOTES.md'):
                (root/name).parent.mkdir(exist_ok=True)
                shutil.copy(ROOT/name, root/name)
            (root/'bin').mkdir()
            (root/'bin/gh.py').write_text(GH)
            (root/'bin/gh').write_text('#!/bin/sh\nexec "%s" "%s" "$@"\n' % (sys.executable, root/'bin/gh.py'))
            (root/'bin/gh').chmod(0o755)
            releases = root/'bin/releases.json'
            old = {'v'+version: 'All about '+version+'\r\nand before' for version in ('1.0.9', '1.0.9-term', '1.0.10', '1.0.16')}
            releases.write_text(json.dumps({'latest': 'v1.0.16', 'texts': old, 'changed': []}))
            kept = root/'release-dist/old-release-pages'

            def update(*versions):
                process = subprocess.run(['bash', str(root/'release/update-release-pages.sh'), *versions],
                                         env={**os.environ, 'PATH': str(root/'bin')+os.pathsep+os.environ['PATH']},
                                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
                return process.returncode, process.stdout, json.loads(releases.read_text())

            def new(version):
                return page(extract((root/'docs/RELEASE_NOTES.md').read_text(encoding='utf-8'), version), version)

            self.assertEqual(update()[0], 2)
            # one of them is not in the changelog, or not on GitHub: no page changes
            for wrong in ('1.0.99', '1.0.8'):
                code, output, state = update('1.0.9', wrong)
                self.assertNotEqual(code, 0, output)
                self.assertEqual((state['texts'], state['changed']), (old, []), output)
            code, output, state = update('1.0.9', '1.0.9-term')
            self.assertEqual(code, 0, output)
            self.assertEqual(state['texts'], {**old, 'v1.0.9': new('1.0.9'), 'v1.0.9-term': new('1.0.9-term')})
            self.assertEqual(state['latest'], 'v1.0.16')
            self.assertEqual(sorted(path.name for path in kept.iterdir()), ['v1.0.9-term.md', 'v1.0.9.md'])
            self.assertEqual((kept/'v1.0.9.md').read_bytes(), old['v1.0.9'].encode()+b'\n')
            # what is up to date is left alone, and the latest release stays the latest
            code, output, state = update('1.0.9', '1.0.16', '1.0.9-term')
            self.assertEqual(code, 0, output)
            self.assertEqual(output.count('is up to date'), 2, output)
            self.assertEqual(state['changed'], ['v1.0.9', 'v1.0.9-term', 'v1.0.16'])
            self.assertEqual((state['latest'], state['texts']['v1.0.10']), ('v1.0.16', old['v1.0.10']))
            self.assertEqual((kept/'v1.0.9.md').read_bytes(), old['v1.0.9'].encode()+b'\n')


if __name__=='__main__':
    unittest.main()
