/* Copyright (C) 1988-2018 by George Mason University. See file COPYRIGHT for more information. */
/* Taken out of gauser.c and written anew in 2026; see COPYING. */

/* Authored by B. Doty */

/* The set command.  Each option has a line in the table at the end of this
   file.  One that is a number, or one of several words, needs nothing else; the
   others have a function.  An option that is new also needs a line in gahelp.c.

   What an option is given is read first and takes effect after that, so that a
   mistake in a list of levels leaves the levels as they were.  Only where the
   last values may be left out, those in front of a mistake count. */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif /* HAVE_CONFIG_H */

#if USESHP==1
#include "shapefil.h"
#endif

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stddef.h>
#include <ctype.h>
#include <string.h>
#include <limits.h>
#include <math.h>
#include "grads.h"
#include "gaomp.h"
#include "gx.h"

extern struct gamfcmn mfcmn;
static struct gxdsubs *dsubs=NULL; /* function pointers for display  */
static struct gxpsubs *psubs=NULL; /* function pointers for printing */

/* What a function for an option returns, besides 0 if all went well and 1 if it
   did not and it has said why */

#define WRONG 2                    /* an argument is missing, or is not right */
#define NOFILE 3                   /* no file is open */

/* The arguments of a command */

struct setargs {
  char *cmd,*com;                  /* in small letters, and as it was given */
  char *at;                        /* the word in cmd that is looked at */
};

/* An option */

struct setopt {
  const char *name;
  gaint (*set) (const struct setopt *, struct setargs *, struct gacmn *);
  size_t field;                    /* where in struct gacmn it goes */
  const char *words;               /* the words it can be, or what it is called when it is a number */
};

#define WORDEND " \t\r\n"

/* Go to the next argument.  Returns 0 if there is none. */

static gaint next (struct setargs *a) {
char *ch=nxtwrd(a->at);
  if (ch==NULL) return (0);
  a->at = ch;
  return (1);
}

static gaint is (const struct setargs *a, const char *word) {
  return (cmpwrd(a->at,word));
}

/* Is it a number?  If not, v stays as it is. */

static gaint isint (const struct setargs *a, gaint *v) {
gaint i;
  if (intprs(a->at,&i)==NULL) return (0);
  *v = i;
  return (1);
}

static gaint isdbl (const struct setargs *a, gadouble *v) {
gadouble d;
  if (getdbl(a->at,&d)==NULL) return (0);
  *v = d;
  return (1);
}

/* Is there a next argument, and is it a number? */

static gaint nextint (struct setargs *a, gaint *v) {
  return (next(a) && isint(a,v));
}

static gaint nextdbl (struct setargs *a, gadouble *v) {
  return (next(a) && isdbl(a,v));
}

static gaint fourdbls (struct setargs *a, gadouble *v) {
  return (nextdbl(a,v) && nextdbl(a,v+1) && nextdbl(a,v+2) && nextdbl(a,v+3));
}

/* All arguments that follow, as numbers.  Returns how many there are, or -1 if
   one of them is no number or there are more than there is room for. */

static gaint intlist (struct setargs *a, gaint *v, gaint most) {
gaint n;
  for (n=0; next(a); n++) if (n==most || intprs(a->at,v+n)==NULL) return (-1);
  return (n);
}

static gaint dbllist (struct setargs *a, gadouble *v, gaint most) {
gaint n;
  for (n=0; next(a); n++) if (n==most || getdbl(a->at,v+n)==NULL) return (-1);
  return (n);
}

/* Numbers that may be left out, from the end.  Those that are there are put
   where the pointers say, which end with NULL.  Returns 0 at one that is no
   number; the ones before it count. */

static gaint moreints (struct setargs *a, ...) {
va_list to;
gaint *v,ok=1;
  va_start (to,a);
  while (ok && (v=va_arg(to,gaint *))!=NULL && next(a)) ok = isint(a,v);
  va_end (to);
  return (ok);
}

#define END ((gaint *)NULL)

/* The next argument as a number, if it is there.  If it is no number that is
   said, and otherwise it is as if it were not there.  Returns 1 if it is set. */

static gaint maybeint (struct setargs *a, gaint *v, const char *said) {
  if (!next(a)) return (0);
  if (isint(a,v)) return (1);
  gaprnt (0,said);
  return (0);
}

static gaint maybedbl (struct setargs *a, gadouble *v, const char *said) {
  if (!next(a)) return (0);
  if (isdbl(a,v)) return (1);
  gaprnt (0,said);
  return (0);
}

/* A copy of the word that is looked at, or with a line end for its end of all
   that follows, as it was given, and room for more letters behind it.  Returns
   NULL, after a message, if there is no memory. */

static char *text (const struct setargs *a, const char *end, size_t more) {
size_t len=strcspn(a->at,end);
char *copy=(char *)galloc(len+more+1,"settext");
  if (copy==NULL) {
    gaprnt (0,"Memory allocation Error\n");
    return (NULL);
  }
  memcpy (copy,a->com+(a->at-a->cmd),len);
  copy[len] = '\0';
  return (copy);
}

static char *word (const struct setargs *a) {
  return (text(a,WORDEND,0));
}

/* The same for the name of a file that gets this suffix, if it hasn't got it */

static char *filename (const struct setargs *a, const char *suffix) {
char *name=text(a,WORDEND,strlen(suffix));
size_t len;
  if (name==NULL) return (NULL);
  len = strlen(name);
  if (len<strlen(suffix) || strcmp(name+len-strlen(suffix),suffix)) strcat (name,suffix);
  return (name);
}

/* Put a text in the place of another one */

static void instead (char **old, char *text) {
  if (*old) gree(*old,"settext");
  *old = text;
}

/* Which of these words is it?  They stand for 0, 1, 2, and so on, or for the
   number behind a =, from which it goes on.  Returns 0 if it is none of them. */

static gaint oneof (const struct setargs *a, const char *words, gaint *value) {
size_t len,given=strcspn(a->at,WORDEND);
gaint n=0;
  while (*words) {
    len = strcspn(words," =");
    if (words[len]=='=') n = atoi(words+len+1);
    if (len==given && !strncmp(words,a->at,len)) {
      *value = n;
      return (1);
    }
    n++;
    words += strcspn(words," ");
    words += strspn(words," ");
  }
  return (0);
}

/* The number format of a command, checked (ganumfmt) */

static char *format (const char *fmt, const char *end) {
char *copy;
size_t len=strcspn(fmt,end);
  copy = ganumfmt (fmt,len,0);
  if (copy==NULL) {
    gaprntf (0,"SET error: %.*s is not a format for one number, such as %%.1f\n",(gaint)len,fmt);
  }
  return (copy);
}


/* ---- options that are a number or one of several words ---- */

/* For the table: the place of a field, which has to be of this type */

#define FIELD(type,name) (offsetof(struct gacmn,name)+\
  0*sizeof(char[__builtin_types_compatible_p(type,__typeof__(((struct gacmn *)0)->name)) ? 1 : -1]))
#define INT(name) FIELD(gaint,name)
#define DBL(name) FIELD(gadouble,name)
#define INTAT(pcm,opt) ((gaint *)((char *)(pcm)+(opt)->field))
#define DBLAT(pcm,opt) ((gadouble *)((char *)(pcm)+(opt)->field))

static gaint setword (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  return (next(a) && oneof(a,opt->words,INTAT(pcm,opt)) ? 0 : WRONG);
}

/* Any other word counts for nothing, without a message */

static gaint setwordonly (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  if (!next(a)) return (WRONG);
  oneof (a,opt->words,INTAT(pcm,opt));
  return (0);
}

static gaint setwordorint (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint i;
  if (!next(a)) return (WRONG);
  if (!oneof(a,opt->words,&i) && !isint(a,&i)) return (WRONG);
  *INTAT(pcm,opt) = i;
  return (0);
}

static gaint setint (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  if (!nextint(a,INTAT(pcm,opt))) return (WRONG);
  gaprntf (2,"%s = %i \n",opt->words,*INTAT(pcm,opt));
  return (0);
}

static gaint setdbl (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  if (!nextdbl(a,DBLAT(pcm,opt))) return (WRONG);
  gaprntf (2,"%s = %g \n",opt->words,*DBLAT(pcm,opt));
  return (0);
}


/* ---- the program ---- */

static gaint setdefval (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  (void)opt;
  return (gaqdef(a->at,pcm,1));
}

static gaint setundo (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint steps,most,now;
  (void)opt; (void)pcm;
  if (!next(a) || (!oneof(a,"off",&steps) && !is(a,"on") && (!isint(a,&steps) || steps<0))) {
    gaprnt (0,"SET UNDO Error: operand must be on, off, or a step count\n");
    return (1);
  }
  if (is(a,"on")) steps = UNDODEFAULT;
  if (gxhundoset(steps)) {
    gaprnt (0,"SET UNDO Error: unable to allocate the undo buffer\n");
    return (1);
  }
  if (steps<1) gaprnt (2,"Undo is off\n");
  else {
    gxhundoq (&most,&now,NULL);
    gaprntf (2,"Undo is on, keeping up to %i step%s; %i can be undone now\n",most,most==1 ? "" : "s",now);
  }
  return (0);
}

static gaint setthreads (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint threads;
  (void)opt; (void)pcm;
  if (!nextint(a,&threads) || threads<1) {
    gaprnt (0,"SET THREADS Error: thread count must be a positive integer\n");
    return (1);
  }
  if (ga_omp_set_threads(threads)==2) {
    gaprnt (0,"SET THREADS Error: this build does not include OpenMP\n");
    return (1);
  }
  gaprntf (2,"Calculation threads set to %i\n",ga_omp_get_threads());
  return (0);
}

static gaint setwarn (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  (void)pcm;
  return (next(a) && oneof(a,opt->words,&mfcmn.warnflg) ? 0 : WRONG);
}

