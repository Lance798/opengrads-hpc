/*

    Copyright (C) 2026 Aaron Hsieh <b08209006@ntu.edu.tw>
    All Rights Reserved.

    Added in 2026 as part of opengrads-hpc, a fork of OpenGrADS.

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; using version 2 of the License.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, see file COPYING.

*/
/*
 * ADIOS2 BP5 gridded-data backend for OpenGrADS.
 *
 * Added in 2026 for optional ADIOS2 BP5 support. This file is part of
 * OpenGrADS and is distributed under GNU GPL version 2 with the rest of the
 * program; see COPYING. ADIOS2 is an optional, separately distributed
 * dependency. See THIRD_PARTY_NOTICES.md before distributing linked binaries.
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include <adios2_c.h>

#include "grads.h"
#include "gaomp.h"
#include "gatime.h"

#define GA_ADIOS_MAX_DIMS 8

static char pout[1256];

struct gaadios_state {
  adios2_adios *adios;
  adios2_io *io;
  adios2_engine *engine;
  size_t maxsteps;   /* most ADIOS2 steps of any variable without a T dimension */
  gaint failed;      /* a read failed: the dataset has to be opened anew */
  gadouble pace;     /* seconds that a value has taken to read, 0 before any was; the slowest */
  gadouble rate;     /* and a writer block, the last time that was measured */
};

/* The index of a BP5 dataset tells where the data of each step begin in the
   data files. A model writes the data first and the index last, but a copy
   made while it runs, or a full disk, leaves an index that promises more than
   the data files hold. ADIOS2 waits for such data, for good if the dataset was
   never closed. */

struct gaadios_index {
  size_t steps;            /* in the index */
  size_t complete;         /* those whose data are there for certain */
  gaint doubtful;          /* data that the index promises may be missing */
  gaint cut;               /* the index itself ends in the middle of a record */
};

static uint64_t gaadios_number (const unsigned char *at) {
  uint64_t value;
  memcpy(&value,at,sizeof(value));
  return value;
}

/* 0 if the index was read, else nothing is known about the dataset */

static gaint gaadios_read_index (const char *path, struct gaadios_index *info) {
  static const gaint one=1;
  char name[4400];
  struct stat status;
  unsigned char *data=NULL;
  const unsigned char *map=NULL,*rec;
  uint64_t *begin=NULL,*last=NULL,*size=NULL,writers=0,files=0,length,flushes,value,w,f,k;
  size_t bytes,pos;
  gaint rc=1,short_step;
  FILE *file;

  memset(info,0,sizeof(*info));
  snprintf(name,sizeof(name),"%s/md.idx",path);
  if (*(const char *)&one!=1 || (file = fopen(name,"rb"))==NULL) return 1;
  if (fstat(fileno(file),&status) || status.st_size<0 || status.st_size>1024L*1024*1024) goto done;
  bytes = (size_t)status.st_size;
  if (bytes==0) { rc = 0; goto done; }                   /* nothing written yet */
  if (bytes<64 || (data = (unsigned char *)malloc(bytes))==NULL ||
      fread(data,1,bytes,file)!=bytes) goto done;
  if (data[36]!=0 || data[37]!=5) goto done;             /* byte order, BP version */

  for (pos=64; pos+9<=bytes; pos+=length) {
    rec = data+pos+9;
    length = gaadios_number(data+pos+1);
    if (length>bytes-pos-9) { info->cut = 1; break; }
    if (data[pos]=='w') {                                /* which file each process writes to */
      if (length<24) goto done;
      writers = gaadios_number(rec);
      files = gaadios_number(rec+16);
      if (writers<1 || writers>length/8-3 || files<1 || files>writers) goto done;
      map = rec+24;
      free(begin); free(last); free(size);
      begin = calloc(files,sizeof(*begin));
      last = calloc(files,sizeof(*last));
      size = calloc(files,sizeof(*size));
      if (!begin || !last || !size) goto done;
      for (f=0; f<files; f++) {
        snprintf(name,sizeof(name),"%s/data.%lu",path,(unsigned long)f);
        size[f] = stat(name,&status) || status.st_size<0 ? 0 : (uint64_t)status.st_size;
      }
    }
    else if (data[pos]=='s') {                           /* a step */
      if (map==NULL || length<24) goto done;
      flushes = gaadios_number(rec+16);
      if (flushes>length || (3+(2*flushes+1)*writers)*8>length) goto done;
      for (f=0; f<files; f++) { last[f] = begin[f]; begin[f] = UINT64_MAX; }
      short_step = 0;
      for (w=0; w<writers; w++) {
        f = gaadios_number(map+8*w);
        if (f>=files) goto done;
        rec = data+pos+9+24+8*w*(2*flushes+1);
        for (k=0; k<flushes; k++, rec+=16) {
          value = gaadios_number(rec);
          if (value<begin[f]) begin[f] = value;
          if (value+gaadios_number(rec+8)>size[f]) short_step = 1;
        }
        value = gaadios_number(rec);
        if (value<begin[f]) begin[f] = value;
      }
      /* The step before ends where this one begins. The end of the last step
         is not known: one that is shorter than the step before is doubtful. */
      for (f=0; f<files; f++) {
        if (begin[f]==UINT64_MAX) begin[f] = last[f];
        if (begin[f]>size[f]) short_step = 1;
      }
      if (!short_step && info->complete==info->steps) info->complete = info->steps+1;
      if (info->steps>0 && short_step && info->complete==info->steps) {
        for (f=0; f<files; f++) if (begin[f]>size[f]) break;
        if (f<files) info->complete--;                   /* the end of the step before is missing */
      }
      info->steps++;
    }
    length += 9;
  }
  for (f=0; f<files && begin && info->steps>0; f++) {
    if (info->complete<info->steps || size[f]<=begin[f] ||
        (info->steps>1 && size[f]-begin[f]<begin[f]-last[f])) info->doubtful = 1;
  }
  rc = 0;
done:
  fclose(file);
  free(data); free(begin); free(last); free(size);
  return rc;
}

/* Open a dataset for reading. Reads through "stdio" report an error where the
   data end, instead of waiting for more. */

static adios2_engine *gaadios_engine (adios2_io *io, const char *path, gaint note) {
  struct gaadios_index info;
  size_t transport;

  if (!gaadios_read_index(path,&info)) {
    if (info.steps==0 || info.cut) {
      gaprntf (0,info.cut ? "BP5 Open Error: the index of %.1100s is cut short\n" :
                                    "BP5 Open Error: %.1100s has no time steps yet\n",path);
      return NULL;
    }
    if (info.doubtful) {
      if (adios2_add_transport(&transport,io,"File")!=adios2_error_none ||
          adios2_set_transport_parameter(io,transport,"library","stdio")!=adios2_error_none) return NULL;
      if (note && info.complete<info.steps) {
        snprintf(pout,1255,"Warning: the data files hold %lu of the %lu time steps in the index of %.900s\n",
                 (unsigned long)info.complete,(unsigned long)info.steps,path);
        gaopnote(pout);
      }
    }
  }
  return adios2_open(io,path,adios2_mode_readRandomAccess);
}

struct gaadios_meta_var {
  const char *name;
  const char *alias;     /* its name in GrADS */
  const char *was;       /* the one up to version 1.0.17 */
  adios2_type type;
  size_t rank;
  size_t shape[GA_ADIOS_MAX_DIMS];
  size_t steps;
  char description[161];
  gaint included;
  gaint scalar;          /* a global value: one number per step */
  const char *dims;      /* the descriptor's dimension list */
  size_t levels;         /* the descriptor's level count */
};

/* Names a time coordinate goes by; they are axes, never fields */
static const char *gaadios_time_names[] = {
  "time", "coordinates/time", "Time", "TIME", "times", NULL
};


static const char *gaadios_varname (struct gavar *pvar) {
  if (pvar->longnm[0] != '\0') return pvar->longnm;
  return pvar->abbrv;
}

static gaint gaadios_rank (struct gavar *pvar) {
  return pvar->nh5vardims;
}

static gaint gaadios_numeric_type (adios2_type type) {
  return (type==adios2_type_float ||
          type==adios2_type_double ||
          type==adios2_type_int8_t ||
          type==adios2_type_int16_t ||
          type==adios2_type_int32_t ||
          type==adios2_type_int64_t ||
          type==adios2_type_uint8_t ||
          type==adios2_type_uint16_t ||
          type==adios2_type_uint32_t ||
          type==adios2_type_uint64_t ||
          type==adios2_type_long_double);
}

static size_t gaadios_type_size (adios2_type type) {
  if (type==adios2_type_float) return sizeof(float);
  if (type==adios2_type_double) return sizeof(double);
  if (type==adios2_type_int8_t) return sizeof(int8_t);
  if (type==adios2_type_int16_t) return sizeof(int16_t);
  if (type==adios2_type_int32_t) return sizeof(int32_t);
  if (type==adios2_type_int64_t) return sizeof(int64_t);
  if (type==adios2_type_uint8_t) return sizeof(uint8_t);
  if (type==adios2_type_uint16_t) return sizeof(uint16_t);
  if (type==adios2_type_uint32_t) return sizeof(uint32_t);
  if (type==adios2_type_uint64_t) return sizeof(uint64_t);
  if (type==adios2_type_long_double) return sizeof(long double);
  return 0;
}

static gadouble gaadios_value (void *data, adios2_type type, size_t i) {
  if (type==adios2_type_float) return (gadouble)((float *)data)[i];
  if (type==adios2_type_double) return (gadouble)((double *)data)[i];
  if (type==adios2_type_int8_t) return (gadouble)((int8_t *)data)[i];
  if (type==adios2_type_int16_t) return (gadouble)((int16_t *)data)[i];
  if (type==adios2_type_int32_t) return (gadouble)((int32_t *)data)[i];
  if (type==adios2_type_int64_t) return (gadouble)((int64_t *)data)[i];
  if (type==adios2_type_uint8_t) return (gadouble)((uint8_t *)data)[i];
  if (type==adios2_type_uint16_t) return (gadouble)((uint16_t *)data)[i];
  if (type==adios2_type_uint32_t) return (gadouble)((uint32_t *)data)[i];
  if (type==adios2_type_uint64_t) return (gadouble)((uint64_t *)data)[i];
  if (type==adios2_type_long_double) return (gadouble)((long double *)data)[i];
  return 0.0;
}

/* ADIOS2's C interface copies a text attribute whole, and has no call that
   tells how long it is. It can be no longer than the metadata it came from,
   so that is how much room it gets; gaadios_measure_text looks it up. */
static size_t gaadios_text_room = 0;

static void gaadios_measure_text(const char *pathname) {
  DIR *directory;
  struct dirent *entry;
  struct stat status;
  char name[4096];

  gaadios_text_room = 0;
  directory = opendir(pathname);
  if (!directory) return;
  while ((entry=readdir(directory))!=NULL) {
    if (strncmp(entry->d_name,"md",2) && strncmp(entry->d_name,"mmd",3)) continue;
    if (snprintf(name,sizeof(name),"%s/%s",pathname,entry->d_name)<(int)sizeof(name) &&
        stat(name,&status)==0 && S_ISREG(status.st_mode))
      gaadios_text_room += (size_t)status.st_size;
  }
  closedir(directory);
  if (gaadios_text_room) gaadios_text_room += 4096;
}

static gaint gaadios_string_attribute(adios2_io *io,
                                      const char *variable_name,
                                      const char *attribute_name,
                                      char *value, size_t value_size) {
  adios2_attribute *attribute;
  adios2_bool is_value;
  adios2_type type;
  size_t elements;
  char *whole;

  if (!value || value_size<2) return 0;
  if (variable_name)
    attribute = adios2_inquire_variable_attribute(io,attribute_name,
                                                   variable_name,"/");
  else
    attribute = adios2_inquire_attribute(io,attribute_name);
  if (!attribute ||
      adios2_attribute_type(&type,attribute)!=adios2_error_none ||
      type!=adios2_type_string ||
      adios2_attribute_is_value(&is_value,attribute)!=adios2_error_none ||
      is_value!=adios2_true) return 0;

  value[0] = '\0';
  if (!gaadios_text_room || (whole=(char *)calloc(gaadios_text_room,1))==NULL)
    return 0;
  elements = 0;
  if (adios2_attribute_data(whole,&elements,attribute)!=adios2_error_none ||
      elements!=1) {
    free(whole);
    return 0;
  }
  whole[gaadios_text_room-1] = '\0';
  snprintf(value,value_size,"%s",whole);
  free(whole);
  return 1;
}

static gaint gaadios_numeric_attribute(adios2_io *io,
                                       const char *variable_name,
                                       const char *attribute_name,
                                       gadouble *value) {
  adios2_attribute *attribute;
  adios2_bool is_value;
  adios2_type type;
  unsigned char native[sizeof(long double)];
  size_t elements;

  attribute = adios2_inquire_variable_attribute(io,attribute_name,
                                                 variable_name,"/");
  if (!attribute ||
      adios2_attribute_type(&type,attribute)!=adios2_error_none ||
      !gaadios_numeric_type(type) ||
      adios2_attribute_is_value(&is_value,attribute)!=adios2_error_none ||
      is_value!=adios2_true || gaadios_type_size(type)>sizeof(native)) return 0;

  memset(native,0,sizeof(native));
  elements = 0;
  if (adios2_attribute_data(native,&elements,attribute)!=adios2_error_none ||
      elements!=1) return 0;
  *value = gaadios_value(native,type,0);
  return 1;
}

static void gaadios_clean_text(char *text) {
  size_t source, target;
  gaint pending_space;

  target = 0;
  pending_space = 0;
  for (source=0;text[source];source++) {
    if (isspace((unsigned char)text[source]) ||
        !isprint((unsigned char)text[source])) {
      if (target) pending_space = 1;
    }
    else {
      if (pending_space && target<160) text[target++] = ' ';
      pending_space = 0;
      if (target<160) text[target++] = text[source];
    }
  }
  while (target && text[target-1]==' ') target--;
  text[target] = '\0';
}

static void gaadios_make_description(adios2_io *io,
                                     struct gaadios_meta_var *variable) {
  static const char *names[] = {"long_name", "description", "standard_name", NULL};
  char text[4096], units[4096];
  size_t i, used;

  text[0] = '\0';
  for (i=0;names[i];i++) {
    if (gaadios_string_attribute(io,variable->name,names[i],text,
                                 sizeof(text))) break;
  }
  gaadios_clean_text(text);
  if (!text[0]) snprintf(text,sizeof(text),"ADIOS2 variable %s",variable->alias);

  units[0] = '\0';
  if (gaadios_string_attribute(io,variable->name,"units",units,sizeof(units)))
    gaadios_clean_text(units);
  snprintf(variable->description,sizeof(variable->description),"%.160s",text);
  used = strlen(variable->description);
  if (units[0] && used<157)
    snprintf(variable->description+used,sizeof(variable->description)-used,
             " [%.150s]",units);
}

/* The values a variable treats as missing: its two undef values, each with
   GrADS's usual fuzzy tolerance, plus NaN and infinity. */
struct gaadios_missing {
  gadouble low, high, low2, high2;
};

static void gaadios_missing_bounds(struct gavar *pvar, struct gaadios_missing *m) {
  gadouble tolerance;

  tolerance = dequal(pvar->undef,0.0,1.0e-8)==0 ?
              1.0e-5 : fabs(pvar->undef/EPSILON);
  m->low = pvar->undef-tolerance;
  m->high = pvar->undef+tolerance;
  tolerance = dequal(pvar->undef2,0.0,1.0e-8)==0 ?
              1.0e-5 : fabs(pvar->undef2/EPSILON);
  m->low2 = pvar->undef2-tolerance;
  m->high2 = pvar->undef2+tolerance;
}

