#!/usr/bin/env bash
# What sdfopen and xdfopen find out about a file: times of all kinds, texts, members of an
# ensemble in many files, and mistakes in a descriptor. GPLv2; see COPYING.

set -euo pipefail

repo_root="$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_root="${OPENGRADS_BUILD_ROOT:-/tmp/opengrads-build-cpu}"
launcher="${OPENGRADS_LAUNCHER:-$repo_root/opengrads}"
test_root="$(mktemp -d /tmp/opengrads-self-describing-test.XXXXXX)"
trap 'rm -rf -- "$test_root"' EXIT

python3 - "$launcher" "$build_root" "$test_root" "$repo_root/pytests/data/sdf" <<'PYTHON'
import os,re,shutil,struct,subprocess,sys
from pathlib import Path
launcher,build,directory,fixtures=sys.argv[1:]
root=Path(directory); fixtures=Path(fixtures)
env=dict(os.environ,OPENGRADS_BUILD_ROOT=build,OPENGRADS_COLOR='0',OPENGRADS_HISTORY='0')

def run(*commands):
    """What is printed for each of the commands"""
    p=subprocess.run([launcher,'-bl','-d','gxdummy','-h','gxdummy'],input='\n'.join(commands+('quit','')),
                     universal_newlines=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,env=env,cwd=directory,timeout=120)
    assert p.returncode==0 and 'GX Package Terminated' in p.stdout,p.stdout
    out=[part.partition('\n')[2] for part in re.split(r'^ga-> ',p.stdout,flags=re.M)[1:]]
    assert len(out)==len(commands)+1,(len(out),p.stdout)
    return out[:-1]
def times(opened,n):
    """The label of each of the first n times"""
    out=run(opened,*sum((('set t %d'%t,'q dims') for t in range(1,n+1)),()))
    return out[0],[re.search(r'T is fixed +Time = (\S+)',o).group(1) for o in out[2::2]]
def values(opened,places):
    """The numbers at these members and times, or None"""
    out=run(opened,'set gxout print','set prnopts %g 1 1','set x 1','set y 1',*sum((('set e %d'%e,'set t %d'%t,'d v') for e,t in places),()))
    found=[re.search(r'^(-?[\d.e+]+) *$',o,re.M) for o in out[7::3]]
    return out[0],[None if m is None or float(m.group(1))<-1e8 else float(m.group(1)) for m in found]

for p in fixtures.glob('*.nc'): shutil.copy(str(p),directory)

# Times as NOAA had them were refused, with an error of the program that took a success for a failure
said,labels=times('sdfopen times_as_dates.nc',3)
assert labels==['12Z30DEC1989','12Z31DEC1989','12Z01JAN1990'],(said,labels)
# Steps under a minute, and units that nobody knows, are counted
said,labels=times('sdfopen times_in_seconds.nc',3)
assert labels==['00Z01JAN2000','00:01Z01JAN2000','00:02Z01JAN2000'],(said,labels)
assert 'the times in this file are less than a minute apart -- T counts its steps, 1 to 3, labelled in 1-minute' in said,said
(root/'units.ctl').write_text('dset ^times_in_seconds.nc\n@ time String units steps\ntdef time\n')
said,labels=times('xdfopen units.ctl',2)
assert labels==['00Z01JAN2000','00:01Z01JAN2000'] and 'the times in this file have units that are not known' in said,(said,labels)
# Years in seconds, by an attribute of the type string; of such texts only the first letter was there, or nothing
if re.search(r'^#define HAVENETCDF4 1$',Path(build,'src/config.h').read_text(),re.M):
    said,labels=times('sdfopen strings.nc',3)
    assert labels==['00Z01JAN2020','00Z01JAN2021','00Z01JAN2022'],(said,labels)
    _,about=run('sdfopen strings.nc','q file')
    assert 'File 1 : A title of several words\n' in about and re.search(r'^ +v +0 +t,y,x +Air temperature$',about,re.M),about
