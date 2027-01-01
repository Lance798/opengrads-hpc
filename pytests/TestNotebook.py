#!/usr/bin/env python3
"""Verify the Python package in python/ with a real GrADS and real notebooks.

GRADS_EXE names the program, else it is ./opengrads. Needs the package's own
requirements, nbclient, and ipykernel:

    python3 -m venv ~/notebook && ~/notebook/bin/pip install ./python nbclient ipykernel
    ~/notebook/bin/python pytests/TestNotebook.py
"""
import base64
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import threading
import time
import unittest
import warnings

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT/'python'))
os.environ['PYTHONPATH'] = str(ROOT/'python')
os.environ.setdefault('GRADS_EXE', str(ROOT/'opengrads'))

import numpy as np
import xarray as xr

from opengrads_hpc import Grads, GradsError

PLOT = 'clear\nset gxout shaded\nd t2m'


def sample():
    lon, lat = np.arange(0, 360, 5.), np.arange(-90, 91, 5.)
    time_ = np.datetime64('2000-01-01', 'ns')+np.arange(4)*np.timedelta64(6, 'h')
    values = np.stack([280+20*np.cos(np.deg2rad(lat))[:, None]+5*np.sin(np.deg2rad(3*lon)+n) for n in range(4)])
    return xr.DataArray(values.astype('f4'), dims=('time', 'lat', 'lon'), name='t2m', coords={
        'time': time_, 'lat': ('lat', lat, {'units': 'degrees_north'}), 'lon': ('lon', lon, {'units': 'degrees_east'})})


class InFolder(unittest.TestCase):
    def setUp(self):
        place = tempfile.TemporaryDirectory(prefix='notebook-')
        self.addCleanup(place.cleanup)
        self.addCleanup(os.chdir, os.getcwd())
        os.chdir(place.name)
        self.field = sample()
        self.field.to_netcdf('in.nc')


