#!/usr/bin/env python3
"""Makes calculations.txt, pictures.txt, and texts.txt anew. Added in 2026. GPLv2; see COPYING.

    record.py WORK CONTENTS [PART...]

CONTENTS is the directory of that name in the archive of OpenGrADS 2.2.1.oga.1 (README.md tells where to get it).
It is asked what is listed below, and so is the program in OPENGRADS_BUILD_ROOT. Where the two differ there has
to be a reason in DIFFERENT; it is stored with the answers. Otherwise nothing is written.
"""
import itertools
import os
import random
import re
import sys

import compare

# Where this program answers in another way, and why: the part, what is asked (the commands before it, " > ", and
# itself), the answer of the original, and the reason. The first that fits is taken. docs/RELEASE_NOTES.md has more
# on each, under 1.0.17 where no other version is given.
VARIES = r'set (lev 1000 200|lev 0 6000|t 1 12|t 2 9|t 1 24|t 11 20)\b.*'
AREA = r'\b(aave|amean|asum|asumg|atot|amin|amax|aminlocx|aminlocy|amaxlocx|amaxlocy|scorr|sregr)\('
CORNER = 'lines and colors that cross a corner of the frame are cut where they cross it, here (1.0.19)'
DIFFERENT = [
    ('calculations', r'\bif\(', '^crashes$', 'if() of a line crashes the original'),
    ('calculations', r'\bvint\(ps,q,900\)', '^crashes$', 'vint crashes the original where fewer than two levels are left'),
    ('calculations', r'> d a\w+\((1,|b,|ave\(u,|mean\(q,)', r'^(crashes|fails|\d+ \d+)$',
     'the original crashes, or takes the wrong weights, for the area mean of a constant or of what varies in Y or X only'),
    ('calculations', r'\btime=\w+,time=\w+,1dy', '^fails$', '1dy counts as 1140 minutes in the original'),
    ('calculations', r'\b(u-lterp|aave\(oacres)\(', '^crashes$', 'a function that fails inside of an expression crashes the original'),
    ('calculations', r'set (t 1 8|t 2) > d \w+\(stid=', '^fails$', 'a series or a profile of one station can be asked for wherever it is, here'),
    ('calculations', r'\boabin\(g\.2,ts,-f\)', r'^\d+ \d+ ', 'oabin -f averages the first two reports in the original'),
    ('calculations', r'\bfndlvl\(t,\d+,', '^fails$', 'fndlvl looks for a number here'),
    ('calculations', VARIES+AREA, '^fails$', 'area functions work along height and time here'),
    ('calculations', r',(\d+|1dy|1yr|12hr),-b\)', r'^\d+ \d+ ', 'an increment counts for nothing with -b in the original (1.0.19)'),
    ('calculations', r'> d am(in|ax)loc[xy]\((1|ave\(|mean\()', r'^1 0 ',
     'the original mixes up X and Y of a field that lacks one of them (1.0.19)'),
    ('calculations', r'> d scorr\(.*ave\(u,x=', '^fails$', 'scorr takes a field that lacks X or Y (1.0.19)'),
    ('calculations', r'> d am(in|ax)\(1,(x=7,x=3|lon=20,lon=20)', r'^1 0 ',
     'the original gives a constant for a region that is none (1.0.19)'),
    ('calculations', r'(\bt=|\btime=|\bt-1|\bt\+0)[^()]*,-b\)', r'^\d+ \d+ ', '-b over time takes the wrong weights in the original (1.0.10)'),
    ('calculations', r'set lev (1000 200|0 6000)\b.*(\bps\b|t-h\b)', r'^\d+ \d+',
     'a variable without levels has its value at every level here'),
    ('calculations', r'\bhdivg\(', r'^\d+ \d+ ', 'hdivg next to missing data takes it for data in the original'),
    ('calculations', r'\bsumg\([uq*]+,y=2\.5', r'^\d+ \d+ ', 'sumg loses its result in the original where the second value is missing'),
    ('calculations', r'\basumg\(.*,(global|g)\)', r'^1 0 ', 'asumg counts longitude 0 again as 360 in the original'),
    ('calculations', r'\bam(in|ax)(loc[xy])?\(.*,x=[\d.]+,x=[\d.]+,y=', r'^1 0 ',
     'the original takes one more row and column on each side'),
    ('calculations', r'define a=.*> d (aave|asum)\(a,(global|g)\)', r'^1 0 ',
     'the first column counts in full here where the grid starts at longitude 0 and does not go around'),
    ('calculations', r'\blterp\(.*,(aave|amean)\b', r'^\d+ \d+ ',
     'the original gives boxes beside the source grid the values of its first column (1.0.19)'),
    ('calculations', r'\blterp\(.*,bessel\)', r'^\d+ \d+ ', 'lterp(...,bessel) leaves out the cubic term in the original'),
    ('pictures', r'(lon 0 350 ; set lat 20 .*|lat -60 60 ; set lev 850 ; set t 3|lon 50 ; set lat 20 .* set t (3|1 12)) > set gxout errbar ', '',
     'the axis has room for both ends of the bars here'),
    ('texts', r'(set xyrev on|set z 1 5 ; set t 1 9) .*> q (xy2gr|w2gr)', '', 'grid coordinates are those of the axes as they are drawn (1.0.19)'),
    # what crosses a corner of the frame is cut there, and what lies on the frame is drawn (1.0.19)
    ('pictures', r'gxout (vector|errbar|linefill) ; d q;v|set gxout stream ; d u;v|t 2 9 > set gxout grid ; d q', '', CORNER),
    ('pictures', r'set mproj nps .*set gxout grfill |open region.* > set gxout shaded ; set lon 112 125 ', '', CORNER),
    ('pictures', r'run cbarn 1 1', '', 'lines on the border of the page are drawn here (1.0.19)'),
    ('pictures', r'set lev 1000 200 .*set gxout bar ', '', 'the original draws no bars of a vertical profile'),
    ('pictures', r'set gxout stream ; d q;v', '', 'streamlines go on where the flow is weak here (1.0.10)'),
    ('pictures', r'set clab %g% ', '', 'a % at the end of set clab is drawn here'),
    ('pictures', r'set csmooth linear ', '', 'csmooth linear reaches the last row and column here'),
    ('pictures', r'set log1d logv ', '', 'the axes of log1d have their labels at the powers of ten here'),
    ('pictures', r'set z 1 5 .*d t-h', '', 'a variable without levels has its value at every level here'),
    ('pictures', r'set gxout model ', '', 'symbols with fewer than nine variables come from whatever is in memory in the original'),
    ('texts', r'> draw wxsym 100 1 1', '', 'the syntax has the color twice in the original (1.0.19)'),
    ('texts', r'> (sdf|xdf)open nofile', '', 'one message for a file that is not there, and that of open for a descriptor (1.0.19)'),
    ('texts', r'(> |; )q gxout$', r'= (16|17|6)$', 'the kinds of output have the names that set gxout takes, here (1.0.19)'),
    ('texts', r'(> |; )q gxout$', '^General = (Stat|Print)', 'the general type is what set gxout made it, here'),
    ('texts', r'> set (axlim|rband|strmden|warn)( ;|$| $)', '', 'a mistake is said to be in the option that was given, here (1.0.19)'),
    ('texts', r'> q xy2w( a b)?$', '', 'the message is like those of the other questions about positions, here (1.0.19)'),
    ('texts', r'> set loopincr', '^SET error: Invalid operand', 'a command of this program'),
    ('texts', r'> set t a\b', '', 'what may be given instead is said here'),
    ('texts', r'> d u\(lev=850$', 'operator, found', 'the message tells what is missing here'),
    ('texts', r'> define a$', 'non-alphanumeric', 'names may have an underscore here'),
    ('texts', r'> flush$', 'grib2', 'the original has a cache for GRIB2 files'),
    ('texts', r'> q$', 'q ctlinfo', 'commands of this program'),
    ('texts', r'^open pascals.ctl ', '', 'this option is for GRIB2 files, which the original can read'),
    ('texts', r'^open negativevars.ctl ', 'Memory allocation', 'the message tells what is wrong here'),
    ('texts', r'^open zerovars.ctl ', '', 'the original takes wrong dimensions from a descriptor without variables'),
    ('texts', r'^sdfopen (calendar_noleap|cartesian|no_coords|no_levels|packed_1|profile|zonal_mean)\.nc ', '',
     'sdfopen opens files with 365-day years, with distances, and without some of the coordinates, here'),
    ('texts', r'^sdfopen netcdf4_types\.nc ', '', 'the unsigned and 64-bit numbers of NetCDF-4 are read here, also in attributes'),
    ('texts', r'^sdfopen long_names\.nc ', '', 'names are not cut here (1.0.19), and a variable is described by its long_name'),
    ('texts', r'^open names\.ctl > q (ctlinfo|file)$', 'avariablewithal ', 'names are not cut after fifteen letters here (1.0.19)'),
    ('texts', r'^open numbername\.ctl ', '', 'a name may begin with a digit here (1.0.19)'),
    ('texts', r'^sdfopen uneven_times\.nc ', '', 'sdfopen warns of times that are not evenly spaced, here'),
]


