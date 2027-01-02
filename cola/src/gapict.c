/* Added in 2026: the commands behind the picture. GPLv2; see COPYING.

   "q commands" lists the fewest commands that draw the picture on the
   screen, and "gxprint name.gs" writes them as a script. Three parts:

   The record. gacmd reports each command here before and after it runs,
   those of scripts too. Kept are the ones that can matter to a picture:
   files opened, variables defined, settings, and what was drawn. A setting
   is in effect as long as the bytes it changed in struct gacmn are still
   what it made them: that covers a later setting of the same thing, what a
   display or a clear resets, and what undo and cc bring back, without a
   rule for each option. The table opts holds the exceptions. Each command
   that draws notes which settings, files and variables it was drawn with.
   What no picture that can still be seen (or come back by undo) needs is
   forgotten.

   The list. The commands that drew what is in the picture now, and what
   those were drawn with. A helper script that only sets and draws, such as
   cbarn, stays one command, as does any script that came with GrADS. Other
   scripts are given by the commands they ran.

   The trials. A list made that way draws the picture but still has settings
   that made no difference, so GrADS starts itself again, headless, to draw
   the picture with one command left out at a time, and compares the result
   with the original line by line (gxhwalk). What can go, goes. The picture
   drawn from the final list has been compared as well, so when it is
   reported to be the same, it is. The trials do not read the data and
   calculate again: they are given what the displays had calculated. */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <time.h>
#include <unistd.h>
#include "grads.h"
#include "gx.h"
#include "gaomp.h"
#include "gatime.h"
#include "gapict.h"

#if !defined(_WIN32) && !defined(__GO32__) && !defined(SHRDOBJ)
#define PIC_TRIALS 1
#include <errno.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/resource.h>
#include <sys/wait.h>
#else
#define PIC_TRIALS 0
#endif

/* ---- what is kept ---- */

enum { PIC_SET=1, PIC_OPEN, PIC_CLOSE, PIC_DEFINE, PIC_COLL, PIC_DROP, PIC_DRAW, PIC_PASS };

struct picset {                 /* numbers of commands that something needs */
  gaint refs,n;
  gaint num[1];
};

struct piccall {                /* a script, or an exec file, that was run */
  struct piccall *up;           /* the one that ran it, NULL at the prompt */
  struct piccall *next;         /* the one before it, in the order they ran */
  char *cmd;
  gaint flags;                  /* PIC_... of gapict.h */
  gaint keep;                   /* scratch */
  struct picset *deps;          /* what was in effect when it started */
};

struct picrun { gaint off,len; };

struct picent {
  char *cmd;                    /* the command, as given */
  gaint kind;
  gaint num;                    /* they are numbered in the order given */
  struct piccall *call;         /* the script that gave it, NULL at the prompt */
  gaint gen;                    /* the frame that a clear began, or for PIC_DRAW */
                                /* and PIC_PASS the frame it is in, and how much */
  gadouble words;               /* of the buffer was in use before it */
  gaint how;                    /* PIC_SET: the kind of option, OPT_... */
  gaint value;                  /* and what to compare it with */
  gaint len;                    /* OPT_FLAG: the bytes of the flag, value is where */
  const char *key;              /* option (with number), or name defined; from gakeep */
  gaint ended;                  /* PIC_DEFINE, PIC_COLL: the PIC_DROP (undefine, free) after it */
  gaint nrun;                   /* the bytes of struct gacmn it changed */
  struct picrun *run;
  unsigned char *val;
  struct picset *deps;          /* what it needs itself (define, coll, clear) */
  gaint ngen,*gens;             /* the frames that something drawn with it is in */
  char *data[2];                /* displays, defines: what was calculated (struct piccalc) */
  gaint mark;                   /* scratch */
};

struct piclist { struct picent **e; gaint n,max; };

extern struct gamfcmn mfcmn;            /* the calendar */
static struct piclist all;             /* everything kept, in order */
static struct piclist live;            /* settings in effect, and displays that left
                                          something behind: the plot area, say */
static struct piclist opens;           /* files open */
static struct piclist defs;            /* variables defined, and changes to them */
static struct piclist colls;           /* collections */
static struct piccall *calls=NULL;     /* scripts, the last one first */
static struct piccall *cur=NULL;       /* the script running now */
static struct picset *curset=NULL;     /* what is in effect, for deps */
static gaint picoff=0;                 /* out of memory: no record any more */
static gaint picnum=0;                 /* the last number given */
static gaint leaf=0;                   /* depth inside a command that is one */
static gaint stale=0;                  /* settings may have gone (1), or come back (2) */
static gaint lastreset=0;              /* number of the last reset, or next after reinit */
static gaint lastreinit=0;             /* next number after the last reinit */
static struct piclist aside;           /* copies of settings that "reset settings keep" put */
static gaint isaside=0;                /* aside, until they are back */
static gaint prunenext=1000;
static char *pend=NULL;                /* the command running */
static gadouble pendwords;             /* how much was drawn before it */
static gaint pendgen;                  /* and in which frame */
static gaint replaying=0;                /* this is a trial, */
static gaint storing=0;                  /* and it keeps what it calculates */
static struct gacmn before;            /* the state before it */
static unsigned char claimed[sizeof(struct gacmn)/4+1];   /* by word of four bytes */

/* ---- set options that need more than comparing bytes ---- */

enum { OPT_PLAIN=0,             /* compare the bytes it changed */
       OPT_FLAG,                /* a flag tells whether the rest counts, or several */
       OPT_KEPT,                /* outside struct gacmn; until set again */
       OPT_NUMBER,              /* the same, for each number apart */
       OPT_VPAGE, OPT_FONT, OPT_HERSHEY, OPT_BACK, OPT_MAPS, OPT_LABEL,
       OPT_CLEAR,               /* no option but clear: gives many their defaults */
       OPT_RESET };             /* and reset, which gives them all their defaults */

#define FLAGS(f,l) OPT_FLAG,(gaint)offsetof(struct gacmn,f), \
  (gaint)(offsetof(struct gacmn,l)-offsetof(struct gacmn,f)+sizeof(((struct gacmn *)0)->l))
#define FLAG(f) FLAGS(f,f)
static const struct picopt { const char *name; gaint how,off,len; } opts[] = {
  {"clevs",FLAG(cflag)}, {"ccols",FLAG(ccflg)}, {"black",FLAG(blkflg)}, {"rbrange",FLAGS(rainmn,rainmx)},
  {"arrscl",FLAG(arrflg)}, {"vrange",FLAG(aflag)}, {"vrange2",FLAG(aflag2)},
  {"xaxis",FLAG(axflg)}, {"yaxis",FLAG(ayflg)}, {"xlevs",FLAG(xlflg)}, {"ylevs",FLAG(ylflg)},
  {"ylpos",FLAG(ylpflg)}, {"parea",FLAG(paflg)}, {"mpvals",FLAG(mpflg)}, {"rbcols",FLAG(rbflg)},
  {"fgvals",FLAG(fgcnt)}, {"imprun",FLAG(impflg)}, {"barbase",FLAG(barflg)}, {"fill",FLAG(ptflg)},
  {"xlabs",OPT_LABEL,(gaint)offsetof(struct gacmn,xlabs),0}, {"ylabs",OPT_LABEL,(gaint)offsetof(struct gacmn,ylabs),0},
  {"xlab",OPT_LABEL,(gaint)offsetof(struct gacmn,xlstr),0}, {"ylab",OPT_LABEL,(gaint)offsetof(struct gacmn,ylstr),0},
  {"clab",OPT_LABEL,(gaint)offsetof(struct gacmn,clstr),0},
  {"clskip",OPT_KEPT,0,0}, {"clip",OPT_KEPT,0,0},
  {"rgb",OPT_NUMBER,0,0}, {"lwid",OPT_NUMBER,0,0}, {"tile",OPT_NUMBER,0,0},
  {"vpage",OPT_VPAGE,0,0}, {"font",OPT_FONT,0,0}, {"hershey",OPT_HERSHEY,0,0},
  {"background",OPT_BACK,0,0}, {"display",OPT_BACK,0,0}, {"mpdset",OPT_MAPS,0,0},
  {NULL,0,0,0}
};
#undef FLAG
#undef FLAGS

/* These don't matter to a picture */
static const char *noopts = "undo threads warn datawarn misswarn dbuff xsize stat button dropmenu dialog rband "
  "cachesf chunksize sdfwrite sdfattr writegds fwrite fwex geotiff kml shp shpattr prnopts history his";
/* and with these, display writes a file */
static const char *fileout = "fwrite geotiff kml imap shp stnwrt writegds";

/* ---- small tools ---- */

/* The nth word of a command (0 the first), in lower case */

static void picword (const char *s, gaint n, char *out, size_t size) {
size_t i=0;
  s += strspn(s," \r\n");
  while (n-->0) {
    s += strcspn(s," \r\n");
    s += strspn(s," \r\n");
  }
  while (*s && !strchr(" \r\n",*s) && i+1<size) out[i++] = (char)tolower((unsigned char)*s++);
  out[i] = '\0';
}

/* Is a word one of a list, separated by blanks? */

static gaint picisin (const char *w, const char *list) {
size_t n=strlen(w);
const char *p=list;
  while (n && (p=strstr(p,w))) {
    if ((p==list || p[-1]==' ') && (p[n]==' ' || p[n]=='\0')) return (1);
    p += n;
  }
  return (0);
}

/* Word number n of a command, in small letters and as long as it is: a name */

static const char *picname (const char *cmd, gaint n) {
char *low;
const char *name;
size_t len,i;
  cmd += strspn(cmd," \r\n");
  while (n-->0) {
    cmd += strcspn(cmd," \r\n");
    cmd += strspn(cmd," \r\n");
  }
  len = strcspn(cmd," \r\n");
  low = (char *)malloc(len+1);
  if (low==NULL) return ("");
  for (i=0; i<len; i++) low[i] = (char)tolower((unsigned char)cmd[i]);
  name = gakeep(low,len);
  free(low);
  return (name);
}

/* The name that a command defines, as in name = expression or define name =
   expression, or NULL */

static const char *picdefines (const char *cmd) {
char w[16],*low;
const char *name=NULL;
size_t n,i;
  picword(cmd,0,w,sizeof(w));
  if (!strcmp(w,"define")) { cmd += 6; while (*cmd==' ') cmd++; }
  if (!ganameletter(tolower((unsigned char)*cmd))) return (NULL);
  for (n=0; ganamechar(tolower((unsigned char)cmd[n])); n++) ;
  for (i=n; cmd[i]==' '; i++) ;
  if (cmd[i]!='=') return (NULL);
  low = (char *)malloc(n+1);
  if (low==NULL) return (NULL);
  for (i=0; i<n; i++) low[i] = (char)tolower((unsigned char)cmd[i]);
  name = gakeep(low,n);
  free(low);
  return (name);
}

static char *piccopy (const char *s, size_t len) {
char *copy = (char *)malloc(len+1);
  if (copy) { memcpy(copy,s,len); copy[len] = '\0'; }
  return (copy);
}

static gaint picadd (struct piclist *l, struct picent *e) {
struct picent **more;
gaint max;
  if (l->n==l->max) {
    max = l->max ? l->max*2 : 64;
    more = (struct picent **)realloc(l->e,sizeof(struct picent *)*max);
    if (more==NULL) return (1);
    l->e = more;
    l->max = max;
  }
  l->e[l->n++] = e;
  return (0);
}

static void picdrop (struct piclist *l, gaint i) {
  for ( ; i+1<l->n; i++) l->e[i] = l->e[i+1];
  l->n--;
}

static void picsetfree (struct picset *s) {
  if (s && --s->refs<=0) free(s);
}

static void picunkeep (char **);
static struct piclist kept;              /* displays that have calculations */

static void picentfree (struct picent *e) {
gaint i;
  if (e==NULL) return;
  if (e->data[0]) {
    for (i=kept.n-1; i>=0; i--) if (kept.e[i]==e) picdrop(&kept,i);
    picunkeep(&(e->data[0]));
    picunkeep(&(e->data[1]));
  }
  free(e->cmd); free(e->run); free(e->val); free(e->gens);
  picsetfree(e->deps);
  free(e);
}

static void picnoaside (void) {
  while (aside.n) picentfree(aside.e[--aside.n]);
  isaside = 0;
}

/* Give the record up, when memory runs out. q commands then says so. */

static void picstop (void) {
struct piccall *c;
gaint i;
  for (i=0; i<all.n; i++) picentfree(all.e[i]);
  while ((c=calls)) { calls = c->next; free(c->cmd); picsetfree(c->deps); free(c); }
  picnoaside();
  free(all.e); free(live.e); free(opens.e); free(defs.e); free(colls.e); free(kept.e); free(aside.e);
  memset(&kept,0,sizeof(kept));
  memset(&all,0,sizeof(all)); memset(&live,0,sizeof(live)); memset(&opens,0,sizeof(opens));
  memset(&defs,0,sizeof(defs)); memset(&colls,0,sizeof(colls)); memset(&aside,0,sizeof(aside));
  picsetfree(curset);
  curset = NULL;
  cur = NULL;
  free(pend);
  pend = NULL;
  picoff = 1;
}

/* Is it a display, drawn or not, or a draw? */

static gaint picshows (struct picent *e) {
  return (e->kind==PIC_DRAW || e->kind==PIC_PASS);
}

static gaint picends (struct picent *);

/* A command's place in the list, from its number */

static struct picent *picfind (gaint num) {
gaint lo=0,hi=all.n-1,mid;
  while (lo<=hi) {
    mid = (lo+hi)/2;
    if (all.e[mid]->num==num) return (all.e[mid]);
    if (all.e[mid]->num<num) lo = mid+1; else hi = mid-1;
  }
  return (NULL);
}

/* ---- which settings are in effect ---- */

