/* Copyright (C) 1988-2018 by George Mason University. See file COPYRIGHT for more information. */
/* Modified in 2026 to bound the parsing of attributes, to open files without all
   axes or with other names for them, and to do it in small steps; see COPYING. */

/*
   Opens files that describe themselves: NetCDF, and HDF4 with scientific data
   sets.  sdfopen has nothing but the file.  With xdfopen a descriptor tells some
   of it, which gadxdf in gaddes.c reads, and the file the rest.
   Authored by Don Hooper and modified by Jennifer M. Adams
*/

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#if (USENETCDF==1 || USEHDF==1)

#define XINDEX 0
#define YINDEX 1
#define ZINDEX 2
#define TINDEX 3
#define EINDEX 4
#define DFLTORIGIN " since 1-1-1 00:00:0.0"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <limits.h>
#include <sys/stat.h>
#include "grads.h"
#if USENETCDF==1
#include "netcdf.h"
#endif
#include "udunits.h"
#if USEHDF==1
#include "mfhdf.h"
#endif

extern struct gamfcmn mfcmn;

char *gxgnam(char *);      /* This is also in gx.h */
static char pout[1256];    /* Build error msgs here */

/* GrADS's earth radius in metres. Cartesian X and Y are mapped to degrees on
   it, centred on 0, the way a descriptor for a Cartesian model writes them and
   the way bpopen maps them, so the grid and the area weights are the same
   whichever way the data is opened. */
#define SDF_EARTH_RADIUS 6.37e6

/* What is found out about a file on the way */

struct sdf {
  struct gafile *pfi;
  const struct xdf *xdf;           /* what the descriptor of xdfopen tells */
  struct gavar *coord[5];          /* the variables with the values of X, Y, Z, T, and E, or NULL */
  gaint dimid[5];                  /* the dimensions of these axes, also of those without values, or -1 */
  gadouble *vals[2];               /* the values of X and Y where they are not just what the variable has */
  gadouble *size;                  /* how many numbers each variable has that can be plotted, or 0 */
  gadouble tohpa;                  /* what makes hPa of the levels, or 0 if they are no pressure */
};


/* ---- the file ---- */

static void closesdf (struct gafile *pfi) {
  if (pfi->ncflg==1) gaclosenc(pfi);
  if (pfi->ncflg==2) gaclosehdf(pfi);
}

/* Open the file, or that of the first time of a template, or the next one that
   there is.  Returns 1, after a message, if it can not be opened. */

static gaint openfirst (struct gafile *pfi) {
gaint t,e,opened,tries=0;
  if (!pfi->tmplat) return (pfi->ncflg==2 ? gaophdf(pfi,0,1) : gaopnc(pfi,0,1));
  for (t=1; t<=pfi->dnum[TINDEX] && tries<1000; t++) {
    if (pfi->fnums[t-1]!=t) continue;        /* the same file as for the time before */
    if (gaopfn(t,1,&e,&opened,pfi)>0) {
      if (t>1) {
        snprintf (pout,1255,"The first file of the template is missing. What the files have in common is taken from %s\n",pfi->tempname);
        gaopnote (pout);
      }
      return (0);
    }
    tries++;
  }
  gaprntf (0,"SDF Error: None of the files of the template %s can be opened\n",pfi->name);
  return (1);
}

void handle_error (gaint status) {
#if USENETCDF==1
  snprintf(pout,1255," %s\n",nc_strerror(status));
  gaprnt(0,pout);
#endif
}


/* ---- what is in the file ---- */

static const struct sdfdim *dimwithid (const struct gafile *pfi, gaint id) {
gaint i;
  for (i=0; i<pfi->nsdfdims; i++) if (id==pfi->sdfdims[i].id) return (pfi->sdfdims+i);
  return (NULL);
}

/* Note a dimension.  Returns 1 if there is no memory for it. */

static gaint adddim (struct gafile *pfi, gaint id, gaint size, const char *name) {
struct sdfdim *dims;
char *copy;

  /* room for 8, 16, 32, and so on */
  if (pfi->nsdfdims==0 || (pfi->nsdfdims>=8 && (pfi->nsdfdims&(pfi->nsdfdims-1))==0)) {
    dims = (struct sdfdim *)galloc((pfi->nsdfdims ? 2*pfi->nsdfdims : 8)*sizeof(struct sdfdim),"sdfdims");
    if (dims==NULL) return (1);
    if (pfi->sdfdims) {
      memcpy (dims,pfi->sdfdims,pfi->nsdfdims*sizeof(struct sdfdim));
      gree (pfi->sdfdims,"sdfdims");
    }
    pfi->sdfdims = dims;
  }
  copy = (char *)galloc(strlen(name)+1,"sdfdimname");
  if (copy==NULL) return (1);
  strcpy (copy,name);
  pfi->sdfdims[pfi->nsdfdims].id = id;
  pfi->sdfdims[pfi->nsdfdims].size = size;
  pfi->sdfdims[pfi->nsdfdims].name = copy;
  pfi->nsdfdims++;
  return (0);
}

/* Room for n variables, of which nothing is known.  Returns 1 if there is no memory. */

static gaint addvariables (struct gafile *pfi, gaint n) {
size_t sz=((size_t)n+1)*sizeof(struct gavar);
struct gavar *pvar;
gaint i,j;
  pfi->pvar1 = (struct gavar *)galloc(sz,"pvar");
  if (pfi->pvar1==NULL) return (1);
  memset (pfi->pvar1,0,sz);
  pfi->vnum = n;
  for (i=0; i<n; i++) {
    pvar = pfi->pvar1+i;
    pvar->abbrv = pvar->longnm = pvar->varnm = "";
    pvar->ncvid = pvar->sdvid = pvar->h5vid = -999;
    pvar->scale = 1;
    pvar->undef = -9.99E33;
    pvar->vecpair = -999;
    for (j=0; j<48; j++) pvar->units[j] = -999;
  }
  return (0);
}

/* Note an attribute of a variable, or of the file, which is "global".  last is
   the end of the list, and what is returned is the new one.  value is from
   galloc.  type tells what it has: bytes (1), a text with its end (2), or
   numbers that are short (3), long (4), float (5), or double (6). */

static struct gaattr **addattr (struct gaattr **last, const char *whose, const char *name, gaint type, gaint len, void *value) {
struct gaattr *attr=(struct gaattr *)galloc(sizeof(struct gaattr),"newattr");
  if (attr==NULL) {
    gree (value,"attvalue");
    return (last);
  }
  memset (attr,0,sizeof(struct gaattr));
  snprintf (attr->varname,sizeof(attr->varname),"%s",whose);
  snprintf (attr->name,sizeof(attr->name),"%s",name);
  attr->nctype = type;
  attr->len = len;
  attr->value = value;
  *last = attr;
  return (&(attr->next));
}

/* The end of the list, behind the attributes that a descriptor has */

static struct gaattr **lastattr (struct gafile *pfi) {
struct gaattr **last;
  for (last=&(pfi->attr); *last; last=&((*last)->next));
  return (last);
}

static const size_t attsizes[7] = {0,1,1,sizeof(short),sizeof(long),sizeof(gafloat),sizeof(gadouble)};

#if USENETCDF==1

/* Read the attributes of a variable of a NetCDF file, or of the file, for the end
   of the list.  Returns the new end. */

static struct gaattr **ncattributes (gaint ncid, struct gaattr **last, gaint varid, const char *whose, gaint n) {
char name[NC_MAX_NAME+1],**strings;
void *value;
size_t len;
nc_type type;
gaint i,rc;

  for (i=0; i<n; i++) {
    rc = nc_inq_attname(ncid,varid,i,name);
    if (rc==NC_NOERR) rc = nc_inq_att(ncid,varid,name,&type,&len);
    if (rc!=NC_NOERR) {
      gaprntf (2,"SDF: can't read attribute %d of %s: %s\n",i,whose,nc_strerror(rc));
      continue;
    }
    if (len==0) continue;

    if (type==NC_STRING) {         /* a list of texts, of which the first counts */
      strings = (char **)galloc(len*sizeof(char *),"strings");
      if (strings==NULL) return (last);
      memset (strings,0,len*sizeof(char *));
      value = NULL;
      if (nc_get_att_string(ncid,varid,name,strings)==NC_NOERR) {
        value = galloc((strings[0] ? strlen(strings[0]) : 0)+1,"attvalue");
        if (value) {
          strcpy ((char *)value,strings[0] ? strings[0] : "");
          last = addattr(last,whose,name,NC_CHAR,strlen((char *)value)+1,value);
        }
        nc_free_string (len,strings);
      }
      gree (strings,"strings");
      continue;
    }

    /* The numbers that NetCDF-4 added, such as a _FillValue of 65535, are read as double */
    if (type==NC_UBYTE || type==NC_USHORT || type==NC_UINT || type==NC_INT64 || type==NC_UINT64) type = NC_DOUBLE;
    if (type<NC_BYTE || type>NC_DOUBLE) {
      gaprntf (2,"SDF: attribute %s of %s has a type that is not supported (%d)\n",name,whose,(int)type);
      continue;
    }
    value = galloc(len*attsizes[type]+1,"attvalue");
    if (value==NULL) return (last);
    switch (type) {
      case NC_BYTE:  rc = nc_get_att_schar(ncid,varid,name,(signed char *)value); break;
      case NC_CHAR:  rc = nc_get_att_text(ncid,varid,name,(char *)value); ((char *)value)[len++] = '\0'; break;
      case NC_SHORT: rc = nc_get_att_short(ncid,varid,name,(short *)value); break;
      case NC_INT:   rc = nc_get_att_long(ncid,varid,name,(long *)value); break;
      case NC_FLOAT: rc = nc_get_att_float(ncid,varid,name,(gafloat *)value); break;
      default:       rc = nc_get_att_double(ncid,varid,name,(gadouble *)value);
    }
    if (rc==NC_NOERR) last = addattr(last,whose,name,type,len,value);
    else {
      gaprntf (2,"SDF: can't read attribute %s of %s: %s\n",name,whose,nc_strerror(rc));
      gree (value,"attvalue");
    }
  }
  return (last);
}

#if HAVENETCDF4==1

/* Has a variable the values of its only dimension, by its name? */

static gaint ncisvalues (gaint id, gaint var) {
char name[NC_MAX_NAME+1],dim[NC_MAX_NAME+1];
gaint ndims,one;
  return (nc_inq_varndims(id,var,&ndims)==NC_NOERR && ndims==1 && nc_inq_vardimid(id,var,&one)==NC_NOERR &&
          nc_inq_varname(id,var,name)==NC_NOERR && nc_inq_dimname(id,one,dim)==NC_NOERR && !strcmp(name,dim));
}

/* How many numbers are there in the variables of a file or a group, without those that
   are the values of dimensions? */

static gadouble groupsize (gaint id) {
gadouble all=0.0,size;
gaint nvars,ndims,dims[NC_MAX_VAR_DIMS],i,j;
nc_type type;
size_t len;
  if (nc_inq_nvars(id,&nvars)!=NC_NOERR) return (0.0);
  for (i=0; i<nvars; i++) {
    if (nc_inq_varndims(id,i,&ndims)!=NC_NOERR || ndims<1 || ndims>48 || nc_inq_vardimid(id,i,dims)!=NC_NOERR ||
        nc_inq_vartype(id,i,&type)!=NC_NOERR || type==NC_CHAR || type>NC_UINT64 || ncisvalues(id,i)) continue;
    for (j=0, size=1.0; j<ndims; j++) size = nc_inq_dimlen(id,dims[j],&len)==NC_NOERR ? size*len : 0.0;
    all = all+size;
  }
  return (all);
}

/* Files of satellites and models have their variables in groups.  If there are none
   outside of them, take the first group that has some: the one with the most numbers
   of those that are least deep in the file. */

static gaint findgroup (struct gafile *pfi) {
gaint *level,*next,n=1,more,i,k,m,best=-1,rc=0;
gadouble size,most=0.0;
size_t len;

  if (pfi->group || groupsize(pfi->ncid)>0.0) return (0);
  level = (gaint *)galloc(sizeof(gaint),"groups");
  if (level==NULL) return (1);
  level[0] = pfi->ncid;
  while (n>0 && most==0.0) {
    for (i=0, more=0; i<n; i++) if (nc_inq_grps(level[i],&k,NULL)==NC_NOERR) more += k;
    next = (gaint *)galloc((size_t)(more+1)*sizeof(gaint),"groups");
    if (next==NULL) { rc = 1; break; }
    for (i=0, m=0; i<n; i++) if (nc_inq_grps(level[i],&k,next+m)==NC_NOERR) m += k;
    gree (level,"groups");
    level = next;
    n = m;
    for (i=0; i<n; i++) {
      size = groupsize(level[i]);
      if (size>most) {
        most = size;
        best = i;
      }
    }
  }
  if (best>=0 && !rc && nc_inq_grpname_full(level[best],&len,NULL)==NC_NOERR) {
    pfi->group = (char *)galloc(len+1,"group");
    if (pfi->group && nc_inq_grpname_full(level[best],&len,pfi->group)==NC_NOERR) {
      pfi->group[len] = '\0';
      pfi->ncid = level[best];
      snprintf (pout,1255,"The variables are those of group %.300s in this file.\n",pfi->group);
      gaopnote (pout);
      for (i=0, k=0; i<n; i++) if (i!=best && groupsize(level[i])>0.0) k++;
      if (k>0) {
        snprintf (pout,1255,"%d more ha%s variables, too; sdfopen %.300s/GROUP opens another.\n",k,k>1 ? "ve" : "s",pfi->name);
        gaopnote (pout);
      }
    }
    else rc = 1;
  }
  gree (level,"groups");
  return (rc);
}

