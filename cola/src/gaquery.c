/* Copyright (C) 1988-2018 by George Mason University. See file COPYRIGHT for more information. */
/* Taken out of gauser.c and written anew in 2026; see COPYING. */

/* Authored by B. Doty */

/* The query command.  Each question has a line in the table at the end of this
   file and a function that answers it.  A question that is new also needs a
   line in gahelp.c. */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif /* HAVE_CONFIG_H */

#if USENETCDF == 1
#include "netcdf.h"
#endif
#if USEHDF == 1
#include "mfhdf.h"
#endif
#if USEHDF5 == 1
#include "hdf5.h"
#endif
#if USESHP==1
#include "shapefil.h"
#endif

#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include "grads.h"
#include "gapict.h"
#include "gahelp.h"
#include "gaomp.h"
#include "gatime.h"
#include "gx.h"

extern struct gamfcmn mfcmn;
static struct gxdsubs *dsubs=NULL; /* function pointers for display  */

/* A question */

struct question {
  const char *name;
  gaint (*answer) (const struct question *, struct gaargs *, struct gacmn *);
  const char *what;                /* for the list of them; those without are for other programs */
};

/* The name of a question, in the capital letters of the messages */

static const char *capitals (const char *name) {
static char big[40];
size_t i;
  for (i=0; name[i] && i<sizeof(big)-1; i++) big[i] = toupper((unsigned char)name[i]);
  big[i] = '\0';
  return (big);
}

/* The beginning of the argument, for the messages */

static void saywrong (const char *said, const struct gaargs *a) {
size_t len=strcspn(a->at,ARGEND);
  gaprntf (0,"Invalid %s argument: %.*s \n",said,(gaint)(len>19 ? 19 : len),a->at);
}

/* The file that is asked about: the one with this number, or if none is given
   the default file.  Returns NULL, after a message, if there is none. */

static struct gafile *whichfile (const struct question *q, struct gaargs *a, struct gacmn *pcm, gaint *number) {
struct gafile *pfi=pcm->pfi1;
char said[60];
gaint i;
  if (pfi==NULL) {
    gaprnt (0,"No Files Open\n");
    return (NULL);
  }
  if (!argnext(a)) {
    *number = pcm->dfnum;
    return (pcm->pfid);
  }
  snprintf (said,sizeof(said),"QUERY %s",capitals(q->name));
  if (!argisint(a,number)) {
    saywrong (said,a);
    return (NULL);
  }
  for (i=1; pfi!=NULL && i<*number; i++) pfi = pfi->pforw;
  if (pfi==NULL || *number<1) {
    gaprntf (0,"%s Error: file %i not open\n",said,*number);
    return (NULL);
  }
  return (pfi);
}

/* A time without its minutes if there are none */

static void timetext (struct dt *dtim, char *ch) {
  gat2ch (dtim,dtim->mn==0 && !dtim->ns ? 4 : 5,ch,GA_TIME_LEN);
}


/* ---- the program ---- */

static gaint qmem (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
  glook();
  return (0);
}

static gaint qconfig (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
  gacfg (2);
  return (0);
}

static gaint qgxconfig (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
  gxcfg (pcm->gxdopt,pcm->gxpopt);
  return (0);
}

static gaint qperformance (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
  if (argnext(a)) {
    gaprnt (0,"QUERY PERFORMANCE error: no arguments expected\n");
    return (1);
  }
  ga_perf_query();
  return (0);
}

static gaint qthreads (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
  if (ga_omp_enabled()) gaprntf (2,"Calculation threads = %i (OpenMP enabled)\n",ga_omp_get_threads());
  else gaprnt (2,"Calculation threads = 1 (OpenMP disabled at build time)\n");
  return (0);
}

static gaint qundo (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
gaint most,now,words;
  gxhundoq (&most,&now,&words);
  if (most<1) gaprntf (2,"Undo is off, %i meta buffer words used by the current plot\n",words);
  else {
    gaprntf (2,"Undo is on: %i step%s can be undone (up to %i kept), %i meta buffer words used by the current plot\n",
             now,now==1 ? "" : "s",most,words);
  }
  return (0);
}

static gaint qcommands (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
  return (gapicquery(nxtwrd(a->at),pcm));
}

static gaint qudpt (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
  gaprntupb();
  return (0);
}

static gaint qudft (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
  gaprnt (2,"Warning: User Defined Functions have been replaced by User Defined Plug-ins.\n");
  gaprnt (2,"         Please read documentation at http://cola.gmu.edu/grads/gadoc/udp.html\n");
  return (0);
}

static gaint qcalendar (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
  if (mfcmn.cal365==-999) gaprnt (2,"calendar mode not yet set\n");
  else if (mfcmn.cal365==1) gaprnt (2,"365-day calendar in effect\n");
  else gaprnt (2,"standard calendar in effect\n");
  return (0);
}


/* ---- the display ---- */

static gaint qbcol (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
  gaprntf (2,"Background color is %d\n",gxdbkq());
  return (0);
}

static gaint qlcol (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
  gaprntf (2,"Current line color is %d\n",gxqclr());
  gaprntf (2,"pcm->lincol is %d\n",pcm->lincol);
  return (0);
}

static gaint qdbuff (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
  gaprntf (2,"double buffering is %s\n",pcm->dbflg ? "on" : "off");
  return (0);
}

static gaint qfont (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
struct gxdbquery dbq;
gaint font;
  if (!argnext(a)) font = gxqdf();
  else if (!argisint(a,&font) || font<0 || font>99) {
    gaprnt (0,"Invalid QUERY FONT argument -- it should be a number from 0 to 99.\n");
    return (1);
  }
  gaprntf (2,"Font %d: ",font);
  gxdbqfont (font,&dbq);
  if (font==3) gaprnt (2,"hershey symbol \n");
  else if (font<=5) {
    gaprntf (2,"%s %s ",gxdbqhersh() ? "generic" : "hershey",dbq.fname);
    if (dbq.fbold) gaprnt (2,"bold ");
    if (dbq.fitalic) gaprnt (2,"italic ");
    gaprnt (2,"\n");
  }
  else if (font<10) gaprnt (2,"user-defined \n");
  else gaprntf (2,"%s \n",dbq.fname);
  return (0);
}

static gaint qxinfo (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
struct xinfo win;
  if (pcm->batflg) gaprnt (2,"Batch Mode\n");
  else if (!dsubs->win_data(&win)) gaprnt (2,"Error\n");
  else {
    gaprntf (2,"Window ID = %d\n",win.winid);
    gaprntf (2,"Window X = %d\n",win.winx);
    gaprntf (2,"Window Y = %d\n",win.winy);
    gaprntf (2,"Window Width = %d\n",win.winw);
    gaprntf (2,"Window Height = %d\n",win.winh);
    gaprntf (2,"Window Border = %d\n",win.winb);
  }
  return (0);
}