/* The names of the map data sets as one number, to notice a change */

static gaint picmaps (struct gacmn *pcm) {
unsigned int h=5381;
char *s;
gaint i;
  for (i=0; i<8; i++) {
    for (s=pcm->mpdset[i]; s && *s; s++) h = h*33 + (unsigned char)*s;
    h = h*33 + 1;
  }
  return ((gaint)(h&0x7fffffff));
}

/* Is a setting still in effect? Those made later and still in effect are in
   newer, and have claimed the bytes they changed. */

static gaint picineffect (struct picent *e, struct piclist *newer, struct gacmn *pcm) {
unsigned char *now=(unsigned char *)pcm,*v=e->val;
gaint i,j,k;

  /* reset leaves colours and the like alone, and reinit does too */
  if (e->num<lastreset && e->how!=OPT_KEPT && e->how!=OPT_NUMBER && e->how!=OPT_BACK) return (0);
  if (e->num<lastreinit && e->how==OPT_BACK) return (0);
  if (e->how!=OPT_PLAIN && e->how!=OPT_FLAG)
    for (i=0; i<newer->n; i++)
      if (newer->e[i]->how==e->how && !strcmp(newer->e[i]->key,e->key)) return (0);
  switch (e->how) {
    case OPT_KEPT: case OPT_NUMBER: case OPT_VPAGE: case OPT_CLEAR: case OPT_RESET: return (1);
    case OPT_FONT: return (gxqdf()==e->value);
    case OPT_HERSHEY: return (gxdbqhersh()==e->value);
    case OPT_BACK: return (gxdbkq()==e->value);
    case OPT_MAPS: return (picmaps(pcm)==e->value);
    case OPT_LABEL: return (*(char **)(now+e->value)!=NULL);
  }
  /* One word left as it was set will do; but of a flag, all of them: half of
     the number 20 is zeros, and so is half of the 0 it goes back to */
  for (i=0; i<e->nrun; v+=e->run[i].len, i++)
    for (j=0; j<e->run[i].len; j+=4) {
      k = e->run[i].off+j;
      if (e->how==OPT_FLAG && (k<e->value || k>=e->value+e->len)) continue;
      if (!claimed[k/4] && !memcmp(now+k,v+j,4)) {
        if (e->how!=OPT_FLAG) return (1);
      }
      else if (e->how==OPT_FLAG) return (0);
    }
  return (e->how==OPT_FLAG);
}

static void picrefresh (struct gacmn *pcm) {
struct piclist from,keep;
gaint i,j,k;

  if (!stale) return;
  from = stale==2 ? all : live;
  memset(&keep,0,sizeof(keep));
  memset(claimed,0,sizeof(claimed));
  for (i=from.n-1; i>=0; i--) {
    if (from.e[i]->kind!=PIC_SET && !from.e[i]->nrun) continue;
    if (!picineffect(from.e[i],&keep,pcm)) continue;
    if (picadd(&keep,from.e[i])) { free(keep.e); picstop(); return; }
    for (j=0; j<from.e[i]->nrun; j++)
      for (k=0; k<from.e[i]->run[j].len; k+=4) claimed[(from.e[i]->run[j].off+k)/4] = 1;
  }
  for (i=0,j=keep.n-1; i<j; i++,j--) {           /* oldest first again */
    struct picent *e = keep.e[i];
    keep.e[i] = keep.e[j]; keep.e[j] = e;
  }
  free(live.e);
  live = keep;
  picsetfree(curset);
  curset = NULL;
  stale = 0;
}

/* Call each defined variable whose name appears in a command, and each
   collection when it uses one */

static void picnames (const char *text, void (*fn) (struct picent *, void *), void *arg) {
const char *s=text,*name;
size_t len;
gaint i,seen=0;

  while (*s) {
    if (!ganamechar(tolower((unsigned char)*s))) { s++; continue; }
    for (name=s; ganamechar(tolower((unsigned char)*s)); s++) ;
    len = s-name;
    for (i=0; i<defs.n; i++)
      if (strlen(defs.e[i]->key)==len && !strncasecmp(defs.e[i]->key,name,len)) fn(defs.e[i],arg);
    if (len==7 && !strncasecmp(name,"coll2gr",7)) seen = 1;
  }
  if (seen) for (i=0; i<colls.n; i++) fn(colls.e[i],arg);
}

/* Something in frame gen was drawn with this */

static void picused (struct picent *e, void *arg) {
gaint gen=*(gaint *)arg,i,*more;
  if (e->ngen>0 && e->gens[e->ngen-1]==gen) return;
  for (i=0; i<e->ngen; i++) if (e->gens[i]==gen) return;
  more = (gaint *)realloc(e->gens,sizeof(gaint)*(e->ngen+1));
  if (more==NULL) return;
  e->gens = more;
  e->gens[e->ngen++] = gen;
}

static void picmark (struct picent *e, void *arg) {
  (void)arg;
  e->mark = 1;
}

/* What is in effect now, with the variables a command names: what it needs */

static struct picset *picneeds (const char *text) {
struct picset *s;
gaint i,n;

  if (curset==NULL) {
    curset = (struct picset *)malloc(sizeof(struct picset)+sizeof(gaint)*(live.n+opens.n));
    if (curset==NULL) return (NULL);
    curset->refs = 1;
    curset->n = 0;
    for (i=0; i<opens.n; i++) curset->num[curset->n++] = opens.e[i]->num;
    for (i=0; i<live.n; i++) curset->num[curset->n++] = live.e[i]->num;
  }
  for (i=0; i<defs.n; i++) defs.e[i]->mark = 0;
  for (i=0; i<colls.n; i++) colls.e[i]->mark = 0;
  picnames(text,picmark,NULL);
  n = 0;
  for (i=0; i<defs.n; i++) if (defs.e[i]->mark) n++;
  for (i=0; i<colls.n; i++) if (colls.e[i]->mark) n++;
  if (n==0) { curset->refs++; return (curset); }
  s = (struct picset *)malloc(sizeof(struct picset)+sizeof(gaint)*(curset->n+n));
  if (s==NULL) return (NULL);
  s->refs = 1;
  s->n = curset->n;
  memcpy(s->num,curset->num,sizeof(gaint)*curset->n);
  for (i=0; i<defs.n; i++) if (defs.e[i]->mark) s->num[s->n++] = defs.e[i]->num;
  for (i=0; i<colls.n; i++) if (colls.e[i]->mark) s->num[s->n++] = colls.e[i]->num;
  return (s);
}

/* ---- the record ---- */

/* Does a frame matter: can it still be seen, or did a display in it leave
   something behind? */

static gaint picframe (gaint gen) {
gaint i;
  if (gxhframelive(gen)) return (1);
  for (i=0; i<live.n; i++) if (live.e[i]->kind!=PIC_SET && live.e[i]->gen==gen) return (1);
  return (0);
}

/* ---- what was calculated ---- */

/* Drawing a picture again, as the trials do, would mean to read the data and
   to calculate again, and that is what takes the time. So what a display
   calculated is kept as long as its picture can be seen or come back by undo,
   up to a limit, with a key that names all it depends on: the expression, the
   dimensions, the files, and the variables defined. The trials get it in a
   file, and draw what they find there under the same key. Defined variables
   are in memory anyway, and are written to that file when it is needed.

   A record is in memory as it is in the file: struct piccalc, the key, the
   expression, and the results, each part filled up to a multiple of 8. */

#define PICDATAMAX 134217728.0   /* bytes kept at most, */
#define PICDATAONE  67108864.0   /* and for one display */

enum { CALC_DISPLAY=1, CALC_DEFINE };

struct piccalc {
  gadouble seconds;              /* it took so long */
  gadouble dmin[5],dmax[5];      /* the dimensions it was for */
  struct dt tmin,tmax;
  gaint idim,jdim;
  gaint rdim[2];                 /* those of them that the results have */
  gaint kind;                    /* CALC_... */
  gaint n;                       /* results that follow, 0 if they were not kept */
  size_t keylen,exprlen;         /* the key and the expression, with their ends */
  size_t len;                    /* everything */
};

struct picgrid {                 /* a result */
  struct gagrid grid;
  gaint conv[4];                 /* its conversion routines: igrab, iabgr, jgrab, jabgr */
  gaint scal[4];                 /* how many numbers the scaling for them has. They follow, */
  size_t size;                   /* and then so many values and their mask */
};

struct picvar {                  /* a defined variable, instead */
  struct gafile file;
  gaint conv[5][2];
  gaint scal[5][2];
  size_t size;
};

#define PICFILL(len) (((len)+7) & ~(size_t)7)
#define PICKEY(rec) ((const char *)(rec)+PICFILL(sizeof(struct piccalc)))
#define PICEXPR(rec) (PICKEY(rec)+PICFILL((rec)->keylen))
#define PICDATA(rec) (PICEXPR(rec)+PICFILL((rec)->exprlen))

static char *calcs[2];           /* by the running command: the first and the last */
static gadouble keptbytes=0.0;

static gadouble (*const convs[]) (gadouble *, gadouble) = {NULL,liconv,gr2lev,lev2gr,countconv};

static gaint picconv (gadouble (*fn) (gadouble *, gadouble)) {
gaint i;
  for (i=0; i<5; i++) if (convs[i]==fn) return (i);
  return (-1);
}

struct pictext { char *s; size_t n,max; gaint bad; };

static void picput (struct pictext *t, const char *s) {
size_t len=strlen(s),max;
char *more;
  if (t->bad) return;
  if (t->n+len+1>t->max) {
    max = (t->n+len+1)*2+200;
    more = (char *)realloc(t->s,max);
    if (more==NULL) { t->bad = 1; return; }
    t->s = more;
    t->max = max;
  }
  memcpy(t->s+t->n,s,len+1);
  t->n += len;
}

static void picsay (struct pictext *t, const char *format, ...) {
char text[400];
va_list args;
  va_start(args,format);
  vsnprintf(text,sizeof(text),format,args);
  va_end(args);
  picput(t,text);
}

static void pickeyfile (struct pictext *t, struct gafile *pfi, gaint n) {
  picsay(t," %d:%d:%d,%d,%d,%d,%d:",(int)n,(int)pfi->type,(int)pfi->dnum[0],(int)pfi->dnum[1],
         (int)pfi->dnum[2],(int)pfi->dnum[3],(int)pfi->dnum[4]);
  picput(t,pfi->dnam);
  picput(t,":");
  picput(t,pfi->name);
}

/* All that a result depends on, as text. range is that of a define in Z, T,
   and E. t->bad is set if it can't be told. */

static void picall (struct pictext *t, const char *expr, struct gastat *pst, gadouble undef, const gaint *range) {
const char *p;
struct gafile *pfi;
struct gadefn *pdf;
struct dt *when;
size_t len;
gaint i,n;

  picput(t,expr);
  picsay(t," %d,%d",(int)pst->idim,(int)pst->jdim);
  for (i=0; i<5; i++) if (i!=3) picsay(t,",%.17g,%.17g",pst->dmin[i],pst->dmax[i]);
  for (i=0; i<2; i++) {
    when = i ? &(pst->tmax) : &(pst->tmin);
    picsay(t,",%d-%d-%d-%d-%d-%lld",(int)when->yr,(int)when->mo,(int)when->dy,(int)when->hr,(int)when->mn,when->ns);
  }
  if (range) for (i=0; i<6; i++) picsay(t,",%d",(int)range[i]);
  picsay(t," %d %.17g",(int)mfcmn.cal365,undef);
  pickeyfile(t,pst->pfid,0);
  for (p=expr; *p; p++) {                          /* other files: ts.2 */
    if (*p!='.' || !isdigit((unsigned char)p[1])) continue;
    n = (gaint)strtol(p+1,NULL,10);
    for (pfi=pst->pfi1,i=1; pfi && i<n; pfi=pfi->pforw) i++;
    if (pfi && i==n) pickeyfile(t,pfi,n);
  }
  for (p=expr; *p; p+=len) {                       /* variables that are defined */
    len = ganamend(p)-p;
    if (len==0) { len = 1; continue; }
    if (len==7 && !strncmp(p,"coll2gr",7)) t->bad = 1;
    for (pdf=pst->pdf1; pdf; pdf=pdf->pforw) {
      if (strlen(pdf->abbrv)!=len || strncmp(pdf->abbrv,p,len)) continue;
      if (pdf->id[0]==0) t->bad = 1;
      picsay(t," %s=%llx.%llx",pdf->abbrv,pdf->id[0],pdf->id[1]);
    }
  }
}

/* The key, to be freed, or NULL if there can't be one */

char *gapickey (const char *expr, struct gastat *pst, gadouble undef, const gaint *range) {
struct pictext t;
  memset(&t,0,sizeof(t));
  picall(&t,expr,pst,undef,range);
  if (!t.bad) return (t.s);
  free(t.s);
  return (NULL);
}

/* A number, or two, for a key */

static void pichash (const char *s, unsigned long long *id) {
unsigned long long a=14695981039346656037ULL,b=0x9e3779b97f4a7c15ULL;
  for ( ; *s; s++) {
    a = (a^(unsigned char)*s)*1099511628211ULL;
    b = (b+(unsigned char)*s)*0xff51afd7ed558ccdULL;
    b ^= b>>32;
  }
  id[0] = a ? a : 1;
  id[1] = b;
}

/* A new record for a calculation, with room for data bytes after it */

