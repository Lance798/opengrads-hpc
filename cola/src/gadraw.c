/* Copyright (C) 1988-2018 by George Mason University. See file COPYRIGHT for more information. */
/* Taken out of gauser.c in 2026, as a table of what can be drawn and a function for each;
   see COPYING. */

/* The draw command.  All its arguments are read before anything is drawn, so that a
   mistake leaves the picture as it is. */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "grads.h"
#include "gahelp.h"
#include "gx.h"

struct drawing {
  const char *name;
  gaint (*draw) (const struct drawing *what, struct gaargs *a, struct gacmn *pcm);
  const char *syntax;
};

/* What these functions return, besides 0 */

#define TOLD 1                     /* a message was given */
#define WRONG 2                    /* the syntax is to be told */

/* Read this many numbers.  Returns 0 if there are fewer, or something else. */

static gaint numbers (struct gaargs *a, gaint n, gadouble *v) {
gaint i;
  for (i=0; i<n; i++) if (!argdbl(a,v+i)) return (0);
  return (1);
}

/* Read all numbers that there are, with room for two more behind them.  Returns
   NULL if one of them is none, or, after a message, if there is no memory. */

static gadouble *allnumbers (struct gaargs *a, gaint *n) {
struct gaargs ahead=*a;
gadouble *v;
gaint i;
  for (i=0; argnext(&ahead); i++);
  *n = i;
  v = (gadouble *)galloc(((size_t)i+2)*sizeof(gadouble),"drawxy");
  if (v==NULL) {
    gaprnt (0,"DRAW error: Memory allocation error\n");
    return (NULL);
  }
  if (numbers(a,i,v)) return (v);
  gree (v,"drawxy");
  return (NULL);
}

/* The color, the thickness, and the style that SET LINE has */

static void linesettings (const struct gacmn *pcm) {
  gxwide (pcm->linthk);
  gxcolr (pcm->lincol);
  gxstyl (pcm->linstl);
}

/* Fill something with the color and the pattern that have been set */

static void beginfill (const struct gacmn *pcm) {
  gxcolr (pcm->lincol);
  if (pcm->ptflg) gxptrn (pcm->ptopt,pcm->ptden,pcm->ptang);
}

static void endfill (const struct gacmn *pcm) {
  if (pcm->ptflg) gxptrn (1,1,0);
}

/* A line through n points */

static void polyline (const gadouble *xy, gaint n) {
gaint i;
  for (i=0; i<n; i++) gxplot (xy[2*i],xy[2*i+1],i==0 ? 3 : 2);
}

/* Let a polygon end where it begins.  There is room for another point.  Returns
   how many it has. */

static gaint closed (gadouble *xy, gaint n) {
  if (xy[0]==xy[2*(n-1)] && xy[1]==xy[2*(n-1)+1]) return (n);
  xy[2*n] = xy[0];
  xy[2*n+1] = xy[1];
  return (n+1);
}

/* How far apart, in degrees, the points are that a side of a polygon gets, so that
   it is curved where the map is */

static gadouble mapstep (const struct gacmn *pcm) {
gadouble step=hypot(pcm->dmax[0]-pcm->dmin[0],pcm->dmax[1]-pcm->dmin[1])/200.0;
  return (step<0.0001 ? 0.0001 : step);
}


/* ---- lines, areas, and marks ---- */

static gaint drawmap (const struct drawing *what, struct gaargs *a, struct gacmn *pcm) {
  if (ganotglobe(pcm,0) || ganotglobe(pcm,1)) {
    gaprnt (0,"DRAW error: X and Y count grid points in this file; there is no map for them\n");
    return (1);
  }
  if (pcm->dmax[0]>pcm->dmin[0] && pcm->dmax[1]>pcm->dmin[1]) {
    gamscl (pcm);
    gawmap (pcm,0);
  }
  return (0);
}

static gaint drawline (const struct drawing *what, struct gaargs *a, struct gacmn *pcm) {
gadouble *xy;
gaint n;
  xy = allnumbers(a,&n);
  if (n<2) {
    if (xy) gree(xy,"drawxy");
    return (WRONG);
  }
  if (xy==NULL) {
    gaprnt (0,"DRAW error: Invalid LINE coordinate\n");
    return (TOLD);
  }
  if (n%2) gaprnt (0,"DRAW LINE error: Missing Y coordinate\n");
  else {
    linesettings (pcm);
    polyline (xy,n/2);
  }
  gree (xy,"drawxy");
  return (n%2 ? TOLD : 0);
}