static inline gaint gaadios_missing_test(const struct gaadios_missing *m,
                                         gadouble value) {
  if (isnan(value) || isinf(value)) return 1;
  if (value>=m->low && value<=m->high) return 1;
  if (value>=m->low2 && value<=m->high2) return 1;
  return 0;
}

static gaint gaadios_is_missing(struct gafile *pfi, struct gavar *pvar,
                                gadouble value) {
  struct gaadios_missing m;

  gaadios_missing_bounds(pvar,&m);
  (void)pfi;
  return gaadios_missing_test(&m,value);
}

static gaint gaadios_expected_size (struct gafile *pfi, struct gavar *pvar,
                                    gadouble unit) {
  if (pfi->ppflag==GA_CUBED_SPHERE) {
    if (unit==GA_FACE_DIM) return 6;
    if (unit==-100 || unit==-101) return pfi->ppisiz;
  }
  if (unit==-100) return pfi->dnum[0];
  if (unit==-101) return pfi->dnum[1];
  if (unit==-102) return pvar->levels;
  if (unit==-103) return pfi->dnum[3];
  if (unit==-104) return pfi->dnum[4];
  return -1;
}

/* Return 1 when the requested T index is currently readable, 0 when the
   descriptor declares a future time that has not been written yet, and -1
   when ADIOS2 metadata cannot be queried. Return 2 for a variable written
   once in a dataset with more steps, such as terrain or a reference
   profile: it holds for every time, and its one step is the one to read. */
static gaint gaadios_time_available (struct gafile *pfi, struct gavar *pvar,
                                     adios2_variable *variable, gaint t) {
  struct gaadios_state *state;
  adios2_shapeid shapeid;
  size_t shape[GA_ADIOS_MAX_DIMS], steps;
  gaint i, rank;

  if (t<1) return 0;
  if (adios2_variable_shapeid(&shapeid,variable)!=adios2_error_none) return -1;
  rank = gaadios_rank(pvar);
  if (shapeid!=adios2_shapeid_global_value) {
    for (i=0;i<rank;i++) {
      if (pvar->units[i]==-103) {
        if (adios2_variable_shape(shape,variable)!=adios2_error_none) return -1;
        return (size_t)t<=shape[i];
      }
    }
  }
  if (adios2_variable_steps(&steps,variable)!=adios2_error_none) return -1;
  if ((size_t)t<=steps) return 1;
  state = (struct gaadios_state *)pfi->adios2;
  if (steps==1 && state && state->maxsteps>1 && t<=pfi->dnum[3]) return 2;
  return 0;
}

static void gaadios_set_undefined (struct gafile *pfi, size_t count,
                                   gadouble *gr, char *gru) {
  size_t i;
  for (i=0;i<count;i++) {
    gr[i] = pfi->undef;
    gru[i] = 0;
  }
}

/* The name that a variable had up to version 1.0.17, with 15 letters at most.
   It still finds the variable. */
static void gaadios_old_alias(struct gaadios_meta_var *vars, size_t current) {
  const char *source, *slash;
  char base[16], candidate[16], tail[16];
  size_t i, j, limit, length;
  gaint suffix, collision;

  source = vars[current].name;
  slash = strrchr(source,'/');
  if (slash && slash[1]) source = slash+1;
  j = 0;
  if (!isalpha((unsigned char)source[0])) base[j++] = 'v';
  for (i=0;source[i] && j<15;i++) {
    if (isalnum((unsigned char)source[i]) || source[i]=='_')
      base[j++] = (char)tolower((unsigned char)source[i]);
  }
  if (j==0) base[j++] = 'v';
  base[j] = '\0';
  snprintf(candidate,sizeof(candidate),"%s",base);

  suffix = 2;
  while (1) {
    collision = 0;
    for (i=0;i<current;i++) {
      if (vars[i].included && !strcmp(candidate,vars[i].was)) {
        collision = 1;
        break;
      }
    }
    if (!collision) break;
    /*
     * Cut the stem to whatever the suffix leaves, rather than to a width
     * guessed from the suffix's size: a guess that is too small gets the
     * suffix trimmed instead, which repeats an earlier candidate and leaves
     * this loop with no way to terminate.
     */
    snprintf(tail,sizeof(tail),"_%d",suffix++);
    length = strlen(tail);
    if (length>sizeof(candidate)-2) length = sizeof(candidate)-2;
    limit = sizeof(candidate)-1-length;
    if (limit>strlen(base)) limit = strlen(base);
    memcpy(candidate,base,limit);
    memcpy(candidate+limit,tail,length);
    candidate[limit+length] = '\0';
  }
  vars[current].was = gakeep(candidate,strlen(candidate));
}

/* A name for a variable: what follows the last slash, in small letters, and
   not the same as that of another one */
static gaint gaadios_make_alias(struct gaadios_meta_var *vars, size_t current) {
  const char *source, *slash;
  char *base;
  size_t i, j, length;
  gaint suffix;

  source = vars[current].name;
  slash = strrchr(source,'/');
  if (slash && slash[1]) source = slash+1;
  base = (char *)galloc(strlen(source)+24,"bpalias");
  if (!base) return 1;
  j = 0;
  if (!isalpha((unsigned char)source[0])) base[j++] = 'v';
  for (i=0;source[i];i++) {
    if (isalnum((unsigned char)source[i]) || source[i]=='_')
      base[j++] = (char)tolower((unsigned char)source[i]);
  }
  length = j;
  base[length] = '\0';
  for (suffix=2; ; suffix++) {
    for (i=0;i<current;i++) if (vars[i].included && !strcmp(base,vars[i].alias)) break;
    if (i==current) break;
    snprintf(base+length,12,"_%d",suffix);
  }
  vars[current].alias = gakeep(base,strlen(base));
  gree(base,"bpalias");
  return 0;
}

/*
 * The synthesized descriptor is parsed by the ordinary GrADS reader, so a BP
 * variable name is usable only when it can be written as the long name of a
 * VARS record: it must fit the longnm field, must not start a record that the
 * parser takes for a comment, and must not contain anything the parser treats
 * as a separator or rewrites (it turns '~' into a space).
 */
static gaint gaadios_usable_name(const char *name) {
  size_t i;

  if (!name || !name[0]) return 0;
  if (strlen(name)>256) return 0;
  if (!isalnum((unsigned char)name[0]) && name[0]!='/') return 0;
  for (i=0;name[i];i++) {
    if (isspace((unsigned char)name[i]) ||
        !isprint((unsigned char)name[i]) ||
        name[i]=='~') return 0;
    if (name[i]=='=' && name[i+1]=='>') return 0;
  }
  return 1;
}

static gaint gaadios_has_bp5_metadata(const char *pathname) {
  char marker[4096];
  struct stat status;

  if (snprintf(marker,sizeof(marker),"%s/md.idx",pathname)>=(int)sizeof(marker))
    return 0;
  return stat(marker,&status)==0 && S_ISREG(status.st_mode);
}

/*
 * Accept either a BP5 directory itself or a directory containing exactly one
 * *.bp child.  The latter is useful for model-output directories such as the
 * RCEMIP fixture, whose actual ADIOS2 dataset is vvm_output.bp.
 */
static gaint gaadios_resolve_path(const char *requested, char *pathname,
                                  size_t pathname_size) {
  DIR *directory;
  struct dirent *entry;
  struct stat status;
  char candidate[4096], match[4096];
  size_t length;
  gaint matches;

  if (stat(requested,&status)!=0 || !S_ISDIR(status.st_mode) ||
      gaadios_has_bp5_metadata(requested)) {
    if (snprintf(pathname,pathname_size,"%s",requested)>=(int)pathname_size)
      return 1;
    return 0;
  }

  directory = opendir(requested);
  if (!directory) return 1;
  matches = 0;
  while ((entry=readdir(directory))!=NULL) {
    length = strlen(entry->d_name);
    if (length<3 || strcmp(entry->d_name+length-3,".bp")) continue;
    if (snprintf(candidate,sizeof(candidate),"%s/%s",requested,entry->d_name)
        >=(int)sizeof(candidate)) continue;
    if (!gaadios_has_bp5_metadata(candidate)) continue;
    matches++;
    snprintf(match,sizeof(match),"%s",candidate);
  }
  closedir(directory);

  if (matches==0) {
    gaprnt(0,"BPOPEN error: directory is not a BP5 dataset and contains no BP5 child\n");
    return 1;
  }
  if (matches>1) {
    gaprnt(0,"BPOPEN error: directory contains multiple BP5 children; specify one explicitly\n");
    return 1;
  }
  if (snprintf(pathname,pathname_size,"%s",match)>=(int)pathname_size) return 1;
  gaprnt(2,"Resolved BP5 dataset: ");
  gaprnt(2,pathname);
  gaprnt(2,"\n");
  return 0;
}

/* Read a 1-D coordinate array. On success *found names the variable used,
   so the caller can look at its attributes. */
static gadouble *gaadios_read_axis(adios2_io *io, adios2_engine *engine,
                                   const char **names, size_t expected,
                                   const char **found) {
  adios2_variable *variable;
  adios2_shapeid shapeid;
  adios2_type type;
  adios2_error error;
  gadouble *values;
  void *native;
  size_t shape[1], start[1], count[1], bytes, i, ndims;

  *found = NULL;
  while (*names) {
    variable = adios2_inquire_variable(io,*names);
    if (variable) break;
    names++;
  }
  if (!*names) return NULL;
  if (adios2_variable_shapeid(&shapeid,variable)!=adios2_error_none ||
      shapeid!=adios2_shapeid_global_array ||
      adios2_variable_type(&type,variable)!=adios2_error_none ||
      !gaadios_numeric_type(type) ||
      adios2_variable_ndims(&ndims,variable)!=adios2_error_none ||
      ndims!=1 ||
      adios2_variable_shape(shape,variable)!=adios2_error_none ||
      shape[0]!=expected) return NULL;

  native = galloc(expected*gaadios_type_size(type),"adios2axisnative");
  values = (gadouble *)galloc(expected*sizeof(gadouble),"adios2axis");
  if (!native || !values) {
    if (native) gree(native,"adios2axisnative");
    if (values) gree(values,"adios2axis");
    return NULL;
  }
  start[0] = 0;
  count[0] = expected;
  error = adios2_set_selection(variable,1,start,count);
  if (error==adios2_error_none)
    error = adios2_set_step_selection(variable,0,1);
  if (error==adios2_error_none)
    error = adios2_get(engine,variable,native,adios2_mode_sync);
  if (error!=adios2_error_none) {
    gree(native,"adios2axisnative");
    gree(values,"adios2axis");
    return NULL;
  }
  bytes = expected;
  for (i=0;i<bytes;i++) values[i] = gaadios_value(native,type,i);
  gree(native,"adios2axisnative");
  *found = *names;
  return values;
}

/*
 * GrADS has no Cartesian horizontal axes: X and Y are longitude and latitude
 * in degrees, and area weighting, the spherical derivatives (hdivg, hcurl), and
 * map drawing all assume it. A descriptor for a Cartesian model therefore
 * writes X and Y as small degree offsets on GrADS's own sphere, centred on 0
 * so that cos(latitude) stays 1 across the domain. A descriptor-free open does
 * the same, so it behaves like that descriptor rather than like metres read as
 * degrees.
 *
 * The radius is the 6.37e6 m GrADS uses internally. With it, the functions
 * that turn degrees back into distance recover the original grid spacing.
 */
#define GA_ADIOS_EARTH_RADIUS 6.37e6

/* Metres per unit when a coordinate's units attribute names a length, or 0. */
static gadouble gaadios_length_unit(adios2_io *io, const char *name) {
  char units[4096];
  size_t i;

  if (!name || !gaadios_string_attribute(io,name,"units",units,sizeof(units)))
    return 0.0;
  gaadios_clean_text(units);
  for (i=0;units[i];i++) units[i] = (char)tolower((unsigned char)units[i]);
  if (!strcmp(units,"m") || !strcmp(units,"meter") ||
      !strcmp(units,"meters") || !strcmp(units,"metre") ||
      !strcmp(units,"metres")) return 1.0;
  if (!strcmp(units,"km") || !strcmp(units,"kilometer") ||
      !strcmp(units,"kilometers") || !strcmp(units,"kilometre") ||
      !strcmp(units,"kilometres")) return 1000.0;
  return 0.0;
}

static void gaadios_map_cartesian(gadouble *values, size_t count,
                                  gadouble metres_per_unit) {
  gadouble centre, scale;
  size_t i;

  centre = 0.5*(values[0]+values[count-1]);
  scale = metres_per_unit /
          (GA_ADIOS_EARTH_RADIUS*3.14159265358979323846/180.0);
  for (i=0;i<count;i++) values[i] = (values[i]-centre)*scale;
}

/* Proleptic Gregorian calendar arithmetic on whole days since 1970-01-01. */
static long long gaadios_days_from_civil(long long y, unsigned m, unsigned d) {
  long long era;
  unsigned yoe, doy, doe;

  y -= m<=2;
  era = (y>=0 ? y : y-399)/400;
  yoe = (unsigned)(y-era*400);
  doy = (153*(m>2 ? m-3 : m+9)+2)/5+d-1;
  doe = yoe*365+yoe/4-yoe/100+doy;
  return era*146097+(long long)doe-719468;
}

static void gaadios_civil_from_days(long long z, long long *y,
                                    unsigned *m, unsigned *d) {
  long long era;
  unsigned doe, yoe, doy, mp;

  z += 719468;
  era = (z>=0 ? z : z-146096)/146097;
  doe = (unsigned)(z-era*146097);
  yoe = (doe-doe/1460+doe/36524-doe/146096)/365;
  doy = doe-(365*yoe+yoe/4-yoe/100);
  mp = (5*doy+2)/153;
  *d = doy-(153*mp+2)/5+1;
  *m = mp<10 ? mp+3 : mp-9;
  *y = (long long)yoe+era*400+(*m<=2);
}

/* Parse CF time units, "<unit> since YYYY-MM-DD[ hh:mm[:ss]]", into the
   length of one unit in seconds and the epoch in seconds since 1970. */
static gaint gaadios_parse_time_units(const char *units, gadouble *unit_seconds,
                                      long long *epoch) {
  char word[32];
  const char *s;
  int y, mo, d, h, mi, n;
  double sec;
  size_t i;

  s = units;
  while (*s && isspace((unsigned char)*s)) s++;
  for (i=0; *s && !isspace((unsigned char)*s) && i<sizeof(word)-1; i++, s++)
    word[i] = (char)tolower((unsigned char)*s);
  word[i] = '\0';
  if (!strcmp(word,"seconds") || !strcmp(word,"second") ||
      !strcmp(word,"secs") || !strcmp(word,"sec") || !strcmp(word,"s"))
    *unit_seconds = 1.0;
  else if (!strcmp(word,"minutes") || !strcmp(word,"minute") ||
           !strcmp(word,"mins") || !strcmp(word,"min"))
    *unit_seconds = 60.0;
  else if (!strcmp(word,"hours") || !strcmp(word,"hour") ||
           !strcmp(word,"hrs") || !strcmp(word,"hr") || !strcmp(word,"h"))
    *unit_seconds = 3600.0;
  else if (!strcmp(word,"days") || !strcmp(word,"day") || !strcmp(word,"d"))
    *unit_seconds = 86400.0;
  else return 0;

  while (*s && isspace((unsigned char)*s)) s++;
  if (strncmp(s,"since",5) && strncmp(s,"SINCE",5) && strncmp(s,"Since",5))
    return 0;
  s += 5;
  y = mo = d = h = mi = 0;
  sec = 0.0;
  n = sscanf(s," %d-%d-%d%*[ T]%d:%d:%lf",&y,&mo,&d,&h,&mi,&sec);
  if (n<3 || mo<1 || mo>12 || d<1 || d>31 || h<0 || h>23 || mi<0 || mi>59 ||
      sec<0.0 || sec>=61.0) return 0;
  *epoch = gaadios_days_from_civil(y,(unsigned)mo,(unsigned)d)*86400LL +
           h*3600LL + mi*60LL + (long long)floor(sec+0.5);
  return 1;
}