static struct piccalc *piccalcnew (gaint kind, const char *expr, struct gastat *pst, const char *key,
                                   gadouble seconds, size_t data) {
struct piccalc *rec;
size_t keylen,exprlen,len;
gaint i;

  keylen = key ? strlen(key)+1 : 1;
  exprlen = strlen(expr)+1;
  len = PICFILL(sizeof(struct piccalc))+PICFILL(keylen)+PICFILL(exprlen)+data;
  rec = (struct piccalc *)malloc(len);
  if (rec==NULL) return (NULL);
  memset(rec,0,len-data);
  rec->seconds = seconds;
  for (i=0; i<5; i++) if (i!=3) { rec->dmin[i] = pst->dmin[i]; rec->dmax[i] = pst->dmax[i]; }
  rec->tmin = pst->tmin;
  rec->tmax = pst->tmax;
  rec->idim = rec->rdim[0] = pst->idim;
  rec->jdim = rec->rdim[1] = pst->jdim;
  rec->kind = kind;
  rec->keylen = keylen;
  rec->exprlen = exprlen;
  rec->len = len;
  if (key) memcpy((char *)PICKEY(rec),key,keylen);
  memcpy((char *)PICEXPR(rec),expr,exprlen);
  return (rec);
}

/* Can the numbers be read that turn world coordinates of a dimension into grid
   coordinates? Nothing needs them to draw, so a plug-in function that makes a
   grid of its own may have forgotten them, and they are anywhere. Those of a
   file or a defined variable are good, and those kept with the others. */

static gaint picaxis (const gadouble *vals, const gadouble *with, gaint dim, struct gacmn *pcm) {
struct gafile *pfi;
struct gadefn *pdf;
  if (dim<0 || vals==NULL || vals==with || vals==with+3) return (1);
  for (pfi=pcm->pfi1; pfi; pfi=pfi->pforw) if (vals==pfi->abvals[dim]) return (1);
  for (pdf=pcm->pdf1; pdf; pdf=pdf->pforw) if (pdf->pfi && vals==pdf->pfi->abvals[dim]) return (1);
  return (0);
}

/* The parts of a result: puts them at out, or only counts their bytes. Returns
   0 if it can't be kept. */

static size_t picpack (struct gagrid *pgr, char *out, struct gacmn *pcm) {
struct picgrid g;
gadouble *vals[4];
size_t len=0;
gaint i;

#define PART(from,bytes) { size_t b_=(bytes); if (out) { \
    memcpy(out+len,from,b_); memset(out+len+b_,0,PICFILL(b_)-b_); } len += PICFILL(b_); }
  memset(&g,0,sizeof(g));
  g.grid = *pgr;
  if (pgr->idim>=0 && pgr->idim!=3) {              /* time has its own routines */
    g.conv[0] = picconv(pgr->igrab);
    g.conv[1] = picconv(pgr->iabgr);
  }
  if (pgr->jdim>=0 && pgr->jdim!=3) {
    g.conv[2] = picconv(pgr->jgrab);
    g.conv[3] = picconv(pgr->jabgr);
  }
  vals[0] = pgr->ivals; vals[1] = pgr->iavals; vals[2] = pgr->jvals; vals[3] = pgr->javals;
  if (pgr->idim==3) vals[1] = vals[0];             /* they are the same for time */
  if (pgr->jdim==3) vals[3] = vals[2];
  if (!picaxis(vals[1],vals[0],pgr->idim,pcm) || !picaxis(vals[3],vals[2],pgr->jdim,pcm)) return (0);
  for (i=0; i<4; i++) {
    if (g.conv[i]<0) return (0);
    g.scal[i] = i<2 ? gascnum(vals[i],pgr->ilinr,pgr->idim) : gascnum(vals[i],pgr->jlinr,pgr->jdim);
  }
  if (pgr->idim>=0) g.size = (size_t)pgr->isiz*(size_t)pgr->jsiz;
  if (g.size && (pgr->grid==NULL || pgr->umask==NULL)) return (0);
  PART(&g,sizeof(g));
  for (i=0; i<4; i++) if (g.scal[i]) PART(vals[i],sizeof(gadouble)*g.scal[i]);
  if (g.size) { PART(pgr->grid,sizeof(gadouble)*g.size); PART(pgr->umask,g.size); }
#undef PART
  return (len);
}

static void picunkeep (char **rec) {
  if (*rec) keptbytes -= (gadouble)((struct piccalc *)*rec)->len;
  free(*rec);
  *rec = NULL;
}

/* Only how long it took */

static void picthin (char **rec) {
struct piccalc *c=(struct piccalc *)*rec;
char *less;
size_t len;
  if (c==NULL || c->n==0 || c->kind==CALC_DEFINE) return;
  len = (size_t)(PICDATA(c)-(const char *)c);
  keptbytes -= (gadouble)(c->len-len);
  c->n = 0;
  c->len = len;
  less = (char *)realloc(c,len);
  if (less) *rec = less;
}

/* A display has calculated its results: keep them for the running command. One
   that goes through times does so for each. The first counts for the axes of
   the others, and the last one is what stays. */

static void pictimer (gadouble);

void gapicstore (const char *expr, struct gastat *pst, struct gacmn *pcm, gadouble seconds) {
struct piccalc *rec;
size_t len=0,more;
char *at,*key;
gaint i,k,n;

  if (replaying) pictimer(0.0);
  if (picoff || (replaying ? !storing : leaf!=1)) return;
  key = gapickey(expr,pst,pcm->undef,NULL);
  n = key ? pcm->numgrd : 0;
  for (i=0; i<n; i++) {
    more = pcm->type[i]==1 ? picpack(pcm->result[i].pgr,NULL,pcm) : 0;
    len += more;
    if (more==0 || (gadouble)len>PICDATAONE) { n = 0; len = 0; }
  }
  if (len>1000000 && (gadouble)len>ga_available_memory()/20.0) { n = 0; len = 0; }
  rec = piccalcnew(CALC_DISPLAY,expr,pst,key,seconds,len);
  free(key);
  if (rec==NULL) return;
  rec->n = n;
  for (i=0, at=(char *)PICDATA(rec); i<n; i++) at += picpack(pcm->result[i].pgr,at,pcm);
  for (k=0; k<2; k++) {
    for (i=0; i<pcm->numgrd; i++)
      if (pcm->type[i]!=1 || pcm->result[i].pgr->idim==rec->rdim[k] || pcm->result[i].pgr->jdim==rec->rdim[k]) break;
    if (i==pcm->numgrd) rec->rdim[k] = -1;
  }
  i = calcs[0]!=NULL;
  picunkeep(&calcs[i]);
  calcs[i] = (char *)rec;
  keptbytes += (gadouble)rec->len;
}

/* It goes with the display that has just been noted, or if there was none, away */

static void picattach (struct picent *e) {
gaint i,j;

  if (calcs[0]==NULL) return;
  if (e==NULL || picadd(&kept,e)) {
    picunkeep(&calcs[0]);
    picunkeep(&calcs[1]);
    return;
  }
  e->data[0] = calcs[0];
  e->data[1] = calcs[1];
  calcs[0] = calcs[1] = NULL;
  for (i=j=0; i<kept.n; i++) {                     /* what can't be seen any more goes */
    if (kept.e[i]==e || picframe(kept.e[i]->gen)) { kept.e[j++] = kept.e[i]; continue; }
    picunkeep(&(kept.e[i]->data[0]));
    picunkeep(&(kept.e[i]->data[1]));
  }
  kept.n = j;
  for (i=0; i<kept.n && keptbytes>PICDATAMAX; i++) {          /* and the oldest */
    picthin(&(kept.e[i]->data[0]));
    picthin(&(kept.e[i]->data[1]));
  }
}

/* A variable has been defined: note what from, which is its id from now on */

void gapicdefined (const char *key, const char *expr, struct gastat *pst, struct gadefn *pdf, gadouble seconds) {
struct piccalc *rec;

  pdf->id[0] = pdf->id[1] = 0;
  if (key) pichash(key,pdf->id);
  if (replaying) pictimer(0.0);
  if (picoff || (replaying ? !storing : leaf!=1)) return;
  rec = piccalcnew(CALC_DEFINE,expr,pst,key,seconds,0);
  if (rec) {
    picunkeep(&calcs[0]);
    calcs[0] = (char *)rec;
    keptbytes += (gadouble)rec->len;
  }
}

/* It has been changed by a command: modify, or set defval */

void gapicchanged (struct gadefn *pdf, const char *cmd) {
struct pictext key;
  if (pdf->id[0]==0) return;
  memset(&key,0,sizeof(key));
  picsay(&key,"%llx.%llx ",pdf->id[0],pdf->id[1]);
  picput(&key,cmd);
  if (key.bad) pdf->id[0] = 0;
  else pichash(key.s,pdf->id);
  free(key.s);
}

/* Does the variable of that name still have the values of a record? Returns it
   if so. */

static struct gadefn *picvalues (const struct piccalc *rec, const char *name, struct gacmn *pcm) {
struct gadefn *pdf;
unsigned long long id[2];
  if (rec->keylen<=1) return (NULL);
  pichash(PICKEY(rec),id);
  for (pdf=pcm->pdf1; pdf && strcmp(pdf->abbrv,name); pdf=pdf->pforw) ;
  return (pdf && pdf->id[0]==id[0] && pdf->id[1]==id[1] ? pdf : NULL);
}

/* Write a record of a variable, with the values if there are any */

static gaint picwritedef (FILE *f, const struct piccalc *rec, struct gadefn *pdf) {
struct piccalc head;
struct picvar *v=NULL;
struct gafile *pfi=NULL;
size_t len,part;
gaint i;
static const char zeros[8]={0};

  head = *rec;
  if (pdf) {
    pfi = pdf->pfi;
    v = (struct picvar *)calloc(1,sizeof(struct picvar));
  }
  if (v) {
    v->file = *pfi;
    v->size = 1;
    len = PICFILL(sizeof(struct picvar));
    for (i=0; i<5; i++) {
      v->size *= (size_t)pfi->dnum[i];
      v->conv[i][0] = picconv(i==3 ? NULL : pfi->gr2ab[i]);
      v->conv[i][1] = picconv(i==3 ? NULL : pfi->ab2gr[i]);
      v->scal[i][0] = gascnum(pfi->grvals[i],pfi->linear[i],i);
      v->scal[i][1] = gascnum(pfi->abvals[i],pfi->linear[i],i);
      len += sizeof(gadouble)*(v->scal[i][0]+v->scal[i][1]);
      if (v->conv[i][0]<0 || v->conv[i][1]<0) v->size = 0;
    }
    len += sizeof(gadouble)*v->size+PICFILL(v->size);
    if (v->size==0 || (gadouble)len>PICDATAMAX) { free(v); v = NULL; }
    else { head.n = 1; head.len = rec->len+len; }
  }
  part = PICFILL(sizeof(struct piccalc));
  fwrite(&head,sizeof(head),1,f);
  fwrite(zeros,1,part-sizeof(head),f);
  fwrite((const char *)rec+part,1,rec->len-part,f);
  if (v) {
    fwrite(v,sizeof(struct picvar),1,f);
    fwrite(zeros,1,PICFILL(sizeof(struct picvar))-sizeof(struct picvar),f);
    for (i=0; i<5; i++) {
      fwrite(pfi->grvals[i],sizeof(gadouble),v->scal[i][0],f);
      fwrite(pfi->abvals[i],sizeof(gadouble),v->scal[i][1],f);
    }
    fwrite(pfi->rbuf,sizeof(gadouble),v->size,f);
    fwrite(pfi->ubuf,1,v->size,f);
    fwrite(zeros,1,PICFILL(v->size)-v->size,f);
    free(v);
  }
  return (ferror(f));
}

/* Write what is known of the displays of frame gen, and of the variables that
   are marked, for the trials. dear is how long the calculations take that
   are not kept, and all how long all of them. */

static gaint picwritedata (const char *name, gaint gen, struct gacmn *pcm, gadouble *dear, gadouble *most) {
struct picent *e;
struct piccalc *rec;
struct gadefn *pdf;
FILE *f;
gaint i,k,rc=0;

  *dear = *most = 0.0;
  f = name ? fopen(name,"wb") : NULL;
  if (name && f==NULL) return (1);
  for (i=0; i<all.n && !rc; i++) {
    e = all.e[i];
    if (!(picshows(e) ? e->gen==gen || e->mark : e->mark)) continue;
    for (k=0; k<2; k++) {
      rec = (struct piccalc *)e->data[k];
      if (rec==NULL) continue;
      *most += rec->seconds;
      if (rec->kind==CALC_DISPLAY) {
        if (rec->n==0) *dear += rec->seconds;
        if (f) rc = fwrite(rec,1,rec->len,f)!=rec->len;
      } else {
        pdf = picvalues(rec,e->key,pcm);
        if (pdf==NULL) *dear += rec->seconds;
        if (f) rc = picwritedef(f,rec,pdf);
      }
    }
  }
  if (f && fclose(f)) rc = 1;
  return (rc);
}

/* What can't be needed any more goes: not in effect, and nothing drawn with
   it can still be seen or come back. The latest stay in any case, because
   undo can bring a setting back that was not used yet. */