# An axis without different values has no scale
said,dims=run('sdfopen flat_axis.nc','q dims')
assert 'Warning: the values of lon are all the same in this file -- X counts grid points, 1 to 3.' in said,said
assert re.search(r'X is varying +Lon = 1 to 3 +X = 1 to 3$',dims,re.M),dims

# Two files with two members and two times each
template='dset ^%s\noptions template\nchsub 1 2 1\nchsub 3 4 2\ntdef time 4 linear 1jan2020 1dy\n'
every=[(1,1),(1,2),(1,3),(1,4),(2,1),(2,4)]; right=[110,120,210,220,1110,1220]
for name,edef,members in (('found',None,['low','High']),('named','edef ens',['low','High']),('sized','edef ens 2',['low','High']),
                          ('listed','edef ens 2 names a Bb',['a','Bb'])):
    (root/(name+'.ctl')).write_text(template%'members_%ch.nc'+(edef+'\n' if edef else ''))
    said,got=values('xdfopen %s.ctl'%name,every)
    assert got==right,(name,got,said)
    _,ens=run('xdfopen %s.ctl'%name,'q ens')
    assert re.findall(r'^ *\d+ +(\S+)',ens,re.M)==members or all(re.search(r'\b%s\b'%m,ens) for m in members),(name,ens)
(root/'one.ctl').write_text(template%'members_%ch.nc'+'edef ens 1 names only\n')
said,got=values('xdfopen one.ctl',every[:4]); assert got==right[:4],(got,said)
# A file for each member, by its name with its capitals
for member,first,second in (('low',1,2),('High',2,1)):
    shutil.copy(str(fixtures/('members_%d.nc'%first)),str(root/('of_%s_1.nc'%member)))
    shutil.copy(str(fixtures/('members_%d.nc'%second)),str(root/('of_%s_2.nc'%member)))
(root/'each.ctl').write_text(template%'of_%e_%ch.nc'+'edef ens 2 names low High\n')
said,got=values('xdfopen each.ctl',[(1,1),(1,4),(2,1),(2,4)]); assert got==[110,220,210,120],(got,said)
# The descriptor has the members, and the file no variable for them; or each member has files of its own
for name,dset,edef in (('bare','members_bare.nc','edef ens 2 names low High'),('sized_bare','members_bare.nc','edef ens 2'),
                       ('own','member_%e.nc\noptions template','edef %nodim% 2 names low High\ntdef time 2 linear 1jan2020 1dy')):
    (root/(name+'.ctl')).write_text('dset ^'+dset+'\n'+edef+'\n')
    said,got=values('xdfopen %s.ctl'%name,[(1,1),(1,2),(2,1),(2,2)])
    assert got==([310,320,1310,1320] if name=='own' else [110,120,1110,1120]),(name,got,said)
(root/'lacks.ctl').write_text('dset ^member_low.nc\nedef ens 2 names low High\n')
said=run('xdfopen lacks.ctl')[0]
assert 'Ensemble dimension ens is not an SDF dimension' in said and 'have %nodim% in place of its name' in said,said
# Levels that the descriptor names are like those that sdfopen finds: in hPa, and from the ground up
(root/'levels.ctl').write_text('dset ^levels_pa.nc\nzdef plev\n')
found=[]
for opened in ('sdfopen levels_pa.nc','xdfopen levels.ctl'):
    out=run(opened,'set z 1 3','q dims','set gxout print','set prnopts %g 3 1','set x 1','set y 1','d v')
    found.append((re.search(r'Lev = .*',out[2]).group(0),out[-1]))
