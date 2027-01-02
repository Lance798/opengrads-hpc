/* Small equiangular C5 snapshot in gVVMex storage order. GPL-2.0-only. */
#include <hdf5.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define N 5
#define CELLS (6*N*N)
#define CHECK(call) do { if ((call)<0) exit(1); } while (0)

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
    double a=tan((i-2)*pi/(2*N)),b=tan((j-2)*pi/(2*N));
    double x[]={1,-1,-a,a,-b,b},y[]={a,-a,1,-1,a,a},t[]={b,b,b,b,1,-1};
    lon[k]=atan2(y[f],x[f])*180/pi;
    lat[k]=atan2(t[f],hypot(x[f],y[f]))*180/pi;
    v[k]=shift+k; v[k+CELLS]=shift+k+1000;
  }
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