/* sdfopen file.nc/group: split the name if there is a file with the first part of it */

static void splitgroup (struct gafile *pfi) {
struct stat status;
char *slash;
size_t len;
  if (strstr(pfi->name,"://") || stat(pfi->name,&status)==0) return;
  for (slash=pfi->name+strlen(pfi->name); slash>pfi->name; slash--) {
    if (*slash!='/') continue;
    *slash = '\0';
    if (stat(pfi->name,&status)==0) {
      if (S_ISREG(status.st_mode)) {
        len = strlen(slash+1);
        pfi->group = (char *)galloc(len+2,"group");
        if (pfi->group) {
          pfi->group[0] = '/';
          strcpy (pfi->group+1,slash+1);
          return;
        }
      }
      *slash = '/';
      return;
    }
    *slash = '/';
  }
}
#endif

/* Note a dimension of a NetCDF file, unless it is known.  Returns an error code of NetCDF. */

static gaint ncdimension (struct gafile *pfi, gaint id) {
char name[NC_MAX_NAME+1];
size_t size;
gaint rc;
  if (dimwithid(pfi,id)) return (NC_NOERR);
  rc = nc_inq_dim(pfi->ncid,id,name,&size);
  return (rc==NC_NOERR && adddim(pfi,id,(gaint)size,name) ? NC_ENOMEM : rc);
}

#if HAVENETCDF4==1

/* Those of a group are the ones that its variables have, some of which can be of the
   groups around it, and what else is its own.  Other dimensions around it are none:
   they may even have the same names. */

static gaint groupdimensions (struct gafile *pfi, gaint nvars) {
gaint dims[NC_MAX_VAR_DIMS],*own,n,i,j,rc=NC_NOERR;
  for (i=0; i<nvars && rc==NC_NOERR; i++) {
    rc = nc_inq_varndims(pfi->ncid,i,&n);
    if (rc==NC_NOERR) rc = nc_inq_vardimid(pfi->ncid,i,dims);
    for (j=0; j<n && rc==NC_NOERR; j++) rc = ncdimension(pfi,dims[j]);
  }
  if (rc==NC_NOERR) rc = nc_inq_dimids(pfi->ncid,&n,NULL,0);
  if (rc!=NC_NOERR || n==0) return (rc);
  own = (gaint *)galloc((size_t)n*sizeof(gaint),"dimids");
  if (own==NULL) return (NC_ENOMEM);
  rc = nc_inq_dimids(pfi->ncid,&n,own,0);
  for (i=0; i<n && rc==NC_NOERR; i++) rc = ncdimension(pfi,own[i]);
  gree (own,"dimids");
  return (rc);
}

/* Has a variable of a group around it the values of one of these dimensions? */

static gaint valuesaround (const struct gafile *pfi, gaint group, gaint var) {
gaint id;
  return (ncisvalues(group,var) && nc_inq_vardimid(group,var,&id)==NC_NOERR && dimwithid(pfi,id)!=NULL);
}
#endif

/* Read what a NetCDF file has: its dimensions, its variables, and all attributes */

static gaint ncmetadata (struct gafile *pfi) {
struct gaattr **last=lastattr(pfi),**first;
struct gavar *pvar;
char name[NC_MAX_NAME+1];
gaint ndims,nvars,natts,i,rc,all;
#if HAVENETCDF4==1
gaint id,up,n,k;
#endif

  rc = nc_inq(pfi->ncid,&ndims,&nvars,&natts,NULL);
#if HAVENETCDF4==1
  if (pfi->group && rc==NC_NOERR) {
    rc = groupdimensions(pfi,nvars);
    ndims = 0;
  }
#endif
  for (i=0; i<ndims && rc==NC_NOERR; i++) rc = ncdimension(pfi,i);
  all = nvars;
#if HAVENETCDF4==1
  for (id=pfi->ncid; pfi->group && nc_inq_grp_parent(id,&up)==NC_NOERR; id=up) {
    if (nc_inq_nvars(up,&n)!=NC_NOERR) break;
    for (i=0; i<n; i++) all += valuesaround(pfi,up,i);
  }
#endif
  if (rc==NC_NOERR && addvariables(pfi,all)) rc = NC_ENOMEM;
  if (rc==NC_NOERR) last = ncattributes(pfi->ncid,last,NC_GLOBAL,"global",natts);
  for (i=0; rc==NC_NOERR && i<nvars; i++) {
    pvar = pfi->pvar1+i;
    /* What has more dimensions than there are units is no grid, and there may be up to 1024 */
    rc = nc_inq_varndims(pfi->ncid,i,&(pvar->nvardims));
    if (pvar->nvardims>(gaint)(sizeof(pvar->units)/sizeof(pvar->units[0]))) pvar->nvardims = 0;
    if (rc==NC_NOERR) rc = nc_inq_var(pfi->ncid,i,name,NULL,NULL,pvar->nvardims ? pvar->vardimids : NULL,&natts);
    if (rc!=NC_NOERR) break;
    pvar->ncvid = i;
    pvar->longnm = gakeep(name,strlen(name));
    first = last;
    last = ncattributes(pfi->ncid,last,i,name,natts);
    pvar->attr = *first;
  }
#if HAVENETCDF4==1
  /* The values of dimensions can be in the groups around it.  Those of its own come first. */
  for (id=pfi->ncid, k=nvars; pfi->group && rc==NC_NOERR && k<all && nc_inq_grp_parent(id,&up)==NC_NOERR; id=up) {
    if (nc_inq_nvars(up,&n)!=NC_NOERR) break;
    for (i=0; i<n && k<all && rc==NC_NOERR; i++) {
      if (!valuesaround(pfi,up,i)) continue;
      pvar = pfi->pvar1+k++;
      rc = nc_inq_var(up,i,name,NULL,&(pvar->nvardims),pvar->vardimids,&natts);
      if (rc!=NC_NOERR) break;
      pvar->ncvid = i;
      pvar->ncgrp = up;
      pvar->longnm = gakeep(name,strlen(name));
      first = last;
      last = ncattributes(up,last,i,name,natts);
      pvar->attr = *first;
    }
  }
#endif
  if (rc!=NC_NOERR) handle_error (rc);
  return (rc!=NC_NOERR);
}
#endif

#if USEHDF==1

/* Number i of those that HDF has read.  Returns 0 if they are of no type that is
   known here. */

static gaint hdfnumber (int32 type, const void *raw, gaint i, gadouble *v) {
  switch (type) {
    case DFNT_INT8:    *v = ((const int8 *)raw)[i]; return (1);
    case DFNT_UINT8:   *v = ((const uint8 *)raw)[i]; return (1);
    case DFNT_INT16:   *v = ((const int16 *)raw)[i]; return (1);
    case DFNT_UINT16:  *v = ((const uint16 *)raw)[i]; return (1);
    case DFNT_INT32:   *v = ((const int32 *)raw)[i]; return (1);
    case DFNT_UINT32:  *v = ((const uint32 *)raw)[i]; return (1);
    case DFNT_FLOAT32: *v = ((const float32 *)raw)[i]; return (1);
    case DFNT_FLOAT64: *v = ((const float64 *)raw)[i]; return (1);
  }
  return (0);
}

/* Read the attributes of a data set, or of the file, with the types that NetCDF has,
   for the end of the list.  Returns the new end. */

static struct gaattr **hdfattributes (struct gaattr **last, int32 id, const char *whose, gaint n) {
char name[H4_MAX_NC_NAME+1];
void *raw,*value;
int32 dtype,count;
gadouble v;
gaint i,j,type;

  for (i=0; i<n; i++) {
    if (SDattrinfo(id,i,name,&dtype,&count)==FAIL) {
      gaprntf (2,"SDF: can't read attribute %d of %s\n",i,whose);
      continue;
    }
    if (count<1) continue;
    if (dtype==DFNT_CHAR8 || dtype==DFNT_UCHAR8) type = 2;
    else if (dtype==DFNT_INT8 || dtype==DFNT_UINT8) type = 1;
    else if (dtype==DFNT_INT16) type = 3;
    else if (dtype==DFNT_UINT16 || dtype==DFNT_INT32 || dtype==DFNT_UINT32) type = 4;
    else if (dtype==DFNT_FLOAT32) type = 5;
    else if (dtype==DFNT_FLOAT64) type = 6;
    else {
      gaprntf (2,"SDF: attribute %s of %s has a type that is not supported (%d)\n",name,whose,(int)dtype);
      continue;
    }
    raw = galloc((size_t)count*8+1,"raw");
    value = galloc((size_t)count*attsizes[type]+1,"attvalue");
    if (raw==NULL || value==NULL || SDreadattr(id,i,raw)==FAIL) {
      gaprntf (2,"SDF: can't read attribute %s of %s\n",name,whose);
      if (raw) gree(raw,"raw");
      if (value) gree(value,"attvalue");
      continue;
    }
    if (type<3) {
      memcpy (value,raw,count);
      if (type==2) ((char *)value)[count++] = '\0';
    }
    else for (j=0; j<count; j++) {
      hdfnumber (dtype,raw,j,&v);
      if (type==3) ((short *)value)[j] = (short)v;
      if (type==4) ((long *)value)[j] = (long)v;
      if (type==5) ((gafloat *)value)[j] = (gafloat)v;
      if (type==6) ((gadouble *)value)[j] = v;
    }
    gree (raw,"raw");
    last = addattr(last,whose,name,type,count,value);
  }
  return (last);
}

/* Read what an HDF file has.  Its dimensions are those of the data sets, first of the
   ones with the name of their only dimension, which have its values. */

static gaint hdfmetadata (struct gafile *pfi) {
struct gaattr **last=lastattr(pfi),**first;
struct gavar *pvar;
char name[H4_MAX_NC_NAME+1],dimname[H4_MAX_NC_NAME+1];
int32 nsets,natts,id,dim,rank,type,size,sizes[H4_MAX_VAR_DIMS],n;
gaint i,j,pass,ok;

  if (SDfileinfo(pfi->sdid,&nsets,&natts)==FAIL || addvariables(pfi,nsets)) goto err;
  for (pass=0; pass<2; pass++) {
    for (i=0; i<nsets; i++) {
      id = SDselect(pfi->sdid,i);
      if (id==FAIL) goto err;
      ok = (SDgetinfo(id,name,&rank,sizes,&type,&n)!=FAIL);
      for (j=0; ok && j<rank && (pass==1 || rank==1); j++) {
        dim = SDgetdimid(id,j);
        ok = (SDdiminfo(dim,dimname,&size,&type,&n)!=FAIL);
        if (!ok || dimwithid(pfi,(gaint)dim) || (pass==0 && strcmp(dimname,name))) continue;
        if (size==0) size = sizes[j];        /* the dimension that can grow */
        ok = !adddim(pfi,(gaint)dim,(gaint)size,dimname);
      }
      SDendaccess (id);
      if (!ok) goto err;
    }
  }
  last = hdfattributes(last,pfi->sdid,"global",natts);
  for (i=0; i<nsets; i++) {
    pvar = pfi->pvar1+i;
    id = SDselect(pfi->sdid,i);
    if (id==FAIL) goto err;
    if (SDgetinfo(id,name,&rank,sizes,&type,&n)==FAIL || (pvar->sdvid=SDnametoindex(pfi->sdid,name))==FAIL) {
      SDendaccess (id);
      goto err;
    }
    pvar->longnm = gakeep(name,strlen(name));
    pvar->nvardims = rank;
    for (j=0; j<rank; j++) pvar->vardimids[j] = (gaint)SDgetdimid(id,j);
    first = last;
    last = hdfattributes(last,id,name,n);
    pvar->attr = *first;
    SDendaccess (id);
  }
  return (0);

err:
  gaprnt (0,"SDF Error: The HDF library can't read what is in the file\n");
  return (1);
}
#endif

static gaint readmetadata (struct gafile *pfi) {
#if USENETCDF==1
  if (pfi->ncflg==1) return (ncmetadata(pfi));
#endif
#if USEHDF==1
  if (pfi->ncflg==2) return (hdfmetadata(pfi));
#endif
  gaprnt (0,"SDF Error: This build of GrADS can't read this type of file\n");
  return (1);
}

/* An attribute of "global", of another name, or of "ALL", which is the first one
   that any has */