/*
 * Build a TDEF line from a CF time coordinate: a variable named time (or
 * coordinates/time) holding one value per step, or a 1-D array of them, with
 * units "<unit> since <date>". Returns 1 with the line in tdef, or 0 when the
 * dataset has no usable time coordinate; either way note says what happened,
 * for the message printed after the open.
 */
static gaint gaadios_time_axis(adios2_io *io, adios2_engine *engine,
                               size_t steps, gaint cube, char *tdef, size_t tdef_size,
                               char *note, size_t note_size) {
  static const char *model_names[]={"model_time_s","time",NULL};
  const char **names = cube ? model_names : gaadios_time_names;
  int model=0;
  static const char *months[] = {
    "JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"
  };
  adios2_variable *variable;
  adios2_shapeid shapeid;
  adios2_type type;
  char units[4096], calendar[4096], increment[32];
  const char *name;
  void *native;
  gadouble *values, unit_seconds, interval, minutes, gap;
  long long epoch, start, days, year, count;
  unsigned month, day;
  size_t n, ndims, shape[GA_ADIOS_MAX_DIMS], sel_start[1], sel_count[1], i;
  gaint uneven, rounded, hour, minute;

  native = NULL;
  values = NULL;
  for (i=0; names[i]; i++) {
    variable = adios2_inquire_variable(io,names[i]);
    if (variable) break;
  }
  if (!names[i]) {
    snprintf(note,note_size,
             "No time coordinate found; T counts steps, labelled in 1-minute "
             "intervals from 00Z01JAN2000\n");
    return 0;
  }
  name = names[i];

  units[0]=0;
  gaadios_string_attribute(io,name,"units",units,sizeof(units));
  model=cube && (!strcmp(name,"model_time_s") || !strcasecmp(units,"s") ||
                 !strcasecmp(units,"sec") || !strcasecmp(units,"seconds"));
  if (!model && !gaadios_parse_time_units(units,&unit_seconds,&epoch)) {
    snprintf(note,note_size,
             "Time variable '%.100s' has no units of the form '<unit> since "
             "<date>'; T counts steps, labelled in 1-minute intervals from "
             "00Z01JAN2000\n",name);
    return 0;
  }
  if (gaadios_string_attribute(io,name,"calendar",calendar,sizeof(calendar))) {
    gaadios_clean_text(calendar);
    for (i=0;calendar[i];i++)
      calendar[i] = (char)tolower((unsigned char)calendar[i]);
    if (strcmp(calendar,"standard") && strcmp(calendar,"gregorian") &&
        strcmp(calendar,"proleptic_gregorian")) {
      snprintf(note,note_size,
               "Time variable '%.100s' uses the '%.40s' calendar, which a "
               "descriptor-free open does not handle; T counts steps, labelled "
               "in 1-minute intervals from 00Z01JAN2000\n",name,calendar);
      return 0;
    }
  }

  if (adios2_variable_type(&type,variable)!=adios2_error_none ||
      !gaadios_numeric_type(type) ||
      adios2_variable_shapeid(&shapeid,variable)!=adios2_error_none)
    goto unusable;
  if (shapeid==adios2_shapeid_global_value) {
    if (adios2_variable_steps(&n,variable)!=adios2_error_none) goto unusable;
  }
  else if (shapeid==adios2_shapeid_global_array) {
    if (adios2_variable_ndims(&ndims,variable)!=adios2_error_none ||
        ndims!=1 ||
        adios2_variable_shape(shape,variable)!=adios2_error_none)
      goto unusable;
    n = shape[0];
  }
  else goto unusable;
  if (n==0 || (model && (n!=steps || n>INT_MAX))) goto unusable;
  if (n>steps) n = steps;

  native = galloc(n*gaadios_type_size(type),"adios2timenative");
  values = (gadouble *)galloc(n*sizeof(gadouble),"adios2time");
  if (!native || !values) goto unusable;
  if (shapeid==adios2_shapeid_global_value) {
    if (adios2_set_step_selection(variable,0,n)!=adios2_error_none)
      goto unusable;
  }
  else {
    sel_start[0] = 0;
    sel_count[0] = n;
    if (adios2_set_selection(variable,1,sel_start,sel_count)!=adios2_error_none ||
        adios2_set_step_selection(variable,0,1)!=adios2_error_none)
      goto unusable;
  }
  if (adios2_get(engine,variable,native,adios2_mode_sync)!=adios2_error_none)
    goto unusable;
  for (i=0;i<n;i++) values[i] = gaadios_value(native,type,i);

  if (model) {
    if (gacube_time(tdef,tdef_size,values,n)) {
      snprintf(note,note_size,"Invalid or uneven model_time_s. T counts steps from 00Z01JAN2000 at 1-minute intervals.\n");
      goto fallback;
    }
    snprintf(note,note_size,"T from '%s' in model seconds since 00Z01JAN2000.\n",name);
    gree(native,"adios2timenative");
    gree(values,"adios2time");
    return 1;
  }

  /* A single step has no interval; any increment labels it the same. */
  interval = n>1 ? (values[1]-values[0])*unit_seconds : 60.0;
  if (!(interval>0.0)) {
    snprintf(note,note_size,
             "Time variable '%.100s' does not increase; T counts steps, "
             "labelled in 1-minute intervals from 00Z01JAN2000\n",name);
    goto fallback;
  }
  minutes = interval/60.0;
  if (fabs(minutes-floor(minutes+0.5))>1.0e-6*minutes || minutes<0.5) {
    snprintf(note,note_size,
             "Time variable '%.100s' steps by %g s, which is not a whole number "
             "of minutes and so cannot be a GrADS TDEF increment; T counts "
             "steps, labelled in 1-minute intervals from 00Z01JAN2000\n",
             name,interval);
    goto fallback;
  }
  count = (long long)floor(minutes+0.5);
  uneven = 0;
  for (i=2;i<n;i++) {
    gap = (values[i]-values[i-1])*unit_seconds;
    if (fabs(gap-interval)>1.0e-6*interval) { uneven = 1; break; }
  }

  start = epoch + (long long)floor(values[0]*unit_seconds+0.5);
  rounded = (start%60)!=0;
  start = (long long)floor((double)start/60.0+0.5)*60;
  days = start>=0 ? start/86400 : -((-start+86399)/86400);
  gaadios_civil_from_days(days,&year,&month,&day);
  hour = (gaint)((start-days*86400)/3600);
  minute = (gaint)(((start-days*86400)%3600)/60);

  if (count%1440==0) snprintf(increment,sizeof(increment),"%llddy",count/1440);
  else if (count%60==0) snprintf(increment,sizeof(increment),"%lldhr",count/60);
  else snprintf(increment,sizeof(increment),"%lldmn",count);

  snprintf(tdef,tdef_size,"tdef %lu linear %02d:%02dZ%02u%s%04lld %s",
           (unsigned long)steps,hour,minute,day,months[month-1],year,increment);
  snprintf(note,note_size,
           "T from '%.100s': %lu steps from %02d:%02dZ%02u%s%04lld every %s%s%s\n",
           name,(unsigned long)steps,hour,minute,day,months[month-1],year,
           increment,
           rounded ? "; the first time is rounded to the nearest minute" : "",
           uneven ? "; the steps are NOT evenly spaced, and T is labelled "
                    "with the first interval" : "");
  gree(native,"adios2timenative");
  gree(values,"adios2time");
  return 1;

unusable:
  snprintf(note,note_size,
           "Time variable '%.100s' could not be read as one value per step; T "
           "counts steps, labelled in 1-minute intervals from 00Z01JAN2000\n",
           name);
fallback:
  if (native) gree(native,"adios2timenative");
  if (values) gree(values,"adios2time");
  return 0;
}

static gaint gaadios_axis_is_linear(gadouble *values, size_t count,
                                    gadouble *start, gadouble *increment) {
  gadouble expected, scale, tolerance;
  size_t i;
  if (!values || count<2) return 0;
  *start = values[0];
  *increment = values[1]-values[0];
  scale = fabs(*start)+fabs(*increment)*(gadouble)count+1.0;
  tolerance = scale*1.0e-9;
  for (i=2;i<count;i++) {
    expected = *start + *increment*(gadouble)i;
    if (fabs(values[i]-expected)>tolerance) return 0;
  }
  return 1;
}

static void gaadios_write_axis(FILE *descriptor, const char *dimension,
                               size_t count, gadouble *values) {
  gadouble start, increment;
  size_t i;
  if (!values || count==1) {
    start = values ? values[0] : 1.0;
    fprintf(descriptor,"%sdef %lu linear %.17g 1\n",dimension,
            (unsigned long)count,start);
  }
  else if (gaadios_axis_is_linear(values,count,&start,&increment) &&
           increment>0.0) {
    fprintf(descriptor,"%sdef %lu linear %.17g %.17g\n",dimension,
            (unsigned long)count,start,increment);
  }
  else {
    fprintf(descriptor,"%sdef %lu levels",dimension,(unsigned long)count);
    for (i=0;i<count;i++) {
      if (i && i%8==0) fprintf(descriptor,"\n");
      fprintf(descriptor," %.17g",values[i]);
    }
    fprintf(descriptor,"\n");
  }
}

/* Whether a name is one of the axis coordinates, which are never fields. */
static gaint gaadios_is_axis_name(const char *name, const char **xnames,
                                  const char **ynames, const char **znames) {
  const char **lists[4];
  gaint i, j;

  if (!strncmp(name,"coordinates/",12)) return 1;
  lists[0] = xnames;
  lists[1] = ynames;
  lists[2] = znames;
  lists[3] = gaadios_time_names;
  for (i=0;i<4;i++)
    for (j=0;lists[i][j];j++)
      if (!strcmp(name,lists[i][j])) return 1;
  return 0;
}

/*
 * Scan a BP5 file and synthesize the descriptor metadata in a temporary file.
 * The temporary descriptor is an implementation detail: it is unlinked as
 * soon as gaopen has populated the normal GrADS structures.
 */
gaint gaadios_bpopen(char *args, struct gacmn *pcm) {
  return gaadios_bpopen_view(args,pcm,1,0);
}

/* Detect the face dimension before choosing a Cartesian reference field.
   A non-cube keeps the original 1-D to 3-D discovery rules. */
static gaint gaadios_cube_size(adios2_io *io) {
  const char *coords[]={"lon","lat"};
  size_t shape[3],rank,n=0;
  adios2_shapeid id;
  for (int i=0;i<2;i++) {
    adios2_variable *v=adios2_inquire_variable(io,coords[i]);
    char axes[128]={0};
    if (!v || adios2_variable_shapeid(&id,v) || id!=adios2_shapeid_global_array ||
        adios2_variable_ndims(&rank,v) || rank!=3 || adios2_variable_shape(shape,v) ||
        shape[0]!=6 || !shape[1] || shape[1]!=shape[2] ||
        shape[1]>INT_MAX/6/shape[1] || (i && shape[1]!=n)) return 0;
    gaadios_string_attribute(io,coords[i],"dimensions",axes,sizeof(axes));
    if (*axes && strncmp(axes,"face ",5)) return 0;
    n=shape[1];
  }
  return (gaint)n;
}