# What is asked

PLACES = [  # what varies: nothing, X, Y, Z, T, and two of them
    ['set lon 50', 'set lat 20', 'set lev 850', 'set t 3'],
    ['set lon 0 350', 'set lat 20', 'set lev 850', 'set t 3'],
    ['set lon 50', 'set lat -60 60', 'set lev 850', 'set t 3'],
    ['set lon 50', 'set lat 20', 'set lev 1000 200', 'set t 3'],
    ['set lon 50', 'set lat 20', 'set lev 850', 'set t 1 12'],
    ['set lon 0 350', 'set lat -90 90', 'set lev 850', 'set t 3'],
    ['set lon -180 180', 'set lat -90 90', 'set lev 850', 'set t 3'],
    ['set lon 30 200', 'set lat 20', 'set lev 1000 200', 'set t 3'],
    ['set lon 50', 'set lat -60 60', 'set lev 1000 200', 'set t 3'],
    ['set lon 30 200', 'set lat 20', 'set lev 850', 'set t 2 9'],
    ['set lon 50', 'set lat -60 60', 'set lev 850', 'set t 2 9'],
    ['set lon 50', 'set lat 20', 'set lev 1000 200', 'set t 2 9'],
]

EXPRESSIONS = '''u|-u|(u)|u*2+v|u/v|u*q|q*1000|((u+v)*(u-v))/2|u*0+3|3|u/0|lon|lat|lev|lon*u|u+|u)|nothing|u.1|u.2
u(t+1)|u(t-1)|u(z+1)|u(lev=500)|u(t=5)|u(lon=100)|u(lat=0)|u(offt+1)|u(x+2)|u(y-1)|u(time=00z2jan2020)|u.1(t=2)|u(t=99)|u(lev=925)
u>v|u>=0|u<0|u=v|u!=v|u&v|u~v|u<=0|!u|u*(v>0)|gint(u)>gint(v)|gint(u)<gint(v)|gint(u)>=gint(v)
gint(u)<=gint(v)|gint(u)=gint(v)|gint(u)!=gint(v)|gint(u/9)&gint(v/9)|gint(u/9)|gint(v/9)|maskout(u,gint(v))|maskout(u,v)|maskout(u,q-0.005)|if(u>0,u,v)|if(u>0,1,-1)|if(u>v,q,-q)
const(u,1)|const(q,0,-u)|const(q,-1,-a)|const(q,7)|abs(u)|sqrt(u)|sqrt(abs(u))|exp(u/10)|log(abs(u))|log(u)|log10(abs(u))|gint(u)
sin(u)|cos(u)|tan(u/20)|asin(u/20)|acos(u/20)|atan2(u,v)|pow(abs(u),1.5)|pow(u,2)|mag(u,v)|cdiff(u,x)|cdiff(u,y)|cdiff(q,x)|cdiff(u,z)|cdiff(u,t)
hdivg(u,v)|hcurl(u,v)|hdivg(q,v)|smth9(u)|smth9(q)|smth9(smth9(u))|skip(u,2,2)|skip(u,3)|skip(q,1,2)
tvrh2q(t,abs(u))|tvrh2t(t,abs(u))|vint(ps,q,200)|vint(ps,q,500)|vint(ps,q,900)|fndlvl(t,250,lev=1000,lev=200)|fndlvl(t,270,lev=1000,lev=300)
ave(u,t=1,t=8)|ave(u,t=1,t=8,2)|ave(u,t-1,t+1)|ave(u*v,z=1,z=4)|ave(ave(u,x=1,x=36),y=1,y=19)|ave(tloop(u),t=1,t=5)|ave(u+1,t=1,t=4)-1
tloop(ave(u,x=1,x=36))|tloop(aave(u,lon=0,lon=360,lat=-90,lat=90))|tloop(u*2)|tmave(maskout(const(u,1),u),u,t=1,t=12)
tcorr(u,v,t=1,t=12)|tregr(u,v,t=1,t=12)|tcorr(ave(u,x=1,x=5),v,t=1,t=12)|scorr(u,v,lon=0,lon=350,lat=-90,lat=90)|sregr(u,v,lon=0,lon=350,lat=-90,lat=90)
sum(q,x=1,x=36)|min(u,t=1,t=9)|maxloc(u,t=1,t=9)|coll2gr(1,u)|u;v|abs(u,v)|ave(u)|ave(u,x=1)|nosuch(u)'''.replace('\n', '|').split('|')

