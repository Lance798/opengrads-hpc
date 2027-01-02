/* Cubed-sphere HDF5 snapshots, BP5 steps and CTL templates. GPL-2.0-only, see COPYING. */
#ifdef HAVE_CONFIG_H
#include "config.h"
#endif
#include "grads.h"
#if USEHDF5==1 || USEADIOS2==1
#include "gatime.h"
#include "gaomp.h"
#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <string.h>
#include <strings.h>

#define PI_CS 3.14159265358979323846

/* All lookups are zero-based into one [face,j,i] slab. A negative entry
   separates panels, so contours and finite differences cannot jump the gap. */
static void net_offsets(gaint *offset, gaint n, gaint nx, gaint ny) {
  /* Storage order +X -X +Y -Y +Z -Z. Rows increase from bottom to top. */
  static const int col[]={1,3,2,0,1,1}, row[]={1,1,1,1,2,0};
  gaint f,i,j,k=0;
  for (i=0;i<nx*ny;i++) offset[i]=-1;
  for (f=0;f<6;f++)
    for (j=0;j<n;j++)
      for (i=0;i<n;i++)
        offset[(row[f]*(n+1)+j)*nx+col[f]*(n+1)+i]=k++;
}

/* Scatter spherical caps onto the output grid. The closest source maximizes
   the dot product. Every source closer than a selected one must lie inside
   the same search radius, including across seams and the antimeridian.
   Reject uncovered targets instead of extrapolating over missing panels. */
static gaint map_offsets(struct gafile *file, gaint *offset, const double *lon, const double *lat) {
  const gaint nx=file->dnum[0],ny=file->dnum[1],n=file->ppisiz;
  const double rad=PI_CS/180, dx=file->grvals[0][0]*rad, dy=file->grvals[1][0]*rad;
  const double x0=remainder(liconv(file->grvals[0],1),360)*rad, y0=liconv(file->grvals[1],1)*rad;
  const double radius=2.5/n, limit=cos(radius);
  double *best=galloc((size_t)nx*ny*sizeof(double),"csdistance");
  gaint bands=1,failed=0;
  if (!best) return 1;
#if USEOPENMP==1
  if (ga_omp_parallelize(6*n*n)) {
    bands=ga_omp_get_threads();
    /* More bands also repeat the cheap latitude scan over all sources. */
    if (bands>16) bands=16;
    if (bands>ny) bands=ny;
  }
#endif
  /* Each thread owns consecutive target rows. Overlapping source caps
     visit each target in the original order, even for ties at a pole. */
#if USEOPENMP==1
#pragma omp parallel for schedule(static) reduction(|:failed) if(bands>1) num_threads(bands)
#endif
  for (gaint band=0;band<bands;band++) {
    const gaint begin=(long long)ny*band/bands, end=(long long)ny*(band+1)/bands;
    const double south=y0+(begin-1)*dy-radius, north=y0+end*dy+radius;
    gaint k,i,j,first,last,lo,hi,p,turn;
    double sl,cl,a,b,phi,span,d,center,angle;
    for (p=begin*nx;p<end*nx;p++) best[p]=-2;
    for (k=0;k<6*n*n;k++) {
      if (k%4096==0 && gahurry()) break;
      if (!isfinite(lon[k]) || !isfinite(lat[k]) || fabs(lon[k])>2*PI_CS+1e-6 ||
          fabs(lat[k])>PI_CS/2+1e-6) { failed=1; break; }
      if (lat[k]<south || lat[k]>north) continue;
      first=fmin(end,fmax(begin,ceil((lat[k]-y0-radius)/dy)));
      last=fmax(begin-1,fmin(end-1,floor((lat[k]-y0+radius)/dy)));
      if (first>last) continue;
      sl=sin(lat[k]); cl=cos(lat[k]);
      center=fmod(lon[k]-x0,2*PI_CS);
      if (center<0) center+=2*PI_CS;
      for (j=first;j<=last;j++) {
        phi=y0+j*dy;
        a=sl*sin(phi);
        b=fabs(cos(phi))<1e-14 ? 0 : cl*cos(phi);
        /* cos(distance) = a + b*cos(longitude difference). */
        if (a+b<limit) continue;
        span=(b<=0 || a-b>=limit) ? PI_CS : acos(fmin(1,(limit-a)/b));
        /* Clip all overlapping copies of the cap to the requested longitude
           interval. A regional XDEF may straddle any meridian. */
        for (turn=-1;turn<=1;turn++) {
          angle=center+turn*2*PI_CS;
          if (angle+span<0 || angle-span>(nx-1)*dx) continue;
          lo=fmax(0,ceil((angle-span)/dx));
          hi=fmin(nx-1,floor((angle+span)/dx));
          for (i=lo;i<=hi;i++) {
            p=j*nx+i;
            d=a+b*cos(i*dx-angle);
            if (d>best[p]) { best[p]=d; offset[p]=k; }
          }
        }
      }
    }
    for (p=begin*nx;p<end*nx;p++) if (best[p]<-1) { failed=1; break; }
  }
  gree(best,"csdistance");
  if (gaqsig()) return 1;
  if (failed) gaprnt(0,"Cubed sphere error: invalid coordinates or incomplete coverage.\n");
  return failed;
}