static gaint setimprun (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
char *name,*run;
  (void)opt;
  if (!next(a)) return (WRONG);
  if (is(a,"off")) {
    if (pcm->impflg) gree(pcm->impnam,"settext");
    pcm->impnam = NULL;
    pcm->impflg = 0;
    gaprnt (2,"IMPrun is off\n");
    return (0);
  }
  name = word(a);
  if (name==NULL) return (WRONG);
  run = (char *)galloc(strlen(name)+5,"imprun");
  if (run==NULL) {
    gree (name,"settext");
    gaprnt (0,"Memory allocation Error\n");
    return (WRONG);
  }
  strcpy (run,"run ");
  strcat (run,name);
  gree (name,"settext");
  if (pcm->impflg) gree(pcm->impnam,"settext");
  pcm->impflg = 1;
  pcm->impnam = run;
  gaprntf (2,"Imprun file name = %s\n",run);
  return (0);
}


/* ---- the page and the frame ---- */

static gaint setvpage (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gadouble v[4],wide,high;
  (void)opt;
  if (nxtwrd(a->at)!=NULL && cmpwrd(nxtwrd(a->at),"off")) {
    pcm->xsiz = pcm->pxsize;
    pcm->ysiz = pcm->pysize;
    gxvpag (pcm->xsiz, pcm->ysiz, 0.0, pcm->xsiz, 0.0, pcm->ysiz);
    gacln (pcm,1);
    return (0);
  }
  if (!fourdbls(a,v)) return (WRONG);
  if (v[0]<0.0 || v[2]<0.0 || v[1]>pcm->pxsize || v[3]>pcm->pysize) {
    gaprnt (0,"SET Error: vpage values beyond real page limits\n");
    return (1);
  }
  wide = v[1]-v[0];
  high = v[3]-v[2];
  if (high<=0.0 || wide<=0.0) return (WRONG);
  if (high/wide > pcm->pysize/pcm->pxsize) {
    pcm->ysiz = pcm->pysize;
    pcm->xsiz = pcm->pysize * wide/high;
  } else {
    pcm->xsiz = pcm->pxsize;
    pcm->ysiz = pcm->pxsize * high/wide;
  }
  gxvpag (pcm->xsiz, pcm->ysiz, v[0], v[1], v[2], v[3]);
  gaprntf (2,"Virtual page size = %g %g \n",pcm->xsiz,pcm->ysiz);
  gacln (pcm,1);
  return (0);
}

static gaint setparea (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gadouble v[4];
  (void)opt;
  if (nxtwrd(a->at)!=NULL && cmpwrd(nxtwrd(a->at),"off")) {
    pcm->paflg = 0;
    return (0);
  }
  if (!fourdbls(a,v)) return (WRONG);
  if (v[0]<0.0 || v[2]<0.0 || v[1]>pcm->xsiz || v[3]>pcm->ysiz) {
    gaprnt (0,"SET Error: parea values beyond page limits\n");
    return (1);
  }
  if (v[3]<=v[2] || v[1]<=v[0]) return (WRONG);
  pcm->pxmin = v[0];
  pcm->pxmax = v[1];
  pcm->pymin = v[2];
  pcm->pymax = v[3];
  pcm->paflg = 1;
  return (0);
}

static gaint setclip (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gadouble v[4];
  (void)opt;
  if (!fourdbls(a,v)) return (WRONG);
  if (v[0]<0.0 || v[2]<0.0 || v[1]>pcm->pxsize || v[3]>pcm->pysize) return (WRONG);
  if (v[3]<=v[2] || v[1]<=v[0]) return (WRONG);
  gxclip (v[0],v[1],v[2],v[3]);
  return (0);
}

static gaint setxsize (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint wide,high;
  (void)opt; (void)pcm;
  if (!nextint(a,&wide) || !nextint(a,&high)) return (WRONG);
  dsubs->gxdxsz (wide,high);
  gxfrme (9);
  return (0);
}

static gaint setdbuff (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  (void)opt;
  if (!next(a)) return (WRONG);
  if (is(a,"on")) {
    pcm->dbflg = 1;
    gxfrme (2);
    gacln (pcm,1);
  }
  else if (is(a,"off")) {
    if (pcm->dbflg) {
      pcm->dbflg = 0;
      gxfrme (1);
      gacln (pcm,1);
    }
  }
  else return (WRONG);
  return (0);
}

static gaint setgrads (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  if (!next(a) || !oneof(a,opt->words,&(pcm->grdsflg))) return (WRONG);
  if (!pcm->grdsflg) pcm->timelabflg = 0;
  return (0);
}

static gaint setgrid (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  if (!next(a) || !oneof(a,opt->words,&(pcm->grflag))) return (WRONG);
  if (!moreints(a,&(pcm->grstyl),&(pcm->grcolr),&(pcm->grthck),END)) return (WRONG);
  if (pcm->grflag) {
    gaprntf (2,"grid is on, style %i color %i thickness %d\n",pcm->grstyl,pcm->grcolr,pcm->grthck);
  }
  else gaprnt (2,"grid is off\n");
  return (0);
}


/* ---- colors, lines, fonts, and patterns ---- */

static gaint setbackground (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint color;
  (void)opt; (void)pcm;
  if (!nextint(a,&color)) return (WRONG);
  gaprntf (2,"background = %i \n",color);
  gxdbck (color);
  return (0);
}

static gaint setdisplay (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint back;
  (void)pcm;
  if (!next(a) || !oneof(a,opt->words,&back)) return (WRONG);    /* color and grey do nothing any more */
  if (next(a) && !oneof(a,"black white",&back)) return (WRONG);
  if (back<2) gxdbck (back);
  return (0);
}

static gaint setrgb (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint color,red,green,blue,alpha=255;
  (void)opt; (void)pcm;
  if (!nextint(a,&color) || !next(a)) return (WRONG);
  if (is(a,"tile")) {
    if (!nextint(a,&green)) return (WRONG);
    gxacol (color,-9,green,-9,alpha);
    return (0);
  }
  if (!isint(a,&red) || !nextint(a,&green) || !nextint(a,&blue) || !moreints(a,&alpha,END)) return (WRONG);
  if (color<16 || color>2048) {
    gaprnt (0,"SET RGB Error:  Color number must be between 16 and 2048 \n");
    return (1);
  }
  if (red<0 || red>255 || green<0 || green>255 || blue<0 || blue>255) {
    gaprnt (0,"SET RGB Error:  RGB values must be between 0 and 255 \n");
    return (1);
  }
  if (alpha<-255 || alpha>255) {
    gaprnt (0,"SET RGB Error:  Alpha value must be between -255 and 255 \n");
    return (1);
  }
  gxacol (color,red,green,blue,alpha);
  return (0);
}

static gaint setlwid (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint number;
gadouble width;
  (void)opt; (void)pcm;
  if (!nextint(a,&number)) return (WRONG);
  if (number<13 || number>256) {
    gaprnt (0,"SET LWID Error: line thickness index number must be between 13 and 256\n");
    return (1);
  }
  if (!nextdbl(a,&width)) return (WRONG);
  gxdbsetwid (number,width);
  return (0);
}

static gaint setantialias (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  if (!next(a) || !oneof(a,opt->words,&(pcm->aaflg))) return (WRONG);
  gxsignal (pcm->aaflg ? 3 : 2);    /* tell hardware and metabuffer */
  return (0);
}

/* Which of the graphics plug-ins have only the fonts of GrADS, or NULL */

static const char *fewfonts (void) {
  if (dsubs->gxdckfont() && psubs->gxpckfont()) return (NULL);
  if (psubs->gxpckfont()) return ("display plug-in");
  return (dsubs->gxdckfont() ? "printing plug-in" : "plug-ins");
}

static gaint sethershey (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint emulate;
const char *which;
  (void)pcm;
  if (!next(a) || !oneof(a,opt->words,&emulate)) return (WRONG);
  which = fewfonts();
  if (emulate && which) {
    gaprntf (0,"SET Error: Graphics %s do%s not support non-Hershey fonts\n",which,which[strlen(which)-1]=='s' ? "" : "es");
    return (1);
  }
  gxdbsethersh (emulate);
  return (0);
}

static gaint setfont (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint font;
const char *which;
char *file=NULL;
  (void)opt; (void)pcm;
  if (!nextint(a,&font)) return (WRONG);
  which = fewfonts();
  if (which && (font<0 || font>9)) {
    gaprntf (0,"SET FONT Error: Graphics %s only support%s fonts between 0 and 9\n",which,which[strlen(which)-1]=='s' ? "" : "s");
    return (1);
  }
  if (font<0 || font>99) {
    gaprnt (0,"SET FONT Error: font must be 0 to 99\n");
    return (1);
  }
  if (next(a)) {
    if (!is(a,"file")) {
      gaprnt (0,"SET FONT Error: Missing keyword \"file\" in new font definition\n");
      return (1);
    }
    if (next(a)) {                                  /* a file that has a new font */
      if (font<10) {
        gaprnt (0,"SET FONT Error: Cannot define new font for font numbers less than 10\n");
        return (1);
      }
      file = text(a,"\n",0);                        /* spaces are allowed */
      if (file==NULL) return (WRONG);
    }
  }
  gxchdf (font);
  if (file) {
    gxdbsetfn (font,file);
    gree (file,"settext");
  }
  return (0);
}

static gaint settile (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint v[15],i;
char *image=NULL;
FILE *file;
size_t len;
  (void)opt; (void)pcm;
  for (i=0; i<15; i++) v[i] = -999;
  if (!nextint(a,v)) return (WRONG);                /* tile number */
  if (v[0]<0 || v[0]>=COLORMAX) {
    gaprntf (0,"Tile number must be between 0 and %d\n",COLORMAX-1);
    return (WRONG);
  }
  if (!nextint(a,v+1)) return (WRONG);              /* tile type */
  if (v[1]<0 || v[1]>8) {
    gaprnt (0,"Tile type must be between 0 and 8\n");
    return (WRONG);
  }
  if (v[1]>0) {                                     /* what it is made of */
    if (!moreints(a,v+2,v+3,v+4,v+5,v+6,END)) return (WRONG);
  }
  else if (next(a)) {                               /* an image */
    image = text(a,"\n",0);                         /* spaces are allowed */
    if (image==NULL) return (WRONG);
    len = strlen(image);
    if (len>4 && strcmp(image+len-3,"png") && strcmp(image+len-3,"PNG")) {
      gaprnt (0,"Custom tile image file must be PNG format\n");
      gree (image,"settext");
      return (WRONG);
    }
    file = fopen(image,"rb");
    if (file==NULL) {
      gaprnt (0,"Unable to open tile image file\n");
      gree (image,"settext");
      return (WRONG);
    }
    fclose (file);
  }
  gxdbsetpatt (v,image);
  if (image) gree(image,"settext");
  return (0);
}