assert found[0]==found[1] and found[0][0].startswith('Lev = 1000 to 800 ') and '101 201 301' in found[0][1],found
# Without units, their name and their values tell which way they go. 1000 to 500 hPa was upside down
levels=lambda *v: struct.pack('>4f',*v)
bare=(fixtures/'levels_unnamed.nc').read_bytes(); assert bare.count(levels(1000,850,700,500))==1 and bare.count(b'mlev')==2
for name,given,shown,order in (('mlev',(1000,850,700,500),'1000 to 500','1 2 3 4'),('mlev',(500,700,850,1000),'500 to 1000','1 2 3 4'),
                               ('plev',(500,700,850,1000),'1000 to 500','4 3 2 1'),('plev',(1000,850,700,500),'1000 to 500','1 2 3 4'),
                               ('alti',(1000,850,700,500),'500 to 1000','4 3 2 1'),('mlev',(2000,1500,700,10),'10 to 2000','4 3 2 1'),
                               ('mlev',(100000,85000,70000,500),'100000 to 500','1 2 3 4'),('mlev',(4,3,2,1),'4 to 1','1 2 3 4')):
    (root/'bare_levels.nc').write_bytes(bare.replace(b'mlev',name.encode()).replace(levels(1000,850,700,500),levels(*given)))
    out=run('sdfopen bare_levels.nc','set z 1 4','q dims','set gxout print','set prnopts %g 4 1','set x 1','set y 1','d v')
    assert 'Lev = '+shown+' ' in out[2] and order in out[-1],(name,given,out[2],out[-1])
# Tabs around what a descriptor says of a variable: the file was not opened
(root/'tabs.ctl').write_text('dset ^bare_levels.nc\ndtype\tnetcdf\nundef -999\nxdef 2 linear 100 10\nydef 2 linear 10 10\n'
                             'zdef 4 levels 4 3 2 1\ntdef 1 linear 1jan2000 1dy\nvars 1\n\tv=>speed\t4\tz,y,x\tof the wind\nendvars\n')
out=run('open tabs.ctl','q file','set gxout print','set z 3','d speed')
assert re.search(r'^ +speed +4 +z,y,x +of the wind$',out[1],re.M) and '3 3 3 3' in re.sub(r'\s+',' ',out[-1]),out
# The first file is missing, or all of them
shutil.copy(str(fixtures/'members_2.nc'),str(root/'late_2.nc'))
(root/'late.ctl').write_text(template%'late_%ch.nc'); (root/'none.ctl').write_text(template%'none_%ch.nc')
said,got=values('xdfopen late.ctl',[(1,1),(1,3),(1,4)]); assert got==[None,210,220] and re.search(r'first file of the template is missing.*late_2\.nc',said),(got,said)
said,left=run('xdfopen none.ctl','q file')
assert 'None of the files of the template none_%ch.nc can be opened' in said and 'No Files Open' in left,(said,left)

# Files whose dimensions have other names, or no values: nothing of it was opened. The files are written here,
# as NetCDF classic: the variables are (dimensions, attributes, numbers), all doubles
def netcdf(name,dims,variables):
    def text(t): t=t.encode(); return struct.pack('>i',len(t))+t+b'\0'*(-len(t)%4)
    order=list(dims); header=b'CDF\x01'+struct.pack('>i',0)+struct.pack('>ii',10,len(dims))+b''.join(text(d)+struct.pack('>i',dims[d]) for d in order)
    def count(on):
        n=1
        for d in on: n*=dims[d]
        return n
    def table(start):
        out=struct.pack('>ii',11,len(variables))
        for v,(on,atts,numbers) in variables.items():
            assert len(numbers)==count(on),(name,v)
            out+=text(v)+struct.pack('>i',len(on))+b''.join(struct.pack('>i',order.index(d)) for d in on)
            out+=(struct.pack('>ii',12,len(atts)) if atts else struct.pack('>ii',0,0))+b''.join(text(k)+struct.pack('>i',2)+text(t) for k,t in atts.items())
            out+=struct.pack('>iii',6,8*len(numbers),start); start+=8*len(numbers)
        return out
    head=header+struct.pack('>ii',0,0)
    (root/name).write_bytes(head+table(len(head)+len(table(0)))+b''.join(struct.pack('>%dd'%len(n),*n) for _,_,n in variables.values()))
