/* Copyright (C) 1988-2018 by George Mason University. See file COPYRIGHT for more information. */
/* Modified in 2026 for ADIOS2 BP5 descriptors and safe attribute parsing; see COPYING. */

/* Authored by B. Doty */

#ifdef HAVE_CONFIG_H
#include "config.h"
/* If autoconfed, only include malloc.h when it's present */
#ifdef HAVE_MALLOC_H
#include <malloc.h>
#endif
#else /* undef HAVE_CONFIG_H */
#include <malloc.h>
#endif /* HAVE_CONFIG_H */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <limits.h>
#include <sys/stat.h>
#include "grads.h"

extern struct gamfcmn mfcmn;
static FILE *pdfi;       /* File descriptor for pdef file */
FILE *descr;             /* File descriptor pointer */

void ll2eg  (gaint, gaint, gadouble *, gadouble, gadouble, gadouble *, gadouble *, gadouble *);
void ll2pse (gaint, gaint, gadouble *, gadouble, gadouble, gadouble *, gadouble *);
void ll2ops (gadouble *, gadouble , gadouble , gadouble *, gadouble *);


/* Read the next line of a descriptor, without the blanks before it. rec gets it
   in lower case and mrec as it is; pointers into the line before are of no use
   any more. A tab is a blank, but for the texts of attributes. Returns 1 at the
   end of the file. */

gaint garecnext (struct garec *line, FILE *f) {
char *more;
gaint n,i;

  n = gagetline (f,&line->mrec,&line->msize);
  if (n<0) return (1);
  if (n>0 && line->mrec[n-1]=='\r') line->mrec[--n] = '\0';
  for (i=0; line->mrec[i]==' ' || line->mrec[i]=='\t'; i++) ;
  if (i>0) memmove (line->mrec,line->mrec+i,n-i+1);
  if (*(line->mrec)!='@') for (more=line->mrec; *more; more++) if (*more=='\t') *more = ' ';
  if (line->rsize<line->msize) {
    more = (char *)realloc(line->rec,line->msize);
    if (more==NULL) {
      gaprnt (0,"Memory allocation error reading a descriptor file\n");
      return (1);
    }
    line->rec = more;
    line->rsize = line->msize;
  }
  strcpy (line->rec,line->mrec);
  lowcas (line->rec);
  return (0);
}

void garecfree (struct garec *line) {
  free (line->rec);
  free (line->mrec);
  free (line->first);
  memset (line,0,sizeof(struct garec));
}

/* The line that something is wrong with */

void garecshow (struct garec *line) {
char *rec;
  rec = line->first ? line->first : line->mrec;
  if (rec==NULL) return;
  gaprntf (0,"  --> %.1000s%s\n",rec,strlen(rec)>1000 ? " ..." : "");
}

/* ---- reading a descriptor ---- */

/* What the functions below return, besides 0: they have said what is wrong, and */

#define BADLINE 1                  /* the line that it is in is to be shown */
#define BADFILE 2                  /* there is nothing more to say */
#define NOMEMORY 3                 /* or they have not said it: there is no memory */

/* The records that have to be there */

enum {HASX=1, HASY=2, HASZ=4, HAST=8, HASUNDEF=16, HASDSET=32, HASVARS=64};
#define HASTITLE 128               /* and this one that does not */

/* What there is to know while a descriptor is read, besides what goes into the
   gafile */

struct ddf {
  struct gafile *pfi;
  struct xdf *xdf;                 /* what the descriptor of xdfopen tells; NULL for that of open */
  char *name;                      /* of the descriptor, for the names that begin with ^ */
  gaint mflag;                     /* that of gaddes */
  struct garec line;               /* the line, and the words of it */
  struct gaargs args;
  gaint has;
  long head,tail;                  /* headerbytes and trailerbytes */
  char *pairs;                     /* what vectorpairs lists */
  gaint pdefread,pdefbytes;        /* how the file of pdef is read */
  gaint mcnt,maxlv;                /* how many times a map of stations has, and the most levels */
};

/* Go to the next line.  Returns 0 at the end of the file. */

static gaint nextline (struct ddf *d) {
  if (garecnext(&(d->line),descr)) return (0);
  d->args.cmd = d->args.at = d->line.rec;
  d->args.com = d->line.mrec;
  return (1);
}

static gaint wrong (const char *what) {
  gaprntf (0,"Open Error:  %s\n",what);
  return (BADLINE);
}

/* A line that is no record is a comment, or it has an attribute.  Returns 0 if
   it was dealt with. */

static gaint comment (struct ddf *d) {
char *said=d->line.mrec;
  if (strncmp(said,"*:attr",6) && *said!='@') return (0);
  return (ddfattr(said,d->pfi)==-1 ? BADFILE : 0);
}

static gaint isrecord (const struct ddf *d) {
  return (isalnum((unsigned char)*(d->line.mrec)));
}

/* The name of a file, where ^ stands for the directory of the descriptor */

static void filename (struct ddf *d, char *name, size_t size) {
char *said=argsaid(&(d->args));
  if (*said=='^' || *said=='$' || *said=='~') fnmexp (name,size,said,d->name);
  else getwrd (name,said,size-1);
}

/* A length in bytes.  A mistake is only warned of. */

static gaint bytes (struct ddf *d, long *length, long otherwise, const char *missing, const char *invalid) {
  if (!argnext(&(d->args))) gaprntf (1,"%s\n",missing);
  else if (longprs(d->args.at,length)==NULL) {
    gaprntf (1,"%s\n",invalid);
    *length = otherwise;
  }
  return (0);
}


/* ---- the records of a descriptor ---- */

static gaint ddfbyteswapped (struct ddf *d) {
  d->pfi->bswap = 1;
  return (0);
}

static gaint ddffileheader (struct ddf *d) {
  return (bytes(d,&(d->pfi->fhdr),0,"Description file warning: Missing fileheader length","Fileheader record invalid"));
}

static gaint ddfcachesize (struct ddf *d) {
  return (bytes(d,&(d->pfi->cachesize),-1,"Description file warning: Missing cachesize value","cachesize value invalid"));
}

static gaint ddfxyheader (struct ddf *d) {
  return (bytes(d,&(d->pfi->xyhdr),0,"Description file warning: Missing xy grid header length","xy grid header length invalid"));
}

static gaint ddfxytrailer (struct ddf *d) {
  return (bytes(d,&(d->pfi->xytrlr),0,"Description file warning: Missing xy grid trailer length","xy grid trailer length invalid"));
}

static gaint ddfheaderbytes (struct ddf *d) {
  return (bytes(d,&(d->head),0,"headerbytes/theader record invalid","headerbytes/theader record invalid"));
}

static gaint ddftrailerbytes (struct ddf *d) {
  return (bytes(d,&(d->tail),0,"Trailerbytes record invalid","Trailerbytes record invalid"));
}

static gaint ddftitle (struct ddf *d) {
  d->has |= HASTITLE;
  if (!argnext(&(d->args))) gaprnt (1,"Description file warning: Missing title string\n");
  else getstr (d->pfi->title,argsaid(&(d->args)),sizeof(d->pfi->title)-1);
  return (0);
}

static gaint ddfdset (struct ddf *d) {
  if (!argnext(&(d->args))) {
    gaprnt (0,"Descriptor File Error:  Data file name is missing\n");
    return (BADLINE);
  }
  filename (d,d->pfi->name,sizeof(d->pfi->name));
  d->has |= HASDSET;
  return (0);
}

/* stnmap and index */

static gaint ddfmap (struct ddf *d) {
char name[4096];
  if (!argnext(&(d->args))) return (wrong("Station or Index Map file name is missing"));
  filename (d,name,sizeof(name));
  if (d->pfi->mnam) gree(d->pfi->mnam,"mnam");
  d->pfi->mnam = (char *)galloc(strlen(name)+1,"mnam");
  if (d->pfi->mnam==NULL) return (NOMEMORY);
  strcpy (d->pfi->mnam,name);
  return (0);
}

/* The name of an attribute, in the place of the one before */

static gaint attribute (struct ddf *d, char **name) {
  if (*name) gree(*name,"attribute");
  *name = argword(&(d->args));
  return (*name==NULL ? NOMEMORY : 0);
}

static gaint ddfunpack (struct ddf *d) {
struct gafile *pfi=d->pfi;
gaint scale,offset=0;
  if (!argnext(&(d->args))) {
    gaprnt (1,"Descriptor File Warning: Missing attribute names in unpack record\n");
    return (0);
  }
  if (attribute(d,&(pfi->scattr))) return (NOMEMORY);
  scale = !argis(&(d->args),"null");
  if (!argnext(&(d->args))) gaprnt (1,"Descriptor File Warning: No offset attribute name in unpack record\n");
  else {
    if (attribute(d,&(pfi->ofattr))) return (NOMEMORY);
    offset = !argis(&(d->args),"null");
  }
  pfi->packflg = scale ? (offset ? 2 : 1) : (offset ? 3 : 0);
  return (0);
}

static gaint ddfundef (struct ddf *d) {
struct gafile *pfi=d->pfi;
gadouble near;
  if (!argnext(&(d->args))) return (wrong("Missing undef value"));
  if (!argisdbl(&(d->args),&(pfi->undef))) return (wrong("Invalid undef value"));
  if (argnext(&(d->args))) {       /* the attribute that has it */
    if (attribute(d,&(pfi->undefattr))) return (NOMEMORY);
    pfi->undefattrflg = 1;
    if (argnext(&(d->args))) {     /* and another one */
      if (attribute(d,&(pfi->undefattr2))) return (NOMEMORY);
      pfi->undefattrflg = 2;
    }
  }
  near = fabs(pfi->undef/EPSILON); /* the limits are for binary and station data */
  pfi->ulow = pfi->undef-near;
  pfi->uhi = pfi->undef+near;
  d->has |= HASUNDEF;
  return (0);
}

static gaint ddftoff (struct ddf *d) {
struct gafile *pfi=d->pfi;
  if (!argnext(&(d->args))) return (wrong("Missing toff value"));
  if (!argisint(&(d->args),&(pfi->tlpst)) || pfi->tlpst<0) return (wrong("Invalid toff value"));
  if ((d->has & HAST) && pfi->tlpst>=pfi->dnum[3]) return (wrong("Invalid toff value"));
  pfi->tlpflg = 1;
  return (0);
}

static gaint ddfvectorpairs (struct ddf *d) {
  if (!argnext(&(d->args))) gaprnt (1,"Description file warning: No vector pairs listed\n");
  else {
    if (d->pairs) gree(d->pairs,"argtext");
    d->pairs = argtext(&(d->args),"",0);
    if (d->pairs==NULL) return (NOMEMORY);
  }
  return (0);
}

/* format is an old name for it */

static gaint ddfoptions (struct ddf *d) {
struct gafile *pfi=d->pfi;
struct gaargs *a=&(d->args);
  if (!argnext(a)) {
    gaprnt (1,"Description file warning: Missing options keyword\n");
    return (0);
  }
  do {
    if (argis(a,"yrev")) pfi->yrflg = 1;
    else if (argis(a,"zrev")) pfi->zrflg = 1;
    else if (argis(a,"template")) pfi->tmplat = 1;
    else if (argis(a,"365_day_calendar")) pfi->calendar = 1;
    else if (d->xdf) return (wrong("Invalid options keyword"));      /* the rest is not for NetCDF and HDF */
    else if (argis(a,"sequential")) pfi->seqflg = 1;
    else if (argis(a,"byteswapped")) pfi->bswap = 1;
#if GRIB2
    else if (argis(a,"pascals")) pfi->pa2mb = 1;
#endif
    else if (argis(a,"big_endian")) { if (!BYTEORDER) pfi->bswap = 1; }
    else if (argis(a,"little_endian")) { if (BYTEORDER) pfi->bswap = 1; }
    else return (wrong("Data file type invalid"));
  } while (argnext(a));
  return (0);
}

/* What %ch in the name of a template stands for: from this time to that one a text, and so on */

static gaint ddfchsub (struct ddf *d) {
struct gaargs *a=&(d->args);
struct gachsub **last,*sub;
gaint from,to,ok=1;

  for (last=&(d->pfi->pchsub1); *last; last=&((*last)->forw));
  while (argnext(a)) {
    ok = argisint(a,&from) && argnext(a);
    if (ok && argis(a,"*")) to = -99;                  /* to the end */
    else ok = ok && argisint(a,&to);
    if (!ok || !(ok=argnext(a))) break;
    sub = (struct gachsub *)galloc(sizeof(struct gachsub),"chsub");
    if (sub==NULL) return (NOMEMORY);
    sub->forw = NULL;
    sub->t1 = from;
    sub->t2 = to;
    sub->ch = argword(a);
    *last = sub;
    last = &(sub->forw);
    if (sub->ch==NULL) return (NOMEMORY);
  }
  if (!ok) gaprnt (1,"Description file warning: Invalid chsub record; Ignored\n");
  return (0);
}


/* ---- what kind of file it is ---- */

static gaint ddfdtype (struct ddf *d) {
struct gafile *pfi=d->pfi;
struct gaargs *a=&(d->args);
size_t i;

  if (!argnext(a)) {
    gaprnt (1,"Description file warning: Missing data type\n");
    gaprnt (1,"   Assuming data file type is grid\n");
    return (0);
  }
  if (argis(a,"station") || argis(a,"bufr")) {
    pfi->type = 2;
    d->has |= HASX|HASY|HASZ;
    if (argis(a,"station")) {
      pfi->idxflg = 1;
      return (0);
    }
    pfi->bufrflg = 1;
    pfi->idxflg = 0;
    d->mflag = 0;                  /* there is no map of the stations */
    if (pfi->bufrinfo==NULL) pfi->bufrinfo = (struct bufrinfo *)galloc(sizeof(struct bufrinfo),"bufrinfo");
    if (pfi->bufrinfo==NULL) return (NOMEMORY);
    for (i=0; i<sizeof(struct bufrinfo)/sizeof(gaint); i++) ((gaint *)pfi->bufrinfo)[i] = -999;
    return (0);
  }
  if (argis(a,"grib")) {
    pfi->idxflg = 1;
    if (argnext(a) && !argisint(a,&(pfi->grbgrd))) {
      gaprnt (1,"Description file warning: Invalid GRIB option\n");
      pfi->grbgrd = -999;
    }
    return (0);
  }
#if GRIB2
  if (argis(a,"grib2")) { pfi->idxflg = 2; return (0); }
#endif
  if (argis(a,"bp5") || argis(a,"adios2")) {
#if USEADIOS2==1
    pfi->adios2flg = 1;
    return (0);
#else
    gaprnt (0,"Open Error: This build does not include ADIOS2 BP5 support\n");
    return (BADLINE);
#endif
  }
#if USENETCDF
  if (argis(a,"netcdf")) { pfi->ncflg = 1; return (0); }
#endif
#if USEHDF
  if (argis(a,"hdfsds") || argis(a,"hdf4")) { pfi->ncflg = 2; return (0); }
#endif
#if USEHDF5
  if (argis(a,"hdf5_grid")) { pfi->ncflg = 3; return (0); }
#endif
  return (wrong("Data file type invalid"));
}

/* Where BUFR has the coordinates of its reports: a pair of numbers, x,y */

static gaint pairof (char **ch, gaint *xy) {
gaint i;
  for (i=0; i<2; i++) {
    if ((*ch=intprs(*ch,xy+i))==NULL || xy[i]==-999) return (0);
    while (**ch==' ') (*ch)++;
    if ((**ch==',')!=(i==0)) return (0);
    if (i==1) break;
    (*ch)++;
    while (**ch==' ') (*ch)++;
  }
  return (1);
}

/* xvar, yvar, zvar, and stid have one pair */

static gaint ddfpair (struct ddf *d) {
struct bufrinfo *info=d->pfi->bufrinfo;
const char *name=argis(&(d->args),"xvar") ? "XVAR" : argis(&(d->args),"yvar") ? "YVAR" : argis(&(d->args),"zvar") ? "ZVAR" : "STID";
char *ch;
  if (info==NULL) return (wrong("a DTYPE BUFR entry must come first"));
  if (!argnext(&(d->args))) gaprntf (1,"Description file warning: Missing x,y pair for %s entry\n",name);
  else {
    ch = d->args.at;
    if (!pairof(&ch,*name=='X' ? info->lonxy : *name=='Y' ? info->latxy : *name=='Z' ? info->levxy : info->stidxy)) {
      return (wrong("Invalid x,y pair"));
    }
  }
  return (0);
}

/* tvar and toffvar have one for each part of a time, with its name in front */

static gaint ddfpairs (struct ddf *d) {
gaint what,offset=argis(&(d->args),"toffvar");
const char *name=offset ? "TOFFVAR" : "TVAR";
struct bufrtimeinfo *info;
gaint *to[6];
char *ch;

  if (d->pfi->bufrinfo==NULL) return (wrong("a DTYPE BUFR entry must come first"));
  info = offset ? &(d->pfi->bufrinfo->offset) : &(d->pfi->bufrinfo->base);
  to[0] = info->yrxy; to[1] = info->moxy; to[2] = info->dyxy;
  to[3] = info->hrxy; to[4] = info->mnxy; to[5] = info->scxy;
  if (!argnext(&(d->args))) {
    gaprntf (1,"Description file warning: Missing x,y pairs for %s entry\n",name);
    return (0);
  }
  while (nxtwrd(d->args.at)!=NULL) {
    if (!argoneof(&(d->args),"yr mo dy hr mn sc",&what) || !argnext(&(d->args))) return (wrong("Invalid x,y pair"));
    ch = d->args.at;
    if (!pairof(&ch,to[what])) return (wrong("Invalid x,y pair"));
    d->args.at = ch;               /* at the next word, or at the end */
  }
  return (0);
}