/* Helpers shared by the HDF5 and BP5 metadata readers. */
void gacube_axes(FILE *ctl, gaint n, gaint map, gaint nx, gaint ny) {
  fprintf(ctl,"pdef %d %d cubed_sphere %s\n",n,n,map ? "map" : "faces");
  fprintf(ctl,"xdef %d linear %d %.17g\nydef %d linear %d %.17g\n",
          nx,map ? 0 : 1,map ? 360.0/nx : 1.,ny,map ? -90 : 1,map ? 180.0/(ny-1) : 1.);
}

/* Model seconds since 2000-01-01. GrADS requires a uniform time axis. */
gaint gacube_time(char *line, size_t room, const double *times, size_t steps) {
  struct dt zero={2000,1,1,0,0,0},offset={0};
  char label[GA_TIME_LEN],increment[64]="1hr";
  if (!steps || steps>INT_MAX || !(times[0]>=0 && times[0]<9.e9)) return 1;
  long long ns=llround(times[0]*1.e9);
  offset.mn=ns/GA_MIN_NS;
  offset.ns=ns%GA_MIN_NS;
  timadd(&zero,&offset);
  gat2ch(&offset,5,label,sizeof(label));
  if (steps>1) {
    double delta=(times[steps-1]-times[0])/(steps-1);
    if (!(delta>=1.e-9 && delta<9.e9)) return 1;
    long long step=llround(delta*1.e9);
    for (size_t i=1;i<steps;i++) {
      double expected=times[0]+(double)i*step/1.e9;
      if (!(times[i]>times[i-1] && times[i]<9.e9 &&
            fabs(times[i]-expected)<=fmax(1.e-9,expected*1.e-14))) return 1;
    }
    long long seconds=step/1000000000LL;
    char tail[32];
    snprintf(tail,sizeof(tail),"%lld.%09lld",seconds%86400,step%1000000000LL);
    char *end=tail+strlen(tail);
    while (end[-1]=='0') *--end=0;
    if (end[-1]=='.') *--end=0;
    if (seconds>=86400) snprintf(increment,sizeof(increment),"%llddy%ssec",seconds/86400,tail);
    else snprintf(increment,sizeof(increment),"%ssec",tail);
  }
  snprintf(line,room,"tdef %zu linear %s %s",steps,label,increment);
  return 0;
}

gaint gacube_field(const char *name, const char *axes, gaint rank, gaint interfaces) {
  if (!strcmp(name,"lat") || !strcmp(name,"lon") || !strncmp(name,"restart_",8) ||
      !strncmp(name,"ab2_previous_",13)) return 0;
  if (rank==3) return !axes[0] || !strncmp(axes,"face ",5);
  return interfaces ? !strncmp(axes,"interface ",10) : !axes[0] || !strncmp(axes,"level ",6);
}