def opened(command,*places):
    """What is said, X by Y by Z by T by E, and the numbers at places ('d v','x 2','y 3')"""
    out=run(command,'q file',*sum((tuple('set '+q for q in p[1:])+(p[0],) for p in places),()))
    size=re.search(r'Xsize = (\d+) +Ysize = (\d+) +Zsize = (\d+) +Tsize = (\d+) +Esize = (\d+)',out[1])
    got=[float(m) for m in re.findall(r'Result value = (\S+)',''.join(out[2:]))]
    return out[0],size and tuple(int(n) for n in size.groups()),got,out[1]
east,north={'units':'degrees_east'},{'units':'degrees_north'}
def grid(*sizes):
    """Numbers whose digits tell the place: 321 is third, second, first"""
    out=[0]
    for n in sizes: out=[10*v+i+1 for v in out for i in range(n)]
    return out
netcdf('plain.nc',dict(spec=2,ROW=3,nx=4),{'voc':(['spec','ROW','nx'],{},grid(2,3,4)),'total':(['ROW','nx'],{},grid(3,4))})
said,size,got,_=opened('sdfopen plain.nc',('d voc','x 4','y 2','z 1'),('d total','x 1','y 3'))
assert size==(4,3,2,1,1) and got==[124,31],(said,size,got)
for axis,name,n in ('X','nx',4),('Y','ROW',3),('Z','spec',2):
    assert 'no coordinate variable for %s dimension %s -- %s counts grid points, 1 to %d.'%(axis,name,axis,n) in said,said
# by their places if the names tell nothing, and by their names if they are the other way around
netcdf('places.nc',dict(a=2,b=3,c=4),{'v':(['a','b','c'],{},grid(2,3,4))}); netcdf('turned.nc',dict(nx=4,ny=3),{'v':(['nx','ny'],{},grid(4,3))})
said,size,got,_=opened('sdfopen places.nc',('d v','x 4','y 2','z 1')); assert size==(4,3,2,1,1) and got==[124],(said,size,got)
said,size,got,_=opened('sdfopen turned.nc',('d v','x 4','y 2')); assert size==(4,3,1,1,1) and got==[42],(said,size,got)
netcdf('one.nc',dict(n=9),{'v':(['n'],{},grid(9))}); said,size,got,_=opened('sdfopen one.nc',('d v','x 7')); assert size==(9,1,1,1,1) and got==[7],(said,size,got)
# the numbers of grid points are no degrees: no weights, no poles, no map
netcdf('large.nc',dict(ny=300,nx=360),{'v':(['ny','nx'],{},[float(j) for j in range(300) for i in range(360)])})
_,_,got,_=opened('sdfopen large.nc',*[(c,) for c in ('d aave(v,g)','d aave(v,x=1,x=360,y=1,y=300)','d amean(v,g)','d asum(v*0+1,g)','d atot(v*0+1,g)')],
                 *[(c,'x 5') for c in ('d ave(v,y=1,y=300)','d sum(v*0+1,y=1,y=300)','d gint(v*0+1,y=1,y=300)')])
assert got==[149.5,149.5,149.5,108000,108000,149.5,300,300],got
out=run('sdfopen large.nc','draw map','define w=v','d aave(w,g)','d v')
assert 'there is no map' in out[1] and '149.5' in out[3] and 'latitude goes from' not in out[0],out
# also where only one of the two counts: no metres, and no cosine of the latitude
netcdf('zonal.nc',dict(lat=3,nx=4),{'lat':(['lat'],north,[0,40,80]),'u':(['lat','nx'],{},[3*i for j in range(3) for i in range(4)]),'w':(['lat','nx'],{},[5*j for j in range(3) for i in range(4)])})
out=run('sdfopen zonal.nc','define h=hdivg(u,w)','define c=hcurl(w,u)','define a=grarea(u)','set x 2','set y 2','d h','d c','d a','set y 3','d gint(u*0+1,x=1,x=4)','d aave(w,g)')
got=[float(m) for m in re.findall(r'Result value = (\S+)',''.join(out))]; assert got==[8,-2,0.524005,4,2.95061],(got,out)
# a plot of grid points has the shape of the grid, whatever is said of maps; one that is long and narrow fills the area
netcdf('swath.nc',dict(line=100,pixel=5),{'v':(['line','pixel'],{},grid(1)*500)})
shape=lambda *commands: [float(n) for n in re.findall(r'^[XY] Limits = (\S+) to (\S+)',run(*commands,'d %s'%('v' if 'swath' in commands[0] else 'total'),'q gxinfo')[-1],re.M) for n in n]
for more in (),('set yflip on',),('set xflip on','set yflip on'),('set mproj nps',),('set mproj robinson',):
    assert shape('sdfopen plain.nc',*more)==[0.5,10.5,0.916667,7.58333],(more,shape('sdfopen plain.nc',*more))