/* The next click, and what was clicked at */

static gaint qpos (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
gadouble x=-999.9,y=-999.9,rinfo[10];  /* what a display without a mouse, or in batch mode, leaves alone */
gaint wait,button=-1,type=-1,info[10],i;
  wait = !(argnext(a) && argis(a,"nowait"));
  memset (info,0,sizeof(info));
  memset (rinfo,0,sizeof(rinfo));
  dsubs->gxdbtn (wait,&x,&y,&button,&type,info,rinfo);
  if (wait && gaqsig()) return (1);    /* Ctrl-C instead of a click */
  if (type>3) return (0);
  gaprntf (2,"Position = %g %g %i %i",x,y,button,type);
  if (type==1) gaprntf (2," %i %i",info[0],info[1]);
  if (type==2) gaprntf (2," %i %g %g",info[0],rinfo[0],rinfo[1]);
  if (type==3) for (i=0; i<8; i++) gaprntf (2," %i",info[i]);
  gaprnt (2,"\n");
  return (0);
}

static gaint qdialog (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
struct gdlg dlg;
char *answer;
gaint ok;
  dlg.x = dlg.y = dlg.w = dlg.h = -1;
  ok = argnext(a);
  if (ok && argisdbl(a,&(dlg.x))) {    /* where it is, too */
    ok = argdbl(a,&(dlg.y)) && argdbl(a,&(dlg.w)) && argdbl(a,&(dlg.h)) && argnext(a);
  }
  if (!ok) {
    gaprnt (0,"QUERY error: Syntax is QUERY DIALOG x y w h string\n");
    return (1);
  }
  dlg.pc = pcm->dlgpc;
  dlg.fc = pcm->dlgfc;
  dlg.bc = pcm->dlgbc;
  dlg.oc = pcm->dlgoc;
  dlg.th = pcm->dlgth;
  dlg.nu = pcm->dlgnu;
  dlg.ch = argtext(a,"\n",0);
  if (dlg.ch==NULL) return (1);
  dlg.len = strlen(dlg.ch);
  answer = dsubs->gxdlg(&dlg);
  gree (dlg.ch,"argtext");
  if (answer!=NULL) {
    gaprnt (2,answer);
    gree (answer,"f211");
  }
  return (0);
}

static gaint qstring (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
gadouble width=0.2;
  if (!argnext(a)) {
    gaprnt (0,"Query String Error: Missing String\n");
    return (0);
  }
  gxchln (argsaid(a),strcspn(a->at,"\n"),pcm->strhsz,&width);
  gaprntf (2,"String Width = %g\n",width);
  return (0);
}


/* ---- the last plot ---- */

static const char *dimnames[7] = {"None","Lon","Lat","Lev","Time","Ens","Val"};     /* by dimension+1 */
static const char *gridnames[6] = {"Xdim","Ydim","Zdim","Tdim","Edim","Val"};

static gaint qgxinfo (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
static const char *last[29] = {"Clear","Contour","Shaded","Vector","Grid","Fgrid","Line","Scatter","Bar","Stream",
  "Value","Model","Wxsym","Line","StnMark","Barb","GrFill","LineFill","","","Fwrite","Findstn","Stat","GeoTIFF",
  "KML","Shapefile","ImageMap","Shaded2","Shaded2b"};
  gaprntf (2,"Last Graphic = %s\n",last[pcm->lastgx]);
  gaprntf (2,"Page Size = %g by %g\n",pcm->xsiz,pcm->ysiz);
  gaprntf (2,"X Limits = %g to %g\n",pcm->xsiz1,pcm->xsiz2);
  gaprntf (2,"Y Limits = %g to %g\n",pcm->ysiz1,pcm->ysiz2);
  gaprntf (2,"Xaxis = %s  Yaxis = %s\n",dimnames[pcm->xdim+1],dimnames[pcm->ydim+1]);
  gaprntf (2,"Mproj = %d\n",pcm->mproj);
  return (0);
}

static gaint qshades (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
gaint i,n=pcm->shdcnt;
  if (n<1) {
    gaprnt (2,"None\n");
    return (0);
  }
  gaprntf (2,"Number of levels = %i\n",n);
  for (i=0; i<n; i++) {
    if (i==0) gaprntf (2,"%i <= %g\n",pcm->shdcls[i],pcm->shdlvs[1]);
    else if (i==n-1) gaprntf (2,"%i %g >\n",pcm->shdcls[i],pcm->shdlvs[i]);
    else gaprntf (2,"%i %g %g\n",pcm->shdcls[i],pcm->shdlvs[i],pcm->shdlvs[i+1]);
  }
  return (0);
}

static gaint qcontours (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
gaint i;
  if (pcm->cntrcnt<1) {
    gaprnt (2,"None\n");
    return (0);
  }
  gaprntf (2,"Number of levels = %i\n",pcm->cntrcnt);
  for (i=0; i<pcm->cntrcnt; i++) gaprntf (2,"%i %g\n",pcm->cntrcols[i],pcm->cntrlevs[i]);
  return (0);
}

/* A position in the last plot can be told in inches on the page (xy), in the
   coordinates of what is plotted (w), and in those of its grid (gr).  Between
   them a time is a number, the grid coordinate. */

static void sayworld (struct gacmn *pcm, gadouble x, gadouble y) {
struct dt dtim;
char time[GA_TIME_LEN];
  gaprntf (2,"%s = ",dimnames[pcm->xdim+1]);
  if (pcm->xdim==3) {
    gr2t (pcm->xgrval,x,&dtim);
    gat2ch (&dtim,5,time,GA_TIME_LEN);
    gaprnt (2,time);
  }
  else gaprntf (2,"%g",x);
  gaprntf (2,"  %s = ",dimnames[pcm->ydim+1]);
  if (pcm->ydim==3 && pcm->xdim!=3) {
    gr2t (pcm->ygrval,y,&dtim);
    gat2ch (&dtim,5,time,GA_TIME_LEN);
    gaprntf (2,"%s\n",time);
  }
  else gaprntf (2,"%g\n",y);
}

#define NOWHERE -999.9             /* what gxxy2w returns outside of a map */

static void saygrid (struct gacmn *pcm, gadouble x, gadouble y) {
  if (pcm->xab2gr && pcm->xdim!=3 && x!=NOWHERE) x = pcm->xab2gr(pcm->xabval,x);
  if (pcm->yab2gr && pcm->ydim!=3 && y!=NOWHERE) y = pcm->yab2gr(pcm->yabval,y);
  gaprntf (2,"%s = %g  %s = %g\n",gridnames[pcm->xdim],x,gridnames[pcm->ydim],y);
}