static void picprune (void) {
struct picent *e,*o;
struct piccall *c,**pc;
gaint i,j,n;

  for (i=0; i<all.n; i++) all.e[i]->mark = i>=all.n-200;
  for (i=0; i<live.n; i++) live.e[i]->mark = 1;
  for (i=0; i<opens.n; i++) opens.e[i]->mark = 1;
  for (i=0; i<defs.n; i++) defs.e[i]->mark = 1;
  for (i=0; i<colls.n; i++) colls.e[i]->mark = 1;
  for (c=calls; c; c=c->next) c->keep = 0;
  for (c=cur; c; c=c->up) c->keep = 1;
  for (i=all.n-1; i>=0; i--) {                 /* what a later one needs is earlier */
    e = all.e[i];
    if (picshows(e)) e->mark = picframe(e->gen);
    for (j=n=0; j<e->ngen; j++) if (picframe(e->gens[j])) e->gens[n++] = e->gens[j];
    e->ngen = n;
    if (n) e->mark = 1;
    if (e->kind==PIC_CLOSE || e->kind==PIC_DROP) continue;
    if (!e->mark) continue;
    if (e->deps) for (j=0; j<e->deps->n; j++)
      if ((o=picfind(e->deps->num[j]))) o->mark = 1;
    for (c=e->call; c && !c->keep; c=c->up) {
      c->keep = 1;
      if (c->deps) for (j=0; j<c->deps->n; j++)
        if ((o=picfind(c->deps->num[j]))) o->mark = 1;
    }
  }
  for (i=0; i<all.n; i++) {                    /* a close goes with its open, and so on */
    e = all.e[i];
    if (e->kind!=PIC_CLOSE && e->kind!=PIC_DROP) continue;
    if (e->kind==PIC_CLOSE) { o = picfind(e->value); e->mark = o && o->mark; }
    else e->mark = picends(e);
    if (e->mark) for (c=e->call; c; c=c->up) c->keep = 1;
  }
  for (i=n=0; i<all.n; i++) {
    if (all.e[i]->mark) all.e[n++] = all.e[i];
    else picentfree(all.e[i]);
  }
  all.n = n;
  for (pc=&calls; (c=*pc); ) {
    if (c->keep) { pc = &c->next; continue; }
    *pc = c->next;
    free(c->cmd);
    picsetfree(c->deps);
    free(c);
  }
  prunenext = all.n*2 + 1000;
}

/* A command starts. Returns 1 to refuse it: a trial must only draw. */

gaint gapicbegin (const char *com, struct gacmn *pcm) {
char w[3][24];
size_t len;
gaint i;

  if (replaying) {
    if (picdefines(com)) return (0);
    for (i=0; i<3; i++) picword(com,i,w[i],sizeof(w[i]));
    if (picisin(w[0],"q query")) return (picisin(w[1],"pos dialog commands"));
    if (!strcmp(w[0],"set"))
      return (!strcmp(w[1],"gxout") ? picisin(w[2],fileout) : picisin(w[1],fileout) || !strcmp(w[1],"sdfwrite"));
    return (*com=='!' || picisin(w[0],"gxprint printim print enable outxwd sdfwrite pdefwrite quit gui"));
  }
  if (picoff) return (0);
  if (leaf) { leaf++; return (0); }
  leaf = 1;
  picunkeep(&calcs[0]);
  picunkeep(&calcs[1]);
  while (*com==' ') com++;
  len = strcspn(com,"\r\n");
  while (len>0 && com[len-1]==' ') len--;
  free(pend);
  pend = piccopy(com,len);
  if (pend==NULL) { picstop(); return (0); }
  picword(pend,0,w[0],sizeof(w[0]));
  if (strcmp(w[0],"set")) picrefresh(pcm);       /* what this command starts with */
  memcpy(&before,pcm,sizeof(before));
  gxhmark();
  pendgen = gxhplace(&pendwords);
  return (0);
}

/* The command turns out to run a script: its commands count instead */

void gapicscript (gaint flags) {
struct piccall *c;
  if (picoff || replaying || leaf!=1) return;
  c = (struct piccall *)calloc(1,sizeof(struct piccall));
  if (c==NULL) { picstop(); return; }
  c->cmd = pend;
  pend = NULL;
  c->flags = flags;
  c->deps = picneeds(c->cmd);
  c->up = cur;
  c->next = calls;
  calls = c;
  cur = c;
  leaf = 0;
}

/* The file the script was found in */

void gapicpath (const char *path) {
const char *dir=getenv("OPENGRADS_SCRIPTS");
size_t len;
  if (picoff || replaying || cur==NULL || leaf || dir==NULL || *dir=='\0') return;
  len = strlen(dir);
  while (len>1 && dir[len-1]=='/') len--;
  if (!strncmp(path,dir,len) && path[len]=='/') cur->flags |= PIC_LIBRARY;
}

/* Something the scripts running now did */

void gapicflag (gaint flags) {
struct piccall *c;
  if (picoff || replaying) return;
  for (c=cur; c; c=c->up) c->flags |= flags;
}

gaint gapicreplaying (void) {
  return (replaying);
}

static struct picent *picnew (gaint kind) {
struct picent *e = (struct picent *)calloc(1,sizeof(struct picent));
  if (e==NULL) return (NULL);
  e->cmd = pend;
  pend = NULL;
  e->key = "";
  e->kind = kind;
  e->num = ++picnum;
  e->call = cur;
  if (picadd(&all,e)) { picentfree(e); return (NULL); }
  return (e);
}

/* Note what a setting changed in struct gacmn, by words of four bytes. off, if
   not negative, is a field to note even if it kept its value. */

static gaint picchanges (struct picent *e, struct gacmn *pcm, gaint off, gaint len) {
unsigned char *a=(unsigned char *)&before,*b=(unsigned char *)pcm;
struct picrun *run;
gaint i,j,size=(gaint)(sizeof(struct gacmn)/4)*4,bytes=0,max=0;

#define CHANGED(k) ((off>=0 && (k)>=off && (k)<off+len) || memcmp(a+(k),b+(k),4))
  for (i=0; i<size; i+=4) {
    if (!CHANGED(i)) continue;
    for (j=i+4; j<size && CHANGED(j); j+=4) ;
    if (e->nrun==max) {
      max = max ? max*2 : 4;
      run = (struct picrun *)realloc(e->run,sizeof(struct picrun)*max);
      if (run==NULL) return (1);
      e->run = run;
    }
    e->run[e->nrun].off = i;
    e->run[e->nrun].len = j-i;
    e->nrun++;
    bytes += j-i;
    i = j;
  }
#undef CHANGED
  if (bytes) {
    e->val = (unsigned char *)malloc(bytes);
    if (e->val==NULL) return (1);
    for (i=j=0; i<e->nrun; i++) { memcpy(e->val+j,b+e->run[i].off,e->run[i].len); j += e->run[i].len; }
  }
  return (0);
}

/* A clear or a reset gives settings their defaults, so it counts as one. (It
   comes before everything that is in the picture.) It also paints the page in
   the background colour, which may be set otherwise later. cmd: what to list
   for it */

static void picclear (struct gacmn *pcm, gaint how, const char *key, const char *cmd) {
struct picent *e;
char *text=NULL;
gadouble words;
gaint i;

  if (cmd) {
    text = piccopy(cmd,strlen(cmd));
    if (text==NULL) { picstop(); return; }
    free(pend);
    pend = text;
  }
  e = picnew(PIC_SET);
  if (e==NULL || picchanges(e,pcm,-1,0) || picadd(&live,e)) { picstop(); return; }
  e->how = how;
  e->gen = gxhplace(&words);
  e->key = gakeep(key,strlen(key));
  for (i=0; i<live.n; i++) if (live.e[i]->how==OPT_BACK) {
    e->deps = (struct picset *)malloc(sizeof(struct picset));
    if (e->deps) { e->deps->refs = 1; e->deps->n = 1; e->deps->num[0] = live.e[i]->num; }
    break;
  }
  if (how==OPT_RESET) lastreset = e->num;
  picsetfree(curset);
  curset = NULL;
  stale = 2;
}

/* A setting was made */

static void picsetting (struct gacmn *pcm) {
struct picent *e;
char w[4][24],key[64];
char *text;
gaint i,how=OPT_PLAIN,off=0,len=0,changed;

  for (i=1; i<4; i++) picword(pend,i,w[i],sizeof(w[i]));
  changed = memcmp(&before,pcm,sizeof(before))!=0;
  if (changed && !stale) stale = 1;
  if (!strcmp(w[1],"dbuff") && changed) picclear(pcm,OPT_CLEAR,"clear","c");
  if (picisin(w[1],noopts)) return;
  if (!strcmp(w[1],"gxout") && picisin(w[2],fileout)) {
    /* A display that writes a file uses settings up, and makes the next one an
       overlay, as one that prints statistics does. That is what to list. */
    text = piccopy("set gxout stat",14);
    if (text==NULL) { picstop(); return; }
    free(pend);
    pend = text;
  }
  if (!strcmp(w[1],"defval")) {                    /* changes a variable */
    e = picnew(PIC_DEFINE);
    if (e==NULL || picadd(&defs,e)) picstop();
    else e->key = picname(e->cmd,2);
    return;
  }
  for (i=0; opts[i].name; i++)
    if (!strcmp(opts[i].name,w[1])) { how = opts[i].how; off = opts[i].off; len = opts[i].len; break; }
  /* xlab, ylab, and clab take a format, a string to keep apart, or a keyword */
  if (how==OPT_LABEL && picisin(w[2],"off auto on forced masked")) how = OPT_PLAIN;
  if (!changed && (how==OPT_PLAIN || how==OPT_FLAG)) return;        /* the same again */
  e = picnew(PIC_SET);
  if (e==NULL || picadd(&live,e) || picchanges(e,pcm,how==OPT_FLAG ? off : -1,len)) {
    picstop();
    return;
  }
  e->how = how;
  e->value = off;
  e->len = len;
  snprintf(key,sizeof(key),"%s",w[1]);
  if (how==OPT_FONT && *w[3]) {                    /* not which font to use: a file for one */
    e->how = OPT_NUMBER;
    snprintf(key,sizeof(key),"font %s",w[2]);
  }
  else if (how==OPT_FONT) e->value = gxqdf();
  else if (how==OPT_NUMBER) snprintf(key,sizeof(key),"%s %s",w[1],w[2]);
  else if (how==OPT_HERSHEY) e->value = gxdbqhersh();
  else if (how==OPT_BACK) { e->value = gxdbkq(); snprintf(key,sizeof(key),"background"); }
  else if (how==OPT_MAPS) e->value = picmaps(pcm);
  e->key = gakeep(key,strlen(key));
  picsetfree(curset);
  curset = NULL;
  if (!stale) stale = 1;
}

/* Something was drawn, in frame gen, or a display went by without drawing */

static void picdrawn (gaint kind, gaint gen, struct gacmn *pcm) {
struct picent *e;
gaint i;

  e = picnew(kind);
  if (e==NULL || picchanges(e,pcm,-1,0)) { picstop(); return; }
  e->gen = gen;
  e->words = pendwords;
  picattach(e);
  if (picoff) return;
  if (kind==PIC_PASS) e->deps = picneeds(e->cmd);
  else {
    for (i=0; i<live.n; i++) picused(live.e[i],&gen);
    for (i=0; i<opens.n; i++) picused(opens.e[i],&gen);
    picnames(e->cmd,picused,&gen);
  }
  if (e->nrun) {
    if (picadd(&live,e)) { picstop(); return; }
    picsetfree(curset);
    curset = NULL;
    if (!stale) stale = 1;
  }
}

/* A variable or a collection is released: what is drawn next under its name is
   something else */

static void picgone (struct piclist *l, const char *key) {
struct picent *e=NULL;
gaint i;

  for (i=l->n-1; i>=0; i--) {
    if (strcmp(l->e[i]->key,key)) continue;
    if (e==NULL) {
      e = picnew(PIC_DROP);
      if (e==NULL) { picstop(); return; }
    }
    l->e[i]->ended = e->num;
    picdrop(l,i);
  }
}

/* The last command so far. Then, when undo has put all settings back that the
   commands from num0 to num1 made: those are over. Colours, fonts and the like
   are not among them. */

gaint gapicnumber (void) {
  return (picnum);
}

void gapicundone (gaint num0, gaint num1) {
struct picent *e;
gaint i,j,k;

  for (i=j=0; i<all.n; i++) {
    e = all.e[i];
    if (e->kind==PIC_SET && e->num>num0 && e->num<=num1 && e->how!=OPT_KEPT && e->how!=OPT_NUMBER &&
        e->how!=OPT_FONT && e->how!=OPT_HERSHEY && e->how!=OPT_BACK && e->how!=OPT_MAPS) {
      for (k=live.n-1; k>=0; k--) if (live.e[k]==e) picdrop(&live,k);
      picentfree(e);
    }
    else all.e[j++] = e;
  }
  all.n = j;
  if (lastreset>num0 && lastreset<=num1)           /* the one before it counts again */
    for (lastreset=lastreinit, i=0; i<all.n; i++)
      if (all.e[i]->kind==PIC_SET && all.e[i]->how==OPT_RESET && all.e[i]->num>lastreset) lastreset = all.e[i]->num;
  stale = 2;
}

/* The options are back that "reset settings keep" had put aside.  That is as if the
   commands that had set them had been given once more. */

void gapicback (void) {
  if (!isaside) return;
  for ( ; aside.n; picdrop(&aside,0)) {
    aside.e[0]->num = picnum+1;
    if (picadd(&all,aside.e[0])) { picstop(); return; }
    picnum++;
  }
  isaside = 0;
  picsetfree(curset);
  curset = NULL;
  stale = 2;
}

/* Put them aside.  Those that no reset changes, such as colors, are not among them.
   They are copies: undo in the script may take a setting out of the list, and it is
   back all the same when the script has ended. */

static struct picent *picsetcopy (const struct picent *o) {
struct picent *e=(struct picent *)calloc(1,sizeof(struct picent));
gaint i,bytes=0;
  if (e==NULL) return (NULL);
  e->kind = PIC_SET;
  e->how = o->how;
  e->value = o->value;
  e->len = o->len;
  e->key = o->key;
  e->cmd = piccopy(o->cmd,strlen(o->cmd));
  for (i=0; i<o->nrun; i++) bytes += o->run[i].len;
  if (bytes) {
    e->run = (struct picrun *)malloc(sizeof(struct picrun)*o->nrun);
    e->val = (unsigned char *)malloc(bytes);
    if (e->run && e->val) {
      memcpy(e->run,o->run,sizeof(struct picrun)*o->nrun);
      memcpy(e->val,o->val,bytes);
      e->nrun = o->nrun;
    }
  }
  if (e->cmd==NULL || e->nrun<o->nrun) { picentfree(e); return (NULL); }
  return (e);
}