for commands in ('sdfopen plain.nc','set mproj scaled'),('sdfopen swath.nc',),('sdfopen swath.nc','set yflip on'): assert shape(*commands)==[0.5,10.5,0.75,7.75],commands
# they get no place on the globe in a file, and stay what they are in one that sdfwrite makes
out=run('sdfopen plain.nc','set gxout kml','set kml out','d total','set x 2 4','define part=total','set sdfwrite part.nc','sdfwrite part')
assert 'has no longitudes and latitudes for a KML file' in out[3] and not list(root.glob('out*')),out
# that is for the grid that is written: not for two of them, and by its own file
out=run('sdfopen plain.nc','set gxout kml','set kml -ln two','d total;total','q gxinfo'); assert 'Error' not in out[3] and 'Last Graphic = Vector' in out[4],out
netcdf('degrees.nc',dict(lat=3,lon=4),{'lat':(['lat'],north,[1,2,3]),'lon':(['lon'],east,[1,2,3,4]),'total':(['lat','lon'],{},grid(3,4))})
for name,first,second,right in ('numbers','degrees.nc','plain.nc',False),('degrees','plain.nc','degrees.nc',True):
    out=run('sdfopen '+first,'sdfopen '+second,'set gxout kml','set kml -ln '+name,'d total.2(z=1)')
    assert ('has no longitudes and latitudes for a KML file' in out[4])!=right and (root/(name+'.kml')).exists()==right,(name,out)
said,size,got,_=opened('sdfopen part.nc',('d part','x 1','y 3'),('d part','lon 4','lat 1')); assert size==(3,3,1,1,1) and got==[32,14],(said,size,got)
assert 'there is no map' in run('sdfopen part.nc','draw map')[1]
netcdf('pixels.nc',dict(scan=3,pixel=4),{'scan':(['scan'],{'units':'1','axis':'Y'},[0,1,2]),'pixel':(['pixel'],{'units':'1','axis':'X'},[0,1,2,3]),'v':(['scan','pixel'],{},grid(3,4))})
said,size,got,_=opened('sdfopen pixels.nc',('d v','lon 3','lat 2'),('d aave(v,g)',)); assert size==(4,3,1,1,1) and got==[34,22.5] and 'no longitudes' in said,(said,size,got)
# the variable with the values of a dimension has another name
netcdf('named.nc',dict(nt=2,nz=2,nlat=3,nlon=4),{'time':(['nt'],{'units':'hours since 2020-05-01'},[0,6]),'lev':(['nz'],{'units':'hPa'},[1000,500]),
    'latitude':(['nlat'],{},[23,22,21]),'lon':(['nlon'],east,[179,180,-179,-178]),'v':(['nt','nz','nlat','nlon'],{},grid(2,2,3,4))})