gaint gaadios_bpopen_view(char *args, struct gacmn *pcm, gaint map, gaint interfaces) {
  static const char *xnames[] = {
    "coordinates/x", "x", "lon", "longitude", NULL
  };
  static const char *ynames[] = {
    "coordinates/y", "y", "lat", "latitude", NULL
  };
  static const char *znames[] = {
    "coordinates/z_mid", "coordinates/z", "z", "lev", "level", "height", NULL
  };
  adios2_adios *adios;
  adios2_io *io;
  adios2_engine *engine;
  adios2_variable *variable;
  adios2_shapeid shapeid;
  struct gaadios_meta_var *vars;
  char **names;
  char requested[4096], pathname[4096], title[4096];
  char tdefline[256], timenote[512];
  const char *xname, *yname, *zname;
  gadouble xmetres, ymetres;
  gaint havetime;
  char temporary[] = "/tmp/opengrads-bp5-XXXXXX";
  FILE *descriptor;
  gadouble *xvalues, *yvalues, *zvalues;
  size_t name_count, i, j, elements, best_elements, reference;
  size_t xsize, ysize, zsize, steps, included, oned, len;
  char onednames[512];
  gaint matches;
  int fd;
  gaint rc, have_reference,cube;

  adios = NULL;
  io = NULL;
  engine = NULL;
  names = NULL;
  name_count = 0;
  vars = NULL;
  descriptor = NULL;
  xvalues = yvalues = zvalues = NULL;
  title[0] = '\0';
  fd = -1;
  rc = 1;
  getwrd(requested,args,4095);
  if (!requested[0]) {
    gaprnt(0,"BPOPEN error: missing BP5 dataset pathname\n");
    return 1;
  }
  if (wrdlen(args)>4095) {
    gaprnt(0,"BPOPEN error: dataset pathname is too long\n");
    return 1;
  }
  for (i=0;requested[i];i++) {
    if (isspace((unsigned char)requested[i])) {
      gaprnt(0,"BPOPEN error: paths containing whitespace are not supported\n");
      return 1;
    }
  }
  if (gaadios_resolve_path(requested,pathname,sizeof(pathname))) return 1;
  gaadios_measure_text(pathname);

  gaprnt(2,"Scanning BP5 metadata: ");
  gaprnt(2,pathname);
  gaprnt(2,"\n");
  adios = adios2_init_serial();
  if (!adios) goto metadata_error;
  io = adios2_declare_io(adios,"opengrads_bp5_discovery");
  if(io && ga_time_is_worker() &&
     (adios2_set_parameter(io,"Threads","1")!=adios2_error_none ||
      adios2_set_parameter(io,"MetadataThreads","1")!=adios2_error_none))goto metadata_error;
  if (!io) goto metadata_error;
  engine = gaadios_engine(io,pathname,0);
  if (!engine) goto metadata_error;
  names = adios2_available_variables(io,&name_count);
  if (!names || name_count==0) {
    gaprnt(0,"BPOPEN error: BP5 dataset contains no variables\n");
    goto cleanup;
  }
  vars = (struct gaadios_meta_var *)galloc(
      name_count*sizeof(struct gaadios_meta_var),"adios2metadata");
  if (!vars) {
    gaprnt(0,"BPOPEN error: unable to allocate metadata table\n");
    goto cleanup;
  }
  memset(vars,0,name_count*sizeof(struct gaadios_meta_var));

  cube=gaadios_cube_size(io);
  if (!cube && (!map || interfaces)) {
    gaprnt(0,"BPOPEN error: expected a cubed-sphere dataset.\n");
    goto cleanup;
  }
  reference = 0;
  best_elements = 0;
  have_reference = 0;
  for (i=0;i<name_count;i++) {
    vars[i].name = names[i];
    variable = adios2_inquire_variable(io,names[i]);
    if (!variable ||
        adios2_variable_shapeid(&shapeid,variable)!=adios2_error_none ||
        adios2_variable_type(&vars[i].type,variable)!=adios2_error_none ||
        !gaadios_numeric_type(vars[i].type))
      continue;
    if (shapeid==adios2_shapeid_global_value) {
      /* one number per step; a time series when there is more than one */
      adios2_variable_steps(&vars[i].steps,variable);
      vars[i].scalar = 1;
      continue;
    }
    if (shapeid!=adios2_shapeid_global_array ||
        adios2_variable_ndims(&vars[i].rank,variable)!=adios2_error_none ||
        vars[i].rank<1 || vars[i].rank>(cube ? 4 : 3) ||
        adios2_variable_shape(vars[i].shape,variable)!=adios2_error_none) {
      vars[i].rank = 0;
      continue;
    }
    adios2_variable_steps(&vars[i].steps,variable);
    if (cube || vars[i].rank==1) continue;   /* matched to an axis once the grid is known */
    elements = 1;
    for (j=0;j<vars[i].rank;j++) elements *= vars[i].shape[j];
    if (!have_reference ||
        (vars[i].rank==3 && vars[reference].rank!=3) ||
        (vars[i].rank==vars[reference].rank && elements>best_elements)) {
      reference = i;
      best_elements = elements;
      have_reference = 1;
    }
  }
  if (cube) {
    xsize=map ? 4*cube : 4*cube+3;
    ysize=map ? 2*cube+1 : 3*cube+2;
    zsize=0;
  }
  else if (have_reference) {
    xsize = vars[reference].shape[vars[reference].rank-1];
    ysize = vars[reference].shape[vars[reference].rank-2];
    zsize = vars[reference].rank==3 ? vars[reference].shape[0] : 1;
  }
  else {
    /* No 2-D or 3-D field: a column of profiles on a Z coordinate, or time
       series alone. X and Y are single points. */
    xsize = ysize = zsize = 1;
    for (j=0;znames[j];j++) {
      variable = adios2_inquire_variable(io,znames[j]);
      if (variable &&
          adios2_variable_shapeid(&shapeid,variable)==adios2_error_none &&
          shapeid==adios2_shapeid_global_array &&
          adios2_variable_ndims(&elements,variable)==adios2_error_none &&
          elements==1 &&
          adios2_variable_shape(&elements,variable)==adios2_error_none) {
        zsize = elements;
        break;
      }
    }
  }
  steps = 1;
  included = 0;
  oned = 0;
  onednames[0] = '\0';
  for (i=0;i<name_count;i++) {
    if (cube) {
      size_t r=vars[i].rank,*shape=vars[i].shape;
      char axes[128]={0};
      if (r<3 || shape[r-3]!=6 || shape[r-2]!=(size_t)cube ||
          shape[r-1]!=(size_t)cube || (r==4 && (!shape[0] || shape[0]>INT_MAX/sizeof(double)))) continue;
      gaadios_string_attribute(io,names[i],"dimensions",axes,sizeof(axes));
      if (!gacube_field(names[i],axes,r,interfaces)) continue;
      vars[i].included=1;
      vars[i].levels=r==4 ? shape[0] : 0;
      vars[i].dims=r==4 ? "z,f,y,x" : "f,y,x";
      if (vars[i].levels>zsize) zsize=vars[i].levels;
    }
    else if (vars[i].rank==2 &&
        vars[i].shape[0]==ysize && vars[i].shape[1]==xsize) {
      vars[i].included = 1;
      vars[i].dims = "y,x";
      vars[i].levels = 0;
    }
    else if (vars[i].rank==3 &&
             vars[i].shape[0]==zsize && vars[i].shape[1]==ysize &&
             vars[i].shape[2]==xsize) {
      vars[i].included = 1;
      vars[i].dims = "z,y,x";
      vars[i].levels = zsize;
    }
    else if ((vars[i].rank==1 || (vars[i].scalar && vars[i].steps>1)) &&
             !gaadios_is_axis_name(vars[i].name,xnames,ynames,znames)) {
      /* A 1-D field is a profile along whichever axis its length matches,
         and is the same along the others; a global value written every step
         is a time series. A length that fits two axes is left out rather
         than guessed. */
      if (vars[i].scalar) {
        vars[i].dims = "t";
        vars[i].levels = 0;
      }
      else {
        matches = (zsize>1 && vars[i].shape[0]==zsize) +
                  (ysize>1 && vars[i].shape[0]==ysize) +
                  (xsize>1 && vars[i].shape[0]==xsize);
        if (matches>1) {
          gaprntf (1,"BPOPEN warning: skipping '%.200s'; its length %lu fits more than one "
                   "axis, so it needs a descriptor\n",
                   vars[i].name,(unsigned long)vars[i].shape[0]);
          continue;
        }
        if (matches==0) continue;
        if (zsize>1 && vars[i].shape[0]==zsize) {
          vars[i].dims = "z";
          vars[i].levels = zsize;
        }
        else {
          vars[i].dims = (ysize>1 && vars[i].shape[0]==ysize) ? "y" : "x";
          vars[i].levels = 0;
        }
      }
      vars[i].included = 1;
    }
    if (vars[i].included) {
      if (!gaadios_usable_name(vars[i].name)) {
        vars[i].included = 0;
        gaprntf (1,"BPOPEN warning: skipping '%.200s'; its name cannot be written in a descriptor\n",
                 vars[i].name);
        continue;
      }
      if (!cube) gaadios_old_alias(vars,i);
      if (cube && !strcmp(names[i],"W")) vars[i].alias="w_integral";
      else if (gaadios_make_alias(vars,i)) {
        gaprnt(0,"BPOPEN error: Unable to allocate memory for a name\n");
        goto cleanup;
      }
      gaadios_make_description(io,&vars[i]);
      if (vars[i].steps>steps) steps = vars[i].steps;
      included++;
      if (vars[i].rank<2) {
        len = strlen(onednames);
        if (oned<8 && len+strlen(vars[i].alias)+8<sizeof(onednames))
          snprintf(onednames+len,sizeof(onednames)-len,"%s%s(%s)",
                   oned ? ", " : "",vars[i].alias,vars[i].dims);
        oned++;
      }
    }
  }
  if (cube && (!included || (interfaces && !zsize))) {
    gaprnt(0,"BPOPEN error: no matching cubed-sphere fields.\n");
    goto cleanup;
  }
  if (!included) {
    if (have_reference)
      gaprnt(0,"BPOPEN error: no fields match the inferred horizontal grid\n");
    else
      gaprnt(0,"BPOPEN error: no numeric 2-D or 3-D global arrays, profiles on a Z "
               "coordinate, or time series were found\n");
    goto cleanup;
  }

  if (cube) {
    const char *axis[]={interfaces ? "interface" : "level",NULL};
    if (zsize && adios2_inquire_variable(io,axis[0])) {
      zvalues=gaadios_read_axis(io,engine,axis,zsize,&zname);
      if (!zvalues) {
        gaprntf(0,"BPOPEN error: invalid cubed-sphere %s axis.\n",axis[0]);
        goto cleanup;
      }
    }
    if (!zsize) zsize=1;
    adios2_variable *clock=adios2_inquire_variable(io,"model_time_s");
    size_t nt;
    if (clock && !adios2_variable_steps(&nt,clock) && nt>steps) steps=nt;
    if (steps>INT_MAX) goto metadata_error;
  } else {
    xvalues = gaadios_read_axis(io,engine,xnames,xsize,&xname);
    yvalues = gaadios_read_axis(io,engine,ynames,ysize,&yname);
    if (zsize>1) zvalues = gaadios_read_axis(io,engine,znames,zsize,&zname);
  }

  /* Z stays in the dataset's own units, as a descriptor writes it; X and Y
     in a length unit become degrees, as a descriptor for a Cartesian model
     writes them. */
  xmetres = xvalues ? gaadios_length_unit(io,xname) : 0.0;
  ymetres = yvalues ? gaadios_length_unit(io,yname) : 0.0;
  if (xmetres>0.0) gaadios_map_cartesian(xvalues,xsize,xmetres);
  if (ymetres>0.0) gaadios_map_cartesian(yvalues,ysize,ymetres);

  havetime = gaadios_time_axis(io,engine,steps,cube,tdefline,sizeof(tdefline),
                               timenote,sizeof(timenote));

  if (gaadios_string_attribute(io,NULL,"title",title,sizeof(title)))
    gaadios_clean_text(title);
  fd = mkstemp(temporary);
  if (fd<0 || !(descriptor=fdopen(fd,"w"))) {
    gaprnt(0,"BPOPEN error: unable to create temporary metadata descriptor\n");
    if (fd>=0) close(fd);
    fd = -1;
    goto cleanup;
  }
  fd = -1;
  fprintf(descriptor,"dset %s\n",pathname);
  fprintf(descriptor,"dtype bp5\n");
  if (title[0]) fprintf(descriptor,"title %.4000s\n",title);
  else fprintf(descriptor,"title Self-describing ADIOS2 BP5 dataset: %s\n",pathname);
  fprintf(descriptor,"undef -9.99e33 _FillValue missing_value\n");
  if (cube) gacube_axes(descriptor,cube,map,xsize,ysize);
  else {
    gaadios_write_axis(descriptor,"x",xsize,xvalues);
    gaadios_write_axis(descriptor,"y",ysize,yvalues);
  }
  gaadios_write_axis(descriptor,"z",zsize,zvalues);
  if (havetime) fprintf(descriptor,"%s\n",tdefline);
  else fprintf(descriptor,"tdef %lu linear 00z01jan2000 1mn\n",
               (unsigned long)steps);
  fprintf(descriptor,"vars %lu\n",(unsigned long)included);
  for (i=0;i<name_count;i++) {
    if (!vars[i].included) continue;
    fprintf(descriptor,"%s=>%s %lu %s %s\n",
            vars[i].name,vars[i].alias,(unsigned long)vars[i].levels,
            vars[i].dims,vars[i].description);
  }
  fprintf(descriptor,"endvars\n");
  if (fclose(descriptor)!=0) {
    descriptor = NULL;
    gaprnt(0,"BPOPEN error: unable to finish temporary metadata descriptor\n");
    goto cleanup;
  }
  descriptor = NULL;

  adios2_close(engine);
  engine = NULL;
  adios2_finalize(adios);
  adios = NULL;
  gaopcounts (!cube && !xvalues && xsize>1,!cube && !yvalues && ysize>1);
  rc = gaopen(temporary,pcm);
  gaopcounts (0,0);
  if (!rc) {
    struct gafile *opened;
    size_t n;
    opened = pcm->pfi1;
    while (opened && opened->pforw) opened = opened->pforw;
    if (opened) {
      snprintf(opened->dnam,sizeof(opened->dnam),"BP5 metadata: %.4081s",pathname);
      opened->sdfopener=3;
      for (i=n=0;i<name_count;i++) {
        if (vars[i].included && n<(size_t)opened->vnum) opened->pvar1[n++].was = vars[i].was;
      }
    }
    gaprntf (2,"BP5 dataset opened without a descriptor: %lu fields, %lux%lux%lu, %lu steps\n",
             (unsigned long)included,(unsigned long)xsize,(unsigned long)ysize,
             (unsigned long)zsize,(unsigned long)steps);
    if (!cube && !xvalues && xsize>1) gaprntf (2,"No values for X -- X counts grid points, 1 to %lu\n",(unsigned long)xsize);
    if (!cube && !yvalues && ysize>1) gaprntf (2,"No values for Y -- Y counts grid points, 1 to %lu\n",(unsigned long)ysize);
    if (xmetres>0.0 || ymetres>0.0) {
      gaprntf (2,"%s %s Cartesian; mapped to degrees on GrADS's %.0f km sphere, "
               "centred on 0, as a descriptor for a Cartesian model writes them\n",
               xmetres>0.0 && ymetres>0.0 ? "X and Y" : (xmetres>0.0 ? "X" : "Y"),
               xmetres>0.0 && ymetres>0.0 ? "are" : "is",
               GA_ADIOS_EARTH_RADIUS/1000.0);
    }
    gaprnt(havetime ? 2 : 1,timenote);
    if (oned) {
      gaprntf (2,"1-D fields, the same along the axes they lack: %s%s\n",
               onednames,oned>8 ? ", ..." : "");
    }
  }
  goto cleanup;

metadata_error:
  gaprntf (0,"BPOPEN error: unable to read ADIOS2 metadata from %.1100s\n",
           pathname);

cleanup:
  if (descriptor) fclose(descriptor);
  else if (fd>=0) close(fd);
  if (engine) adios2_close(engine);
  if (adios) adios2_finalize(adios);
  if (temporary[0] && strcmp(temporary,"/tmp/opengrads-bp5-XXXXXX"))
    unlink(temporary);
  if (xvalues) gree(xvalues,"adios2axis");
  if (yvalues) gree(yvalues,"adios2axis");
  if (zvalues) gree(zvalues,"adios2axis");
  if (vars) gree(vars,"adios2metadata");
  /*
   * adios2_available_variables hands back malloc'd storage for the array and
   * for every name in it, and nothing in ADIOS2 frees it later, so release it
   * here with free rather than gree: it is not GrADS-allocated memory. The
   * metadata table borrows these names, so this has to come after it is gone.
   */
  if (names) {
    for (i=0;i<name_count;i++)
      if (names[i]) free(names[i]);
    free(names);
  }
  return rc;
}