# Two fields with some values in common, one of them with fewer dimensions, and numbers; in both orders
EXPRESSIONS += ['%s%s%s' % (two[::order][0], op, two[::order][1]) for two in (('gint(u/3)', 'gint(u(lat=0)/3)'), ('gint(u/3)', '1'))
                for op in ('+', '-', '*', '/', '>', '<', '>=', '<=', '=', '!=', '&', '|') for order in (1, -1)]

RANGES = {  # of the functions over one dimension
    'x': '''x=1,x=36|x=3,x=7|x=2.5,x=6.3|x=7,x=3|x=5,x=5|x=-3,x=50|lon=0,lon=360|lon=0,lon=350|lon=355,lon=365|lon=-20,lon=20
lon=33,lon=77|lon=180,lon=-180|x=1,x=36,3|x-1,x+1|x=12,x=13''',
    'y': '''y=1,y=19|y=2.5,y=9.2|y=9,y=2|y=0,y=25|lat=-90,lat=90|lat=33,lat=-12|lat=-25,lat=44|lat=-100,lat=100|y=2,y=18,2|y-1,y+1
y=5,y=5''',
    'z': 'z=1,z=6|z=2,z=4|z=4,z=2|z=0,z=9|z=1.5,z=3.4|lev=1000,lev=300|lev=900,lev=400|lev=300,lev=1000|z=1,z=6,2|z-1,z+1|z=3,z=3',
    't': '''t=1,t=12|t=3,t=9,2|t=9,t=3|t=-2,t=60|t-1,t+1|t=4,t=4|time=00z1jan2020,time=00z3jan2020
time=06z1jan2020,time=00z4jan2020,1dy|t=1,t=20,12hr|t+0,t=24,4''',
}
RANGES = {k: v.replace('\n', '|').split('|') for k, v in RANGES.items()}
LINES = ['ave', 'mean', 'sum', 'sumg', 'min', 'max', 'minloc', 'maxloc']

BOXES = '''lon=0,lon=360,lat=-90,lat=90|x=1,x=36,y=1,y=19|global|g|x=2.5,x=20.3,y=3.2,y=9.9|lon=33,lon=77,lat=-25,lat=44
lon=-20,lon=20,lat=60,lat=90|lon=355,lon=365,lat=-5,lat=5|x=7,x=3,y=9,y=2|x=0,x=40,y=0,y=25|lon=20,lon=20,lat=10,lat=10
x=11,x=14,y=4,y=6'''.replace('\n', '|').split('|')
AREAS = ['aave', 'amean', 'asum', 'asumg', 'atot', 'amin', 'amax', 'aminlocx', 'aminlocy', 'amaxlocx', 'amaxlocy']

STATIONS = '''ts|slp-1000|ts-273.15|st|su(lev=700)|st(z=1)|mag(su,sv)|atan2(su,sv)|maskout(ts,ts-285)|maskout(ts,1)|ts/slp|abs(su)|-ts|ts(t+1)
stnave(ts,t=1,t=8)|stnave(ts,t=1,t=8,-m2)|stnmin(ts,t=1,t=8)|stnmax(ts,t=1,t=8)|stnmin(st,t=2,t=5)|ts(stid=S012)|ave(ts,t=1,t=3)|const(ts,1)
gr2stn(g.2,ts)|ts-gr2stn(g.2,ts)|oacres(g.2,ts)|oacres(g.2,ts,8,4,2)|oacres(g.2,ts,20,10,7,4,2)|oabin(g.2,ts)|oabin(g.2,ts,-f)|oabin(g.2,ts,-c)
oabin(g.2,ts,-l)|oabin(g.2,ts,-min)|oabin(g.2,ts,-max)|oabin(g.2,ts,-sum)|smth9(oacres(g.2,ts))|aave(oacres(g.2,ts),global)|cdiff(ts,x)|skip(ts,2)
ts*lat|lat|ts+g.2|vint(slp,st,500)'''.replace('\n', '|').split('|')


def expression(r, depth, free):
    """One made up at random. free: the dimensions that do not vary, over which can be averaged."""
    def one():
        return expression(r, depth-1, free)
    if depth <= 0:
        return r.choice(['u', 'v', 'q', 't', 'u', 'v', 'ps', 'lat', 'lon', 'lev', 'u(t+1)', 'v(z=2)', 't(lat=0)', '2', '0.5'])
    p = r.random()
    if p < 0.30:
        return '(%s%s%s)' % (one(), r.choice('+-*/'), one())
    if p < 0.42:
        return '%s(%s)' % (r.choice(['abs', 'sin', 'cos', 'smth9', 'gint', 'log']), one())
    if p < 0.52:
        return 'maskout(%s,%s)' % (one(), one())
    if p < 0.60:
        return 'if(%s%s%s,%s,%s)' % (one(), r.choice(['>', '<', '>=', '<=']), one(), one(), one())
    if p < 0.66:
        return 'const(%s,%s%s)' % (one(), r.choice('013'), r.choice(['', '', ',-u', ',-a']))
    if p < 0.72:
        return '%s(%s,%s)' % (r.choice(['pow', 'mag', 'atan2', 'hdivg', 'hcurl']), one(), one())
    if p < 0.90 and free:
        return '%s(%s,%s)' % (r.choice(LINES), one(), r.choice(RANGES[r.choice(free)]))
    if p < 0.97 and 'x' in free and 'y' in free:
        return '%s(%s,%s)' % (r.choice(AREAS), one(), r.choice(BOXES))
    return one()