/* ---- axes ---- */

/* How many points an axis has, with a blank behind it */

static gaint axissize (struct ddf *d, gaint dim) {
static const char *names="XYZTE";
struct gafile *pfi=d->pfi;
char *end=NULL;
  if (argnext(&(d->args))) end = intprs(d->args.at,&(pfi->dnum[dim]));
  if (end==NULL) return (wrong("Missing or invalid dimension size."));
  if (pfi->dnum[dim]<1) {
    gaprntf (1,"Warning: Invalid %cDEF syntax in %s -- Changing size of %c axis from %d to 1 \n",
             names[dim],pfi->dnam,names[dim],pfi->dnum[dim]);
    pfi->dnum[dim] = 1;
  }
  if (dim<4 && *end!=' ' && *end!='\t') return (wrong("Missing or invalid dimension size."));
  return (0);
}

/* Another record for the same axis counts instead of the one before */

static void again (struct gafile *pfi, gaint dim) {
  if (pfi->grvals[dim]) gree(pfi->grvals[dim],"vals1");
  pfi->grvals[dim] = pfi->abvals[dim] = NULL;
}

/* xdef, ydef, and zdef: from the size on */

static gaint axisvalues (struct ddf *d, gaint dim) {
static const struct {const char *name; gadouble *(*make)(gaint, gaint);} gaussian[] = {
  {"gausr40",gagaus},{"mom32",gamo32},{"gaust62",gagst62},{"gausr30",gags30},{"gausr20",gags20},{"gausr15",gags15}};
struct gafile *pfi=d->pfi;
struct gaargs *a=&(d->args);
gaint first,rc,i;
gadouble *vals;

  if (axissize(d,dim)) return (BADLINE);
  if (!argnext(a)) return (wrong("Missing or invalid dimension scaling type"));
  again (pfi,dim);
  if (argis(a,"linear")) {
    rc = deflin(a->at,pfi,dim,0);
    if (dim==0 && rc==0 && fabs(pfi->dnum[0]*pfi->grvals[0][0]-360.0)<0.01) pfi->wrap = 1;    /* all around */
  }
  else if (argis(a,"levels")) rc = deflev(a->at,&(d->line),pfi,dim);
  else {
    for (i=0; i<6 && !argis(a,gaussian[i].name); i++);
    if (dim!=1 || i==6) return (wrong("Missing or invalid dimension scaling type"));
    if (!argint(a,&first)) return (wrong("Missing or invalid dimension starting value"));
    vals = gaussian[i].make(first,pfi->dnum[1]);
    if (vals==NULL) return (BADLINE);
    pfi->grvals[1] = pfi->abvals[1] = vals;
    pfi->ab2gr[1] = lev2gr;
    pfi->gr2ab[1] = gr2lev;
    pfi->linear[1] = 0;
    rc = 0;
  }
  if (rc) return (rc==-1 ? NOMEMORY : BADLINE);
  d->has |= 1<<dim;                /* HASX, HASY, and HASZ */
  return (0);
}

static gaint ddfaxis (struct ddf *d) {
gaint dim=*(d->args.at)-'x';
  return (d->pfi->type==2 ? 0 : axisvalues(d,dim));
}

static gaint ddftdef (struct ddf *d) {
struct gafile *pfi=d->pfi;
struct gaargs *a=&(d->args);
struct dt none={-1000,-1000,-1000,0,0,0},start,step;
gaint months;
gadouble minutes;
gadouble *vals;
char *end;

  if (axissize(d,3)) return (BADLINE);
  if (!argnext(a) || !argis(a,"linear")) return (wrong("Missing or invalid dimension scaling type"));
  if (!argnext(a)) return (wrong("Start Time missing in tdef card starting value"));
  end = adtprs(a->at,&none,&start);
  if (end==NULL) return (wrong("Invalid start time in tdef card starting value"));
  if ((*end!=' ' && *end!='\t') || start.yr==-1000 || start.mo==-1000 || start.dy==-1000) {
    return (wrong("Missing or invalid dimension starting value"));
  }
  if (!argnext(a)) return (wrong("Time increment missing in tdef\n use 1 for single time data"));
  if (rdtprs(a->at,&step)==NULL) return (wrong("Invalid time increment in tdef\n use 1 for single time data"));
  months = step.yr*12+step.mo;
  minutes = step.dy*1440.0+step.hr*60.0+step.mn+step.ns/(gadouble)GA_MIN_NS;
  if (months && step.ns) return wrong("Seconds cannot be combined with a month increment");
  if (months==0 && minutes==0) return (wrong("0 time increment in tdef\n use 1 for single time data"));
  vals = (gadouble *)galloc(8*sizeof(gadouble),"tvals5");
  if (vals==NULL) return (NOMEMORY);
  again (pfi,3);
  vals[0] = start.yr;
  vals[1] = start.mo;
  vals[2] = start.dy;
  vals[3] = start.hr;
  vals[4] = start.mn+start.ns/(gadouble)GA_MIN_NS;
  vals[5] = months;
  vals[6] = minutes;
  vals[7] = -999.9;
  pfi->grvals[3] = pfi->abvals[3] = vals;
  pfi->linear[3] = 1;
  d->has |= HAST;
  return (0);
}


/* ---- ensembles ---- */

/* The axis of an ensemble, which is always 1, 2, 3, and so on, and its members,
   with numbers for names and without times yet.  Returns 1 if there is no
   memory. */

gaint gamembers (struct gafile *pfi) {
gadouble *vals=(gadouble *)galloc(6*sizeof(gadouble),"evals2");
struct gaens *ens;
char number[16];
gaint i,j;

  if (vals==NULL) return (1);
  again (pfi,4);
  if (pfi->ens1) gree(pfi->ens1,"ens4");
  pfi->ens1 = NULL;
  vals[0] = 1.0; vals[1] = 0.0; vals[2] = -999.9;
  vals[3] = 1.0; vals[4] = 0.0; vals[5] = -999.9;
  pfi->grvals[4] = vals;
  pfi->abvals[4] = vals+3;
  pfi->ab2gr[4] = liconv;
  pfi->gr2ab[4] = liconv;
  pfi->linear[4] = 1;
  ens = (struct gaens *)galloc((size_t)pfi->dnum[4]*sizeof(struct gaens),"ens4");
  if (ens==NULL) return (1);
  memset (ens,0,(size_t)pfi->dnum[4]*sizeof(struct gaens));
  for (i=0; i<pfi->dnum[4]; i++) {
    snprintf (number,sizeof(number),"%d",i+1);
    ens[i].name = gakeep(number,strlen(number));
    ens[i].gt = 1;
    for (j=0; j<4; j++) ens[i].grbcode[j] = -999;
  }
  pfi->ens1 = ens;
  return (0);
}

/* A line of edef: a name, how many times, the first of them, and up to four
   codes of GRIB2 */

static gaint member (struct ddf *d, struct gaens *ens) {
struct gaargs *a=&(d->args);
struct dt none={-1000,-1000,-1000,0,0,0};
char *ch;
gaint i;

  if (getenm(ens,d->line.mrec)) return (wrong("Invalid ensemble name"));
  if (!argint(a,&(ens->length)) || !argnext(a) || adtprs(a->at,&none,&(ens->tinit))==NULL ||
      ens->tinit.yr==-1000 || ens->tinit.mo==-1000 || ens->tinit.dy==-1000) return (wrong("Invalid ensemble record"));
  if (!argnext(a)) return (0);
  ch = a->at;
  for (i=0; ; i++) {
    if (i>3 || (ch=intprs(ch,ens->grbcode+i))==NULL) return (wrong("Invalid ensemble grib codes"));
    while (*ch==' ') ch++;
    if (*ch!=',') return (0);
    ch++;
    while (*ch==' ') ch++;
  }
}

/* names: a list of them, on this line or on more */

static gaint membernames (struct ddf *d) {
struct gaargs *a=&(d->args);
gaint i;
  for (i=0; i<d->pfi->dnum[4]; i++) {
    if (!argnext(a)) {
      if (!nextline(d)) return (wrong("EOF occurred reading ensemble names"));
      while (*(a->at)==' ' || *(a->at)=='\t') (a->at)++;
      if (*(a->at)=='\0') return (wrong("Blank record found in EDEF data"));
    }
    if (getenm(d->pfi->ens1+i,argsaid(a))) return (wrong("Invalid ensemble name"));
  }
  return (0);
}

static gaint ddfedef (struct ddf *d) {
struct gafile *pfi=d->pfi;
struct gaargs *a=&(d->args);
gaint i,rc;

  if (axissize(d,4)) return (BADLINE);
  if (gamembers(pfi)) return (NOMEMORY);

  if (argnext(a)) {
    if (argis(a,"names")) return (membernames(d));
    gaprnt (1,"Invalid syntax in EDEF statement: \"names\" not found\n");
    return (wrong("Invalid ensemble keyword"));
  }

  for (i=0; i<pfi->dnum[4]; ) {    /* a line for each, up to endedef */
    if (!nextline(d)) return (wrong("EOF occurred reading ensemble names"));
    if (!isrecord(d)) rc = comment(d);
    else if (argis(a,"endedef")) {
      gaprnt (0,"Open Error:  Unexpected ENDEDEF record\n");
      gaprntf (2,"Was expecting %i records.  Found %i.\n",pfi->dnum[4],i);
      rc = BADLINE;
    }
    else rc = member(d,pfi->ens1+(i++));
    if (rc) return (rc);
  }
  do {
    if (!nextline(d)) {
      gaprnt (0,"Open Error:  Missing ENDEDEF statement.\n");
      return (BADFILE);
    }
    if (argis(a,"endedef")) return (0);
    if (isrecord(d)) {
      gaprntf (0,"Open Error:  Looking for \"ENDEDEF\", found \"%s\" instead.\n",d->line.mrec);
      return (BADLINE);
    }
  } while (!(rc=comment(d)));
  return (rc);
}


/* ---- variables ---- */

/* Behind a number in a field with commas in between: is there another one?  It
   is 1 if there is, 0 if the field ends, and -1 if the line ends. */

static gaint another (char **ch) {
  while (**ch==' ') (*ch)++;
  if (**ch=='\0' || **ch=='\n') return (-1);
  if (**ch!=',') return (0);
  (*ch)++;
  return (1);
}

/* The line of vars for variable n.  Returns 0 if something is wrong with it. */

static gaint variable (struct ddf *d, gaint n) {
static const char *dims="xyzte";
struct gafile *pfi=d->pfi;
struct gavar *pvar=pfi->pvar1+n;
char *ch;
const char *dim;
gaint i,more;
size_t len;

  memset (pvar,0,sizeof(struct gavar));
  pvar->abbrv = pvar->longnm = pvar->varnm = "";
  pvar->ncvid = pvar->sdvid = pvar->h5vid = -999;
#if USEHDF5==1
  pvar->h5varflg = pvar->dataspace = -999;
#endif
  pvar->scale = 1;
  pvar->undef = -9.99e8;
  pvar->vecpair = -999;
  for (i=0; i<48; i++) pvar->units[i] = -999;

  if (getvnm(pvar,d->line.mrec) || !argnext(&(d->args))) return (0);
  ch = d->args.at;

  /* How many levels, and behind it codes of GRIB2 for them, some of which can
     be left out, in units 8 to 14 */
  if ((ch=intprs(ch,&(pvar->levels)))==NULL) return (0);
  for (i=8; (more=another(&ch))>0; ) {
    i++;
    while (*ch==',') { ch++; i++; }
    while (*ch==' ') ch++;
    if (*ch=='\0' || i>15 || (ch=getdbl(ch,&(pvar->units[i-1])))==NULL) return (0);
  }
  if (more<0) return (0);

  /* More codes of GRIB2, from 16 on */
  if (*ch=='a') {
    pvar->g2aflg = 1;
    ch++;
    i = 16;
    do {
      while (*ch==' ') ch++;
      if (*ch=='\0' || i>47 || (ch=getdbl(ch,&(pvar->units[i++])))==NULL) return (0);
    } while ((more=another(&ch))>0);
    if (more<0) return (0);
  }

  /* The units field: numbers, or for NetCDF, HDF, and BP5 the dimensions, with
     fixed places in some of them */
  i = 0;
  do {
    while (*ch==' ') ch++;
    if (*ch=='\0' || i>8) return (0);
    dim = strchr(dims,*ch);
    if (*ch=='f' && pfi->ppflag==GA_CUBED_SPHERE) {
      ch++;
      if (*ch!=',' && *ch!=' ') return (0);
      pvar->units[i] = GA_FACE_DIM;
      pvar->nh5vardims++;
    } else if (dim) {
      ch++;
      if (*ch!=',' && *ch!=' ') return (0);
      pvar->units[i] = -100-(dim-dims);
      pvar->nvardims++;
      pvar->nh5vardims++;
    } else {
      if ((ch=getdbl(ch,&(pvar->units[i])))==NULL) return (0);
      if (pfi->ncflg && pvar->units[i]<0) return (0);
      if ((pfi->ncflg==3 || pfi->adios2flg) && pvar->units[i]>=0) pvar->nh5vardims++;    /* that counts, too */
    }
    i++;
  } while ((more=another(&ch))>0);
  if (more<0) return (0);

  /* The rest tells what it is */
  ch = d->line.mrec+(ch-d->line.rec);
  for (len=strlen(ch); len>0 && (ch[len-1]=='\n' || ch[len-1]=='\r' || ch[len-1]==' '); len--);
  pvar->varnm = gakeep(ch,len);

  /* -1,20: the times of a variable are together; -1,40: other numbers than floats */
  if (pvar->units[0]==-1 && pvar->units[1]==20) pvar->var_t = 1;
  if (pvar->units[0]==-1 && pvar->units[1]==40) {
    if (pvar->units[2]==1) pvar->dfrm = 1;
    if (pvar->units[2]==2) pvar->dfrm = (pvar->units[3]==-1) ? -2 : 2;
    if (pvar->units[2]==4) pvar->dfrm = 4;
  }
  return (1);
}

/* The lines of n variables, each of which goes to read, and those up to endvars */

static gaint variables (struct ddf *d, gaint n, gaint (*read) (struct ddf *, gaint)) {
struct gaargs *a=&(d->args);
gaint i,rc;

  for (i=0; i<n; ) {
    if (!nextline(d)) {
      gaprnt (0,"Open Error:  Unexpected EOF reading variables\n");
      gaprntf (2,"Was expecting %i records.  Found %i.\n",n,i);
      return (BADFILE);
    }
    rc = 0;
    if (!gavarline(d->line.mrec) && *(d->line.mrec)!='/') rc = comment(d);    /* names of HDF5 can have a / in front */
    else if (argis(a,"endvars")) {
      gaprnt (0,"Open Error:  Unexpected ENDVARS record\n");
      gaprntf (2,"Was expecting %i records.  Found %i.\n",n,i);
      rc = BADLINE;
    }
    else if (!read(d,i++)) rc = wrong("Invalid variable record");
    if (rc) return (rc);
  }
  do {
    if (!nextline(d)) {
      gaprnt (0,"Open Error:  Missing ENDVARS statement.\n");
      return (BADFILE);
    }
    if (argis(a,"endvars")) {
      d->has |= HASVARS;
      return (0);
    }
    if (isrecord(d)) {
      gaprntf (0,"Open Error:  Looking for \"endvars\", found \"%s\" instead.\n",d->line.rec);
      return (BADLINE);
    }
  } while (!(rc=comment(d)));
  return (rc);
}

static gaint ddfvars (struct ddf *d) {
struct gafile *pfi=d->pfi;
size_t sz;

  if (!argint(&(d->args),&(pfi->vnum)) || pfi->vnum<0) {
    pfi->vnum = 0;
    return (wrong("Missing or invalid variable count"));
  }
  /* One more, for what is asked of the first when there is none */
  sz = ((size_t)pfi->vnum+1)*sizeof(struct gavar);
  if (pfi->pvar1) gree(pfi->pvar1,"pvar2");
  pfi->pvar1 = (struct gavar *)galloc(sz,"pvar2");
  if (pfi->pvar1==NULL) return (NOMEMORY);
  memset (pfi->pvar1,0,sz);
  return (variables(d,pfi->vnum,variable));
}


/* ---- pdef ---- */

/* How the grid of the file lies on the earth, and how many numbers tell it.
   wind is set if the wind is along the grid, and is to be turned. */

static const struct {
  const char *name;
  gaint kind,wind,numbers;
} projections[] = {
  {"nps",1,1,4}, {"sps",2,1,4}, {"lcc",3,0,9}, {"lccr",3,1,9}, {"eta.u",4,1,4}, {"pse",5,0,7}, {"ops",6,0,8},
  {"bilin",7,1,0}, {"file",8,1,1}, {"general",8,1,1}, {"rotll",9,0,6}, {"rotllr",9,1,6}, {NULL,0,0,0}
};