static gaint gaadios_validate_variable (struct gafile *pfi,
                                        struct gavar *pvar,
                                        struct gaadios_state *state) {
  adios2_variable *variable;
  adios2_shapeid shapeid;
  adios2_type type;
  size_t ndims, shape[GA_ADIOS_MAX_DIMS], steps;
  gaint expected, has_x, has_y, has_z, has_t, has_e, i, rank;
  const char *name;

  name = gaadios_varname(pvar);
  variable = adios2_inquire_variable(state->io,name);
  if (variable==NULL) {
    gaprntf (0,"BP5 Open Error: Variable '%s' was not found in %.1100s\n",
             name,pfi->name);
    return 1;
  }

  if (adios2_variable_type(&type,variable)!=adios2_error_none ||
      !gaadios_numeric_type(type)) {
    gaprntf (0,"BP5 Open Error: Variable '%s' is not a supported real numeric type\n",
             name);
    return 1;
  }
  rank = gaadios_rank(pvar);
  if (adios2_variable_shapeid(&shapeid,variable)!=adios2_error_none ||
      (shapeid!=adios2_shapeid_global_array &&
       shapeid!=adios2_shapeid_global_value)) {
    gaprntf (0,"BP5 Open Error: Variable '%s' must be a global array or global value\n",
             name);
    return 1;
  }
  if (shapeid==adios2_shapeid_global_value) {
    /* one number per step: the descriptor describes it as "t" */
    if (rank!=1 || pvar->units[0]!=-103) {
      gaprntf (0,"BP5 Open Error: '%s' is a global value, one number per step; "
               "its dimension list must be t\n",name);
      return 1;
    }
    if (pfi->dnum[4]>1) {
      gaprntf (0,"BP5 Open Error: Variable '%s' must include e when EDEF is greater than one\n",
               name);
      return 1;
    }
    goto attributes;
  }
  if (adios2_variable_ndims(&ndims,variable)!=adios2_error_none ||
      ndims>GA_ADIOS_MAX_DIMS) {
    gaprntf (0,"BP5 Open Error: Unable to determine dimensions for '%s'\n",name);
    return 1;
  }

  if (ndims!=(size_t)rank) {
    gaprntf (0,"BP5 Open Error: Variable '%s' rank is %lu, descriptor specifies %d dimensions\n",
             name,(unsigned long)ndims,rank);
    return 1;
  }
  if (adios2_variable_shape(shape,variable)!=adios2_error_none) {
    gaprntf (0,"BP5 Open Error: Unable to read shape for '%s'\n",name);
    return 1;
  }

  has_x = has_y = has_z = has_t = has_e = 0;
  for (i=0;i<rank;i++) {
    if (pvar->units[i]==-100) has_x++;
    if (pvar->units[i]==-101) has_y++;
    if (pvar->units[i]==-102) has_z++;
    if (pvar->units[i]==-103) has_t++;
    if (pvar->units[i]==-104) has_e++;
    if (pvar->units[i]<0 && pvar->units[i]>-100) {
      gaprntf (0,"BP5 Open Error: Variable '%s' has invalid negative index %d\n",
               name,(gaint)pvar->units[i]);
      return 1;
    }
    expected = gaadios_expected_size(pfi,pvar,pvar->units[i]);
    if (expected>=0 && shape[i]!=(size_t)expected &&
        !(pvar->units[i]==-103 && shape[i]<(size_t)expected)) {
      gaprntf (0,"BP5 Open Error: Variable '%s' dimension %d has size %lu, expected %d\n",
               name,i+1,(unsigned long)shape[i],expected);
      return 1;
    }
    if (pvar->units[i]>=0 && (size_t)pvar->units[i]>=shape[i]) {
      gaprntf (0,"BP5 Open Error: Fixed index %d is outside dimension %d of '%s'\n",
               (gaint)pvar->units[i],i+1,name);
      return 1;
    }
  }

  /* A field may lack x or y, such as a reference profile; it is then the
     same everywhere along the axis it lacks. */
  if (has_x>1 || has_y>1 || has_z>1 || has_t>1 || has_e>1) {
    gaprntf (0,"BP5 Open Error: Variable '%s' repeats an x, y, z, t, or e dimension\n",
             name);
    return 1;
  }
  if (has_e==0 && pfi->dnum[4]>1) {
    gaprntf (0,"BP5 Open Error: Variable '%s' must include e when EDEF is greater than one\n",
             name);
    return 1;
  }
  if (has_t==0) {
    if (adios2_variable_steps(&steps,variable)!=adios2_error_none) {
      gaprntf (0,"BP5 Open Error: Unable to determine ADIOS2 steps for '%s'\n",
               name);
      return 1;
    }
  }
attributes:
  pvar->undef = pfi->undef;
  pvar->undef2 = pfi->undef;
  if (pfi->undefattrflg>0)
    gaadios_numeric_attribute(state->io,name,pfi->undefattr,&pvar->undef);
  if (pfi->undefattrflg>1)
    gaadios_numeric_attribute(state->io,name,pfi->undefattr2,&pvar->undef2);
  return 0;
}

/* Whether a variable takes its T from ADIOS2 steps, which is when it has no
   T array dimension. */
static gaint gaadios_steps_are_time (struct gavar *pvar, adios2_variable *variable) {
  adios2_shapeid shapeid;
  gaint i, rank;

  if (adios2_variable_shapeid(&shapeid,variable)==adios2_error_none &&
      shapeid==adios2_shapeid_global_value) return 1;
  rank = gaadios_rank(pvar);
  for (i=0;i<rank;i++) if (pvar->units[i]==-103) return 0;
  return 1;
}

/* A variable written once in a dataset whose other variables have more steps
   (terrain, a reference profile) holds for every time. Record the most steps
   any variable has, which is what tells such a variable apart, and name the
   variables read that way. */
static void gaadios_note_static (struct gafile *pfi, struct gaadios_state *state) {
  adios2_variable *variable;
  struct gavar *pvar;
  size_t steps, len;
  gaint i, listed, more;
  char names[512];

  state->maxsteps = 0;
  pvar = pfi->pvar1;
  for (i=0;i<pfi->vnum;i++,pvar++) {
    variable = adios2_inquire_variable(state->io,gaadios_varname(pvar));
    if (!variable || !gaadios_steps_are_time(pvar,variable) ||
        adios2_variable_steps(&steps,variable)!=adios2_error_none) continue;
    if (steps>state->maxsteps) state->maxsteps = steps;
  }
  /* The only fields on one vertical grid may all be static. */
  if (pfi->ppflag==GA_CUBED_SPHERE) {
    variable=adios2_inquire_variable(state->io,"model_time_s");
    if (variable && !adios2_variable_steps(&steps,variable) && steps>state->maxsteps)
      state->maxsteps=steps;
  }
  if (state->maxsteps<2 || pfi->dnum[3]<2) return;

  names[0] = '\0';
  listed = more = 0;
  pvar = pfi->pvar1;
  for (i=0;i<pfi->vnum;i++,pvar++) {
    variable = adios2_inquire_variable(state->io,gaadios_varname(pvar));
    if (!variable || !gaadios_steps_are_time(pvar,variable) ||
        adios2_variable_steps(&steps,variable)!=adios2_error_none || steps!=1)
      continue;
    len = strlen(names);
    if (listed<8 && len+strlen(pvar->abbrv)+3<sizeof(names)) {
      snprintf(names+len,sizeof(names)-len,"%s%s",listed ? ", " : "",pvar->abbrv);
      listed++;
    }
    else more++;
  }
  if (!listed) return;
  if (more) {
    snprintf(pout,1255,"Written once, so the same at every time: %s, and %d more\n",
             names,more);
  }
  else {
    snprintf(pout,1255,"Written once, so the same at every time: %s\n",names);
  }
  gaopnote(pout);
}

/* Start ADIOS2 and open the dataset, 0 on success */

static gaint gaadios_start (struct gafile *pfi, struct gaadios_state *state, gaint note) {
  state->failed = 0;
  state->engine = NULL;
  state->io = NULL;
  state->adios = adios2_init_serial();
  if (state->adios==NULL) {
    gaprnt(0,"BP5 Open Error: adios2_init_serial failed\n");
    return 1;
  }
  state->io = adios2_declare_io(state->adios,"opengrads_bp5_reader");
  if (state->io==NULL) {
    gaprnt(0,"BP5 Open Error: adios2_declare_io failed\n");
    return 1;
  }
  if (ga_time_is_worker() &&
      (adios2_set_parameter(state->io,"Threads","1")!=adios2_error_none ||
       adios2_set_parameter(state->io,"MetadataThreads","1")!=adios2_error_none)) {
    gaprnt(0,"BP5 Open Error: unable to set worker reader threads\n");
    return 1;
  }
  state->engine = gaadios_engine(state->io,pfi->name,note);
  if (state->engine==NULL) {
    gaprntf (0,"BP5 Open Error: Unable to open %.1100s\n",pfi->name);
    return 1;
  }
  return 0;
}

gaint gaadios_open (struct gafile *pfi) {
  struct gaadios_state *state;
  struct gavar *pvar;
  size_t sz;
  gaint i;

  sz = sizeof(struct gaadios_state);
  state = (struct gaadios_state *)galloc(sz,"adios2state");
  if (state==NULL) {
    gaprnt(0,"BP5 Open Error: Unable to allocate ADIOS2 state\n");
    return 1;
  }
  state->maxsteps = 0;
  state->pace = state->rate = 0.0;
  pfi->adios2 = state;
  if (gaadios_start(pfi,state,!ga_time_is_worker())) {
    gaadios_close(pfi);
    return 1;
  }

  pvar = pfi->pvar1;
  for (i=0;i<pfi->vnum;i++,pvar++) {
    if (gaadios_validate_variable(pfi,pvar,state)) {
      gaadios_close(pfi);
      return 1;
    }
  }
  gaadios_note_static(pfi,state);
  return 0;
}

void gaadios_close (struct gafile *pfi) {
  struct gaadios_state *state;
  state = (struct gaadios_state *)pfi->adios2;
  if (state==NULL) return;
  if (state->engine && !state->failed) adios2_close(state->engine);
  if (state->adios) adios2_finalize(state->adios);
  gree(state,"adios2state");
  pfi->adios2 = NULL;
}

/* The state of an open dataset, or NULL. ADIOS2 keeps a request that has
   failed and repeats it with every later one, and when it closes the dataset.
   Data that can be read would be out of reach, so start over after an error. */

static struct gaadios_state *gaadios_ready (struct gafile *pfi) {
  struct gaadios_state *state = (struct gaadios_state *)pfi->adios2;

  if (state && state->failed) {
    if (state->adios) adios2_finalize(state->adios);
    gaadios_start(pfi,state,0);
  }
  if (state==NULL || state->engine==NULL) {
    gaprnt(0,"BP5 I/O Error: Dataset is not open\n");
    return NULL;
  }
  return state;
}

static adios2_error gaadios_get (struct gaadios_state *state, adios2_variable *variable,
                                 void *data, adios2_mode mode) {
  adios2_error error = adios2_get(state->engine,variable,data,mode);
  if (error!=adios2_error_none) state->failed = 1;
  return error;
}

static adios2_error gaadios_perform (struct gaadios_state *state) {
  adios2_error error = adios2_perform_gets(state->engine);
  if (error!=adios2_error_none) state->failed = 1;
  return error;
}

/* One spatial slab at one BP step. A rank-four field has a leading
   height index. Neither the face dimension nor the height is a BP step. */
static gaint gaadios_cube_slab(struct gaadios_state *state, const char *name,
                              size_t n, gaint z, gaint t, double *values) {
  size_t rank=z ? 4 : 3,ndims,shape[4],start[4]={0},count[]={1,6,n,n};
  size_t cells=6*n*n,steps;
  adios2_variable *v=adios2_inquire_variable(state->io,name);
  adios2_type type;
  adios2_shapeid id;
  if (!v || adios2_variable_shapeid(&id,v) || id!=adios2_shapeid_global_array ||
      adios2_variable_ndims(&ndims,v) || ndims!=rank ||
      adios2_variable_type(&type,v) || !gaadios_numeric_type(type) ||
      adios2_variable_steps(&steps,v) || !steps ||
      adios2_set_step_selection(v,steps==1 ? 0 : t-1,1) ||
      adios2_variable_shape(shape,v) || shape[rank-3]!=6 ||
      shape[rank-2]!=n || shape[rank-1]!=n || (z && (size_t)z>shape[0])) return 1;
  if (z) start[0]=z-1;
  if (adios2_set_selection(v,rank,start,count+(4-rank))) return 1;
  void *native=type==adios2_type_double ? values : galloc(cells*gaadios_type_size(type),"csnative");
  if (!native) return 1;
  adios2_error error=gaadios_get(state,v,native,adios2_mode_sync);
  if (native!=values) {
    if (!error) for (size_t i=0;i<cells;i++) values[i]=gaadios_value(native,type,i);
    gree(native,"csnative");
  }
  return error!=adios2_error_none;
}

gaint gaadios_cube_coords(struct gafile *file, double **lon, double **lat) {
  struct gaadios_state *state=gaadios_ready(file);
  const char *names[]={"lon","lat"};
  double **out[]={lon,lat};
  size_t n=file->ppisiz,cells=6*n*n;
  if (!state) return 1;
  for (int i=0;i<2;i++) {
    char units[64]={0};
    gaadios_string_attribute(state->io,names[i],"units",units,sizeof(units));
    *out[i]=galloc(cells*sizeof(double),"cscoord");
    if (!*out[i] || gaadios_cube_slab(state,names[i],n,0,1,*out[i]) ||
        gacube_angles(*out[i],cells,units)) return 1;
  }
  return 0;
}

gaint gaadios_cube_plane(struct gagrid *grid, gaint z, gaint t, struct cube_plane *plane) {
  struct gafile *file=grid->pfile;
  struct gavar *var=grid->pvar;
  struct gaadios_state *state=gaadios_ready(file);
  const char *name=gaadios_varname(var);
  if (!state) return 1;
  adios2_variable *v=adios2_inquire_variable(state->io,name);
  gaint available=v ? gaadios_time_available(file,var,v,t) : -1;
  if (!available) {
    size_t cells=(size_t)6*file->ppisiz*file->ppisiz;
    for (size_t k=0;k<cells;k++) plane->values[k]=NAN;
    return 0;
  }
  if (!var->levels) z=0;
  else if (file->zrflg) z=var->levels-z+1;
  if (available<0 || gaadios_cube_slab(state,name,file->ppisiz,z,t,plane->values)) {
    gaprntf(0,"Cubed sphere BP5 error reading %s at T=%d.\n",name,t);
    return 1;
  }
  plane->fill=var->undef;
  plane->missing=var->undef2;
  gaadios_numeric_attribute(state->io,name,"scale_factor",&plane->scale);
  gaadios_numeric_attribute(state->io,name,"add_offset",&plane->add);
  return 0;
}

gaint gaadios_read_row (struct gafile *pfi, struct gavar *pvar,
                        gaint x, gaint y, gaint z, gaint t, gaint e,
                        gaint len, gadouble *gr, char *gru) {
  struct gaadios_state *state;
  adios2_variable *variable;
  adios2_shapeid shapeid;
  adios2_type type;
  adios2_error error;
  size_t ndims, start[GA_ADIOS_MAX_DIMS], count[GA_ADIOS_MAX_DIMS];
  size_t bytes, i, nread;
  gaint rank, has_t, has_x, scalar, time_status, yy, zz;
  void *native;
  gadouble value;
  const char *name;

  state = gaadios_ready(pfi);
  if (state==NULL) return 1;
  name = gaadios_varname(pvar);
  variable = adios2_inquire_variable(state->io,name);
  if (variable==NULL) {
    gaprntf (0,"BP5 I/O Error: Variable '%s' is unavailable\n",name);
    return 1;
  }
  rank = gaadios_rank(pvar);
  if (adios2_variable_shapeid(&shapeid,variable)!=adios2_error_none ||
      adios2_variable_ndims(&ndims,variable)!=adios2_error_none ||
      adios2_variable_type(&type,variable)!=adios2_error_none) {
    gaprntf (0,"BP5 I/O Error: Metadata changed for variable '%s'\n",name);
    return 1;
  }
  /* a global value is one number per step, described by the list "t" */
  scalar = (shapeid==adios2_shapeid_global_value);
  if (scalar ? ndims!=0 : ndims!=(size_t)rank) {
    gaprntf (0,"BP5 I/O Error: Metadata changed for variable '%s'\n",name);
    return 1;
  }

  time_status = gaadios_time_available(pfi,pvar,variable,t);
  if (time_status<0) {
    gaprntf (0,"BP5 I/O Error: Unable to query time metadata for '%s'\n",name);
    return 1;
  }
  if (time_status==0) {
    gaadios_set_undefined(pfi,(size_t)len,gr,gru);
    return 0;
  }

  yy = pfi->yrflg ? pfi->dnum[1]-y : y-1;
  if (pfi->zrflg && pvar->levels>0) zz = pvar->levels-z;
  else zz = z-1;
  has_t = has_x = 0;
  if (!scalar) {
    for (i=0;i<ndims;i++) {
      count[i] = 1;
      if (pvar->units[i]==-100) {
        start[i] = x-1;
        count[i] = len;
        has_x = 1;
      }
      else if (pvar->units[i]==-101) start[i] = yy;
      else if (pvar->units[i]==-102) start[i] = zz;
      else if (pvar->units[i]==-103) {
        start[i] = t-1;
        has_t = 1;
      }
      else if (pvar->units[i]==-104) start[i] = e-1;
      else start[i] = (size_t)pvar->units[i];
    }
  }
  /* without an X dimension one value holds along the whole row */
  nread = has_x ? (size_t)len : 1;

  error = scalar ? adios2_error_none :
          adios2_set_selection(variable,ndims,start,count);
  if (error==adios2_error_none) {
    if (has_t) error = adios2_set_step_selection(variable,0,1);
    else error = adios2_set_step_selection(variable,
                                           time_status==2 ? 0 : (size_t)(t-1),1);
  }
  if (error!=adios2_error_none) {
    gaprntf (0,"BP5 I/O Error: Invalid selection for variable '%s'\n",name);
    return 1;
  }

  bytes = nread*gaadios_type_size(type);
  native = galloc(bytes,"adios2row");
  if (native==NULL) {
    gaprnt(0,"BP5 I/O Error: Unable to allocate row buffer\n");
    return 1;
  }
  error = gaadios_get(state,variable,native,adios2_mode_sync);
  if (error!=adios2_error_none) {
    gaprntf (0,"BP5 I/O Error: Read failed for variable '%s'\n",name);
    gree(native,"adios2row");
    return 1;
  }

  for (i=0;i<(size_t)len;i++) {
    value = gaadios_value(native,type,has_x ? i : 0);
    if (gaadios_is_missing(pfi,pvar,value)) {
      gr[i] = pfi->undef;
      gru[i] = 0;
    }
    else {
      gr[i] = value;
      gru[i] = 1;
    }
  }
  gree(native,"adios2row");
  return 0;
}