static void picaside (void) {
struct picent *e;
gaint i;
  if (isaside) return;
  isaside = 1;
  for (i=0; i<live.n; i++) {
    e = live.e[i];
    if (e->kind!=PIC_SET || picisin(e->key,"clear canvas reset") || e->how==OPT_KEPT || e->how==OPT_NUMBER ||
        e->how==OPT_BACK || e->how==OPT_VPAGE) continue;
    e = picsetcopy(e);
    if (e==NULL || picadd(&aside,e)) { picentfree(e); picstop(); return; }
  }
}

/* Is one of those it released wanted? */

static gaint picends (struct picent *e) {
gaint i;
  for (i=0; i<all.n && all.e[i]!=e; i++) if (all.e[i]->mark && all.e[i]->ended==e->num) return (1);
  return (0);
}

/* Does display write a file with the output type that was set? */

static gaint picwrites (void) {
  if (before.gout0==1 || before.gout0==2) return (0);
  return (before.gout0==3 || before.gout2a==7 || (before.gout2a>=12 && before.gout2a<=15) ||
          before.goutstn==8 || before.goutstn==9);
}

/* A command has ended */

void gapicend (gaint rc, struct gacmn *pcm) {
struct picent *e;
struct picset *needs;
char w1[24],w2[24];
const char *name;
gaint i,j,k,gen,drew,past;
gadouble words;

  if (picoff || replaying) return;
  if (leaf>1) { leaf--; return; }
  if (leaf==0) {                                   /* a script */
    if (cur) { cur->flags |= PIC_ENDED; cur = cur->up; }
    if (all.n>prunenext) picprune();
    return;
  }
  leaf = 0;
  picword(pend,0,w1,sizeof(w1));
  picword(pend,1,w2,sizeof(w2));
  if (!stale && memcmp(&before,pcm,sizeof(before))) stale = 1;
  drew = gxhdrawn(&gen);

  if ((name=picdefines(pend))!=NULL) {             /* also x = ts, though x is a command */
    if (rc==0) {
      needs = picneeds(pend);
      e = picnew(PIC_DEFINE);
      if (e==NULL) { picsetfree(needs); picstop(); return; }
      e->deps = needs;
      e->data[0] = calcs[0];
      calcs[0] = NULL;
      e->key = name;
      for (i=defs.n-1; i>=0; i--) if (!strcmp(defs.e[i]->key,name)) picdrop(&defs,i);
      if (picadd(&defs,e)) { picstop(); return; }
    }
  }
  else if (!strcmp(w1,"set")) { if (rc==0) picsetting(pcm); }
  else if (*pend=='!' || picisin(w1,"gxprint printim outxwd sdfwrite pdefwrite")) gapicflag(PIC_ACTS);
  else if (picisin(w1,"q query")) {
    if (picisin(w2,"pos dialog commands")) gapicflag(PIC_ACTS);
  }
  else if (!strcmp(w1,"undo")) {
    /* What began past the end of the plot is not in it any more. Nor are the
       frames begun after it, which have higher numbers, with the clears that
       began them. */
    gen = gxhplace(&words);
    for (i=0; i<all.n; i++)
      if (all.e[i]->kind==PIC_DRAW && all.e[i]->gen==gen && all.e[i]->words>=words) break;
    past = i;
    for (i=j=0; i<all.n; i++) {
      e = all.e[i];
      if (picshows(e) ? e->gen>gen || (e->gen==gen && i>=past) : e->how==OPT_CLEAR && e->gen>gen) {
        for (k=live.n-1; k>=0; k--) if (live.e[k]==e) picdrop(&live,k);
        picentfree(e);
      }
      else all.e[j++] = e;
    }
    all.n = j;
    stale = 2;
  }
  else if (picisin(w1,"clear c cc x")) {
    /* clear mask, clear button and the like leave the settings alone */
    if (rc==0 && (!*w2 || picisin(w2,"canvas norset") || memcmp(&before,pcm,sizeof(before))))
      picclear(pcm,OPT_CLEAR,picisin(w1,"cc x") || picisin(w2,"canvas norset") ? "canvas" : "clear",NULL);
  }
  else if (!strcmp(w1,"swap")) {
    /* In double buffering it begins a new page. Otherwise it is a clear that
       leaves the page as it is, which is no different when that is empty. */
    for (i=all.n-1; i>=0; i--) if (all.e[i]->kind==PIC_DRAW && all.e[i]->gen==pendgen) break;
    picclear(pcm,OPT_CLEAR,"clear",before.dbflg || i<0 ? "c" : NULL);
  }
  else if (!strcmp(w1,"reset") && !strcmp(w2,"settings")) {
    /* The page stays as it is. When that is empty, it is like a reset */
    if (rc==0) {
      picword(pend,2,w1,sizeof(w1));
      if (*w1) picaside();
      if (picoff) return;
      for (i=all.n-1; i>=0; i--) if (all.e[i]->kind==PIC_DRAW && all.e[i]->gen==pendgen) break;
      if (i<0) picclear(pcm,OPT_RESET,"reset","reset settings");
      else picsetting(pcm);
    }
  }
  else if (!strcmp(w1,"reset")) { picnoaside(); picclear(pcm,OPT_RESET,"reset",NULL); }
  else if (!strcmp(w1,"reinit")) {
    lastreset = lastreinit = picnum+1;
    picnoaside();
    opens.n = defs.n = colls.n = 0;
    stale = 2;
  }
  else if (picisin(w1,"open sdfopen xdfopen bpopen csopen")) {
    gapicflag(PIC_SHOWS);
    if (rc==0) {
      e = picnew(PIC_OPEN);
      if (e==NULL || picadd(&opens,e)) { picstop(); return; }
      picsetfree(curset);
      curset = NULL;
    }
  }
  else if (!strcmp(w1,"close")) {
    if (rc==0 && opens.n>0) {
      i = opens.e[opens.n-1]->num;
      opens.n--;
      e = picnew(PIC_CLOSE);
      if (e==NULL) { picstop(); return; }
      e->value = i;
      picsetfree(curset);
      curset = NULL;
    }
  }
  else if (picisin(w1,"d display")) {
    if (drew) { gapicflag(PIC_SHOWS); picdrawn(PIC_DRAW,gen,pcm); }
    else {
      if (picwrites()) gapicflag(PIC_ACTS);
      gen = gxhplace(&words);
      if (rc==0 || memcmp(&before,pcm,sizeof(before))) picdrawn(PIC_PASS,gen,pcm);
      if (rc && gen!=pendgen) picclear(pcm,OPT_CLEAR,"canvas","clear norset");  /* it had begun an animation */
    }
  }
  else if (!strcmp(w1,"undefine")) { if (rc==0) picgone(&defs,picname(pend,1)); }
  else if (!strcmp(w1,"modify")) {
    if (rc==0) {
      name = picname(pend,1);
      e = picnew(PIC_DEFINE);
      if (e==NULL || picadd(&defs,e)) { picstop(); return; }
      e->key = name;
    }
  }
  else if (picisin(w1,"coll collect")) {
    if (rc==0 && !strcmp(picname(pend,2),"free")) picgone(&colls,w2);
    else if (rc==0) {
      needs = picneeds(pend);
      e = picnew(PIC_COLL);
      if (e==NULL || picadd(&colls,e)) { picsetfree(needs); picstop(); return; }
      e->deps = needs;
      e->key = gakeep(w2,strlen(w2));
    }
  }
  else if (drew) picdrawn(PIC_DRAW,gen,pcm);       /* draw, and commands of plug-ins */
  else if (!strcmp(w1,"draw") && memcmp(&before,pcm,sizeof(before)))
    picdrawn(PIC_PASS,gxhplace(&words),pcm);       /* a map that is off still says where the plot is */

  if (!picoff && all.n>prunenext) picprune();
}

/* ---- the list ---- */

struct picline {
  const char *cmd;
  gaint fixed;                  /* there is no point in trying without: it drew */
  gaint keep;                   /* still in */
  gaint dear;                   /* not tried, as it would mean to calculate for long */
  gaint without;                /* left out of the trial about to start */
};

/* The script that stands for what it did, instead of the commands it ran: the
   outermost one that can. It has to be one that came with GrADS, or only set
   and draw, and to do nothing that a trial must not. */

static struct piccall *picunit (struct piccall *c) {
struct piccall *unit=NULL;
  for ( ; c; c=c->up)
    if ((c->flags & PIC_ENDED) && !(c->flags & (PIC_ACTS|PIC_OPENUP)) &&
        ((c->flags & PIC_LIBRARY) || !(c->flags & PIC_SHOWS))) unit = c;
  return (unit);
}

static void picmarkset (struct picset *s, gaint shows) {
struct picent *o;
gaint i;
  if (s) for (i=0; i<s->n; i++) if ((o=picfind(s->num[i])) && (shows || !picshows(o))) o->mark = 1;
}

static gaint picwith (struct picent *e, gaint gen) {       /* was something in frame gen drawn with it? */
gaint i;
  for (i=0; i<e->ngen; i++) if (e->gens[i]==gen) return (1);
  return (0);
}

/* The commands behind the picture of frame gen, in order. form is a sum of
     1  give every script by the commands it ran
     2  include the displays that drew nothing (gxout stat, print): the next one
        is an overlay all the same
     4  include displays from before the last clear that left something behind:
        a title drawn first goes where the plot was
   Returns how many, or -1. */

static gaint piclisting (gaint gen, gaint form, struct picline **out) {
struct picline *line;
struct picent *e,*o;
struct piccall *c;
gaint i,j,n,last=-1,shows=-1,back=0;

  for (i=0; i<all.n; i++) {
    e = all.e[i];
    e->mark = picwith(e,gen);
    if (!picshows(e)) continue;
    if (e->gen!=gen) e->mark = e->mark && (form&4);
    else e->mark = e->kind==PIC_DRAW || (form&2);
    if (e->kind==PIC_DRAW && e->gen==gen) last = i;
  }
  if (last<0) return (0);
  for (i=last+1; i<all.n; i++) all.e[i]->mark = 0;
  /* A background or a colour given afterwards still shows in print */
  for (i=0; i<live.n; i++)
    if ((live.e[i]->how==OPT_BACK || live.e[i]->how==OPT_NUMBER) && live.e[i]->num>all.e[last]->num)
      live.e[i]->mark = 1;
  for (i=last+1; i<all.n; i++) if (all.e[i]->mark) last = i;

  /* What those need in turn is further back, so one pass will do */
  for (c=calls; c; c=c->next) c->keep = -1;
  for (i=last; i>=0; i--) {
    e = all.e[i];
    if (!e->mark) continue;
    picmarkset(e->deps,form&4);
    if (picshows(e) && e->gen!=gen)
      for (j=0; j<i; j++) if (!picshows(all.e[j]) && picwith(all.e[j],e->gen)) all.e[j]->mark = 1;
    c = form&1 ? NULL : picunit(e->call);
    if (c && c->keep==-1) { picmarkset(c->deps,0); c->keep = -2; }
  }
  for (i=0; i<last; i++) {
    if (all.e[i]->kind==PIC_CLOSE && (o=picfind(all.e[i]->value)) && o->mark) all.e[i]->mark = 1;
    if (all.e[i]->kind==PIC_DROP && picends(all.e[i])) all.e[i]->mark = 1;
  }

  /* A background shows from the next clear on. The trials can't see that when
     it is black or white, so make sure that clear stays. */
  for (i=0; i<last && !(all.e[i]->kind==PIC_DRAW && all.e[i]->gen==gen); i++) {
    e = all.e[i];
    if (!e->mark || e->kind!=PIC_SET) continue;
    if (e->how==OPT_BACK) { back = 1; shows = -1; }
    if (back && (e->how==OPT_CLEAR || e->how==OPT_RESET)) shows = i;
  }

  line = (struct picline *)calloc(last+1,sizeof(struct picline));
  if (line==NULL) return (-1);
  for (i=n=0; i<=last; i++) {
    e = all.e[i];
    if (!e->mark) continue;
    c = form&1 ? NULL : picunit(e->call);
    j = c && c->keep>=0 ? c->keep : n++;           /* the line for it */
    if (c) c->keep = j;
    line[j].cmd = c ? c->cmd : e->cmd;
    line[j].keep = 1;
    if ((e->kind==PIC_DRAW && e->gen==gen) || i==shows) line[j].fixed = 1;
  }
  *out = line;
  return (n);
}

/* ---- the trials: in the other GrADS ---- */

enum { TRIAL_SAME=0, TRIAL_OTHER=1, TRIAL_FAILED=2,
       TRIAL_LABEL=3,            /* the same apart from the GrADS label and the time */
       TRIAL_DEAR=4,             /* gave up: it would have had to calculate for long */
       TRIAL_BLIND=8 };          /* added to the others: looking ahead is no use */

/* What has been calculated for the picture already */

static const struct piccalc **known=NULL;
static gaint nknown=0;
static gaint lastknown=-1;       /* the one used last */
static gadouble longest=1.0e30;  /* seconds that a calculation may take in this trial */

static char *picread (const char *name, size_t *len) {
FILE *f=fopen(name,"rb");
char *text=NULL;
long n;
  *len = 0;
  if (f==NULL) return (NULL);
  if (fseek(f,0L,SEEK_END)==0 && (n=ftell(f))>0 && fseek(f,0L,SEEK_SET)==0 &&
      (text=(char *)malloc((size_t)n))!=NULL && fread(text,1,(size_t)n,f)!=(size_t)n) {
    free(text);
    text = NULL;
  }
  fclose(f);
  if (text) *len = (size_t)n;
  return (text);
}

static void picknown (const char *name) {
const struct piccalc *rec,**more;
char *text;
size_t len,at;

  text = picread(name,&len);
  for (at=0; text && at+sizeof(struct piccalc)<=len; at+=rec->len) {
    rec = (const struct piccalc *)(text+at);
    if (rec->len<sizeof(struct piccalc) || rec->len>len-at) break;
    more = (const struct piccalc **)realloc(known,sizeof(struct piccalc *)*(nknown+1));
    if (more==NULL) break;
    known = more;
    known[nknown++] = rec;
  }
}