static gaint pdefrecord (struct ddf *d) {
struct gafile *pfi=d->pfi;
struct gaargs *a=&(d->args);
char name[4096];
gaint i,j;

  if (!argint(a,&(pfi->ppisiz)) || !argint(a,&(pfi->ppjsiz)) || !argnext(a)) return (0);
  if (argis(a,"cubed_sphere")) {
    if (pfi->ppisiz<1 || pfi->ppisiz!=pfi->ppjsiz ||
        pfi->ppisiz>INT_MAX/6/pfi->ppisiz ||
        !argnext(a) || !argoneof(a,"faces map",&i) || argnext(a)) return (0);
    pfi->ppflag = GA_CUBED_SPHERE;
    pfi->ppwrot = 0;
    pfi->ppvals[0] = i;   /* 0: unfolded faces, 1: lon/lat */
    pfi->ppjsiz *= 6;     /* one slab holds all six panels */
    return (1);
  }
  for (i=0; projections[i].name && !argis(a,projections[i].name); i++);
  if (projections[i].name==NULL) return (0);
  pfi->ppflag = projections[i].kind;
  pfi->ppwrot = projections[i].wind;
  if (pfi->ppflag==8) pfi->pdefgnrl = argis(a,"general");
  for (j=0; j<projections[i].numbers; j++) if (!argdbl(a,pfi->ppvals+j)) return (0);
  if (pfi->ppflag==8 && ((gaint)(pfi->ppvals[0]+0.1)<1 || (gaint)(pfi->ppvals[0]+0.1)>9)) return (0);

  if (pfi->ppflag==7 || pfi->ppflag==8) {              /* it is in a file */
    if (!argnext(a) || !argoneof(a,"stream=1 sequential",&(d->pdefread))) return (0);
    if (!argnext(a) || !argoneof(a,"binary=1 binary-big binary-little packed",&(d->pdefbytes))) return (0);
    if (!argnext(a)) return (0);
    filename (d,name,sizeof(name));
    if (pdfi) fclose (pdfi);
    pdfi = fopen(name,"rb");
    if (pdfi==NULL) {
      gaprntf (0,"  Error opening pdef file:  %s\n",name);
      return (0);
    }
  }
  return (1);
}

static gaint ddfpdef (struct ddf *d) {
  if (pdefrecord(d)) return (0);
  d->pfi->ppflag = 0;
  gaprnt (0,"Open Error: Invalid pdef record.\n");
  return (BADLINE);
}


/* ---- the records of xdfopen ---- */

/* What its descriptor leaves out is taken from the file.  So the record of an
   axis names the variable that has the values, which is the name of the
   dimension as well, and it can end there. */

static gaint xdfaxisname (struct ddf *d, gaint dim) {
  if (!argnext(&(d->args))) return (wrong("Missing or invalid dimension name"));
  again (d->pfi,dim);
  if (d->xdf->axis[dim].name) gree(d->xdf->axis[dim].name,"argtext");
  d->xdf->axis[dim].name = argword(&(d->args));
  d->xdf->axis[dim].given = 1;
  d->xdf->axis[dim].known = 0;
  return (d->xdf->axis[dim].name==NULL ? NOMEMORY : 0);
}

/* Does the line go on? */

static gaint goeson (const struct ddf *d) {
struct gaargs ahead=d->args;
  return (argnext(&ahead));
}

static gaint xdfaxis (struct ddf *d) {
gaint dim=*(d->args.at)-'x',rc;
  rc = xdfaxisname(d,dim);
  if (rc || !goeson(d)) return (rc);
  d->xdf->axis[dim].known = 1;
  return (axisvalues(d,dim));
}

/* The time that a file has which tells of none.  Returns 1 if there is no memory. */

gaint ganotimes (struct gafile *pfi) {
static const gadouble minute[8]={1.0,1.0,1.0,0.0,0.0,0.0,1.0,-999.9};
gadouble *vals=(gadouble *)galloc(sizeof(minute),"tvals");
  if (vals==NULL) return (1);
  memcpy (vals,minute,sizeof(minute));
  again (pfi,3);
  pfi->dnum[3] = 1;
  pfi->grvals[3] = pfi->abvals[3] = vals;
  pfi->linear[3] = 1;
  return (0);
}

/* The name %nodim% stands for an axis that is no dimension of the files */

static gaint isnodim (struct xdf *xdf, gaint dim) {
  if (strncasecmp(xdf->axis[dim].name,"%nodim%",7)) return (0);
  gree (xdf->axis[dim].name,"argtext");
  xdf->axis[dim].name = NULL;
  return (1);
}

/* There is one time then */

static gaint xdftdef (struct ddf *d) {
struct xdf *xdf=d->xdf;
gaint rc,none;

  rc = xdfaxisname(d,3);
  if (rc) return (rc);
  none = isnodim(xdf,3);
  xdf->axis[3].known = none || goeson(d);
  if (!goeson(d)) return (none && ganotimes(d->pfi) ? NOMEMORY : 0);
  rc = ddftdef(d);
  if (!rc && none && d->pfi->dnum[3]!=1) {
    gaprnt (0,"TDEF with %nodim% has timestep count != 1; resetting to 1.\n");
    d->pfi->dnum[3] = 1;
  }
  return (rc);
}

/* The size of an ensemble, and the names of its members, are optional, too.  With
   %nodim% each member has files of its own, which %e in their name tells. */

static gaint xdfedef (struct ddf *d) {
gaint rc;
  rc = xdfaxisname(d,4);
  d->xdf->members = 0;
  if (rc) return (rc);
  d->xdf->axis[4].known = isnodim(d->xdf,4) || goeson(d);
  if (!goeson(d)) return (0);
  if (axissize(d,4)) return (BADLINE);
  if (gamembers(d->pfi)) return (NOMEMORY);
  if (!argnext(&(d->args)) || !argis(&(d->args),"names")) return (0);
  d->xdf->members = 1;
  return (membernames(d));
}

static gaint xdfdtype (struct ddf *d) {
struct gaargs *a=&(d->args);
  if (!argnext(a) || argis(a,"netcdf")) d->pfi->ncflg = 1;
  else if (argis(a,"hdfsds") || argis(a,"hdf4")) d->pfi->ncflg = 2;
  else return (wrong("Data file type invalid"));
  return (0);
}

/* Of the lines of vars only the names count */

static gaint xdfvariable (struct ddf *d, gaint n) {
struct gavar var;
  if (getvnm(&var,d->line.mrec)) return (0);
  d->xdf->var[n].longnm = var.longnm;
  d->xdf->var[n].abbrv = var.abbrv;
  d->xdf->var[n].was = var.was;
  return (1);
}

static gaint xdfvars (struct ddf *d) {
struct xdf *xdf=d->xdf;
gaint n;
  if (!argint(&(d->args),&n) || n<0) return (wrong("Missing or invalid variable count"));
  if (xdf->var) gree(xdf->var,"varnames");
  xdf->vars = 0;
  xdf->var = (struct sdfnames *)galloc(((size_t)n+1)*sizeof(struct sdfnames),"varnames");
  if (xdf->var==NULL) return (NOMEMORY);
  xdf->vars = n;
  return (variables(d,n,xdfvariable));
}


/* ---- which record it is ---- */

struct record {
  const char *name;
  gaint (*read) (struct ddf *);
};

static const struct record xdfrecords[] = {
  {"chsub",ddfchsub}, {"dset",ddfdset}, {"dtype",xdfdtype}, {"edef",xdfedef}, {"options",ddfoptions},
  {"tdef",xdftdef}, {"title",ddftitle}, {"undef",ddfundef}, {"vars",xdfvars}, {"xdef",xdfaxis},
  {"ydef",xdfaxis}, {"zdef",xdfaxis}, {NULL,NULL}
};

static const struct record records[] = {
  {"byteswapped",ddfbyteswapped}, {"cachesize",ddfcachesize}, {"chsub",ddfchsub}, {"dset",ddfdset},
  {"dtype",ddfdtype}, {"edef",ddfedef}, {"fileheader",ddffileheader}, {"format",ddfoptions},
  {"headerbytes",ddfheaderbytes}, {"index",ddfmap}, {"options",ddfoptions}, {"pdef",ddfpdef},
  {"stid",ddfpair}, {"stnmap",ddfmap}, {"tdef",ddftdef}, {"theader",ddfheaderbytes}, {"title",ddftitle},
  {"toff",ddftoff}, {"toffvar",ddfpairs}, {"trailerbytes",ddftrailerbytes}, {"tvar",ddfpairs},
  {"undef",ddfundef}, {"unpack",ddfunpack}, {"vars",ddfvars}, {"vectorpairs",ddfvectorpairs},
  {"xdef",ddfaxis}, {"xvar",ddfpair}, {"xyheader",ddfxyheader}, {"xytrailer",ddfxytrailer},
  {"ydef",ddfaxis}, {"yvar",ddfpair}, {"zdef",ddfaxis}, {"zvar",ddfpair}, {NULL,NULL}
};

static gaint readrecords (struct ddf *d) {
static const char *names[7] = {"XDEF","YDEF","ZDEF","TDEF","UNDEF","DSET","VARS"};
const struct record *record;
gaint i,rc=0;

  while (nextline(d)) {
    if (!isrecord(d)) rc = comment(d);
    else {
      for (record=d->xdf ? xdfrecords : records; record->name && !argis(&(d->args),record->name); record++);
      if (record->name) rc = record->read(d);
      else rc = wrong("Unknown keyword in description file");
    }
    if (rc) return (rc);
  }
  for (i=0; i<7; i++) {
    if ((d->has & (1<<i)) || (d->xdf && 1<<i!=HASDSET)) continue;
    gaprntf (0,"Open Error:  missing %s record \n",names[i]);
    rc = BADFILE;
  }
  return (rc);
}


/* ---- the index of a GRIB file, and the map of a station file ---- */

/* n numbers of 4 or 8 bytes, in memory of their own.  It is NULL if there are
   none, or if something is wrong, which rc then tells. */

static void *readnumbers (FILE *file, gaint n, size_t size, gaint swap, gaint *rc) {
void *data;
  if (*rc || n<1) return (NULL);
  data = galloc(size*n,"index");
  if (data==NULL) *rc = NOMEMORY;
  else if (fread(data,size,n,file)!=(size_t)n) {
    gree (data,"index");
    data = NULL;
    *rc = BADFILE;
  }
  else if (swap && size==4) gabswp (data,n);
  else if (swap) gabswp8 (data,n);
  return (data);
}

/* The oldest have them in 4 bytes, the first bit for the sign, whatever the machine */

static gaint readsigned (FILE *file, gaint *rc) {
unsigned char four[4];
gaint v;
  if (*rc) return (0);
  if (fread(four,1,4,file)!=4) {
    *rc = BADFILE;
    return (0);
  }
  v = gagbb(four,1,31);
  return (gagbb(four,0,1) ? -v : v);
}

static gaint *readallsigned (FILE *file, gaint n, gaint *rc) {
gaint *data,i;
  if (*rc || n<1) return (NULL);
  data = (gaint *)galloc(sizeof(gaint)*(size_t)n,"index");
  if (data==NULL) {
    *rc = NOMEMORY;
    return (NULL);
  }
  for (i=0; i<n && !*rc; i++) data[i] = readsigned(file,rc);
  return (data);
}

/* That of gribmap.  What is read is given to the gafile at once, so that it is
   given back with that if something goes wrong. */

static gaint readgribmap (struct ddf *d, FILE *file) {
struct gafile *pfi=d->pfi;
struct gaindx *map;
struct gaindxb *big;
unsigned char version=0,ibm[4];
gaint swap=0,rc=0,i;

  map = (struct gaindx *)galloc(sizeof(struct gaindx),"pindx");
  if (map==NULL) return (NOMEMORY);
  memset (map,0,sizeof(struct gaindx));
  pfi->pindx = map;
  fseek (file,1L,SEEK_SET);
  if (fread(&version,1,1,file)!=1) rc = BADFILE;

  if (version==2 || version==3) {  /* they are no longer written */
    map->type = version;
    map->hinum = readsigned(file,&rc);
    map->hfnum = readsigned(file,&rc);
    map->intnum = readsigned(file,&rc);
    map->fltnum = readsigned(file,&rc);
    if (version==2) fseek (file,7L,SEEK_CUR);          /* the first time */
    map->hipnt = readallsigned(file,map->hinum,&rc);
    map->hfpnt = (gafloat *)readnumbers(file,map->hfnum,sizeof(gafloat),0,&rc);
    map->intpnt = readallsigned(file,map->intnum,&rc);
    if (!rc && map->fltnum>0) {
      map->fltpnt = (gafloat *)galloc(sizeof(gafloat)*(size_t)map->fltnum,"fltpnt");
      if (map->fltpnt==NULL) rc = NOMEMORY;
      for (i=0; i<map->fltnum && !rc; i++) {
        if (fread(ibm,1,4,file)!=4) rc = BADFILE;
        else map->fltpnt[i] = ibm2flt(ibm);
      }
    }
  }
  else if (!rc) {                  /* 1, 4, and 5 */
    fseek (file,0L,SEEK_SET);
    if (fread(map,sizeof(struct gaindx),1,file)!=1) rc = BADFILE;
    map->hipnt = map->intpnt = NULL;
    map->hfpnt = map->fltpnt = NULL;
    if (map->type>>24 > 0) swap = 1;
    if (swap) gabswp (map,5);
    if (!rc && map->type!=1 && map->type!=4 && map->type!=5) {
      gaprntf (0,"Invalid version number %i in GRIB index file\n",map->type);
      return (BADFILE);
    }
    map->hipnt = (gaint *)readnumbers(file,map->hinum,sizeof(gaint),swap,&rc);
    map->hfpnt = (gafloat *)readnumbers(file,map->hfnum,sizeof(gafloat),swap,&rc);
    map->intpnt = (gaint *)readnumbers(file,map->intnum,sizeof(gaint),swap,&rc);
    map->fltpnt = (gafloat *)readnumbers(file,map->fltnum,sizeof(gafloat),swap,&rc);
    if (!rc && map->type>=4) {     /* places beyond 2 GB in the GRIB file */
      if (sizeof(off_t)!=8) {
        gaprnt (0,"Open Error:  Version 4 index file not compatible with size of off_t\n");
        return (BADFILE);
      }
      if (map->hinum<5) rc = BADFILE;
      else {
        big = (struct gaindxb *)galloc(sizeof(struct gaindxb),"pindxb");
        if (big==NULL) return (NOMEMORY);
        pfi->pindxb = big;
        big->bignum = map->hipnt[4];
        big->bigpnt = (off_t *)readnumbers(file,big->bignum,sizeof(off_t),swap,&rc);
      }
    }
  }
  if (rc==BADFILE) gaprntf (0,"Error reading GRIB1 index file %s\n",pfi->mnam);
  return (rc);
}

#if GRIB2
static gaint readgrib2map (struct ddf *d, FILE *file) {
struct gafile *pfi=d->pfi;
struct gag2indx *map;
gaint swap=0,rc=0,head[4];

  map = (struct gag2indx *)galloc(sizeof(struct gag2indx),"g2indx");
  if (map==NULL) return (NOMEMORY);
  memset (map,0,sizeof(struct gag2indx));
  pfi->g2indx = map;
  if (fread(&(map->version),sizeof(gaint),1,file)!=1) rc = BADFILE;
  if (map->version>>24 > 0) swap = 1;
  if (swap) gabswp (&(map->version),1);
  if (!rc && (map->version<1 || map->version>3)) {
    gaprntf (0,"Unknown GRIB2 index version number: %d\n",map->version);
    return (BADFILE);
  }
  map->bigflg = (map->version==2);
  if (!rc && map->version==3) {
    if (fread(head,sizeof(gaint),4,file)!=4) rc = BADFILE;
    else {
      if (swap) gabswp (head,4);
      map->bigflg = head[0];
      map->trecs = head[1];
      map->tsz = head[2];
      map->esz = head[3];
    }
  }
  if (map->bigflg && sizeof(off_t)!=8) {
    gaprnt (0,"Open Error:  Version 4 index file not compatible with size of off_t\n");
    return (BADFILE);
  }
  if (!rc) {
    if (fread(&(map->g2intnum),sizeof(gaint),1,file)!=1) rc = BADFILE;
    else if (swap) gabswp (&(map->g2intnum),1);
  }
  map->g2intpnt = (gaint *)readnumbers(file,map->g2intnum,sizeof(gaint),swap,&rc);
  if (map->bigflg) map->g2bigpnt = (off_t *)readnumbers(file,map->g2intnum,sizeof(off_t),swap,&rc);
  if (rc==BADFILE) gaprntf (0,"Error reading GRIB2 index file %s\n",pfi->mnam);
  return (rc);
}
#endif

/* That of stnmap */

static gaint readstnmap (struct ddf *d, FILE *file) {
struct gafile *pfi=d->pfi;
char head[16];
gaint swap=0,rc=0,two[2];

  memset (head,0,sizeof(head));
  if (fread(head,1,16,file)==16 && !strncmp(head,"GrADS_stnmapV002",16)) {
    d->mcnt = readsigned(file,&rc);
    d->maxlv = readsigned(file,&rc);
    pfi->tstrt = readallsigned(file,d->mcnt,&rc);
    pfi->tcnt = readallsigned(file,d->mcnt,&rc);
  }
  else {                           /* version 1 has nothing that tells it */
    fseek (file,0L,SEEK_SET);
    if (fread(two,sizeof(gaint),2,file)!=2) rc = BADFILE;
    else {
      if (two[1]>>24 > 0) swap = 1;
      if (swap) gabswp (two,2);
      d->mcnt = two[0];
      d->maxlv = two[1];
      pfi->tstrt = (gaint *)readnumbers(file,d->mcnt,sizeof(gaint),swap,&rc);
      pfi->tcnt = (gaint *)readnumbers(file,d->mcnt,sizeof(gaint),swap,&rc);
      pfi->mtype = 1;
    }
  }
  if (rc==BADFILE) gaprntf (0,"Error reading station map file %s\n",pfi->mnam);
  return (rc);
}