/* A rectangle: its frame, or all of it, or no more than where labels may not be */

static gaint drawrec (const struct drawing *what, struct gaargs *a, struct gacmn *pcm) {
gadouble v[4],xy[10];
  if (!numbers(a,4,v) || v[0]>=v[2] || v[1]>=v[3]) return (WRONG);
  if (!strcmp(what->name,"maskrec")) gxmaskrec (v[0],v[2],v[1],v[3]);
  else if (!strcmp(what->name,"recf")) {
    beginfill (pcm);
    gxrecf (v[0],v[2],v[1],v[3]);
    endfill (pcm);
  }
  else {
    xy[0] = xy[6] = xy[8] = v[0];
    xy[2] = xy[4] = v[2];
    xy[1] = xy[3] = xy[9] = v[1];
    xy[5] = xy[7] = v[3];
    linesettings (pcm);
    polyline (xy,5);
  }
  return (0);
}

/* polyf has a filled polygon in inches.  mappoly has it in the coordinates of the
   picture, which are longitudes and latitudes on a map. */

static gaint drawpoly (const struct drawing *what, struct gaargs *a, struct gacmn *pcm) {
gadouble *xy,*page;
gaint n;

  xy = allnumbers(a,&n);
  if (n<6) {
    if (xy) gree(xy,"drawxy");
    return (WRONG);
  }
  if (xy==NULL) {
    gaprnt (0,"DRAW error: Invalid polyf coordinate\n");
    return (TOLD);
  }
  n = closed(xy,n/2);
  if (!strcmp(what->name,"mappoly")) {
    page = NULL;
    if (pcm->xdim!=0 && pcm->ydim!=1) {     /* a section will do: its axes are the coordinates */
      gaprnt (0,"DRAW MAPPOLY error: Invalid Dimension Environment\n");
      gaprnt (0,"                    X and Y must be varying\n");
    }
    else {
      page = gxmpoly(xy,n,mapstep(pcm),&n);
      if (page==NULL) gaprnt (0,"DRAW MAPPOLY error: Memory allocation\n");
    }
    gree (xy,"drawxy");
    if (page==NULL) return (TOLD);
    xy = page;
    gxwide (1);                    /* a border, so that there is no gap */
    gxstyl (1);
    gxcolr (pcm->lincol);
    polyline (xy,n);
  }
  beginfill (pcm);
  gxfill (xy,n);
  endfill (pcm);
  gree (xy,"drawxy");
  return (0);
}

static gaint drawmark (const struct drawing *what, struct gaargs *a, struct gacmn *pcm) {
gadouble v[3];
gaint mark;
  if (!argint(a,&mark) || !numbers(a,3,v)) return (WRONG);
  gxwide (pcm->linthk);
  gxcolr (pcm->lincol);
  gxstyl (1);
  gxmark (mark,v[0],v[1],v[2]);
  return (0);
}

static gaint drawwxsym (const struct drawing *what, struct gaargs *a, struct gacmn *pcm) {
gadouble v[3];
gaint symbol,color=-1,thick=3;
  if (!argint(a,&symbol) || !numbers(a,3,v) || symbol<1 || symbol>43) return (WRONG);
  if (argnext(a)) {
    if (!argisint(a,&color)) return (WRONG);
    if (argnext(a) && !argisint(a,&thick)) return (WRONG);
  }
  gxwide (thick);
  gxstyl (1);
  wxsym (symbol,v[0],v[1],v[2],color,pcm->wxcols);
  return (0);
}


/* ---- texts ---- */

static gaint drawstring (const struct drawing *what, struct gaargs *a, struct gacmn *pcm) {
gadouble v[2],width=0.2,angle,right,up;
char *text;
gaint len;

  if (!numbers(a,2,v) || !argnext(a)) return (WRONG);
  text = argsaid(a);
  len = strcspn(text,"\n");
  gxwide (pcm->strthk);
  gxcolr (pcm->strcol);
  gxchln (text,len,pcm->strhsz,&width);

  /* The point is at the left, in the middle, or at the right, and the same upward */
  angle = pcm->strrot*M_PI/180.0;
  right = (pcm->strjst%3)*0.5*width;
  up = (pcm->strjst/3)*0.5*pcm->strvsz;
  gxchpl (text,len,v[0]-right*cos(angle)-up*cos(angle+1.5708),v[1]-right*sin(angle)-up*sin(angle+1.5708),
          pcm->strvsz,pcm->strhsz,pcm->strrot);
  return (0);
}