class Session(InFolder):
    def setUp(self):
        super().setUp()
        self.ga = Grads()
        self.addCleanup(self.ga.close)
        self.ga('sdfopen in.nc')

    def same(self, got, expected):
        self.assertEqual(got.shape, expected.shape)
        np.testing.assert_array_equal(np.asarray(got), np.asarray(expected))

    def test_commands(self):
        self.assertIn('T = 2', self.ga('* a remark\nset t 2\n\nq dims'))
        seen = []
        self.assertEqual(self.ga('q file', each=seen.append).splitlines(), seen)
        self.assertEqual(self.ga.script("say '你好'\nsay ''\nsay 'there'"), '你好\n\nthere')

    def test_errors_keep_the_state(self):
        with self.assertRaises(GradsError) as caught:
            self.ga('set t 3\nd nosuch\nset t 4')
        self.assertEqual(caught.exception.command, 'd nosuch')
        self.assertIn("'nosuch' not a variable", str(caught.exception))
        self.assertIn('T = 3', self.ga('q dims'))
        with self.assertRaises(GradsError):
            self.ga.script("while(1\nsay 'x'")

    def test_exit_and_quit_in_a_script(self):
        self.assertEqual(self.ga.script("say 'a'\nexit\nsay 'b'"), 'a')
        self.assertTrue(self.ga.running)
        self.ga.script("say 'a'\n'quit'")
        self.assertFalse(self.ga.running)
        self.assertIn('no files open', self.ga('q files').lower())

    def test_a_crash(self):
        os.killpg(self.ga._process.pid, signal.SIGKILL)
        with self.assertRaisesRegex(GradsError, 'ended unexpectedly'):
            self.ga('q dims')
        self.assertIn('open as file 1', self.ga('sdfopen in.nc'))

    def test_program_not_found(self):
        with self.assertRaisesRegex(GradsError, 'no program /no/such'):
            Grads('/no/such')('q config')

    def test_pictures(self):
        self.assertIsNone(self.ga.png())
        self.assertIsNone(self.ga.png(background='black'))
        self.ga(PLOT)
        png = self.ga.png(width=1000)
        self.assertEqual((int.from_bytes(png[16:20], 'big'), int.from_bytes(png[20:24], 'big')), (1000, 773))
        self.ga('clear\ndraw string 5 5 x')
        self.assertIsNotNone(self.ga.png())
        self.ga.restart('-p')
        self.ga('draw string 5 5 x')
        png = self.ga.png(width=850)
        self.assertEqual(int.from_bytes(png[20:24], 'big'), 1100)

    def test_get(self):
        self.ga('set t 2')
        got = self.ga.get('t2m')
        self.same(got, self.field[1])           # not the longitude 360, which is 0
        self.assertEqual(got.dims, ('lat', 'lon'))
        self.assertEqual(got.time.values, self.field.time.values[1])
        self.assertEqual(got.dtype, np.float64)
        np.testing.assert_allclose(got.lon, self.field.lon)
        masked = self.ga.get('maskout(t2m,t2m-290)')
        self.same(masked, self.field[1].astype('f8').where(self.field[1] >= 290))
        self.ga('set t 1 4\nset lon 100 200')
        self.same(self.ga.get('t2m'), self.field.sel(lon=slice(100, 200)))
        self.ga('set lat 0\nset lon 0')
        self.same(self.ga.get('t2m'), self.field.sel(lat=0, lon=0))
        self.assertNotIn('notebookvalues', self.ga('q define'))

    def test_put(self):
        self.ga('set t 3\nset lat -30 30')
        before = self.ga('q dims')
        mean = self.field.astype('f8').mean('time')
        mean[0, 0] = np.nan
        self.ga.put('avg', mean)                # no time, and still for any time
        self.assertEqual(self.ga('q dims'), before)
        self.same(self.ga.get('avg'), mean.sel(lat=slice(-30, 30)))
        self.assertIn('Contouring', self.ga('set gxout contour\nd t2m-avg'))
        self.ga('set lat -90 90')
        self.same(self.ga.get('avg'), mean)
        series = self.field.astype('f8')-mean
        self.ga.put('Anom', series[:, ::-1])    # from north to south, and a capital letter
        self.ga('set t 1 4')
        self.same(self.ga.get('anom'), series)

    def test_put_around_the_globe(self):
        field = self.field[0].rename(lon='i')
        field['i'].attrs['units'] = 'degreeE'
        self.ga.put('v', field)
        for lon in '0 360', '-180 180', '300 400', '-20 40':
            with self.subTest(lon=lon):
                self.ga(f'set lon {lon}')
                # the numbers of `gxout stat` count the longitude 360, which get leaves out
                self.assertRegex(self.ga('set gxout stat\nd v-t2m'), r'Undef count = 0  Valid count = \d+')
                self.same(self.ga.get('v'), self.ga.get('t2m'))

    def test_put_again_closes_the_old_file(self):
        for n in range(5):
            self.ga.put('v', self.field[0]+n)
        self.assertEqual(self.ga('q files').count('File '), 2)
        self.same(self.ga.get('v'), self.field[0]+4)

    def test_put_leaves_files_of_the_user(self):
        self.ga.put('v', self.field[0])
        self.ga('close 2\nsdfopen in.nc')
        self.ga.put('v', self.field[0])
        self.assertEqual(self.ga('q files').count('in.nc'), 4)   # descriptor and binary of two

    def test_put_first_and_other_shapes(self):
        self.ga.close()
        levels = xr.DataArray(np.random.rand(3, 2, 4, 5), dims=('t', 'z', 'y', 'x'), coords={'z': [1000., 850.]})
        self.ga.put('v', levels)
        self.ga('set t 1 3\nset z 1 2')
        self.same(self.ga.get('v'), levels)
        self.ga('set t 2\nset z 2')
        self.same(self.ga.get('v'), levels[1, 1])
        months = np.array(['2001-11', '2001-12', '2002-01', '2002-02'], dtype='M8[M]').astype('M8[ns]')
        self.ga.close()
        with warnings.catch_warnings():
            warnings.simplefilter('error')
            self.ga.put('s', xr.DataArray(np.arange(4.), dims='time', coords={'time': months}))
        self.ga('set t 1 4')
        got = self.ga.get('s')
        self.same(got, np.arange(4.))
        self.same(got.time, months)

    def test_put_refuses(self):
        for name, field, error in (('v', self.field.values, TypeError), ('1v', self.field, ValueError),
                                   ('v', self.field.drop_vars('lat').rename(lat='row'), ValueError),
                                   ('v', self.field.drop_vars(['lat', 'lon']).rename(lon='y'), ValueError)):
            with self.subTest(name=name), self.assertRaises(error):
                self.ga.put(name, field)
        with self.assertWarnsRegex(UserWarning, 'not evenly spaced'):
            self.ga.put('v', self.field[[0, 1, 3]])

    def test_nothing_goes_on_after_python_is_killed(self):
        code = ("from opengrads_hpc import ga\nga.start(); print(ga._process.pid, flush=True)\n"
                "ga.script('while(1)\\nx=1\\nendwhile')")
        python = subprocess.Popen([sys.executable, '-c', code], stdout=subprocess.PIPE, text=True)
        pid = int(python.stdout.readline())
        time.sleep(0.5)
        os.kill(pid, 0)
        python.kill(); python.wait(); python.stdout.close()
        for _ in range(60):
            time.sleep(0.1)
            try:
                os.killpg(pid, 0)
            except ProcessLookupError:
                return
        self.fail('GrADS still runs')