static gaint readmap (struct ddf *d) {
struct gafile *pfi=d->pfi;
FILE *file;
gaint rc=0;

  if (!pfi->idxflg || !d->mflag) return (0);
  file = pfi->mnam ? fopen(pfi->mnam,"rb") : NULL;
  if (file==NULL) {
    gaprntf (0,"Open Error:  Can't open Station/Index map file %s \n",pfi->mnam ? pfi->mnam : "(null)");
    return (BADFILE);
  }
  if (d->mflag!=2) {
    if (pfi->type==2) rc = readstnmap(d,file);
    else if (pfi->idxflg==1) rc = readgribmap(d,file);
#if GRIB2
    else rc = readgrib2map(d,file);
#endif
  }
  fclose (file);
  return (rc);
}


/* ---- what follows from the records ---- */

/* The times of the members of an ensemble, or of the only one that there is if
   no edef told of it */

static gaint completemembers (struct gafile *pfi) {
struct gaens *ens;
gaint i;

  if (pfi->ens1==NULL) {
    pfi->dnum[4] = 1;
    if (gamembers(pfi)) return (NOMEMORY);
  }
  for (i=0; i<pfi->dnum[4]; i++) {
    ens = pfi->ens1+i;
    if (ens->length==0) ens->length = pfi->dnum[3];
    if (ens->tinit.mo==0) gr2t (pfi->grvals[3],1,&(ens->tinit));
    ens->gt = t2gr(pfi->abvals[3],&(ens->tinit));
    if (ens->length>pfi->dnum[3]-ens->gt+1) {
      gaprntf (0,"Open Error:  ensemble %d (%s) extends beyond the time axis limits\n",i,ens->name);
      return (BADFILE);
    }
  }
  return (0);
}

/* The units fields of GRIB1 have the levels where those of GRIB2 have them */

static void gribunits (struct gafile *pfi) {
struct gavar *pvar;
gaint i,j;
  if (pfi->idxflg!=1) return;
  for (i=0; i<pfi->vnum; i++) {
    pvar = pfi->pvar1+i;
    for (j=1; j<4; j++) {
      pvar->units[j+7] = pvar->units[j];
      pvar->units[j] = -999;
    }
  }
}

#if GRIB2
/* Levels in Pascals become those in hPa, but not for gribmap and stnmap */

static gaint pascals (struct ddf *d) {
struct gafile *pfi=d->pfi;
gadouble *levels=pfi->grvals[2],*back=pfi->abvals[2];
gaint i;
  if (!pfi->pa2mb || d->mflag!=1) return (0);
  if (pfi->idxflg!=2) {
    gaprnt (2,"Do not use Pascals as pressure units unless data format is GRIB2\n");
    return (BADLINE);
  }
  if (pfi->linear[2]) {            /* the step, and what comes before the first one */
    levels[0] = levels[0]/100;
    levels[1] = levels[1]/100;
    back[0] = back[0]*100;         /* the way back; back[1] is a grid number */
  }
  else for (i=1; i<=pfi->dnum[2]; i++) levels[i] = levels[i]/100;
  return (0);
}
#endif

/* Is it U (1) or V (2) of the wind, by the number that it has in GRIB, or neither? */

static gaint windpart (const struct gavar *pvar, gaint grib2) {
const gadouble *units=pvar->units;
  if (grib2) return (units[0]==0 && units[1]==2 ? (units[2]==2 ? 1 : units[2]==3 ? 2 : 0) : 0);
  return (units[0]==33 ? 1 : units[0]==34 ? 2 : 0);
}

/* Which variables are the two parts of a vector: those of vectorpairs, and U
   and V of the same levels */

static void vectors (struct ddf *d) {
struct gafile *pfi=d->pfi;
struct gavar *u,*v,*pvar,*other;
char *pair,*comma;
gaint i,j,len,part,n=0;

  for (pair=d->pairs; pair; pair=nxtwrd(pair)) {
    len = wrdlen(pair);
    comma = (char *)memchr(pair,',',len);
    if (comma==NULL) {
      gaprntf (1,"Warning: VECTORPAIRS entry %.*s is not a pair, such as u,v without a blank\n",len,pair);
      continue;
    }
    n++;
    u = gavarnamed(pfi,gakeep(pair,comma-pair));
    v = gavarnamed(pfi,gakeep(comma+1,pair+len-comma-1));
    if (u && v) {
      u->vecpair = v->vecpair = n;
      u->isu = 1;
    }
    else gaprntf (1,"Warning: VECTORPAIRS variables %.*s were not found \n",len,pair);
  }

  for (i=0; i<pfi->vnum; i++) {
    pvar = pfi->pvar1+i;
    part = windpart(pvar,pfi->idxflg==2);
    if (part==0 || pvar->vecpair>=0) continue;
    for (j=0; j<pfi->vnum; j++) {
      other = pfi->pvar1+j;
      if (other->vecpair<0 && windpart(other,pfi->idxflg==2)==3-part && other->units[8]==pvar->units[8] &&
          other->units[9]==pvar->units[9] && other->units[10]==pvar->units[10]) break;
    }
    if (j==pfi->vnum) continue;
    pvar->vecpair = other->vecpair = ++n;
    if (part==1) pvar->isu = 1;
    else other->isu = 1;
  }
}

/* The output grid belongs to XDEF/YDEF. The six source panels are
   addressed by f in the variable declaration, never by the ensemble. */
static gaint cubeaxes (struct gafile *pfi) {
gaint i,n=pfi->ppisiz,nx=pfi->dnum[0],ny=pfi->dnum[1];
gadouble *x=pfi->grvals[0],*y=pfi->grvals[1];
struct gavar *v;

  if (pfi->type!=1 || (pfi->ncflg!=3 && !pfi->adios2flg) || pfi->idxflg)
    return wrong("PDEF cubed_sphere requires DTYPE hdf5_grid or bp5");
  if (!pfi->linear[0] || !pfi->linear[1] || nx<1 || ny<1 || nx>INT_MAX/ny)
    return wrong("PDEF cubed_sphere requires valid LINEAR XDEF and YDEF");
  if (pfi->ppvals[0]) {
    if (nx<2 || ny<2 || x[0]*(nx-1)>360.000001 ||
        y[0]+y[1]<-90.000001 || ny*y[0]+y[1]>90.000001)
      return wrong("PDEF cubed_sphere map requires at most 360 degrees of longitude and latitudes within -90..90");
  } else {
    if (nx!=4*n+3 || ny!=3*n+2 || x[0]!=1 || x[1]!=0 || y[0]!=1 || y[1]!=0) {
      gaprntf(0,"Open Error: C%d faces needs XDEF %d LINEAR 1 1 and YDEF %d LINEAR 1 1\n",n,4*n+3,3*n+2);
      return BADFILE;
    }
    pfi->wrap=0;
    for (i=0;i<2;i++) pfi->gr2ab[i]=pfi->ab2gr[i]=countconv;
  }
  if (!pfi->adios2flg && !pfi->tmplat && (pfi->dnum[3]>1 || pfi->dnum[4]>1))
    return wrong("PDEF cubed_sphere needs OPTIONS template for multiple snapshots");
  for (i=0;i<pfi->vnum;i++) {
    v=pfi->pvar1+i;
    const gadouble *axes=v->units+(v->levels!=0);
    if (v->levels<0 || v->levels>pfi->dnum[2] || (v->levels && v->units[0]!=-102) ||
        axes[0]!=GA_FACE_DIM || axes[1]!=-101 || axes[2]!=-100 || axes[3]!=-999) {
      gaprntf(0,"Open Error: %s requires 0 f,y,x or 1..%d z,f,y,x for PDEF cubed_sphere\n",
              v->abbrv,pfi->dnum[2]);
      return BADFILE;
    }
  }
  return 0;
}

/* Do the records go together? */

static gaint conflicts (struct ddf *d) {
struct gafile *pfi=d->pfi;
gaint i,rc=0;

  if (pfi->ppflag==GA_CUBED_SPHERE && cubeaxes(pfi)) return BADFILE;
  if (pfi->type>1 && d->mflag==1) {
    if (d->mcnt==-1) {
      gaprnt (0,"Open Error: missing STNMAP record\n");
      rc = BADFILE;
    } else if (d->mcnt!=pfi->dnum[3]) {
      gaprnt (0,"Open Error: Inconsistent time count\n");
      gaprntf (0,"  Count in station map file = %i\n",d->mcnt);
      gaprntf (0,"  Count in descriptor file = %i\n",pfi->dnum[3]);
      rc = BADFILE;
    }
    if (rc) return (rc);
  }
  if (pfi->tlpst>=pfi->dnum[3]) {  /* where it was in front of tdef */
    gaprnt (0,"Open Error:  Invalid toff value\n");
    return (BADFILE);
  }
  if (pfi->adios2flg && (pfi->tmplat || (pfi->ppflag && pfi->ppflag!=GA_CUBED_SPHERE))) {
    gaprnt (0,"Open Error: BP5 does not support templates or PDEF projections other than cubed_sphere\n");
    return (BADFILE);
  }
  if (pfi->adios2flg && pfi->type!=1) {
    gaprnt (0,"Open Error: BP5 currently supports gridded data only\n");
    return (BADFILE);
  }
  for (i=0; i<pfi->vnum; i++) {
    if (!pfi->pvar1[i].var_t) continue;
    if (pfi->tmplat) {
      gaprnt (0,"Open Error: Variables with transposed VAR-T dimensions cannot be templated together\n");
      rc = BADFILE;
    }
    if (d->head>=4) {
      gaprnt (0,"Open Error: Variables with transposed VAR-T dimensions are incompatible with time headers\n");
      rc = BADFILE;
    }
    if (d->tail>=4) {
      gaprnt (0,"Open Error: Variables with transposed VAR-T dimensions are incompatible with TRAILERBYTES\n");
      rc = BADFILE;
    }
  }
  return (rc);
}

/* Where the grids of the variables are within a time, counted in numbers of as
   many bytes as the first variable has */

static gaint places (struct ddf *d) {
struct gafile *pfi=d->pfi;
struct gavar *pvar=pfi->pvar1;
gadouble points=(gadouble)pfi->dnum[0]*pfi->dnum[1];
gaint size,mark,i,levs,plain=0;
off_t at,head,tail;

  if (pfi->type!=1) {              /* stations: variables without levels come first */
    for (i=0; i<pfi->vnum && pvar[i].levels==0; i++) pvar[i].offset = i;
    pfi->ivnum = i;
    pfi->lvnum = pfi->vnum-i;
    for (; i<pfi->vnum; i++) {
      if (pvar[i].levels==0 && !pfi->bufrflg) {        /* for BUFR it doesn't matter */
        gaprnt (0,"Open Error: Variables out of order\n");
        gaprnt (0,"  Non-vertical variables must go first\n");
        return (BADFILE);
      }
      pvar[i].offset = i-pfi->ivnum;
    }
    return (0);
  }

  if (points>INT_MAX && pfi->ncflg==0 && !pfi->adios2flg) {
    gaprntf (0,"Open Error: A grid of %d x %d points is too large for this kind of file\n",pfi->dnum[0],pfi->dnum[1]);
    return (BADFILE);
  }
  pfi->gsiz = points>INT_MAX ? INT_MAX : (gaint)points;
  if (pfi->ppflag) pfi->gsiz = pfi->ppisiz*pfi->ppjsiz;

  size = (pvar->dfrm==1) ? 1 : (pvar->dfrm==2 || pvar->dfrm==-2) ? 2 : 4;
  mark = pfi->seqflg ? 4/size : 0; /* the length in front of a record of Fortran, and behind it */
  pfi->xyhdr = pfi->xyhdr/size;
  pfi->xytrlr = pfi->xytrlr/size;
  pfi->gsiz += pfi->xyhdr+pfi->xytrlr+2*mark;
  head = d->head/size;
  if (head>0) head += 2*mark;
  tail = d->tail/size;

  at = head+mark;
  for (i=0; i<pfi->vnum; i++) {
    levs = pvar[i].levels==0 ? 1 : pvar[i].levels;
    pvar[i].offset = at;
    pvar[i].recoff = plain;
    plain += levs;
    if (i<pfi->vnum-1 && pvar[i+1].var_t) at += (off_t)levs*pfi->gsiz*pfi->dnum[3];
    else at += (off_t)levs*pfi->gsiz;
  }
  if (pfi->vnum==0) {              /* one, all the same */
    pvar->offset = at;
    at += pfi->gsiz;
    plain = 1;
  }
  pfi->trecs = plain;
  pfi->tsiz = at-mark+tail;
  return (0);
}

/* Does the index of a GRIB file belong to this descriptor?  One that was made
   before variables or levels were added to it tells other places for them, from
   the second time on, and with more times it ends too early.  gribmap -u reads
   such an index to make it longer, so that this is for open.  Returns 1, after a
   message, if it does not. */

gaint gamapfits (struct gafile *pfi) {
struct gaindx *map=pfi->pindx;
gaint times,grids,members;
gadouble all;

  if (!pfi->idxflg || pfi->type==2) return (0);
  times = pfi->dnum[3];
  grids = pfi->trecs;
  members = pfi->dnum[4];
  if (pfi->idxflg==1) {
    if (map->hinum<4) {
      gaprntf (0,"Error reading GRIB1 index file %s\n",pfi->mnam);
      return (1);
    }
    times = map->hipnt[1];
    grids = map->hipnt[2];
    if (map->hinum>5) members = map->hipnt[5];
  }
#if GRIB2
  else if (pfi->g2indx->version==3) {
    times = pfi->g2indx->tsz;
    grids = pfi->g2indx->trecs;
    members = pfi->g2indx->esz;
  }
#endif
  if (grids!=pfi->trecs || times<pfi->dnum[3] || members<pfi->dnum[4] || (pfi->dnum[4]>1 && times!=pfi->dnum[3])) {
    gaprntf (0,"Open Error:  The index file %s was made for another descriptor, or before this one was changed\n",pfi->mnam);
    gaprntf (0,"  It has %i grids at each of %i times for %i members; the descriptor has %i, %i, and %i\n",
             grids,times,members,pfi->trecs,pfi->dnum[3],pfi->dnum[4]);
    gaprntf (0,"  Make it again: %s -i %s\n",pfi->idxflg==1 ? "gribmap" : "grib2map",pfi->dnam);
    return (1);
  }
  if (pfi->idxflg==1) {            /* three numbers for each grid, and for those of type 29 twice as many */
    all = (gadouble)grids*times*members*(map->hipnt[3]==29 ? 2 : 1);
    if (map->fltnum<3*all || map->intnum<(pfi->pindxb && pfi->pindxb->bignum>0 ? 1 : 3)*all ||
        (pfi->pindxb && pfi->pindxb->bignum>0 && pfi->pindxb->bignum<2*all)) {
      gaprntf (0,"Error reading GRIB1 index file %s\n",pfi->mnam);
      return (1);
    }
  }
  return (0);
}

/* All files that are open have the same calendar */

static gaint samecalendar (const struct gafile *pfi) {
  if (mfcmn.cal365<0) mfcmn.cal365 = pfi->calendar;
  if (mfcmn.cal365==pfi->calendar) return (0);
  gaprnt (0,"Attempt to change the global calendar...\n");
  if (mfcmn.cal365) gaprnt (0,"The calendar is NOW 365 DAYS and you attempted to open a standard calendar file\n");
  else gaprnt (0,"The calendar is NOW STANDARD and you attempted to open a 365-day calendar file\n");
  return (BADFILE);
}

/* Room for a row of a grid, or for a report of a station */

static gaint buffers (struct ddf *d) {
struct gafile *pfi=d->pfi;
size_t sz;
  if (!d->mflag) return (0);
  if (pfi->type>1) {
    pfi->sbufsz = d->maxlv;
    sz = (size_t)d->maxlv*sizeof(gafloat);
    pfi->sbuf = (gafloat *)galloc(sz,"sbuf1");
    if (pfi->sbuf==NULL) return (NOMEMORY);
  } else {
    sz = (size_t)pfi->dnum[0]*sizeof(gadouble);
    pfi->rbuf = (gadouble *)galloc(sz,"rbuf1");
    if (pfi->rbuf==NULL) return (NOMEMORY);
    if (pfi->idxflg) {             /* for unpacking GRIB1 */
      pfi->pbuf = (unsigned char *)galloc(sz,"pbuf1");
      if (pfi->pbuf==NULL) return (NOMEMORY);
    }
  }
  pfi->ubuf = (char *)galloc(sz,"ubuf1");
  return (pfi->ubuf==NULL ? NOMEMORY : 0);
}

/* If the name of the file is a template: for each time of each member, the first
   time that is in the same file, or -1 if the member hasn't got that time.  BUFR
   files are treated the same, so that they are not read before that is needed. */