static void saypage (gadouble x, gadouble y) {
  gxconv (x,y,&x,&y,2);
  gaprntf (2,"X = %g  Y = %g\n",x,y);
}

static gaint noplot (const struct gacmn *pcm) {
  if (pcm->xdim>=0 && pcm->ydim>=0) return (0);
  gaprnt (2,"No scaling environment\n");
  return (1);
}

static gaint qxy2 (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
gadouble x,y;
  if (!argdbl(a,&x) || !argdbl(a,&y)) {
    gaprntf (0,"Query Error: Syntax is QUERY %s x y\n",capitals(q->name));
    return (1);
  }
  if (noplot(pcm)) return (0);
  gxxy2w (x,y,&x,&y);
  if (!strcmp(q->name,"xy2w")) sayworld (pcm,x,y);
  else saygrid (pcm,x,y);
  return (0);
}

/* An argument in the coordinates of an axis */

static gaint onaxis (struct gaargs *a, struct gacmn *pcm, gaint dim, gadouble *grval, gadouble *v) {
struct dt dtim;
  if (dim!=3) return (argdbl(a,v));
  if (!argnext(a) || adtprs(a->at,&(pcm->tmin),&dtim)==NULL) return (0);
  *v = t2gr(grval,&dtim);
  return (1);
}

static gaint qw2 (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
gadouble x,y;
  if (noplot(pcm)) return (0);
  if (!onaxis(a,pcm,pcm->xdim,pcm->xgrval,&x) || !onaxis(a,pcm,pcm->ydim,pcm->ygrval,&y)) {
    gaprntf (0,"Query Error: Syntax is QUERY %s %s %s\n",capitals(q->name),dimnames[pcm->xdim+1],dimnames[pcm->ydim+1]);
    return (1);
  }
  if (!strcmp(q->name,"w2gr")) saygrid (pcm,x,y);
  else saypage (x,y);
  return (0);
}

static gaint qgr2 (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
gadouble x,y;
  if (noplot(pcm)) return (0);
  if (!argdbl(a,&x) || !argdbl(a,&y)) {
    gaprntf (0,"Query Error: Syntax is QUERY %s %s %s\n",capitals(q->name),gridnames[pcm->xdim],gridnames[pcm->ydim]);
    return (1);
  }
  if (pcm->xgr2ab && pcm->xdim!=3) x = pcm->xgr2ab(pcm->xgrval,x);
  if (pcm->ygr2ab && pcm->ydim!=3) y = pcm->ygr2ab(pcm->ygrval,y);
  if (!strcmp(q->name,"gr2w")) sayworld (pcm,x,y);
  else saypage (x,y);
  return (0);
}

static gaint qll2xy (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
gadouble x,y;
  if (!argdbl(a,&x) || !argdbl(a,&y)) {
    gaprnt (0,"QUERY error: Syntax is QUERY LL2XY lon lat\n");
    return (1);
  }
  gxconv (x,y,&x,&y,2);
  gaprntf (2,"%g %g\n",x,y);
  return (0);
}

static gaint qpp2xy (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
gadouble x,y;
  if (!argdbl(a,&x) || !argdbl(a,&y)) {
    gaprnt (0,"Query Error: Syntax is QUERY PP2XY ppx ppy\n");
    return (1);
  }
  gxppvp (x,y,&x,&y);
  gaprntf (2,"X = %g  Y = %g\n",x,y);
  return (0);
}


/* ---- settings ---- */

/* What set gxout made the kinds of output.  Except for the general one and for
   those that are not there, set gxout takes these names. */

static gaint qgxout (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
static const char *any[3] = {"Display","Stat","Print"};
static const char *line[5] = {"0","Line","Bar","Errbar","Linefill"};
static const char *line2[3] = {"0","Vector","Barb"};
static const char *grid[18] = {"0","Contour","Shade1","Grid","4","5","Fgrid","Fwrite","8","9","Grfill","Pgrid",
  "GeoTIFF","KML","ImageMap","Shapefile","Shaded","Shade2b"};
static const char *grid2[10] = {"0","1","2","Grid","Vector","Scatter","6","7","Stream","Barb"};
static const char *stn[10] = {"0","Value","Barb","Findstn","Model","Wxsym","Vector","Stnmark","Stnwrite","Shapefile"};
  gaprntf (2,"General = %s\n",any[pcm->gout0>=0 && pcm->gout0<3 ? pcm->gout0 : 0]);
  gaprntf (2,"1D Graphic, 1 expr = %s\n",line[pcm->gout1]);
  gaprntf (2,"1D Graphic, 2 expr = %s\n",line2[pcm->gout1a]);
  gaprntf (2,"2D Graphic, 1 expr = %s\n",grid[pcm->gout2a]);
  gaprntf (2,"2D Graphic, 2 expr = %s\n",grid2[pcm->gout2b]);
  gaprntf (2,"Station data = %s\n",stn[pcm->goutstn]);
  return (0);
}

static gaint qundef (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
  gaprntf (2,"Output undef value is set to %12f\n",pcm->undef);
  return (0);
}

static gaint qcachesf (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
  gaprntf (2,"Global cache scale factor is %ld\n",pcm->cachesf);
  return (0);
}

static gaint qfgvals (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
gaint i;
  gaprntf (2,"Number of fgvals = %d\n",pcm->fgcnt);
  for (i=0; i<pcm->fgcnt; i++) gaprntf (2,"%d %d\n",pcm->fgcols[i],pcm->fgvals[i]);
  return (0);
}

static gaint qfwrite (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
  gaprntf (2,"FWrite file is %s\n",pcm->ffile ? "open" : "closed");
  gaprntf (2,"FWrite file name is: %s\n",pcm->fwname ? pcm->fwname : "grads.fwrite");
  gaprntf (2,"FWrite byte order is %s ",pcm->fwenflg==0 ? "little_endian" : "big_endian");
  gaprntf (2,"; machine byte order is %s\n",BYTEORDER==0 ? "little_endian" : "big_endian");
  gaprntf (2,"Fwrite output undef value is set to %12f\n",pcm->undef);
  return (0);
}

/* An attribute that was given: whose it is, its type, its name, and its text or numbers */

static void sayattr (const struct gaattr *attr, const char *lead) {
gaint i;
  gaprntf (2,"%s%s %s %s ",lead,attr->varname,attr->type,attr->name);
  if (attr->nctype<=2) {
    gaprntf (2,"%s\n",(char *)attr->value);
    return;
  }
  for (i=0; i<attr->len; i++) {
    if (i>0) gaprnt (2,",");
    if (attr->nctype==3) gaprntf (2,"%i",(gaint)((short *)attr->value)[i]);
    else if (attr->nctype==4) gaprntf (2,"%li",((long *)attr->value)[i]);
    else if (attr->nctype==5) gaprntf (2,"%f",((gafloat *)attr->value)[i]);
    else gaprntf (2,"%g",((gadouble *)attr->value)[i]);
  }
  gaprnt (2,"\n");
}