/* None of the graphics plug-ins fills in this way any more: set tile does it */

static gaint setfill (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
static const gaint angles[] = {-90,-60,-45,-30,0,30,45,60,90};
gaint kind,v,i,most;
  if (!next(a) || !oneof(a,opt->words,&kind)) return (WRONG);
  pcm->ptflg = (kind!=-2);
  if (kind<0) {
    gaprntf (2,"SET FILL values: %s\n",kind==-1 ? "on" : "off");
    return (0);
  }
  pcm->ptopt = kind;
  if (kind<2) {
    gaprntf (2,"SET FILL values: %s\n",kind==0 ? "open" : "solid");
    return (0);
  }
  most = (kind==2) ? 6 : 5;
  if (!nextint(a,&v)) return (WRONG);
  if (v<1 || v>most) gaprntf (0,"Invalid ptrnden value:  must be integer 1 to %i\n",most);
  else pcm->ptden = v;
  if (kind==2) {
    gaprntf (2,"SET FILL values: dot %d\n",pcm->ptden);
    return (0);
  }
  if (!nextint(a,&v)) return (WRONG);
  for (i=0; i<9 && angles[i]!=v; i++);
  if (i==9) {
    gaprnt (0,"Invalid ptrnang value:  must be -90, -60, -45 -30\n");
    gaprnt (0," 	                        0, 30. 45, 60, or 90\n");
  }
  else pcm->ptang = v;
  gaprntf (2,"SET FILL values: line %d %d\n",pcm->ptden,pcm->ptang);
  return (0);
}

static gaint setline (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  (void)opt;
  if (!nextint(a,&(pcm->lincol))) return (WRONG);
  if (maybeint(a,&(pcm->linstl),"SET LINE Error: Invalid linestyle value\n"))
    maybeint (a,&(pcm->linthk),"SET LINE Error: Invalid thickness value\n");
  gaprntf (2,"SET LINE values:  color = %i  style = %i  thickness = %i\n",
           pcm->lincol, pcm->linstl, pcm->linthk);
  return (0);
}

static gaint setstring (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
static const char *justs[] = {"bl","bc","br","l","c","r","tl","tc","tr"};
  if (!nextint(a,&(pcm->strcol))) return (WRONG);
  if (next(a)) {
    if (!oneof(a,opt->words,&(pcm->strjst))) gaprnt (0,"SET STRING Error: Invalid justification value\n");
    else if (maybeint(a,&(pcm->strthk),"SET STRING Error: Invalid thickness value\n"))
      maybedbl (a,&(pcm->strrot),"SET STRING Error: Invalid rotation value\n");
  }
  gaprntf (2,"SET STRING values:  color = %i  just = %s",pcm->strcol,justs[pcm->strjst]);
  gaprntf (2,"  thickness = %i  rotation = %g\n",pcm->strthk,pcm->strrot);
  return (0);
}

static gaint setstrsiz (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  (void)opt;
  if (!nextdbl(a,&(pcm->strhsz))) return (WRONG);
  if (!maybedbl(a,&(pcm->strvsz),"SET STRSIZ Error:  Invalid vsize value\n")) pcm->strvsz = pcm->strhsz;
  gaprntf (2,"SET STRSIZ values:  hsize = %g  vsize = %g\n",pcm->strhsz,pcm->strvsz);
  return (0);
}

static gaint setannot (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  (void)opt;
  if (!nextint(a,&(pcm->anncol))) return (WRONG);
  pcm->xlcol = pcm->anncol;                         /* the color of the labels, too */
  pcm->ylcol = pcm->anncol;
  maybeint (a,&(pcm->annthk),"SET ANNOT Error: Invalid thickness value\n");
  gaprntf (2,"SET ANNOT values:  Color = %i  Thickness = %i\n",pcm->anncol,pcm->annthk);
  return (0);
}


/* ---- maps ---- */

static gaint setmap (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  (void)opt;
  if (!next(a)) return (WRONG);
  if (is(a,"auto")) pcm->mapcol = -9;
  else {
    if (!isint(a,&(pcm->mapcol))) return (WRONG);
    if (maybeint(a,&(pcm->mapstl),"SET MAP Error: Invalid linestyle value\n"))
      maybeint (a,&(pcm->mapthk),"SET MAP Error: Invalid thickness value\n");
  }
  if (pcm->mapcol<0) gaprnt (2,"SET MAP values:  auto\n");
  else gaprntf (2,"SET MAP values:  color = %i  style = %i  thickness = %i\n",pcm->mapcol,pcm->mapstl,pcm->mapthk);
  return (0);
}

static gaint setmpdset (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
char *names[8],*ch;
gaint n,i;
  (void)opt;
  for (n=0; n<8 && next(a); n++) {
    names[n] = word(a);
    if (names[n]==NULL) break;
    if (strchr(names[n],'/')==NULL) {               /* those of GrADS are in small letters */
      for (ch=names[n]; *ch; ch++) *ch = tolower((unsigned char)*ch);
    }
  }
  if (n==0) return (WRONG);
  for (i=0; i<8; i++) {
    instead (&(pcm->mpdset[i]),i<n ? names[i] : NULL);
    if (i<n) gaprntf (2,"MPDSET file name = %s\n",names[i]);
  }
  return (0);
}

static gaint setmpt (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint first,last,color,style=-999,thick=-999,i;
  (void)opt;
  if (!next(a)) return (WRONG);
  if (is(a,"*")) { first = 0; last = 255; }
  else {
    if (!isint(a,&first)) return (WRONG);
    if (first<0) first = 0;
    if (first>255) first = 255;
    last = first;
  }
  if (!next(a)) return (WRONG);
  if (is(a,"off")) color = -9;
  else {
    if (!isint(a,&color) || !moreints(a,&style,&thick,END)) return (WRONG);
    if (color<-1) color = -1;
    if (style!=-999 && style<1) style = 1;
    if (thick!=-999 && thick<1) thick = 1;
  }
  for (i=first; i<=last; i++) {
    pcm->mpcols[i] = color;
    if (style!=-999) pcm->mpstls[i] = style;
    if (thick!=-999) pcm->mpthks[i] = thick;
  }
  return (0);
}

static gaint setpoli (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint on,i;
  if (!next(a) || !oneof(a,opt->words,&on)) return (WRONG);
  for (i=1; i<3; i++) {
    if (!on) pcm->mpcols[i] = -9;
    else if (pcm->mpcols[i]==-9) pcm->mpcols[i] = -1;
  }
  return (0);
}

static gaint setmpvals (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gadouble v[9];
gaint n;
char *ch=nxtwrd(a->at);
  (void)opt;
  if (ch==NULL) return (WRONG);
  if (cmpwrd(ch,"off")) {
    pcm->mpflg = 0;
    gaprnt (2,"mpvals have been turned off\n");
    return (0);
  }
  n = dbllist(a,v,9);
  if (n<0) return (WRONG);
  memcpy (pcm->mpvals,v,n*sizeof(gadouble));
  pcm->mpflg = n;
  gaprnt (2,"mpvals have been set\n");
  return (0);
}


/* ---- axes and their labels ---- */

/* xlevs and ylevs */

static gaint setlabellevels (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gadouble v[49];
gaint n;
  n = dbllist(a,v,49);
  if (n<0) return (WRONG);
  memcpy (opt->name[0]=='x' ? pcm->xlevs : pcm->ylevs,v,n*sizeof(gadouble));
  if (opt->name[0]=='x') pcm->xlflg = n; else pcm->ylflg = n;
  gaprntf (2,"Number of %s = %i \n",opt->name,n);
  return (0);
}

/* xaxis and yaxis */

static gaint setaxis (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gadouble lo,hi,step=0.0;
gaint x=(opt->name[0]=='x'),ok=1;
  if (!nextdbl(a,&lo) || !nextdbl(a,&hi)) return (WRONG);
  if (next(a) && !isdbl(a,&step)) { ok = 0; step = 0.0; }
  if (x) { pcm->axmin = lo; pcm->axmax = hi; pcm->axint = step; pcm->axflg = 1; }
  else { pcm->aymin = lo; pcm->aymax = hi; pcm->ayint = step; pcm->ayflg = 1; }
  if (!ok) return (WRONG);
  gaprntf (2,"%s labels range %g %g incr %g \n",opt->name,lo,hi,step);
  return (0);
}

/* xlabs and ylabs: texts with | between them */

static gaint setlabels (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
char *labels=NULL,*ch;
gaint n=0,x=(opt->name[0]=='x');
  if (!next(a)) return (WRONG);
  if (!is(a,"off")) {
    labels = text(a,"\n",0);
    if (labels==NULL) return (WRONG);
    n = 1;
    for (ch=labels; *ch; ch++) if (*ch=='|') { *ch = '\0'; n++; }
  }
  instead (x ? &(pcm->xlabs) : &(pcm->ylabs),labels);
  if (x) pcm->ixlabs = n; else pcm->iylabs = n;
  return (0);
}

/* clab, xlab, and ylab: whether there are labels, or their format */

static gaint setlabel (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
char **str,*fmt;
gaint *flag;
  switch (opt->name[0]) {
    case 'c': str = &(pcm->clstr); flag = &(pcm->clab); break;
    case 'x': str = &(pcm->xlstr); flag = &(pcm->xlab); break;
    default:  str = &(pcm->ylstr); flag = &(pcm->ylab);
  }
  if (!next(a)) return (WRONG);
  if (oneof(a,opt->words,flag)) return (0);
  if (is(a,"auto")) {
    instead (str,NULL);
    return (0);
  }
  fmt = format(a->com+(a->at-a->cmd),"\n");
  if (fmt==NULL) return (WRONG);
  instead (str,fmt);
  gaprntf (2,"Substitution string is: %.*s\n",(gaint)strcspn(a->at,"\n"),a->com+(a->at-a->cmd));
  return (0);
}

/* xlopts, ylopts, and clopts */