/*
 * How one grid request maps onto a variable's native array: the selection to
 * make, and where each grid point sits in what that selection returns. A
 * request may vary in any two of X, Y and Z, so a vertical section is one
 * read rather than one read per level; a variable lacking a varying axis (a
 * profile on an x-y map) repeats its value along it, through a stride of 0.
 */
struct gaadios_plan {
  adios2_variable *variable;
  adios2_type type;
  size_t ndims;
  size_t start[GA_ADIOS_MAX_DIMS], count[GA_ADIOS_MAX_DIMS];
  size_t nvalues;            /* native values per step */
  size_t isiz, jsiz;         /* the grid's shape */
  size_t istride, jstride;   /* native stride along the grid's i and j */
  gaint irev, jrev;          /* native order runs backwards along i or j */
  gaint scalar;              /* a global value, one number per step */
  gaint tdim;                /* native position of an explicit T dimension */
};

/* Native index of grid index idx (1-based) along dimension dim, and whether
   native order runs backwards there; -1 when outside the variable. */
static long gaadios_native_index(struct gafile *pfi, struct gavar *pvar,
                                 gaint dim, gaint idx, gaint *rev) {
  *rev = 0;
  if (dim==0 || dim==4) {
    if (idx<1 || idx>pfi->dnum[dim]) return -1;
    return idx-1;
  }
  if (dim==1) {
    if (idx<1 || idx>pfi->dnum[1]) return -1;
    *rev = pfi->yrflg ? 1 : 0;
    return pfi->yrflg ? pfi->dnum[1]-idx : idx-1;
  }
  if (idx<1 || idx>pvar->levels) return -1;
  *rev = pfi->zrflg ? 1 : 0;
  return pfi->zrflg ? pvar->levels-idx : idx-1;
}

/* Returns 0 with the plan made, -1 when the request is not one the plan
   covers (the row reader then handles it), or 1 on an error. */
static gaint gaadios_plan_grid(struct gafile *pfi, struct gavar *pvar,
                               struct gagrid *pgrid, struct gaadios_plan *plan) {
  struct gaadios_state *state;
  adios2_shapeid shapeid;
  size_t stride[GA_ADIOS_MAX_DIMS];
  gaint rank, k, g, rev, lo, hi, idim, jdim, irev, jrev;
  long native;
  const char *name;

  idim = pgrid->idim;
  jdim = pgrid->jdim;
  if (idim>2 || jdim>2 || pfi->ppflag || pfi->tmplat || pgrid->toff) return -1;
  state = gaadios_ready(pfi);
  if (state==NULL) return 1;
  name = gaadios_varname(pvar);
  plan->variable = adios2_inquire_variable(state->io,name);
  rank = gaadios_rank(pvar);
  if (!plan->variable ||
      adios2_variable_shapeid(&shapeid,plan->variable)!=adios2_error_none ||
      adios2_variable_ndims(&plan->ndims,plan->variable)!=adios2_error_none ||
      adios2_variable_type(&plan->type,plan->variable)!=adios2_error_none ||
      (shapeid==adios2_shapeid_global_value ? plan->ndims!=0 :
                                              plan->ndims!=(size_t)rank)) {
    gaprntf (0,"BP5 I/O Error: Metadata changed for variable '%s'\n",name);
    return 1;
  }
  plan->scalar = (shapeid==adios2_shapeid_global_value);
  plan->isiz = idim>=0 ? (size_t)(pgrid->dimmax[idim]-pgrid->dimmin[idim]+1) : 1;
  plan->jsiz = jdim>=0 ? (size_t)(pgrid->dimmax[jdim]-pgrid->dimmin[jdim]+1) : 1;
  plan->istride = plan->jstride = 0;
  plan->irev = plan->jrev = 0;
  plan->tdim = -1;
  plan->nvalues = 1;
  if (plan->scalar) return 0;

  irev = jrev = 0;
  for (k=0;k<rank;k++) {
    plan->count[k] = 1;
    g = -1;
    if (pvar->units[k]==-100) g = 0;
    else if (pvar->units[k]==-101) g = 1;
    else if (pvar->units[k]==-102) g = 2;
    else if (pvar->units[k]==-104) g = 4;
    else if (pvar->units[k]==-103) {
      plan->tdim = k;
      plan->start[k] = 0;
      continue;
    }
    else {
      plan->start[k] = (size_t)pvar->units[k];
      continue;
    }
    if (g==idim || g==jdim) {
      lo = pgrid->dimmin[g];
      hi = pgrid->dimmax[g];
      if (gaadios_native_index(pfi,pvar,g,lo,&rev)<0 ||
          gaadios_native_index(pfi,pvar,g,hi,&rev)<0) return -1;
      plan->start[k] = (size_t)(rev ? gaadios_native_index(pfi,pvar,g,hi,&rev)
                                    : lo-1);
      plan->count[k] = (size_t)(hi-lo+1);
      if (g==idim) irev = rev;
      else jrev = rev;
    }
    else {
      native = gaadios_native_index(pfi,pvar,g,pgrid->dimmin[g],&rev);
      if (native<0) return -1;
      plan->start[k] = (size_t)native;
    }
  }
  stride[rank-1] = 1;
  for (k=rank-2;k>=0;k--) stride[k] = stride[k+1]*plan->count[k+1];
  for (k=0;k<rank;k++) {
    plan->nvalues *= plan->count[k];
    g = pvar->units[k]==-100 ? 0 : pvar->units[k]==-101 ? 1 :
        pvar->units[k]==-102 ? 2 : -1;
    if (g>=0 && g==idim) { plan->istride = stride[k]; plan->irev = irev; }
    if (g>=0 && g==jdim) { plan->jstride = stride[k]; plan->jrev = jrev; }
  }
  return 0;
}

/* Select time t for a planned read; time_status is gaadios_time_available's
   answer, 2 meaning the variable's single step stands for every time. */
static adios2_error gaadios_plan_select(struct gaadios_plan *plan, gaint t,
                                        gaint time_status) {
  adios2_error error;

  if (plan->scalar)
    return adios2_set_step_selection(plan->variable,
                                     time_status==2 ? 0 : (size_t)(t-1),1);
  if (plan->tdim>=0) plan->start[plan->tdim] = (size_t)(t-1);
  error = adios2_set_selection(plan->variable,plan->ndims,plan->start,plan->count);
  if (error!=adios2_error_none) return error;
  if (plan->tdim>=0) return adios2_set_step_selection(plan->variable,0,1);
  return adios2_set_step_selection(plan->variable,
                                   time_status==2 ? 0 : (size_t)(t-1),1);
}

/* Copy one step's native values into a GrADS grid and its undef mask. The
   common types get their own loop, so the per-value work is a load and the
   missing-value test. */
#define GAADIOS_CONVERT(fetch)                                            \
  for (j=0;j<plan->jsiz;j++) {                                           \
    nj = plan->jrev ? plan->jsiz-1-j : j;                                \
    for (i=0;i<plan->isiz;i++) {                                         \
      ni = plan->irev ? plan->isiz-1-i : i;                              \
      index = ni*plan->istride + nj*plan->jstride;                       \
      value = (fetch);                                                   \
      out = j*plan->isiz+i;                                              \
      if (gaadios_missing_test(&missing,value)) {                        \
        gr[out] = pfi->undef;                                            \
        gru[out] = 0;                                                    \
      }                                                                  \
      else {                                                             \
        gr[out] = value;                                                 \
        gru[out] = 1;                                                    \
      }                                                                  \
    }                                                                    \
  }

static void gaadios_plan_convert(struct gafile *pfi, struct gavar *pvar,
                                 struct gaadios_plan *plan, void *native,
                                 gadouble *gr, char *gru) {
  struct gaadios_missing missing;
  size_t i, j, ni, nj, index, out;
  gadouble value;

  gaadios_missing_bounds(pvar,&missing);
  if (plan->type==adios2_type_float) {
    GAADIOS_CONVERT((gadouble)((const float *)native)[index])
  }
  else if (plan->type==adios2_type_double) {
    GAADIOS_CONVERT(((const double *)native)[index])
  }
  else {
    GAADIOS_CONVERT(gaadios_value(native,plan->type,index))
  }
}

#undef GAADIOS_CONVERT

/* How far a read is. ADIOS2 does not tell, so a value of every writer block in
   it is marked beforehand: where the mark has gone, the block has been read
   and unpacked. The thread that draws the progress line has a look now and
   then, and the read goes on as it would. */

#define GA_ADIOS_MARKS 2048
#define GA_ADIOS_MARK 0xA5

struct gaadios_marks {
  const volatile unsigned char *data;
  size_t size, n, at[GA_ADIOS_MARKS];
};

static gadouble gaadios_arrived (void *data) {
  const struct gaadios_marks *marks = (const struct gaadios_marks *)data;
  size_t i, b, here = 0;
  for (i=0;i<marks->n;i++) {
    for (b=0;b<marks->size && marks->data[marks->at[i]*marks->size+b]==GA_ADIOS_MARK;b++) ;
    if (b<marks->size) here++;
  }
  return marks->n ? (gadouble)here/(gadouble)marks->n : 0.0;
}

/* A writer block in what a plan selects of a step: its first value there, and
   where it begins and ends along one of the dimensions */

struct gaadios_part {
  size_t at, from, to;
};

static int gaadios_part_order (const void *a, const void *b) {
  const struct gaadios_part *p = (const struct gaadios_part *)a;
  const struct gaadios_part *q = (const struct gaadios_part *)b;
  if (p->from!=q->from) return p->from<q->from ? -1 : 1;
  return p->at<q->at ? -1 : p->at>q->at;
}

/* The blocks, in their order along dimension dim. Returns how many there are;
   0 without a list if there is no telling. */
static size_t gaadios_parts (struct gaadios_state *state, struct gaadios_plan *plan,
                             size_t step, size_t dim, struct gaadios_part **list) {
  adios2_varinfo *info;
  size_t b, d, n = 0, stride, from, to;

  *list = NULL;
  info = adios2_inquire_blockinfo(state->engine,plan->variable,step);
  if (info==NULL) return 0;
  if (info->Dims==(int)plan->ndims && !info->IsValue && info->nblocks>0 &&
      info->nblocks<SIZE_MAX/sizeof(**list))
    *list = (struct gaadios_part *)galloc(info->nblocks*sizeof(**list),"adios2parts");
  for (b=0;*list && b<info->nblocks;b++) {
    const adios2_blockinfo *block = info->BlocksInfo+b;
    if (!block->Start || !block->Count) continue;
    (*list)[n].at = 0;
    stride = 1;
    for (d=plan->ndims;d>0;d--) {
      from = plan->start[d-1];
      to = from+plan->count[d-1];
      if (from<block->Start[d-1]) from = block->Start[d-1];
      if (to>block->Start[d-1]+block->Count[d-1]) to = block->Start[d-1]+block->Count[d-1];
      if (from>=to) break;
      (*list)[n].at += (from-plan->start[d-1])*stride;
      stride *= plan->count[d-1];
      if (d-1==dim) {
        (*list)[n].from = from;
        (*list)[n].to = to;
      }
    }
    if (d==0) n++;
  }
  adios2_free_blockinfo(info);
  if (n) qsort(*list,n,sizeof(**list),gaadios_part_order);
  else if (*list) {
    gree(*list,"adios2parts");
    *list = NULL;
  }
  return n;
}

/* How many of the blocks of a read its next part takes, the threads of ADIOS2
   having enough to do with least of them. Data that were read a moment ago are
   in memory, and others can take a thousand times as long, so a long read
   begins with a small part: how long that takes tells about the others, which
   get half a second each. */
static size_t gaadios_share (struct gaadios_state *state, size_t blocks, size_t done, size_t least) {
  gadouble share;
  if (done==0) {
    if (blocks<=16*least && state->rate>0.0 && state->rate*(gadouble)blocks<0.1) return blocks;
    return blocks/16>least ? blocks/16 : least;
  }
  share = state->rate>0.0 ? 0.5/state->rate : (gadouble)blocks;
  if (share>=(gadouble)blocks) return blocks;
  return share>(gadouble)least ? (size_t)share : least;
}

/* Read what the plan selects for n times, t0 and every incr-th after it, one
   after the other into native; status has what gaadios_time_available said of
   each. One selection spans times in a row if all are written; others are
   queued and go out together, so that ADIOS2 serves them on its threads.

   A read that takes long is made in parts, for Ctrl-C not to wait for all of
   it: a number of times, or of a single one, a stretch of its slowest
   dimension that ends where writer blocks do, since none should be unpacked
   twice. A part has enough blocks to keep the threads of ADIOS2 busy. Returns
   0, or 1 if a read failed, or 2 if it was interrupted. */