static void saychunk (gaint size, const char *otherwise, const char *end) {
  if (size) gaprntf (2,"%d%s",size,end);
  else gaprntf (2,"%s%s",otherwise,end);
}

static gaint qsdfwrite (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
static const char *dims[] = {"the same number of dimensions as the defined variable",
  "3 dimensions: lon, lat, and lev","3 dimensions: lon, lat, and time","4 dimensions: lon, lat, lev, and time",
  "4 dimensions: lon, lat, time, and ens","5 dimensions: lon, lat, lev, time, and ens"};
static const char *records[] = {"not have a record dimension","have 1 record dimension: time",
  "have 1 record dimension: ens","have 2 record dimensions: time and ens"};
const struct gaattr *attr;
  gaprntf (2,"SDFwrite file name is: %s\n",pcm->sdfwname ? pcm->sdfwname : "grads.sdfwrite.nc");
  gaprnt (2,"SDFwrite format is ");
  if (pcm->sdfzip==1) gaprnt (2,"compressed ");
  if (pcm->sdfwtype==1) gaprnt (2,"NetCDF ");
  if (pcm->sdfwtype==2) gaprnt (2,"NetCDF-4 ");
  if (pcm->sdfprec==8) gaprnt (2,"double precision ");
  if (pcm->sdfprec==4) gaprnt (2,"floating point precision ");
  gaprnt (2,"\n");
  if (pcm->sdfchunk || pcm->sdfzip) {
    gaprnt (2,"SDFWrite output chunk dimensions: ");
    saychunk (pcm->xchunk,"Xsize"," ");
    saychunk (pcm->ychunk,"Ysize"," ");
    saychunk (pcm->zchunk,"1"," ");
    saychunk (pcm->tchunk,"1"," ");
    saychunk (pcm->echunk,"1","\n");
  }
  gaprntf (2,"SDFwrite output undef value is set to %12f\n",pcm->undef);
  gaprntf (2,"SDFwrite file will have %s\n",dims[pcm->sdfwpad]);
  gaprntf (2,"SDFwrite file will %s\n",records[pcm->sdfrecdim]);
  if (pcm->attr) gaprnt (2,"SDFwrite attribute metadata:\n");
  for (attr=pcm->attr; attr; attr=attr->next) sayattr (attr,"  ");
  return (0);
}


/* ---- shapefiles ---- */

#if USESHP==1

static gaint qshpopts (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
struct dbfld *fld;
gadouble number;
gaint whole;
  gaprntf (2,"Settings for drawing shapefiles:\n polygon fill color: %i \n",pcm->fillpoly);
  gaprntf (2," mark type: %i \n",pcm->marktype);
  gaprntf (2," mark size: %g \n",pcm->marksize);
  gaprnt (2,"Settings for writing shapefiles:\n");
  gaprntf (2," output filename root: %s\n",pcm->shpfname ? pcm->shpfname : "grads");
  if (pcm->shptype==1) gaprnt (2," output type: point\n");
  if (pcm->shptype==2) gaprnt (2," output type: line\n");
  if (pcm->shptype==3) gaprnt (2," output type: polygon\n");
  gaprntf (2," format string: %%%d.%df\n",pcm->dblen,pcm->dbprec);
  if (pcm->dbfld) gaprnt (2," attributes:\n");           /* those of set shpattr */
  for (fld=pcm->dbfld; fld; fld=fld->next) {
    gaprntf (2,"  %s: ",fld->name);
    if (fld->type==FTInteger) {
      intprs (fld->value,&whole);
      gaprntf (2,"%d \n",whole);
    }
    else if (fld->type==FTDouble) {
      getdbl (fld->value,&number);
      gaprntf (2,"%-*.*f\n",pcm->dblen,pcm->dbprec,number);
    }
    else gaprntf (2,"%s\n",(char *)fld->value);
  }
  return (0);
}

static gaint qshp (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
SHPHandle file;
SHPObject *shape;
gadouble least[4],most[4];
gaint i,n,type;
char *name;
  if (!argnext(a)) {
    gaprnt (0,"Query Error: Missing shapefile name \n");
    return (0);
  }
  name = argword(a);
  if (name==NULL) return (1);
  file = gaopshp(name);
  gree (name,"argtext");
  if (file==NULL) return (0);
  SHPGetInfo (file,&n,&type,least,most);
  gaprntf (2,"Shapefile Type=%s #Shapes=%d XBounds=%g:%g YBounds=%g:%g\n",
           SHPTypeName(type),n,least[0],most[0],least[1],most[1]);
  for (i=0; i<n; i++) {
    shape = SHPReadObject(file,i);
    if (shape==NULL) continue;
    gaprntf (2,"%d:  %s  parts=%d  vertices=%d  ",shape->nShapeId,SHPTypeName(shape->nSHPType),shape->nParts,shape->nVertices);
    gaprntf (2,"XBounds=%g:%g  ",shape->dfXMin,shape->dfXMax);
    gaprntf (2,"YBounds=%g:%g  ",shape->dfYMin,shape->dfYMax);
    gaprntf (2,"ZBounds=%g:%g  ",shape->dfZMin,shape->dfZMax);
    gaprntf (2,"MBounds=%g:%g \n",shape->dfMMin,shape->dfMMax);
    SHPDestroyObject (shape);
  }
  SHPClose (file);
  return (0);
}

/* The table of a shapefile, with a comma, or what follows the name, between
   the columns */

static gaint qdbf (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
DBFHandle file;
char *name,column[12],between[4]=",";
gaint i,j,rows,columns;
  if (!argnext(a)) {
    gaprnt (0,"Query Error: Missing shapefile name \n");
    return (0);
  }
  name = argword(a);
  if (name==NULL) return (1);
  if (argnext(a)) getwrd (between,argsaid(a),3);
  file = gaopdbf(name);
  gree (name,"argtext");
  if (file==NULL) return (0);
  columns = DBFGetFieldCount(file);
  rows = DBFGetRecordCount(file);
  gaprntf (2,"RECORD#%s",between);
  for (j=0; j<columns; j++) {
    DBFGetFieldInfo (file,j,column,NULL,NULL);
    gaprntf (2,"%s%s",j>0 ? between : "",column);
  }
  gaprnt (2,"\n");
  for (i=0; i<rows; i++) {
    gaprntf (2,"%d%s",i,between);
    for (j=0; j<columns; j++) {
      if (j>0) gaprnt (2,between);
      gaprnt (2,DBFIsAttributeNULL(file,i,j) ? "(NULL)" : DBFReadStringAttribute(file,i,j));
    }
    gaprnt (2,"\n");
  }
  DBFClose (file);
  return (0);
}