said,size,got,about=opened('sdfopen named.nc',('d v','lon 181','lat 21','lev 500','time 06z01may2020'),('d lat',),('d v','x 1','y 3'))
assert size==(4,3,2,2,1) and got==[2233,21,2211] and 'X has the values of the variable lon, for dimension nlon.' in said and 'Number of Variables = 1\n' in about,(said,size,got,about)
# and the descriptor can name it, as well as the dimension
(root/'named.xdf').write_text('dset ^named.nc\nxdef lon\nydef latitude\nzdef lev\ntdef time\n')
(root/'sized.xdf').write_text('dset ^named.nc\nxdef lon 4 linear 179 1\nydef latitude 3 linear 21 1\nzdef lev\ntdef nt 2 linear 1may2020 6hr\noptions yrev\n')
for name in 'named','sized':
    said,size,got,_=opened('xdfopen %s.xdf'%name,('d v','lon 181','lat 21','lev 500','time 06z01may2020')); assert size==(4,3,2,2,1) and got==[2233],(name,said,size,got)
# heights and pressures are levels by their units, heights first, and no other profile is
for name,has,levels in ('pressures',('pbar','theta'),(1000,500)),('heights',('pbar','zmid','theta'),(10,90)),('profile',('theta','dz'),(1,2)):
    profiles={'pbar':(['nz'],{'units':'Pa'},[100000,50000]),'zmid':(['nz'],{'units':'m'},[10,90]),'theta':(['nz'],{'units':'K'},[300,310]),'dz':(['nz'],{'units':'m'},[20,80])}
    netcdf(name+'.nc',dict(nz=2,ny=3,nx=4),dict({n:profiles[n] for n in has},v=(['nz','ny','nx'],{},grid(2,3,4))))
    out=run('sdfopen %s.nc'%name,'set z 1 2','q dims','set z 2','set x 1','set y 1','d v')
    assert 'Lev = %d to %d '%levels in out[2] and 'Result value = 211' in out[-1],(name,out)
# what a series, a profile of temperatures, or a list of places has is no axis, though it goes one way only
netcdf('surface.nc',dict(nt=2,ny=2,nx=2),{'ps':(['nt'],{'units':'hPa'},[1000,1005]),'height':(['nt'],{},[10,20]),'v':(['nt','ny','nx'],{},grid(2,2,2))})
said,size,got,_=opened('sdfopen surface.nc',('d v','x 2','y 1','t 2')); assert size==(2,2,1,2,1) and got==[212] and 'T counts its steps' in said,(said,size,got)
netcdf('dated.nc',dict(nt=2,ny=2,nx=2),{'ps':(['nt'],{'units':'hPa'},[1000,1005]),'time':(['nt'],{'units':'hours since 2020-01-01'},[0,6]),'v':(['nt','ny','nx'],{},grid(2,2,2))})
said,size,got,_=opened('sdfopen dated.nc',('d v','x 2','y 1','time 06z01jan2020')); assert size==(2,2,1,2,1) and got==[212],(said,size,got)
netcdf('sounding.nc',dict(nz=3,ny=2,nx=2),{'t':(['nz'],{'units':'K'},[300,290,280]),'v':(['nz','ny','nx'],{},grid(3,2,2))})
said,size,got,_=opened('sdfopen sounding.nc',('d v','x 2','y 1','z 3')); assert size==(2,2,3,1,1) and got==[312],(said,size,got)
netcdf('towers.nc',dict(time=3,tower=2),{'lon':(['tower'],east,[121,122]),'lat':(['tower'],north,[24,25]),'altitude':(['tower'],{'units':'m'},[10,500]),'v':(['time','tower'],{},grid(3,2))})
said,size,got,_=opened('sdfopen towers.nc',('d v','x 2','t 3')); assert size==(2,1,1,3,1) and got==[32],(said,size,got)
# longitudes and latitudes with two dimensions are those of the axes if the grid is not turned
def lonlat(turn): return {'XLONG':(['ny','nx'],east,[120+i-turn*j for j in range(3) for i in range(4)]),'lat':(['ny','nx'],north,[21+2*j+turn*i for j in range(3) for i in range(4)])}
for name,turn in ('straight.nc',0.0),('curved.nc',0.1): netcdf(name,dict(ny=3,nx=4),dict(lonlat(turn),v=(['ny','nx'],{},grid(3,4))))
said,size,got,_=opened('sdfopen straight.nc',('d v','lon 122','lat 25')); assert size==(4,3,1,1,1) and got==[33],(said,size,got)
said,size,got,_=opened('sdfopen curved.nc',('d v','x 3','y 3'),('d lats',),('d xlong',)); assert size==(4,3,1,1,1) and got==[33,25.2,121.8] and 'curved or turned' in said,(said,size,got)
# places are no axes; months and members count; what opens as ever stays as it is
netcdf('stations.nc',dict(time=2,station=5),{'time':(['time'],{'units':'days since 2020-01-01'},[0,1]),'lon':(['station'],east,[120,121,122,123,124]),'lat':(['station'],north,[25,24,23,22,21]),'t':(['time','station'],{},grid(2,5))})
said,size,got,_=opened('sdfopen stations.nc',('d t.1','x 4','t 2'),('d lons',)); assert size==(5,1,1,2,1) and got==[24,123],(said,size,got)
netcdf('months.nc',dict(month=3,number=2,lat=3,lon=4),{'lat':(['lat'],north,[1,2,3]),'lon':(['lon'],east,[1,2,3,4]),'v':(['month','number','lat','lon'],{},grid(3,2,3,4))})
said,size,got,_=opened('sdfopen months.nc',('d v','x 4','y 1','t 3','e 2')); assert size==(4,3,1,3,2) and got==[3214] and '1-month intervals' in said,(said,size,got)
assert 'Time = 00Z01MAR2000' in run('sdfopen months.nc','set t 3','q dims')[2]
netcdf('series.nc',dict(time=2,lev=3,flag=8,bnds=2),{'time':(['time'],{'units':'days since 2020-01-01','bounds':'edges'},[0,1]),'lev':(['lev'],{'units':'hPa'},[3,2,1]),
    'edges':(['time','bnds'],{},[0]*4),'t':(['time','lev'],{},grid(2,3)),'f':(['time','lev','flag'],{},[0]*48)})
