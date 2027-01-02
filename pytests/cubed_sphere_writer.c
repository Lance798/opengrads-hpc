/* Small equiangular C5 snapshot in gVVMex storage order. GPL-2.0-only. */
#include <hdf5.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef N
#define N 5
#endif
#define CELLS (6*N*N)
#define CHECK(call) do { if ((call)<0) exit(1); } while (0)

#ifdef CUBE_BP5
#include <adios2_c.h>

static adios2_variable *array(adios2_io *io,const char *name,adios2_type type,
                              size_t rank,size_t *shape) {
  size_t start[4]={0};
  adios2_variable *v=adios2_define_variable(io,name,type,rank,shape,rank ? start : NULL,
                                            shape,adios2_constant_dims_true);
  if (!v) exit(1);
  return v;
}

static void bp5(double *lon,double *lat,double *levels,double *heights) {
  size_t dims[]={2,6,N,N},one[]={1,6,N,N};
  float values[2*CELLS];
  double fill=-999,scale=2,offset=5;
  adios2_adios *adios=adios2_init_serial();
  adios2_io *io=adios2_declare_io(adios,"cube");
  if (!io || adios2_set_engine(io,"BP5")) exit(1);
  adios2_variable *x=array(io,"lon",adios2_type_double,3,dims+1);
  adios2_variable *y=array(io,"lat",adios2_type_double,3,dims+1);
  adios2_variable *z=array(io,"level",adios2_type_double,1,dims);
  adios2_variable *iz=array(io,"interface",adios2_type_double,1,one);
  adios2_variable *clock=array(io,"model_time_s",adios2_type_double,0,NULL);
  adios2_variable *theta=array(io,"Theta",adios2_type_float,4,dims);
  adios2_variable *w=array(io,"w",adios2_type_float,4,one);
  adios2_variable *integral=array(io,"W",adios2_type_float,4,one);
  adios2_variable *packed=array(io,"packed",adios2_type_float,3,dims+1);
  adios2_variable *restart=array(io,"restart_theta",adios2_type_float,4,dims);
  if (!adios2_define_attribute(io,"lon/units",adios2_type_string,"degrees_east") ||
      !adios2_define_attribute(io,"lat/units",adios2_type_string,"degrees_north") ||
      !adios2_define_attribute(io,"w/dimensions",adios2_type_string,"interface face j i") ||
      !adios2_define_attribute(io,"W/dimensions",adios2_type_string,"interface face j i") ||
      !adios2_define_attribute(io,"packed/_FillValue",adios2_type_double,&fill) ||
      !adios2_define_attribute(io,"packed/scale_factor",adios2_type_double,&scale) ||
      !adios2_define_attribute(io,"packed/add_offset",adios2_type_double,&offset)) exit(1);
  adios2_engine *engine=adios2_open(io,"cube.bp",adios2_mode_write);
  if (!engine) exit(1);
  for (int t=0;t<3;t++) {
    double seconds=86400.025+t*0.025;
    adios2_step_status status;
    if (adios2_begin_step(engine,adios2_step_mode_append,-1,&status) ||
        status!=adios2_step_status_ok) exit(1);
    if (!t && (adios2_put(engine,x,lon,adios2_mode_sync) ||
               adios2_put(engine,y,lat,adios2_mode_sync) ||
               adios2_put(engine,z,levels,adios2_mode_sync) ||
               adios2_put(engine,iz,heights,adios2_mode_sync))) exit(1);
    for (int i=0;i<CELLS;i++) {
      values[i]=i+200*t;
      values[i+CELLS]=i+200*t+1000;
    }
    if (adios2_put(engine,clock,&seconds,adios2_mode_sync) ||
        adios2_put(engine,theta,values,adios2_mode_sync) ||
        adios2_put(engine,restart,values,adios2_mode_sync) ||
        adios2_put(engine,w,values,adios2_mode_sync) ||
        adios2_put(engine,integral,values+CELLS,adios2_mode_sync)) exit(1);
    values[0]=NAN;
    values[1]=fill;
    if ((!t && adios2_put(engine,packed,values,adios2_mode_sync)) || adios2_end_step(engine)) exit(1);
  }
  if (adios2_close(engine) || adios2_finalize(adios)) exit(1);
}
#endif