static gaint templates (struct gafile *pfi) {
struct gaens *ens;
struct dt start,now;
gaint e,t,flag,from,*fnums,before=(pfi->fnums!=NULL);
char *name=NULL,*last;

  if (!pfi->tmplat && !pfi->bufrflg) return (0);
  if (before) gree(pfi->fnums,"fnums1");
  pfi->fnums = (gaint *)galloc(sizeof(gaint)*pfi->dnum[3]*pfi->dnum[4],"fnums1");
  if (pfi->fnums==NULL) return (NOMEMORY);

  for (e=1; e<=pfi->dnum[4]; e++) {
    ens = pfi->ens1+e-1;
    if (ens->gt<1 || ens->gt>pfi->dnum[3]) {
      gaprntf (0,"Open Error:  ensemble %d (%s) begins beyond the time axis limits\n",e,ens->name);
      return (BADFILE);
    }
    fnums = pfi->fnums+(size_t)(e-1)*pfi->dnum[3]-1;   /* times count from 1 */
    for (t=1; t<=pfi->dnum[3]; t++) fnums[t] = -1;
    gr2t (pfi->grvals[3],ens->gt,&start);
    last = NULL;
    from = ens->gt;
    for (t=ens->gt; t==ens->gt || t<ens->gt+ens->length; t++) {
      gr2t (pfi->grvals[3],(gadouble)t,&now);
      name = gafndt(pfi->name,t==ens->gt ? &start : &now,&start,pfi->abvals[3],pfi->pchsub1,pfi->ens1,t,e,&flag);
      if (name==NULL) {
        gaprntf (0,"Open Error: couldn't determine data file name for e=%d t=%d\n",e,t);
        if (last) gree(last,"f176");
        return (NOMEMORY);
      }
      if (t==ens->gt) {
        if (flag==0 && e==1 && !before) {
          gaprnt (1,"Warning: OPTIONS keyword \"template\" is used, but the \n");
          gaprnt (1,"   DSET entry contains no substitution templates.\n");
        }
        pfi->tmplat = (flag==0) ? 1 : flag;
        if (pfi->type==1 && pfi->ncflg==0 && pfi->dnum[4]>1) {
          if (pfi->idxflg==0 && flag==1) {
            gaprnt (0,"Open Error: If the data type is gridded binary, \n");
            gaprnt (0,"  and the E dimension size is greater than 1 \n");
            gaprnt (0,"  and templating in the T dimension is used,\n");
            gaprnt (0,"  then templating in the E dimension must also be used.\n");
            gree (name,"f177");
            return (BADFILE);
          }
          if (pfi->idxflg==1 && flag<2) {
            gaprnt (0,"Open Error: If the data type is GRIB1 \n");
            gaprnt (0,"  and the E dimension size is greater than 1 \n");
            gaprnt (0,"  then templating in the E dimension must be used.\n");
            gree (name,"f177");
            return (BADFILE);
          }
        }
      }
      if (last && strcmp(last,name)) from = t;
      if (last) gree(last,"f176");
      last = name;
      fnums[t] = from;
    }
    if (last) gree(last,"f177");
  }
  pfi->fnumc = 0;
  pfi->fnume = 0;
  return (0);
}

/* Tell what there is still to tell, and close the descriptor.  Returns 1 if
   something is wrong. */

static gaint finished (struct ddf *d, gaint rc) {
  if (rc==NOMEMORY) gaprnt (0,"Open Error:  Memory allocation Error in gaddes.c\n");
  if (rc==BADLINE) {
    gaprnt (0,"  --> The invalid description file record is: \n");
    garecshow (&(d->line));
  }
  if (rc) gaprnt (0,"  The data file was not opened. \n");
  if (d->pairs) gree(d->pairs,"argtext");
  garecfree (&(d->line));
  fclose (descr);
  if (pdfi) fclose (pdfi);
  pdfi = NULL;
  return (rc ? 1 : 0);
}

/* Do it again, for a self-describing file that told of members of an ensemble,
   or of a year of 365 days.  Returns 1, after a message, if something is wrong. */

gaint gatemplates (struct gafile *pfi) {
gaint rc=templates(pfi);
  if (rc==NOMEMORY) gaprnt (0,"Open Error:  Memory allocation Error in gaddes.c\n");
  return (rc ? 1 : 0);
}

/* Open a descriptor, as it is named or with .ctl behind it */

static FILE *openddf (char *name, struct gafile *pfi) {
FILE *file=NULL;
struct stat info;
char *other;
  if (stat(name,&info) || !S_ISDIR(info.st_mode)) file = fopen(name,"r");
  if (file) {
    getwrd (pfi->dnam,name,sizeof(pfi->dnam)-1);
    return (file);
  }
  other = (char *)galloc(strlen(name)+5,"sname2");
  if (other==NULL) return (NULL);
  strcpy (other,name);
  strcat (other,".ctl");
  file = fopen(other,"r");
  if (file) getwrd (pfi->dnam,other,sizeof(pfi->dnam)-1);
  gree (other,"sname2");
  return (file);
}

/* Read a GrADS data descriptor file and fill in the information
   into a gafile structure.  The gafile structure should be
   allocated and must be initialized by getpfi.  If this routine
   returns an error, release the pfi structure and allocated
   storage via frepfi.  mflag indicates whether to read the
   stnmap/index file; if this routine is being called to
   preprocess the dd file then this flag should be 0.
   A mflag value of 2 will check if the stnmap/index file can be
   opened, but will not read it; mflag==2 will also turn off
   calculation of the pdef interpolation values */

gaint gaddes (char *name, struct gafile *pfi, gaint mflag) {
  return gaddes_stream(name,pfi,mflag,openddf(name,pfi));
}

/* Also used for a descriptor synthesized from cubed-sphere metadata.
   Takes ownership of the stream, which finished() closes. */
gaint gaddes_stream (char *name, struct gafile *pfi, gaint mflag, FILE *stream) {
struct ddf d;
gadouble size;
gaint rc;

  mfcmn.fullyear = -999;
  pfi->mfile = NULL;
  pdfi = NULL;
  descr = stream;
  if (descr==NULL) {
    gaprnt (0,"Open Error:  Can't open description file\n");
    return (1);
  }
  memset (&d,0,sizeof(d));
  d.pfi = pfi;
  d.name = name;
  d.mflag = mflag;
  d.mcnt = -1;
  d.maxlv = 1;

  rc = readrecords(&d);
  if (!rc) {
    if (pfi->cachesize==-1L) {     /* enough for a global grid of 8-byte numbers */
      size = 8.0*pfi->dnum[0]*pfi->dnum[1];
      pfi->cachesize = size<(gadouble)LONG_MAX ? (long)size : LONG_MAX;
    }
    rc = completemembers(pfi);
  }
  if (!rc) {
    gribunits (pfi);
    rc = readmap(&d);
  }
#if GRIB2
  if (!rc) rc = pascals(&d);
#endif
  if (!rc) vectors (&d);
  if (!rc) rc = conflicts(&d);
  if (!rc) rc = places(&d);
  if (!rc) rc = samecalendar(pfi);
  if (!rc) rc = buffers(&d);
  /* A cube obtains its lookup from the first available HDF5 snapshot. */
  if (!rc && pfi->ppflag && pfi->ppflag!=GA_CUBED_SPHERE && mflag!=2 && gappcn(pfi,d.pdefread,d.pdefbytes)) rc = BADFILE;
  if (!rc) rc = templates(pfi);
  return (finished(&d,rc));
}

/* The same for the descriptor of xdfopen, which tells of a self-describing file
   what xdf gets, while gadsdf reads the rest from the file.  Of a template the
   first file has to be known for that. */

void gaxdfinit (struct xdf *xdf) {
  memset (xdf,0,sizeof(struct xdf));
  xdf->vars = -1;
}

void gaxdffree (struct xdf *xdf) {
gaint i;
  for (i=0; i<5; i++) if (xdf->axis[i].name) gree(xdf->axis[i].name,"argtext");
  if (xdf->var) gree(xdf->var,"varnames");
  gaxdfinit (xdf);
}

gaint gadxdf (char *name, struct gafile *pfi, struct xdf *xdf) {
struct ddf d;
gaint rc;

  mfcmn.fullyear = -999;
  pdfi = NULL;
  descr = openddf(name,pfi);
  if (descr==NULL) {
    gaprnt (0,"Open Error:  Can't open description file\n");
    return (1);
  }
  memset (&d,0,sizeof(d));
  d.pfi = pfi;
  d.xdf = xdf;
  d.name = name;
  rc = readrecords(&d);
  xdf->title = (d.has & HASTITLE)!=0;
  xdf->undef = (d.has & HASUNDEF)!=0;
  if (!rc && pfi->tmplat) {
    if (!xdf->axis[3].known) {
      gaprnt (0,"Open Error:  Use of OPTIONS template requires a complete TDEF entry\n");
      rc = BADFILE;
    }
    if (!rc) rc = completemembers(pfi);
    if (!rc) rc = templates(pfi);
  }
  return (finished(&d,rc));
}

/* Forward and inverse coefficients share one allocation for a linear axis. */
static void linvals (gadouble *vals, gadouble start, gadouble step) {
  vals[0] = step;
  vals[1] = start-step;
  vals[2] = -999.9;
  vals[3] = 1.0/step;
  vals[4] = -((start-step)/step);
  vals[5] = -999.9;
}

/* Switch the two horizontal axes without changing the file or its time
   template. Cubed-sphere PDEF uses ppvals[0] for the active view and
   [1..3] for map sizes and wrap, [4..15] for both linear map axes.
   ppi[0] is the active lookup and ppi[1] is the other view's cache. */
gaint gacubeview (struct gafile *pfi, gaint map) {
  gaint n=pfi->ppisiz, i, nx=4*n+3, ny=3*n+2, *offset;
  gadouble *saved=pfi->ppvals;
  if (saved[0]==map) return 0;
  if (!map && nx>INT_MAX/ny) {
    gaprnt(0,"SET CSVIEW error: six-face grid too large.\n");
    return 1;
  }
  if (!map) {
    saved[1]=pfi->dnum[0];
    saved[2]=pfi->dnum[1];
    saved[3]=pfi->wrap;
    for (i=0;i<2;i++) memcpy(saved+4+6*i,pfi->grvals[i],6*sizeof(gadouble));
  } else if (!saved[1]) {
    /* A faces descriptor has no map axes. Use the csopen map defaults. */
    saved[1]=4*n;
    saved[2]=2*n+1;
    saved[3]=1;
    linvals(saved+4,0,360.0/saved[1]);
    linvals(saved+10,-90,180.0/(saved[2]-1));
  }
  if (map && saved[1]*saved[2]>INT_MAX) {
    gaprnt(0,"SET CSVIEW error: map grid too large.\n");
    return 1;
  }
  pfi->dnum[0]=map ? (gaint)saved[1] : nx;
  pfi->dnum[1]=map ? (gaint)saved[2] : ny;
  pfi->wrap=map ? (gaint)saved[3] : 0;
  for (i=0;i<2;i++) {
    if (map) memcpy(pfi->grvals[i],saved+4+6*i,6*sizeof(gadouble));
    else linvals(pfi->grvals[i],1,1);
    pfi->gr2ab[i]=pfi->ab2gr[i]=map ? liconv : countconv;
  }
  offset=pfi->ppi[0];
  pfi->ppi[0]=pfi->ppi[1];
  pfi->ppi[1]=offset;
  saved[0]=map;
  return 0;
}

/* Process linear scaling args */

gaint deflin (char *ch, struct gafile *pfi, gaint dim, gaint flag) {
gadouble *vals,v1,v2;
size_t sz;

  sz = sizeof(gadouble)*6;
  vals = (gadouble *)galloc(sz,"vals1");
  if (vals==NULL) return (-1);

  if ((ch = nxtwrd(ch))==NULL) goto err1;
  if (getdbl(ch,&v1)==NULL || !isfinite(v1)) goto err1;
  if (flag) v2 = 1.0;
  else {
    if ((ch = nxtwrd(ch))==NULL) goto err2;
    if (getdbl(ch,&v2)==NULL || !isfinite(v2)) goto err2;
  }
  if (dim!=3 && v2<=0.0) goto err2;
  linvals(vals,v1,v2);
  pfi->grvals[dim] = vals;
  pfi->abvals[dim] = vals+3;
  pfi->ab2gr[dim] = liconv;
  pfi->gr2ab[dim] = liconv;
  pfi->linear[dim] = 1;
  return (0);

err1:
  gaprnt (0,"Open Error:  Missing or invalid dimension");
  gaprnt (0," starting value\n");
  gree(vals,"f178");
  return (1);

err2:
  gaprnt (0,"Open Error:  Missing or invalid dimension");
  gaprnt (0," increment value\n");
  gree(vals,"179");
  return (1);
}

/* Process levels values in def record */
/* Return codes:  -1 is memory allocation error, 1 is other error */

gaint deflev (char *ch, struct garec *line, struct gafile *pfi, gaint dim) {
gadouble *vvs,*vals,v1;
gaint i;
size_t sz;

  if (pfi->dnum[dim]==1) {
    i = deflin (ch, pfi, dim, 1);
    return (i);
  }

  sz = (pfi->dnum[dim]+5)*sizeof(gadouble);
  vals = (gadouble *)galloc(sz,"vals2");
  if (vals==NULL) return (-1);

  vvs = vals;
  *vvs = (gadouble)pfi->dnum[dim];
  vvs++;
  for (i=0; i<pfi->dnum[dim]; i++) {
    if ( (ch = nxtwrd(ch))==NULL) {
      if (line->first==NULL) line->first = strdup(line->mrec);
      if (garecnext(line,descr)) goto err2;
      ch = line->rec;
      while (*ch==' ' || *ch=='\t') ch++;
      if (*ch=='\0') goto err3;
    }
    if (getdbl(ch,&v1)==NULL || !isfinite(v1)) goto err1;
    *vvs = v1;
    vvs++;
  }
  free (line->first);
  line->first = NULL;
  *vvs = -999.9;
  pfi->abvals[dim] = vals;
  pfi->grvals[dim] = vals;
  pfi->ab2gr[dim] = lev2gr;
  pfi->gr2ab[dim] = gr2lev;
  pfi->linear[dim] = 0;
  return (0);

err1:
  gaprnt (0,"Open Error:  Invalid value in LEVELS data\n");
  gree(vals,"f180");
  return (1);

err2:
  gaprnt (0,"Open Error:  Unexpected EOF reading descriptor file\n");
  gaprnt (0,"   EOF occurred reading LEVELS values\n");
  gree(vals,"f181");
  return (1);

err3:
  gaprnt (0,"Open Error:  Blank Record found in LEVELS data\n");
  gree(vals,"f182");
  return (1);
}


/* Process descriptor file attribute metadata. 
   Return -1 on error. */
gaint ddfattr (char *ch, struct gafile *pfi) {
  struct gaattr *newattrib,*attrib;
  
  /* check for presence of attribute metadata */
  if ((ch=nxtwrd(ch))==NULL ) { 
    gaprnt (2,"Warning: Missing all required attribute fields \n"); 
    return (-1);
  } 
  /* parse the attribute */
  newattrib = parseattr(ch);
  if (newattrib == NULL) return (-1);
  newattrib->fromddf = 1;

  /* hang the new attribute off the gafile structure */
  if (pfi->attr) {
    /* advance to end of chain */
    attrib=pfi->attr;
    while (attrib->next) attrib = attrib->next;
    /* add new link */
    attrib->next = newattrib;
  }
  else {
    /* add first link */
    pfi->attr = newattrib;
  } 
  return(0);
}


/* Parse attribute metadata  
   Return NULL for error, pointer to gaattr structure if successful */
struct gaattr *parseattr (char *ch) {

  gaint jj,len,nctype;
  char varname[257], attrtype[129], attrname[257];     /* as in struct gaattr */
  char *attrvalue=NULL;
  char *ptr,*cmd;
  void *value=NULL;
  gafloat *fvalues;
  gadouble dval,*dvalues;
  long *lvalues;
  short *svalues;
  gaint ival;
  struct gaattr *attrib;
  size_t sz;
  
  /* check for presence of attribute metadata */
  if ((cmd=nxtwrd(ch))==NULL ) {
    gaprnt (2,"Warning: Missing all required attribute fields \n"); 
    goto err;
  } 
  
  /* get the variable name */
  len = 0;
  while (*(ch+len)!='\0' && *(ch+len)!=' ' && *(ch+len)!='\n' && *(ch+len)!='\t') len++;
  if (len>(gaint)sizeof(varname)-1) {
    gaprnt (0,"Error: the variable name of an attribute is too long\n");
    goto err;
  }
  for (jj=0; jj<len; jj++) varname[jj] = *(ch+jj);
  varname[len] = '\0';
  
  /* get the attribute type */
  if ( (ch=nxtwrd(ch))==NULL ) {
    gaprnt (2,"Warning: Missing attribute type, name, and value \n"); 
    goto err;
  } 
  len = 0;
  while (*(ch+len)!='\0' && *(ch+len)!=' ' && *(ch+len)!='\n' && *(ch+len)!='\t') len++;
  if (len>(gaint)sizeof(attrtype)-1) {
    gaprnt (0,"Error: the type of an attribute is too long\n");
    goto err;
  }
  for (jj=0; jj<len; jj++) attrtype[jj] = *(ch+jj);
  attrtype[len] = '\0';
  