#else

static gaint noshapes (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
  gaprnt (0,"This build does not support shapefiles\n");
  return (0);
}
#define qshpopts noshapes
#define qshp noshapes
#define qdbf noshapes

#endif


/* ---- dimensions ---- */

static gaint qdims (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
static const char *axes="XYZ";
struct gafile *pfi=pcm->pfid;
gadouble lo,hi,v1,v2;
char from[GA_TIME_LEN],to[GA_TIME_LEN];
gaint i;
  if (pcm->pfi1==NULL) {
    gaprnt (0,"No files open\n");
    return (1);
  }
  gaprntf (2,"Default file number is: %i \n",pcm->dfnum);
  for (i=0; i<3; i++) {
    v1 = lo = pcm->dmin[i];
    v2 = hi = pcm->dmax[i];
    if (pfi->type!=2) {
      v1 = pfi->ab2gr[i](pfi->abvals[i],lo);
      v2 = pfi->ab2gr[i](pfi->abvals[i],hi);
    }
    if (lo==hi) gaprntf (2,"%c is fixed     %s = %g  %c = %g\n",axes[i],dimnames[i+1],lo,axes[i],v1);
    else gaprntf (2,"%c is varying   %s = %g to %g   %c = %g to %g\n",axes[i],dimnames[i+1],lo,hi,axes[i],v1,v2);
  }
  v1 = t2gr(pfi->abvals[3],&(pcm->tmin));
  v2 = t2gr(pfi->abvals[3],&(pcm->tmax));
  timetext (&(pcm->tmin),from);
  timetext (&(pcm->tmax),to);
  if (v1==v2) gaprntf (2,"T is fixed     Time = %s  T = %.10g\n",from,v1);
  else gaprntf (2,"T is varying   Time = %s to %s  T = %.10g to %.10g\n",from,to,v1,v2);
  v1 = pcm->dmin[4];
  v2 = pcm->dmax[4];
  if (v1==v2) gaprntf (2,"E is fixed     Ens = %s  E = %g\n",e2ens(pfi,v1),v1);
  else gaprntf (2,"E is varying   Ens = %s to %s  E = %g to %g\n",e2ens(pfi,v1),e2ens(pfi,v2),v1,v2);
  return (0);
}

static gaint qtime (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
static const char *days[8] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat","???"};
char from[GA_TIME_LEN],to[GA_TIME_LEN];
  if (pcm->pfi1==NULL) {
    gaprnt (0,"No Files Open\n");
    return (1);
  }
  timetext (&(pcm->tmin),from);
  timetext (&(pcm->tmax),to);
  gaprntf (2,"Time = %s to %s",from,to);
  gaprntf (2,"  %s to %s\n",days[dayweek(&(pcm->tmin))],days[dayweek(&(pcm->tmax))]);
  return (0);
}


/* ---- files ---- */

static gaint qcache (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
struct gafile *pfi;
gaint number;
  pfi = whichfile(q,a,pcm,&number);
  if (pfi==NULL) return (1);
  gaprntf (2,"File %i cache size in bytes: %ld \n",number,pfi->cachesize);
  return (0);
}

static gaint qens (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
struct gafile *pfi;
struct gaens *ens;
char time[GA_TIME_LEN];
gaint number,i;
  pfi = whichfile(q,a,pcm,&number);
  if (pfi==NULL) return (1);
  for (i=0; i<pfi->dnum[4]; i++) {
    ens = pfi->ens1+i;
    gat2ch (&(ens->tinit),ens->tinit.ns ? 5 : 4,time,GA_TIME_LEN);
    gaprntf (2,"Ensemble %d named %s has %d timesteps and begins at %s (t=%d) ",i+1,ens->name,ens->length,time,ens->gt);
    if (ens->grbcode[0]>-900) gaprntf (2,"grbcode=%d",ens->grbcode[0]);
    if (ens->grbcode[0]>-900 && ens->grbcode[1]>-900) gaprntf (2,",%d",ens->grbcode[1]);
    gaprnt (2,"\n");
  }
  return (0);
}

/* ens_name, ens_length, and ens_tinit, for the GrADS Data Server, which reads
   them as they are here */

static gaint qenslist (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
struct gafile *pfi;
gaint number,i;
  pfi = whichfile(q,a,pcm,&number);
  if (pfi==NULL) return (1);
  gaprntf (2,"ens String grads_%s ",q->name+4);
  for (i=0; i<pfi->dnum[4]; i++) {
    if (i>0) gaprnt (2,",");
    if (q->name[4]=='n') gaprnt (2,pfi->ens1[i].name);
    else gaprntf (2,"%d",q->name[4]=='l' ? pfi->ens1[i].length : pfi->ens1[i].gt);
  }
  gaprnt (2,"\n");
  return (0);
}

/* How a variable is read, to look for mistakes in a descriptor */

static gaint qvars (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
struct gafile *pfi;
struct gavar *pvar;
gaint number,i,j;
  pfi = whichfile(q,a,pcm,&number);
  if (pfi==NULL) return (1);
  for (j=0; j<pfi->vnum; j++) {
    pvar = pfi->pvar1+j;
    gaprntf (2,"%s\n",pvar->abbrv);
    gaprntf (2," description: %s\n",pvar->varnm);
    gaprntf (2," levels: %d \n",pvar->levels);
    gaprnt (2," units: ");
    for (i=0; i<16; i++) gaprntf (2,"%-4g ",pvar->units[i]);
    gaprntf (2,"\n vecpair=%d \n",pvar->vecpair);
    gaprntf (2," isu=%d \n",pvar->isu);
    gaprntf (2," offset=%lld \n",(long long)pvar->offset);
    gaprntf (2," recoff=%d \n",pvar->recoff);
    gaprntf (2," dfrm=%d \n",pvar->dfrm);
    gaprntf (2," var_t=%d \n",pvar->var_t);
    if (pfi->ncflg) {
      gaprntf (2," %d dimids: ",pvar->nvardims);
      for (i=0; i<pvar->nvardims; i++) gaprntf (2,"%-4d ",pvar->vardimids[i]);
      gaprnt (2,"\n");
      if (pfi->ncflg==1) gaprntf (2," ncvid=%d \n",pvar->ncvid);
      if (pfi->ncflg==2) gaprntf (2," sdvid=%d \n",pvar->sdvid);
      if (pfi->ncflg==3) gaprntf (2," h5vid=%lld \n",(long long)pvar->h5vid);
      gaprntf (2," scale=%f \n",pvar->scale);
      gaprntf (2," add=%f \n",pvar->add);
    }
    gaprnt (2,"\n");
  }
  return (0);
}

