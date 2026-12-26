#!/usr/bin/env python3
"""Make the sample data of the documentation website.

    python3 website/samples/make.py DIRECTORY

model.*      five days of a global model, from pytests/data
cloud.*      an hour of small cumulus clouds over 6 x 6 km, made up
monthly.*    ten years of monthly surface temperature, made up
stations.*   temperature and wind at places in Taiwan, made up
emission.nc  a NetCDF file without coordinates, made up
storm/       a run of the model VVMex, as it writes it; see vvmex.py
taiwan/      another one, with terrain

Needs numpy and netCDF4. The numbers are the same every time.
"""
import math
from pathlib import Path
import shutil
import struct
import sys

import netCDF4
import numpy as np

import vvmex

HERE = Path(__file__).resolve().parent
RD, CP, G, P0, EPS, LV = 287.0, 1004.0, 9.81, 1.0e5, 0.622, 2.5e6


def model(out):
    for name in 'model.ctl', 'model.gmp', 'model.grb':
        shutil.copy(HERE.parent.parent/'pytests/data'/name, out/name)


def saturation(temperature, pressure):
    """Mixing ratio over water; T in K, p in Pa."""
    e = 611.2*np.exp(17.67*(temperature-273.15)/(temperature-29.65))
    return EPS*e/(pressure-e)


def cloud(out):
    """Thermals rise from a mixed layer, some past the lifting level, and are stopped by an inversion."""
    nx, ny, nz, nt, dx, dz = 48, 48, 40, 7, 125.0, 50.0
    x, y, z = dx*(np.arange(nx)+0.5), dx*(np.arange(ny)+0.5), dz*(np.arange(nz)+0.5)
    width, times = nx*dx, 600.0*np.arange(nt)
    theta0 = np.where(z < 600, 299.0, 299.0+0.0032*(z-600))+np.where(z > 1550, 0.02*np.minimum(z-1550, 200), 0)
    vapor0 = np.where(z < 600, 15.2e-3, 15.2e-3-3.1e-6*(z-600))-np.where(z > 1550, 2.2e-5*np.minimum(z-1550, 200), 0)
    pressure = np.empty(nz)
    level, height = 1.01e5, 0.0
    for k in range(nz):                                        # hydrostatic
        for step in np.linspace(height, z[k], 6)[1:]:
            t = theta0[k]*(level/P0)**(RD/CP)
            level *= math.exp(-G*(step-height)/(RD*t))
            height = step
        pressure[k] = level
    temperature0 = theta0*(pressure/P0)**(RD/CP)
    density = pressure/(RD*temperature0*(1+0.61*vapor0))
    rng = np.random.default_rng(20)
    shape = (nt, nz, ny, nx)
    w, warm, moist = (np.zeros(shape) for _ in range(3))
    wind = 3.0+0.0012*z, -1.0+0.0006*z                          # m/s, sheared
    for _ in range(64):
        x0, y0, start = rng.uniform(0, width), rng.uniform(0, width), rng.uniform(-900, 3900)
        radius, strength = rng.uniform(260, 620), rng.uniform(0.35, 1.0)
        top = 500+1150*strength**1.6*rng.uniform(0.8, 1.05)
        for n, time in enumerate(times):
            age = (time-start)/1100
            if not 0 < age < 1:
                continue
            life = math.sin(math.pi*age)
            for k in range(nz):
                if z[k] > top+100:
                    break
                away = [(c-c0-u[k]*(time-start)+width/2) % width-width/2 for c, c0, u in ((x, x0, wind[0]), (y, y0, wind[1]))]
                core = np.exp(-(away[1][:, None]**2+away[0][None, :]**2)/(radius*(1-0.25*z[k]/top))**2)
                rise = math.sin(math.pi*min(1, z[k]/top)**0.8)*life*strength
                w[n, k] += 3.6*rise*core
                warm[n, k] = np.maximum(warm[n, k], core*life)
                moist[n, k] = np.maximum(moist[n, k], core*life*(1-0.28*z[k]/2000))
    w += 0.12*rng.standard_normal(shape)*np.exp(-((z-700)/600)**2)[None, :, None, None]
    w -= w.mean(axis=(2, 3), keepdims=True)
    # what rises keeps the liquid water potential temperature and the total water of the mixed layer, but for mixing
    base = [profile[None, :, None, None] for profile in (theta0, vapor0, pressure)]
    total = base[1]+moist*(15.9e-3-base[1]).clip(0)+3e-5*rng.standard_normal(shape)
    liquid_theta = base[0]+warm*(299.25-base[0])*(1-0.25*(z/2000))[None, :, None, None]
    exner = (base[2]/P0)**(RD/CP)
    droplets = np.zeros(shape)
    for _ in range(25):
        temperature = liquid_theta*exner+LV/CP*droplets
        droplets += 0.5*((total-saturation(temperature, base[2])).clip(0)-droplets)
    droplets[droplets < 1e-6] = 0
    theta = liquid_theta+LV/CP/exner*droplets+0.02*rng.standard_normal(shape)

    data = netCDF4.Dataset(out/'cloud.nc', 'w', format='NETCDF4_CLASSIC')
    data.title = 'Made-up cumulus clouds for the documentation of opengrads-hpc'
    for name, values, units, axis in (('time', times/60, 'minutes since 2024-07-01 04:00:00', 'T'), ('z', z, 'm', 'Z'),
                                      ('y', y, 'm', 'Y'), ('x', x, 'm', 'X')):
        data.createDimension(name, len(values))
        variable = data.createVariable(name, 'f8', (name,))
        variable.units, variable.axis = units, axis
        variable[:] = values
    data['z'].positive = 'up'
    for name, values, units, digits, text in (
            ('w', w, 'm s-1', 2, 'vertical wind'), ('th', theta, 'K', 2, 'potential temperature'),
            ('qv', total-droplets, 'kg kg-1', 5, 'water vapor mixing ratio'),
            ('qc', droplets, 'kg kg-1', 6, 'cloud water mixing ratio')):
        variable = data.createVariable(name, 'f4', ('time', 'z', 'y', 'x'), zlib=True, complevel=9, shuffle=True,
                                       chunksizes=(1, 10, ny, nx), least_significant_digit=digits)
        variable.units, variable.long_name = units, text
        variable[:] = values
    for name, values, units, text in (('u', wind[0], 'm s-1', 'mean eastward wind'), ('v', wind[1], 'm s-1', 'mean northward wind'),
                                      ('rho', density, 'kg m-3', 'air density'), ('p', pressure, 'Pa', 'pressure')):
        variable = data.createVariable(name, 'f4', ('z',))
        variable.units, variable.long_name = units, text
        variable[:] = values
    data.close()
    # with a descriptor the axes can be anything, here kilometres written as degrees
    (out/'cloud.ctl').write_text(
        'dset ^cloud.nc\ntitle small cumulus clouds\ndtype netcdf\nundef -9.99e8\n'
        'xdef 48 linear 0.0625 0.125\nydef 48 linear 0.0625 0.125\nzdef 40 linear 25 50\n'
        'tdef 7 linear 04:00z01jul2024 10mn\nvars 8\n'
        'w=>w     40 t,z,y,x vertical wind [m/s]\nth=>th   40 t,z,y,x potential temperature [K]\n'
        'qv=>qv   40 t,z,y,x water vapor [kg/kg]\nqc=>qc   40 t,z,y,x cloud water [kg/kg]\n'
        'u=>u     40 z       mean eastward wind [m/s]\nv=>v     40 z       mean northward wind [m/s]\n'
        'rho=>rho 40 z       air density [kg/m^3]\np=>p     40 z       pressure [Pa]\nendvars\n')