  /* get the attribute name */
  if ( (ch=nxtwrd(ch))==NULL ) {
    gaprnt (2,"Warning: Missing attribute name and value \n"); 
    goto err;
  }
  len = 0;
  while (*(ch+len)!='\0' && *(ch+len)!=' ' && *(ch+len)!='\n' && *(ch+len)!='\t') len++;
  if (len>(gaint)sizeof(attrname)-1) {
    gaprnt (0,"Error: the attribute name of an attribute is too long\n");
    goto err;
  }
  for (jj=0; jj<len; jj++) attrname[jj] = *(ch+jj);
  attrname[len] = '\0';
  
  /* Set attribute nctype if it matches OPeNDAP/NetCDF data types */
  if (!(strncmp(attrtype,"Byte",4)) || 
      !(strncmp(attrtype,"byte",4))) 
    nctype = 1;
  else if (!(strncmp(attrtype,"String",6)) || 
	   !(strncmp(attrtype,"Str",   3)) ||
	   !(strncmp(attrtype,"Url",   3)) ||
	   !(strncasecmp(attrtype,"char",4))) 
    nctype = 2; 
  else if (!(strncmp(attrtype,"Int16", 5)) || 
	   !(strncmp(attrtype,"UInt16",6)) || 
	   !(strncasecmp(attrtype,"short",5))) 
    nctype = 3;
  else if (!(strncmp(attrtype,"Int32", 5)) || 
	   !(strncmp(attrtype,"UInt32",6)) ||
	   !(strncasecmp(attrtype,"int",3)) || 
	   !(strncasecmp(attrtype,"long",4))) 
    nctype = 4;
  else if (!(strncmp(attrtype,"Float32",7)) ||
	   !(strncasecmp(attrtype,"float",5))) 
    nctype = 5;
  else if (!(strncmp(attrtype,"Float64",7)) ||
	   !(strncasecmp(attrtype,"double",6))) 
    nctype = 6;
  else 
    nctype = 0;
  
  /* get the attribute value */
  if ( (ch=nxtwrd(ch))==NULL ) {
    gaprnt (2,"Warning: Missing attribute value \n"); 
    goto err;
  } 
  if ((attrvalue = (char *)galloc(strlen(ch)+1,"attrtext"))==NULL) {
    gaprnt (0,"Error: memory allocation failed for attribute metadata\n");
    goto err;
  }
  getstr (attrvalue, ch, strlen(ch));
  ptr = ch;

  /* Get attribute length*/  
  if (nctype <= 2) {
    len=strlen(attrvalue);
  }
  else {
    /* find total number of comma-delimited numerals */
    jj = 0;          
    while (1) {
      if ((ptr=getdbl(ptr,&dval))==NULL) break;      
      jj++;  
      /* advance through comma-delimited list of levels args */
      while (*ptr==' ') ptr++;               /* advance past whitespace */
      if (*ptr=='\0' || *ptr=='\n') break;   
      if (*ptr!=',') break;
      ptr++;                                /* advance past comma */
      while (*ptr==' ') ptr++;               /* advance past whitespace */
      if (*ptr=='\0' || *ptr=='\n') break;
    }
    len = jj;
  }

  /* allocate space for the attribute value */
  if (nctype <= 2) {
    sz = (len+1) * sizeof(char);
    if ((value = (void *)galloc(sz,"valuec")) == NULL) {
       gaprnt (0,"Error: memory allocation failed for attribute metadata\n");
       goto err;
    }
    strcpy(value,attrvalue);
  } else if (nctype == 3) {
    sz = len * sizeof(short);
    if ((svalues = (short *)galloc(sz,"values")) == NULL) {
       gaprnt (0,"Error: memory allocation failed for attribute metadata\n");
       goto err;
    }
    value = (void*)svalues;
    ptr = &attrvalue[0];  
    for (jj=0;jj<len;jj++) {
      if ((ptr=intprs(ptr,&ival)) == NULL) {
       gaprnt (0,"Error: failed to parse int attribute metadata\n");
       goto err;
      }
      *svalues = (short)ival;
      svalues++;
      ptr++;    /* advance past the comma */
    }
  } else if (nctype == 4) {
    sz = len * sizeof(long);
    if ((lvalues = (long *)galloc(sz,"valuel")) == NULL) {
       gaprnt (0,"Error: memory allocation failed for attribute metadata\n");
       goto err;
    }
    value = (void*)lvalues;
    ptr = &attrvalue[0];  
    for (jj=0;jj<len;jj++) {
      if ((ptr=longprs(ptr,lvalues)) == NULL) {
       gaprnt (0,"Error: failed to parse int attribute metadata\n");
       goto err;
      }
      lvalues++;
      ptr++;    /* advance past the comma */
    }
  } else if (nctype == 5) {
    sz = len * sizeof(gafloat);
    if ((fvalues = (gafloat *)galloc(sz,"valuef")) == NULL) {
       gaprnt (0,"Error: memory allocation failed for attribute metadata\n");
       goto err;
    }
    value = (void*)fvalues;
    ptr = &attrvalue[0];  
    for (jj=0;jj<len;jj++) {
      if ((ptr=getdbl(ptr,&dval)) == NULL) {
       gaprnt (0,"Error: failed to parse float attribute metadata\n");
       goto err;
      }
      *fvalues = (gafloat)dval;
      fvalues++;
      ptr++;    /* advance past the comma */
    }
  } else if (nctype == 6) {
    sz = len * sizeof(gadouble);
    if ((dvalues = (void *)galloc(sz,"valued")) == NULL) {
       gaprnt (0,"Error: memory allocation failed for attribute metadata\n");
       goto err;
    }
    value = (void*)dvalues;
    ptr = &attrvalue[0];  
    for (jj=0;jj<len;jj++) {
      if ((ptr=getdbl(ptr,&dval)) == NULL) {
       gaprnt (0,"Error: failed to parse double attribute metadata\n");
       goto err;
      }
      *dvalues = dval;
      dvalues++;
      ptr++;    /* advance past the comma */
    }
  } 
  else {
    gaprntf (0,"Error: attribute data type not handled: nctype = %d \n",nctype);
    goto err;
  }
  
  /* Everything parsed and allocated OK, so allocate and populate a gaattr structure */
  sz = sizeof(struct gaattr);
  attrib = (struct gaattr *) galloc(sz,"attrib");
  if (attrib != NULL) {
    strcpy(attrib->varname,varname);
    strcpy(attrib->name,attrname);
    strcpy(attrib->type,attrtype);
    attrib->nctype = nctype;
    attrib->len = len;
    attrib->value = value;
    attrib->fromddf = 0;
    attrib->next = NULL;
  } else {
    gaprnt (0,"Error: memory allocation failed for attribute metadata\n");
    goto err;
  }
  /* return the pointer to the attribute structure */
  gree(attrvalue,"f184a");
  return attrib;

 err:
  if (attrvalue) gree(attrvalue,"f184a");
  if (value) gree(value,"f184");
  return(NULL);
}
 

/* Allocate and initialize a gafile structure */

struct gafile *getpfi (void) {
struct gafile *pfi=(struct gafile *)galloc(sizeof(struct gafile),"pfi");
  if (pfi==NULL) return (NULL);

  /* No names, no flags, and no memory: a plain file, not swapped, with direct
     access, from south to north and upward, on a lat-lon grid */
  memset (pfi,0,sizeof(struct gafile));
  pfi->type = 1;         /* Assume grid unless told otherwise */
  pfi->undef = -9.99e8;
  pfi->ncid = pfi->ncroot = -999;      /* No netcdf file open */
  pfi->group = NULL;
  pfi->sdid = -999;      /* No hdfsds file open */
  pfi->h5id = -999;      /* No hdf5 file open */
  pfi->fseq = -999;      /* No sequence number assigned */
  pfi->dhandle = -999;   /* Assume not a gadods stn data set */
  pfi->grbgrd = -999;
  pfi->cachesize = -1;   /* if <0, a good default cache size has not been calcuated */
  return (pfi);
}

/* Free a gafile structure and associated storage.  If the flag is
   true, DO NOT free the storage related to scaling transforms,
   since someone, somewhere,  may still be pointing to that. */

void frepfi (struct gafile *pfi, gaint flag) {
struct gaattr *attrib, *nextattrib;
struct gaindx *pindx;
struct gaindxb *pindxb;
#if GRIB2
struct gag2indx *g2indx;
#endif
struct gachsub *pchsub,*pch2;
gaint i;

/* these are listed in the order in which they appear in the pfi declaration in grads.h */
#if USEADIOS2==1 && !defined(STNDALN)
  if (pfi->adios2) gaadios_close(pfi);
#endif
  if (pfi->tempname) gree(pfi->tempname,"f56");
  if (pfi->mnam)   gree(pfi->mnam,"f57");
  if (pfi->rbuf)   gree(pfi->rbuf,"f58");
  if (pfi->sbuf)   gree(pfi->sbuf,"f58");
  if (pfi->pbuf)   gree(pfi->pbuf,"f59");
  if (pfi->bbuf)   gree(pfi->bbuf,"f60");
  if (pfi->ubuf)   gree(pfi->ubuf,"f61");
  if (pfi->tstrt)  gree(pfi->tstrt,"f62");
  if (pfi->tcnt)   gree(pfi->tcnt,"f63");
  if (pfi->pvar1)  gree(pfi->pvar1,"f64");
  for (i=0; i<pfi->nsdfdims; i++) gree(pfi->sdfdims[i].name,"sdfdimname");
  if (pfi->sdfdims) gree(pfi->sdfdims,"sdfdims");
  if (pfi->group) gree(pfi->group,"group");
  if (pfi->ens1)   gree(pfi->ens1,"f65");
  for (i=0; i<9; i++) { if (pfi->ppi[i]) gree(pfi->ppi[i],"f66"); pfi->ppi[i]=NULL; }
  for (i=0; i<9; i++) { if (pfi->ppf[i]) gree(pfi->ppf[i],"f67"); pfi->ppf[i]=NULL; }
  if (pfi->ppw) { gree(pfi->ppw,"f68"); pfi->ppw=NULL; }
  if (!flag) for (i=0; i<5; i++) if (pfi->grvals[i]) gree(pfi->grvals[i],"f69");
  if (pfi->pindx) {
    pindx = pfi->pindx;
    if (pindx->hipnt)  gree(pindx->hipnt,"f70");
    if (pindx->hfpnt)  gree(pindx->hfpnt,"f71");
    if (pindx->intpnt) gree(pindx->intpnt,"f72");
    if (pindx->fltpnt) gree(pindx->fltpnt,"f73");
    gree(pindx,"f74");
    pfi->pindx = NULL;
  }
  if (pfi->pindxb) {
    pindxb = pfi->pindxb;
    if (pindxb->bigpnt)  gree(pindxb->bigpnt,"b98");
    gree(pindxb,"b99");
    pfi->pindxb = NULL;
  }
#if GRIB2
  if (pfi->g2indx) {
    g2indx = pfi->g2indx;
    if (g2indx->g2intpnt) gree(g2indx->g2intpnt,"f75");
    if (g2indx->g2bigpnt) gree(g2indx->g2bigpnt,"b75");
    gree(g2indx,"f76");
    pfi->g2indx = NULL;
  }
#endif
  if (pfi->fnums)  gree(pfi->fnums,"f77");
  pchsub = pfi->pchsub1;
  while (pchsub) {
    if (pchsub->ch) gree(pchsub->ch,"f78");
    pch2 = pchsub->forw;
    gree(pchsub,"f79");
    pchsub = pch2;
  }
  if (pfi->scattr) gree(pfi->scattr,"f80");
  if (pfi->ofattr) gree(pfi->ofattr,"f81");
  if (pfi->undefattr) gree(pfi->undefattr,"f82");
  if (pfi->undefattr2) gree(pfi->undefattr2,"f82b");
  if (pfi->bufrinfo) gree(pfi->bufrinfo,"f83");
#ifndef STNDALN
  if (pfi->bufrdset) gabufr_close(pfi->bufrdset);
#endif
  while (pfi->attr != NULL) {
    /* point to first block in chain */
    attrib = pfi->attr;  
    if (attrib->next == NULL) {
      /* first block is only block */
      pfi->attr = NULL; 
    }
    else {
      /* move start of chain from 1st to 2nd block */
      nextattrib = attrib->next;
      pfi->attr = nextattrib;
    }
    /* release memory from 1st block */
    if (attrib->value) gree(attrib->value,"f85");
    gree(attrib,"f86");
  }
  gree(pfi,"f87");
}


/* Routine to calculate or input the interpolation constants needed for
   the implicit interpolation from pre-projected grids to lat-lon. */