/* title, xlab, and ylab: lines with a \ between them, in the middle of the side of
   the picture that they belong to.  The letters are smaller if there are more. */

static gaint drawlabel (const struct drawing *what, struct gaargs *a, struct gacmn *pcm) {
static const gadouble sizes[2][4] = {{0.2,0.175,0.15,0.125},{0.16,0.14,0.12,0.12}};
gaint title=!strcmp(what->name,"title"),upright=!strcmp(what->name,"ylab"),i,n=1;
gadouble size,x,y,width;
char *text,*line,*end;

  if (!argnext(a)) {
    gaprnt (0,"DRAW error: Missing character string \n");
    return (TOLD);
  }
  text = argtext(a,"\n",0);
  if (text==NULL) return (TOLD);
  for (end=text; *end; end++) if (*end=='\\') n++;
  size = sizes[!title][n>4 ? 3 : n-1];
  if (upright) {
    x = pcm->xsiz1-pcm->yllow-size*1.7*(gadouble)(n-1)-size;
    y = pcm->ysiz1+(pcm->ysiz2-pcm->ysiz1)/2.0;
  } else {
    x = pcm->xsiz1+(pcm->xsiz2-pcm->xsiz1)/2.0;
    y = title ? pcm->ysiz2+size*(gadouble)(n-1)*1.7+size*0.4+0.1 : pcm->ysiz1-size*1.7-0.3;
  }

  gxcolr (pcm->anncol);
  gxwide (pcm->annthk);
  line = text;
  for (i=0; i<n; i++) {
    end = line+strcspn(line,"\\");
    *end = '\0';
    while (*line==' ') line++;
    width = 1.0;
    gxchln (line,strlen(line),size,&width);
    if (upright) {
      gxchpl (line,strlen(line),x,y-width*0.5,size*1.2,size,90.0);
      x = x+size*1.7;
    } else {
      gxchpl (line,strlen(line),x-width*0.5,y,size*1.2,size,0.0);
      y = y-size*1.7;
    }
    line = end+1;
  }
  gree (text,"argtext");
  return (0);
}


/* ---- buttons and menus ---- */

static gaint drawbutton (const struct drawing *what, struct gaargs *a, struct gacmn *pcm) {
struct gbtn btn;
gadouble v[4];
gaint number;

  if (!argint(a,&number) || !numbers(a,4,v) || !argnext(a)) return (WRONG);
  memset (&btn,0,sizeof(btn));
  btn.x = v[0];
  btn.y = v[1];
  btn.w = v[2];
  btn.h = v[3];
  btn.bc = pcm->btnbc;
  btn.fc = pcm->btnfc;
  btn.oc1 = pcm->btnoc;
  btn.oc2 = pcm->btnoc2;
  btn.btc = pcm->btnbtc;
  btn.ftc = pcm->btnftc;
  btn.otc1 = pcm->btnotc;
  btn.otc2 = pcm->btnotc2;
  btn.thk = pcm->btnthk;
  btn.ch = argtext(a,"\n",0);
  if (btn.ch==NULL) return (TOLD);
  btn.len = strlen(btn.ch);
  getdsubs()->gxdpbn (number,&btn,0,0,-1);
  return (0);
}

static gaint drawmenu (const struct drawing *what, struct gaargs *a, struct gacmn *pcm) {
struct gdmu dmu;
gadouble v[4]={0.0,0.0,0.0,0.0};
gaint number,i;

  memset (&dmu,0,sizeof(dmu));
  if (!argint(a,&number) || !argnext(a)) return (WRONG);
  if (argis(a,"cascade")) dmu.casc = 1;
  else if (!argisdbl(a,v) || !numbers(a,3,v+1)) return (WRONG);
  if (!argnext(a)) return (WRONG);
  dmu.x = v[0];
  dmu.y = v[1];
  dmu.w = v[2];
  dmu.h = v[3];
  dmu.fc = pcm->drvals[0];
  dmu.bc = pcm->drvals[1];
  dmu.oc1 = pcm->drvals[2];
  dmu.oc2 = pcm->drvals[3];
  dmu.tfc = pcm->drvals[4];
  dmu.tbc = pcm->drvals[5];
  dmu.toc1 = pcm->drvals[6];
  dmu.toc2 = pcm->drvals[7];
  dmu.bfc = pcm->drvals[8];
  dmu.bbc = pcm->drvals[9];
  dmu.boc1 = pcm->drvals[10];
  dmu.boc2 = pcm->drvals[11];
  dmu.soc1 = pcm->drvals[12];
  dmu.soc2 = pcm->drvals[13];
  dmu.thk = pcm->drvals[14];
  dmu.ch = argtext(a,"\n",0);
  if (dmu.ch==NULL) return (TOLD);
  dmu.len = strlen(dmu.ch);
  for (i=0; i<dmu.len; i++) if (dmu.ch[i]=='|') dmu.ch[i] = '\0';
  getdsubs()->gxdrmu (number,&dmu,0,-1);
  return (0);
}