def calculations():
    first = ['set gxout print', 'set prnopts %.7g 8 1', 'set warn off']
    grid = ['open grid.ctl', *first]
    for place in PLACES:
        yield grid+place, ['d '+e for e in EXPRESSIONS]

    # every function over one dimension with every range, the weights as the original has them, and with -b
    for operand, place in ('q', PLACES[5]), ('q', PLACES[0]), ('ps', PLACES[3]), ('u', PLACES[10]), ('u*q', PLACES[7]):
        for ranges in RANGES.values():
            yield grid+place, ['d %s(%s,%s%s)' % (f, operand, r, b) for f in LINES for r in ranges
                               for b in (['', ',-b'] if f in LINES[:4] else [''])]
    for operand in 'q', 'u*q', 'ps', '1':
        yield grid+PLACES[0], ['d %s(%s,%s)' % (f, operand, b) for f in AREAS for b in BOXES]
    yield grid+PLACES[4], ['d %s(q,%s)' % (f, b) for f in AREAS for b in BOXES[:7]]
    yield grid+PLACES[0], ['d %s(u,%s,%s)' % (f, o, b) for f in ('scorr', 'sregr') for o in ('v', 'q') for b in BOXES]
    # of fields that lack Y or X
    yield grid+PLACES[0], ['d %s(%s,%s)' % (f, o, b) for f in AREAS for o in ('ave(u,x=1,x=36)', 'mean(q,y=1,y=19)')
                           for b in ('g', 'x=3,x=9,y=4,y=12')]+['d scorr(ave(u,x=1,x=36),lat,g)', 'd scorr(u,ave(u,x=1,x=36),g)']

    # a region, its latitudes uneven, its steps months
    region = ['open region.ctl', *first]
    here = ['set lon 115', 'set lat 20', 'set lev 500', 'set t 5']
    ranges = '''x=1,x=16|x=2.5,x=6.3|lon=110.5,lon=129.25|lon=100,lon=140|lon=112,lon=118|y=1,y=11|y=2.5,y=9.2|lat=10,lat=28.2|lat=0,lat=40
lat=14,lat=22|z=1,z=5|lev=0,lev=3000|lev=100,lev=2000|t=1,t=12|t=1,t=24,12|time=jan2019,time=dec2019|time=jan2019,time=dec2020,1yr
t-1,t+1'''.replace('\n', '|').split('|')
    yield region+here, ['d %s(t,%s%s)' % (f, r, b) for f in LINES for r in ranges for b in (['', ',-b'] if f in LINES[:4] else [''])]
    boxes = '''global|lon=110.5,lon=129.25,lat=10,lat=28.2|lon=100,lon=140,lat=0,lat=40|lon=112,lon=118,lat=14,lat=22|x=1,x=16,y=1,y=11
x=2.5,x=6.3,y=2.5,y=9.2'''.replace('\n', '|').split('|')
    yield region+here, ['d %s(%s,%s)' % (f, o, b) for f in AREAS for o in ('t', 'h') for b in boxes]
    for place in here, ['set lon 112 125', 'set lat 12 27', 'set lev 500', 'set t 5'], ['set lon 115', 'set lat 20', 'set lev 0 6000', 'set t 1 24']:
        yield region+place, ['d '+e for e in '''t|t-h|t(t+12)-t|ave(t,t+0,t=24,12)|cdiff(t,x)|cdiff(t,y)|hdivg(t,t)|hcurl(t,t)|smth9(t)|lat|lev
fndlvl(t,270,lev=10,lev=6000)|tloop(ave(t,x=1,x=16))|t(lev=1000)|t(time=mar2020)|t(lat=21)'''.replace('\n', '|').split('|')]

    # what is defined first: along other dimensions, for a climate, and changed afterwards
    for lines in (['set lon 0 350', 'set lat -90 90', 'set lev 850', 'set t 3', 'define a=u*2', 'define b=ave(q,t=1,t=10)'],
                  ['set lon 0 360', 'set lat -30 60', 'set lev 1000 200', 'set t 3', 'define a=u+v', 'define b=q', 'set lev 500'],
                  ['set lon 0 350', 'set lat -90 90', 'set lev 850', 'set t 1 10', 'define a=u', 'define b=ave(q,x=1,x=36)', 'set t 4'],
                  ['set lon 0 90', 'set lat 0 40', 'set z 1 3', 'set t 1 4', 'define a=u', 'define b=a*q', 'set t 2', 'set z 2'],
                  ['set lon 40', 'set lat 40', 'set z 1', 'set t 1 8', 'define a=ave(u,t+0,t=24,8)', 'modify a diurnal', 'define b=1',
                   'set t 11 20'],
                  ['set lon 40', 'set lat -90 90', 'set z 1', 'set t 1', 'define a=u*0', 'define b=5', 'set defval a 1 3 99']):
        yield grid+lines, ['d '+e for e in '''a|b|a+b|a-u|a(lev=850)|a(t=2)|b(z=2)|a.1|ave(a,x=1,x=36)|ave(a,t=1,t=4)|ave(b,z=1,z=3)|max(a,y=1,y=19)
aave(a,global)|aave(b,lon=20,lon=170,lat=-33,lat=44)|asum(a,g)|smth9(a)|cdiff(a,x)|a(t+1)-a|sum(b,lon=0,lon=90)|if(a>b,a,b)|tloop(a)'''
                           .replace('\n', '|').split('|')]
    region_months = ['set lon 115', 'set lat 20', 'set lev 500', 'set t 1 12', 'define a=ave(t,t+0,t=24,12)', 'modify a seasonal', 'set t 1 24']
    yield region+region_months, ['d a', 'd t-a', 'd ave(a,t=1,t=12)', 'd ave(t-a,t=1,t=24)', 'd a(t=14)']

    ens = ['open ens.ctl', *first]
    for place in PLACES[0], PLACES[5], PLACES[11]:
        for member in 'set e 1', 'set e 3', 'set ens e2':
            yield ens+place+[member], ['d '+e for e in 'u|u(e=2)|u(ens=e3)|u-u(e=1)|ave(u,e=1,e=3)|max(u,e=1,e=3)|maxloc(u,e=1,e=3)|'
                                       'ave(u(e=2),t=1,t=4)|u(e+1)|aave(u(e=2),g)'.split('|')]
    yield ens+PLACES[0]+['set e 1 3'], ['d u', 'd ave(u,t=1,t=4)', 'd ave(u,e=1,e=3)', 'd u-ave(u,e=1,e=3)', 'd tloop(u)']

    both = ['open grid.ctl', 'open fine.ctl', *first]
    for place in PLACES[0], PLACES[1], PLACES[2], PLACES[5], ['set lon 20 90', 'set lat -20 50', 'set lev 1000', 'set t 2']:
        yield both+place, ['d '+e for e in 'g.2|u-g.2|lterp(g.2,u)|lterp(u,g.2)|lterp(u,g.2,aave)|lterp(g.2,u,aave)|lterp(g.2,u,aave,75)|'
                           'lterp(u,g.2,bilin)|lterp(u,g.2,bessel)|aave(g.2,global)|asum(g.2,g)|ave(g.2,lon=0,lon=360)|ave(g.2,lat=-90,lat=90)|'
                           'u-lterp(g.2,u)|lterp(q,g.2)'.split('|')]

    stations = ['open stations.ctl', 'open fine.ctl', *first]
    for place in (['set lon 0 360', 'set lat -90 90', 'set lev 1000', 'set t 1'],
                  ['set lon 60 200', 'set lat 0 80', 'set lev 850', 'set t 3']):
        yield stations+place, ['d '+e for e in STATIONS]
    yield stations+['set lon 60', 'set lat 40', 'set lev 1000 500', 'set t 2'], ['d st(stid=S011)', 'd su(stid=S007)*2', 'd ts', 'd st']
    yield stations+['set x 1', 'set y 1', 'set z 1', 'set t 1 8'], ['d ts(stid=S012)', 'd ts(stid=S014)-273.15', 'd slp(stid=S001)', 'd ts(stid=NONE)']

    r = random.Random(1)
    for place, free in zip(PLACES, ('xyzt', 'yzt', 'xzt', 'xyt', 'xyz', 'zt', 'zt', 'yt', 'xt', 'yz', 'xz', 'xy')):
        yield grid+place, ['d '+expression(r, r.choice((1, 2, 2, 3)), free) for n in range(60)]