static gaint setlabelopts (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint *color,*thick,c,t;
gadouble *size,s;
char kind=opt->name[0];
  switch (kind) {
    case 'c': color = &(pcm->clcol); thick = &(pcm->clthck); size = &(pcm->clsiz); break;
    case 'x': color = &(pcm->xlcol); thick = &(pcm->xlthck); size = &(pcm->xlsiz); break;
    default:  color = &(pcm->ylcol); thick = &(pcm->ylthck); size = &(pcm->ylsiz);
  }
  c = *color;
  t = *thick;
  s = *size;
  if (!nextint(a,&c)) return (WRONG);
  if (next(a)) {
    if (!isint(a,&t)) return (WRONG);
    if (next(a) && !isdbl(a,&s)) return (WRONG);
  }
  *color = c;
  *thick = t;
  *size = s;
  if (kind=='c') gaprntf (2,"SET CLOPTS values:  Color = %i Thickness = %i Size = %g\n",c,t,s);
  else gaprntf (2,"SET %cLOPTS values:  Color = %i  Thickness = %i  Size = %g \n",toupper(kind),c,t,s);
  return (0);
}

static gaint setxlpos (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  if (!nextdbl(a,&(pcm->xlpos))) return (WRONG);
  if (next(a)) oneof (a,opt->words,&(pcm->xlside));
  gaprntf (2,"SET XLPOS values:  Offset = %g  Side = %s\n",pcm->xlpos,pcm->xlside ? "Top" : "Bottom");
  return (0);
}

static gaint setylpos (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  if (!nextdbl(a,&(pcm->ylpos))) return (WRONG);
  pcm->ylpflg = 1;
  if (next(a)) oneof (a,opt->words,&(pcm->ylside));
  gaprntf (2,"SET YLPOS values:  Offset = %g  Side = %s\n",pcm->ylpos,pcm->ylside ? "Right" : "Left");
  return (0);
}

/* axlim, which was vrange */

static gaint setaxlim (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gadouble lo,hi;
  (void)opt;
  if (!next(a)) return (WRONG);
  if (is(a,"auto")) {
    pcm->aflag = 0;
    return (0);
  }
  if (!isdbl(a,&lo) || !nextdbl(a,&hi)) return (WRONG);
  pcm->rmin = lo;
  pcm->rmax = hi;
  pcm->aflag = -1;
  gaprntf (2,"1-D axis limits set: %g to %g \n",lo,hi);
  return (0);
}

static gaint setvrange2 (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gadouble lo,hi;
  (void)opt;
  if (!nextdbl(a,&lo) || !nextdbl(a,&hi)) return (WRONG);
  pcm->rmin2 = lo;
  pcm->rmax2 = hi;
  pcm->aflag2 = -1;
  gaprntf (2,"Scatter Y axis limits set: %g to %g \n",lo,hi);
  return (0);
}


/* ---- contours and shades ---- */

static gaint setcint (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gadouble step;
  (void)opt;
  if (!nextdbl(a,&step)) return (WRONG);
  if (step<=0) {
    gaprnt (0,"SET Error: cint must be greater than 0.0\n");
    return (0);
  }
  pcm->cint = step;
  gaprntf (2,"cint = %g \n",pcm->cint);
  return (0);
}

static gaint setclevs (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gadouble v[254];
gaint n,i;
  (void)opt;
  n = dbllist(a,v,254);
  if (n<0) return (WRONG);
  memcpy (pcm->clevs,v,n*sizeof(gadouble));
  pcm->cflag = n;
  gaprntf (2,"Number of clevs = %i \n",n);
  for (i=1; i<n; i++) {
    if (v[i]<=v[i-1]) {
      gaprnt (1,"Warning: Contour levels are not strictly increasing\n");
      gaprnt (1,"         This may lead to errors or undesired results\n");
    }
  }
  return (0);
}

static gaint setccols (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint v[255],n;
  (void)opt;
  n = intlist(a,v,255);
  if (n<0) return (WRONG);
  memcpy (pcm->ccols,v,n*sizeof(gaint));
  pcm->ccflg = n;
  gaprntf (2,"Number of ccols = %i\n",n);
  if (pcm->cflag==0) gaprnt (2,"ccols won't take effect unless clevs are set.\n");
  return (0);
}

static gaint setrbcols (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint v[255],n=0;
char *ch=nxtwrd(a->at);
  (void)opt;
  if (ch!=NULL && !cmpwrd(ch,"auto")) n = intlist(a,v,255);
  if (n<0) return (WRONG);
  memcpy (pcm->rbcols,v,n*sizeof(gaint));
  pcm->rbflg = n;
  if (n==0) gaprnt (2,"Rainbow colors set to auto\n");
  else gaprntf (2,"Number of rainbow colors = %i\n",n);
  return (0);
}

static gaint setrbrange (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gadouble lo,hi;
  (void)opt;
  if (!nextdbl(a,&lo) || !nextdbl(a,&hi) || lo>=hi) return (WRONG);
  pcm->rainmn = lo;
  pcm->rainmx = hi;
  return (0);
}

static gaint setfgvals (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint v[96],n,i;
  (void)opt;
  n = intlist(a,v,96);
  if (n<0 || n%2) return (WRONG);
  for (i=0; i<n/2; i++) {
    pcm->fgvals[i] = v[2*i];
    pcm->fgcols[i] = v[2*i+1];
  }
  pcm->fgcnt = n/2;
  gaprnt (2,"fgvals set\n");
  return (0);
}

static gaint setblack (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gadouble lo,hi;
  (void)opt;
  if (!next(a)) return (WRONG);
  if (is(a,"off")) {
    pcm->blkflg = 0;
    return (0);
  }
  if (!isdbl(a,&lo) || !nextdbl(a,&hi)) return (WRONG);
  pcm->blkmin = lo;
  pcm->blkmax = hi;
  pcm->blkflg = 1;
  return (0);
}

static gaint setclskip (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint skip;
gadouble least;
  (void)opt;
  if (!nextint(a,&skip) || skip<1) return (WRONG);
  if (next(a)) {
    if (!isdbl(a,&least)) return (WRONG);
    gxclmn (least);
  }
  pcm->clskip = skip;
  return (0);
}

static gaint setccolor (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint color;
  (void)opt;
  if (!next(a)) return (WRONG);
  if (oneof(a,"revrain=-2 rainbow",&color)) {
    gaprntf (2,"ccolor = %srainbow \n",color==-2 ? "reverse " : "");
  }
  else {
    if (!isint(a,&color)) return (WRONG);
    gaprntf (2,"ccolor = %i \n",color);
  }
  pcm->ccolor = color;
  return (0);
}

static gaint setcstyle (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  (void)opt;
  if (!nextint(a,&(pcm->cstyle))) return (WRONG);
  if (pcm->cstyle==0) gaprnt (2,"WARNING: cstyle=0; no lines will be plotted; try using 1 instead\n");
  else gaprntf (2,"cstyle = %i \n",pcm->cstyle);
  return (0);
}


/* ---- what is drawn, and how ---- */

/* What set gxout makes of the kinds of output for data of each shape: in
   general, for lines, lines of two results, grids, grids of two results,
   stations, and time series of stations.  -1 leaves one as it is. */

static const struct {
  const char *name;
  gaint any,line,line2,grid,grid2,stn,series;
} outputs[] = {
  {"contour",  0,-1,-1, 1,-1,-1,-1},
  {"shaded",   0,-1,-1,16,-1,-1,-1},
  {"shade1",   0,-1,-1, 2,-1,-1,-1},
  {"shade2",   0,-1,-1,16,-1,-1,-1},
  {"shade2b",  0,-1,-1,17,-1,-1,-1},
  {"grid",     0,-1,-1, 3, 3,-1,-1},
  {"vector",   0,-1, 1,-1, 4, 6,-1},
  {"scatter",  0,-1,-1,-1, 5,-1,-1},
  {"fgrid",    0,-1,-1, 6,-1,-1,-1},
  {"fwrite",   0,-1,-1, 7,-1,-1,-1},
  {"stream",   0,-1,-1,-1, 8,-1,-1},
  {"grfill",   0,-1,-1,10,-1,-1,-1},
  {"geotiff",  0,-1,-1,12,-1,-1,-1},
  {"kml",      0,-1,-1,13,-1,-1,-1},
  {"imap",     0,-1,-1,14,-1,-1,-1},
  {"shp",      0,-1,-1,15,-1, 9,-1},
  {"value",    0,-1,-1,-1,-1, 1,-1},
  {"barb",     0,-1, 2,-1, 9, 2,-1},
  {"findstn",  0,-1,-1,-1,-1, 3,-1},
  {"model",    0,-1,-1,-1,-1, 4,-1},
  {"wxsym",    0,-1,-1,-1,-1, 5,-1},
  {"stnmark",  0,-1,-1,-1,-1, 7,-1},
  {"stnwrt",   0,-1,-1,-1,-1, 8,-1},           /* undocumented */
  {"line",     0, 1,-1,-1,-1,-1, 0},
  {"bar",      0, 2,-1,-1,-1,-1,-1},
  {"errbar",   0, 3,-1,-1,-1,-1,-1},
  {"linefill", 0, 4,-1,-1,-1,-1,-1},
  {"stat",     1,-1,-1,-1,-1,-1,-1},
  {"print",    2,-1,-1,-1,-1,-1,-1},
  {"writegds", 3,-1,-1,-1,-1,-1,-1},           /* only for internal use */
  {"tserwx",   0,-1,-1,-1,-1,-1, 1},
  {"tserbarb", 0,-1,-1,-1,-1,-1, 2},
  {NULL,       0, 0, 0, 0, 0, 0, 0}
};

static gaint setgxout (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint i;
  (void)opt;
  if (!next(a)) return (WRONG);
  for (i=0; outputs[i].name; i++) if (is(a,outputs[i].name)) break;
  if (outputs[i].name==NULL) return (WRONG);
#if GEOTIFF!=1
  if (is(a,"geotiff")) {
    gaprnt (0,"Creating GeoTIFF files is not supported in this build\n");
    return (WRONG);
  }
#endif
#if USESHP!=1
  if (is(a,"shp")) {
    gaprnt (0,"Creating shapefiles is not supported in this build\n");
    return (WRONG);
  }
#endif
  pcm->gout0 = outputs[i].any;
  if (outputs[i].line>=0)   pcm->gout1 = outputs[i].line;
  if (outputs[i].line2>=0)  pcm->gout1a = outputs[i].line2;
  if (outputs[i].grid>=0)   pcm->gout2a = outputs[i].grid;
  if (outputs[i].grid2>=0)  pcm->gout2b = outputs[i].grid2;
  if (outputs[i].stn>=0)    pcm->goutstn = outputs[i].stn;
  if (outputs[i].series>=0) pcm->tser = outputs[i].series;
  return (0);
}