gaint gacube_angles(double *values, size_t cells, const char *units) {
  if (!strncasecmp(units,"deg",3)) {
    for (size_t i=0;i<cells;i++) values[i]*=PI_CS/180;
  } else if (units[0] && strncasecmp(units,"rad",3)) return 1;
  return 0;
}

#if USEHDF5==1
#include <sys/stat.h>
/* Only scalar strings. Handle both fixed ADIOS2 and variable HDF5 text. */
static void attribute(hid_t ds, const char *key, char *text, size_t size) {
  hid_t a=-1,t=-1,s=-1;
  char *str=NULL;
  text[0]=0;
  if (H5Aexists(ds,key)<=0 || (a=H5Aopen(ds,key,H5P_DEFAULT))<0) return;
  t=H5Aget_type(a); s=H5Aget_space(a);
  if (s>=0 && H5Sget_simple_extent_npoints(s)==1 && t>=0 && H5Tget_class(t)==H5T_STRING) {
    if (H5Tis_variable_str(t)>0) {
      if (H5Aread(a,t,&str)>=0 && str) {
        snprintf(text,size,"%s",str);
        H5free_memory(str);
      }
    } else if (H5Tget_size(t)<size && H5Aread(a,t,text)>=0) text[H5Tget_size(t)]=0;
  }
  if (s>=0) H5Sclose(s);
  if (t>=0) H5Tclose(t);
  H5Aclose(a);
}

/* Inspect rank before asking HDF5 to write the extents. */
static gaint shape(hid_t ds, hsize_t *dims) {
  hid_t space=H5Dget_space(ds);
  int rank=-1;
  if (space>=0) {
    rank=H5Sget_simple_extent_ndims(space);
    if (rank<1 || rank>4 || H5Sget_simple_extent_dims(space,dims,NULL)<0) rank=-1;
    H5Sclose(space);
  }
  return rank;
}

static gaint coordinate(hid_t group, const char *name, gaint *n, double **values) {
  hid_t ds;
  hsize_t dims[4];
  char units[64];
  gaint cells,rc=1;
  if (H5Lexists(group,name,H5P_DEFAULT)<=0) return 1;
  ds=H5Dopen2(group,name,H5P_DEFAULT);
  if (ds<0) return 1;
  if (shape(ds,dims)!=3 || dims[0]!=6 || !dims[1] || dims[1]!=dims[2] ||
      dims[1]>sqrt(INT_MAX/6.0) || (*n && dims[1]!=(hsize_t)*n)) goto done;
  cells=6*dims[1]*dims[1];
  *n=dims[1];
  if ((double)cells*sizeof(double)>ga_available_memory()/2) goto done;
  *values=galloc((size_t)cells*sizeof(double),"cscoord");
  if (!*values || H5Dread(ds,H5T_NATIVE_DOUBLE,H5S_ALL,H5S_ALL,H5P_DEFAULT,*values)<0) goto done;
  attribute(ds,"units",units,sizeof(units));
  rc=gacube_angles(*values,cells,units);
done:
  H5Dclose(ds);
  return rc;
}

/* Probe only local, regular files. Ordinary NetCDF grids (including a
   time-dependent lon/lat pair with six records) stay with the SDF reader. */
