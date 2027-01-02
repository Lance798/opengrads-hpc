#!/usr/bin/env python3
"""Check startup argument forwarding and script folders, including macOS Bash 3.2."""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parent.parent
BASH = os.environ.get('OPENGRADS_TEST_BASH', 'bash')


class LauncherTests(unittest.TestCase):
    def check_launcher(self, kind):
        with tempfile.TemporaryDirectory(prefix='opengrads-launcher-') as directory:
            root = Path(directory)
            local = kind.startswith('local-')
            macos = kind == 'macos-archive'
            launcher = root/('release/launch-local.sh' if local else 'opengrads')
            launcher.parent.mkdir(parents=True, exist_ok=True)
            source = 'release/launch-local.sh' if local else 'release/opengrads-macos' if macos else 'opengrads'
            shutil.copy2(ROOT/source, launcher)
            (root/'etc').mkdir()
            (root/'etc/udpt-local').write_text('gxdummy gxdisplay libgxdummy.so\n')
            if kind.endswith('archive'):
                (root/'VERSION').write_text('opengrads-hpc 1.0.16\nGrADS base 2.2.1.oga.1\n')
            build = root/'build'
            plugins = build/'src/.libs'
            plugins.mkdir(parents=True)
            suffix = 'dylib' if kind == 'local-macos' else 'so'
            (plugins/('libgxdummy.'+suffix)).touch()
            binary = root/'bin/grads' if macos else build/'src/grads'
            binary.parent.mkdir(parents=True, exist_ok=True)
            binary.write_text('#!/usr/bin/env python3\nimport json, sys\nprint(json.dumps(sys.argv[1:]))\n')
            binary.chmod(0o755)
            env = dict(os.environ, HOME=str(root), OPENGRADS_BUILD_ROOT=str(build),
                       OPENGRADS_RELEASE_PLATFORM='Darwin' if kind == 'local-macos' else 'Linux',
                       OPENGRADS_UPDATE_CHECK='0', OPENGRADS_TERM='0', DISPLAY='', TERM='dumb')
            env.pop('OPENGRADS_BUNDLE_ROOT', None)
            supplied = ['-bl', '-d', 'gxdummy', '-h', 'gxdummy', '-c', 'say hello', '', '*']
            for color in (None, '0', '1', '2'):
                for args in ([], supplied):
                    with self.subTest(kind=kind, color=color, args=args):
                        settings = dict(env, OPENGRADS_COLOR_SCHEME='2')
                        settings.pop('OPENGRADS_COLOR', None)
                        if color is not None:
                            settings['OPENGRADS_COLOR'] = color
                        expected = list(args)
                        if not args and not local:
                            expected = ['-bl', '-d', 'gxdummy', '-h', 'Cairo' if macos else 'gxdummy']
                        if not macos and color != '0':
                            expected = ['-C', '2']+expected
                        result = subprocess.run([BASH, str(launcher), *args], env=settings,
                                                text=True, capture_output=True, timeout=20)
                        self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
                        self.assertEqual(json.loads(result.stdout), expected)

            if kind == 'source':
                (plugins/'libgxdTerm.so').touch()
                (plugins/'libgxdCairo.so').touch()
                (plugins/'libgxpCairo.so').touch()
                settings = dict(env, OPENGRADS_COLOR='0', GA_TERM_MODE='file')
                settings.pop('OPENGRADS_TERM')
                for display, args, expected in [
                    ('', ['-l'], ['-l', '-d', 'Term']),
                    (':1', ['-l'], ['-l']),
                    ('', ['-l', '-d', 'gxdummy'], ['-l', '-d', 'gxdummy']),
                ]:
                    with self.subTest(display=display, args=args):
                        result = subprocess.run([BASH, str(launcher), *args],
                                                env=dict(settings, DISPLAY=display),
                                                text=True, capture_output=True, timeout=20)
                        self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
                        self.assertEqual(json.loads(result.stdout), expected)

    def script_folders(self, kind, name):
        """GASCRP and OPENGRADS_SCRIPTS as the launcher of an install in a folder of this name gives them to GrADS."""
        with tempfile.TemporaryDirectory(prefix='opengrads-launcher-') as directory:
            root = Path(directory).resolve()/name
            macos = kind == 'macos-archive'
            local = kind == 'local'
            launcher = root/('release/launch-local.sh' if local else 'opengrads')
            launcher.parent.mkdir(parents=True)
            shutil.copy2(ROOT/('release/launch-local.sh' if local else 'release/opengrads-macos' if macos else 'opengrads'),
                         launcher)
            (root/'etc').mkdir()
            (root/'etc/udpt-local').write_text('gxdummy gxdisplay libgxdummy.so\n')
            (root/'build/src/.libs').mkdir(parents=True)
            (root/'build/src/.libs/libgxdummy.so').touch()
            binary = root/('bin/grads' if macos else 'build/src/grads')
            binary.parent.mkdir(parents=True, exist_ok=True)
            binary.write_text('#!/bin/sh\nprintf "%s\\n%s" "$GASCRP" "$OPENGRADS_SCRIPTS"\n')
            binary.chmod(0o755)
            env = dict(os.environ, HOME=str(root), GASCRP='/my/own', OPENGRADS_BUILD_ROOT=str(root/'build'),
                       OPENGRADS_COLOR='0', OPENGRADS_UPDATE_CHECK='0', OPENGRADS_TERM='0', DISPLAY='', TERM='dumb',
                       OPENGRADS_RELEASE_PLATFORM='Linux')
            env.pop('OPENGRADS_BUNDLE_ROOT', None)
            result = subprocess.run([BASH, str(launcher), '-bl'], env=env, text=True, capture_output=True, timeout=20)
            self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
            return result.stdout.split('\n'), str(root)

    def test_script_folders(self):
        """GrADS splits GASCRP at blanks, commas, semicolons, and colons that have no backslash."""
        for kind in 'source', 'macos-archive', 'local':
            for name in 'plain', 'My Programs, new; 2':
                with self.subTest(kind=kind, name=name):
                    (folders, bundled), root = self.script_folders(kind, name)
                    folders = [part.replace('\\', '') for part in re.split(r'(?<!\\)[ ,;:]', folders)]
                    self.assertEqual(folders, ['/my/own', root+'/lib/scripts', root+'/lib/scripts/gscript'])
                    self.assertEqual(bundled, root+'/lib/scripts')

    def test_no_program_from_a_shared_folder(self):
        """Without a build, the launcher of the sources says so; it does not look under /tmp."""
        self.assertNotIn('/tmp', (ROOT/'opengrads').read_text())

    @unittest.skipUnless(os.uname().sysname == 'Linux' and shutil.which('cc') and
                         shutil.which('ldd'), 'requires a Linux compiler and ldd')
    def test_source_cxx_runtime(self):
        """An older compiler module must not mask the build's C++ runtime."""
        with tempfile.TemporaryDirectory(prefix='opengrads-cxx-') as directory:
            root = Path(directory)
            plugins = root/'src/.libs'
            plugins.mkdir(parents=True)
            (plugins/'libgxdummy.so').touch()
            # Two tiny fixtures with the same SONAME and different ABI versions.
            for name, version in [('old', '3.4.29'), ('current', '3.4.30')]:
                lib = root/name
                lib.mkdir()
                script = lib/'exports'
                script.write_text('GLIBCXX_'+version+' { global: probe; };')
                subprocess.run(['cc', '-shared', '-fPIC', '-x', 'c', '-',
                                '-Wl,--version-script='+str(script), '-Wl,-soname,libstdc++.so.6',
                                '-o', str(lib/'libstdc++.so.6')], input='int probe(void){return 0;}',
                               text=True, check=True)
            binary = root/'src/grads'
            subprocess.run(['cc', '-o', str(binary), '-x', 'c', '-', '-x', 'none',
                            str(root/'current/libstdc++.so.6'), '-Wl,--enable-new-dtags',
                            '-Wl,-rpath,'+str(root/'current')],
                           input='int probe(void); int main(void){return probe();}', text=True, check=True)
            env = dict(os.environ, OPENGRADS_BUILD_ROOT=str(root), LD_LIBRARY_PATH=str(root/'old'),
                       OPENGRADS_UPDATE_CHECK='0', LC_ALL='C')
            for key in ('OPENGRADS_BUNDLE_ROOT', 'OPENGRADS_CXX_RUNTIME', 'LD_PRELOAD'):
                env.pop(key, None)
            direct = subprocess.run([str(binary)], env=env, text=True, capture_output=True)
            self.assertIn('GLIBCXX_3.4.30', direct.stderr)
            launched = subprocess.run([BASH, str(ROOT/'opengrads'), '-d', 'Term'],
                                      env=env, text=True, capture_output=True, timeout=20)
            self.assertEqual(launched.returncode, 0, launched.stdout+launched.stderr)

    def test_source(self):
        self.check_launcher('source')

    def test_linux_archive(self):
        self.check_launcher('linux-archive')

    def test_macos_archive(self):
        self.check_launcher('macos-archive')

    def test_local_linux(self):
        self.check_launcher('local-linux')

    def test_local_macos(self):
        self.check_launcher('local-macos')


if __name__ == '__main__':
    print(subprocess.check_output([BASH, '--version'], text=True).splitlines()[0], flush=True)
    unittest.main()