KINDS = ['contour', 'shaded', 'shade1', 'shade2', 'shade2b', 'grfill', 'grid', 'vector', 'barb', 'stream', 'bar', 'line', 'errbar',
         'linefill', 'scatter']
TWO = ['vector', 'barb', 'stream', 'errbar', 'linefill', 'scatter']

SETTINGS = '''set mproj scaled|set mproj nps|set mproj sps|set mproj robinson|set mproj mollweide|set mproj lambert|set mproj orthogr
set mproj off|set mproj nps ; set lat 20 90|set mproj sps ; set lat -90 -20|set mproj lambert ; set lon 60 150 ; set lat 10 60
set mproj nps ; set lon 60 150 ; set lat 10 80 ; set mpvals 80 130 20 60|set cint 3|set clevs -5 0 5|set clevs -5 0 5 ; set ccols 2 3 4 5
set cmin 0|set cmax 0|set black -2 2|set ccolor 3|set ccolor rainbow|set ccolor revrain|set cstyle 3|set cthick 8|set cterp on|set csmooth on
set csmooth linear|set clab off|set clab forced|set clab masked|set clab %g%|set clab %.1f|set clopts 2 5 0.12|set clskip 2 5
set rbrange -5 5|set rbcols 2 3 4 5 6|set rbcols auto|set frame off|set frame circle|set grid off|set grid horizontal 3 5|set grid vertical
set grid on 1 8|set xaxis 0 100 10|set yaxis -5 5 1|set xaxis 0 100 10 ; set xflip on|set yflip on|set xyrev on|set xlab off|set ylab off
set xlab %.2f|set xlint 30|set ylint 15|set xlevs 10 90 200|set ylevs -30 0 45|set xlopts 2 5 0.15|set ylopts 3 4 0.1|set xlpos 0 t
set ylpos 0 r|set xlabs a|b|c|d|set ylabs a|b|c|set tlsupp year|set annot 4 6|set font 3|set strmden 3|set strmden 8 0.2 0.1|set arrscl 0.5 10
set arrowhead 0.1|set arrlab off|set ccolor 0|set map 2 3 5|set mpdset hires|set mpdset mres|set mpdraw off|set mpt 0 off|set mpt * 3 1 4
set poli off|set parea 2 9 2 7|set vpage 0 5 0 4|set vpage 1 10 1 7|set digsiz 0.05|set dignum 2|set dignum 1 ; set digsiz 0.1
set background 3|set display white|set rgb 20 200 100 50 ; set ccolor 20|set zlog on|set lfcols 4 9|set fgvals 1 2 3 4 -3 5
set barbopts filled|set baropts outline|set bargap 40|set barbase 0|set cmark 5|set line 3 1 6|set string 4 bl 5 0|set log1d logv
set vrange 0 10|set vrange2 -5 5|set missconn on|set gridln off|set gridln 4|set strsiz 0.2|set axlim -20 20|set clevs 0 3 ; set ccolor 4
set xaxis 0 1 0.1 ; set yaxis 0 1 0.1|set clip 3 6 3 6|set grads on ; set timelab off'''


def settings():
    """One picture for each; the labels have the separator of this list in them."""
    text = SETTINGS.replace('\n', '|').replace('a|b|c|d', 'a;b;c;d').replace('a|b|c', 'a;b;c')
    return [s.replace('a;b;c;d', 'a|b|c|d').replace('a;b;c', 'a|b|c') for s in text.split('|')]