class Notebook(InFolder):
    def run_cells(self, *cells, interrupt=None, stdin=False):
        import nbformat
        from nbclient import NotebookClient
        book = nbformat.v4.new_notebook(cells=[nbformat.v4.new_code_cell(
            cell, metadata={'tags': ['raises-exception']}) for cell in ('%load_ext opengrads_hpc', '%grads sdfopen in.nc')+cells])
        client = NotebookClient(book, timeout=30, kernel_name='python3', resources={'metadata': {'path': os.getcwd()}})
        shown = []
        with client.setup_kernel():
            for number, cell in enumerate(book.cells):
                if interrupt == number-2:
                    threading.Timer(1, os.kill, (client.km.provisioner.pid, signal.SIGINT)).start()
                client.execute_cell(cell, number)
                text = ''.join(o.text for o in cell.outputs if o.output_type == 'stream')
                errors = [o for o in cell.outputs if o.output_type == 'error']
                pictures = [base64.b64decode(o.data['image/png']) for o in cell.outputs
                            if 'image/png' in o.get('data', {})]
                shown.append((text, errors, pictures))
        for text, errors, _ in shown[:2]:
            self.assertEqual(errors, [], text)
        return shown[2:]

    def test_cells(self):
        got = self.run_cells('%%grads\n'+PLOT, '%%grads\n'+PLOT, '%grads q dims', '%%grads\nset t 2\nq dims',
                             "%%grads\n'clear'\n'd t2m'\nsay 'done'", '%%grads --gs\nsay 1+1', '%%grads -n\n'+PLOT,
                             '%%grads -k -w 300\n'+PLOT, '%grads clear', '%grads d t2m(t={1+1})')
        self.assertEqual([e for _, e, _ in got if e], [])
        self.assertEqual([len(p) for _, _, p in got], [1, 1, 0, 0, 1, 1, 0, 1, 0, 1])
        self.assertIn('done', got[4][0])
        self.assertEqual(got[5][0], '2\n')
        self.assertEqual(int.from_bytes(got[7][2][0][16:20], 'big'), 600)

    def test_python_and_grads(self):
        got = self.run_cells('from opengrads_hpc import ga\nt = ga.get("t2m")\nga.put("dev", t-t.mean("lon"))\nprint(t.shape)',
                             '%%grads\nset gxout contour\nd dev', 'ga.show()', 'ga("d nosuch")')
        self.assertEqual(got[0][0], '(37, 72)\n')
        self.assertEqual([len(p) for _, _, p in got], [0, 1, 1, 0])
        self.assertEqual(got[3][1][0].ename, 'GradsError')

    def test_an_error(self):
        text, errors, pictures = self.run_cells('%%grads\nset gxout shaded\nd nosuch\nd t2m')[0]
        self.assertIn("'nosuch' not a variable", text)
        self.assertEqual(errors[0].traceback, ['\x1b[31mGradsError\x1b[39m: GrADS stopped at: d nosuch'])
        self.assertEqual(pictures, [])

    def test_quit_in_a_script(self):
        Path('batch.gs').write_text("'sdfopen in.nc'\n'd t2m'\n'gxprint own.png'\n'quit'\n")
        (text, errors, _), (after, more, _) = self.run_cells('%grads run batch.gs', '%grads q files')
        self.assertIn('GrADS has quit', text)
        self.assertEqual(errors+more, [])
        self.assertTrue(Path('own.png').exists())

    def test_interrupt(self):
        begin = time.time()
        got = self.run_cells('%%grads --gs\nwhile(1)\nx=1\nendwhile', '%grads q file', interrupt=0)
        self.assertLess(time.time()-begin, 15)
        self.assertEqual(got[0][1][0].ename, 'KeyboardInterrupt')
        self.assertIn('in.nc', got[1][0])

    @unittest.skipUnless(sys.platform == 'linux', 'only Linux tells what a program waits for')
    def test_a_question_without_anyone_to_ask(self):
        got = self.run_cells('%%grads --gs\nprompt "which? "\npull x', '%grads q file')
        self.assertIn('asks for input: which?', got[0][1][0].evalue)
        self.assertIn('in.nc', got[1][0])

    @unittest.skipUnless(sys.platform == 'linux', 'only Linux tells what a program waits for')
    def test_a_question(self):
        from jupyter_client.manager import start_new_kernel
        manager, client = start_new_kernel(kernel_name='python3')
        self.addCleanup(manager.shutdown_kernel, now=True)
        self.addCleanup(client.stop_channels)
        prompts, text = [], []

        def run(code, answer):
            def asked(message):
                prompts.append(message['content']['prompt'])
                answer()
            return client.execute_interactive(
                code, timeout=20, allow_stdin=True, stdin_hook=asked,
                output_hook=lambda m: text.append(m['content'].get('text', '')))['content']
        run('%load_ext opengrads_hpc\n%grads sdfopen in.nc', None)
        del text[:]
        ask = '%%grads --gs\nprompt "which? "\npull x\nsay "got "x'
        self.assertEqual(run(ask, lambda: client.input('abc'))['status'], 'ok')
        self.assertEqual(''.join(text), 'got abc\n')
        self.assertEqual(run(ask, lambda: os.kill(manager.provisioner.pid, signal.SIGINT))['ename'], 'KeyboardInterrupt')
        run('%grads q file', None)
        self.assertIn('in.nc', ''.join(text))
        self.assertEqual(prompts, ['which? ']*2)


if __name__ == '__main__':
    unittest.main()