static struct gaattr *findatt (const struct gafile *pfi, const char *whose, const char *name) {
struct gaattr *attr;
gaint all=!strcmp(whose,"ALL");
  for (attr=pfi->attr; attr; attr=attr->next) {
    if ((all || !strcmp(whose,attr->varname)) && !strcasecmp(name,attr->name)) return (attr);
  }
  return (NULL);
}

/* The text of an attribute, or an empty one if there is none, or it has numbers */

static const char *textof (const struct gaattr *attr) {
  if (attr==NULL || attr->nctype>2 || (attr->nctype==1 && !attr->fromddf)) return ("");
  return ((const char *)attr->value);
}

/* That of an attribute of a variable.  What the descriptor says comes first. */

static const char *atttext (const struct gafile *pfi, const struct gavar *pvar, const char *name) {
const struct gaattr *attr;
gaint i;
  for (i=0; i<2; i++) {
    for (attr=(i==0) ? pfi->attr : pvar->attr; attr && attr->fromddf==(i==0); attr=attr->next) {
      if (strcmp(attr->varname,pvar->longnm)) {
        if (i==1) break;           /* those of the next variable */
      }
      else if (!strcasecmp(name,attr->name)) return (textof(attr));
    }
  }
  return ("");
}

static struct gavar *findvar (const struct gafile *pfi, const char *name) {
gaint i;
  for (i=0; i<pfi->vnum; i++) if (!strcmp(name,pfi->pvar1[i].longnm)) return (pfi->pvar1+i);
  return (NULL);
}

/* The dimension with this name, or with this id, or NULL */

static const struct sdfdim *dimnamed (const struct gafile *pfi, const char *name) {
gaint i;
  for (i=0; i<pfi->nsdfdims; i++) if (!strcmp(name,pfi->sdfdims[i].name)) return (pfi->sdfdims+i);
  return (NULL);
}

/* Read n values of a variable along dimension number along of its own, from place
   first on.  In dimension other it is at place at, and at the first one in the rest.
   Returns 1, after a message, if that fails. */

static gaint readalong (struct gafile *pfi, const struct gavar *coord, gaint along, gaint first, gaint n,
                        gaint other, gaint at, gadouble *vals) {
#if USENETCDF==1
  if (pfi->ncflg==1) {
    size_t start[48],count[48];
    gaint i,rc;
    for (i=0; i<48; i++) {
      start[i] = 0;
      count[i] = 1;
    }
    if (other>=0) start[other] = at;
    start[along] = first;
    count[along] = n;
    rc = nc_get_vara_double(coord->ncgrp ? coord->ncgrp : pfi->ncid,coord->ncvid,start,count,vals);
    if (rc!=NC_NOERR) gaprntf (0,"SDF Error: Can't read the values of %s: %s\n",coord->longnm,nc_strerror(rc));
    return (rc!=NC_NOERR);
  }
#endif
#if USEHDF==1
  if (pfi->ncflg==2) {
    int32 start[H4_MAX_VAR_DIMS],count[H4_MAX_VAR_DIMS],sizes[H4_MAX_VAR_DIMS],id,rank,type,natts;
    char name[H4_MAX_NC_NAME+1];
    void *raw=galloc((size_t)n*8+1,"raw");
    gaint i,ok;
    for (i=0; i<H4_MAX_VAR_DIMS; i++) {
      start[i] = 0;
      count[i] = 1;
    }
    if (other>=0) start[other] = at;
    start[along] = first;
    count[along] = n;
    id = SDselect(pfi->sdid,coord->sdvid);
    ok = (raw && id!=FAIL && SDgetinfo(id,name,&rank,sizes,&type,&natts)!=FAIL && SDreaddata(id,start,NULL,count,(VOIDP)raw)!=FAIL);
    if (id!=FAIL) SDendaccess(id);
    for (i=0; ok && i<n; i++) ok = hdfnumber(type,raw,i,vals+i);
    if (raw) gree(raw,"raw");
    if (!ok) gaprntf (0,"SDF Error: Can't read the values of %s\n",coord->longnm);
    return (!ok);
  }
#endif
  return (1);
}

/* The same along its first dimension */

static gaint readvalues (struct gafile *pfi, const struct gavar *coord, gaint first, gaint n, gadouble *vals) {
  return (readalong(pfi,coord,0,first,n,-1,0,vals));
}


/* ---- which variables have the coordinates ---- */

/* Does the text begin with one of these words?  The list ends with NULL. */

static gaint begins (const char *text, const char *const *words) {
  for (; *words; words++) if (!strncmp(text,*words,strlen(*words))) return (1);
  return (0);
}

/* The same if capitals are no other letters */

static gaint beginsany (const char *text, const char *const *words) {
  for (; *words; words++) if (!strncasecmp(text,*words,strlen(*words))) return (1);
  return (0);
}

/* Is it one of these words? */

static gaint isoneof (const char *text, const char *const *words) {
  for (; *words; words++) if (!strcmp(text,*words)) return (1);
  return (0);
}

static gaint hasaxis (const struct gafile *pfi, const struct gavar *pvar, char axis) {
  return (toupper((unsigned char)*atttext(pfi,pvar,"axis"))==axis);
}

/* What a number of one unit is multiplied by to get one of the other, or 0 if
   they have nothing to do with each other */

static gadouble unitratio (const char *units, const char *other) {
utUnit a,b;
gadouble slope=0.0,intercept;
  utIni (&a);
  utIni (&b);
  if (utScan((char *)units,&a) || utScan((char *)other,&b) || utConvert(&a,&b,&slope,&intercept)) slope = 0.0;
  utFree (&a);
  utFree (&b);
  return (slope);
}

/* X and Y are told by degrees, by a standard name of CF, or by the attribute axis */

static gaint isxy (const struct gafile *pfi, const struct gavar *pvar, gaint dim) {
static const char *const units[2][5] = {{"degrees_east","degree_east","degrees_E","degree_E",NULL},
  {"degrees_north","degree_north","degrees_N","degree_N",NULL}};
static const char *const names[2][4] = {{"projection_x_coordinate","grid_longitude","longitude",NULL},
  {"projection_y_coordinate","grid_latitude","latitude",NULL}};
  return (begins(atttext(pfi,pvar,"units"),units[dim]) ||
          isoneof(atttext(pfi,pvar,"standard_name"),names[dim]) || hasaxis(pfi,pvar,"XY"[dim]));
}

/* Z is told by units of pressure, of length, or of temperature, by those that
   some give levels without any, or by the attribute axis.  tohpa is what makes
   hPa of a pressure, or 0. */

static gaint isz (const struct gafile *pfi, const struct gavar *pvar, gadouble *tohpa) {
static const char *const pressures[] = {"hybrid_sigma_pressure","mb","millibar","hPa",NULL};
static const char *const levels[] = {"sigma_level","degreesk","degrees_k","level","layer",NULL};
const char *units=atttext(pfi,pvar,"units");
  *tohpa = 0.0;
  if (*units) {
    if (beginsany(units,pressures)) {
      *tohpa = 1.0;
      return (1);
    }
    if (beginsany(units,levels) || unitratio(units,"feet")!=0.0) return (1);
    *tohpa = unitratio(units,"pascals")/100.0;
    if (*tohpa!=0.0 || unitratio(units,"kelvins")!=0.0) return (1);
  }
  return (hasaxis(pfi,pvar,'Z'));
}

/* T is told by units of time, or by the attribute axis */

static gaint ist (const struct gafile *pfi, const struct gavar *pvar) {
static const char *const dates[] = {"yyyymmddhhmmss","yymmddhh",NULL};
const char *units=atttext(pfi,pvar,"units");
utUnit unit;
gaint found;
  if (beginsany(units,dates) || hasaxis(pfi,pvar,'T')) return (1);
  if (*units=='\0') return (0);
  utIni (&unit);
  found = (utScan((char *)units,&unit)==0 && utIsTime(&unit));
  utFree (&unit);
  return (found);
}

/* E is told by an attribute that GrADS writes, or by axis */

static gaint ise (const struct gafile *pfi, const struct gavar *pvar) {
  return (*atttext(pfi,pvar,"grads_dim")=='e' || hasaxis(pfi,pvar,'E'));
}

/* Has it the values of a dimension: is that its only one, and has it the same name? */

static gaint iscoordinate (const struct gafile *pfi, const struct gavar *pvar) {
const struct sdfdim *dim;
  if (pvar->nvardims!=1) return (0);
  dim = dimwithid(pfi,pvar->vardimids[0]);
  return (dim && !strcmp(dim->name,pvar->longnm));
}

/* Without such attributes the names of dimensions tell which is X, Y, Z, or T.
   Returns the first that has one of the usual names, or NULL.  coord gets the
   variable with its values, if there is one, and they are not all the same. */

static const struct sdfdim *usualdim (struct gafile *pfi, gaint axis, struct gavar **coord) {
static const char *const names[4][13] = {
  {"x","xc","xt","xh","lon","longitude","west_east",NULL},
  {"y","yc","yt","yh","lat","latitude","south_north",NULL},
  {"z","zc","zt","zh","lev","level","levels","plev","height","altitude","depth","bottom_top",NULL},
  {"time","t","times",NULL}};
const struct sdfdim *dim;
struct gavar *pvar;
gadouble vals[2];
gaint i,j;

  *coord = NULL;
  for (j=0; names[axis][j]; j++) {
    for (i=0; i<pfi->nsdfdims; i++) {
      dim = pfi->sdfdims+i;
      if (strcasecmp(dim->name,names[axis][j])) continue;
      pvar = findvar(pfi,dim->name);
      if (pvar && iscoordinate(pfi,pvar) && !readvalues(pfi,pvar,0,dim->size<2 ? 1 : 2,vals) &&
          (dim->size<2 || vals[0]!=vals[1])) *coord = pvar;
      return (dim);
    }
  }
  return (NULL);
}

/* The variable that has the values of an axis is the one that the descriptor
   names, or one that tells by an attribute that it has them.  Returns 1, after a
   message, if there is none with the name in the descriptor. */

static gaint findvalues (struct sdf *s, gaint axis) {
static const char *const said[5] = {"X","Y","Z","T","Ensemble"};
struct gafile *pfi=s->pfi;
struct gavar *pvar;
gaint i,is;

  if (s->xdf->axis[axis].given) {
    s->coord[axis] = findvar(pfi,s->xdf->axis[axis].name);
    if (s->coord[axis]) {
      if (axis==ZINDEX) isz (pfi,s->coord[axis],&(s->tohpa));     /* a pressure? */
      return (0);
    }
    if (s->xdf->axis[axis].name && dimnamed(pfi,s->xdf->axis[axis].name)) return (0);     /* it counts */
    gaprntf (0,"gadsdf: Can't find variable %s for %s coordinate.\n",s->xdf->axis[axis].name,said[axis]);
    return (1);
  }
  for (i=0; i<pfi->vnum && s->coord[axis]==NULL; i++) {
    pvar = pfi->pvar1+i;
    if (!iscoordinate(pfi,pvar)) continue;
    /* X or Y in metres would pass for a height */
    if (axis==ZINDEX && (pvar->vardimids[0]==s->dimid[XINDEX] || pvar->vardimids[0]==s->dimid[YINDEX])) continue;
    is = (axis==ZINDEX) ? isz(pfi,pvar,&(s->tohpa)) : (axis==TINDEX) ? ist(pfi,pvar) : (axis==EINDEX) ? ise(pfi,pvar) : isxy(pfi,pvar,axis);
    if (is) s->coord[axis] = pvar;
  }
  return (0);
}

/* The dimension of an axis: that of the variable with its values, or the one that the
   descriptor names, itself or by such a variable, or bare, which has none.  Returns 1,
   after a message, if the file hasn't got the one in the descriptor. */

static gaint finddim (struct sdf *s, gaint axis, const struct sdfdim *bare) {
static const char *const said[5] = {"Lon","Lat","Lev","Time","Ensemble"};
const char *name=s->xdf->axis[axis].name;             /* there is none for a file without the dimension T */
const struct gavar *coord=s->coord[axis];

  if (coord==NULL && name && dimnamed(s->pfi,name)==NULL) coord = findvar(s->pfi,name);
  if (coord && coord->nvardims==1) bare = dimwithid(s->pfi,coord->vardimids[0]);
  else if (name) bare = dimnamed(s->pfi,name);
  s->dimid[axis] = bare ? bare->id : -1;
  if (bare || !s->xdf->axis[axis].given || name==NULL) return (0);
  gaprntf (0,"gadsdf: %s dimension %s is not an SDF dimension.\n",said[axis],name);
  if (axis>ZINDEX) gaprnt (0,"  Files without this dimension have %nodim% in place of its name.\n");
  return (1);
}

/* How many values an axis has, by its dimension.  Returns 1, after a message, if it
   has none. */

static gaint axislength (struct sdf *s, gaint axis) {
const struct gavar *coord=s->coord[axis];
const struct sdfdim *dim=(coord->nvardims>0) ? dimwithid(s->pfi,s->dimid[axis]) : NULL;
  s->pfi->dnum[axis] = dim ? dim->size : 0;
  if (s->pfi->dnum[axis]>0) return (0);
  gaprntf (0,"gadsdf: Variable %s has no values for a coordinate.\n",coord->longnm);
  return (1);
}


