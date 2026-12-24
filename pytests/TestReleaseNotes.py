#!/usr/bin/env python3
"""Verify that GitHub release descriptions have one version only, and say where the changelog is."""
import importlib.util
from pathlib import Path
import re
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


class ReleaseNotesTests(unittest.TestCase):
    def test_current_release_metadata(self):
        version = (ROOT/'release/VERSION').read_text().strip()
        markdown = (ROOT/'docs/RELEASE_NOTES.md').read_text(encoding='utf-8')
        self.assertTrue(markdown.startswith('## opengrads-hpc '+version+'\n'))
        notes = extract(markdown, version)
        self.assertEqual(notes.count('\n## opengrads-hpc '), 0)
        # what goes on the release page: short, this version only, and where the rest is
        short = page(notes, version)
        self.assertGreater(len(short.splitlines()), 5)
        self.assertLess(len(short.splitlines()), 100)
        self.assertNotIn('not yet released', notes)
        self.assertIn('[All versions]('+CHANGELOG+')', short)
        for target in re.findall(r'\]\(([^)]+)\)', short):
            self.assertRegex(target, '^https://', short)
            local = re.match(re.escape(module.REPOSITORY)+r'/blob/[^/]+/([^#]+)', target)
            if local:
                self.assertTrue((ROOT/local[1]).is_file(), target)

    def test_every_version_has_its_heading(self):
        versions = re.findall(r'^## opengrads-hpc (\S+)$', (ROOT/'docs/RELEASE_NOTES.md').read_text(encoding='utf-8'), re.M)
        numbers = [tuple(map(int, version.split('.'))) for version in versions]
        self.assertEqual(numbers, sorted(set(numbers), reverse=True))
        self.assertEqual(numbers[-1], (1, 0, 0))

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


if __name__=='__main__':
    unittest.main()