/* ---- shapefiles ---- */

/* The interface for drawing shapefiles is adapted from a design by Graziano Giuliani */

#if USESHP==1

enum {NOSHAPE,POINTS,LINES,POLYGONS};

static gaint shapekind (gaint type) {
  switch (type) {
    case SHPT_POINT: case SHPT_POINTZ: case SHPT_POINTM:
    case SHPT_MULTIPOINT: case SHPT_MULTIPOINTZ: case SHPT_MULTIPOINTM: return (POINTS);
    case SHPT_ARC: case SHPT_ARCZ: case SHPT_ARCM: return (LINES);
    case SHPT_POLYGON: case SHPT_POLYGONZ: case SHPT_POLYGONM: return (POLYGONS);
  }
  return (NOSHAPE);                /* that is, a multipatch */
}

/* Draw n of the vertices of a shape, east degrees further to the east.  Returns 1,
   after a message, if there is no memory. */

static gaint drawpart (const SHPObject *shp, gaint kind, gaint first, gaint n, gadouble east, struct gacmn *pcm) {
gadouble *xy,*page,x,y;
gaint i;

  if (n<1) return (0);
  if (kind==POINTS) {
    gxcolr (pcm->lincol);
    for (i=first; i<first+n; i++) {
      gxconv (shp->padfX[i]+east,shp->padfY[i],&x,&y,2);
      gxmark (pcm->marktype,x,y,pcm->marksize);
    }
    return (0);
  }

  xy = (gadouble *)galloc(((size_t)n+1)*2*sizeof(gadouble),"shpxy");
  if (xy==NULL) {
    gaprnt (0,"DRAW error: Memory allocation failed for shp vertices\n");
    return (1);
  }
  for (i=0; i<n; i++) {
    xy[2*i] = shp->padfX[first+i]+east;
    xy[2*i+1] = shp->padfY[first+i];
  }
  /* A polygon has to be closed.  It should be, but just in case ... */
  if (kind==POLYGONS) n = closed(xy,n);
  page = gxmpoly(xy,n,mapstep(pcm),&n);
  gree (xy,"shpxy");
  if (page==NULL) {
    gaprnt (0,"DRAW SHP error: Memory allocation in gxmpoly\n");
    return (1);
  }
  if (kind==POLYGONS) {
    n = closed(page,n);
    if (pcm->fillpoly!=-1) {
      gxcolr (pcm->fillpoly);
      gxfill (page,n);
    }
  }
  linesettings (pcm);
  polyline (page,n);
  gree (page,"newxy");
  return (0);
}

/* Draw a shape wherever it is on the map, which can go around the earth more than once */

static gaint drawshape (const SHPObject *shp, struct gacmn *pcm) {
gaint kind=shapekind(shp->nSHPType),part,first,end;
gadouble east;

  if (kind==NOSHAPE) {
    gaprntf (2,"Warning: shape type %d is not supported \n",shp->nSHPType);
    return (0);
  }
  for (part=0; part<(shp->nParts>0 ? shp->nParts : 1); part++) {
    first = shp->nParts>0 ? shp->panPartStart[part] : 0;
    end = part<shp->nParts-1 ? shp->panPartStart[part+1] : shp->nVertices;
    east = 360.0*(1.0-ceil((shp->dfXMax-pcm->dmin[0])/360.0));
    for (; shp->dfXMin+east<pcm->dmax[0]; east+=360.0) {
      if (shp->dfXMax+east<pcm->dmin[0]) continue;
      if (drawpart(shp,kind,first,end-first,east,pcm)) return (1);
    }
  }
  return (0);
}