/* ---- X, Y, and Z ---- */

/* An axis that goes from first on in steps of step.  Returns 1 if there is no memory. */

static gaint linearaxis (struct gafile *pfi, gaint axis, gaint n, gadouble first, gadouble step) {
gadouble *vals=(gadouble *)galloc(6*sizeof(gadouble),"linearvals");
  if (vals==NULL) return (1);
  vals[0] = step;
  vals[1] = first-step;
  vals[2] = -999.9;
  vals[3] = 1.0/step;
  vals[4] = -1.0*((first-step)/step);
  vals[5] = -999.9;
  pfi->dnum[axis] = n;
  pfi->grvals[axis] = vals;
  pfi->abvals[axis] = vals+3;
  pfi->ab2gr[axis] = liconv;
  pfi->gr2ab[axis] = liconv;
  pfi->linear[axis] = 1;
  return (0);
}

static gaint levelsaxis (struct gafile *pfi, gaint axis, gaint n, const gadouble *levels) {
gadouble *vals=(gadouble *)galloc(((size_t)n+5)*sizeof(gadouble),"levelvals");
  if (vals==NULL) return (1);
  vals[0] = n;
  memcpy (vals+1,levels,(size_t)n*sizeof(gadouble));
  vals[n+1] = -999.9;
  pfi->dnum[axis] = n;
  pfi->grvals[axis] = pfi->abvals[axis] = vals;
  pfi->ab2gr[axis] = lev2gr;
  pfi->gr2ab[axis] = gr2lev;
  pfi->linear[axis] = 0;
  return (0);
}

/* What X or Y count are no degrees, and 360 of them do not go around the globe */

static void nodegrees (struct gafile *pfi, gaint axis) {
  pfi->gr2ab[axis] = pfi->ab2gr[axis] = countconv;
  if (axis==XINDEX) pfi->wrap = 0;
}

/* An axis that the file gives no values for.  With a dimension it counts the grid
   points, from 1 on; without one it is a single point at 0, as with "xdef 1 linear
   0 1", so that data with no X (a zonal mean, a section) or no Y opens, too. */

static gaint countaxis (struct gafile *pfi, gaint axis, const struct sdfdim *dim) {
gaint size=1;
char letter="XYZ"[axis];
  if (dim) {
    if (dim->size>1) size = dim->size;
    snprintf (pout,1255,"SDF file has no coordinate variable for %c dimension %s -- %c counts grid points, 1 to %d.\n",
              letter,dim->name,letter,size);
    gaopnote (pout);
  }
  else if (axis!=ZINDEX) {         /* data without levels is nothing special */
    snprintf (pout,1255,"SDF file has no %c coordinate -- %c is a single point, as with %cDEF 1 LINEAR 0 1.\n",letter,letter,letter);
    gaopnote (pout);
  }
  if (linearaxis(pfi,axis,size,dim ? 1.0 : 0.0,1.0)) return (1);
  if (dim && axis!=ZINDEX) nodegrees (pfi,axis);
  return (0);
}

/* Metres in one unit of a coordinate that is a length, else 0 */

static gadouble metres (const struct gafile *pfi, const struct gavar *coord) {
static const char *const m[] = {"m","meter","meters","metre","metres",NULL};
static const char *const km[] = {"km","kilometer","kilometers","kilometre","kilometres",NULL};
const char *said=atttext(pfi,coord,"units");
char units[32];
gaint i;
  while (isspace((unsigned char)*said)) said++;
  for (i=0; i<31 && said[i]; i++) units[i] = (char)tolower((unsigned char)said[i]);
  while (i>0 && isspace((unsigned char)units[i-1])) i--;
  units[i] = '\0';
  return (isoneof(units,m) ? 1.0 : isoneof(units,km) ? 1000.0 : 0.0);
}

/* Are the values of X or Y numbers of pixels, rows, or the like?  CF gives these the unit 1. */

static gaint isnumbers (const struct sdf *s, gaint axis) {
static const char *const degrees[] = {"lon","lat",NULL};
const struct gavar *coord=s->coord[axis];
  return (!strcmp(atttext(s->pfi,coord,"units"),"1") && !beginsany(coord->longnm,degrees) &&
          strstr(atttext(s->pfi,coord,"standard_name"),"itude")==NULL);
}

/* Levels without units: do their numbers get smaller with height?  That is so when
   their name is that of a pressure, or when the file begins with the largest and all of
   them can be hPa, Pa, a sigma, or layers counted from above.  A name for heights rules
   it out. */

static gaint downward (struct sdf *s, gadouble first, gadouble last) {
static const char *const pressures[] = {"plev","pres","isobaric",NULL};
static const char *const heights[] = {"z","height","alt","depth",NULL};
const struct gavar *coord=s->coord[ZINDEX];
  if (*atttext(s->pfi,coord,"units")) return (0);
  if (!strcasecmp(atttext(s->pfi,coord,"standard_name"),"air_pressure") || beginsany(coord->longnm,pressures)) return (1);
  if (beginsany(coord->longnm,heights)) return (0);
  return (first>last && last>0.0 && (first<=1100.0 || (first>=50000.0 && first<=110000.0)));
}

/* Is an axis to be turned around?  Y goes from south to north here, and Z up,
   which is down with pressures, or if the file says that it is. */

static gaint isreversed (struct sdf *s, gaint axis, const gadouble *vals, gaint n) {
const char *positive;
  if (axis==XINDEX) return (0);
  if (axis==YINDEX) return (vals[1]<vals[0]);
  positive = atttext(s->pfi,s->coord[axis],"positive");
  if (*positive ? !strncasecmp(positive,"down",4) : (s->tohpa!=0.0 || downward(s,vals[0],vals[n-1]))) return (vals[1]>vals[0]);
  return (vals[1]<vals[0]);
}

/* Set up an axis with the values that a variable has */

static gaint axisfromfile (struct sdf *s, gaint axis) {
struct gafile *pfi=s->pfi;
gaint i,n=pfi->dnum[axis],rc,*reversed=NULL;
gadouble *vals,v,scale;

  vals = (gadouble *)galloc((size_t)n*sizeof(gadouble),"axisvals");
  if (vals==NULL) {
    gaprnt (0,"gadsdf: Memory allocation error\n");
    return (1);
  }
  if (axis<ZINDEX && s->vals[axis]) memcpy (vals,s->vals[axis],(size_t)n*sizeof(gadouble));
  else if (readvalues(pfi,s->coord[axis],0,n,vals)) {
    gree (vals,"axisvals");
    return (1);
  }

  if (axis==YINDEX) reversed = &(pfi->yrflg);          /* options yrev and zrev can have set them */
  if (axis==ZINDEX) reversed = &(pfi->zrflg);
  if (reversed && n>1 && isreversed(s,axis,vals,n)) *reversed = 1;
  if (reversed && *reversed) {
    for (i=0; i<n/2; i++) {
      v = vals[i];
      vals[i] = vals[n-1-i];
      vals[n-1-i] = v;
    }
  }

  /* Levels in another unit of pressure become hPa, and distances degrees */
  if (axis==ZINDEX) {
    if (pfi->pa2mb) for (i=0; i<n; i++) vals[i] = vals[i]*s->tohpa;
  }
  else {
    scale = metres(pfi,s->coord[axis])/(SDF_EARTH_RADIUS*3.14159265358979323846/180.0);
    v = 0.5*(vals[0]+vals[n-1]);
    if (scale>0.0) for (i=0; i<n; i++) vals[i] = (vals[i]-v)*scale;
  }

  for (i=2; i<n && !dequal(vals[1]-vals[0],vals[i]-vals[i-1],1.0e-8); i++);
  if (i<n) rc = levelsaxis(pfi,axis,n,vals);
  else if (n>1 && vals[1]==vals[0]) {
    snprintf (pout,1255,"Warning: the values of %.60s are all the same in this file -- %c counts grid points, 1 to %d.\n",
              s->coord[axis]->longnm,"XYZ"[axis],n);
    gaopnote (pout);
    rc = linearaxis(pfi,axis,n,1.0,1.0);
    if (!rc && axis!=ZINDEX) nodegrees (pfi,axis);
  }
  else rc = linearaxis(pfi,axis,n,vals[0],n==1 ? 1.0 : vals[1]-vals[0]);
  if (rc) gaprnt (0,"gadsdf: Memory allocation error\n");
  if (axis==XINDEX && pfi->linear[axis] && n>2 && fabs(n*(vals[1]-vals[0])-360.0)<0.01) pfi->wrap = 1;   /* all around */
  gree (vals,"axisvals");
  return (rc);
}

/* Set up X, Y, or Z.  Returns 1, after a message, if something is wrong. */

static gaint sdfaxis (struct sdf *s, gaint axis) {
static const char *const said[3] = {"X","Y","Z"};

  if (s->xdf->axis[axis].known) return (0);
  if (axis==ZINDEX && s->tohpa!=0.0 && fabs(s->tohpa-1.0)>1.0e-6) s->pfi->pa2mb = 1;
  if (s->coord[axis]==NULL) {
    if (countaxis(s->pfi,axis,dimwithid(s->pfi,s->dimid[axis]))) {
      gaprntf (0,"gadsdf: Unable to allocate memory for %s coordinate axis values\n",said[axis]);
      return (1);
    }
  }
  else {
    if (axislength(s,axis) || axisfromfile(s,axis)) {
      gaprntf (0,"gadsdf: Failed to define %s coordinate values.\n",said[axis]);
      return (1);
    }
    if (axis<ZINDEX && s->pfi->linear[axis] && isnumbers(s,axis)) {
      nodegrees (s->pfi,axis);
      snprintf (pout,1255,"%s has the values of %.60s, which are numbers without a unit, and no %s.\n",said[axis],
                s->coord[axis]->longnm,axis==XINDEX ? "longitudes" : "latitudes");
      gaopnote (pout);
    }
  }
  return (0);
}

/* Say so if distances were made degrees */

static void saycartesian (struct sdf *s) {
gaint x,y;
  x = s->coord[XINDEX] && metres(s->pfi,s->coord[XINDEX])>0.0;
  y = s->coord[YINDEX] && metres(s->pfi,s->coord[YINDEX])>0.0;
  if (!x && !y) return;
  snprintf (pout,1255,"%s Cartesian; mapped to degrees on GrADS's %g km sphere, centred on 0, as a descriptor for a Cartesian model writes them.\n",
            (x && y) ? "X and Y are" : (x ? "X is" : "Y is"),SDF_EARTH_RADIUS/1000.0);
  gaopnote (pout);
}


/* ---- times ---- */

/* The calendar that a file names for its times: 0 for the standard one, also if
   it names none, 1 for one of 365 days, and -1 for others, which GrADS hasn't got */

static gaint sdfcalendar (const struct gafile *pfi, const struct gavar *coord) {
static const char *const year365[] = {"cal365","altcal365","common_year","365_day","noleap","no_leap",NULL};
static const char *const others[] = {"360_day","366_day","all_leap",NULL};
const char *calendar=atttext(pfi,coord,"calendar");
  while (isspace((unsigned char)*calendar)) calendar++;
  if (beginsany(calendar,year365)) return (1);
  if (!beginsany(calendar,others)) return (0);
  gaprntf (0,"SDF Error: the %s calendar is not supported; GrADS has the standard and 365-day calendars.\n",calendar);
  return (-1);
}

/* The date of a time value in a 365-day calendar. UDUNITS knows only the
   standard calendar, so it supplies the origin and the length of the unit,
   and the days are counted here with every year 365 days long. "months since"
   and "years since" count whole months, as they do for the standard calendar.
   Returns 1 if there is none. */