said,size,_,about=opened('sdfopen series.nc'); assert size==(1,1,3,2,1) and 'Number of Variables = 1\n' in about,(said,size,about)
netcdf('matrix.nc',dict(n=9),{'cov':(['n','n'],{},[1]*81)}); out=run('sdfopen matrix.nc','q file')
assert 'does not have any non-coordinate variables' in out[0] and '  cov(n=9,n=9)' in out[0] and 'No Files Open' in out[1],out
# members without a variable, in files that have some of the times each
for year in 2020,2021: netcdf('grow_%d.nc'%year,dict(ens=3,time=2,lat=2,lon=2),{'lat':(['lat'],north,[1,2]),'lon':(['lon'],east,[1,2]),'v':(['ens','time','lat','lon'],{},[10000*(year-2019)+n for n in grid(3,2,2,2)])})
for name,more in ('grow','edef ens\n'),('grow2',''): (root/(name+'.xdf')).write_text('dset ^grow_%y4.nc\noptions template\ntdef time 4 linear 01jan2020 6mo\n'+more)
for name in 'grow','grow2':
    said,size,got,_=opened('xdfopen %s.xdf'%name,('d v','x 2','y 1','t 4','e 3'),('d v','t 1','e 2'),('d v','t 3','e 1')); assert size==(2,2,1,4,3) and got==[23212,12112,21112],(name,said,size,got)