def monthly(out):
    """A yearly cycle, a slow trend, and a warm spell in the tropical Pacific every few years."""
    years, lon, lat = 10, np.arange(72)*5.0, np.arange(37)*5.0-90
    months = np.arange(12*years)
    X, Y = np.meshgrid(lon, np.radians(lat))
    mean = 301-46*np.abs(np.sin(Y))**2.4-3*np.exp(-((X-265)/28)**2-(np.degrees(Y)/12)**2)
    rng = np.random.default_rng(3)
    data = np.empty((len(months), 37, 72), '<f4')
    noise = np.zeros((37, 72))
    for month in months:
        season = math.cos(2*math.pi*(month-7)/12)
        nino = 1.9*math.exp(-((month-47)/6.5)**2)+1.3*math.exp(-((month-96)/7)**2)-1.0*math.exp(-((month-66)/8)**2)
        noise = 0.7*noise+0.3*rng.standard_normal((37, 72))
        smooth = sum(np.roll(np.roll(noise, i, 0), j, 1) for i in (-1, 0, 1) for j in (-1, 0, 1))/9
        data[month] = (mean+6.5*np.sin(Y)*season+0.018*month/12*10
                       + nino*np.exp(-((X-225)/42)**2-(np.degrees(Y)/11)**2)+0.9*smooth)
    data.tofile(out/'monthly.dat')
    (out/'monthly.ctl').write_text(
        'dset ^monthly.dat\ntitle ten years of monthly surface temperature\noptions little_endian\nundef -9.99e8\n'
        'xdef 72 linear 0 5\nydef 37 linear -90 5\nzdef 1 levels 1000\ntdef 120 linear jan2011 1mo\n'
        'vars 1\nsst 0 99 surface temperature [K]\nendvars\n')