static gaint noleapdate (gadouble value, utUnit *timeunit, const char *time_units, struct dt *date) {
  static const gaint cum[13] = {0,31,59,90,120,151,181,212,243,273,304,334,365};
  struct dt origin;
  gadouble slope;
  gafloat osec;
  gaint m, ismonth;
  long long total, days, months, years, doy;
  char unitname[64];
  size_t n;

  if (utCalendar(0.0, timeunit, &origin.yr, &origin.mo, &origin.dy, &origin.hr, &origin.mn, &osec)) return (1);
  if (origin.mo < 1) origin.mo = 1;
  if (origin.dy < 1) origin.dy = 1;
  if (origin.mo > 12 || origin.dy > cum[origin.mo]-cum[origin.mo-1]) {
    gaprnt(0, "gadsdf: The time origin is not a date in the 365-day calendar.\n");
    return (1);
  }
  for (n=0; n<sizeof(unitname)-1 && time_units[n] && time_units[n]!=' '; n++)
    unitname[n] = time_units[n];
  unitname[n] = '\0';

  ismonth = !strncasecmp(unitname, "month", 5) || strstr(unitname, "/12") != NULL;
  if (ismonth || !strncasecmp(unitname, "year", 4) ||
      !strncasecmp(unitname, "common_year", 11)) {
    months = (long long)floor((ismonth ? value : 12.0*value) + 0.5);
    months += origin.mo - 1;
    years = months >= 0 ? months/12 : -((11-months)/12);
    months -= years*12;
    *date = origin;
    date->yr = origin.yr + (gaint)years;
    date->mo = (gaint)months + 1;
    if (date->dy > cum[date->mo]-cum[date->mo-1]) date->dy = cum[date->mo]-cum[date->mo-1];
    return (0);
  }

  slope = unitratio(unitname, "minutes");
  if (slope == 0.0) return (1);
  total = (long long)floor(value*slope + 0.5) + origin.hr*60 + origin.mn + (long long)floor(osec/60.0 + 0.5);
  days = total >= 0 ? total/1440 : -((1439-total)/1440);
  total -= days*1440;
  doy = cum[origin.mo-1] + origin.dy - 1 + days;
  years = doy >= 0 ? doy/365 : -((364-doy)/365);
  doy -= years*365;
  for (m=0; m<11 && doy >= cum[m+1]; m++);
  date->yr = origin.yr + (gaint)years;
  date->mo = m + 1;
  date->dy = (gaint)(doy - cum[m]) + 1;
  date->hr = (gaint)(total/60);
  date->mn = (gaint)(total%60);
  return (0);
}

/* The date of a time value in the calendar of the file.  Returns 1 if there is none,
   as for a number that stands for a missing value. */

static gaint dateof (const struct gafile *pfi, gadouble value, utUnit *unit, const char *units, struct dt *date) {
gafloat sec;
  date->ns = 0;
  if (!(fabs(value)<1.0e15)) return (1);
  if (pfi->calendar==1) {
    if (noleapdate(value,unit,units,date)) return (1);
  }
  else if (utCalendar(value,unit,&(date->yr),&(date->mo),&(date->dy),&(date->hr),&(date->mn),&sec)) return (1);
  if (date->mo<1) date->mo = 1;
  if (date->dy<1) date->dy = 1;
  return (date->yr<-999999 || date->yr>999999);
}

/* GrADS has no uneven time axis: it counts from the first two times of the
   file. Say so when the file's own times leave that count by more than half a
   step, since "set time", "q time" and the labels are then wrong. Months of
   28 to 31 days, or a few minutes of jitter, are no reason. */

static void checktimes (struct sdf *s, utUnit *unit, const char *units, gadouble *tvals) {
struct gafile *pfi=s->pfi;
struct dt label,real;
gadouble *v;
gaint i,n=pfi->dnum[TINDEX],calendar;
char chl[24],chr[24];

  if (n<3 || s->coord[TINDEX]->nvardims!=1 || (tvals[5]>0.0 && n>20000)) return;     /* months are counted date by date */
  v = (gadouble *)galloc(sizeof(gadouble)*n,"timescheck");
  if (v==NULL) return;
  calendar = mfcmn.cal365;
  mfcmn.cal365 = pfi->calendar;              /* that of this file, for gr2t */
  if (!readvalues(pfi,s->coord[TINDEX],0,n,v)) {
    for (i=2; i<n; i++) {
      if (tvals[5]==0.0 && fabs(v[i]-v[0]-i*(v[1]-v[0]))/(v[1]-v[0])<=0.5) continue;
      if (dateof(pfi,v[i],unit,units,&real)) break;
      gr2t (tvals,(gadouble)(i+1),&label);
      if (tvals[5]>0.0 && fabs((gadouble)timdif(&label,&real,0))<=0.5*tvals[5]*43200.0) continue;
      gat2ch (&label,5,chl,24);
      gat2ch (&real,5,chr,24);
      gaopnote ("Warning: the times in this file are not evenly spaced, and GrADS counts from the first two.\n");
      snprintf (pout,1255,"  t=%d is labelled %s, but is %s in the file. Select times with t=, not time=.\n",i+1,chl,chr);
      gaopnote (pout);
      break;
    }
  }
  mfcmn.cal365 = calendar;
  gree (v,"timescheck");
}

/* The increment of a time axis is a number of months, tvals[5], or of minutes,
   tvals[6].  28 days or more are meant as months, and 360 or more as years.
   Returns what is wrong with it, or NULL. */

static const char *setincrement (gadouble minutes, gadouble *tvals) {
gadouble days=minutes/1440.0;
  tvals[5] = tvals[6] = 0.0;
  if (!(minutes>=1.0)) return ("are less than a minute apart");
  if (days<28.0) tvals[6] = minutes;
  else if (days<360.0) tvals[5] = (gaint)(days+0.5)/28;
  else if (days<360.0*INT_MAX/12) tvals[5] = 12.0*floor(floor(days+0.5)/360.0);
  else return ("are too far apart");
  return (NULL);
}

/* The date that a number is with its digits: YYYYMMDDHHMMSS, or without what comes
   after the hour */

static void datebydigits (gadouble value, gaint seconds, struct dt *date) {
long long v=(value>0.0 && value<1.0e15) ? (long long)value : 0;
  date->ns = 0;
  date->mn = 0;
  if (seconds) {
    date->mn = (v/100)%100;
    v = v/10000;
  }
  date->hr = v%100;
  date->dy = (v/100)%100;
  date->mo = (v/10000)%100;
  date->yr = v/1000000;
  if (!seconds) return;
  if (date->yr<1 || date->yr==9999) date->yr = 1;      /* a mean year */
  if (date->mo<1) date->mo = 1;
  if (date->dy<1) date->dy = 1;
}

/* A number that is meant as a whole one, such as the 59.99999 minutes of an hour in
   single precision, or as it is */

static gadouble whole (gadouble v) {
gadouble near=floor(v+0.5);
  return (fabs(v-near)<1.0e-3 ? near : v);
}

static void setdate (const struct dt *date, gadouble *tvals) {
  tvals[0] = date->yr;
  tvals[1] = date->mo;
  tvals[2] = date->dy;
  tvals[3] = date->hr;
  tvals[4] = date->mn;
}

/* The increment in some unit of time */

static const char *incrementbyunit (gadouble step, const char *unit, gadouble *tvals) {
gadouble minutes=unitratio(unit,"minutes");
  tvals[5] = tvals[6] = 0.0;
  if (!strncmp(unit,"month",5) || !strncmp(unit,"common_year/12",14) || !strncmp(unit,"common_years/12",15)) tvals[5] = whole(step);
  else if (fabs(unitratio(unit,"year")-1.0)<=1.0e-8) tvals[5] = whole(12.0*step);
  else if (minutes==0.0) return ("have units that are not known");
  else return (setincrement(whole(minutes*step),tvals));
  return (tvals[5]>=1.0 ? NULL : "are less than a month apart, in months or years");
}

/* Times in units that udunits knows, such as "hours since 2000-01-01" */

static const char *timesbyunit (struct sdf *s, const char *said, const gadouble *v, gadouble *tvals) {
char *units=(char *)galloc(strlen(said)+strlen(DFLTORIGIN)+1,"timeunits"),*since;
const char *wrong=NULL;
struct dt date;
utUnit unit;

  if (units==NULL) return ("take more memory than there is");
  strcpy (units,said);
  if (!strstr(units," since ")) strcat (units,DFLTORIGIN);
  utIni (&unit);
  if (utScan(units,&unit)) wrong = "have units that are not known";
  else if (dateof(s->pfi,v[0],&unit,units,&date)) wrong = "are no dates";
  else {
    setdate (&date,tvals);
    if (s->pfi->dnum[TINDEX]>1) {
      since = strstr(units," since ");
      *since = '\0';
      wrong = incrementbyunit(v[1]-v[0],units,tvals);
      *since = ' ';
      if (!wrong) checktimes (s,&unit,units,tvals);
    }
  }
  utFree (&unit);
  gree (units,"timeunits");
  return (wrong);
}

/* Times that are written as dates.  The increment is in the attribute delta_t, as
   0000-00-01 00:00:00, or it is the difference of the first two dates. */

static const char *timesbydigits (struct sdf *s, gaint seconds, const gadouble *v, gadouble *tvals) {
struct dt date,next,step={0};

  datebydigits (v[0],seconds,&date);
  if (date.mo<1 || date.mo>12 || date.dy<1 || date.dy>31 || date.hr>23 || date.mn>59) return ("are no dates");
  setdate (&date,tvals);
  if (s->pfi->dnum[TINDEX]<2) return (NULL);
  if (sscanf(atttext(s->pfi,s->coord[TINDEX],"delta_t"),"%4d%*c%2d%*c%2d%*c%2d%*c%2d",
             &step.yr,&step.mo,&step.dy,&step.hr,&step.mn)>=3) {
    if (step.yr<=0 && step.mo<=0) return (setincrement(step.dy*1440.0+step.hr*60.0+step.mn,tvals));
    tvals[5] = step.yr*12.0+step.mo;
    tvals[6] = 0.0;
    return (NULL);
  }
  datebydigits (v[1],seconds,&next);
  if (next.mo<1 || next.mo>12 || next.dy<1 || next.dy>31 || next.hr>23 || next.mn>59) return ("are no dates");
  return (setincrement((gadouble)timdif(&date,&next,0),tvals));
}

/* How long are the steps of a dimension with such a name: month, nmonths, or DAY?
   Returns 0 if it does not tell; months or minutes gets the length. */

static const char *stepbyname (const char *name, gadouble *months, gadouble *minutes) {
static const struct {const char *word,*said; gadouble months,minutes;} steps[] = {{"month","1-month",1.0,0.0},
  {"mon","1-month",1.0,0.0},{"year","1-year",12.0,0.0},{"day","1-day",0.0,1440.0},{"hour","1-hour",0.0,60.0}};
size_t i,n;
  if ((*name=='n' || *name=='N') && name[1]) {
    name++;
    if (*name=='_') name++;
  }
  for (i=0; i<sizeof(steps)/sizeof(steps[0]); i++) {
    n = strlen(steps[i].word);
    if (strncasecmp(name,steps[i].word,n) || (name[n] && strcasecmp(name+n,"s"))) continue;
    *months = steps[i].months;
    *minutes = steps[i].minutes;
    return (steps[i].said);
  }
  return (NULL);
}

/* Times that GrADS can't take from the file: T counts the steps, with the labels
   that bpopen gives them, or by the name of the dimension.  dim is their dimension;
   without one there is one time. */

static gaint counttimes (struct gafile *pfi, const struct sdfdim *dim, const char *wrong) {
const char *step=NULL;
  if (ganotimes(pfi)) {
    gaprnt (0,"gadsdf: memory allocation failed for dummy time coordinate info.\n");
    return (1);
  }
  if (dim==NULL) {
    gaprnt (2,"SDF file has no discernable time coordinate -- using default values.\n");
    return (0);
  }
  if (dim->size>1) pfi->dnum[TINDEX] = dim->size;
  pfi->grvals[TINDEX][0] = 2000.0;
  if (!wrong) step = stepbyname(dim->name,pfi->grvals[TINDEX]+5,pfi->grvals[TINDEX]+6);
  if (wrong) snprintf (pout,1255,"Warning: the times in this file %s",wrong);
  else snprintf (pout,1255,"SDF file has no time values for dimension %.60s",dim->name);
  gaopnote (pout);
  snprintf (pout,1255," -- T counts its steps, 1 to %d, labelled in %s intervals from 00Z01JAN2000.\n",pfi->dnum[TINDEX],
            step ? step : "1-minute");
  gaopnote (pout);
  return (0);
}

/* The dimension that counts the times of a file without a variable for them: one
   with such a name, else the one that can grow, or NULL */

static const struct sdfdim *timedim (const struct sdf *s) {
const struct sdfdim *dim;
struct gavar *coord;
gaint i;

  dim = usualdim(s->pfi,TINDEX,&coord);
#if USENETCDF==1
  if (dim==NULL && s->pfi->ncflg==1 && nc_inq_unlimdim(s->pfi->ncid,&i)==NC_NOERR) dim = dimwithid(s->pfi,i);
#endif
  for (i=XINDEX; dim && i<=ZINDEX; i++) if (dim->id==s->dimid[i]) dim = NULL;
  return (dim);
}