gaint gappcn (struct gafile *pfi, gaint pdefop1, gaint pdefop2) {
gaint size,i,j,ii,jj;
gadouble lat,lon,rii,rjj;
gadouble *dx, *dy, *dw, dum;
gadouble pi;
gafloat *fvals=NULL;
gaint *ioff, rdw, rc, pnum, wflg;
size_t sz;

  dw=NULL;
  size = pfi->dnum[0]*pfi->dnum[1];

  /* Allocate space needed for the ppi and ppf grids */
  if (pfi->ppflag != 8) {
    sz = sizeof(gaint)*size;
    if ((pfi->ppi[0] = (gaint*)galloc(sz,"ppi0")) == NULL) goto merr;
    sz = sizeof(gadouble)*size;
    if ((pfi->ppf[0] = (gadouble*)galloc(sz,"ppf0")) == NULL) goto merr;
    sz = sizeof(gadouble)*size;
    if ((pfi->ppf[1] = (gadouble*)galloc(sz,"ppf1")) == NULL) goto merr;
    if (pfi->ppwrot) {
      sz = sizeof(gadouble)*size;
      if ((pfi->ppw  = (gadouble *)galloc(sz,"ppw")) == NULL) goto merr;
    }
  }

  /* pdef bilin */
  if (pfi->ppflag==7) {
    /* allocate memory to temporarily store array of floats to be read from pdef file */
    sz = sizeof(gafloat)*size;
    if ((fvals = (gafloat*)galloc(sz,"ppfvals")) == NULL) goto merr;

    if (pdefop1==2) {  /* sequential -- read the 4-byte header */
      rc = fread(&rdw, sizeof(gaint), 1, pdfi);
      if (rc!=1) goto merr2;
    }

    /* read the grid of pdef ivals into fvals array */
    rc = fread(fvals, sizeof(gafloat), size, pdfi); if (rc!=size) goto merr2; 
    /* byte swap if necessary */
    if ((pdefop2==2 && !BYTEORDER) || (pdefop2==3 &&  BYTEORDER)) gabswp (fvals,size);
    /* cast to doubles */
    for (i=0; i<size; i++) *(pfi->ppf[0]+i) = (gadouble)fvals[i];

    if (pdefop1==2) {  /* sequential -- read the 4-byte footer and next header */
      rc = fread(&rdw, sizeof(gaint), 1, pdfi); if (rc!=1) goto merr2;
      rc = fread(&rdw, sizeof(gaint), 1, pdfi); if (rc!=1) goto merr2;
    }
 
    /* read the grid of pdef jvals into fvals array */
    rc = fread(fvals, sizeof(gafloat), size, pdfi); if (rc!=size) goto merr2;
    /* byte swap if necessary */
    if ((pdefop2==2 && !BYTEORDER) || (pdefop2==3 &&  BYTEORDER)) gabswp (fvals,size);
    /* cast to doubles */
    for (i=0; i<size; i++) *(pfi->ppf[1]+i) = (gadouble)fvals[i];

    if (pdefop1==2) {  /* sequential -- read the 4-byte footer and next header */
      rc = fread(&rdw, sizeof(gaint), 1, pdfi); if (rc!=1) goto merr2;
      rc = fread(&rdw, sizeof(gaint), 1, pdfi); if (rc!=1) goto merr2;
    }

    /* read the grid of wind rotation vals */
    rc = fread(fvals, sizeof(gafloat), size, pdfi); if (rc!=size) goto merr2;
    /* byte swap if necessary */
    if ((pdefop2==2 && !BYTEORDER) || (pdefop2==3 &&  BYTEORDER)) gabswp (fvals,size);
    /* cast to doubles */
    for (i=0; i<size; i++) *(pfi->ppw+i) = (gadouble)fvals[i];

    /* Fill grids of file offsets and weights (dx,dy) for pdef grid interpolation */
    ioff = pfi->ppi[0];
    dx = pfi->ppf[0];
    dy = pfi->ppf[1];
    dw = pfi->ppw;
    wflg = 0;
    for (j=0; j<pfi->dnum[1]; j++) {
      for (i=0; i<pfi->dnum[0]; i++) {
        if (*dx < 0.0) *ioff = -1;
        else {
	  /* ii and jj are integer parts of i and j values read from pdef bilin file */
          ii = (gaint)(*dx);
          jj = (gaint)(*dy);
	  /* dx and dy are now the remainder after the integer part is subtracted out */
          *dx = *dx - (gadouble)ii;
          *dy = *dy - (gadouble)jj;
	  /* if ii and jj values are outside the native grid, they are not used */
          if (ii<1 || ii>pfi->ppisiz-1 || jj<1 || jj>pfi->ppjsiz-1) {
            *ioff = -1;
          } else {
	    /* ioff index values (pfi->ppi) start from 0 instead of 1 */
            *ioff = (jj-1)*pfi->ppisiz + ii - 1;
          }
        }
        if (fabs(*dw) > 0.00001) wflg = 1;
        ioff++; dx++; dy++, dw++;
      }
    }
    pfi->ppwrot = wflg;

  /* When pdef is a file, read in the offsets of the points to use and their weights, 
     as well as the array of wind rotation values to use */

  } else if (pfi->ppflag==8) {
    pnum = (gaint)(pfi->ppvals[0]+0.1);
    /* allocate memory for array of floats to be read from pdef file */
    sz = sizeof(gafloat)*size;
    if ((fvals = (gafloat*)galloc(sz,"ppfvals")) == NULL) goto merr;

    /* get weights and offsets from pdef file */
    for (i=0; i<pnum; i++) {
      /* allocate memory for the array of offsets */
      sz = sizeof(gaint)*size;
      if ((pfi->ppi[i] = (gaint*)galloc(sz,"ppi3")) == NULL) goto merr;
      /* sequential -- header */
      if (pdefop1==2) { rc = fread(&rdw, sizeof(gaint), 1, pdfi); if (rc!=1) goto merr2; }
      /* read the offsets */
      rc = fread(pfi->ppi[i], sizeof(gaint), size, pdfi); if (rc!=size) goto merr2;
      /* byte swap if necessary */
      if ((pdefop2==2 && !BYTEORDER) || (pdefop2==3 &&  BYTEORDER)) 
	gabswp((gafloat *)(pfi->ppi[i]),size);
      /* sequential -- footer */
      if (pdefop1==2) { rc = fread(&rdw, sizeof(gaint), 1, pdfi); if (rc!=1) goto merr2; }
 
      /* allocate memory for array of weights */
      sz = sizeof(gadouble)*size;
      if ((pfi->ppf[i] = (gadouble*)galloc(sz,"ppf2")) == NULL) goto merr;
      /* sequential -- header */
      if (pdefop1==2) { rc = fread(&rdw, sizeof(gaint), 1, pdfi); if (rc!=1) goto merr2; }
      /* read the floating-point weights */
      rc = fread(fvals, sizeof(gafloat), size, pdfi); if (rc!=size) goto merr2;
      /* byte swap if necessary */
      if ((pdefop2==2 && !BYTEORDER) || (pdefop2==3 &&  BYTEORDER)) gabswp(fvals,size);
      /* cast to doubles */
      for (j=0; j<size; j++) *(pfi->ppf[i]+j) = (gadouble)fvals[j];
      /* sequential -- footer */
      if (pdefop1==2) { rc = fread(&rdw, sizeof(gaint), 1, pdfi); if (rc!=1) goto merr2; }
    }

    /* allocate memory and read in the wind rotation values */
    sz = sizeof(gadouble)*size;
    if ((pfi->ppw = (gadouble *)galloc(sz,"ppw2")) == NULL) goto merr;
    /* sequential -- header */
    if (pdefop1==2) { rc = fread(&rdw, sizeof(gaint), 1, pdfi); if (rc!=1) goto merr2; }
    rc = fread(fvals, sizeof(gafloat), size, pdfi); if (rc!=size) goto merr2;
    /* byte swap if necessary */
    if ((pdefop2==2 && !BYTEORDER) || (pdefop2==3 &&  BYTEORDER)) gabswp(fvals,size);
    /* cast to doubles */
    for (i=0; i<size; i++) *(pfi->ppw+i) = (gadouble)fvals[i];

    /* set wind rotation flag */
    dw = pfi->ppw;
    wflg = 0;
    for (i=0; i<size; i++) {
      if (fabs(*dw) > 0.00001) wflg = 1;
      dw++;
    }
    pfi->ppwrot = wflg;
    
    /* If native data is grib, and the "pdef file" keyword is used,
       then the offsets in the file are assumed to be 0-based.
       The code in gaprow() expects 1-based offsets, so we add 1
       and check to make sure offsets don't exceed isize*jsize. */
    if (pfi->idxflg && pfi->type==1 && pfi->pdefgnrl==0) {
      for (i=0; i<pnum; i++) {
	for (j=0; j<size; j++) {
	  if (*(pfi->ppi[i]+j) == pfi->ppisiz * pfi->ppjsiz) {
	    gaprnt (0,"PDEF FILE Error: The offsets in the pdef file for native \n");
	    gaprnt (0,"  GRIB data must be 0-based (i.e., >= 0 and < isize*jsize). \n"); 
	    gaprnt (0,"  Use the PDEF GENERAL keyword for 1-based file offsets.\n"); 
	    goto err;
	  }
	  *(pfi->ppi[i]+j) = 1 + *(pfi->ppi[i]+j);
	}
      }
    }
    /* If native data is NOT grib, and the "pdef file" keyword is used,
       then the offsets in the file are assumed to be 1-based.
       The code in gaprow() expects 1-based offsets, so we just
       check to make sure offsets don't equal 0. */
    if (pfi->idxflg==0 && pfi->type==1 && pfi->pdefgnrl==0) {
      for (i=0; i<pnum; i++) {
	for (j=0; j<size; j++) {
	  if (*(pfi->ppi[i]+j) == 0) {
	    gaprnt (0,"PDEF FILE Error: The offsets in the pdef file \n");
	    gaprnt (0,"  must be 1-based (i.e., > 0 and <= isize*jsize). \n"); 
	    goto err;
	  }
	}
      }
    }
    /* The "pdef general" keyword means the offsets in the file are always 1-based.
       Check to make sure offsets don't equal 0. */
    if (pfi->pdefgnrl==1) {
      for (i=0; i<pnum; i++) {
	for (j=0; j<size; j++) {
	  if (*(pfi->ppi[i]+j) == 0) {
	    gaprnt (0,"PDEF GENERAL Error: The offsets in the pdef file \n");
	    gaprnt (0,"  must be 1-based (i.e., > 0 and <= isize*jsize). \n"); 
	    goto err;
	  }
	}
      }
    }

  } /* matches  else if (pfi->ppflag==8) */

  else {

    /* When a supported projection is specified, calculate 
       three constants at each lat-lon grid point: offset 
       of the ij gridpoint, and the delta x and delta y values. */
    
    pi = M_PI;
    ioff = pfi->ppi[0];
    dx = (gadouble*)pfi->ppf[0];
    dy = (gadouble*)pfi->ppf[1];
    if (pfi->ppwrot) dw = (gadouble*)pfi->ppw;
    /* get i,j values in preprojected grid for each lat/lon point */
    for (j=0; j<pfi->dnum[1]; j++) {
      lat = pfi->gr2ab[1](pfi->grvals[1],(gadouble)(j+1));
      for (i=0; i<pfi->dnum[0]; i++) {
        lon = pfi->gr2ab[0](pfi->grvals[0],(gadouble)(i+1));
	if (pfi->ppflag==3) {             
	  if (pfi->ppwrot) {               /* PDEF lccr */
	    ll2lc (pfi->ppvals, lat, lon, &rii, &rjj, dw);   
	  } 
	  else {                           /* PDEF lcc */
	    ll2lc (pfi->ppvals, lat, lon, &rii, &rjj, &dum);
	  }
        } 
	else if (pfi->ppflag==4) {         /* PDEF eta.u */
          ll2eg (pfi->ppisiz,pfi->ppjsiz,pfi->ppvals, lon, lat, &rii, &rjj, dw);
        } 
	else if (pfi->ppflag==5) {         /* PDEF pse */
          ll2pse (pfi->ppisiz,pfi->ppjsiz,pfi->ppvals, lon, lat, &rii, &rjj);
        } 
	else if (pfi->ppflag==6) {         /* PDEF ops */  
          ll2ops (pfi->ppvals, lon, lat, &rii, &rjj);
        } 
	else if (pfi->ppflag==9) {         
	  if(pfi->ppwrot) {                /* PDEF rotllr */
	    ll2rotll (pfi->ppvals, lat, lon, &rii, &rjj, dw);
	  } else {                         /* PDEF rotll */
	    ll2rotll (pfi->ppvals, lat, lon, &rii, &rjj, &dum);
	  }
	}
	else {                             /* PDEF nps and sps */
	  w3fb04(lat, -1.0*lon, pfi->ppvals[3], -1.0*pfi->ppvals[2], &rii, &rjj);
          rii = rii + pfi->ppvals[0];  /* Normalize based on pole point */ 
          rjj = rjj + pfi->ppvals[1];
          *dw = (pfi->ppvals[2]-lon) * pi/180.0;  /* wind rotation amount */
          if (pfi->ppflag==2) *dw = pi - *dw;
        }
        ii = (gaint)rii;
        jj = (gaint)rjj;
        *dx = rii - (gadouble)ii;
        *dy = rjj - (gadouble)jj;
        if (ii<1 || ii>pfi->ppisiz-1 || 
	    jj<1 || jj>pfi->ppjsiz-1) {
          *ioff = -1;
        } else {
          *ioff = (jj-1)*pfi->ppisiz + ii - 1;
        }
	ioff++; dx++; dy++;
        if (pfi->ppwrot) dw++;
      }
    }
  }
  if (fvals!=NULL) gree(fvals,"f80g");
  return(0);

merr:
  gaprnt (0,"Open Error:  Memory allocation error in pdef handler\n");
  goto err;
merr2:
  gaprnt (0,"Open Error:  I/O Error on pdef file read\n");
  goto err;

err:
  if (pfi->ppi[0]!=NULL) { gree(pfi->ppi[0],"f80a"); pfi->ppi[0]=NULL; }
  if (pfi->ppf[0]!=NULL) { gree(pfi->ppf[0],"f80c"); pfi->ppf[0]=NULL; }
  if (pfi->ppf[1]!=NULL) { gree(pfi->ppf[1],"f80d"); pfi->ppf[1]=NULL; }
  if (pfi->ppwrot && pfi->ppw!=NULL) { gree(pfi->ppw,"f80e"); pfi->ppw=NULL; }
  if (fvals!=NULL) gree(fvals,"f80f");
  return(1);

}

void w3fb04 (gadouble alat, gadouble along, gadouble xmeshl, gadouble orient,
     gadouble *xi, gadouble *xj) {

/*
C
C SUBPROGRAM: W3FB04         LATITUDE, LONGITUDE TO GRID COORDINATES
C   AUTHOR: MCDONELL,J.      ORG: W345       DATE: 90-06-04
C
C ABSTRACT: CONVERTS THE COORDINATES OF A LOCATION ON EARTH FROM THE
C   NATURAL COORDINATE SYSTEM OF LATITUDE/LONGITUDE TO THE GRID (I,J)
C   COORDINATE SYSTEM OVERLAID ON A POLAR STEREOGRAPHIC MAP PRO-
C   JECTION TRUE AT 60 DEGREES N OR S LATITUDE. W3FB04 IS THE REVERSE
C   OF W3FB05.
C
C PROGRAM HISTORY LOG:
C   77-05-01  J. MCDONELL
C   89-01-10  R.E.JONES   CONVERT TO MICROSOFT FORTRAN 4.1
C   90-06-04  R.E.JONES   CONVERT TO SUN FORTRAN 1.3
C   93-01-26  B. Doty     converted to C
C
C USAGE:  CALL W3FB04 (ALAT, ALONG, XMESHL, ORIENT, XI, XJ)
C
C   INPUT VARIABLES:
C     NAMES  INTERFACE DESCRIPTION OF VARIABLES AND TYPES
C     ------ --------- -----------------------------------------------
C     ALAT   ARG LIST  LATITUDE IN DEGREES (<0 IF SH)
C     ALONG  ARG LIST  WEST LONGITUDE IN DEGREES
C     XMESHL ARG LIST  MESH LENGTH OF GRID IN KM AT 60 DEG LAT(<0 IF SH)
C                   (190.5 LFM GRID, 381.0 NH PE GRID,-381.0 SH PE GRID)
C     ORIENT ARG LIST  ORIENTATION WEST LONGITUDE OF THE GRID
C                   (105.0 LFM GRID, 80.0 NH PE GRID, 260.0 SH PE GRID)
C
C   OUTPUT VARIABLES:
C     NAMES  INTERFACE DESCRIPTION OF VARIABLES AND TYPES
C     ------ --------- -----------------------------------------------
C     XI     ARG LIST  I OF THE POINT RELATIVE TO NORTH OR SOUTH POLE
C     XJ     ARG LIST  J OF THE POINT RELATIVE TO NORTH OR SOUTH POLE
C
C   SUBPROGRAMS CALLED:
C     NAMES                                                   LIBRARY
C     ------------------------------------------------------- --------
C     COS SIN                                                 SYSLIB
C
C   REMARKS: ALL PARAMETERS IN THE CALLING STATEMENT MUST BE
C     REAL. THE RANGE OF ALLOWABLE LATITUDES IS FROM A POLE TO
C     30 DEGREES INTO THE OPPOSITE HEMISPHERE.
C     THE GRID USED IN THIS SUBROUTINE HAS ITS ORIGIN (I=0,J=0)
C     AT THE POLE IN EITHER HEMISPHERE, SO IF THE USER'S GRID HAS ITS
C     ORIGIN AT A POINT OTHER THAN THE POLE, A TRANSLATION IS NEEDED
C     TO GET I AND J. THE GRIDLINES OF I=CONSTANT ARE PARALLEL TO A
C     LONGITUDE DESIGNATED BY THE USER. THE EARTH'S RADIUS IS TAKEN
C     TO BE 6371.2 KM.
C
C ATTRIBUTES:
C   LANGUAGE: SUN FORTRAN 1.4
C   MACHINE:  SUN SPARCSTATION 1+
C*/

static gadouble d2r = M_PI/180.0;
static gadouble earthr = 6371.2;

gadouble re,xlat,wlong,r;

      re   = (earthr * 1.86603) / xmeshl;
      xlat = alat * d2r;

      if (xmeshl>0.0) {
        wlong = (along + 180.0 - orient) * d2r;
        r     = (re * cos(xlat)) / (1.0 + sin(xlat));
        *xi    = r * sin(wlong);
        *xj    = r * cos(wlong);

      } else {

        re    = -re;
        xlat =  -xlat;
        wlong = (along - orient) * d2r;
        r     = (re * cos(xlat)) / (1.0+ sin(xlat));
        *xi   =  r * sin(wlong);
        *xj   = -r * cos(wlong);
      }
}

/* Lambert conformal conversion */

void ll2lc (gadouble *vals, gadouble grdlat, gadouble grdlon, gadouble *grdi, gadouble *grdj, gadouble *wrot) {

/*  Subroutine to convert from lat-lon to lambert conformal i,j.
    Provided by NRL Monterey; converted to C 6/15/94.

c          SUBROUTINE: ll2lc
c
c          PURPOSE: To compute i- and j-coordinates of a specified
c                   grid given the latitude and longitude points.
c                   All latitudes in this routine start
c                   with -90.0 at the south pole and increase
c                   northward to +90.0 at the north pole.  The
c                   longitudes start with 0.0 at the Greenwich
c                   meridian and increase to the east, so that
c                   90.0 refers to 90.0E, 180.0 is the inter-
c                   national dateline and 270.0 is 90.0W.
c
c          INPUT VARIABLES:
c
c  vals+0    latref: latitude at reference point (iref,jref)
c 		    
c  vals+1    lonref: longitude at reference point (iref,jref)
c 		    
c  vals+2    iref:   i-coordinate value of reference point
c 		    
c  vals+3    jref:   j-coordinate value of reference point
c 		    
c  vals+4    stdlt1: standard latitude of grid (S True lat)
c 		    
c  vals+5    stdlt2: second standard latitude of grid (only required
c                    if igrid = 2, lambert conformal) (N True lat)
c 		    
c  vals+6    stdlon: standard longitude of grid (longitude that
c                     points to the north)
c 		    
c  vals+7    delx:   grid spacing of grid in x-direction
c                    for igrid = 1,2,3 or 4, delx must be in meters
c                    for igrid = 5, delx must be in degrees
c 		    
c  vals+8    dely:   grid spacing (in meters) of grid in y-direction
c                    for igrid = 1,2,3 or 4, delx must be in meters
c                    for igrid = 5, dely must be in degrees
c
c            grdlat: latitude of point (grdi,grdj)
c
c            grdlon: longitude of point (grdi,grdj)
c
c            grdi:   i-coordinate(s) that this routine will generate
c                    information for
c
c            grdj:   j-coordinate(s) that this routine will generate
c                    information for
c
*/

  gadouble pi, pi2, pi4, d2r, r2d, radius, omega4;
  gadouble gcon,ogcon,H,deg,cn1,cn2,cn3,cn4,rih,xih,yih,rrih,check;
  gadouble alnfix,alon,x,y,windrot;
  gadouble latref,lonref,iref,jref,stdlt1,stdlt2,stdlon,delx,dely;

  pi = M_PI;
  pi2 = pi/2.0;
  pi4 = pi/4.0;
  d2r = pi/180.0;
  r2d = 180.0/pi;
  radius = 6371229.0;
  omega4 = 4.0*pi/86400.0;

  latref = *(vals+0);    
  lonref = *(vals+1);    
  iref   = *(vals+2);    
  jref   = *(vals+3);    
  stdlt1 = *(vals+4);    
  stdlt2 = *(vals+5);    
  stdlon = *(vals+6);    
  delx   = *(vals+7);    
  dely   = *(vals+8);    
                    
/* case where standard lats are the same */
/* corrected by Dan Geiszler of NRL; fabs of the 
   lats was required for shem cases */

  if (stdlt1 == stdlt2) {
    gcon = sin(d2r*(fabs(stdlt1)));
  } else {
    gcon = (log(sin((90.0-fabs(stdlt1))*d2r))
	   -log(sin((90.0-fabs(stdlt2))*d2r)))
          /(log(tan((90.0-fabs(stdlt1))*0.5*d2r))
           -log(tan((90.0-fabs(stdlt2))*0.5*d2r)));
  }
  ogcon = 1.0/gcon;
  H = fabs(stdlt1)/(stdlt1);        /* 1 for NHem, -1 for SHem */
  cn1 = sin((90.0-fabs(stdlt1))*d2r);
  cn2 = radius*cn1*ogcon;
  deg = (90.0-fabs(stdlt1))*d2r*0.5;
  cn3 = tan(deg);
  deg = (90.0-fabs(latref))*d2r*0.5;
  cn4 = tan(deg);
  rih = cn2*pow((cn4/cn3),gcon);

  xih =  rih*sin((lonref-stdlon)*d2r*gcon);
  yih = -rih*cos((lonref-stdlon)*d2r*gcon)*H;
  deg = (90.0-grdlat*H)*0.5*d2r;
  cn4 = tan(deg);
  rrih = cn2*pow((cn4/cn3),gcon);
  check  = 180.0-stdlon;
  alnfix = stdlon+check;
  alon   = grdlon+check;

  while (alon<  0.0) alon = alon+360.0;
  while (alon>360.0) alon = alon-360.0;

  deg = (alon-alnfix)*gcon*d2r;
  x =  rrih*sin(deg);
  y = -rrih*cos(deg)*H;
  *grdi = iref + (x-xih)/delx;
  *grdj = jref + (y-yih)/dely;
  windrot=gcon*(stdlon-grdlon)*d2r;
  *wrot=windrot;
}