static gaint setarrscl (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gadouble size,value=-999.0;
  (void)opt;
  if (!nextdbl(a,&size) || (next(a) && !isdbl(a,&value))) return (WRONG);
  pcm->arrsiz = size;
  pcm->arrmag = value;
  pcm->arrflg = 1;
  return (0);
}

static gaint setstrmopts (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gadouble v;
gaint type;
  (void)opt;
  if (!nextint(a,&(pcm->strmden))) return (WRONG);
  if (next(a)) {
    if (!isdbl(a,&v)) return (WRONG);
    if (v>0.001) pcm->strmarrd = v;
    if (next(a)) {
      if (!isdbl(a,&v)) return (WRONG);
      if (v>=0.0) pcm->strmarrsz = v;
      if (next(a)) {
        if (!isint(a,&type)) return (WRONG);
        if (type>0 && type<3) pcm->strmarrt = type;
      }
    }
  }
  gaprntf (2,"Streamline options set to: Density %i Spacing %g Size %g Type %i\n",
           pcm->strmden,pcm->strmarrd,pcm->strmarrsz,pcm->strmarrt);
  return (0);
}

static gaint setbarbase (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  if (!next(a)) return (WRONG);
  if (oneof(a,opt->words,&(pcm->barflg))) return (0);
  if (!isdbl(a,&(pcm->barbase))) return (WRONG);
  pcm->barflg = 1;
  return (0);
}

static gaint setbargap (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint gap;
  (void)opt;
  if (!nextint(a,&gap)) return (WRONG);
  if (gap<0 || gap>100) {
    gaprnt (0,"SET BARGAP Error: gap must be 0 to 99\n");
    return (1);
  }
  pcm->bargap = gap;
  return (0);
}

static gaint setmdlopts (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint blank=pcm->mdlblnk,dig3=pcm->mdldig3;
  (void)opt;
  while (next(a)) {
    if (!oneof(a,"noblank blank",&blank) && !oneof(a,"nodig3 dig3",&dig3)) return (WRONG);
  }
  pcm->mdlblnk = blank;
  pcm->mdldig3 = dig3;
  return (0);
}

static gaint setdignum (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint n;
  (void)opt;
  if (!nextint(a,&n)) return (WRONG);
  if (n<0 || n>8) {
    gaprnt (0,"Invalid dignum value:  must be 0 to 8\n");
    return (0);
  }
  pcm->dignum = n;
  gaprntf (2,"dignum = %i \n",pcm->dignum);
  return (0);
}

static gaint setwxcols (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint v[5],i;
  (void)opt;
  for (i=0; i<5; i++) if (!nextint(a,v+i)) return (WRONG);
  memcpy (pcm->wxcols,v,sizeof(v));
  gaprnt (2,"New WXCOLS have been set\n");
  return (0);
}

static gaint setlfcols (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint above,below;
  (void)opt;
  if (!nextint(a,&above) || !nextint(a,&below)) return (WRONG);
  pcm->lfc1 = above;
  pcm->lfc2 = below;
  gaprntf (2,"LineFill Colors: Above = %i  Below = %i\n",above,below);
  return (0);
}

static gaint setshpopts (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  (void)opt;
  if (!nextint(a,&(pcm->fillpoly))) return (WRONG);
  if (maybeint(a,&(pcm->marktype),"SET SHPOPTS Error: Invalid mark type\n"))
    maybedbl (a,&(pcm->marksize),"SET SHPOPTS Error: Invalid mark size\n");
  gaprntf (2,"SET SHPOPTS values:  polygon fill color = %i  ",pcm->fillpoly);
  gaprntf (2,"mark type = %i  ",pcm->marktype);
  gaprntf (2,"mark size = %g \n",pcm->marksize);
  return (0);
}

static gaint setprnopts (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
char *fmt;
  (void)opt;
  if (!next(a)) return (WRONG);
  fmt = format(a->com+(a->at-a->cmd),WORDEND);
  if (fmt==NULL) return (WRONG);
  instead (&(pcm->prstr),fmt);
  if (!moreints(a,&(pcm->prlnum),&(pcm->prbnum),END)) return (WRONG);
  if (next(a)) pcm->prudef = (*(a->at)=='u');
  return (0);
}


/* ---- widgets ---- */

static gaint setrband (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint number,button=-1,kind;
gadouble v[4];
  (void)opt; (void)pcm;
  if (!nextint(a,&number) || !next(a)) return (WRONG);
  if (*(a->at)=='m' && *(a->at+1)=='b') {
    if (intprs(a->at+2,&button)==NULL || !next(a)) return (WRONG);
    if (button>3) button = 3;
  }
  if (!oneof(a,"box=1 line",&kind) || !fourdbls(a,v)) return (WRONG);
  dsubs->gxdrbb (number,kind,v[0],v[1],v[2],v[3],button);
  return (0);
}

/* A color that is not given is that of the same part of the button before */

static gaint setbutton (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint v,n;
  (void)opt;
  for (n=0; n<9 && next(a); n++) {
    if (!isint(a,&v)) return (WRONG);
    switch (n) {
      case 0: pcm->btnfc = pcm->btnftc = v; break;
      case 1: pcm->btnbc = pcm->btnbtc = v; break;
      case 2: pcm->btnoc = pcm->btnoc2 = pcm->btnotc = pcm->btnotc2 = v; break;
      case 3: pcm->btnoc2 = pcm->btnotc2 = v; break;
      case 4: pcm->btnftc = v; break;
      case 5: pcm->btnbtc = v; break;
      case 6: pcm->btnotc = pcm->btnotc2 = v; break;
      case 7: pcm->btnotc2 = v; break;
      case 8: pcm->btnthk = v; break;
    }
  }
  if (n==0) return (WRONG);
  gaprntf (2,"SET BUTTON values:  Fc, Bc, Oc, Oc2 = %i %i %i %i ",pcm->btnfc,pcm->btnbc,pcm->btnoc,pcm->btnoc2);
  gaprntf (2,"Thick = %i\n",pcm->btnthk);
  return (0);
}

static gaint setdropmenu (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint v[15],n;
  (void)opt;
  n = intlist(a,v,15);
  if (n<1) return (WRONG);
  memcpy (pcm->drvals,v,n*sizeof(gaint));
  return (0);
}

static gaint setdialog (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint *to[5],n;
  (void)opt;
  to[0] = &(pcm->dlgpc);
  to[1] = &(pcm->dlgfc);
  to[2] = &(pcm->dlgbc);
  to[3] = &(pcm->dlgoc);
  to[4] = &(pcm->dlgth);
  for (n=0; n<5 && next(a); n++) if (!isint(a,to[n])) return (WRONG);
  if (n==0) return (WRONG);
  if (n==5) {
    if (!next(a)) pcm->dlgnu = 0;
    else if (is(a,"n") || is(a,"numeric")) pcm->dlgnu = 1;
  }
  gaprntf (2,"SET DIALOG values:  Pc, Fc, Bc, Oc = %i %i %i %i ",pcm->dlgpc,pcm->dlgfc,pcm->dlgbc,pcm->dlgoc);
  gaprntf (2,pcm->dlgnu ? "Thick = %i Args = numeric\n " : "Thick = %i\n",pcm->dlgth);
  return (0);
}


/* ---- files that are written ---- */

static gaint setwritegds (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
struct gawgds *wgds=pcm->wgds;
char *options=NULL,*name;
  (void)opt;
  if (!next(a)) return (WRONG);
  if (*(a->at)=='-' && (options=word(a))==NULL) return (WRONG);
  name = next(a) ? word(a) : NULL;
  if (name==NULL) {
    if (options) gree(options,"settext");
    return (WRONG);
  }
  if (options) instead (&(wgds->opts),options);
  instead (&(wgds->fname),name);
  gaprntf (2,"WRITEGDS file name = %s",name);
  if (wgds->opts) gaprntf (2,"  Opts = %s",wgds->opts);
  gaprnt (2,"\n");
  return (0);
}

/* The exact fwrite, for the scaling of grids with a high resolution */

static gaint setfwex (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  (void)opt; (void)a;
  pcm->fwexflg = 1;
  return (0);
}

static gaint setfwrite (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint order=pcm->fwenflg,form=pcm->fwsqflg,append=pcm->fwappend,exact;
char *name;
  (void)opt;
  if (pcm->ffile) {
    gaprnt (0,"SET FWrite Error:  fwrite file is open\n");
    gaprnt (0,"Use DISABLE FWRITE command to close file\n");
    return (0);
  }
  if (!next(a)) return (WRONG);
  while (oneof(a,"-le -be",&order) || oneof(a,"-st -sq",&form) || oneof(a,"-cl -ap",&append) || oneof(a,"-ex",&exact)) {
    if (!next(a)) return (WRONG);
  }
  name = word(a);
  if (name==NULL) return (WRONG);
  pcm->fwenflg = order;
  pcm->fwsqflg = form;
  pcm->fwappend = append;
  instead (&(pcm->fwname),name);
  gaprntf (2,"FWrite file name = %s\n",name);
  gaprntf (2,"FWwrite byte order is %s; format is %s\n",order ? "big_endian" : "little_endian",form==1 ? "sequential" : "stream");
  gaprnt (2,append ? "Fwrite appending to an existing file\n" : "Fwrite replacing an existing file\n");
  return (0);
}