PLACES = '''PENGJIA 25.63 122.07  KEELUNG 25.13 121.73  TAIPEI 25.04 121.51  HSINCHU 24.83 121.01  YILAN 24.76 121.76
            TAICHUNG 24.15 120.68  HUALIEN 23.98 121.61  PENGHU 23.57 119.56  CHIAYI 23.50 120.43  ALISHAN 23.51 120.81
            CHENGGON 23.10 121.37  TAINAN 22.99 120.20  TAITUNG 22.75 121.15  KAOHSIUN 22.57 120.31  DAWU 22.36 120.90
            LANYU 22.04 121.56  HENGCHUN 22.00 120.75'''.split()


def stations(out):
    """Eight times, six hours apart. A station map file tells GrADS where each time begins."""
    data, starts, counts = b'', [], []
    places = [(PLACES[i][:8], float(PLACES[i+1]), float(PLACES[i+2])) for i in range(0, len(PLACES), 3)]
    rng = np.random.default_rng(8)
    for n in range(8):
        starts.append(len(data))
        counts.append(len(places))
        day = math.cos(2*math.pi*(n-1)/4)                      # warmest at 06Z, two in the afternoon
        for name, lat, lon in places:
            height = 2413 if name == 'ALISHAN' else 10
            t = 28.5-0.0058*height-0.45*(lat-22)+2.6*day+rng.normal(0, 0.4)
            speed = 5.5+1.1*n*0.6+rng.normal(0, 0.8)+(3 if name in ('PENGJIA', 'LANYU', 'PENGHU') else 0)
            angle = math.radians(35+6*(lat-23)+rng.normal(0, 9))        # from the north-east
            data += struct.pack('<8sfffii', name.encode().ljust(8), lat, lon, 0.0, 1, 1)
            data += struct.pack('<3f', t, -speed*math.sin(angle), -speed*math.cos(angle))
        data += struct.pack('<8sfffii', b'        ', 0, 0, 0, 0, 0)
    (out/'stations.dat').write_bytes(data)
    (out/'stations.map').write_bytes(b'GrADS_stnmapV002'+struct.pack('>%di' % (2+2*len(starts)), len(starts), 3, *starts, *counts))
    (out/'stations.ctl').write_text(
        'dset ^stations.dat\ntitle made-up observations in Taiwan\ndtype station\nstnmap ^stations.map\noptions little_endian\n'
        'undef -9.99e8\ntdef 8 linear 00z01dec2024 6hr\nvars 3\nt 0 99 temperature [C]\nu 0 99 eastward wind [m/s]\n'
        'v 0 99 northward wind [m/s]\nendvars\n')


def emission(out):
    """Emissions of three species, without any coordinates."""
    with netCDF4.Dataset(out/'emission.nc', 'w', format='NETCDF3_CLASSIC') as nc:
        for name, size in ('species', 3), ('ny', 60), ('nx', 90):
            nc.createDimension(name, size)
        y, x = np.mgrid[0:60, 0:90]
        towns = sum(size*np.exp(-((x-px)**2+(y-py)**2)/wide) for px, py, size, wide in
                    ((62, 47, 9, 40), (47, 38, 5, 30), (30, 20, 7, 45), (24, 12, 6, 25), (66, 22, 2, 60)))
        voc = nc.createVariable('voc', 'f4', ('species', 'ny', 'nx'))
        voc.long_name = 'emission of volatile organic compounds'
        voc[:] = np.round(np.stack([towns, 0.6*towns+0.5, 0.3*towns**1.3]), 3)


def runs(out):
    for run in sorted(HERE.glob('*.xz')):
        vvmex.unpack(run, out/run.stem)


if __name__ == '__main__':
    directory = Path(sys.argv[1] if len(sys.argv) > 1 else 'samples')
    directory.mkdir(parents=True, exist_ok=True)
    for make in model, cloud, monthly, stations, emission, runs:
        make(directory)
    for file in sorted(directory.iterdir()):
        print('%9d  %s' % (sum(part.stat().st_size for part in file.glob('*')) if file.is_dir() else file.stat().st_size, file.name))