gaint gacube_probe(const char *path) {
  struct stat st;
  hid_t file=-1,group=-1,ds=-1;
  hsize_t dims[4],n=0;
  gaint match=0;
  if (stat(path,&st) || !S_ISREG(st.st_mode)) return 0;
  H5E_BEGIN_TRY {
    if (H5Fis_hdf5(path)>0) file=H5Fopen(path,H5F_ACC_RDONLY,H5P_DEFAULT);
    if (file>=0) {
      int step=H5Lexists(file,"Step0",H5P_DEFAULT)>0;
      group=H5Gopen2(file,step ? "Step0" : "/",H5P_DEFAULT);
      if (group>=0) {
        int face=step || H5Lexists(group,"face",H5P_DEFAULT)>0 ||
                 H5Lexists(group,"model_time_s",H5P_DEFAULT)>0;
        for (int i=0;i<2;i++) {
          char axes[128];
          ds=H5Dopen2(group,i ? "lat" : "lon",H5P_DEFAULT);
          if (ds<0) break;
          int rank=shape(ds,dims);
          attribute(ds,"dimensions",axes,sizeof(axes));
          H5Dclose(ds);
          if (rank!=3 || dims[0]!=6 || !dims[1] || dims[1]!=dims[2] ||
              (i && dims[1]!=n) || (axes[0] && strncmp(axes,"face ",5))) break;
          if (axes[0]) face=1;
          n=dims[1];
          if (i) match=face || H5Aexists(file,"_NCProperties")==0;
        }
        H5Gclose(group);
      }
      H5Fclose(file);
    }
  } H5E_END_TRY;
  return match;
}

static gaint h5_coordinates(struct gafile *file, double **lon, double **lat) {
  gaint n=file->ppisiz;
  hid_t group=H5Gopen2(file->h5id,H5Lexists(file->h5id,"Step0",H5P_DEFAULT)>0 ? "Step0" : "/",H5P_DEFAULT);
  if (group<0) return 1;
  gaint rc=coordinate(group,"lon",&n,lon) || coordinate(group,"lat",&n,lat);
  H5Gclose(group);
  return rc;
}
#endif

/* Each view keeps a lookup for the fixed mesh, independent of the time step. */
static gaint cube_lookup(struct gafile *file, double *lon, double *lat) {
  gaint nx=file->dnum[0],ny=file->dnum[1],n=file->ppisiz,rc=1;
  gaint *offset;
  int owned=!lon;
  if (file->ppi[0]) return 0;
  if ((double)nx*ny*(sizeof(gaint)+sizeof(double))>ga_available_memory() ||
      (double)n*n*6*sizeof(double)>ga_available_memory()/2) {
    gaprnt(0,"Cubed sphere error: grid too large.\n");
    return 1;
  }
  offset=galloc((size_t)nx*ny*sizeof(gaint),"csoffsets");
  if (!offset) return 1;
  if (!file->ppvals[0]) {
    net_offsets(offset,n,nx,ny);
    rc=0;
  } else {
    if (owned) {
#if USEADIOS2==1
      if (file->adios2flg) rc=gaadios_cube_coords(file,&lon,&lat);
#endif
#if USEHDF5==1
      if (file->ncflg==3) rc=h5_coordinates(file,&lon,&lat);
#endif
      if (rc) {
        gaprntf(0,"Cubed sphere error: expected lon and lat with shape [6,%d,%d].\n",n,n);
        goto done;
      }
    }
    rc=map_offsets(file,offset,lon,lat);
  }
done:
  if (owned) {
    if (lon) gree(lon,"cscoord");
    if (lat) gree(lat,"cscoord");
  }
  if (rc) gree(offset,"csoffsets");
  else file->ppi[0]=offset;
  return rc;
}

#if USEHDF5==1
struct field {
  char name[257],units[64];
  gaint levels;
};

/* Keep interface heights separate from cell centers. Never interpret an
   edge integral, vertex field or restart buffer as a cell scalar. */