static gaint setshp (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
#if USESHP==1
static const char *kinds[] = {"point","line","polygon"};
gaint type=pcm->shptype,len=pcm->dblen,prec=pcm->dbprec;
char *name;
  (void)opt;
  if (!next(a)) return (WRONG);
  while (oneof(a,"-pt=1 -point=1 -ln=2 -line=2 -poly=3",&type) || is(a,"-fmt")) {
    if (is(a,"-fmt") && (!nextint(a,&len) || !nextint(a,&prec))) return (WRONG);
    if (!next(a)) return (WRONG);
  }
  name = word(a);
  if (name==NULL) return (WRONG);
  pcm->shptype = type;
  pcm->dblen = len;
  pcm->dbprec = prec;
  instead (&(pcm->shpfname),name);
  gaprntf (2,"Shapefile output file name root: %s\n",name);
  if (type>=1 && type<=3) gaprntf (2,"Shapefile output type: %s\n",kinds[type-1]);
  gaprntf (2,"Shapefile format string is %%%d.%df\n",len,prec);
  return (0);
#else
  (void)opt; (void)a; (void)pcm;
  gaprnt (0,"Error: This version of GrADS does not support shapefile output\n");
  return (1);
#endif
}

static gaint setkml (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint kind=1;                                      /* 1: an image, 2: contour lines, 3: polygons */
char *name,*image=NULL;
size_t len;
  (void)opt;
  if (!next(a)) return (WRONG);
  while (oneof(a,"-img=1 -image=1 -ln=2 -line=2 -poly=3",&kind)) if (!next(a)) return (WRONG);
#if GEOTIFF!=1
  if (kind==1) {
    gaprnt (0,"Error: Creating TIFF images for KML output is not supported in this build.\n");
    gaprnt (0,"  Try the \'-line\' option with \'set kml\' to output contour lines in KML format instead\n");
    return (1);
  }
#endif
  name = filename(a,".kml");
  if (name==NULL) return (WRONG);
  if (kind==1) {                                   /* that is in a second file */
    len = strlen(name);
    image = (char *)galloc(len+1,"settext");
    if (image==NULL) {
      gaprnt (0,"Memory allocation error for KML image file name\n");
      gree (name,"settext");
      return (WRONG);
    }
    strcpy (image,name);
    strcpy (image+len-4,".tif");
  }
  pcm->kmlflg = kind;
  instead (&(pcm->kmlname),name);
  if (kind==1) {
    instead (&(pcm->tifname),image);
    gaprnt (2,"KML output file names: \n");
    gaprntf (2,"%s (TIFF image) \n",image);
    gaprntf (2,"%s (KML text file) \n",name);
    gaprnt (2,"KML output type: image\n");
  } else {
    gaprnt (2,"KML output file name: \n");
    gaprntf (2,"%s (KML text file)\n",name);
    gaprntf (2,"KML output type: %s\n",kind==2 ? "contour lines" : "polygons");
  }
  return (0);
}

static gaint setgeotiff (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
#if GEOTIFF==1
gaint kind=1;                                      /* 1: 4 bytes, 2: 8 bytes for each value */
char *name;
  (void)opt;
  if (!next(a)) return (WRONG);
  while (oneof(a,"-flt=1 -dbl=2",&kind)) if (!next(a)) return (WRONG);
  name = filename(a,".tif");
  if (name==NULL) return (WRONG);
  pcm->gtifflg = kind;
  instead (&(pcm->gtifname),name);
  gaprntf (2,"GeoTIFF file name = %s\n",name);
  gaprnt (2,kind==1 ? "GeoTIFF format is float  \n" : "GeoTIFF format is double \n");
  return (0);
#else
  (void)opt; (void)a; (void)pcm;
  gaprnt (0,"Error: This version of GrADS does not support GeoTIFF output\n");
  return (1);
#endif
}

static gaint setsdfwrite (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
static const char *dims[] = {"the same number of dimensions as the defined variable",
  "3 dimensions: lon, lat, and lev","3 dimensions: lon, lat, and time","4 dimensions: lon, lat, lev, and time",
  "4 dimensions: lon, lat, time, and ens","5 dimensions: lon, lat, lev, time, and ens"};
static const char *records[] = {"not have a record dimension","have 1 record dimension: time",
  "have 1 record dimension: ens","have 2 record dimensions: time and ens"};
gaint pad=0,times=0,members=0,record;              /* these begin anew with each command */
gaint prec=pcm->sdfprec,type=pcm->sdfwtype,zip=pcm->sdfzip,chunk=pcm->sdfchunk;
char *name;
  (void)opt;
  if (!next(a)) return (WRONG);
  while (oneof(a,"-3dz=1 -3dt=2 -4d=3 -4de=4 -5d=5",&pad) || oneof(a,"-dbl=8 -flt=4",&prec) ||
         oneof(a,"-nc3=1 -nc4=2",&type) || oneof(a,"-rt=1",&times) || oneof(a,"-re=2",&members) ||
         oneof(a,"-zip=1",&zip) || oneof(a,"-chunk=1",&chunk)) {
    if (!next(a)) return (WRONG);
  }
  record = times+members;
#if HAVENETCDF4 != 1
  if (type==2) {
    gaprnt (2,"Warning: This build is not enabled to write netCDF-4 format\n");
    gaprnt (2,"         sdfwrite output will be netCDF classic format instead\n");
    if (chunk==1) gaprnt (2,"         without chunking\n");
    if (zip==1) gaprnt (2,"         without compression\n");
    type = 1;
    chunk = zip = 0;
  }
#endif
  if (record==3 && type==1) {
    gaprnt (0,"Only one record dimension is allowed with netCDF classic format. \n");
    gaprnt (0,"  Use the \"-nc4\" option to enable multiple record dimensions. \n");
    return (WRONG);
  }
  if (zip) {
    if (type==1) {
      gaprnt (0,"Compression is not available with netCDF classic format. \n");
      gaprnt (0,"  Use the \"-nc4\" option to enable compression or \n");
      gaprnt (0,"  reset the compression option with \"clear sdfwrite\". \n");
      return (WRONG);
    }
    type = 2;
    chunk = 1;
  }
  name = word(a);
  if (name==NULL) return (WRONG);
  pcm->sdfwpad = pad;
  pcm->sdfrecdim = record;
  pcm->sdfprec = prec;
  pcm->sdfwtype = type;
  pcm->sdfzip = zip;
  pcm->sdfchunk = chunk;
  instead (&(pcm->sdfwname),name);
  gaprntf (2,"SDFWrite file name = %s\n",name);
  gaprnt (2,"SDFWrite will replace an existing file\n");
  gaprntf (2,"SDFwrite file will have %s\n",dims[pad]);
  gaprntf (2,"SDFwrite file will %s\n",records[record]);
  return (0);
}

/* Both take the rest of the command as it was given */

static gaint setsdfattr (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
struct gaattr *attr,**last;
  (void)opt;
  if (!next(a)) return (WRONG);
  attr = parseattr(a->com+(a->at-a->cmd));
  if (attr==NULL) return (WRONG);
  for (last=&(pcm->attr); *last; last=&((*last)->next));
  *last = attr;
  return (0);
}

#if USESHP==1
static gaint setshpattr (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
struct dbfld *field,**last;
  (void)opt;
  if (!next(a)) return (WRONG);
  field = parsedbfld(a->com+(a->at-a->cmd));
  if (field==NULL) return (WRONG);
  for (last=&(pcm->dbfld); *last; last=&((*last)->next));
  *last = field;
  return (0);
}
#endif

#if HAVENETCDF4 == 1
static gaint setchunksize (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  (void)opt;
  if (!nextint(a,&(pcm->xchunk))) return (WRONG);
  return (moreints(a,&(pcm->ychunk),&(pcm->zchunk),&(pcm->tchunk),&(pcm->echunk),END) ? 0 : WRONG);
}
#endif


/* ---- files that are read ---- */

static gaint setcachefactor (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint factor;
  (void)opt;
  if (!nextint(a,&factor)) return (WRONG);
  pcm->cachesf = (long)factor;
  setcachesf (pcm->cachesf);                       /* in gaio.c */
  gaprntf (2,"Global cache scale factor is %ld\n",pcm->cachesf);
  return (0);
}

/* An open file by its number, or NULL */

static struct gafile *openfile (struct gacmn *pcm, gaint number) {
struct gafile *pfi=pcm->pfi1;
  if (number<1) return (NULL);
  while (pfi!=NULL && --number>0) pfi = pfi->pforw;
  return (pfi);
}

static gaint setdfile (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
struct gafile *pfi;
gaint number;
  (void)opt;
  if (pcm->pfid==NULL) return (NOFILE);
  if (!nextint(a,&number)) return (WRONG);
  pfi = openfile(pcm,number);
  if (pfi==NULL) {
    gaprntf (0,"SET DFILE error:  file %i not open\n",number);
    return (1);
  }
  gaprntf (2,"Default file set to: %s \n",pfi->name);
  pcm->pfid = pfi;
  pcm->dfnum = number;
  return (0);
}

static gaint setmisswarn (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
struct gafile *pfi;
gaint on,number;
  if (!next(a) || !oneof(a,opt->words,&on) || !nextint(a,&number)) return (WRONG);
  if (pcm->pfid==NULL) {
    gaprnt (0,"SET MISSWARN error:  no open files\n");
    return (1);
  }
  pfi = openfile(pcm,number);
  if (pfi==NULL) {
    gaprntf (0,"SET MISSWARN error:  file %i not open\n",number);
    return (1);
  }
  pfi->errflg = on;
  return (0);
}

/* The value that is printed or written for what is missing.  A mistake is only
   warned of. */

static gaint setundef (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
struct gafile *pfi;
gaint number;
  (void)opt;
  if (!next(a)) gaprnt (2,"Warning: SET UNDEF argument is missing; output undef value is unchanged.\n");
  else if (is(a,"file")) {
    if (!next(a)) gaprnt (2,"Warning: SET UNDEF FILE argument is missing; output undef value is unchanged.\n");
    else if (!isint(a,&number))
      gaprnt (2,"Warning: SET UNDEF FILE argument is invalid; output undef value is unchanged.\n");
    else if ((pfi=openfile(pcm,number))==NULL)
      gaprntf (2,"Warning: SET UNDEF FILE -- file %d not open, output undef value is unchanged.\n",number);
    else {
      pcm->undef = pfi->undef;
      gaprntf (2,"Output undef value copied from file %d : %s \n",number,pfi->dnam);
    }
  }
  else if (is(a,"dfile")) {
    pfi = openfile(pcm,pcm->dfnum);
    if (pfi==NULL) {
      gaprntf (2,"Warning: SET UNDEF DFILE -- default file %i not open, output undef value is unchanged\n",pcm->dfnum);
    } else {
      pcm->undef = pfi->undef;
      gaprntf (2,"Output undef value copied from default file %d : %s \n",pcm->dfnum,pfi->dnam);
    }
  }
  else if (!isdbl(a,&(pcm->undef)))
    gaprnt (2,"Warning: SET UNDEF argument is invalid, output undef value is unchanged\n");
  gaprntf (2,"Output undef value is set to %12f \n",pcm->undef);
  return (0);
}