/* A result from its record. The scaling stays where it is, as that of a file does. */

static struct gagrid *picunpack (const char **from) {
const struct picgrid *g=(const struct picgrid *)*from;
struct gagrid *pgr;
gadouble *vals[4];
gaint i;

  *from += PICFILL(sizeof(struct picgrid));
  for (i=0; i<4; i++) {
    vals[i] = g->scal[i] ? (gadouble *)*from : NULL;
    *from += sizeof(gadouble)*g->scal[i];
  }
  pgr = gagnew();
  if (pgr==NULL) return (NULL);
  *pgr = g->grid;
  pgr->pfile = NULL;
  pgr->pvar = NULL;
  pgr->exprsn = NULL;
  pgr->alocf = 0;
  pgr->igrab = convs[g->conv[0]]; pgr->iabgr = convs[g->conv[1]];
  pgr->jgrab = convs[g->conv[2]]; pgr->jabgr = convs[g->conv[3]];
  pgr->ivals = vals[0]; pgr->iavals = vals[1]; pgr->jvals = vals[2]; pgr->javals = vals[3];
  if (gagroom(pgr)) {
    gagfre(pgr);
    return (NULL);
  }
  if (pgr->idim<0) return (pgr);                   /* its value came with the grid */
  memcpy(pgr->grid,*from,sizeof(gadouble)*g->size);
  *from += sizeof(gadouble)*g->size;
  memcpy(pgr->umask,*from,g->size);
  *from += PICFILL(g->size);
  return (pgr);
}

static const struct piccalc *pichave (gaint kind, const char *key) {
gaint i;
  for (i=0; key && i<nknown; i++)
    if (known[i]->kind==kind && known[i]->n && !strcmp(PICKEY(known[i]),key)) { lastknown = i; return (known[i]); }
  return (NULL);
}

/* The next record of this kind with this expression after the last one used,
   or any: what the calculation was for the picture */

static const struct piccalc *piclike (gaint kind, const char *expr) {
const struct piccalc *rec=NULL;
gaint i;
  for (i=0; i<nknown; i++) {
    if (known[i]->kind!=kind || strcmp(PICEXPR(known[i]),expr)) continue;
    if (rec==NULL) rec = known[i];
    if (i>lastknown) { lastknown = i; return (known[i]); }
  }
  return (rec);
}

/* Is a dimension one of two? */

static gaint picamong (gaint d, const gaint *dims) {
  return (d>=0 && (d==dims[0] || d==dims[1]));
}

/* Can the picture not be the same, going by the axes of a calculation? They are
   the dimensions that the results had (rec->rdim), which need not be all that
   varied. */

static gaint picaxes (const struct piccalc *rec, struct gastat *pst) {
struct dt a,b;
gaint k,d,dims[2];
  dims[0] = pst->idim;
  dims[1] = pst->jdim;
  for (k=0; k<2; k++) {
    d = rec->rdim[k];
    if (d<0) continue;
    if (!picamong(d,dims)) return (1);
    if (d==3) {
      a = rec->tmin; b = rec->tmax;
      if (ga_minutes(&(pst->tmin),&a)!=0 || ga_minutes(&(pst->tmax),&b)!=0) return (1);
    }
    else if (fabs(rec->dmin[d]-pst->dmin[d])+fabs(rec->dmax[d]-pst->dmax[d])>
             0.02*fabs(rec->dmax[d]-rec->dmin[d])) return (1);
  }
  return (0);
}

/* Does an expression give something else in the dimensions of this trial than
   it gave in those of the picture? Tells from two places on the axes, which
   takes little time. Returns 1 if so, and 0 if there is no telling. */

static gaint picpoints (const char *expr, struct gastat *pst, const struct piccalc *rec) {
static const gadouble at[2]={0.37,0.71};
struct gastat s[2];
struct dt when;
char *copy,*part,*next;
gadouble v[2],x,*vals;
gaint rc[2],defined[2],varies[2],dims[2],i,k,d,other=0;

  for (k=0; k<2 && !other; k++) {
    s[0] = s[1] = *pst;                            /* this trial, and the picture */
    for (d=0; d<5; d++) if (d!=3) { s[1].dmin[d] = rec->dmin[d]; s[1].dmax[d] = rec->dmax[d]; }
    s[1].tmin = rec->tmin;
    s[1].tmax = rec->tmax;
    s[1].idim = rec->idim;
    s[1].jdim = rec->jdim;
    for (i=0; i<2; i++) {
      d = rec->rdim[i];
      if (d<0) continue;
      if (d==3) {
        vals = pst->pfid->abvals[3];
        when = rec->tmin; x = t2gr(vals,&when);
        when = rec->tmax; x += (t2gr(vals,&when)-x)*at[k];
        gr2t(pst->pfid->grvals[3],floor(x+0.5),&when);
        s[0].tmin = s[0].tmax = s[1].tmin = s[1].tmax = when;
      } else {
        x = rec->dmin[d]+(rec->dmax[d]-rec->dmin[d])*at[k];
        x = floor(pst->pfid->ab2gr[d](pst->pfid->abvals[d],x)+0.5);           /* a point of the grid */
        x = pst->pfid->gr2ab[d](pst->pfid->grvals[d],x);
        s[0].dmin[d] = s[0].dmax[d] = s[1].dmin[d] = s[1].dmax[d] = x;
      }
    }
    for (i=0; i<2; i++) {                          /* what still varies */
      dims[0] = s[i].idim;
      dims[1] = s[i].jdim;
      if (picamong(dims[0],rec->rdim)) dims[0] = -1;
      if (picamong(dims[1],rec->rdim)) dims[1] = -1;
      s[i].idim = dims[0]>=0 ? dims[0] : dims[1];
      s[i].jdim = dims[0]>=0 ? dims[1] : -1;
    }
    copy = piccopy(expr,strlen(expr));
    if (copy==NULL) return (0);
    for (part=copy; part && !other; part=next) {
      next = strchr(part,';');
      if (next) *next++ = '\0';
      for (i=0; i<2; i++) {
        v[i] = 0.0;
        defined[i] = varies[i] = 0;
        s[i].type = 1;
        s[i].result.pgr = NULL;
        dims[0] = s[i].idim;
        dims[1] = s[i].jdim;
        rc[i] = gaexpr(part,&s[i]);
        s[i].idim = dims[0];
        s[i].jdim = dims[1];
        if (rc[i]) continue;
        if (s[i].type!=1) rc[i] = 1;
        else if (s[i].result.pgr->idim>=0) varies[i] = 1;
        else if (*(s[i].result.pgr->umask)) { defined[i] = 1; v[i] = *(s[i].result.pgr->grid); }
        gafree(&s[i]);
      }
      other = rc[0]!=rc[1] || (!rc[0] && (varies[0]!=varies[1] || defined[0]!=defined[1] || v[0]!=v[1]));
    }
    free(copy);
  }
  return (other);
}

/* This trial has to calculate something. If that took long for the picture, tell
   without it that the picture is another one, or give the trial up. If not, it
   may take longer here all the same: without set x 1, say, display would go
   through all times. Then stop on the way. */

static gaint picgiveup;

#if PIC_TRIALS
static void piclate (int sig) {
  (void)sig;
  _exit(picgiveup);
}
#endif

static void pictimer (gadouble seconds) {
#if PIC_TRIALS
struct itimerval t;
  memset(&t,0,sizeof(t));
  t.it_value.tv_sec = (time_t)seconds;
  t.it_value.tv_usec = (suseconds_t)((seconds-floor(seconds))*1.0e6);
  if (seconds>0.0) signal(SIGALRM,piclate);
  setitimer(ITIMER_REAL,&t,NULL);
#else
  (void)seconds;
#endif
}

static void picmiss (gaint kind, const char *expr, struct gastat *pst) {
const struct piccalc *rec=piclike(kind,expr);

  if (rec==NULL || longest>1.0e29) return;
  picgiveup = kind==CALC_DISPLAY && picaxes(rec,pst) ? TRIAL_OTHER : TRIAL_DEAR;
  if (rec->seconds<=longest) { pictimer(longest*3.0+rec->seconds*3.0); return; }
  if (picgiveup==TRIAL_OTHER || picpoints(expr,pst,rec)) _exit(TRIAL_OTHER);
  _exit(TRIAL_DEAR);
}

/* A display is about to calculate. Returns 0 with the results in place when
   this is a trial that has them, and -1 otherwise. */

gaint gapicrecall (const char *expr, struct gastat *pst, struct gacmn *pcm) {
const struct piccalc *rec;
const char *at;
char *key;
gaint i;

  if (!replaying || nknown==0) return (-1);
  key = gapickey(expr,pst,pcm->undef,NULL);
  rec = pichave(CALC_DISPLAY,key);
  free(key);
  if (rec) {
    for (i=0, at=PICDATA(rec); i<rec->n; i++) {
      pcm->type[i] = 1;
      pcm->result[i].pgr = picunpack(&at);
      if (pcm->result[i].pgr==NULL) _exit(TRIAL_FAILED);
    }
    pcm->numgrd = pcm->relnum = rec->n;
    return (0);
  }
  picmiss(CALC_DISPLAY,expr,pst);
  return (-1);
}

/* The same for define: the file structure of the variable, or NULL */

struct gafile *gapicrecalled (const char *key, const char *expr, struct gastat *pst) {
const struct piccalc *rec;
const struct picvar *v;
struct gafile *pfi;
const char *at;
gaint i;

  if (!replaying || nknown==0) return (NULL);
  rec = pichave(CALC_DEFINE,key);
  if (rec==NULL) {
    picmiss(CALC_DEFINE,expr,pst);
    return (NULL);
  }
  v = (const struct picvar *)PICDATA(rec);
  at = PICDATA(rec)+PICFILL(sizeof(struct picvar));
  pfi = (struct gafile *)galloc(sizeof(struct gafile),"picvar");
  if (pfi==NULL) _exit(TRIAL_FAILED);
  *pfi = v->file;
  for (i=0; i<5; i++) {
    pfi->gr2ab[i] = convs[v->conv[i][0]];
    pfi->ab2gr[i] = convs[v->conv[i][1]];
    pfi->grvals[i] = (gadouble *)galloc(sizeof(gadouble)*(v->scal[i][0]+1),"picvarg");
    pfi->abvals[i] = (gadouble *)galloc(sizeof(gadouble)*(v->scal[i][1]+1),"picvara");
    if (pfi->grvals[i]==NULL || pfi->abvals[i]==NULL) _exit(TRIAL_FAILED);
    memcpy(pfi->grvals[i],at,sizeof(gadouble)*v->scal[i][0]);
    at += sizeof(gadouble)*v->scal[i][0];
    memcpy(pfi->abvals[i],at,sizeof(gadouble)*v->scal[i][1]);
    at += sizeof(gadouble)*v->scal[i][1];
  }
  pfi->sbuf = NULL;
  pfi->rbuf = (gadouble *)galloc(sizeof(gadouble)*v->size,"picvard");
  pfi->ubuf = (char *)galloc(v->size,"picvaru");
  if (pfi->rbuf==NULL || pfi->ubuf==NULL) _exit(TRIAL_FAILED);
  memcpy(pfi->rbuf,at,sizeof(gadouble)*v->size);
  memcpy(pfi->ubuf,at+sizeof(gadouble)*v->size,v->size);
  return (pfi);
}

/* Comparing two pictures: this one, and the records of another, each with its
   length before it */

struct piccmp {
  const char *at,*end;           /* the other one, from here on */
  gaint nolabel;                 /* leave the GrADS label and the time out */
  const float *rec;              /* a record of it */
};

static gaint picnext (struct piccmp *c) {          /* the next record; its length, 0 at the end */
float len;
  for (;;) {
    if (c->end-c->at<(long)sizeof(float)) return (0);
    memcpy(&len,c->at,sizeof(float));
    if (!(len>=1.0) || (gadouble)len*sizeof(float)>(gadouble)(c->end-c->at)-sizeof(float)) return (0);
    c->rec = (const float *)c->at+1;
    c->at += sizeof(float)*((size_t)len+1);
    if (!(c->nolabel && c->rec[0]=='G')) return ((gaint)len);
  }
}

static gaint piccompare (void *ctx, const float *rec, gaint n) {
struct piccmp *c=(struct piccmp *)ctx;
gadouble eps;
gaint i;

  if (c->nolabel && rec[0]=='G') return (0);
  if (picnext(c)!=n || c->rec[0]!=rec[0]) return (2);
  for (i=1; i<n; i++) {
    /* Coordinates may differ by less than any print shows. Where the
       characters of a scaled font go depends a little on who measures them. */
    eps = 0.0001;
    if (rec[0]=='T' && (i==2 || i==3)) eps = 0.03;
    if (rec[0]=='F' || rec[0]=='C' || rec[0]=='B') eps = 0.0;
    if (fabs((gadouble)c->rec[i]-(gadouble)rec[i])>eps) return (2);
  }
  return (0);
}

/* Is the picture the other one? */

static gaint picsame (const char *other, size_t len) {
struct piccmp c;
gaint rc=1;

  c.rec = NULL;
  for (c.nolabel=0; c.nolabel<2 && other; c.nolabel++) {
    c.at = other;
    c.end = other+len;
    rc = gxhwalk(piccompare,&c);
    if (rc==0 && picnext(&c)>0) rc = 1;
    if (rc==0) return (c.nolabel ? TRIAL_LABEL : TRIAL_SAME);
  }
  return (TRIAL_OTHER);
}