static gaint gaadios_fetch (struct gafile *pfi, struct gaadios_plan *plan,
                            gaint t0, gaint n, gaint incr, const gaint *status,
                            size_t type_size, char *native) {
  struct gaadios_state *state = (struct gaadios_state *)pfi->adios2;
  struct gaadios_marks *marks = NULL;
  struct gaadios_part *list = NULL;
  struct gaadios_plan part;
  adios2_error error = adios2_error_none;
  size_t blocks = 0, least, want, b, i, k, dim = 0, from, to, end, reach, row, skip;
  gaint first, m, j, whole, queued, quick, level = -1, rc = 0;
  gadouble t, start = ga_perf_clock(), values = (gadouble)plan->nvalues*n;
  long cpus;

  while (dim+1<plan->ndims && (plan->count[dim]==1 || (gaint)dim==plan->tdim)) dim++;
  for (first=0;first<n && status[first]<=0;first++) ;
  if (first==n) return 0;
  /* If there are thousands of blocks, looking them up takes longer than to read
     from one or two of them */
  quick = plan->scalar || values<1024.0 ||
          (values<100000.0 && state->pace>0.0 && state->pace*values<0.1);
  if (!quick) {
    if (plan->tdim>=0) plan->start[plan->tdim] = (size_t)(t0+first*incr-1);
    blocks = gaadios_parts(state,plan,plan->tdim>=0 || status[first]==2 ? 0 :
                                 (size_t)(t0+first*incr-1),dim,&list);
  }
  if (blocks==0) blocks = 1;

  /* eight for each thread */
  cpus = ga_time_is_worker() ? 1 : sysconf(_SC_NPROCESSORS_ONLN);
  least = cpus<1 ? 8 : cpus>16 ? 128 : 8*(size_t)cpus;
  if (list && blocks*(size_t)n>=4 && gaprogseen()) {
    marks = (struct gaadios_marks *)galloc(sizeof(*marks),"adios2marks");
    if (marks) {
      marks->data = (const volatile unsigned char *)native;
      marks->size = type_size;
      marks->n = 0;
      skip = (blocks*(size_t)n-1)/GA_ADIOS_MARKS+1;
      for (i=0;i<blocks*(size_t)n;i+=skip) {
        if (status[i/blocks]<=0) continue;
        marks->at[marks->n] = (i/blocks)*plan->nvalues+list[i%blocks].at;
        memset(native+marks->at[marks->n]*type_size,GA_ADIOS_MARK,type_size);
        marks->n++;
      }
      if (n==1) level = gaprogbeg("",blocks>(size_t)INT_MAX ? INT_MAX : (gaint)blocks);
      gaprogprobe(gaadios_arrived,marks,n==1 ? (gaint)blocks : n);
    }
  }

  if (n==1) {
    part = *plan;
    end = plan->ndims ? plan->start[dim]+plan->count[dim] : 1;
    row = plan->ndims ? plan->nvalues/plan->count[dim]*type_size : type_size;
    for (from=plan->ndims ? plan->start[dim] : 0, b=0; from<end && !rc; from=to, b=i) {
      want = gaadios_share(state,blocks,b,least);
      to = end;
      reach = from;
      for (i=b;list && i<blocks;i++) {
        if (i-b>=want && list[i].from>=reach && blocks-i>=want/2) {
          to = list[i].from;
          break;
        }
        if (list[i].to>reach) reach = list[i].to;
      }
      if (!list) i = blocks;
      if (plan->ndims) {
        part.start[dim] = from;
        part.count[dim] = to-from;
      }
      t = ga_perf_clock();
      error = gaadios_plan_select(&part,t0,status[0]);
      if (error==adios2_error_none)
        error = gaadios_get(state,part.variable,
                            native+(plan->ndims ? (from-plan->start[dim])*row : 0),
                            adios2_mode_sync);
      if (error!=adios2_error_none) rc = 1;
      else if (to<end && gaqsig()) rc = 2;
      if (list && i>b) state->rate = (ga_perf_clock()-t)/(gadouble)(i-b);
    }
  } else {
    whole = incr==1 && plan->tdim<0;
    for (k=0;k<(size_t)n && whole;k++) if (status[k]!=1) whole = 0;
    for (first=0;first<n && !rc;first+=m) {
      want = gaadios_share(state,blocks*(size_t)n,blocks*(size_t)first,least);
      m = (gaint)((want-1)/blocks)+1;
      if (quick || n-first-m<m/2+1) m = n-first;
      t = ga_perf_clock();
      queued = 0;
      if (whole) {
        error = gaadios_plan_select(plan,t0+first,1);
        if (error==adios2_error_none)
          error = adios2_set_step_selection(plan->variable,(size_t)(t0+first-1),(size_t)m);
        if (error==adios2_error_none)
          error = gaadios_get(state,plan->variable,native+(size_t)first*plan->nvalues*type_size,
                              adios2_mode_sync);
      } else {
        for (j=first;j<first+m && error==adios2_error_none;j++) {
          if (status[j]<=0) continue;
          error = gaadios_plan_select(plan,t0+j*incr,status[j]);
          if (error==adios2_error_none)
            error = gaadios_get(state,plan->variable,native+(size_t)j*plan->nvalues*type_size,
                                adios2_mode_deferred);
          if (error==adios2_error_none) queued++;
        }
        /* Complete whatever was queued even after an error: the engine writes into
           these buffers when the gets are performed, so they must outlive that. */
        if (queued && gaadios_perform(state)!=adios2_error_none) error = adios2_error_runtime_error;
      }
      if (error!=adios2_error_none) rc = 1;
      else if (first+m<n && gaqsig()) rc = 2;
      if (list) state->rate = (ga_perf_clock()-t)/((gadouble)blocks*m);
    }
  }

  if (marks) {
    gaprogprobe(NULL,NULL,0);
    if (level>=0) gaprogend(level);
    gree(marks,"adios2marks");
  }
  if (list) gree(list,"adios2parts");
  if (!rc) {
    t = (ga_perf_clock()-start)/values;
    state->pace = t>0.9*state->pace ? t : 0.9*state->pace;
  }
  return rc;
}

/* Gather a varying Z index on an X/Y grid. One bounding selection per
   intersecting writer block avoids decompressing the same BP5 block for
   every surface point or every selected level. Only the selected Z range
   within each block is materialized, then gathered into the output. */
gaint gaadios_read_zslice(struct gafile *pfi, struct gavar *pvar,
                         struct gagrid *grid, const gaint *indices,
                         gadouble *out, char *mask) {
  struct gaadios_state *state = pfi->adios2;
  struct gaadios_plan base, part;
  adios2_varinfo *info;
  adios2_blockinfo *block;
  size_t b, d, size, bytes, strides[GA_ADIOS_MAX_DIMS], nativez, zmin, zmax;
  size_t nvalues, pos, offset, step, type_size, total=0, reads=0, selected=0;
  gaint rc, t, status, xd=-1, yd=-1, zd=-1, lo[2], hi[2], a, dim;
  gaint i,j,x,y, imin,imax,jmin,jmax, k, inside;
  void *native;
  if (grid->idim>1 || grid->jdim>1 || pvar->levels<1) return -1;
  rc=gaadios_plan_grid(pfi,pvar,grid,&base);
  if (rc) return rc;
  type_size=gaadios_type_size(base.type);
  if (!type_size) return 1;
  for (d=0; d<base.ndims; d++) {
    if (pvar->units[d]==-100) xd=(gaint)d;
    if (pvar->units[d]==-101) yd=(gaint)d;
    if (pvar->units[d]==-102) zd=(gaint)d;
  }
  if (zd<0) return -1;
  t=grid->dimmin[3];
  status=gaadios_time_available(pfi,pvar,base.variable,t);
  size=(size_t)grid->isiz*grid->jsiz;
  if (status==0) { gaadios_set_undefined(pfi,size,out,mask); return 0; }
  if (status<0 || gaadios_plan_select(&base,t,status)!=adios2_error_none) return 1;
  step=base.tdim>=0 || status==2 ? 0 : (size_t)(t-1);
  info=adios2_inquire_blockinfo(state->engine,base.variable,step);
  if (!info) return -1;
  if (info->Dims!=(int)base.ndims) { adios2_free_blockinfo(info); return -1; }
  gaadios_set_undefined(pfi,size,out,mask);
  gaprogtotal(info->nblocks>(size_t)INT_MAX ? INT_MAX : (gaint)info->nblocks);
  rc=0;
  for (b=0; b<info->nblocks; b++) {
    block=info->BlocksInfo+b;
    part=base;
    inside=1;
    for (d=0; d<base.ndims; d++) {
      size_t start=base.start[d], end=start+base.count[d];
      if ((gaint)d==zd) continue;
      if (!block->Count[d] || start>=block->Start[d]+block->Count[d] ||
          end<=block->Start[d]) { inside=0; break; }
      if (start<block->Start[d]) start=block->Start[d];
      if (end>block->Start[d]+block->Count[d]) end=block->Start[d]+block->Count[d];
      part.start[d]=start; part.count[d]=end-start;
    }
    if (!inside || !block->Count[zd]) continue;
    lo[0]=grid->dimmin[0]; hi[0]=grid->dimmax[0];
    lo[1]=grid->dimmin[1]; hi[1]=grid->dimmax[1];
    if (xd>=0) { lo[0]=(gaint)part.start[xd]+1; hi[0]=lo[0]+(gaint)part.count[xd]-1; }
    if (yd>=0) {
      if (pfi->yrflg) {
        lo[1]=pfi->dnum[1]-(gaint)(part.start[yd]+part.count[yd])+1;
        hi[1]=pfi->dnum[1]-(gaint)part.start[yd];
      } else { lo[1]=(gaint)part.start[yd]+1; hi[1]=lo[1]+(gaint)part.count[yd]-1; }
    }
    imin=jmin=0; imax=grid->isiz-1; jmax=grid->jsiz-1;
    for (a=0; a<2; a++) {
      dim=a ? grid->jdim : grid->idim;
      if (dim<0) continue;
      if (a) { jmin=lo[dim]-grid->dimmin[dim]; jmax=hi[dim]-grid->dimmin[dim]; }
      else { imin=lo[dim]-grid->dimmin[dim]; imax=hi[dim]-grid->dimmin[dim]; }
    }
    zmin=(size_t)pvar->levels; zmax=0; inside=0;
    for (j=jmin; j<=jmax; j++) for (i=imin; i<=imax; i++) {
      pos=(size_t)j*grid->isiz+i; k=indices[pos];
      if (!k) continue;
      nativez=pfi->zrflg ? (size_t)(pvar->levels-k) : (size_t)(k-1);
      if (nativez<block->Start[zd] || nativez-block->Start[zd]>=block->Count[zd]) continue;
      if (nativez<zmin) zmin=nativez;
      if (nativez>zmax) zmax=nativez;
      inside=1;
    }
    if (!inside) continue;
    part.start[zd]=zmin; part.count[zd]=zmax-zmin+1;
    nvalues=1;
    for (d=part.ndims; d>0; d--) {
      strides[d-1]=nvalues;
      if (part.count[d-1]>SIZE_MAX/nvalues) { rc=1; break; }
      nvalues*=part.count[d-1];
    }
    if (rc || nvalues>SIZE_MAX/type_size) { rc=1; break; }
    bytes=nvalues*type_size;
    native=galloc(bytes,"adios2slice");
    if (!native) { rc=1; break; }
    if (gaadios_plan_select(&part,t,status)!=adios2_error_none ||
        gaadios_get(state,part.variable,native,adios2_mode_sync)!=adios2_error_none) {
      gree(native,"adios2slice"); rc=1; break;
    }
    for (j=jmin; j<=jmax; j++) for (i=imin; i<=imax; i++) {
      gadouble value;
      pos=(size_t)j*grid->isiz+i; k=indices[pos];
      if (!k) continue;
      nativez=pfi->zrflg ? (size_t)(pvar->levels-k) : (size_t)(k-1);
      if (nativez<zmin || nativez>zmax) continue;
      x=grid->dimmin[0]+(grid->idim==0 ? i : 0);
      y=grid->dimmin[1]+(grid->idim==1 ? i : grid->jdim==1 ? j : 0);
      offset=(nativez-zmin)*strides[zd];
      if (xd>=0) offset+=((size_t)(x-1)-part.start[xd])*strides[xd];
      if (yd>=0) offset+=((size_t)(pfi->yrflg ? pfi->dnum[1]-y : y-1)-part.start[yd])*strides[yd];
      value=gaadios_value(native,part.type,offset);
      if (!gaadios_is_missing(pfi,pvar,value)) { out[pos]=value; mask[pos]=1; }
      selected++;
    }
    gree(native,"adios2slice");
    reads++; total+=nvalues;
    gaprogstep((gaint)b+1);
  }
  adios2_free_blockinfo(info);
  if (getenv("GA_ZSLICE_TRACE")) {
    gaprntf (2,"ZSLICE I/O: BP5 blocks=%lu, selected points=%lu, native values=%lu\n",
             (unsigned long)reads,(unsigned long)selected,(unsigned long)total);
  }
  if (rc) gaprnt(0,"BP5 I/O Error: ZSLICE indexed block read failed\n");
  return rc;
}

/* Integrate native writer-block selections without re-reading compressed
   blocks once for every model level. A profile factor is already in Z order. */