/* ---- dimensions ---- */

/* SET endpoints are blank-delimited. Keep index arithmetic separate from
   gaexpr: it must not read data, change the environment, or reserve names. */
struct gadimexpr {
  const char *p, *end;
  gaint last, axis, depth;
};

static gaint gadimsum (struct gadimexpr *, gadouble *);

static gaint gadimatom (struct gadimexpr *expr, gadouble *value) {
  const char *start;
  char *end;
  int sign;
  if (expr->p==expr->end || expr->depth>=64) return 1;
  if (*expr->p=='+' || *expr->p=='-') {
    sign=*expr->p++=='-' ? -1 : 1;
    expr->depth++;
    if (gadimatom(expr,value)) return 1;
    expr->depth--;
    *value*=sign;
  } else if (*expr->p=='(') {
    expr->p++; expr->depth++;
    if (gadimsum(expr,value) || expr->p==expr->end || *expr->p!=')') return 1;
    expr->p++; expr->depth--;
  } else if ((*expr->p>='0' && *expr->p<='9') || *expr->p=='.') {
    *value=strtod(expr->p,&end);
    if (end==expr->p || end>expr->end) return 1;
    expr->p=end;
  } else {
    start=expr->p;
    while (expr->p<expr->end && isalpha((unsigned char)*expr->p)) expr->p++;
    if ((expr->p-start==4 && !strncmp(start,"last",4)) ||
        (expr->p-start==2 && start[0]=='n' && start[1]=="xyzte"[expr->axis])) {
      if (expr->last<1) return 1;
      *value=expr->last;
    } else return 1;
  }
  return !isfinite(*value) || *value<INT_MIN || *value>INT_MAX;
}

static gaint gadimterm (struct gadimexpr *expr, gadouble *value) {
  gadouble right;
  char op;
  if (gadimatom(expr,value)) return 1;
  while (expr->p<expr->end && (*expr->p=='*' || *expr->p=='/')) {
    op=*expr->p++;
    if (gadimatom(expr,&right)) return 1;
    if (op=='*') *value*=right;
    else {
      if (!right) return 1;
      *value/=right;
    }
    if (!isfinite(*value) || *value<INT_MIN || *value>INT_MAX) return 1;
  }
  return 0;
}

static gaint gadimsum (struct gadimexpr *expr, gadouble *value) {
  gadouble right;
  char op;
  if (gadimterm(expr,value)) return 1;
  while (expr->p<expr->end && (*expr->p=='+' || *expr->p=='-')) {
    op=*expr->p++;
    if (gadimterm(expr,&right)) return 1;
    *value+=op=='+' ? right : -right;
    if (!isfinite(*value) || *value<INT_MIN || *value>INT_MAX) return 1;
  }
  return 0;
}

static gaint gasetdimvalue (char *cmd, struct gafile *pfi, gaint axis,
                            gaint world, gadouble *value) {
  struct gadimexpr expr;
  char *end=cmd, *pos;
  gadouble result;
  while (*end && !isspace((unsigned char)*end)) end++;
  /* Preserve ordinary numeric coordinates, including fractional indices
     and scientific notation. Round only the final arithmetic result. */
  pos=getdbl(cmd,value);
  if (pos==end && isfinite(*value)) return 0;
  if (world) {
    if (pfi->type!=1 || !pfi->gr2ab[axis] || pfi->dnum[axis]<1) return 1;
    if (cmpwrd("first",cmd)) result=1;
    else if (cmpwrd("last",cmd)) result=pfi->dnum[axis];
    else return 1;
    *value=pfi->gr2ab[axis](pfi->grvals[axis],(gadouble)result);
    return 0;
  }
  expr.p=cmd; expr.end=end; expr.depth=0; expr.axis=axis;
  expr.last=((pfi->type==2 || pfi->type==3) && axis<3) ? 0 : pfi->dnum[axis];
  if (gadimsum(&expr,&result) || expr.p!=end) {
    gaprnt(0,"SET error: Invalid dimension expression; use last or the matching n-axis name, numbers, + - * / and parentheses (no division by zero or overflow)\n");
    return 1;
  }
  /* Match existing single-index SET rounding, including halfway cases. */
  *value=floor(result+0.5);
  return 0;
}

/* One value or two for a dimension.  Returns how many, one if they are the
   same, or 0 if they are not right. */

static gaint range (struct setargs *a, struct gacmn *pcm, gaint dim, gaint world, gadouble *v1, gadouble *v2) {
  if (gasetdimvalue(a->at,pcm->pfid,dim,world,v1)) return (0);
  *v2 = *v1;
  if (!next(a)) return (1);
  if (gasetdimvalue(a->at,pcm->pfid,dim,world,v2) || next(a)) return (0);
  if (dim==4) return (*v1==*v2 ? 1 : 2);
  return (dequal(*v1,*v2,1.0e-8)==0 ? 1 : 2);
}

static void saytimes (const struct gacmn *pcm) {
const struct dt *t1=&(pcm->tmin),*t2=&(pcm->tmax);
  gaprntf (2,"Time values set: %i:%i:%i:%i %i:%i:%i:%i \n",t1->yr,t1->mo,t1->dy,t1->hr,t2->yr,t2->mo,t2->dy,t2->hr);
}

static const char *worlds[] = {"LON","LAT","LEV"};

/* x, y, z, t, and e: in grid coordinates */

static gaint setindex (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
struct gafile *pfi=pcm->pfid;
gaint dim=(gaint)opt->field,n;
gadouble v1,v2;

  if (!next(a)) return (WRONG);
  if (pfi==NULL) return (NOFILE);
  n = range(a,pcm,dim,0,&v1,&v2);
  if (n==0) return (WRONG);
  pcm->vdim[dim] = n-1;

  if (dim==4) {
    pcm->dmin[4] = v1;
    pcm->dmax[4] = v2;
    gaprntf (2,"E set to %g %g \n",v1,v2);
    return (0);
  }

  /* The limits for set fwrite -ex */
  if (pfi->type==1 && n==2 && dim==0) {
    pcm->xexflg = 1;
    pcm->x1ex = (gaint)(v1+0.001);
    pcm->x2ex = (gaint)(v2+0.001);
  }
  if (pfi->type==1 && n==2 && dim==1) {
    pcm->yexflg = 1;
    pcm->y1ex = (gaint)(v1+0.001);
    pcm->y2ex = (gaint)(v2+0.001);
  }

  if (pfi->type==1 && n==1) v1 = floor(v1+0.5);
  if (dim==3) {
    gr2t (pfi->grvals[3],v1,&(pcm->tmin));
    if (n==1) pcm->tmax = pcm->tmin;
    else gr2t (pfi->grvals[3],v2,&(pcm->tmax));
    saytimes (pcm);
    return (0);
  }
  if (pfi->type==1) {
    v1 = pfi->gr2ab[dim](pfi->grvals[dim],v1);
    if (n==2) v2 = pfi->gr2ab[dim](pfi->grvals[dim],v2);
  }
  pcm->dmin[dim] = v1;
  pcm->dmax[dim] = (n==1) ? v1 : v2;
  gaprntf (2,"%s set to %g %g \n",worlds[dim],pcm->dmin[dim],pcm->dmax[dim]);
  return (0);
}

/* lon, lat, and lev: in world coordinates */

static gaint setworld (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
struct gafile *pfi=pcm->pfid;
gaint dim=(gaint)opt->field,n;
gadouble v1,v2;

  if (!next(a)) return (WRONG);
  if (pfi==NULL) return (NOFILE);
  n = range(a,pcm,dim,1,&v1,&v2);
  if (n==0) return (WRONG);
  if (pfi->type==1 && n==1) {                      /* the nearest grid point */
    v1 = floor(pfi->ab2gr[dim](pfi->abvals[dim],v1)+0.5);
    v1 = v2 = pfi->gr2ab[dim](pfi->grvals[dim],v1);
  }
  pcm->dmin[dim] = v1;
  pcm->dmax[dim] = v2;
  pcm->vdim[dim] = n-1;
  gaprntf (2,"%s set to %g %g \n",worlds[dim],v1,v2);
  return (0);
}

static gaint settime (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
struct gafile *pfi=pcm->pfid;
struct dt now=pcm->tmin,t1,t2;
gaint n=1;
  (void)opt;
  if (pfi==NULL) return (NOFILE);
  if (!next(a) || adtprs(a->at,&now,&t1)==NULL) return (WRONG);
  if (next(a)) {
    n = 2;
    if (adtprs(a->at,&now,&t2)==NULL) return (WRONG);
  }
  if (n==1) {                                      /* the nearest time of the file */
    gr2t (pfi->grvals[3],floor(t2gr(pfi->abvals[3],&t1)+0.5),&t1);
    t2 = t1;
  }
  pcm->tmin = t1;
  pcm->tmax = t2;
  pcm->vdim[3] = n-1;
  saytimes (pcm);
  return (0);
}

static gaint setens (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint first,last;
  (void)opt;
  if (pcm->pfid==NULL) return (NOFILE);
  if (!next(a)) return (WRONG);
  first = last = gaensnamed(pcm->pfid,gakeepword(a->at));
  if (next(a)) last = gaensnamed(pcm->pfid,gakeepword(a->at));
  if (first<0 || last<0) return (WRONG);
  pcm->vdim[4] = (first!=last);
  pcm->dmin[4] = first+1;
  pcm->dmax[4] = last+1;
  gaprntf (2,"E set to %g %g \n",pcm->dmin[4],pcm->dmax[4]);
  return (0);
}

static gaint setlooping (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
  if (!next(a) || !oneof(a,opt->words,&(pcm->loopflg))) return (WRONG);
  gaprnt (2,pcm->loopflg ? "Looping is on \n" : "Looping is off \n");
  return (0);
}