/* Most of those that are not show it soon. Look while it is being drawn, each
   time twice as much has been. That goes wrong when something later still
   changes what is drawn already, as set background does, or a colour that was
   there before the picture. So look at the picture with all of its commands
   first, before those that could do that as well (which is 2 then). If it seems
   to be another one, though it turns out the same, there is no looking ahead. */

static struct piccmp ahead;
static gaint aheadnext=100;
static gaint aheadwhich=0;
static gaint aheadblind=0;

static gaint piclook (void) {
struct piccmp c=ahead;
  if (gxhdouble()) return (aheadnext);             /* a frame that does not stay */
  if (!aheadblind && gxhwalk(piccompare,&c)==2) {
    if (aheadwhich==1) _exit(TRIAL_OTHER);
    aheadblind = 1;
  }
  aheadnext *= 2;
  return (aheadnext);
}

static void piclookbefore (const char *cmd) {
struct piccmp c=ahead;
char w[2][24];
gaint i;
  for (i=0; i<2; i++) picword(cmd,i,w[i],sizeof(w[i]));
  if (!strcmp(w[0],"set") ? !picisin(w[1],"rgb lwid tile font hershey background display") :
      picisin(w[0],"d display draw define q query open sdfopen xdfopen bpopen csopen close undefine modify coll collect "
                   "c clear cc x swap reset")) return;
  if (!aheadblind && !gxhdouble() && gxhwalk(piccompare,&c)==2) aheadblind = 1;
}

/* Add one file to the end of another */

static void picappend (const char *name, FILE *from) {
char part[65536];
size_t n;
FILE *f=fopen(name,"ab");
  if (f==NULL) return;
  rewind(from);
  while ((n=fread(part,1,sizeof(part),from))>0) if (fwrite(part,1,n,f)!=n) break;
  fclose(f);
}

static gaint picputrec (void *ctx, const float *rec, gaint n) {
float len=(float)n;
  return (fwrite(&len,sizeof(float),1,(FILE *)ctx)!=1 ||
          fwrite(rec,sizeof(float),n,(FILE *)ctx)!=(size_t)n);
}

/* Write what the picture is made of to a file */

static gaint picsave (const char *name) {
FILE *f=fopen(name,"wb");
gaint rc;
  if (f==NULL) return (1);
  rc = gxhwalk(picputrec,f);
  if (fclose(f)) rc = 1;
  return (rc);
}

/* A trial: run the commands in a file and compare the picture. The file has
   the name of the picture to compare with; that of a file to write this one to,
   or nothing; the seconds that a calculation may take, and whether to look
   while it draws; and the commands. The answer is the exit status. What was
   calculated for the picture is in the file calc in the same directory, and in
   the one named as the picture to compare with, with .calc after it. If there
   was no limit to the calculations and the picture is the same, those that
   this trial had to make are added to it, for the others. */

gaint gapicreplay (const char *file, struct gacmn *pcm) {
char *line=NULL,target[4096],save[4096],name[4200],*other;
size_t size=0,len;
gaint look=0,i,rc;
const struct piccalc *rec;
struct gadefn *pdf;
FILE *f,*out;

  replaying = 1;
  gxhundoset(0);
  f = fopen(file,"r");
  if (f==NULL) return (TRIAL_FAILED);
  if (fgets(target,sizeof(target),f)==NULL || fgets(save,sizeof(save),f)==NULL ||
      gagetline(f,&line,&size)<0 || sscanf(line,"%lg %d",&longest,&look)!=2) { fclose(f); return (TRIAL_FAILED); }
  target[strcspn(target,"\n")] = '\0';
  save[strcspn(save,"\n")] = '\0';
  storing = longest>1.0e29;
  strcpy(name,file);
  if (strrchr(name,'/')) strcpy(strrchr(name,'/')+1,"calc");
  picknown(name);
  snprintf(name,sizeof(name),"%s.calc",*save ? save : target);
  if (!*save) picknown(name);
  other = picread(target,&len);
  aheadwhich = other ? look : 0;
  if (aheadwhich) {
    ahead.at = other;
    ahead.end = other+len;
    gxhwatch(piclook,aheadnext);
  }
  out = storing ? tmpfile() : NULL;
  while (gagetline(f,&line,&size)>=0) {
    pcm->sig = 0;
    if (aheadwhich==2) piclookbefore(line);
    gacmd(line,pcm,0);
    for (i=0; i<2; i++) {                          /* what it had to calculate */
      rec = (const struct piccalc *)calcs[i];
      if (rec && out && rec->kind==CALC_DISPLAY) fwrite(rec,1,rec->len,out);
      if (rec && out && rec->kind==CALC_DEFINE) {
        for (pdf=pcm->pdf1; pdf && picvalues(rec,pdf->abbrv,pcm)!=pdf; pdf=pdf->pforw) ;
        picwritedef(out,rec,pdf);
      }
      picunkeep(&calcs[i]);
    }
  }
  gxhwatch(NULL,0);
  free(line);
  fclose(f);
  if (*save && picsave(save)) return (TRIAL_OTHER);          /* no picture */
  rc = picsame(other,len);
  if (out && ftell(out)>0 && (rc==TRIAL_SAME || rc==TRIAL_LABEL)) picappend(name,out);
  return (rc+(aheadblind ? TRIAL_BLIND : 0));
}

/* ---- the trials: here ---- */

#if PIC_TRIALS

#define PICWAYS 8                /* most trials at a time */

#define PICLONG 0.3              /* seconds that a calculation may take in most trials */

struct pictrial {
  pid_t pid;
  gaint what;                   /* what it tries to do without */
  gaint status;                 /* TRIAL_..., -1 while running, -2 cut short */
  gadouble rss;                 /* memory it took, bytes */
};

struct pictry {                 /* everything about the trials for one picture */
  struct picline *line;
  gaint n;
  char dir[1024];
  const char *target;           /* name of the picture to compare with */
  char page[32];                /* start-up option for the page, or its shape */
  struct gacmn *pcm;
  gadouble until;               /* when to stop, */
  gadouble dearuntil;           /* and with those that calculate for long */
  gadouble longest;             /* seconds that a calculation may take */
  gaint look;                   /* 1: a trial ends when it sees that the picture is another one, */
                                /* 2: it finds out whether that works */
  gaint threads;
  gaint cut;                    /* it was time, or Ctrl-C */
  gaint done;                   /* trials so far, for the progress line */
};

static gadouble picclock (void) {
struct timespec t;
  clock_gettime(CLOCK_MONOTONIC,&t);
  return (t.tv_sec + t.tv_nsec*1e-9);
}

/* Start a trial, with the lines that are in and not to be left out */

static void picstart (struct pictry *t, gaint slot, const char *save, gaint threads, struct pictrial *trial) {
char name[1200],*args[10];
FILE *f;
gaint i,k=0;

  trial->status = -2;
  trial->rss = 0.0;
  snprintf(name,sizeof(name),"%s/list%d",t->dir,(int)slot);
  f = fopen(name,"w");
  if (f==NULL) return;
  fprintf(f,"%s\n%s\n%g %d\n",t->target,save ? save : "",t->longest,(int)t->look);
  for (i=0; i<t->n; i++)
    if (t->line[i].keep && !t->line[i].without) fprintf(f,"%s\n",t->line[i].cmd);
  if (fclose(f)) return;
  if (*t->page!='-') args[k++] = "-ba";
  args[k++] = t->page;
  args[k++] = "-d"; args[k++] = t->pcm->gxdopt;    /* not opened in batch mode, but asked about fonts */
  args[k++] = "-h"; args[k++] = t->pcm->gxpopt;
  args[k++] = "--replay"; args[k++] = name;
  args[k] = NULL;
  trial->pid = ga_spawn_self(args,threads);
  if (trial->pid>0) trial->status = -1;
}

/* Wait until one of n trials ends. When it is time or Ctrl-C was pressed, stop
   them and return 1. */

static gaint picwait (struct pictry *t, struct pictrial *trial, gaint n) {
struct timespec nap = {0,1000000};
struct rusage use;
gaint i,st,any,running;
pid_t pid;

  for (;;) {
    any = running = 0;
    for (i=0; i<n; i++) {
      if (trial[i].status!=-1) continue;
      pid = wait4(trial[i].pid,&st,WNOHANG,&use);
      if (pid==0 || (pid<0 && errno==EINTR)) { running = 1; continue; }
      trial[i].status = pid>0 && WIFEXITED(st) ? WEXITSTATUS(st) : TRIAL_FAILED;
#ifdef __APPLE__
      trial[i].rss = (gadouble)use.ru_maxrss;
#else
      trial[i].rss = (gadouble)use.ru_maxrss*1024.0;
#endif
      any = 1;
      gaprogstep(++t->done);
    }
    if (any || !running) return (0);
    if (gaqsig() || picclock()>t->until) break;
    gaprogpulse();
    nanosleep(&nap,NULL);
    if (nap.tv_nsec<20000000) nap.tv_nsec += nap.tv_nsec/8;
  }
  for (i=0; i<n; i++) if (trial[i].status==-1) {
    kill(trial[i].pid,SIGKILL);
    while (waitpid(trial[i].pid,&st,0)<0 && errno==EINTR) ;
    trial[i].status = -2;
  }
  t->cut = 1;
  return (1);
}

/* Try the picture without several lines at once. The same picture: they are
   out. If not, and halves is set, try halves of them. Returns what the trial of
   all of them said. */

static gaint picwithout (struct pictry *t, const gaint *group, gaint n, gaint halves) {
struct pictrial trial;
gaint i;

  if (n<1 || t->cut) return (-2);
  for (i=0; i<n; i++) t->line[group[i]].without = 1;
  picstart(t,0,NULL,t->threads,&trial);
  for (i=0; i<n; i++) t->line[group[i]].without = 0;
  picwait(t,&trial,1);
  if (trial.status==TRIAL_SAME) for (i=0; i<n; i++) t->line[group[i]].keep = 0;
  else if (halves && n>1) {
    picwithout(t,group,n/2,1);
    picwithout(t,group+n/2,n-n/2,1);
  }
  return (trial.status);
}

/* Try to do without each of n lines, several at a time, as long as there is
   time. told is what the trials said, or -2 for one that was not made. */

static void picmany (struct pictry *t, gaint ways, const gaint *lines, gaint n, gaint *told) {
struct pictrial trial[PICWAYS];
gaint i,next=0,busy=0;

  for (i=0; i<n; i++) told[i] = -2;
  for (i=0; i<ways; i++) trial[i].status = -2;
  for (;;) {
    for (i=0; i<ways && next<n && picclock()<t->until; i++) {
      if (trial[i].status==-1) continue;
      trial[i].what = next;
      t->line[lines[next]].without = 1;
      picstart(t,i,NULL,1,&trial[i]);
      t->line[lines[next]].without = 0;
      if (trial[i].status==-1) busy++;
      next++;
    }
    if (busy==0 || picwait(t,trial,ways)) break;
    for (i=0; i<ways; i++) if (trial[i].status>=0) {
      told[trial[i].what] = trial[i].status;
      trial[i].status = -2;
      busy--;
    }
  }
}

/* When one file is all it takes, the others can only go together with the set
   dfile that turned to it. Returns 1 if they did. */

static gaint piconefile (struct pictry *t, gaint *group) {
char w[2][24];
gaint i,j,n,m;

  for (i=m=0; i<t->n; i++) {                       /* the files first, then the set dfile */
    picword(t->line[i].cmd,0,w[0],sizeof(w[0]));
    if (t->line[i].keep && picisin(w[0],"open sdfopen xdfopen bpopen csopen")) group[m++] = i;
  }
  for (i=0, n=m; i<t->n; i++) {
    for (j=0; j<2; j++) picword(t->line[i].cmd,j,w[j],sizeof(w[j]));
    if (t->line[i].keep && !strcmp(w[0],"set") && !strcmp(w[1],"dfile")) group[n++] = i;
  }
  if (m<2 || n==m) return (0);
  for (i=0; i<m && !t->cut; i++) {                 /* the first in the group stays */
    if (picwithout(t,group+1,n-1,0)==TRIAL_SAME) return (1);
    j = group[0];
    if (i+1<m) { group[0] = group[i+1]; group[i+1] = j; }
  }
  return (0);
}

/* Leave out every line that makes no difference. Each is tried by itself, and
   those that seem superfluous then go together. As that can make others
   superfluous, repeat until nothing goes. A line without which something has to
   be calculated anew, and that takes long, is tried last, if there is time: most
   is how long the calculations of the picture took. Such a line is not tried
   twice. Sets left to how many there was no time for otherwise, and dear to how
   many of these. */

static void picreduce (struct pictry *t, gaint ways, gadouble most, gaint *left, gaint *dear) {
gaint *lines,*group,*told,*settled,i,n,m,rc,gone;

  for (i=n=0; i<t->n; i++) if (!t->line[i].fixed) n++;
  *left = n;
  *dear = 0;
  lines = (gaint *)malloc(sizeof(gaint)*(t->n+1));
  group = (gaint *)malloc(sizeof(gaint)*(t->n+1));
  told = (gaint *)malloc(sizeof(gaint)*(t->n+1));
  settled = (gaint *)calloc(t->n+1,sizeof(gaint));
  gaprogtotal(2+2*n);
  while (lines && group && told && settled) {
    for (i=m=0; i<t->n; i++) if (t->line[i].keep && !t->line[i].fixed && !settled[i]) lines[m++] = i;
    t->longest = PICLONG;
    picmany(t,ways,lines,m,told);
    for (i=n=*left=0; i<m; i++) {
      if (told[i]==TRIAL_SAME) group[n++] = lines[i];
      if (told[i]==-2) (*left)++;
    }
    if (gaqsig()) break;
    if (*left) {                                   /* time's up, but these must still be tried together */
      t->cut = 0;
      t->until = picclock()+3.0;
    }
    t->longest = 1.0e30;
    picwithout(t,group,n,1);
    gone = n;
    for (i=0; i<m && !t->cut; i++) {
      if (told[i]!=TRIAL_DEAR) continue;
      rc = -2;
      if (*left==0 && picclock()+most*1.3<t->dearuntil) rc = picwithout(t,&lines[i],1,0);
      if (rc==TRIAL_SAME) { gone++; continue; }
      settled[lines[i]] = 1;                       /* needed, or there is no telling */
      if (rc<0) {
        t->line[lines[i]].dear = 1;
        (*dear)++;
      }
    }
    if (*left || t->cut) break;
    if (gone==0 && !piconefile(t,group)) break;
  }
  free(lines);
  free(group);
  free(told);
  free(settled);
}