gaint gaadios_read_zint(struct gafile *pfi, struct gavar *pvar,
                        struct gagrid *grid, struct gazint *integral) {
  struct gaadios_state *state=pfi->adios2;
  struct gaadios_plan base,part;
  struct gagrid clipped=*grid;
  struct gaadios_missing missing;
  adios2_varinfo *info;
  adios2_blockinfo *block;
  size_t b,d,stride[GA_ADIOS_MAX_DIMS],nvalues,type_size,offset,reads=0,total=0;
  size_t nativez,step;
  gaint rc,status,t=grid->dimmin[3],xd=-1,yd=-1,zd=-1,inside,k,i,j,x,y;
  gaint lo[2],hi[2],imin,imax,jmin,jmax,a,dim;
  gaint ib,ie,p,ncolumns,nx;
  void *native;
  gadouble value;
  gaadios_missing_bounds(pvar,&missing);
  /* Keep area-average halos in the output, but do not request them from
     ADIOS2. Output and bound indices still refer to the original grid. */
  for (a=0;a<2;a++) {
    if (clipped.dimmin[a]<1) clipped.dimmin[a]=1;
    if (clipped.dimmax[a]>pfi->dnum[a]) clipped.dimmax[a]=pfi->dnum[a];
    if (clipped.dimmin[a]>clipped.dimmax[a]) return 0;
  }
  rc=gaadios_plan_grid(pfi,pvar,&clipped,&base);
  if (rc) return rc;
  for (d=0;d<base.ndims;d++) {
    if (pvar->units[d]==-100) xd=(gaint)d;
    if (pvar->units[d]==-101) yd=(gaint)d;
    if (pvar->units[d]==-102) zd=(gaint)d;
  }
  if (zd<0 || pvar->levels!=integral->nz) return -1;
  type_size=gaadios_type_size(base.type);
  if (!type_size) return 1;
  base.start[zd]=0; base.count[zd]=(size_t)integral->nz;
  status=gaadios_time_available(pfi,pvar,base.variable,t);
  if (!status) return 0;  /* no available cells: nansum is zero */
  if (status<0 || gaadios_plan_select(&base,t,status)!=adios2_error_none) return 1;
  step=base.tdim>=0 || status==2 ? 0 : (size_t)(t-1);
  info=adios2_inquire_blockinfo(state->engine,base.variable,step);
  if (!info) return -1;
  if (info->Dims!=(int)base.ndims) { adios2_free_blockinfo(info); return -1; }
  rc=0;
  gaprogtotal(info->nblocks>(size_t)INT_MAX ? INT_MAX : (gaint)info->nblocks);
  for (b=0;b<info->nblocks;b++) {
    part=base; block=info->BlocksInfo+b; inside=1;
    for (d=0;d<base.ndims;d++) {
      size_t start=base.start[d],end=start+base.count[d];
      if (!block->Count[d] || start>=block->Start[d]+block->Count[d] || end<=block->Start[d]) { inside=0; break; }
      if (start<block->Start[d]) start=block->Start[d];
      if (end>block->Start[d]+block->Count[d]) end=block->Start[d]+block->Count[d];
      part.start[d]=start; part.count[d]=end-start;
    }
    if (!inside) continue;
    /* Trim away levels outside every valid column's integration interval. */
    {
      size_t zlo=part.start[zd],zhi=zlo+part.count[zd];
      while (zlo<zhi) {
        k=pfi->zrflg ? integral->nz-1-(gaint)zlo : (gaint)zlo;
        if (gazintlevel(integral,k)) break;
        zlo++;
      }
      while (zhi>zlo) {
        k=pfi->zrflg ? integral->nz-(gaint)zhi : (gaint)zhi-1;
        if (gazintlevel(integral,k)) break;
        zhi--;
      }
      if (zlo==zhi) continue;
      part.start[zd]=zlo; part.count[zd]=zhi-zlo;
    }
    nvalues=1;
    for (d=part.ndims;d>0;d--) {
      stride[d-1]=nvalues;
      if (part.count[d-1]>SIZE_MAX/nvalues) { rc=1; break; }
      nvalues*=part.count[d-1];
    }
    if (rc || nvalues>SIZE_MAX/type_size) { rc=1; break; }
    native=galloc(nvalues*type_size,"adios2zint");
    if (!native) { rc=1; break; }
    if (gaadios_plan_select(&part,t,status)!=adios2_error_none ||
        gaadios_get(state,part.variable,native,adios2_mode_sync)!=adios2_error_none) {
      gree(native,"adios2zint"); rc=1; break;
    }
    lo[0]=grid->dimmin[0]; hi[0]=grid->dimmax[0];
    lo[1]=grid->dimmin[1]; hi[1]=grid->dimmax[1];
    if (xd>=0) { lo[0]=(gaint)part.start[xd]+1; hi[0]=lo[0]+(gaint)part.count[xd]-1; }
    if (yd>=0) {
      lo[1]=pfi->yrflg ? pfi->dnum[1]-(gaint)(part.start[yd]+part.count[yd])+1 : (gaint)part.start[yd]+1;
      hi[1]=pfi->yrflg ? pfi->dnum[1]-(gaint)part.start[yd] : lo[1]+(gaint)part.count[yd]-1;
    }
    imin=jmin=0; imax=grid->isiz-1; jmax=grid->jsiz-1;
    for (a=0;a<2;a++) {
      dim=a ? grid->jdim : grid->idim;
      if (dim<0) continue;
      if (a) { jmin=lo[dim]-grid->dimmin[dim]; jmax=hi[dim]-grid->dimmin[dim]; }
      else { imin=lo[dim]-grid->dimmin[dim]; imax=hi[dim]-grid->dimmin[dim]; }
    }
    /* Each tile owns its columns through every level. No reader or
       allocator is called by workers, and every column keeps Z order. */
    nx=imax-imin+1; ncolumns=nx*(jmax-jmin+1);
#if USEOPENMP == 1
#pragma omp parallel for schedule(static) private(ie,p,k,nativez,i,j,x,y,offset,value) \
    if(ncolumns>=1024 && ga_omp_parallelize(nvalues>INT_MAX ? INT_MAX : (gaint)nvalues))
#endif
    for (ib=0;ib<ncolumns;ib+=256) {
      size_t offsets[256],positions[256],zoffset;
      ie=ib+256<ncolumns ? ib+256 : ncolumns;
      for (p=ib;p<ie;p++) {
        j=jmin+p/nx; i=imin+p%nx;
        x=grid->dimmin[0]+(grid->idim==0 ? i : 0);
        y=grid->dimmin[1]+(grid->idim==1 ? i : grid->jdim==1 ? j : 0);
        offsets[p-ib]=0; positions[p-ib]=(size_t)j*grid->isiz+i;
        if (xd>=0) offsets[p-ib]+=((size_t)(x-1)-part.start[xd])*stride[xd];
        if (yd>=0) offsets[p-ib]+=((size_t)(pfi->yrflg ? pfi->dnum[1]-y : y-1)-part.start[yd])*stride[yd];
      }
      for (k=0;k<integral->nz;k++) {
        nativez=(size_t)(pfi->zrflg ? integral->nz-1-k : k);
        if (nativez<part.start[zd] || nativez-part.start[zd]>=part.count[zd] || !gazintlevel(integral,k)) continue;
        zoffset=(nativez-part.start[zd])*stride[zd];
        for (p=ib;p<ie;p++) {
          offset=zoffset+offsets[p-ib];
          value=gaadios_value(native,part.type,offset);
          if (!gaadios_missing_test(&missing,value)) gazintadd(integral,positions[p-ib],k,value);
        }
      }
    }
    gree(native,"adios2zint"); reads++; total+=nvalues;
    gaprogstep((gaint)b+1);
  }
  adios2_free_blockinfo(info);
  if (getenv("GA_ZINT_TRACE")) {
    gaprntf (2,"ZINT I/O: BP5 blocks=%lu, native values=%lu\n",(unsigned long)reads,(unsigned long)total);
  }
  if (rc) gaprnt(0,"BP5 I/O Error: ZINT block read failed\n");
  return rc;
}

/* Read all requested levels together, so a BP5 writer block is decoded
   once per horizontal tile rather than once per model level. */
gaint gaadios_read_volume(struct gafile *pfi, struct gavar *pvar,
                          struct gagrid *grid, gadouble *values, char *mask) {
  struct gaadios_plan plan;
  struct gaadios_missing missing;
  size_t stride[GA_ADIOS_MAX_DIMS],axis[3]={0,0,0},n=1,pos,index,size,type_size;
  size_t nx=grid->dimmax[0]-grid->dimmin[0]+1,ny=grid->dimmax[1]-grid->dimmin[1]+1;
  gaint rc,d,g,coord[3],nz=grid->dimmax[2]-grid->dimmin[2]+1;
  gaint t=grid->dimmin[3],status,linear,reverse[3]={0,pfi->yrflg,pfi->zrflg};
  gadouble value;
  void *native;
  rc=gaadios_plan_grid(pfi,pvar,grid,&plan);
  if (rc) return rc;
  if (plan.scalar) return -1;
  size=nx*ny*(size_t)nz;
  status=gaadios_time_available(pfi,pvar,plan.variable,t);
  if (status<0) return 1;
  if (!status) { gaadios_set_undefined(pfi,size,values,mask); return 0; }
  for (d=(gaint)plan.ndims-1;d>=0;d--) {
    g=pvar->units[d]<=-100 && pvar->units[d]>=-102 ? -100-(gaint)pvar->units[d] : -1;
    if (g==2) {
      plan.start[d]=pfi->zrflg ? pvar->levels-grid->dimmax[2] : grid->dimmin[2]-1;
      plan.count[d]=nz;
    }
    stride[d]=n;
    if (plan.count[d]>SIZE_MAX/n) return -1;
    n*=plan.count[d];
    if (g>=0) axis[g]=stride[d];
  }
  type_size=gaadios_type_size(plan.type);
  if (!type_size || n>SIZE_MAX/type_size) return -1;
  plan.nvalues=n;
  native=galloc(n*type_size,"adiosvolume");
  if (!native) return 1;
  if (gaadios_fetch(pfi,&plan,t,1,1,&status,type_size,native)) {
    gree(native,"adiosvolume"); return 1;
  }
  gaadios_missing_bounds(pvar,&missing);
  linear=!reverse[1] && !reverse[2] && axis[0]==1 && axis[1]==nx && axis[2]==nx*ny;
#if USEOPENMP == 1
#pragma omp parallel for schedule(static) private(coord,g,index,value) \
    if(ga_omp_parallelize(size>INT_MAX ? INT_MAX : (gaint)size))
#endif
  for (pos=0;pos<size;pos++) {
    index=pos;
    if (!linear) {
      coord[0]=pos%nx; coord[1]=(pos/nx)%ny; coord[2]=pos/(nx*ny);
      index=0;
      for (g=0;g<3;g++) {
        size_t count=g==0 ? nx : g==1 ? ny : (size_t)nz;
        index+=(reverse[g] ? count-1-coord[g] : (size_t)coord[g])*axis[g];
      }
    }
    value=plan.type==adios2_type_float ? (gadouble)((float *)native)[index] :
          plan.type==adios2_type_double ? ((gadouble *)native)[index] : gaadios_value(native,plan.type,index);
    mask[pos]=!gaadios_missing_test(&missing,value);
    values[pos]=mask[pos] ? value : pfi->undef;
  }
  gree(native,"adiosvolume"); return 0;
}

gaint gaadios_read_grid (struct gafile *pfi, struct gavar *pvar,
                          struct gagrid *pgrid, gadouble *gr, char *gru) {
  struct gaadios_plan plan;
  size_t type_size;
  gaint rc, t, time_status;
  void *native;
  const char *name;

  /* A non-periodic horizontal request may include missing cells beyond
     the file. Read its valid rectangle once instead of falling back to
     one get (and often one decompression) per row. */
  if (pgrid->idim<=1 && pgrid->jdim<=1 && !pfi->ppflag &&
      !pfi->tmplat && !pgrid->toff &&
      (!pfi->wrap || (pgrid->dimmin[0]>=1 && pgrid->dimmax[0]<=pfi->dnum[0])) &&
      (pgrid->dimmin[0]<1 || pgrid->dimmax[0]>pfi->dnum[0] ||
       pgrid->dimmin[1]<1 || pgrid->dimmax[1]>pfi->dnum[1])) {
    struct gagrid sub=*pgrid;
    gadouble *values;
    char *mask;
    size_t n,i,j,io=0,jo=0;
    gaint d;
    for (d=0;d<2;d++) {
      if (sub.dimmin[d]<1) sub.dimmin[d]=1;
      if (sub.dimmax[d]>pfi->dnum[d]) sub.dimmax[d]=pfi->dnum[d];
      if (sub.dimmin[d]>sub.dimmax[d]) {
        gaadios_set_undefined(pfi,(size_t)pgrid->isiz*pgrid->jsiz,gr,gru);
        return 0;
      }
    }
    sub.isiz=sub.idim<0 ? 1 : sub.dimmax[sub.idim]-sub.dimmin[sub.idim]+1;
    sub.jsiz=sub.jdim<0 ? 1 : sub.dimmax[sub.jdim]-sub.dimmin[sub.jdim]+1;
    n=(size_t)sub.isiz*sub.jsiz;
    if (n>SIZE_MAX/sizeof(*values)) return -1;
    values=galloc(n*sizeof(*values),"adios2pad");
    mask=galloc(n,"adios2padmask");
    if (!values || !mask) {
      if (values) gree(values,"adios2pad");
      if (mask) gree(mask,"adios2padmask");
      return -1;
    }
    rc=gaadios_read_grid(pfi,pvar,&sub,values,mask);
    if (!rc) {
      gaadios_set_undefined(pfi,(size_t)pgrid->isiz*pgrid->jsiz,gr,gru);
      if (sub.idim>=0) io=sub.dimmin[sub.idim]-pgrid->dimmin[sub.idim];
      if (sub.jdim>=0) jo=sub.dimmin[sub.jdim]-pgrid->dimmin[sub.jdim];
      for (j=0;j<(size_t)sub.jsiz;j++) for (i=0;i<(size_t)sub.isiz;i++) {
        size_t dst=(j+jo)*pgrid->isiz+i+io,src=j*sub.isiz+i;
        gr[dst]=values[src]; gru[dst]=mask[src];
      }
      pgrid->undef=pfi->undef;
    }
    gree(values,"adios2pad"); gree(mask,"adios2padmask");
    return rc;
  }

  rc = gaadios_plan_grid(pfi,pvar,pgrid,&plan);
  if (rc) return rc;
  name = gaadios_varname(pvar);
  t = pgrid->dimmin[3];
  time_status = gaadios_time_available(pfi,pvar,plan.variable,t);
  if (time_status<0) {
    gaprntf (0,"BP5 I/O Error: Unable to query time metadata for '%s'\n",name);
    return 1;
  }
  if (time_status==0) {
    gaadios_set_undefined(pfi,plan.isiz*plan.jsiz,gr,gru);
    pgrid->undef = pfi->undef;
    return 0;
  }
  type_size = gaadios_type_size(plan.type);
  if (!type_size || plan.nvalues>SIZE_MAX/type_size) {
    gaprnt(0,"BP5 I/O Error: Requested grid buffer is too large\n");
    return 1;
  }
  native = galloc(plan.nvalues*type_size,"adios2grid");
  if (!native) {
    gaprnt(0,"BP5 I/O Error: Unable to allocate grid buffer\n");
    return 1;
  }
  rc = gaadios_fetch(pfi,&plan,t,1,1,&time_status,type_size,native);
  if (rc) {
    if (rc==1) {
      gaprntf (0,"BP5 I/O Error: Grid read failed for variable '%s'\n",name);
    }
    gree(native,"adios2grid");
    return 1;
  }
  gaadios_plan_convert(pfi,pvar,&plan,native,gr,gru);
  pgrid->undef = pfi->undef;
  gree(native,"adios2grid");
  return 0;
}

/*
 * Read n grids shaped like pgrid, at times t0, t0+incr, ..., into gr and gru
 * one after another. Many of them go into one request, so ADIOS2 serves them
 * on its reader threads instead of one at a time; the copies into GrADS grids
 * then run on the calculation threads. Each grid is exactly what
 * gaadios_read_grid returns for that time.
 * Returns -1 for a request it does not cover, so the caller reads step by step.
 */
gaint gaadios_read_steps (struct gafile *pfi, struct gavar *pvar,
                          struct gagrid *pgrid, gaint t0, gaint n, gaint incr,
                          gadouble *gr, char *gru) {
  struct gaadios_plan plan;
  size_t type_size, points;
  gaint rc, k, t, *status;
  char *native;
  const char *name;

  if (n<1 || incr<1) return -1;
  rc = gaadios_plan_grid(pfi,pvar,pgrid,&plan);
  if (rc) return rc;
  name = gaadios_varname(pvar);
  points = plan.isiz*plan.jsiz;
  type_size = gaadios_type_size(plan.type);
  if (!type_size || plan.nvalues>SIZE_MAX/type_size/(size_t)n) return -1;
  status = (gaint *)galloc(sizeof(gaint)*(size_t)n,"adios2steps");
  native = (char *)galloc(plan.nvalues*type_size*(size_t)n,"adios2stepdata");
  if (!status || !native) {
    if (status) gree(status,"adios2steps");
    if (native) gree(native,"adios2stepdata");
    return -1;
  }

  for (k=0;k<n && !rc;k++) {
    t = t0+k*incr;
    status[k] = (t<1 || t>pfi->dnum[3]) ? 0 :
                gaadios_time_available(pfi,pvar,plan.variable,t);
    if (status[k]<0) {
      gaprntf (0,"BP5 I/O Error: Unable to query time metadata for '%s'\n",name);
      rc = 1;
    }
  }
  if (!rc) {
    rc = gaadios_fetch(pfi,&plan,t0,n,incr,status,type_size,native);
    if (rc==1) {
      gaprntf (0,"BP5 I/O Error: Grid read failed for variable '%s'\n",name);
    }
  }
  if (rc) {
    rc = 1;
    goto done;
  }

#if USEOPENMP == 1
#pragma omp parallel for schedule(static) \
    if(ga_omp_parallelize(points*(size_t)n>(size_t)INT_MAX ? INT_MAX : (gaint)(points*(size_t)n)))
#endif
  for (k=0;k<n;k++) {
    if (status[k]==0)
      gaadios_set_undefined(pfi,points,gr+(size_t)k*points,gru+(size_t)k*points);
    else
      gaadios_plan_convert(pfi,pvar,&plan,native+(size_t)k*plan.nvalues*type_size,
                           gr+(size_t)k*points,gru+(size_t)k*points);
  }

done:
  gree(status,"adios2steps");
  gree(native,"adios2stepdata");
  return rc;
}