def pictures():
    plain = ['open grid.ctl', 'set warn off', 'set grads off', 'set timelab off']
    for place in PLACES:
        yield plain+place, ['set gxout %s ; d %s' % (kind, e) for kind in KINDS
                            for e in (['u;v', 'q;v'] if kind in TWO else ['u', 'q*1000'])]
    # each setting with the kinds of pictures that it has to do with
    for kind, asked in ('contour', 'u'), ('shaded', 'u'), ('grfill', 'q*1000'), ('vector', 'u;v'):
        yield plain+PLACES[5], ['%s ; set gxout %s ; d %s' % (s, kind, asked) for s in settings()]
    for place in PLACES[1], PLACES[3], PLACES[4], PLACES[9], PLACES[11]:
        yield plain+place, ['%s ; d u' % s for s in settings() if 'mp' not in s]
    # one over the other, titles, shapes, pieces of the page, and other files
    yield plain+PLACES[5], '''set gxout shaded ; d u ; set gxout contour ; d q*1000 ; draw title One over the other\\of two lines ; draw xlab x ; draw ylab y
set gxout shaded ; d u ; d v ; d t
set gxout contour ; d u ; set ccolor 1 ; set cstyle 2 ; d v ; set gxout vector ; d skip(u,2,2);v
set vpage 0 5.5 0 4.25 ; d u ; set vpage 5.5 11 4.25 8.5 ; set gxout shaded ; d v ; set vpage off ; draw string 5 4 Both
set parea 1 5 1 4 ; d u ; set parea 6 10 1 4 ; d v ; set parea off
draw line 1 1 5 5 ; set line 3 2 6 ; draw rec 2 2 4 5 ; set line 4 ; draw recf 5 5 6 7 ; draw polyf 7 1 8 3 9 1 7 1
draw mark 1 1 1 0.2 ; draw mark 2 2 1 0.2 ; draw mark 3 3 1 0.2 ; draw mark 4 4 1 0.2 ; draw mark 5 5 1 0.2 ; draw mark 9 6 1 0.2 ; draw mark 12 7 1 0.2
set string 2 c 6 30 ; set strsiz 0.3 0.4 ; draw string 5 4 Some `3text`0 a`a2`n b`b3`n ; draw string 5 6 100%
draw barb 3 3 20 30 0.3 ; draw wxsym 5 5 5 0.5 ; draw wxsym 41 7 5 0.5 2 5
set gxout shaded ; d u ; run cbarn
set gxout shaded ; d u ; run cbarn 1 1
set gxout shaded ; d u ; run cbar
set gxout line ; set lat 0 ; d u ; d v ; d u(z=5)
set gxout bar ; set lat 0 ; set lon 0 120 ; set bargap 30 ; d u ; set gxout line ; d v
set gxout stat ; d u
set t 1 last ; set lat 0 ; set lon 0 ; d u ; d ave(u,t-1,t+1)
set t 1 20 ; set lat 0 ; set gxout shaded ; d u
set lev 1000 200 ; set lat 0 ; set gxout shaded ; d u ; set gxout contour ; d t
set lev 1000 200 ; set lon 0 ; set zlog on ; set gxout shaded ; d u
set lev 1000 200 ; set lon 0 ; set lat 0 ; d u ; d v
set lon 100 160 ; set lat 0 50 ; set mpdset hires ; set gxout shaded ; d u ; draw map
set lon -180 180 ; set mproj robinson ; set gxout shaded ; d u
set lon 0 360 ; set mproj orthogr ; set lon -90 90 ; set gxout grfill ; d u
set mproj nps ; set lat 0 90 ; set frame circle ; set gxout shaded ; d u ; set gxout contour ; d v
set gxout fgrid ; set fgvals 1 2 2 3 ; d gint(u/5)
set gxout shaded ; set clevs -5 0 5 10 ; set rgb 31 10 20 200 ; set rgb 32 200 20 10 120 ; set ccols 31 32 3 4 5 ; d u ; run cbarn
set gxout grfill ; d maskout(u,q-0.005) ; set gxout contour ; d ps
set x 1 ; set y 1 ; d u
set lon 0 40 ; set lat 0 40 ; set gxout grid ; d u ; set gxout grid ; set dignum 1 ; d v
set z 1 ; set t 1 12 ; set lon 20 ; set lat 20 ; set gxout tserwx ; d t;t;u;v
set z 1 ; set t 1 12 ; set lon 20 ; set lat 20 ; set gxout tserbarb ; d u;v
set xlab %g deg ; set ylab %g N ; d u ; c ; d v'''.split('\n')
    region = ['open region.ctl', 'set warn off', 'set grads off', 'set timelab off']
    yield region, ['set gxout %s ; %s ; d %s' % (kind, place, e) for kind in ('contour', 'shaded', 'grfill') for e in ('t', 't-h')
                   for place in ('set z 2', 'set mpdset hires', 'set lon 112 125 ; set lat 12 27', 'set lat 20 ; set z 1 5',
                                 'set lat 20 ; set lon 115 ; set z 1 5', 'set lat 20 ; set lon 115 ; set t 1 24',
                                 'set lat 20 ; set lon 115 ; set z 1 5 ; set t 1 24', 'set mproj lambert')]
    stations = ['open stations.ctl', 'set warn off', 'set grads off', 'set timelab off', 'set lon 0 360', 'set lat -90 90', 'set lev 850', 'set t 1']
    shown = ['set gxout value ; d ts-273', 'set gxout value ; d ts-273;slp', 'set gxout barb ; d su;sv', 'set gxout barb ; d su;sv;st',
             'set gxout vector ; d su;sv', 'set gxout stnmark ; d ts', 'set gxout stnmark ; d ts;slp', 'set gxout findstn ; d ts',
             'set gxout model ; d su;sv;st;st;slp;slp']
    yield stations, shown+['%s ; %s' % (s, p) for p in (shown[0], shown[2], shown[5]) for s in
                           ('set ccolor 3', 'set digsiz 0.05', 'set stid on', 'set dignum 2', 'set cmark 3', 'set cthick 8',
                            'set clevs 280 290 300 ; set ccols 2 3 4 5', 'set mproj nps ; set lat 20 90', 'set lon 0 90 ; set lat 0 50')]


# QUERY after different pictures, and what SET and the other commands say, also to mistakes

QUERIES = '''q gxout|q gxinfo|q shades|q contours|q dims|q ctlinfo|q file|q files|q attr|q time|q xinfo|q define|q undef|q cache
q w2xy 100 20|q xy2w 5 4|q gr2w 5 5|q w2gr 100 20|q xy2gr 5 4|q gr2xy 5 5|q pp2xy 5 4|q ens|q dialog|q string hello|q strlen hello
q fwrite|q sdfwrite|q lats|q calendar|q transform|q map|q line|q font|q warn|q datetime|q fgrid|q xlabs|q ylabs|q axlim|q defval u 3 3'''