static hid_t write_data(hid_t group,const char *name,int rank,hsize_t *dims,double *data) {
  hid_t s=H5Screate_simple(rank,dims,NULL);
  hid_t ds=H5Dcreate2(group,name,H5T_NATIVE_DOUBLE,s,H5P_DEFAULT,H5P_DEFAULT,H5P_DEFAULT);
  CHECK(H5Dwrite(ds,H5T_NATIVE_DOUBLE,H5S_ALL,H5S_ALL,H5P_DEFAULT,data));
  CHECK(H5Sclose(s));
  return ds;
}

static void text(hid_t ds,const char *key,const char *value) {
  hid_t s=H5Screate(H5S_SCALAR),t=H5Tcopy(H5T_C_S1),a;
  CHECK(H5Tset_size(t,strlen(value)));
  a=H5Acreate2(ds,key,t,s,H5P_DEFAULT,H5P_DEFAULT);
  CHECK(H5Awrite(a,t,value));
  CHECK(H5Aclose(a)); CHECK(H5Tclose(t)); CHECK(H5Sclose(s));
}

static void number(hid_t ds,const char *key,double value) {
  hid_t s=H5Screate(H5S_SCALAR);
  hid_t a=H5Acreate2(ds,key,H5T_NATIVE_DOUBLE,s,H5P_DEFAULT,H5P_DEFAULT);
  CHECK(H5Awrite(a,H5T_NATIVE_DOUBLE,&value));
  CHECK(H5Aclose(a)); CHECK(H5Sclose(s));
}

int main(int argc,char **argv) {
  int shift=argc>2 ? atoi(argv[2]) : 0;
  double lon[CELLS],lat[CELLS],v[2*CELLS],z[]={100,350},w[]={200},pi=acos(-1);
  hsize_t dims[]={2,6,N,N},one[]={1,6,N,N};
  int f,j,i,k=0;
  hid_t file=H5Fcreate(argc>1 ? argv[1] : "Cube.h5",H5F_ACC_TRUNC,H5P_DEFAULT,H5P_DEFAULT);
  hid_t group=H5Gcreate2(file,"Step0",H5P_DEFAULT,H5P_DEFAULT,H5P_DEFAULT),ds;
  for (f=0;f<6;f++) for (j=0;j<N;j++) for (i=0;i<N;i++,k++) {
    double a=tan((i-(N-1)*0.5)*pi/(2*N)),b=tan((j-(N-1)*0.5)*pi/(2*N));
    double x[]={1,-1,-a,a,-b,b},y[]={a,-a,1,-1,a,a},t[]={b,b,b,b,1,-1};
    lon[k]=atan2(y[f],x[f])*180/pi;
    lat[k]=atan2(t[f],hypot(x[f],y[f]))*180/pi;
    v[k]=shift+k; v[k+CELLS]=shift+k+1000;
  }
#ifdef CUBE_BP5
  if (argc==1) bp5(lon,lat,z,w);
#endif
  double seconds=86400.025;
  CHECK(H5Dclose(write_data(group,"model_time_s",0,NULL,&seconds)));
  ds=write_data(group,"lon",3,dims+1,lon); text(ds,"units","degrees_east"); CHECK(H5Dclose(ds));
  ds=write_data(group,"lat",3,dims+1,lat); text(ds,"units","degrees_north"); CHECK(H5Dclose(ds));
  CHECK(H5Dclose(write_data(group,"level",1,dims,z)));
  CHECK(H5Dclose(write_data(group,"interface",1,one,w)));
  CHECK(H5Dclose(write_data(group,"Theta",4,dims,v)));
  ds=write_data(group,"w",4,one,v); text(ds,"dimensions","interface face j i"); CHECK(H5Dclose(ds));
  ds=write_data(group,"W",4,one,v+CELLS); text(ds,"dimensions","interface face j i"); CHECK(H5Dclose(ds));
  v[0]=NAN; v[1]=-999;
  ds=write_data(group,"packed",3,dims+1,v);
  number(ds,"_FillValue",-999); number(ds,"scale_factor",2); number(ds,"add_offset",5);
  CHECK(H5Dclose(ds)); CHECK(H5Gclose(group)); CHECK(H5Fclose(file));
  if (argc>1) return 0;
  file=H5Fcreate("bad.h5",H5F_ACC_TRUNC,H5P_DEFAULT,H5P_DEFAULT);
  dims[1]=5;
  CHECK(H5Dclose(write_data(file,"lon",3,dims+1,lon)));
  CHECK(H5Fclose(file));
  return 0;
}