static gaint sdftimes (struct sdf *s) {
struct gafile *pfi=s->pfi;
struct gavar *coord;
const char *units,*wrong;
gadouble v[2],*tvals;
gaint rc;

  if (!s->xdf->axis[TINDEX].known) {
    coord = s->coord[TINDEX];
    if (coord==NULL) {
      if (counttimes(pfi,dimwithid(pfi,s->dimid[TINDEX]),NULL)) return (1);
    }
    else {
      rc = sdfcalendar(pfi,coord);
      if (rc<0) return (1);
      if (rc==1) pfi->calendar = 1;
      if (axislength(s,TINDEX) || readvalues(pfi,coord,0,pfi->dnum[TINDEX]>1 ? 2 : 1,v)) return (1);
      tvals = (gadouble *)galloc(8*sizeof(gadouble),"tvals");
      if (tvals==NULL) {
        gaprnt (0,"Error finding storage to define time coordinate in SDF file.\n");
        return (1);
      }
      tvals[5] = 0.0;
      tvals[6] = 1.0;              /* what a single time gets means nothing */
      tvals[7] = -999.9;
      units = atttext(pfi,coord,"units");
      if (*units=='\0') wrong = "have no units";
      else if (!strncasecmp(units,"yyyy",4)) wrong = timesbydigits(s,1,v,tvals);
      else if (!strcmp(units,"YYMMDDHH")) wrong = timesbydigits(s,0,v,tvals);
      else wrong = timesbyunit(s,units,v,tvals);
      if (wrong) {
        gree (tvals,"tvals");
        if (counttimes(pfi,dimwithid(pfi,coord->vardimids[0]),wrong)) return (1);
      }
      else {
        pfi->grvals[TINDEX] = pfi->abvals[TINDEX] = tvals;
        pfi->linear[TINDEX] = 1;
      }
    }
  }
  return (0);
}


/* ---- ensembles ---- */

/* The next number of an attribute that has them with commas in between.  Returns
   where to go on, or NULL if there is none. */

static const char *attnum (const char *pos, gaint *val) {
  while (*pos==' ') pos++;
  pos = intprs((char *)pos,val);
  if (pos==NULL) return (NULL);
  while (*pos==' ') pos++;
  return (*pos==',' ? pos+1 : pos);
}

/* The members.  Attributes that GrADS writes have their names, how many times
   each of them has, and which is the first of these.  A file without the dimension
   has one member.  If the descriptor has all of it, the file needs no variable. */

static gaint sdfmembers (struct sdf *s) {
struct gafile *pfi=s->pfi;
const struct sdfdim *dim=dimwithid(pfi,s->dimid[EINDEX]);
const char *names,*lengths,*first;
struct gaens *ens;
gaint i,haslengths,hasfirst;
size_t len;

  if (dim && !s->xdf->axis[EINDEX].known) {
    if (s->coord[EINDEX]==NULL) {
      pfi->dnum[EINDEX] = dim->size;
      snprintf (pout,1255,"E counts the members of dimension %.60s, 1 to %d.\n",dim->name,dim->size);
      gaopnote (pout);
    }
    else if (axislength(s,EINDEX)) return (1);
    if (pfi->ens1) gree(pfi->ens1,"ens4");             /* that of a template so far */
    pfi->ens1 = NULL;
  }
  if (pfi->ens1==NULL) {
    if (dim==NULL) pfi->dnum[EINDEX] = 1;
    if (gamembers(pfi)) {
      gaprnt (0,"gadsdf: memory allocation failed for E axis values\n");
      return (1);
    }
  }
  names = (s->coord[EINDEX] && !s->xdf->members) ? textof(findatt(pfi,"ens","grads_name")) : "";
  lengths = s->coord[EINDEX] ? textof(findatt(pfi,"ens","grads_length")) : "";
  first = s->coord[EINDEX] ? textof(findatt(pfi,"ens","grads_tinit")) : "";
  haslengths = (*lengths!='\0');
  hasfirst = (*first!='\0');
  for (i=0; i<pfi->dnum[EINDEX]; i++) {
    ens = pfi->ens1+i;
    if (*names) {
      while (*names==' ') names++;
      len = strcspn(names,",");
      ens->name = gakeep(names,len);
      names += len;
      if (*names==',') names++;
    }
    ens->length = pfi->dnum[TINDEX];
    ens->gt = 1;
    if (haslengths && (lengths=attnum(lengths,&(ens->length)))==NULL) {
      gaprntf (0,"gadsdf: grads_length has no number for ensemble member %d\n",i+1);
      return (1);
    }
    if (hasfirst && (first=attnum(first,&(ens->gt)))==NULL) {
      gaprntf (0,"gadsdf: grads_tinit has no number for ensemble member %d\n",i+1);
      return (1);
    }
    gr2t (pfi->grvals[TINDEX],(gadouble)ens->gt,&(ens->tinit));
  }
  return (0);
}


/* ---- dimensions with other names ---- */

/* What the name of a dimension tells of its axis: nx, ROW, lat_dim, and nlevs are X,
   Y, Y, and Z.  Returns -1 if it tells nothing. */

static gaint namedfor (const char *name) {
static const char *const words[5][24] = {
  {"x","lon","longitude","long","col","column","i","westeast","eastwest","easting","xc","xt","xh","xrho","xirho","gridxt",
   "xlon","rlon","im",NULL},
  {"y","lat","latitude","row","j","southnorth","northsouth","northing","yc","yt","yh","yrho","etarho","gridyt","ylat",
   "rlat","jm",NULL},
  {"z","lev","level","lay","layer","k","height","altitude","depth","plev","pressure","isobaric","sigma","bottomtop","srho",
   "pfull","zc","zt","zh","km",NULL},
  {"t","time","step","tstep","timestep","month","mon","day","hour","year","minute","date","record","frame",NULL},
  {"ens","ensemble","member","realization","realisation","number",NULL}};
char word[64];
gaint i,j,n=0,axis;

  for (i=0; name[i] && n<62; i++) if (isalpha((unsigned char)name[i])) word[n++] = (char)tolower((unsigned char)name[i]);
  word[n] = '\0';
  if (n>3 && !strcmp(word+n-3,"dim")) word[n-=3] = '\0';
  for (i=0; i<2; i++) {                      /* as it is, and without the n of nx */
    if (i==1 && word[0]!='n') break;
    for (axis=0; axis<5; axis++) {
      for (j=0; words[axis][j]; j++) {
        n = strlen(words[axis][j]);
        if (!strncmp(word+i,words[axis][j],n) && (word[i+n]=='\0' || (n>1 && !strcmp(word+i+n,"s")))) return (axis);
      }
    }
  }
  return (-1);
}

/* Does a variable have numbers, and not texts or what is made of others? */

static gaint isnumeric (const struct gafile *pfi, const struct gavar *pvar) {
#if USENETCDF==1
  if (pfi->ncflg==1) {
    nc_type type;
    return (nc_inq_vartype(pvar->ncgrp ? pvar->ncgrp : pfi->ncid,pvar->ncvid,&type)==NC_NOERR && type!=NC_CHAR && type>0 && type<12);
  }
#endif
#if USEHDF==1
  if (pfi->ncflg==2) {
    int32 sizes[H4_MAX_VAR_DIMS],id=SDselect(pfi->sdid,pvar->sdvid),rank,type,natts;
    char name[H4_MAX_NC_NAME+1];
    gaint is;
    if (id==FAIL) return (0);
    is = (SDgetinfo(id,name,&rank,sizes,&type,&natts)!=FAIL && type!=DFNT_CHAR8 && type!=DFNT_UCHAR8);
    SDendaccess (id);
    return (is);
  }
#endif
  return (0);
}

/* Has it a dimension twice, as a table of n by n?  GrADS can't take a point of both. */

static gaint istwice (const struct gavar *pvar) {
gaint i,j;
  for (i=1; i<pvar->nvardims; i++) for (j=0; j<i; j++) if (pvar->vardimids[i]==pvar->vardimids[j]) return (1);
  return (0);
}

/* Does it have the edges of grid boxes, by the usual names of a dimension for them? */

static gaint isedges (const struct gafile *pfi, const struct gavar *pvar) {
static const char *const names[] = {"bnds","nbnds","bnd","nbnd","bounds","nbounds","nv","nvertex","nvertices","vertices",
  "corners","hist_interval",NULL};
const struct sdfdim *dim;
gaint i,j;
  for (i=0; i<pvar->nvardims; i++) {
    dim = dimwithid(pfi,pvar->vardimids[i]);
    for (j=0; dim && names[j]; j++) if (!strcasecmp(dim->name,names[j])) return (1);
  }
  return (0);
}

/* How many numbers has each variable that is data?  What has the edges of grid boxes is
   none, nor are texts and the values of dimensions.  Returns 1 if there is no memory. */

static gaint datasizes (struct sdf *s) {
struct gafile *pfi=s->pfi;
const struct sdfdim *dim;
const struct gaattr *attr;
struct gavar *pvar;
gaint i,j;
  s->size = (gadouble *)galloc((size_t)(pfi->vnum+1)*sizeof(gadouble),"datasizes");
  if (s->size==NULL) return (1);
  for (i=0; i<pfi->vnum; i++) {
    pvar = pfi->pvar1+i;
    s->size[i] = (pvar->nvardims<1 || iscoordinate(pfi,pvar) || istwice(pvar) || isedges(pfi,pvar) || !isnumeric(pfi,pvar)) ? 0.0 : 1.0;
    for (j=0; j<pvar->nvardims && s->size[i]>0.0; j++) {
      dim = dimwithid(pfi,pvar->vardimids[j]);
      s->size[i] = dim ? s->size[i]*dim->size : 0.0;
    }
  }
  for (attr=pfi->attr; attr; attr=attr->next) {
    if (strcasecmp(attr->name,"bounds") && strcasecmp(attr->name,"climatology")) continue;
    pvar = findvar(pfi,textof(attr));
    if (pvar) s->size[pvar-pfi->pvar1] = 0.0;
  }
  return (0);
}

/* How many of its dimensions are longer than one */

static gaint rankof (const struct gafile *pfi, const struct gavar *pvar) {
const struct sdfdim *dim;
gaint i,rank=0;
  for (i=0; i<pvar->nvardims; i++) {
    dim = dimwithid(pfi,pvar->vardimids[i]);
    if (dim && dim->size>1) rank++;
  }
  return (rank);
}

/* Which axis has a dimension?  Returns -1 for none. */

static gaint axisof (const gaint *dimid, gaint id) {
gaint i;
  for (i=0; i<5; i++) if (dimid[i]==id) return (i);
  return (-1);
}

/* Have all dimensions of a variable an axis? */

static gaint hasaxes (const gaint *dimid, const struct gavar *pvar) {
gaint i;
  for (i=0; i<pvar->nvardims; i++) if (axisof(dimid,pvar->vardimids[i])<0) return (0);
  return (1);
}

/* Can an axis have a dimension: is it the one found for it, or are both still without
   another?  An axis with values, or one of the descriptor, gets nothing here. */

static gaint canhave (const struct sdf *s, gaint axis, gaint id) {
  if (s->coord[axis] || s->xdf->axis[axis].given || s->xdf->axis[axis].known) return (0);
  if (s->dimid[axis]>=0) return (s->dimid[axis]==id);
  return (axisof(s->dimid,id)<0 && dimwithid(s->pfi,id)!=NULL);
}

/* Is a variable one with longitudes, latitudes, levels, or times, by its attributes
   (how is 0) or by its name (1)?  Its dimension has another name.  Levels are also known
   by a unit of length and a name that begins like that of a height (2), such as zlev,
   and by a unit of pressure (3).  But height(nt) are no levels. */

static gaint hasvaluesof (struct sdf *s, const struct gavar *pvar, gaint axis, gaint how) {
static const char *const names[4][10] = {{"lon","longitude","lons","longitudes","long","xlong","nav_lon","x",NULL},
  {"lat","latitude","lats","latitudes","xlat","nav_lat","y",NULL},
  {"lev","level","levels","plev","height","altitude","depth","pressure","z",NULL},{"time","times","t",NULL}};
static const char *const heights[] = {"z","h","alt","dep","lev",NULL};
const char *units=atttext(s->pfi,pvar,"units");
gadouble tohpa;
gaint i;
  if (axis==ZINDEX && how>0) {
    i = namedfor(dimwithid(s->pfi,pvar->vardimids[0])->name);
    if (i>=0 && i!=ZINDEX) return (0);
  }
  if (how==1) {
    if (axis==TINDEX && *units && !ist(s->pfi,pvar)) return (0);           /* t can be a temperature */
    for (i=0; names[axis][i]; i++) if (!strcasecmp(pvar->longnm,names[axis][i])) return (1);
    return (0);
  }
  if (how>1) {
    if (!isz(s->pfi,pvar,&tohpa)) return (0);
    return (how==3 ? tohpa!=0.0 : beginsany(pvar->longnm,heights) && unitratio(units,"feet")!=0.0);
  }
  if (axis<ZINDEX) return (isxy(s->pfi,pvar,axis));
  if (axis==ZINDEX) return (hasaxis(s->pfi,pvar,'Z') || *atttext(s->pfi,pvar,"positive")!='\0');
  return (strstr(units," since ")!=NULL);
}

/* Do numbers get larger all the way, or smaller?  Longitudes may go on after 360 or
   after 180, and are made to do so. */

static gaint inorder (gadouble *vals, gaint n, gaint lon) {
gaint i;
  for (i=0; i<n; i++) if (!isfinite(vals[i])) return (0);
  if (lon) for (i=1; i<n; i++) {
    if (fabs(vals[i-1])<=720.0 && fabs(vals[i])<=720.0) {
      while (vals[i]<vals[i-1]-180.0) vals[i] += 360.0;
      while (vals[i]>vals[i-1]+180.0) vals[i] -= 360.0;
    }
  }
  for (i=1; i<n; i++) if (vals[i]==vals[i-1] || (vals[i]>vals[i-1])!=(vals[1]>vals[0])) return (0);
  return (1);
}