# a descriptor can name the dimensions, too
(root/'rows.xdf').write_text('dset ^plain.nc\nxdef ROW\nydef nx\n')
said,size,got,_=opened('xdfopen rows.xdf',('d voc','x 2','y 4','z 1')); assert size==(3,4,2,1,1) and got==[124],(said,size,got)
# variables in a group of a NetCDF-4 file, also with a template and in time workers
if re.search(r'^#define HAVENETCDF4 1$',Path(build,'src/config.h').read_text(),re.M):
    said,size,got,_=opened('sdfopen groups.nc',('d v','lon 121','lat 22')); assert size==(3,2,1,2,1) and got==[122] and 'those of group /PRODUCT' in said,(said,size,got)
    said,size,got,_=opened('sdfopen groups.nc/MORE',('d w','x 2','y 1')); assert size==(3,2,1,1,1) and got==[7],(said,size,got)
    assert 'there is no group /NONE' in run('sdfopen groups.nc/NONE')[0]
    # the values of the dimensions are outside of the group
    said,size,got,_=opened('sdfopen groups_shared.nc',('d v','lon 121','lat 22','t 2')); assert size==(3,2,1,2,1) and got==[222],(said,size,got)
    # a dimension of the group can have the name of one outside of it, which is another
    said,size,got,_=opened('sdfopen groups_same.nc/OWN',('d v','lon 121','lat 22','t 2')); assert size==(3,2,1,2,1) and got==[222],(said,size,got)
    said,size,got,_=opened('sdfopen groups_same.nc/BARE',('d v','x 3','y 2')); assert size==(3,2,1,1,1) and got==[23] and 'X counts grid points, 1 to 3' in said,(said,size,got)
    said,size,got,_=opened('sdfopen groups_same.nc/OUTER',('d v','lon 270','lat 60')); assert size==(4,3,1,1,1) and got==[34],(said,size,got)
    shutil.copy(str(root/'groups.nc'),str(root/'groups_01.nc')); shutil.copy(str(root/'groups.nc'),str(root/'groups_03.nc'))
    (root/'groups.xdf').write_text('dset ^groups_%d2.nc\noptions template\ntdef time 4 linear 01jan2020 1dy\n')
    said,size,got,_=opened('xdfopen groups.xdf',('d v','x 1','y 1','t 1'),('d v','t 3'),('q attr',)); assert got==[111,111],(said,size,got)

# Mistakes in a descriptor.  Each is told, nothing is opened, and the file is closed again
line=lambda *lines: 'dset ^times_in_seconds.nc\n'+'\n'.join(lines)+'\n'
mistakes=((line('options sequential'),'Invalid options keyword'),(line('dtype grib'),'Data file type invalid'),(line('fileheader 4'),'Unknown keyword'),
    (line('xdef'),'Missing or invalid dimension name'),(line('xdef lon x linear 0 1'),'Missing or invalid dimension size'),
    (line('xdef nosuch'),"Can't find variable nosuch for X coordinate"),(line('tdef nosuch 3 linear 1jan2000 1dy'),'Time dimension nosuch is not an SDF dimension'),
    (line('edef ens'),"Can't find variable ens for Ensemble coordinate"),(line('undef'),'Missing undef value'),
    (line('options template','tdef time'),'template requires a complete TDEF entry'),(line('vars 1','v=>v 0 99 v'),'Unexpected EOF|Missing ENDVARS'),
    (line('vars 1','nosuch=>v 0 99 v','endvars'),'does not have any non-coordinate variables'),('title nothing else\n','missing DSET record'))
for i,(text,_) in enumerate(mistakes): (root/('m%d.ctl'%i)).write_text(text)
(root/'open.sh').write_text('test ! -d /proc/$1/fd || ls -l /proc/$1/fd | grep "[.]nc$" || true\n')
out=run(*sum((('xdfopen m%d.ctl'%i,'q file') for i in range(len(mistakes))),()),'sdfopen times_in_seconds.nc','q file','close 1',
        '!sh open.sh $PPID')
for i,(text,said) in enumerate(mistakes):
    assert re.search(said,out[2*i]) and 'No Files Open' in out[2*i+1],(text,out[2*i],out[2*i+1])
assert 'File 1 : ' in out[-3],out[-3]
assert out[-1].strip()=='',out[-1]
PYTHON

printf -- '--> Self-describing files: times of all kinds, texts, ensembles in templates, mistakes - passed\n'