/* The variables of a file, a line for each: its name, how many levels it has,
   its units field, or the dimensions that the descriptor lists there, and what
   it is */

static void sayvars (const struct gafile *pfi, const char *lead, gaint filenames) {
static const char *dims="xyzte";                      /* -100 to -104 */
const struct gavar *pvar;
const gadouble *units;
gaint i,j;
  for (i=0; i<pfi->vnum; i++) {
    pvar = pfi->pvar1+i;
    gaprnt (2,lead);
    if (filenames && pvar->longnm[0]!='\0') gaprntf (2,"%s=>",pvar->longnm);
    gaprntf (2,"%s  %i  ",pvar->abbrv,pvar->levels);
    units = pvar->ngiven ? pvar->given : pvar->units;
    for (j=0; j<5; j++) {
      if (units[j]==-999) continue;
      if (pfi->ppflag==GA_CUBED_SPHERE && units[j]==GA_FACE_DIM) gaprnt(2,"f");
      else if (units[j]<=-100 && units[j]>=-104 && units[j]==floor(units[j])) gaprntf (2,"%c",dims[(gaint)(-100-units[j])]);
      else gaprntf (2,"%g",units[j]);
      if (units[j+1]!=-999) gaprnt (2,",");
    }
    gaprntf (2,"  %s\n",pvar->varnm);
  }
}

/* An axis of a file or of what is defined, as a descriptor has it.  There an
   increment can't be negative, so that such an axis is written as levels. */

static void sayaxis (struct gafile *pfi, gaint dim, const char *def, const char *more) {
gadouble (*conv) (gadouble *, gadouble)=pfi->gr2ab[dim];
gaint i,cnt;

  gaprntf (2,"%s %i",def,pfi->dnum[dim]);
  if (pfi->linear[dim] && *(pfi->grvals[dim])>0.0) {
    gaprntf (2," linear %g %g\n",conv(pfi->grvals[dim],1.0+pfi->dimoff[dim]),*(pfi->grvals[dim]));
    return;
  }
  gaprnt (2," levels");
  cnt = 3;
  for (i=1; i<=pfi->dnum[dim]; i++) {
    gaprntf (2," %g",conv(pfi->grvals[dim],(gadouble)(i+pfi->dimoff[dim])));
    cnt++;
    if (cnt>10 && i!=pfi->dnum[dim]) {
      gaprnt (2,more);
      cnt = 1;
    }
  }
  gaprnt (2,"\n");
}

/* The same for the times, from the one with this number on */

static void saytimes (struct gafile *pfi, const char *def, gadouble first) {
gadouble *months=pfi->grvals[3]+5,*minutes=pfi->grvals[3]+6;
struct dt dtim;
char time[GA_TIME_LEN];
  gr2t (pfi->grvals[3],first,&dtim);
  timetext (&dtim,time);
  gaprntf (2,"%s %i linear %s ",def,pfi->dnum[3],time);
  if (*months!=0) gaprntf (2,"%gmo\n",*months);
  else if (*minutes!=floor(*minutes)) {
    char sec[48];
    int n=snprintf(sec,sizeof(sec),"%.9f",*minutes*60);
    while (n>0 && sec[n-1]=='0') sec[--n]=0;
    if (n>0 && sec[n-1]=='.') sec[--n]=0;
    gaprntf(2,"%ssec\n",sec);
  }
  else gaprntf (2,"%gmn\n",*minutes);
}

static gaint qcsview (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
gaint number;
struct gafile *pfi=whichfile(q,a,pcm,&number);
  if (!pfi) return 1;
  if (pfi->ppflag!=GA_CUBED_SPHERE) {
    gaprntf(0,"QUERY CSVIEW error: file %d is not a cubed sphere.\n",number);
    return 1;
  }
  gaprntf(2,"File %d C%d cubed sphere view: %s (%d x %d)\n",number,pfi->ppisiz,
          pfi->ppvals[0] ? "map" : "faces",pfi->dnum[0],pfi->dnum[1]);
  return 0;
}

/* A descriptor for the file */

static gaint qctlinfo (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
struct gafile *pfi;
struct gaens *ens;
char time[GA_TIME_LEN];
gaint number,i;
  pfi = whichfile(q,a,pcm,&number);
  if (pfi==NULL) return (1);
  gaprntf (2,"dset %s\n",pfi->name);
  gaprntf (2,"title %s\n",pfi->title);
  gaprntf (2,"undef %g\n",pfi->undef);
  if (pfi->ncflg==1) gaprnt (2,"dtype netcdf\n");
  if (pfi->ncflg==2) gaprnt (2,"dtype hdfsds\n");
  if (pfi->ppflag==GA_CUBED_SPHERE) {
    if (!pfi->adios2flg) gaprnt(2,"dtype hdf5_grid\n");
    if (pfi->tmplat) gaprnt(2,"options template\n");
    gaprntf(2,"pdef %d %d cubed_sphere %s\n",pfi->ppisiz,pfi->ppisiz,pfi->ppvals[0] ? "map" : "faces");
  }
  if (pfi->adios2flg) gaprnt (2,"dtype bp5\n");
  if (pfi->type==2) {
    gaprnt (2,"dtype station\n");
    gaprntf (2,"  Tsize = %i\n",pfi->dnum[3]);
    return (0);
  }
  sayaxis (pfi,0,"xdef","\n");
  sayaxis (pfi,1,"ydef","\n");
  sayaxis (pfi,2,"zdef","\n");
  saytimes (pfi,"tdef",1.0);
  if (pfi->dnum[4]>1 && pfi->ens1) {
    gaprntf (2,"edef %i \n",pfi->dnum[4]);
    for (i=0; i<pfi->dnum[4]; i++) {
      ens = pfi->ens1+i;
      gat2ch (&(ens->tinit),ens->tinit.ns ? 5 : 4,time,GA_TIME_LEN);
      gaprntf (2,"%s %d %s\n",ens->name,ens->length,time);
    }
    gaprnt (2,"endedef\n");
  }
  gaprntf (2,"vars %i\n",pfi->vnum);
  sayvars (pfi,"",1);
  gaprnt (2,"endvars\n");
  return (0);
}

static void sayfile (const struct gafile *pfi, gaint number) {
  gaprntf (2,"File %i : %s\n",number,pfi->title);
  gaprntf (2,"  Descriptor: %s\n",pfi->dnam);
  gaprntf (2,"  Binary: %s\n",pfi->name);
}