static gaint setloopincr (const struct setopt *opt, struct setargs *a, struct gacmn *pcm) {
gaint step;
  (void)opt;
  if (!next(a) || gaposint(a->at,&step)) return (WRONG);
  pcm->loopincr = step;
  gaprntf (2,"Loop increment set to %i\n",step);
  return (0);
}


/* ---- the options ---- */

static const struct setopt options[] = {
  {"annot",      setannot,       0,                 NULL},
  {"antialias",  setantialias,   0,                 "off on"},
  {"arrlab",     setword,        INT(arlflg),       "off on"},
  {"arrowhead",  setdbl,         DBL(ahdsiz),       "Arrowhead"},
  {"arrscl",     setarrscl,      0,                 NULL},
  {"axlim",      setaxlim,       0,                 NULL},
  {"background", setbackground,  0,                 NULL},
  {"barbase",    setbarbase,     0,                 "top=-1 bottom=0"},
  {"barbopts",   setwordonly,    INT(barbolin),     "outline filled"},
  {"bargap",     setbargap,      0,                 NULL},
  {"baropts",    setwordonly,    INT(barolin),      "filled outline"},
  {"black",      setblack,       0,                 NULL},
  {"button",     setbutton,      0,                 NULL},
  {"cachesf",    setcachefactor, 0,                 NULL},
  {"ccolor",     setccolor,      0,                 NULL},
  {"ccols",      setccols,       0,                 NULL},
#if HAVENETCDF4 == 1
  {"chunksize",  setchunksize,   0,                 NULL},
#endif
  {"cint",       setcint,        0,                 NULL},
  {"clab",       setlabel,       0,                 "off on forced masked"},
  {"clevs",      setclevs,       0,                 NULL},
  {"clip",       setclip,        0,                 NULL},
  {"clopts",     setlabelopts,   0,                 NULL},
  {"clskip",     setclskip,      0,                 NULL},
  {"cmark",      setint,         INT(cmark),        "cmark"},
  {"cmax",       setdbl,         DBL(cmax),         "cmax"},
  {"cmin",       setdbl,         DBL(cmin),         "cmin"},
  {"coslat",     setword,        INT(coslat),       "off on"},
  {"csmooth",    setword,        INT(csmth),        "off on linear"},
  {"cstyle",     setcstyle,      0,                 NULL},
  {"cterp",      setword,        INT(cterp),        "off on"},
  {"cthick",     setint,         INT(cthick),       "cthick"},
  {"datawarn",   setword,        INT(dwrnflg),      "off on"},
  {"dbuff",      setdbuff,       0,                 NULL},
  {"defval",     setdefval,      0,                 NULL},
  {"dfile",      setdfile,       0,                 NULL},
  {"dialog",     setdialog,      0,                 NULL},
  {"dignum",     setdignum,      0,                 NULL},
  {"digsiz",     setdbl,         DBL(digsiz),       "digsiz"},
  {"digsize",    setdbl,         DBL(digsiz),       "digsiz"},
  {"display",    setdisplay,     0,                 "black white color grey=2 greyscale=2"},
  {"dropmenu",   setdropmenu,    0,                 NULL},
  {"e",          setindex,       4,                 NULL},
  {"ens",        setens,         0,                 NULL},
  {"fgvals",     setfgvals,      0,                 NULL},
  {"fill",       setfill,        0,                 "off=-2 on open solid dot line"},
  {"font",       setfont,        0,                 NULL},
  {"frame",      setword,        INT(frame),        "off on circle"},
  {"fwex",       setfwex,        0,                 NULL},
  {"fwrite",     setfwrite,      0,                 NULL},
  {"geotiff",    setgeotiff,     0,                 NULL},
  {"grads",      setgrads,       0,                 "off on"},
  {"grid",       setgrid,        0,                 "off on horizontal vertical"},
  {"gridln",     setwordorint,   INT(gridln),       "auto=-9 off=-1"},
  {"gxout",      setgxout,       0,                 NULL},
  {"hempref",    setword,        INT(hemflg),       "auto=-1 nhem shem"},
  {"hershey",    sethershey,     0,                 "on off"},
  {"imprun",     setimprun,      0,                 NULL},
  {"kml",        setkml,         0,                 NULL},
  {"lat",        setworld,       1,                 NULL},
  {"lev",        setworld,       2,                 NULL},
  {"lfcols",     setlfcols,      0,                 NULL},
  {"line",       setline,        0,                 NULL},
  {"log1d",      setword,        INT(log1d),        "off logh logv loglog"},
  {"lon",        setworld,       0,                 NULL},
  {"loopdim",    setword,        INT(loopdim),      "x y z t e"},
  {"loopincr",   setloopincr,    0,                 NULL},
  {"looping",    setlooping,     0,                 "off on"},
  {"lwid",       setlwid,        0,                 NULL},
  {"map",        setmap,         0,                 NULL},
  {"mdlopts",    setmdlopts,     0,                 NULL},
  {"missconn",   setword,        INT(miconn),       "off on"},
  {"misswarn",   setmisswarn,    0,                 "off on"},
  {"mpdraw",     setword,        INT(mpdraw),       "off on"},
  {"mpdset",     setmpdset,      0,                 NULL},
  {"mproj",      setword,        INT(mproj),
                 "off scaled latlon nps sps robinson mollweide orthogr orthographic=7 ortho=7 lambert=13"},
  {"mpt",        setmpt,         0,                 NULL},
  {"mpvals",     setmpvals,      0,                 NULL},
  {"parea",      setparea,       0,                 NULL},
  {"poli",       setpoli,        0,                 "off on"},
  {"prnopts",    setprnopts,     0,                 NULL},
  {"rband",      setrband,       0,                 NULL},
  {"rbcols",     setrbcols,      0,                 NULL},
  {"rbrange",    setrbrange,     0,                 NULL},
  {"rgb",        setrgb,         0,                 NULL},
  {"sdfattr",    setsdfattr,     0,                 NULL},
  {"sdfwrite",   setsdfwrite,    0,                 NULL},
  {"shp",        setshp,         0,                 NULL},
#if USESHP==1
  {"shpattr",    setshpattr,     0,                 NULL},
#endif
  {"shpopts",    setshpopts,     0,                 NULL},
  {"stat",       setword,        INT(statflg),      "off on"},
  {"stid",       setword,        INT(stidflg),      "off on"},
  {"stnprint",   setword,        INT(stnprintflg),  "off on"},
  {"string",     setstring,      0,                 "bl bc br l c r tl tc tr"},
  {"strmden",    setstrmopts,    0,                 NULL},
  {"strmopts",   setstrmopts,    0,                 NULL},
  {"strsiz",     setstrsiz,      0,                 NULL},
  {"t",          setindex,       3,                 NULL},
  {"threads",    setthreads,     0,                 NULL},
  {"tile",       settile,        0,                 NULL},
  {"time",       settime,        0,                 NULL},
  {"timelab",    setword,        INT(timelabflg),   "off on"},
  {"tlsupp",     setwordonly,    INT(tlsupp),       "yr=1 year=1 mo=2 month=2"},
  {"undef",      setundef,       0,                 NULL},
  {"undo",       setundo,        0,                 NULL},
  {"vpage",      setvpage,       0,                 NULL},
  {"vrange",     setaxlim,       0,                 NULL},
  {"vrange2",    setvrange2,     0,                 NULL},
  {"warn",       setwarn,        0,                 "off on"},
  {"writegds",   setwritegds,    0,                 NULL},
  {"wxcols",     setwxcols,      0,                 NULL},
  {"wxopt",      setword,        INT(wxopt),        "wxsym=1 mark char"},
  {"x",          setindex,       0,                 NULL},
  {"xaxis",      setaxis,        0,                 NULL},
  {"xflip",      setword,        INT(xflip),        "off on"},
  {"xlab",       setlabel,       0,                 "off on forced masked"},
  {"xlabs",      setlabels,      0,                 NULL},
  {"xlevs",      setlabellevels, 0,                 NULL},
  {"xlint",      setdbl,         DBL(xlint),        "xlint"},
  {"xlopts",     setlabelopts,   0,                 NULL},
  {"xlpos",      setxlpos,       0,                 "b=0 bottom=0 t=1 top=1"},
  {"xsize",      setxsize,       0,                 NULL},
  {"xyrev",      setword,        INT(rotate),       "off on"},
  {"y",          setindex,       1,                 NULL},
  {"yaxis",      setaxis,        0,                 NULL},
  {"yflip",      setword,        INT(yflip),        "off on"},
  {"ylab",       setlabel,       0,                 "off on forced masked"},
  {"ylabs",      setlabels,      0,                 NULL},
  {"ylevs",      setlabellevels, 0,                 NULL},
  {"ylint",      setdbl,         DBL(ylint),        "ylint"},
  {"ylopts",     setlabelopts,   0,                 NULL},
  {"ylpos",      setylpos,       0,                 "l=0 left=0 r=1 right=1"},
  {"z",          setindex,       2,                 NULL},
  {"zlog",       setword,        INT(zlog),         "off on"},
  {NULL,         NULL,           0,                 NULL}
};

/* Handle set command */

gaint gaset (char *cmd, char *com, struct gacmn *pcm) {
struct setargs args;
const struct setopt *opt;
const char *ch;
gaint rc;

  if (dsubs==NULL) dsubs = getdsubs();  /* get ptrs to the graphics display functions */
  if (psubs==NULL) psubs = getpsubs();  /* get ptrs to the graphics printing functions */

  args.cmd = cmd;
  args.com = com;
  args.at = cmd;
  if (!next(&args)) {
    gaprnt (0,"SET error:  missing operand\n");
    return (1);
  }
  for (opt=options; opt->name; opt++) if (is(&args,opt->name)) break;
  if (opt->name==NULL) {
    gaprnt (0,"SET error: Invalid operand\n");
    gaprntf (0,"  Operand = %s\n",args.at);
    return (1);
  }

  rc = opt->set(opt,&args,pcm);
  if (rc==NOFILE) {
    gaprnt (0,"SET Error:  No files open yet\n");
    return (1);
  }
  if (rc!=WRONG) return (rc);
  gaprnt (0,"SET error:  Missing or invalid arguments for ");
  for (ch=opt->name; *ch; ch++) gaprntf (0,"%c",toupper((unsigned char)*ch));
  gaprnt (0," option\n");
  return (1);
}