static gaint fields(hid_t group, gaint n, gaint interfaces, struct field **list, gaint *nz) {
  H5G_info_t info;
  hsize_t i,dims[4];
  hid_t ds,t;
  H5T_class_t type;
  char axes[128];
  gaint rank,count=0,matched;
  ssize_t len;
  struct field *v;
  if (H5Gget_info(group,&info)<0 || !info.nlinks || info.nlinks>INT_MAX/sizeof(*v)) return 0;
  *list=galloc(info.nlinks*sizeof(*v),"csfields");
  if (!*list) return 0;
  for (i=0;i<info.nlinks;i++) {
    v=*list+count;
    len=H5Lget_name_by_idx(group,".",H5_INDEX_NAME,H5_ITER_INC,i,v->name,sizeof(v->name),H5P_DEFAULT);
    if (len<=0 || (size_t)len>=sizeof(v->name) || !isalpha((unsigned char)v->name[0]) ||
        strspn(v->name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789")!=(size_t)len) continue;
    H5E_BEGIN_TRY { ds=H5Dopen2(group,v->name,H5P_DEFAULT); } H5E_END_TRY;
    if (ds<0) continue;
    rank=shape(ds,dims);
    if ((rank==3 || rank==4) && dims[rank-3]==6 && dims[rank-2]==(hsize_t)n && dims[rank-1]==(hsize_t)n &&
        (rank==3 || (dims[0]>0 && dims[0]<=INT_MAX/sizeof(double)))) {
      attribute(ds,"dimensions",axes,sizeof(axes));
      t=H5Dget_type(ds);
      type=t<0 ? H5T_NO_CLASS : H5Tget_class(t);
      if (t>=0) H5Tclose(t);
      matched=gacube_field(v->name,axes,rank,interfaces);
      if (matched && (type==H5T_FLOAT || type==H5T_INTEGER)) {
        v->levels=rank==3 ? 0 : dims[0];
        if (v->levels>*nz) *nz=v->levels;
        attribute(ds,"units",v->units,sizeof(v->units));
        v->units[strcspn(v->units,"\r\n")]=0;
        count++;
      }
    }
    H5Dclose(ds);
  }
  return count;
}

static gaint vertical(FILE *ctl, hid_t group, const char *axis, gaint nz) {
  hid_t ds;
  hsize_t dims[4];
  double *levels;
  gaint i,rc=1;
  if (!nz || H5Lexists(group,axis,H5P_DEFAULT)<=0) {
    fprintf(ctl,"zdef %d linear 1 1\n",nz ? nz : 1);
    return 0;
  }
  ds=H5Dopen2(group,axis,H5P_DEFAULT);
  if (ds<0) return 1;
  levels=galloc((size_t)nz*sizeof(double),"cslevels");
  if (levels && shape(ds,dims)==1 && dims[0]==(hsize_t)nz &&
      H5Dread(ds,H5T_NATIVE_DOUBLE,H5S_ALL,H5S_ALL,H5P_DEFAULT,levels)>=0) {
    fprintf(ctl,"zdef %d levels",nz);
    for (i=0;i<nz;i++) {
      if (!isfinite(levels[i]) || (i && levels[i]<=levels[i-1])) break;
      fprintf(ctl," %.17g",levels[i]);
    }
    fprintf(ctl,"\n");
    if (i==nz) rc=0;
  }
  if (levels) gree(levels,"cslevels");
  H5Dclose(ds);
  return rc;
}

/* gVVMex stores elapsed seconds, including the time before a restart.
   A standalone snapshot has the same model clock as its series descriptor. */
static gaint snapshot_time(FILE *ctl, hid_t group) {
  char line[128];
  double seconds=0;
  if (H5Lexists(group,"model_time_s",H5P_DEFAULT)>0) {
    hid_t ds=H5Dopen2(group,"model_time_s",H5P_DEFAULT);
    if (ds<0) return 1;
    hid_t space=H5Dget_space(ds);
    int valid=space>=0 && H5Sget_simple_extent_npoints(space)==1 &&
              H5Dread(ds,H5T_NATIVE_DOUBLE,H5S_ALL,H5S_ALL,H5P_DEFAULT,&seconds)>=0;
    if (space>=0) H5Sclose(space);
    H5Dclose(ds);
    if (!valid || !(seconds>=0 && seconds<9.e9)) return 1;
  }
  if (gacube_time(line,sizeof(line),&seconds,1)) return 1;
  fprintf(ctl,"%s\n",line);
  return 0;
}

gaint gacube_open(char *path, struct gacmn *pcm, gaint map, gaint nx, gaint ny, gaint interfaces) {
  struct gafile *file=getpfi();
  struct field *list=NULL;
  FILE *ctl=NULL;
  hid_t group=-1;
  double *lon=NULL,*lat=NULL;
  const char *prefix,*alias,*axis=interfaces ? "interface" : "level";
  gaint i,n=0,nz=0,count,rc=1;
  if (!file) return 1;
  if (strlen(path)>=sizeof(file->name)) {
    gaprnt(0,"CSOPEN error: path too long.\n");
    goto done;
  }
  strcpy(file->name,path);
  strcpy(file->dnam,path);
  if (gaoph5(file,0,1)) goto done;
  prefix=H5Lexists(file->h5id,"Step0",H5P_DEFAULT)>0 ? "Step0/" : "";
  group=H5Gopen2(file->h5id,*prefix ? "Step0" : "/",H5P_DEFAULT);
  if (group<0 || coordinate(group,"lon",&n,&lon) || coordinate(group,"lat",&n,&lat)) {
    gaprnt(0,"CSOPEN error: expected lon and lat with shape [6,N,N] in Step0 or the root group.\n");
    goto done;
  }
  if (*prefix && H5Lexists(file->h5id,"Step1",H5P_DEFAULT)>0) {
    gaprnt(0,"Cubed sphere error: expected a single HDF5 snapshot, found multiple steps.\n");
    goto done;
  }
  if (!nx) { nx=map ? 4*n : 4*n+3; ny=map ? 2*n+1 : 3*n+2; }
  if (nx>INT_MAX/ny || (double)nx*ny*(sizeof(gaint)+sizeof(double))>ga_available_memory()) {
    gaprnt(0,"CSOPEN error: output grid too large.\n");
    goto done;
  }
  count=fields(group,n,interfaces,&list,&nz);
  if (!count || (interfaces && !nz)) {
    gaprnt(0,"CSOPEN error: no matching cell fields.\n");
    goto done;
  }
  /* The regular descriptor reader initializes dimensions, calendar, variable
     names and ensemble metadata. Only metadata passes through this stream. */
  ctl=tmpfile();
  if (!ctl) {
    gaprnt(0,"CSOPEN error: could not create temporary descriptor.\n");
    goto done;
  }
  fprintf(ctl,"dset cube.h5\ndtype hdf5_grid\ntitle C%d cubed sphere (%s, %s)\nundef -9.99e8\n",
          n,map ? "map" : "faces",axis);
  gacube_axes(ctl,n,map,nx,ny);
  if (vertical(ctl,group,axis,nz)) {
    gaprntf(0,"CSOPEN error: invalid %s axis.\n",axis);
    goto done;
  }
  if (snapshot_time(ctl,group)) {
    gaprnt(0,"CSOPEN error: invalid model_time_s, expected elapsed seconds.\n");
    goto done;
  }
  fprintf(ctl,"vars %d\n",count);
  for (i=0;i<count;i++) {
    alias=!strcmp(list[i].name,"W") ? "w_integral" : list[i].name;
    fprintf(ctl,"%s%s=>%s %d %sf,y,x %s [%s]\n",prefix,list[i].name,alias,list[i].levels,
            list[i].levels ? "z," : "",list[i].name,list[i].units);
  }
  fprintf(ctl,"endvars\n");
  if (ferror(ctl) || fseek(ctl,0,SEEK_SET)) {
    gaprnt(0,"CSOPEN error: failed to write metadata.\n");
    goto done;
  }
  i=gaddes_stream(path,file,1,ctl);
  ctl=NULL;
  if (i) goto done;
  strcpy(file->name,path);
  if (cube_lookup(file,lon,lat)) goto done;
  file->fseq=++pcm->fseq;
  gaaddfile(file,pcm);
  gaprntf(2,"%s\nData file %s is open as file %d\n",file->title,path,pcm->fnum);
  if (pcm->fnum==1) gafirstdims(file,pcm,1);
  rc=0;
done:
  if (ctl) fclose(ctl);
  if (group>=0) H5Gclose(group);
  if (lon) gree(lon,"cscoord");
  if (lat) gree(lat,"cscoord");
  if (list) gree(list,"csfields");
  if (rc) {
    if (file->h5id>=0) H5Fclose(file->h5id);
    frepfi(file,0);
  }
  return rc;
}

/* No open dataset or dataspace survives a template file switch. */

static gaint optional_number(hid_t ds, const char *name, char *key, double *value) {
  if (!key || !strcmp(key,"NULL") || !strcmp(key,"null") || H5Aexists(ds,key)<=0) return 0;
  return h5attr(ds,name,key,value);
}

static gaint h5_plane(struct gagrid *grid, gaint z, struct cube_plane *plane) {
  struct gafile *file=grid->pfile;
  struct gavar *var=grid->pvar;
  const char *name=ganameinfile(var);
  gaint n=file->ppisiz,rank,rc=1;
  hsize_t dims[4],start[4]={0},count[4]={1,6,n,n};
  hid_t ds=-1,space=-1,mem=-1;
  H5E_BEGIN_TRY { ds=H5Dopen2(file->h5id,name,H5P_DEFAULT); } H5E_END_TRY;
  if (ds<0) goto done;
  rank=shape(ds,dims);
  if (rank!=(var->levels ? 4 : 3) || dims[rank-3]!=6 ||
      dims[rank-2]!=(hsize_t)n || dims[rank-1]!=(hsize_t)n ||
      (var->levels && dims[0]<(hsize_t)var->levels)) {
    gaprntf(0,"Cubed sphere error: %s must end in [6,%d,%d] with %d declared levels.\n",
            name,n,n,var->levels);
    goto done;
  }
  space=H5Dget_space(ds);
  mem=H5Screate_simple(3,count+1,NULL);
  if (space<0 || mem<0) goto done;
  if (optional_number(ds,name,file->undefattr ? file->undefattr : "_FillValue",&plane->fill) ||
      optional_number(ds,name,file->undefattr2 ? file->undefattr2 : "missing_value",&plane->missing) ||
      optional_number(ds,name,file->scattr ? file->scattr : "scale_factor",&plane->scale) ||
      optional_number(ds,name,file->ofattr ? file->ofattr : "add_offset",&plane->add)) goto done;
  start[0]=file->zrflg ? var->levels-z : z-1;
  if (var->levels && H5Sselect_hyperslab(space,H5S_SELECT_SET,start,NULL,count,NULL)<0) goto done;
  if (H5Dread(ds,H5T_NATIVE_DOUBLE,mem,space,H5P_DEFAULT,plane->values)<0) goto done;
  rc=0;
done:
  if (mem>=0) H5Sclose(mem);
  if (space>=0) H5Sclose(space);
  if (ds>=0) H5Dclose(ds);
  if (rc && !gaqsig()) gaprntf(0,"Cubed sphere I/O error reading %s in %s\n",name,
                               file->tmplat ? file->tempname : file->name);
  return rc;
}

#endif

static gaint read_plane(struct gagrid *grid, gaint z, gaint t, struct cube_plane *plane) {
  if (gaqsig() || cube_lookup(grid->pfile,NULL,NULL)) return 1;
  plane->fill=plane->missing=NAN;
  plane->scale=1;
  plane->add=0;
#if USEADIOS2==1
  if (grid->pfile->adios2flg) return gaadios_cube_plane(grid,z,t,plane);
#endif
#if USEHDF5==1
  return h5_plane(grid,z,plane);
#else
  return 1;
#endif
}

/* Convert one native value after the output-to-face lookup. */
static inline void sample(struct gagrid *grid, const struct cube_plane *plane,
                          gaint n, gaint k, gaint p) {
  const struct gafile *file=grid->pfile;
  if (k<0) return;
  if (file->yrflg) k+=(n-1-2*(k/n%n))*n;
  double v=plane->values[k];
  if (!isfinite(v) || v==plane->missing || v==plane->fill || (v>=file->ulow && v<=file->uhi)) return;
  v=v*plane->scale+plane->add;
  if (!isfinite(v)) return;
  grid->grid[p]=v;
  grid->umask[p]=1;
}

/* X/Y displays read exactly one slab. All library calls finish before
   workers gather independent rows, including the repeated seam column. */
static void horizontal(struct gagrid *grid, const struct cube_plane *plane) {
  const struct gafile *file=grid->pfile;
  const gaint nx=file->dnum[0],ny=file->dnum[1],n=file->ppisiz;
  gaint start=grid->dimmin[0];
  if (file->wrap) {
    start%=nx;
    if (start<=0) start+=nx;
  }
#if USEOPENMP==1
#pragma omp parallel for schedule(static) if(ga_omp_parallelize(grid->isiz*grid->jsiz))
#endif
  for (gaint j=0;j<grid->jsiz;j++) {
    gaint x=start,y=grid->dimmin[1]+j,p=j*grid->isiz;
    const gaint *row=y>=1 && y<=ny ? file->ppi[0]+(y-1)*nx : NULL;
    for (gaint i=0;i<grid->isiz;i++,p++) {
      grid->umask[p]=0;
      grid->grid[p]=file->undef;
      if (row && x>=1 && x<=nx) sample(grid,plane,n,row[x-1],p);
      if (file->wrap && x==nx) x=1;
      else if (i+1<grid->isiz) x++;
    }
  }
}

gaint gacube_read(struct gagrid *grid) {
  struct gafile *file=grid->pfile;
  struct gavar *var=grid->pvar;
  struct cube_plane plane;
  gaint nx=file->dnum[0],ny=file->dnum[1],n=file->ppisiz;
  gaint i,j,p,x,y,k,z,t,e,tt,ee,opened,rc=1,coord[5];
  gaint last_t=0,last_e=0,last_z=0,missing=0;
  grid->undef=file->undef;
  plane.values=galloc((size_t)n*n*6*sizeof(double),"csslab");
  if (!plane.values) return 1;
  memcpy(coord,grid->dimmin,sizeof(coord));
  for (j=0,p=0;j<grid->jsiz;j++) {
    if (grid->jdim>=0) coord[grid->jdim]=grid->dimmin[grid->jdim]+j;
    for (i=0;i<grid->isiz;i++,p++) {
      if (grid->idim>=0) coord[grid->idim]=grid->dimmin[grid->idim]+i;
      grid->umask[p]=0;
      grid->grid[p]=file->undef;
      e=coord[4]; t=coord[3]; z=var->levels ? coord[2] : 1;
      if (coord[1]<1 || coord[1]>ny || e<1 || e>file->dnum[4] ||
          (var->levels && (z<1 || z>var->levels))) continue;
      if (grid->toff) t+=file->ens1[e-1].gt;
      if (t<1 || t>file->dnum[3]) continue;
      x=coord[0];
      if (file->wrap) { x%=nx; if (x<=0) x+=nx; }
      if (x<1 || x>nx) continue;

      if (t!=last_t || e!=last_e) {
        if (gaqsig()) goto done;
        if (file->tmplat) {
          tt=gaopfn(t,e,&ee,&opened,file);
          if (tt==-99999) goto done;
          missing=(tt==-88888);
          if (!missing && (tt!=1 || ee!=1)) {
            gaprnt(0,"Cubed sphere error: use a distinct snapshot file for each time and member.\n");
            goto done;
          }
        }
        last_t=t; last_e=e; last_z=0;
      }
      if (missing) continue;
      if (last_z!=z) {
        if (read_plane(grid,z,t,&plane)) goto done;
        if (grid->idim==0 && grid->jdim==1) {
          horizontal(grid,&plane);
          rc=gaqsig();
          goto done;
        }
        last_z=z;
      }
      y=coord[1]-1;
      k=file->ppi[0][y*nx+x-1];
      sample(grid,&plane,n,k,p);
    }
  }
  rc=0;
done:
  gree(plane.values,"csslab");
  return rc;
}
#endif