static void saysizes (const struct gafile *pfi, const char *lead) {
  gaprntf (2,"%sXsize = %i  Ysize = %i  Zsize = %i  Tsize = %i  Esize = %i\n",
           lead,pfi->dnum[0],pfi->dnum[1],pfi->dnum[2],pfi->dnum[3],pfi->dnum[4]);
}

static gaint qfile (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
struct gafile *pfi;
gaint number;
  pfi = whichfile(q,a,pcm,&number);
  if (pfi==NULL) return (1);
  sayfile (pfi,number);
  if (pfi->type==2) {
    gaprntf (2,"  Type = %sStation Data\n",pfi->bufrflg ? "BUFR " : "");
    gaprntf (2,"  Tsize = %i\n",pfi->dnum[3]);
  } else {
    gaprnt (2,"  Type = Gridded\n");
    saysizes (pfi,"  ");
  }
  gaprntf (2,"  Number of Variables = %i\n",pfi->vnum);
  sayvars (pfi,"     ",0);
  return (0);
}

static gaint qfiles (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
struct gafile *pfi;
gaint number=1;
  if (pcm->pfi1==NULL) gaprnt (2,"No files open\n");
  for (pfi=pcm->pfi1; pfi!=NULL; pfi=pfi->pforw) sayfile (pfi,number++);
  return (0);
}


/* ---- what is defined ---- */

static gaint qdefval (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
  return (gaqdef(a->at,pcm,0));
}

static gaint qdefine (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
struct gadefn *pdf;
struct gafile *pfi;
  if (pcm->pdf1==NULL) {
    gaprnt (1,"No Defined Variables\n");
    return (0);
  }
  if (!argnext(a)) {                                  /* all, each with its first value */
    for (pdf=pcm->pdf1; pdf; pdf=pdf->pforw) gaprntf (2,"%s %g\n",pdf->abbrv,*(pdf->pfi->rbuf));
    return (0);
  }
  pdf = gadefnamed(pcm->pdf1,gakeepword(a->at));
  if (pdf==NULL) return (0);
  pfi = pdf->pfi;
  gaprntf (2,"Gridded Defined Variable: %s \n",pdf->abbrv);
  saysizes (pfi," ");
  sayaxis (pfi,0,"  XDEF","\n   ");
  sayaxis (pfi,1,"  YDEF","\n   ");
  sayaxis (pfi,2,"  ZDEF","\n   ");
  saytimes (pfi,"  TDEF",1.0+pfi->dimoff[3]);
  if (pfi->dnum[4]>1) {
    gaprntf (2,"  EDEF %i linear 1 1\n",pfi->dnum[4]);
    gaprnt (2,"    * Note: Defined grids always have an abstract E axis. \n");
    gaprnt (2,"    * All members span the same time axis and should be   \n");
    gaprnt (2,"    * referenced by their index value, not their names.   \n");
  }
  gaprntf (2," Calendar: %s \n",pfi->calendar==1 ? "365-Day" : "Gregorian");
  if (pfi->climo==1) gaprnt (2," Climatology: Seasonal \n");
  if (pfi->climo==2) gaprnt (2," Climatology: Diurnal \n");
  return (0);
}


/* ---- attributes ---- */

/* Those of a descriptor that belong to this name.  Returns how many there are.
   A title goes in front of the first. */

static gaint fromdescriptor (const struct gafile *pfi, const char *name, gaint before, gaint number) {
const struct gaattr *attr;
gaint n=0;
  for (attr=pfi->attr; attr; attr=attr->next) {
    if (attr->fromddf!=1 || strcmp(attr->varname,name)) continue;
    if (before+n==0) gaprntf (2,"Descriptor Attributes for File %i : %s \n",number,pfi->title);
    sayattr (attr,"");
    n++;
  }
  return (n);
}

/* The data file whose attributes are told.  With a template it is the first of
   its files that can be opened, and it is closed again. */

struct datafile {
  gaint nc,root,sd;                /* root: the file, if nc is a group in it */
  gah5id h5;
  gaint opened;
};

static gaint opendata (gaint kind, const char *name, struct datafile *file) {
#if USEHDF5 == 1
hid_t how;
  if (kind==3) {
    if (access(name,F_OK) || (how=H5Pcreate(H5P_FILE_ACCESS))<0) return (0);
    H5Pset_fclose_degree (how,H5F_CLOSE_STRONG);     /* as gaoph5, which may have opened it, too */
    file->h5 = (gah5id)H5Fopen(name,H5F_ACC_RDONLY,how);
    H5Pclose (how);
    return (file->h5>=0);
  }
#endif
#if USENETCDF == 1
  if (kind==1) {
    if (nc_open(name,NC_NOWRITE,&(file->root))!=NC_NOERR) return (0);
    file->nc = file->root;
    return (1);
  }
#endif
#if USEHDF == 1
  if (kind==2) return ((file->sd=SDstart(name,1))!=-1);
#endif
  return (0);
}

static void closedata (gaint kind, struct datafile *file) {
#if USENETCDF == 1
  if (kind==1) nc_close (file->root);
#endif
#if USEHDF == 1
  if (kind==2) SDend (file->sd);
#endif
#if USEHDF5 == 1
  if (kind==3) H5Fclose ((hid_t)file->h5);
#endif
}

static void finddata (struct gafile *pfi, struct datafile *file) {
struct dt first,now;
char *name,*last=NULL;
gaint t,flag;
  file->nc = pfi->ncid;
  file->sd = pfi->sdid;
  file->h5 = pfi->h5id;
  file->opened = 0;
  if (!pfi->tmplat) return;
  file->nc = file->sd = -999;
  file->h5 = -999;
  gr2t (pfi->grvals[3],1.0,&first);
  for (t=1; t<=pfi->dnum[3] && !file->opened; t++) {
    gr2t (pfi->grvals[3],(gadouble)t,&now);
    name = gafndt(pfi->name,&now,&first,pfi->abvals[3],pfi->pchsub1,pfi->ens1,t,1,&flag);
    if (name==NULL) break;
    if (last==NULL || strcmp(name,last)) file->opened = opendata(pfi->ncflg,name,file);
    if (file->opened && pfi->ncflg==1) ncgroup (pfi->group,&(file->nc));
    if (last) gree(last,"f213");
    last = name;
  }
  if (last) gree(last,"f214");
}

/* The attributes that the data file has for a variable, or global ones */

static gaint fromdata (struct gafile *pfi, struct datafile *file, const char *name, const char *said, gaint before, gaint number) {
  if (pfi->ncflg==1) return (ncpattrs(file->nc,name,said,before==0,number,pfi->title));
  if (pfi->ncflg==2) return (hdfpattrs(file->sd,name,said,before==0,number,pfi->title));
  if (pfi->ncflg==3) return (h5pattrs(file->h5,name,said,before==0,number,pfi->title));
  return (0);
}