/* NMC eta ll to xy map  */

void ll2eg (gaint im, gaint jm, gadouble *vals,  gadouble grdlon, gadouble grdlat,
	    gadouble *grdi, gadouble *grdj, gadouble *alpha) {

/*  Subroutine to convert from lat-lon to NMC eta i,j.

    Provided by Eric Rogers NMC; 
    Converted to C 3/29/95 by Mike Fiorino
    Modified 9/2004 by J.M.Adams to correct grdi/j and alpha calculations

c          SUBROUTINE: ll2eg
c
c          PURPOSE: To compute i- and j-coordinates of a specified
c                   grid given the latitude and longitude points.
c                   All latitudes in this routine start
c                   with -90.0 at the south pole and increase
c                   northward to +90.0 at the north pole.  The
c                   longitudes start with 0.0 at the Greenwich
c                   meridian and increase to the east, so that
c                   90.0 refers to 90.0E, 180.0 is the inter-
c                   national dateline and 270.0 is 90.0W.
c
c          INPUT VARIABLES:
c
c  vals+0    tlm0d: longitude of the reference center point
c  vals+1    tph0d: latitude of the reference center point
c  vals+2    dlam:  dlon grid increment in deg
c  vals+3    dphi:  dlat grid increment in deg
c
c            grdlat: latitude of point (grdi,grdj)
c            grdlon: longitude of point (grdi,grdj)
c            grdi:   i-coordinate(s) that this routine will generate
c                    information for
c            grdj:   j-coordinate(s) that this routine will generate
c                    information for
*/

  gadouble d2r,r2d, earthr;
  gadouble tlm0d,tph0d,dlam,dphi;
  gadouble phi,lam,lam0,phi0;
  gadouble x,y,z,xx,bigphi,biglam;
  gadouble dlmd,dphd,wbd,sbd;

  d2r = M_PI/180.0;
  r2d = 1.0/d2r;
  earthr = 6371.2;

  tlm0d = -*(vals+0); /* convert + W to + E, the grads standard for longitude */
  tph0d =  *(vals+1);
  dlam  = (*(vals+2))*0.5;
  dphi  = (*(vals+3))*0.5;

  /* convert to radians */
  phi   =  grdlat*d2r;          /* grid latitude */
  lam   = -grdlon*d2r;          /* grid longitude, convert +W to +E, the grads standard */
  phi0  = tph0d*d2r;            /* center latitude  */
  lam0  = tlm0d*d2r;            /* center longitude */

  /* Transform grid lat/lon */
  x = cos(phi0)*cos(phi)*cos(lam-lam0)+sin(phi0)*sin(phi);
  y = -cos(phi)*sin(lam-lam0);
  z = -sin(phi0)*cos(phi)*cos(lam-lam0)+cos(phi0)*sin(phi);
  biglam = atan2(y,x)/d2r;                  /* transformed lon in degrees */
  bigphi = atan2(z,sqrt(x*x+y*y))/d2r;      /* transformed lat in degrees */

  /* Convert transformed lat/lon -> i,j */
  dlmd  = (*(vals+2));
  dphd  = (*(vals+3));
  wbd = (-1)*0.5*(im-1)*dlmd;               /* western boundary of transformed grid */
  sbd = (-1)*0.5*(jm-1)*dphd;               /* southern boundary of transformed grid */
  *grdi = 1.0 + (biglam-wbd)/dlmd;
  *grdj = 1.0 + (bigphi-sbd)/dphd;

  /* params for wind rotation alpha, alpha>0 ==> counter clockwise rotation */
  xx=sin(phi0)*sin(biglam*d2r)/cos(phi);
  if (xx < -1.0) xx = -1.0;
  else if (xx > 1.0) xx = 1.0;
  *alpha = (-1)*asin(xx);

}

void ll2pse (gaint im, gaint jm, gadouble *vals, gadouble lon, gadouble lat,
	     gadouble *grdi, gadouble *grdj) {


  /* Convert from geodetic latitude and longitude to polar stereographic
     grid coordinates.  Follows mapll by V. J. Troisi.         */
  /* Conventions include that slat and lat must be absolute values */
  /* The hemispheres are controlled by the sgn parameter */
  /* Bob Grumbine 15 April 1994. */

  const gadouble rearth = 6378.273e3;
  const gadouble eccen2 = 0.006693883;
  const gadouble pi = M_PI;

  gadouble cdr, alat, along, e, e2;
  gadouble t, x, y, rho, sl, tc, mc;
  gadouble slat,slon,xorig,yorig,sgn,polei,polej,dx,dy;

  slat=*(vals+0);
  slon=*(vals+1);
  polei=*(vals+2);
  polej=*(vals+3);
  dx=*(vals+4)*1000;
  dy=*(vals+5)*1000;
  sgn=*(vals+6);

  xorig = -polei*dx;
  yorig = -polej*dy;

  cdr   = 180./pi;
  alat  = lat/cdr;
  along = lon/cdr;
  e2 = eccen2;
  e  = sqrt(eccen2);

  if ( fabs(lat) > 90.)  {
    *grdi = -1;
    *grdj = -1;
    return;
  }
  else {
    t = tan(pi/4. - alat/2.) /
      pow( (1.-e*sin(alat))/(1.+e*sin(alat)) , e/2.);

    if ( fabs(90. - slat) < 1.E-3) {
      rho = 2.*rearth*t/
	pow( pow(1.+e,1.+e) * pow(1.-e,1.-e) , e/2.);
    }
    else {
      sl = slat/cdr;
      tc = tan(pi/4.-sl/2.) /
	pow( (1.-e*sin(sl))/(1.+e*sin(sl)), (e/2.) );
      mc = cos(sl)/ sqrt(1.-e2*sin(sl)*sin(sl) );
      rho = rearth * mc*t/tc;
    }

    x = rho*sgn*cos(sgn*(along+slon/cdr));
    y = rho*sgn*sin(sgn*(along+slon/cdr));

    *grdi = (x - xorig)/dx+1;
    *grdj = (y - yorig)/dy+1;

    return;
  }

}

void ll2ops(gadouble *vals, gadouble lni, gadouble lti, gadouble *grdi, gadouble *grdj) {

  const gadouble radius = 6371229.0 ;

  gadouble stdlat, stdlon, xref, yref, xiref, yjref, delx , dely;
  gadouble plt,pln;
  double pi180,c1,c2,c3,c4,c5,c6,arg2a,bb,plt1,alpha, pln1,plt90,argu1,argu2;
  double hsign,glor,rstdlon,glolim,facpla,x,y;

  stdlat = *(vals+0);
  stdlon = *(vals+1);
  xref = *(vals+2);
  yref = *(vals+3);
  xiref = *(vals+4);
  yjref = *(vals+5);
  delx = *(vals+6);
  dely = *(vals+7);

  c1=1.0 ;
  pi180 = asin(c1)/90.0;

  /* set flag for n/s hemisphere and convert longitude to <0 ; 360> gainterval */
  if (stdlat >= 0.0) {
    hsign= 1.0 ;
  } else {
    hsign=-1.0 ;
  }

  /* set flag for n/s hemisphere and convert longitude to <0 ; 360> interval */
  glor=lni ;
  if (glor <= 0.0) glor=360.0+glor ;
  rstdlon=stdlon;
  if (rstdlon < 0.0) rstdlon=360.0+stdlon;

  /* test for a n/s pole case */
  if (stdlat == 90.0) {
    plt=lti ;
    pln=fmod(glor+270.0,360.0) ;
    goto l2000;
  }

  if (stdlat == -90.0) {
    plt=-lti ;
    pln=fmod(glor+270.0,360.0) ;
    goto l2000;
  }

  /* test for longitude on 'greenwich or date line' */
  if (glor == rstdlon) {
    if (lti > stdlat) {
      plt=90.0-lti+stdlat;
      pln=90.0;
    } else {
      plt=90.0-stdlat+lti;
      pln=270.0;;
    }
    goto l2000;
  }

  if (fmod(glor+180.0,360.0) == rstdlon) {
    plt=stdlat-90.0+lti;
    if (plt < -90.0) {
      plt=-180.0-plt;
      pln=270.0;
    } else {
      pln= 90.0;
    }
    goto l2000 ;
  }

  /* determine longitude distance relative to rstdlon so it belongs to
     the absolute interval 0 - 180 */
  argu1 = glor-rstdlon;
  if (argu1 > 180.0) argu1 = argu1-360.0;
  if (argu1 < -180.0) argu1 = argu1+360.0;

  /* 1. get the help circle bb and angle alpha (legalize arguments) */

  c2=lti*pi180 ;
  c3=argu1*pi180 ;
  arg2a = cos(c2)*cos(c3) ;
  if ( -c1 > arg2a ) arg2a = -c1 ; /* arg2a = max1(arg2a,-c1)  */
  if (  c1 < arg2a ) arg2a = c1 ; /* min1(arg2a, c1)         */
  bb = acos(arg2a) ;

  c4=hsign*lti*pi180 ;
  arg2a = sin(c4)/sin(bb) ;
  if ( -c1 > arg2a ) arg2a = -c1 ; /* arg2a = dmax1(arg2a,-c1) */
  if (  c1 < arg2a ) arg2a = c1  ; /* arg2a = dmin1(arg2a, c1) */
  alpha = asin(arg2a) ;

  /* 2. get plt and pln (still legalizing arguments) */
  c5=stdlat*pi180 ;
  c6=hsign*stdlat*pi180 ;
  arg2a = cos(c5)*cos(bb) + sin(c6)*sin(c4) ;
  if ( -c1 > arg2a ) arg2a = -c1 ; /* arg2a = dmax1(arg2a,-c1) */
  if (  c1 < arg2a ) arg2a = c1  ; /* arg2a = dmin1(arg2a, c1) */
  plt1   = asin(arg2a) ;

  arg2a = sin(bb)*cos(alpha)/cos(plt1) ;

  if ( -c1 > arg2a ) arg2a = -c1 ; /* arg2a = dmax1(arg2a,-c1) */
  if (  c1 < arg2a ) arg2a =  c1 ; /* arg2a = dmin1(arg2a, c1) */
  pln1   = asin(arg2a) ;


  /* test for passage of the 90 degree longitude (duallity in pln)
     get plt for which pln=90 when lti is the latitude */
  arg2a = sin(c4)/sin(c6) ;
  if ( -c1 > arg2a ) arg2a = -c1 ; /* arg2a = dmax1(arg2a,-c1) */
  if (  c1 < arg2a ) arg2a =  c1 ; /* arg2a = dmin1(arg2a, c1) */
  plt90 = asin(arg2a) ;

  /* get help arc bb and angle alpha */
  arg2a = cos(c5)*sin(plt90) ;
  if ( -c1 > arg2a ) arg2a = -c1 ; /* arg2a = dmax1(arg2a,-c1) */
  if (  c1 < arg2a ) arg2a =  c1 ; /* arg2a = dmin1(arg2a, c1) */
  bb    = acos(arg2a) ;

  arg2a = sin(c4)/sin(bb) ;
  if ( -c1 > arg2a ) arg2a = -c1 ; /* arg2a = dmax1(arg2a,-c1) */
  if (  c1 < arg2a ) arg2a =  c1 ; /* arg2a = dmin1(arg2a, c1) */
  alpha = asin(arg2a) ;

  /* get glolim - it is nesc. to test for the existence of solution */
  argu2  = cos(c2)*cos(bb) / (1.-sin(c4)*sin(bb)*sin(alpha)) ;
  if ( fabs(argu2) > c1 ) {
    glolim = 999.0;
  } else {
    glolim = acos(argu2)/pi180;
  }

  /* modify (if nesc.) the pln solution */
  if ( ( fabs(argu1) > glolim && lti <= stdlat ) || ( lti > stdlat ) ) {
    pln1 = pi180*180.0 - pln1;
  }

  /* the solution is symmetric so the direction must be if'ed */
  if (argu1 < 0.0) {
    pln1 = -pln1;
  }

  /* convert the radians to degrees */
  plt = plt1/pi180 ;
  pln = pln1/pi180 ;

  /* to obtain a rotated value (ie so x-axis in pol.ste. points east) 
     add 270 to longitude */
  pln=fmod(pln+270.0,360.0) ;

 l2000:

/*
c     this program convert polar stereographic coordinates to x,y ditto
c     longitude:   0 - 360  ; positive to the east
c     latitude : -90 -  90  ; positive for northern hemisphere
c     it is assumed that the x-axis point towards the east and
c     corresponds to longitude = 0
c
c     tsp 20/06-89
c
c     constants and functions
*/
  facpla = radius*2.0/(1.0+sin(plt*pi180))*cos(plt*pi180);
  x = facpla*cos(pln*pi180) ;
  y = facpla*sin(pln*pi180)  ;

  *grdi=(x-xref)/delx + xiref;
  *grdj=(y-yref)/dely + yjref;

  return;

}


/* Projection definition for rotated lat/lon
 *
 * The transformation is done as described in the 
 * COSMO documentation, Part 1, chapter 3.3.
 * http://www.cosmo-model.org/public/documentation.htm
 */

void ll2rotll( gadouble *vals, gadouble grdlat, gadouble grdlon,
		        gadouble *grdi, gadouble *grdj,  gadouble *wrot ) {

  const gadouble pi = M_PI;
  gadouble lon_pole;      /* longitude of the pole in radiants */
  gadouble lat_pole;      /* latitude of the pole in radiants */
  gadouble dlon;          /* longitude increment in radiants */
  gadouble dlat;          /* latitude increment in radiants */
  gadouble lon_ll_corner; /* longitude of the lower left corner in radiants */
  gadouble lat_ll_corner; /* latitude of the lower left corner in radiants */
  gadouble lon_rotated;   /* rotated longitude in radiants */
  gadouble lat_rotated;   /* rotated latitude in radiants */
  gadouble lon_RW;        /* real world longitude in radiants */
  gadouble lat_RW;        /* real world latitude in radiants */

  /* grab projection parameters from the pdef line */
  lon_pole      = *(vals+0)/180.0*pi;
  lat_pole      = *(vals+1)/180.0*pi;
  dlon          = *(vals+2)/180.0*pi;
  dlat          = *(vals+3)/180.0*pi;
  lon_ll_corner = *(vals+4)/180.0*pi;
  lat_ll_corner = *(vals+5)/180.0*pi;

  lat_RW = grdlat/180*pi;
  lon_RW = grdlon/180*pi;

  /* calculate rotated longitude and latitude */
  lat_rotated = asin(
                   sin( lat_RW )*sin( lat_pole )
                 + cos( lat_RW )*cos( lat_pole )
		  *cos( lon_RW - lon_pole )
               );
  lon_rotated = atan(
                   cos( lat_RW )*sin( lon_RW - lon_pole )
		/( cos( lat_RW )*sin( lat_pole )
		  *cos( lon_RW - lon_pole )
                 - sin( lat_RW )*cos( lat_pole ) )
               );

  /* calculate grid point number */
  *grdj = ( lat_rotated - lat_ll_corner )/dlat + 1;
  *grdi = ( lon_rotated - lon_ll_corner )/dlon + 1;

  /* calculate wind rotation angle */
  *wrot = -atan(
                cos( lat_pole )*sin( lon_pole - lon_RW )
                /(   cos( lat_RW )*sin( lat_pole )
                   - sin( lat_RW )*cos( lat_pole )*cos( lon_pole - lon_RW )
                )
              );
}