/* An axis gets the values of a variable: vals, or if that is NULL what it has */

static void takevalues (struct sdf *s, gaint axis, struct gavar *pvar, gaint id, gadouble *vals) {
  s->coord[axis] = pvar;
  s->dimid[axis] = id;
  if (axis<ZINDEX) s->vals[axis] = vals;
  snprintf (pout,1255,"%c has the values of the variable %.60s, for dimension %.60s.\n","XYZT"[axis],pvar->longnm,
            dimwithid(s->pfi,id)->name);
  gaopnote (pout);
}

/* The variable with the values of an axis can have another name than the dimension:
   lon(nlon).  Data has to have the dimension.  Longitudes and latitudes for the same
   dimension are a list of places, and neither they nor the heights there are an axis. */

static void valuesbyvariable (struct sdf *s, gaint axis) {
struct gafile *pfi=s->pfi;
struct gavar *pvar;
gadouble *vals;
gaint how,i,j,k,id,n,used;

  for (how=0; how<(axis==ZINDEX ? 4 : 2); how++) for (i=0; i<pfi->vnum; i++) {
    pvar = pfi->pvar1+i;
    if (pvar->nvardims!=1 || !canhave(s,axis,pvar->vardimids[0]) || !hasvaluesof(s,pvar,axis,how) || !isnumeric(pfi,pvar)) continue;
    if (findatt(pfi,pvar->longnm,"scale_factor") || findatt(pfi,pvar->longnm,"add_offset")) continue;
    id = pvar->vardimids[0];
    used = 0;
    for (j=0; j<pfi->vnum && used>=0; j++) {
      if (j==i) continue;
      for (k=0; k<pfi->pvar1[j].nvardims && pfi->pvar1[j].vardimids[k]!=id; k++);
      if (k==pfi->pvar1[j].nvardims) continue;
      for (k=0; k<2 && axis<TINDEX && pfi->pvar1[j].nvardims==1; k++) {
        if (k!=axis && (hasvaluesof(s,pfi->pvar1+j,k,0) || hasvaluesof(s,pfi->pvar1+j,k,1))) used = -1;
      }
      if (used>=0 && s->size[j]>0.0) used = 1;
    }
    if (used<1) continue;
    n = dimwithid(pfi,id)->size;
    if (n<1) continue;
    vals = (gadouble *)galloc((size_t)n*sizeof(gadouble),"dimvals");
    if (vals==NULL) return;
    if (readvalues(pfi,pvar,0,n,vals) || !inorder(vals,n,axis==XINDEX)) {
      gree (vals,"dimvals");
      continue;
    }
    if (axis>=ZINDEX) {
      gree (vals,"dimvals");
      vals = NULL;
      if (axis==ZINDEX) isz (pfi,pvar,&(s->tohpa));
    }
    takevalues (s,axis,pvar,id,vals);
    s->size[i] = 0.0;
    return;
  }
}

/* Longitudes and latitudes for each point of a grid, lon(ny,nx).  If each row has the
   same longitudes, and each column the same latitudes, they are those of the axes.
   Else the grid is curved or turned: X and Y count then, but it is known which is which. */

static gaint sameineach (struct gafile *pfi, const struct gavar *pvar, gaint along, gaint across, gaint n, gaint m, gadouble *vals) {
gadouble *more=(gadouble *)galloc((size_t)n*sizeof(gadouble),"dimvals"),most=0.0,fuzz;
gaint i,k,rc;
  if (more==NULL) return (0);
  rc = readalong(pfi,pvar,along,0,n,across,0,vals);
  for (i=0; i<n && !rc; i++) if (fabs(vals[i])>most) most = fabs(vals[i]);
  fuzz = 4.0e-7*most+(n>1 && !rc ? 0.01*fabs(vals[n-1]-vals[0])/(n-1) : 0.0);
  for (k=1; k<4 && !rc; k++) {               /* the last, the middle, and one more */
    rc = readalong(pfi,pvar,along,0,n,across,k==1 ? m-1 : (k==2 ? m/2 : m/3),more);
    for (i=0; i<n && !rc; i++) if (!(fabs(more[i]-vals[i])<=fuzz)) rc = 1;
  }
  gree (more,"dimvals");
  return (!rc);
}

static void valuesbypoint (struct sdf *s) {
struct gafile *pfi=s->pfi;
struct gavar *lon=NULL,*lat=NULL,*pvar;
gadouble *xv,*yv;
gaint how,i,k,n,x,y,nx,ny,turned;

  if (s->coord[XINDEX] || s->coord[YINDEX]) return;
  for (how=0; how<2 && !(lon && lat); how++) {
    for (i=0, lon=lat=NULL; i<pfi->vnum && !(lon && lat); i++) {
      pvar = pfi->pvar1+i;
      if (pvar->nvardims<2 || pvar->nvardims>4 || !isnumeric(pfi,pvar) || isedges(pfi,pvar)) continue;
      if (lon==NULL && hasvaluesof(s,pvar,XINDEX,how)) lon = pvar;
      else if (lat==NULL && hasvaluesof(s,pvar,YINDEX,how)) lat = pvar;
    }
  }
  if (lon==NULL || lat==NULL || lon->nvardims!=lat->nvardims) return;
  n = lon->nvardims;
  for (i=0; i<n; i++) if (lon->vardimids[i]!=lat->vardimids[i] || dimwithid(pfi,lon->vardimids[i])==NULL) return;
  if (findatt(pfi,lon->longnm,"scale_factor") || findatt(pfi,lat->longnm,"scale_factor")) return;

  x = n-1;
  y = n-2;
  turned = !(canhave(s,XINDEX,lon->vardimids[x]) && canhave(s,YINDEX,lon->vardimids[y]));
  for (k=turned; k<2; k++) {
    if (k==1) {                              /* the other way around, lon(nx,ny) */
      x = n-2;
      y = n-1;
    }
    if (!canhave(s,XINDEX,lon->vardimids[x]) || !canhave(s,YINDEX,lon->vardimids[y])) continue;
    nx = dimwithid(pfi,lon->vardimids[x])->size;
    ny = dimwithid(pfi,lon->vardimids[y])->size;
    if (nx<2 || ny<2) return;
    xv = (gadouble *)galloc((size_t)nx*sizeof(gadouble),"dimvals");
    yv = (gadouble *)galloc((size_t)ny*sizeof(gadouble),"dimvals");
    if (xv && yv && sameineach(pfi,lon,x,y,nx,ny,xv) && sameineach(pfi,lat,y,x,ny,nx,yv) &&
        inorder(xv,nx,1) && inorder(yv,ny,0)) {
      takevalues (s,XINDEX,lon,lon->vardimids[x],xv);
      takevalues (s,YINDEX,lat,lat->vardimids[y],yv);
      s->size[lon-pfi->pvar1] = s->size[lat-pfi->pvar1] = 0.0;
      return;
    }
    if (xv) gree (xv,"dimvals");
    if (yv) gree (yv,"dimvals");
  }
  if (turned) {
    x = n-2;
    y = n-1;
  } else {
    x = n-1;
    y = n-2;
  }
  if (!canhave(s,XINDEX,lon->vardimids[x]) || !canhave(s,YINDEX,lon->vardimids[y])) return;
  s->dimid[XINDEX] = lon->vardimids[x];
  s->dimid[YINDEX] = lon->vardimids[y];
  snprintf (pout,1255,"The grid is curved or turned: %.60s and %.60s differ from point to point, and are no axes.\n",
            lon->longnm,lat->longnm);
  gaopnote (pout);
}

/* Give the dimensions of a variable that have no axis one that is free: first by their
   names, then by their places, of which the last is X and those before it are Y, Z, T,
   and E.  Returns 1 if that is not possible for all of them. */

static gaint placedims (const struct sdf *s, const struct gavar *pvar, const gaint *closed, gaint *dimid) {
gaint i,axis;
  for (i=0; i<pvar->nvardims; i++) {
    if (axisof(dimid,pvar->vardimids[i])>=0) continue;
    axis = namedfor(dimwithid(s->pfi,pvar->vardimids[i])->name);
    if (axis>=0 && dimid[axis]<0 && closed[axis]<2) dimid[axis] = pvar->vardimids[i];
  }
  for (i=pvar->nvardims-1; i>=0; i--) {
    if (axisof(dimid,pvar->vardimids[i])>=0) continue;
    for (axis=0; axis<5 && (dimid[axis]>=0 || closed[axis]); axis++);
    if (axis==5) return (1);
    dimid[axis] = pvar->vardimids[i];
  }
  return (0);
}

/* Where nothing tells the axes of the main variables, their dimensions get those that
   are left, and count.  The main ones are those with the most numbers.  Files that open
   anyhow stay as they are: X and Y are only given where no variable has two dimensions
   yet, and nothing is where the largest variable can be plotted. */

static void dimsbyplace (struct sdf *s) {
struct gafile *pfi=s->pfi;
struct gavar *pvar;
gaint i,j,axis,best=0,openrank=0,trial[5],found[5],closed[5];
gadouble most=0.0,total,besttotal=0.0;

  for (i=0; i<pfi->vnum; i++) {
    pvar = pfi->pvar1+i;
    if (s->size[i]==0.0 || !hasaxes(s->dimid,pvar)) continue;
    if (s->size[i]>most) most = s->size[i];
    if (rankof(pfi,pvar)>openrank) openrank = rankof(pfi,pvar);
  }
  for (axis=0; axis<5; axis++) {             /* 1: only by its name, 2: not at all */
    closed[axis] = 0;
    if (axis<ZINDEX && openrank>1) closed[axis] = 2;
    if (axis==EINDEX && most>0.0) closed[axis] = 1;
    if (s->xdf->axis[axis].given || s->xdf->axis[axis].known || (axis==TINDEX && pfi->tmplat)) closed[axis] = 2;
  }
  for (i=0; i<pfi->vnum; i++) {
    pvar = pfi->pvar1+i;
    if (s->size[i]<=most) continue;
    for (j=0; j<i; j++) {                    /* the same as one before */
      if (s->size[j]==s->size[i] && pfi->pvar1[j].nvardims==pvar->nvardims &&
          !memcmp(pfi->pvar1[j].vardimids,pvar->vardimids,pvar->nvardims*sizeof(gaint))) break;
    }
    if (j<i) continue;
    memcpy (trial,s->dimid,sizeof(trial));
    if (placedims(s,pvar,closed,trial)) continue;
    for (j=0, total=0.0; j<pfi->vnum; j++) if (s->size[j]>0.0 && hasaxes(trial,pfi->pvar1+j)) total += s->size[j];
    if (total>besttotal) {
      besttotal = total;
      best = 1;
      memcpy (found,trial,sizeof(found));
    }
  }
  if (best) memcpy (s->dimid,found,sizeof(found));
}

/* Find the variable with the values of an axis, and its dimension, by what the
   descriptor and the file say, and by the usual names.  Returns 1, after a message, if
   the file has not got what the descriptor names. */

static gaint findaxis (struct sdf *s, gaint axis) {
const struct sdfdim *bare=NULL;
struct gavar *coord=NULL;

  if (s->xdf->axis[axis].known) {
    if (axis==EINDEX && s->xdf->axis[axis].name) s->coord[axis] = findvar(s->pfi,s->xdf->axis[axis].name);
    return (finddim(s,axis,NULL));
  }
  if (findvalues(s,axis)) return (1);
  if (s->xdf->axis[axis].given) return (finddim(s,axis,NULL));
  if (s->coord[axis]==NULL && axis==TINDEX) bare = timedim(s);
  if (s->coord[axis]==NULL && axis<TINDEX) {
    bare = usualdim(s->pfi,axis,&coord);
    if (axis==ZINDEX && bare && (bare->id==s->dimid[XINDEX] || bare->id==s->dimid[YINDEX])) bare = NULL;
    if (bare) s->coord[axis] = coord;
  }
  return (finddim(s,axis,bare));
}

/* All axes: what is said, then what variables with other names have, and what is left
   by the places of the dimensions */

static gaint sdfdims (struct sdf *s) {
gaint axis,i;
  for (axis=0; axis<5; axis++) if (findaxis(s,axis)) return (1);
  for (i=0; i<s->pfi->vnum && (hasaxes(s->dimid,s->pfi->pvar1+i) || iscoordinate(s->pfi,s->pfi->pvar1+i)); i++);
  if (i==s->pfi->vnum && s->coord[XINDEX] && s->coord[YINDEX]) return (0);        /* there is nothing to look for */
  if (datasizes(s)) {
    gaprnt (0,"gadsdf: Memory allocation error\n");
    return (1);
  }
  valuesbyvariable (s,XINDEX);
  valuesbyvariable (s,YINDEX);
  valuesbyvariable (s,TINDEX);               /* before Z: a pressure can be that of each time */
  valuesbyvariable (s,ZINDEX);
  valuesbypoint (s);
  dimsbyplace (s);
  return (0);
}