static gaint qattr (const struct question *q, struct gaargs *a, struct gacmn *pcm) {
static const char *names[] = {"global","lon","lat","lev","time","ens",NULL};
struct gafile *pfi;
struct gavar *pvar;
struct datafile file;
gaint number,i,n=0;
  pfi = whichfile(q,a,pcm,&number);
  if (pfi==NULL) return (1);

  for (i=0; names[i]; i++) n += fromdescriptor(pfi,names[i],n,number);
  for (i=0; i<pfi->vnum; i++) {
    pvar = pfi->pvar1+i;
    n += fromdescriptor(pfi,pvar->abbrv,n,number);
    if (pvar->was) n += fromdescriptor(pfi,pvar->was,n,number);
  }
  if (n==0) gaprntf (2,"No Descriptor Attributes for File %i : %s \n",number,pfi->title);
  gaprnt (2,"\n");                                    /* the GrADS Data Server looks for this line */

  n = 0;
  if (pfi->ncflg) {
    finddata (pfi,&file);
    if (pfi->ncflg!=3) n += fromdata(pfi,&file,"NC_GLOBAL","global",n,number);   /* not yet from HDF5 */
    if (pfi->ncflg==1) {
      for (i=0; i<pfi->nsdfdims; i++) n += fromdata(pfi,&file,pfi->sdfdims[i].name,pfi->sdfdims[i].name,n,number);
    }
    for (i=0; i<pfi->vnum; i++) {
      pvar = pfi->pvar1+i;
      n += fromdata(pfi,&file,pvar->longnm[0]!='\0' ? pvar->longnm : pvar->abbrv,pvar->abbrv,n,number);
    }
    if (file.opened) closedata (pfi->ncflg,&file);
  }
  if (n==0) gaprntf (2,"No Native Attributes for File %i : %s \n",number,pfi->title);
  return (0);
}


/* ---- the questions, in the order of the list that query prints ---- */

static const struct question questions[] = {
  {"attr",       qattr,       "Returns global and variable attributes for an open file"},
  {"cache",      qcache,      "Returns netcdf4/hdf5 cache size for a particular file "},
  {"cachesf",    qcachesf,    "Returns global cache scale factor"},
  {"commands",   qcommands,   "Returns the fewest commands that draw the picture on the screen"},
  {"config",     qconfig,     "Returns GrADS configuration information"},
  {"csview",     qcsview,     "Shows the active cubed-sphere view and grid size"},
  {"ctlinfo",    qctlinfo,    "Returns contents of data descriptor file"},
  {"contours",   qcontours,   "Returns colors and levels of line contours"},
  {"dbf",        qdbf,        "Lists contents of a shapefile attribute database"},
  {"define",     qdefine,     "Lists currently defined variables"},
  {"defval",     qdefval,     "Returns value of a defined variable at a point"},
  {"dialog",     qdialog,     "Launches a dialog box"},
  {"dims",       qdims,       "Returns current dimension environment"},
  {"ens",        qens,        "Returns a list of ensemble members"},
  {"fgvals",     qfgvals,     "Returns values and colors specified for gxout fgrid"},
  {"file",       qfile,       "Returns info about a particular file"},
  {"files",      qfiles,      "Lists all open files"},
  {"font",       qfont,       "Returns info about a particular font "},
  {"fwrite",     qfwrite,     "Returns status of fwrite output file"},
  {"gxinfo",     qgxinfo,     "Returns graphics environment info"},
  {"gxout",      qgxout,      "Gives current gxout settings"},
  {"performance", qperformance, "Returns the last analysis command's timing and execution paths"},
  {"pos",        qpos,        "Waits for mouse click, returns position and widget info"},
  {"sdfwrite",   qsdfwrite,   "Returns status of self-describing fwrite options"},
  {"shades",     qshades,     "Returns colors and levels of shaded contours"},
  {"shp",        qshp,        "Lists the contents of a shapefile"},
  {"shpopts",    qshpopts,    "Returns settings for drawing and writing shapefiles"},
  {"string",     qstring,     "Returns width of a string"},
  {"threads",    qthreads,    "Returns calculation thread settings"},
  {"time",       qtime,       "Returns info about time settings"},
  {"udpt",       qudpt,       "Returns list of user defined plug-ins"},
  {"undef",      qundef,      "Returns output undef value "},
  {"undo",       qundo,       "Returns undo settings and meta buffer usage"},
  {"xinfo",      qxinfo,      "Returns characteristics of graphics display window"},
  {"xy2w",       qxy2,        "Converts XY screen to world coordinates"},
  {"xy2gr",      qxy2,        "Converts XY screen to grid coordinates"},
  {"w2xy",       qw2,         "Converts world to XY screen coordinates"},
  {"w2gr",       qw2,         "Converts world to grid coordinates"},
  {"gr2w",       qgr2,        "Converts grid to world coordinates"},
  {"gr2xy",      qgr2,        "Converts grid to XY screen coordinates"},
  {"pp2xy",      qpp2xy,      "Converts virtual page XY to real page XY coordinates"},
  {"bcol",       qbcol,       NULL},
  {"bpos",       qpos,        NULL},
  {"calendar",   qcalendar,   NULL},
  {"dbuff",      qdbuff,      NULL},
  {"dim",        qdims,       NULL},
  {"ens_length", qenslist,    NULL},
  {"ens_name",   qenslist,    NULL},
  {"ens_tinit",  qenslist,    NULL},
  {"gxconfig",   qgxconfig,   NULL},
  {"lcol",       qlcol,       NULL},
  {"ll2xy",      qll2xy,      NULL},
  {"mem",        qmem,        NULL},
  {"udft",       qudft,       NULL},
  {"vars",       qvars,       NULL},
  {NULL,         NULL,        NULL}
};

/* Handle query command */

gaint gaqury (char *cmd, char *com, struct gacmn *pcm) {
struct gaargs args;
const struct question *q;

  if (dsubs==NULL) dsubs = getdsubs();  /* get ptrs to the graphics display functions */

  args.cmd = cmd;
  args.com = com;
  args.at = cmd;
  if (!argnext(&args)) {
    gaprnt (2,"query or q Options: \n");
    for (q=questions; q->name; q++) if (q->what) gaprntf (2,"  q %-8s %s\n",q->name,q->what);
    gaprnt (2,"Details about argument syntax for some of these options are in the \n");
    gaprnt (2,"online documentation: http://cola.gmu.edu/grads/gadoc/gradcomdquery.html\n");
    return (0);
  }
  for (q=questions; q->name; q++) if (argis(&args,q->name)) return (q->answer(q,&args,pcm));
  saywrong ("QUERY",&args);
  gahelpnote (3,NULL);
  return (0);
}