#endif   /* PIC_TRIALS */

/* ---- putting it together ---- */

#define PICSECONDS 10.0          /* how long to try, unless told, */
#define PICDEAR 3.0              /* and for commands that mean to read the data and calculate again */

enum { PICT_UNTRIED=1,          /* not tried, as asked, or it was not possible */
       PICT_SLOW,               /* no time to draw it anew */
       PICT_OTHER,              /* drawn anew: another picture */
       PICT_SAME };             /* the same picture */

/* The last list given stays, so that q commands and then gxprint does the
   work once. It is good until something is drawn, set, or undone. */

static struct picresult {
  char **cmd;
  gaint n;
  gaint how;                    /* PICT_... */
  gaint label;                  /* the same but for the GrADS label */
  gaint left;                   /* lines there was no time to try */
  gaint dear;                   /* lines not tried, as it would mean to calculate for long: */
  gadouble most;                /* so many seconds. These are: */
  char which[200];
  char anim[100];               /* the animation that it is the last frame of */
  gadouble seconds;             /* it was given */
  gaint gen,num;                /* the picture it is for */
  gadouble words;
} result;

/* Find the commands, into result. Returns 1, with a message, if there are
   none to give, and also when it was interrupted. given: the user said how many
   seconds, and does not mind waiting. */

static gaint piccommands (struct gacmn *pcm, gadouble seconds, gaint given) {
struct picline *line=NULL;
struct piccall *c;
gaint gen,i,j,n;
gadouble words;
char anim[24];
#if PIC_TRIALS
struct pictry t;
struct pictrial trial;
const char *tmp;
char screen[1100],base[1100],name[1200];
gadouble t0,mem,dear;
gaint form,ways,lv;
#endif

  if (picoff) {
    gaprnt(0,"There was not enough memory to keep track of the commands\n");
    return (1);
  }
  gen = gxhpicture();
  if (gen<0) {
    gaprnt(0,"There is no picture: nothing was drawn since the last clear\n");
    return (1);
  }
  gxhplace(&words);
  if (result.n && result.gen==gen && result.num==picnum && result.words==words &&
      (result.seconds>=seconds || (result.how>=PICT_OTHER && result.left==0 && result.dear==0))) return (0);
  for (i=0; i<result.n; i++) free(result.cmd[i]);
  free(result.cmd);
  memset(&result,0,sizeof(result));

  n = piclisting(gen,0,&line);
  if (n<=0) {
    gaprnt(0,n ? "Memory allocation error\n" : "The commands of this picture are not known\n");
    return (1);
  }
  result.how = PICT_UNTRIED;
  for (i=all.n-1; i>=0 && !(all.e[i]->kind==PIC_DRAW && all.e[i]->gen==gen); i--) ;
  for (c=i>=0 ? all.e[i]->call : NULL; c && c->up; c=c->up) ;
  if (c && (c->flags & PIC_LIBRARY)) {
    picword(c->cmd,0,anim,sizeof(anim));
    if (!strcmp(anim,"animate") && !strstr(c->cmd," -gs ")) snprintf(result.anim,sizeof(result.anim),"%s",c->cmd);
  }
#if PIC_TRIALS
  tmp = getenv("TMPDIR");
  if (tmp==NULL || *tmp!='/' || strlen(tmp)>900) tmp = "/tmp";
  snprintf(t.dir,sizeof(t.dir),"%s/grads-commands-XXXXXX",tmp);
  picwritedata(NULL,gen,pcm,&dear,&result.most);
  if (seconds>0.0 && dear>seconds) result.how = PICT_SLOW;     /* there is no time to draw it even once */
  else if (seconds>0.0 && mkdtemp(t.dir)!=NULL) {
    snprintf(name,sizeof(name),"%s/calc",t.dir);
    picwritedata(name,gen,pcm,&dear,&result.most);
    snprintf(screen,sizeof(screen),"%s/screen",t.dir);
    snprintf(base,sizeof(base),"%s/base",t.dir);
    if (pcm->pxsize==11.0 && pcm->pysize==8.5) snprintf(t.page,sizeof(t.page),"-bl");
    else if (pcm->pxsize==8.5 && pcm->pysize==11.0) snprintf(t.page,sizeof(t.page),"-bp");
    else snprintf(t.page,sizeof(t.page),"%.17g",pcm->pxsize/pcm->pysize);
    t.pcm = pcm;
    t.target = screen;
    t.threads = ga_omp_get_threads();
    t.cut = 0;
    t.done = 0;
    t.longest = 1.0e30;
    t0 = picclock();
    t.until = t0+seconds;
    t.dearuntil = given ? t.until : t0+PICDEAR;
    lv = gaprogbeg("commands",0);
    /* First as they are. When that is not the picture, a script may depend on
       something it does not get this way, or something else played a part: be
       more literal. */
    for (form=0; form<8 && picsave(screen)==0; form++) {
      if (form==4 || form==5) continue;
      if (form) {
        free(line);
        line = NULL;
        n = piclisting(gen,form,&line);
        if (n<=0) break;
      }
      t.line = line;
      t.n = n;
      t.look = form&4 ? 0 : 2;                     /* that one draws in more than one frame */
      picstart(&t,0,base,t.threads,&trial);
      if (trial.status!=-1) break;                 /* this GrADS can't start another one */
      picwait(&t,&trial,1);
      if (t.cut) { result.how = gaqsig() ? PICT_UNTRIED : PICT_SLOW; break; }
      result.how = PICT_OTHER;
      if (t.look) t.look = trial.status<TRIAL_BLIND;
      trial.status %= TRIAL_BLIND;
      if (trial.status==TRIAL_SAME || (trial.status==TRIAL_LABEL && !(form&2))) {
        result.how = PICT_SAME;
        result.label = trial.status==TRIAL_LABEL;
        break;
      }
    }
    if (result.how==PICT_SAME) {
      /* From here on compare with the picture just drawn: a label that a
         display without output had taken away is back in it. */
      t.target = base;
      ways = t.threads<PICWAYS ? t.threads : PICWAYS;
      mem = ga_available_memory();
      while (ways>1 && trial.rss*ways>mem/3.0) ways--;
      picreduce(&t,ways,result.most,&result.left,&result.dear);
    } else if (form) {                             /* give the plain list then */
      free(line);
      line = NULL;
      n = piclisting(gen,0,&line);
    }
    gaprogend(lv);
    unlink(name);
    unlink(screen);
    unlink(base);
    snprintf(name,sizeof(name),"%s.calc",base);
    unlink(name);
    for (i=0; i<PICWAYS; i++) {
      snprintf(base,sizeof(base),"%s/list%d",t.dir,(int)i);
      unlink(base);
    }
    rmdir(t.dir);
  }
  if (gacut()) { free(line); return (1); }
#endif

  result.cmd = (char **)calloc(n>0 ? n : 1,sizeof(char *));
  if (result.cmd==NULL || line==NULL) {
    free(line);
    gaprnt(0,"Memory allocation error\n");
    return (1);
  }
  for (i=0; i<n; i++) if (line[i].keep) {
    result.cmd[result.n] = piccopy(line[i].cmd,strlen(line[i].cmd));
    if (result.cmd[result.n]) result.n++;
    j = (gaint)strlen(result.which);
    if (line[i].dear && j+strlen(line[i].cmd)+4<sizeof(result.which))
      snprintf(result.which+j,sizeof(result.which)-j,"%s%s",j ? ", " : "",line[i].cmd);
  }
  free(line);
  result.seconds = seconds;
  result.gen = gen;
  result.num = picnum;
  result.words = words;
  return (0);
}

/* Seconds that should do to try the rest */

static gadouble picenough (void) {
gadouble s = result.seconds*3.0;
  if (s<30.0) s = 30.0;
  if (s<result.most*(result.dear+2)*1.5) s = result.most*(result.dear+2)*1.5;
  return (ceil(s/30.0)*30.0);
}

/* What there is to say about the list: comments, as in a script. A script that
   reads them, or that they are written to, only gets what is amiss. */

static void picremark (gaint script, char *msg, size_t size) {
char more[120];
size_t n;
  snprintf(more,sizeof(more),"* (\"q commands %d\" takes up to %d seconds for it.)\n",
           (int)picenough(),(int)picenough());
  msg[0] = '\0';
  if (result.how==PICT_SAME && result.left)
    snprintf(msg,size,"* These draw the same picture%s. There was no time to try doing without %d of them.\n%s",
             result.label ? ", but for the GrADS label" : "",(int)result.left,more);
  else if (result.how==PICT_SAME && result.dear)
    snprintf(msg,size,"* These draw the same picture%s. This may not be needed, but to try\n"
                      "* means to read the data and calculate again: %s\n%s",
             result.label ? ", but for the GrADS label" : "",result.which,more);
  else if (result.how==PICT_SAME && result.label)
    snprintf(msg,size,"* These draw the same picture, but for the GrADS label in the corner.\n");
  else if (result.how==PICT_SAME && !script)
    snprintf(msg,size,"* These draw the same picture, and it takes all of them.\n");
  else if (result.how==PICT_UNTRIED)
    snprintf(msg,size,"* Not tried out: some of these may not be needed.\n");
  else if (result.how==PICT_SLOW)
    snprintf(msg,size,"* Not tried out, as drawing the picture again takes too long: some of these may\n"
                      "* not be needed.\n%s",more);
  else if (result.how==PICT_OTHER)
    snprintf(msg,size,"* In a new GrADS these did not draw quite the same picture: something else played\n"
                      "* a part, or a data file has changed.\n");
  n = strlen(msg);
  if (result.anim[0] && !script)
    snprintf(msg+n,size-n,"* It is the last one of the animation. For a script with all of them in a loop:\n"
                          "* %s -gs name\n",result.anim);
}

/* q commands <quick | seconds> */

gaint gapicquery (const char *arg, struct gacmn *pcm) {
char w[24],msg[1024],*end,*text;
gadouble seconds=PICSECONDS;
size_t len;
gaint i;

  picword(arg ? arg : "",0,w,sizeof(w));
  if (!strcmp(w,"quick")) seconds = 0.0;
  else if (*w) {
    seconds = strtod(w,&end);
    if (*end || !(seconds>=0.0)) {
      gaprnt(0,"Q COMMANDS error: expected nothing, quick, or a number of seconds\n");
      return (1);
    }
  }
  if (piccommands(pcm,seconds,*w!='\0')) return (0);        /* it has said why there are none */
  for (i=0; i<result.n; i++) {
    len = strlen(result.cmd[i]);
    text = piccopy(result.cmd[i],len+1);           /* with room for the line end */
    if (text==NULL) continue;
    text[len] = '\n';
    gaprnt(2,text);
    free(text);
  }
  picremark(gamsgbuffered(),msg,sizeof(msg));
  if (*msg) gaprnt(2,msg);
  return (0);
}

/* A command as a statement of a script: in quotes that it does not contain, or
   when it has both kinds, in pieces */

static void picquote (FILE *f, const char *cmd) {
size_t n;
char q;
  while (*cmd) {
    q = '\'';
    n = strcspn(cmd,"'");
    if (n==0 || (cmd[n] && !strchr(cmd,'"'))) { q = '"'; n = strcspn(cmd,"\""); }
    fprintf(f,"%c%.*s%c",q,(int)n,cmd,q);
    cmd += n;
  }
  fputc('\n',f);
}

#define PICHEAD "* Written by GrADS (gxprint): "

/* gxprint name.gs: the commands as a script */

gaint gapicwrite (const char *name, struct gacmn *pcm) {
char head[64],msg[512],*s;
FILE *f;
gaint i;

  /* Never write over a script that somebody else wrote */
  f = fopen(name,"r");
  if (f) {
    s = fgets(head,sizeof(head),f);
    fclose(f);
    if (s==NULL || strncmp(head,PICHEAD,strlen(PICHEAD))) {
      gaprntf (0,"GXPRINT error: %.1000s exists, and gxprint did not write it; give another name\n",name);
      return (1);
    }
  }
  if (piccommands(pcm,PICSECONDS,0)) {
    if (gacut()) gacutfile((char *)name,0);
    return (1);
  }
  f = fopen(name,"w");
  if (f==NULL) {
    gaprnt(0,"GXPRINT error: output error\n");
    return (1);
  }
  fprintf(f,"%sthe commands that drew a picture.\n",PICHEAD);
  fprintf(f,"* gxprint writes over this file when given its name again: keep changes under another name.\n");
  if (pcm->pxsize==8.5 && pcm->pysize==11.0) fprintf(f,"* It was a portrait page: start GrADS with -p.\n");
  else if (pcm->pxsize!=11.0 || pcm->pysize!=8.5)
    fprintf(f,"* The page had another shape: start GrADS with -a %.6g.\n",pcm->pxsize/pcm->pysize);
  picremark(1,msg,sizeof(msg));
  fprintf(f,"%s'reinit'\n",msg);
  for (i=0; i<result.n; i++) picquote(f,result.cmd[i]);
  i = ferror(f);
  if (fclose(f) || i) {
    gaprnt(0,"GXPRINT error: output error\n");
    return (1);
  }
  gaprntf (2,"Created GS file %.1000s\n",name);
  if (*msg) gaprnt(1,msg);
  return (0);
}