/* ---- the rest ---- */

/* An attribute that is a single number */

static gaint attnumber (const struct gaattr *attr, gadouble *v) {
  if (attr->len!=1) return (0);
  if      (attr->nctype==3) *v = *(short *)(attr->value);
  else if (attr->nctype==4) *v = *(long *)(attr->value);
  else if (attr->nctype==5) *v = *(gafloat *)(attr->value);
  else if (attr->nctype==6) *v = *(gadouble *)(attr->value);
  else return (0);
  return (1);
}

/* Keep the name of the first of two attributes that any variable has, by which
   gaio.c finds that of each variable.  Returns the attribute, or NULL. */

static struct gaattr *attname (struct gafile *pfi, const char *name, const char *other, char **kept) {
struct gaattr *attr=findatt(pfi,"ALL",name);
  if (attr==NULL && other) attr = findatt(pfi,"ALL",other);
  if (attr==NULL) return (NULL);
  *kept = (char *)galloc(strlen(attr->name)+1,"attname");
  if (*kept==NULL) return (NULL);
  strcpy (*kept,attr->name);
  return (attr);
}

/* The title, what stands for missing values, and how numbers are packed */

static void sdfgeneral (struct sdf *s) {
struct gafile *pfi=s->pfi;
struct gaattr *attr,*other;

  if (!s->xdf->title) getstr (pfi->title,(char *)textof(findatt(pfi,"global","title")),sizeof(pfi->title)-1);
  if (!s->xdf->undef) {
    attr = attname(pfi,"missing_value",NULL,&(pfi->undefattr));
    other = attname(pfi,"_FillValue",NULL,attr ? &(pfi->undefattr2) : &(pfi->undefattr));
    pfi->undefattrflg = (attr!=NULL)+(other!=NULL);
    if (!(attr && attnumber(attr,&(pfi->undef))) && !(other && attnumber(other,&(pfi->undef)))) {
      pfi->undef = 9.96921e+36;    /* what NetCDF has for floats */
    }
  }
  attr = attname(pfi,"scale_factor","slope",&(pfi->scattr));
  other = attname(pfi,"add_offset","intercept",&(pfi->ofattr));
  pfi->packflg = attr ? (other ? 2 : 1) : (other ? 3 : 0);
}

/* Is a variable data on the grid, with no other dimensions than those of the axes?
   Then units gets the axis of each. */

static gaint isdata (const struct sdf *s, struct gavar *pvar) {
gaint i,axis;
  if (pvar->nvardims<1 || iscoordinate(s->pfi,pvar) || istwice(pvar)) return (0);
  for (i=0; i<5; i++) if (s->coord[i]==pvar) return (0);
  pvar->levels = 0;
  for (i=0; i<pvar->nvardims; i++) {
    for (axis=0; axis<5 && pvar->vardimids[i]!=s->dimid[axis]; axis++);
    if (axis==5) return (0);
    pvar->units[i] = -100-axis;
    if (axis==ZINDEX) pvar->levels = s->pfi->dnum[ZINDEX];
  }
  return (1);
}

/* There is nothing to plot: say what the file has instead */

static void saywhatthereis (struct sdf *s) {
struct gafile *pfi=s->pfi;
const struct sdfdim *dim;
struct gavar *pvar;
gaint i,j,shown=0;
size_t len;

  for (i=0; i<pfi->vnum && shown<5; i++) {
    pvar = pfi->pvar1+i;
    snprintf (pout,1255,"  %.200s(",pvar->longnm);
    for (j=0; j<pvar->nvardims && (len=strlen(pout))<1000; j++) {
      dim = dimwithid(pfi,pvar->vardimids[j]);
      snprintf (pout+len,1255-len,"%s%.60s=%d",j ? "," : "",dim ? dim->name : "?",dim ? dim->size : 0);
    }
    strcat (pout,!isnumeric(pfi,pvar) ? ") is a text\n" : ")\n");
    if (shown==0) gaprnt (0,"  It has:\n");
    gaprnt (0,pout);
    shown++;
  }
  if (i<pfi->vnum) gaprntf (0,"  and %d more\n",pfi->vnum-i);
}

/* Of all variables in the file keep those that are data on the grid: all of them,
   or those that the descriptor lists, with the names that it gives them */

static gaint sdfvariables (struct sdf *s) {
static const char *const own[3][2] = {{"lon","lons"},{"lat","lats"},{"lev","levs"}};       /* what GrADS calls the axes */
struct gafile *pfi=s->pfi;
struct gavar *pvar;
const char *said;
gaint i,j,n=0;

  for (i=0; i<pfi->vnum && !isdata(s,pfi->pvar1+i); i++);
  if (i==pfi->vnum) {
    gaprnt (0,"gadsdf: SDF file does not have any non-coordinate variables.\n");
    saywhatthereis (s);
    return (1);
  }
  for (i=0; i<pfi->vnum; i++) {
    pvar = pfi->pvar1+i;
    if (!isdata(s,pvar)) continue;
    if (s->xdf->vars<0) {
      for (j=0, said=pvar->longnm; j<3; j++) {
        if (!strcasecmp(pvar->longnm,own[j][0]) && !findvar(pfi,own[j][1])) said = own[j][1];
      }
      gavarname (pvar,said,strlen(said));
    }
    else {
      for (j=0; j<s->xdf->vars && strcmp(pvar->longnm,s->xdf->var[j].longnm); j++);
      if (j==s->xdf->vars) continue;
      pvar->abbrv = s->xdf->var[j].abbrv;
      pvar->was = s->xdf->var[j].was;
    }
    said = atttext(pfi,pvar,"long_name");
    if (*said=='\0') said = atttext(pfi,pvar,"standard_name");
    pvar->varnm = *said ? gakeep(said,strlen(said)) : pvar->longnm;
    pvar->isdvar = 1;
    pvar->ncvid = pvar->sdvid = -999;        /* so that gaio.c reads their missing values */
    if (n<i) pfi->pvar1[n] = *pvar;
    n++;
  }
  for (i=0; i<5; i++) s->coord[i] = NULL;    /* these are not there any more */
  pfi->vnum = n;
  if (n==0) gaprnt (0,"gadsdf: SDF file does not have any non-coordinate variables.\n");
  return (n==0);
}

/* GrADS has one calendar for every open file.  It is set as soon as that of the
   file is known, since the arithmetic with times after it needs it. */

static gaint setcalendar (const struct gafile *pfi) {
  if (mfcmn.cal365<0 || mfcmn.cal365==pfi->calendar) {
    mfcmn.cal365 = pfi->calendar;
    return (0);
  }
  gaprntf (0,"SDF Error: this file uses the %s calendar, but the open files use the %s one.\n",
           pfi->calendar ? "365-day" : "standard",mfcmn.cal365 ? "365-day" : "standard");
  gaprnt (0,"  GrADS has one calendar at a time; close the open files first.\n");
  return (1);
}

/* Which file has which time was found out before the members of an ensemble and the
   calendar were known */

static gaint sdftemplates (const struct sdf *s) {
struct gafile *pfi=s->pfi;
  if (!pfi->tmplat || (s->dimid[EINDEX]<0 && !pfi->calendar)) return (0);
  return (gatemplates(pfi));
}

/* Room for a row */

static gaint sdfbuffers (struct gafile *pfi) {
gadouble size=(gadouble)pfi->dnum[XINDEX]*pfi->dnum[YINDEX];
  pfi->gsiz = size>INT_MAX ? INT_MAX : (gaint)size;
  if (pfi->cachesize==-1L) {       /* enough for a global grid of 8-byte numbers */
    pfi->cachesize = 8.0*size<(gadouble)LONG_MAX ? (long)(8.0*size) : LONG_MAX;
  }
  pfi->rbuf = (gadouble *)galloc((size_t)pfi->dnum[XINDEX]*sizeof(gadouble),"rbuf");
  pfi->ubuf = (char *)galloc((size_t)pfi->dnum[XINDEX],"ubuf");
  if (pfi->rbuf && pfi->ubuf) return (0);
  gaprnt (0,"gadsdf: Memory allocation error\n");
  return (1);
}

/* Complete a gafile with what the file tells of itself.  Returns 1, after a message,
   if it can not be used. */

static gaint gadsdf (struct gafile *pfi, const struct xdf *xdf) {
static gaint unitsread=0;
struct sdf s;
char *name;
gaint i,rc;

#if USENETCDF==1
  ncopts = NC_VERBOSE;             /* errors are told, and do not end the program */
#endif
  if (!unitsread) {
    name = gxgnam("udunits.dat");
    if (name && utInit(name)) {
      gaprnt (0,"gadsdf: UDUNITS package initialization failure.\n");
      return (1);
    }
    unitsread = 1;
  }

  memset (&s,0,sizeof(s));
  s.pfi = pfi;
  s.xdf = xdf;
  for (i=0; i<5; i++) s.dimid[i] = -1;
  if (openfirst(pfi)) return (1);
  rc = 0;
#if (USENETCDF==1 && HAVENETCDF4==1)
  if (pfi->ncflg==1) rc = findgroup(pfi);
#endif
  if (!rc) rc = readmetadata(pfi);
  if (!rc) {
    sdfgeneral (&s);
    rc = (sdfdims(&s) || sdfaxis(&s,XINDEX) || sdfaxis(&s,YINDEX));
  }
  if (!rc) {
    saycartesian (&s);
    rc = (sdfaxis(&s,ZINDEX) || sdftimes(&s) || setcalendar(pfi) || sdfmembers(&s) || sdftemplates(&s) ||
          sdfvariables(&s) || sdfbuffers(pfi));
  }
  for (i=0; i<2; i++) if (s.vals[i]) gree (s.vals[i],"dimvals");
  if (s.size) gree (s.size,"datasizes");
  if (rc) closesdf (pfi);
  else if (pfi->calendar==1) gaopnote ("The time axis uses the 365-day calendar.\n");
  return (rc);
}


/* ---- sdfopen and xdfopen ---- */

/* Read what the file tells of itself, and put it on the list of open files */

static gaint sdfopened (struct gafile *pfi, struct xdf *xdf, struct gacmn *pcm) {
#if USEHDF==1
struct dt first;
char *name=NULL;
gaint flag;
  if (pfi->tmplat) {
    gr2t (pfi->grvals[TINDEX],1.0,&first);
    name = gafndt(pfi->name,&first,&first,pfi->abvals[TINDEX],pfi->pchsub1,pfi->ens1,1,1,&flag);
  }
  if (Hishdf(name ? name : pfi->name)==1) pfi->ncflg = 2;
  if (name) gree(name,"f49");
#endif
  if (gadsdf(pfi,xdf)) return (1);
  gaaddfile (pfi,pcm);
  gaprntf (2,"SDF file %s is open as file %i\n",pfi->name,pcm->fnum);
  if (pcm->fnum==1) gafirstdims (pfi,pcm,0);
  if (pfi->pa2mb) gaprnt (1,"Notice: Z coordinate pressure values have been converted from Pa to mb\n");
  gaopnotes (pfi);
  return (0);
}

/* A new gafile for the file or the descriptor that args names, which is NetCDF
   if nothing else turns up */

static struct gafile *newsdf (const char *args, const char *command) {
struct gafile *pfi=getpfi();
  gaopnotes (NULL);
  if (pfi==NULL) {
    gaprntf (0,"%s: Memory Allocation Error (getpfi failed)\n",command);
    return (NULL);
  }
  getwrd (pfi->dnam,args,sizeof(pfi->dnam)-1);
  pfi->ncflg = 1;
  return (pfi);
}

gaint gasdfopen (char *args, struct gacmn *pcm) {
struct gafile *pfi=newsdf(args,"sdfopen");
struct xdf nothing;
  if (pfi==NULL) return (1);
  getwrd (pfi->name,args,sizeof(pfi->name)-1);
#if (USENETCDF==1 && HAVENETCDF4==1)
  splitgroup (pfi);
#endif
  pfi->sdfopener = 1;
  gaprntf (2,"Scanning self-describing file:  %s\n",pfi->name);
  gaxdfinit (&nothing);
  if (sdfopened(pfi,&nothing,pcm)) {
    frepfi (pfi,0);
    return (1);
  }
  return (0);
}

gaint gaxdfopen (char *args, struct gacmn *pcm) {
struct gafile *pfi=newsdf(args,"xdfopen");
struct xdf xdf;
char *name;
gaint rc;
  if (pfi==NULL) return (1);
  pfi->sdfopener = 2;
  gaprntf (2,"Scanning Descriptor File:  %s\n",pfi->dnam);
  gaxdfinit (&xdf);
  name = strdup(pfi->dnam);
  rc = (name==NULL || gadxdf(name,pfi,&xdf));
  free (name);
  if (!rc) {
    rc = sdfopened(pfi,&xdf,pcm);
    if (rc) gaprntf (0,"SDF Descriptor file %s was not successfully opened & parsed.\n",pfi->dnam);
  }
  if (rc) frepfi (pfi,0);
  gaxdffree (&xdf);
  return (rc);
}

#endif