SET = '''annot 2 6|annot|antialias on|antialias|arrlab on|arrlab|arrowhead 0.1|arrowhead -0.2|arrowhead|arrscl 0.5 10|arrscl 1|arrscl
axlim -10 40|axlim auto|axlim|background 1|background|barbopts filled|barbopts outline|barbopts 1|barbase 0|barbase top|barbase bottom
bargap 20|bargap 200|bargap|baropts outline|baropts filled|baropts|black -1 1|black off|black|cachesf 2|cachesf|ccolor 4|ccolor rainbow
ccolor revrain|ccolor 300|ccolor|ccols 2 3 4 5|ccols|cint 5|cint 0|cint -3|cint|clab on|clab off|clab forced|clab %g m|clab masked|clab
clevs 1 2 3|clevs|clip 1 5 1 5|clip|clopts 1 5 0.1|clopts -1|clopts|clskip 2|clskip 2 3|clskip|cmark 3|cmark 0|cmark|cmax 30|cmax|cmin 0|cmin
csmooth on|csmooth off|csmooth linear|csmooth|cstyle 3|cstyle 0|cstyle|cterp on|cterp off|cthick 6|cthick|datawarn off|datawarn on|datawarn
dbuff off|dfile 1|dfile 9|dfile|digsiz 0.1|digsiz|dignum 2|dignum|display color white|display color black|display greyscale|display
e 1|e 2|e|ens 1|errbar 0.1|fgvals 1 2 3 4|fgvals|font 1|font 300|font|frame on|frame circle|frame off|frame|fwrite -le -st -cl x.dat
fwrite|grads off|grads on|grads|grid on 5 1|grid horizontal|grid vertical|grid off|grid on|grid|gridln off|gridln 2|gridln auto|gridln
gxout contour|gxout shaded|gxout grfill|gxout vector|gxout stat|gxout nosuch|gxout|imprun nosuch|imprun off|lat -30 30|lat 0|lat|lat a|lev 850
lev 1000 200|lev|lfcols 3 4|lfcols|line 2 1 6|line 300|line|log1d logh|log1d off|log1d|lon 0 90|lon -180 180|lon|looping on|looping off|looping
loopdim t|loopdim|loopincr 2|loopincr|lwid 3 0.1|lwid|map 2 1 4|map auto|map|mdlopts blank|mdlopts dig3|mdlopts|missconn on|missconn off
missconn|mpdraw off|mpdraw on|mpdraw|mpdset lowres|mpdset hires|mpdset|mproj scaled|mproj nosuch|mproj latlon|mproj|mpt * 2|mpt 1 off|mpt
mpvals 1 2 3 4|mpvals off|mpvals|parea 1 5 1 5|parea off|parea 5 1 1 5|parea|poli off|poli on|poli|prnopts %g 5 1|prnopts|rband 1 box 1 1 2 2
rband|rbcols 2 3 4|rbcols auto|rbcols|rbrange 0 10|rbrange|rgb 20 1 2 3|rgb 5 1 2 3|rgb 20 300 2 3|rgb|solid 1|stat on|stat off|stat|stid on
stid off|stid|stnprint on|stnprint off|string 1 c 5 0|string 1 zz|string|strmden 5|strmden|strsiz 0.1|strsiz 0.1 0.2|strsiz|sdfwrite x.nc|sdfwrite
t 1|t 1 5|t 99|t|t 1 last|t a|time 00z1jan2020|time nosuch|time|tile 1 1 5 5|tlsupp year|tlsupp|undef 5|undef file|undef dfile|undef
vpage 0 5 0 5|vpage off|vpage 5 1 1 1|vpage|vrange 0 10|vrange|vrange2 0 10|vrange2|warn off|warn on|warn|wxcols 1 2 3 4 5 6|wxcols|x 5|x 1 36
x|x 0|xaxis 0 10 1|xaxis|xflip on|xflip off|xflip|xlab on|xlab off|xlab auto|xlab %g|xlab|xlabs a b|xlabs|xlevs 1 2 3|xlevs|xlint 20|xlint|xlopts 1 4 0.1
xlopts|xlpos 0 b|xlpos|xsize 500 400|xsize|xyrev on|xyrev off|xyrev|y 5|y 1 19|y|yaxis 0 10 1|yaxis|yflip on|yflip off|ylab on|ylab off|ylab
ylabs a b|ylevs 1 2|ylint 10|ylint|ylopts 1 4 0.1|ylpos 0 l|z 1|z 1 6|z 9|z|zlog on|zlog off|zlog|nosuch 1|coslat 1|cachesf 1'''

OTHER = '''d nothing|d u+|d u*(|d ave(u)|d u(lev=850|d u;v;u;v|d|define|define a|define a=u|define a = u*2|q define|undefine a|undefine a|undefine zz
modify a seasonal|modify zz diurnal|close 5|open|open nofile.ctl|draw|draw string|draw string 1 1|draw string 1 1 hi|draw line 1 1|draw line 1 1 2 2
draw rec 1 1 2|draw recf 1 1 2 2|draw mark 3 1 1 0.1|draw mark 99 1 1 0.1|draw polyf 1 1|draw title|draw xlab x|draw ylab|draw barb 1 1 5 5 0.1
draw wxsym 100 1 1|draw zz|clear zz|clear norset|clear events|clear graphics|clear hbuff|c|swap|enable print x.gmf|print|disable print|gxprint|gxprint x.zz
run|run nofile.gs|exec|exec nofile|collect 1|collect 1 free|collect 99|flush|sdfopen|sdfopen nofile.nc|xdfopen|xdfopen nofile|zz|zz 1 2|set
q|q zz|q w2xy|q w2xy 1|q xy2w|q gr2w|q defval|q defval zz 1 1|q defval a 999 999|q attr 5|q file 5|q ctlinfo 5|q string|q strlen|q xy2w a b
close 2|open region.ctl|q files|set dfile 2|q file|q dims|close 2|q files|reset|q gxout|reinit|d u|q file'''


def listed(text):
    return text.replace('\n', '|').split('|')