static gaint drawshp (const struct drawing *what, struct gaargs *a, struct gacmn *pcm) {
SHPHandle file;
SHPObject *shp;
char *name;
gaint first=0,last=-1,count,type,i,rc=0;

  if (pcm->xdim<0 && pcm->ydim<0) {
    gaprnt (2,"No scaling environment\n");
    return (TOLD);
  }
  if (pcm->xdim!=0 || pcm->ydim!=1) {
    gaprnt (0,"DRAW SHP error: Invalid Dimension Environment\n");
    gaprnt (0,"                X and Y must be varying\n");
    return (TOLD);
  }
  if (!argnext(a)) return (WRONG);
  name = argword(a);
  if (name==NULL) return (TOLD);
  if (argnext(a)) {
    if (!argisint(a,&first) || (argnext(a) && !argisint(a,&last))) {
      gree (name,"argtext");
      return (WRONG);
    }
    if (last<0) last = first;
    if (first==-1) first = 0, last = -1;     /* another way to say all of them */
  }
  file = gaopshp(name);
  gree (name,"argtext");
  if (file==NULL) return (TOLD);
  SHPGetInfo (file,&count,&type,NULL,NULL);
  if (first<0 || first>=count) {
    gaprntf (0,"DRAW SHP error: There is no shape %d; the file has %d of them, from 0 on\n",first,count);
    SHPClose (file);
    return (TOLD);
  }
  if (last<0 || last>=count) last = count-1;

  gxclip (pcm->xsiz1,pcm->xsiz2,pcm->ysiz1,pcm->ysiz2);
  for (i=first; i<=last && !rc && !gaqsig(); i++) {
    shp = SHPReadObject(file,i);
    if (shp==NULL) {
      gaprnt (0,"SHPReadObject failed\n");
      rc = TOLD;
      break;
    }
    /* It can be empty, or another type than the file has, or lie beside the map */
    if (shp->nSHPType!=0 && shp->nSHPType==type && shp->nParts>=0 && shp->nVertices>0 &&
        shp->dfYMax>=pcm->dmin[1] && shp->dfYMin<=pcm->dmax[1]) rc = drawshape(shp,pcm);
    SHPDestroyObject (shp);
  }
  SHPClose (file);
  gafram (pcm);                    /* the shapes are likely to be on it */
  gxclip (0.0,pcm->xsiz,0.0,pcm->ysiz);
  return (rc);
}
#else
static gaint drawshp (const struct drawing *what, struct gaargs *a, struct gacmn *pcm) {
  gaprnt (0,"This build does not support drawing shapefiles\n");
  return (TOLD);
}
#endif


/* ---- which it is ---- */

static const struct drawing drawings[] = {
  {"button",   drawbutton, "DRAW BUTTON number x y w h string"},
  {"dropmenu", drawmenu,   "DRAW DROPMENU number x y w h string | string | ..."},
  {"line",     drawline,   "DRAW LINE x1 y1 x2 y2"},
  {"map",      drawmap,    "DRAW MAP"},
  {"mappoly",  drawpoly,   "DRAW MAPPOLY lon1 lat1 lon2 lat2 ..."},
  {"mark",     drawmark,   "DRAW MARK marktype x y size"},
  {"maskrec",  drawrec,    "DRAW MASKREC xlo ylo xhi yhi"},
  {"polyf",    drawpoly,   "DRAW POLYF x1 y1 x2 y2 ..."},
  {"rec",      drawrec,    "DRAW REC xlo ylo xhi yhi"},
  {"recf",     drawrec,    "DRAW RECF xlo ylo xhi yhi"},
  {"shp",      drawshp,    "DRAW SHP filename <first <last>>"},
  {"string",   drawstring, "DRAW STRING x y string"},
  {"title",    drawlabel,  "DRAW TITLE string"},
  {"wxsym",    drawwxsym,  "DRAW WXSYM sym x y siz <color <thickness>>"},
  {"xlab",     drawlabel,  "DRAW XLAB string"},
  {"ylab",     drawlabel,  "DRAW YLAB string"},
  {NULL,NULL,NULL}
};

/* a has the word draw.  Returns 1 if something is wrong. */

gaint gadraw (struct gaargs *a, struct gacmn *pcm) {
const struct drawing *what;
gaint rc;

  if (!argnext(a)) {
    gaprnt (0,"DRAW error: Missing operand\n");
    gahelpnote (3,NULL);
    return (1);
  }
  for (what=drawings; what->name && !argis(a,what->name); what++);
  if (what->name==NULL) {
    gaprnt (0,"DRAW error:  Invalid operand\n");
    gahelpnote (3,NULL);
    return (1);
  }
  rc = what->draw(what,a,pcm);
  if (rc==WRONG) gaprntf (0,"DRAW error: Syntax is %s\n",what->syntax);
  return (rc!=0);
}