def texts():
    grid = ['open grid.ctl', 'set lon 0 360', 'set lat -90 90']
    asked = listed(QUERIES)
    yield grid, asked
    for more in (['d u'], ['set gxout shaded', 'd u'], ['set gxout grfill', 'set clevs 1 2 3', 'set ccols 4 5 6 7', 'd u'],
                 ['set lat 0', 'd u'], ['set lat 0', 'set gxout bar', 'd u'], ['set lon 0', 'set lat 0', 'set t 1 12', 'd u'],
                 ['set lon 0', 'set lev 1000 200', 'd u'], ['set lon 0', 'set lat 0', 'set lev 1000 200', 'd u'],
                 ['set lon 0', 'set lat 0', 'd u'], ['set mproj nps', 'set lat 20 90', 'd u'], ['set vpage 1 5 1 5', 'd u'],
                 ['set gxout vector', 'd u;v'], ['set gxout stat', 'd u'], ['set gxout stat', 'd u;v']):
        yield grid+more, asked
    yield ['open region.ctl', 'set gxout shaded', 'd t'], asked
    # with the axes exchanged
    places = listed('q gr2w 3 2|q gr2xy 3 2|q xy2gr 5 4|q xy2w 5 4')
    yield (['open grid.ctl', 'set lon 50', 'set lat 20', 'set z 1 5', 'set t 1 9', 'd u'], places+['q w2gr 12z02jan2020 600', 'q w2xy 12z02jan2020 600'])
    for vary, world in (('set lat 20 ; set lev 1000 300', '600 100'), ('set lev 850 ; set mproj off', '20 100'), ('set lat 20 ; set t 1 9', '12z02jan2020 100')):
        yield ['open grid.ctl', 'set lon 0 200', 'set xyrev on', *vary.split(' ; '), 'd u'], places+['q w2gr '+world, 'q w2xy '+world]
    yield ['open ens.ctl', 'set e 2'], asked
    yield ['open stations.ctl'], asked
    yield ['open grid.ctl', 'open fine.ctl', 'set dfile 2', 'set t 3'], asked
    yield ['open grid.ctl'], ['set '+s for s in listed(SET)]
    yield ['open grid.ctl'], ['set %s ; q gxout' % s for s in listed(SET) if s.split()[0] in ('gxout', 'stat', 'cint', 'clevs', 'ccols')]
    yield ['open grid.ctl'], ['set %s ; q dims' % s for s in listed(SET) if s.split()[0] in ('lon', 'lat', 'lev', 't', 'x', 'y', 'z', 'time', 'e')]
    yield ['open grid.ctl'], listed(OTHER)
    # q contours, q shades, and set gxout stat of all that is drawn
    levels = '|set cint 2|set clevs -3 0 7|set clevs 1 2 ; set ccols 5 6 7|set cmin 0|set cmax 5|set black -2 2|set rbrange -5 5|set rbcols 3 4 5|set ccolor revrain'
    yield (grid, ['%sset gxout %s ; d %s ; q %s' % (s+' ; ' if s else '', kind, e, q) for s in levels.split('|')
                  for kind, q in (('contour', 'contours'), ('shaded', 'shades'), ('grfill', 'shades')) for e in ('u', 'q', 'u*0+1', 'u*1e6')])
    # what is read from descriptors, and what a value in the middle of the data is then; files without a descriptor
    for name in compare.make_descriptors():
        yield ['open %s.ctl' % name], ['reinit ; open %s.ctl' % name, 'q ctlinfo', 'q file', 'q dims', 'q attr',
                                  'set x 3 ; set y 4 ; set z 2 ; set t 2 ; d u']
    for name, variable in (('calendar_noleap', 'v'), ('calendar_standard', 'v'), ('cartesian', 'th'), ('long_names', 'a_variable_name'),
                           ('netcdf4_types', 'ub'), ('no_coords', 'v'), ('no_levels', 'v'), ('packed_1', 'u'), ('profile', 't'),
                           ('uneven_times', 'u'), ('zonal_mean', 'u'), ('model', 'ua')):
        yield ['sdfopen %s.nc' % name], ['reinit ; sdfopen %s.nc' % name, 'q ctlinfo', 'q file', 'q dims', 'q attr', 'd '+variable,
                                  'set x 1 ; set y 1 ; set z 1 ; set t 1 ; d '+variable]
    yield grid, ['set gxout stat ; set stat on ; d '+e for e in ('u', 'q', 'u*0', 'u;v', 'q;u', 'maskout(u,-1)', '5', 'u(lat=0)')]


LISTS = {'calculations': calculations, 'pictures': pictures, 'texts': texts}


# The answers

def reason(part, setup, asked, original, here):
    for of, pattern, answer, why in DIFFERENT:
        if of == part and re.search(pattern, ' ; '.join(setup)+' > '+asked) and re.search(answer, '\n'.join(original), re.M):
            return why
    return None


def write(part, sections):
    head = {'calculations': 'how many values, how many of them missing, the least, the greatest, the mean, and the mean with a weight for each place',
            'pictures': 'what is drawn in each color; drawn.c tells what the lines mean',
            'texts': 'what is printed, line by line'}[part]
    lines = ['# %s. Made by record.py; README.md tells how to read this.' % head[0].upper().join(['', head[1:]])]
    for setup, items in sections:
        lines.append('@ '+' ; '.join(setup))
        for item in items:
            lines.append('> '+item.asked)
            if item.why:
                lines.append('! '+item.why)
                lines += ['-'+line for line in item.original]+['+'+line for line in item.here]
            else:
                lines += [' '+line for line in item.here]
    (compare.HERE/(part+'.txt')).write_text('\n'.join(lines)+'\n')


def main():
    if len(sys.argv) < 3 or not all(p in compare.PARTS for p in sys.argv[3:]):
        raise SystemExit(__doc__)
    contents = os.path.abspath(sys.argv[2])
    build = os.path.abspath(os.environ.get('OPENGRADS_BUILD_ROOT') or str(compare.REPO/'build'))
    work = compare.prepare(sys.argv[1])
    programs = compare.Program.original(contents, work), compare.Program.here(build, work)
    unknown = 0
    for part in sys.argv[3:] or compare.PARTS:
        with compare.workers() as pool:
            jobs = [(setup, asked, [pool.submit(p.answers, part, '%s%d' % (part[0], n), setup, asked) for p in programs])
                    for n, (setup, asked) in enumerate((s, list(dict.fromkeys(a)) if part != 'texts' else a) for s, a in LISTS[part]())]
            sections, total, other = [], 0, 0
            for setup, asked, two in jobs:
                items = []
                for one, original, here in zip(asked, *(job.result() for job in two)):
                    item = compare.Item(one, original, here)
                    total += 1
                    if not compare.SAME[part](original, here, one):
                        other += 1
                        item.why = reason(part, setup, one, original, here) or '?'
                        if item.why == '?':
                            unknown += 1
                            if unknown <= int(os.environ.get('SHOW', 40)):
                                print('NO REASON, %s: %s > %s' % (part, ' ; '.join(setup), one))
                                print('\n'.join(itertools.chain(('  original: '+x for x in original), ('  here:     '+x for x in here))))
                    items.append(item)
                sections.append((setup, items))
        print('%s: %d asked, %d answered in another way' % (part, total, other), flush=True)
        if not unknown or os.environ.get('DRAFT'):
            write(part, sections)
    if unknown:
        raise SystemExit('%d answers differ without a reason in DIFFERENT%s.' % (unknown, '' if os.environ.get('DRAFT') else ': not written'))


if __name__ == '__main__':
    main()
