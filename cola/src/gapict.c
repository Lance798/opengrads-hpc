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
   reported to be the same, it is. */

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
#include <time.h>
#include "grads.h"
#include "gx.h"
#include "gaomp.h"
#include "gatime.h"
#include "gapict.h"

#if !defined(_WIN32) && !defined(__GO32__) && !defined(SHRDOBJ)
#define PIC_TRIALS 1
#include <unistd.h>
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
  gaint gen;                    /* PIC_DRAW and PIC_PASS: the frame, and how much */
  gadouble words;               /* of the buffer was in use before it */
  gaint how;                    /* PIC_SET: the kind of option, OPT_... */
  gaint value;                  /* and what to compare it with */
  gaint len;                    /* OPT_FLAG: the bytes of the flag, value is where */
  char key[64];                 /* option (with number), or name defined */
  gaint ended;                  /* PIC_DEFINE, PIC_COLL: the PIC_DROP (undefine, free) after it */
  gaint nrun;                   /* the bytes of struct gacmn it changed */
  struct picrun *run;
  unsigned char *val;
  struct picset *deps;          /* what it needs itself (define, coll, clear) */
  gaint ngen,*gens;             /* the frames that something drawn with it is in */
  gaint mark;                   /* scratch */
};

struct piclist { struct picent **e; gaint n,max; };

static char pout[1256];                /* messages */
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
static gaint prunenext=1000;
static char *pend=NULL;                /* the command running */
static gadouble pendwords;             /* how much was drawn before it */
static gaint pendgen;                  /* and in which frame */
static gaint replaying=0;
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

/* What a command defines: name = expression, or define name = expression */

static gaint picdefines (const char *cmd, char *name, size_t size) {
char w[16];
size_t n;
  picword(cmd,0,w,sizeof(w));
  if (!strcmp(w,"define")) { cmd += 6; while (*cmd==' ') cmd++; }
  if (!isalpha((unsigned char)*cmd)) return (0);
  for (n=0; isalnum((unsigned char)cmd[n]) || cmd[n]=='_'; n++)
    if (n<size-1) name[n] = (char)tolower((unsigned char)cmd[n]);
  name[n<size-1 ? n : size-1] = '\0';
  while (cmd[n]==' ') n++;
  return (cmd[n]=='=');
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

static void picentfree (struct picent *e) {
  if (e==NULL) return;
  free(e->cmd); free(e->run); free(e->val); free(e->gens);
  picsetfree(e->deps);
  free(e);
}

/* Give the record up, when memory runs out. q commands then says so. */

static void picstop (void) {
struct piccall *c;
gaint i;
  for (i=0; i<all.n; i++) picentfree(all.e[i]);
  while ((c=calls)) { calls = c->next; free(c->cmd); picsetfree(c->deps); free(c); }
  free(all.e); free(live.e); free(opens.e); free(defs.e); free(colls.e);
  memset(&all,0,sizeof(all)); memset(&live,0,sizeof(live)); memset(&opens,0,sizeof(opens));
  memset(&defs,0,sizeof(defs)); memset(&colls,0,sizeof(colls));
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
char name[40];
const char *s=text;
size_t len;
gaint i,seen=0;

  while (*s) {
    if (!isalpha((unsigned char)*s)) {
      if (isdigit((unsigned char)*s)) while (isalnum((unsigned char)*s) || *s=='_') s++;
      else s++;
      continue;
    }
    for (len=0; isalnum((unsigned char)s[len]) || s[len]=='_'; len++)
      if (len<sizeof(name)-1) name[len] = (char)tolower((unsigned char)s[len]);
    name[len<sizeof(name)-1 ? len : sizeof(name)-1] = '\0';
    s += len;
    for (i=0; i<defs.n; i++) if (!strcmp(defs.e[i]->key,name)) fn(defs.e[i],arg);
    if (!strcmp(name,"coll2gr")) seen = 1;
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
char w[3][24],name[40];
size_t len;
gaint i;

  if (replaying) {
    if (picdefines(com,name,sizeof(name))) return (0);
    for (i=0; i<3; i++) picword(com,i,w[i],sizeof(w[i]));
    if (picisin(w[0],"q query")) return (picisin(w[1],"pos dialog commands"));
    if (!strcmp(w[0],"set"))
      return (!strcmp(w[1],"gxout") ? picisin(w[2],fileout) : picisin(w[1],fileout) || !strcmp(w[1],"sdfwrite"));
    return (*com=='!' || picisin(w[0],"gxprint printim print enable outxwd sdfwrite pdefwrite quit gui"));
  }
  if (picoff) return (0);
  if (leaf) { leaf++; return (0); }
  leaf = 1;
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
  snprintf(e->key,sizeof(e->key),"%s",key);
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
char w[4][24];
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
    else snprintf(e->key,sizeof(e->key),"%s",w[2]);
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
  snprintf(e->key,sizeof(e->key),"%s",w[1]);
  if (how==OPT_FONT && *w[3]) {                    /* not which font to use: a file for one */
    e->how = OPT_NUMBER;
    snprintf(e->key,sizeof(e->key),"font %s",w[2]);
  }
  else if (how==OPT_FONT) e->value = gxqdf();
  else if (how==OPT_NUMBER) snprintf(e->key,sizeof(e->key),"%s %s",w[1],w[2]);
  else if (how==OPT_HERSHEY) e->value = gxdbqhersh();
  else if (how==OPT_BACK) { e->value = gxdbkq(); snprintf(e->key,sizeof(e->key),"background"); }
  else if (how==OPT_MAPS) e->value = picmaps(pcm);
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
char w1[24],w2[24],name[40];
gaint i,j,k,gen,drew;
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

  if (picdefines(pend,name,sizeof(name))) {        /* also x = ts, though x is a command */
    if (rc==0) {
      needs = picneeds(pend);
      e = picnew(PIC_DEFINE);
      if (e==NULL) { picsetfree(needs); picstop(); return; }
      e->deps = needs;
      snprintf(e->key,sizeof(e->key),"%s",name);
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
    /* What began past the end of the plot is not in it any more */
    gen = gxhplace(&words);
    for (i=0; i<all.n; i++)
      if (all.e[i]->kind==PIC_DRAW && all.e[i]->gen==gen && all.e[i]->words>=words) break;
    for (j=i; i<all.n; i++) {
      if (!picshows(all.e[i]) || all.e[i]->gen!=gen) { all.e[j++] = all.e[i]; continue; }
      for (k=live.n-1; k>=0; k--) if (live.e[k]==all.e[i]) picdrop(&live,k);
      picentfree(all.e[i]);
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
  else if (!strcmp(w1,"reset")) picclear(pcm,OPT_RESET,"reset",NULL);
  else if (!strcmp(w1,"reinit")) {
    lastreset = lastreinit = picnum+1;
    opens.n = defs.n = colls.n = 0;
    stale = 2;
  }
  else if (picisin(w1,"open sdfopen xdfopen bpopen")) {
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
  else if (!strcmp(w1,"undefine")) { if (rc==0) picgone(&defs,w2); }
  else if (!strcmp(w1,"modify")) {
    if (rc==0) {
      e = picnew(PIC_DEFINE);
      if (e==NULL || picadd(&defs,e)) { picstop(); return; }
      snprintf(e->key,sizeof(e->key),"%s",w2);
    }
  }
  else if (picisin(w1,"coll collect")) {
    picword(pend,2,name,sizeof(name));
    if (rc==0 && !strcmp(name,"free")) picgone(&colls,w2);
    else if (rc==0) {
      needs = picneeds(pend);
      e = picnew(PIC_COLL);
      if (e==NULL || picadd(&colls,e)) { picsetfree(needs); picstop(); return; }
      e->deps = needs;
      snprintf(e->key,sizeof(e->key),"%s",w2);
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

/* Comparing two pictures. The records of the first come from a file, each
   with its length before it. */

struct piccmp {
  FILE *f;
  gaint nolabel;                /* leave the GrADS label and the time out */
  float *rec;                   /* a record of the file */
  gaint max;                    /* the longest that fits */
};

static gaint picnext (struct piccmp *c) {          /* the next record; its length, 0 at the end */
float len;
gaint n;
  for (;;) {
    if (fread(&len,sizeof(float),1,c->f)!=1 || len<1.0) return (0);
    n = (gaint)len;
    if (n>c->max) {
      free(c->rec);
      c->max = n+100;
      c->rec = (float *)malloc(sizeof(float)*c->max);
      if (c->rec==NULL) { c->max = 0; return (0); }
    }
    if (fread(c->rec,sizeof(float),n,c->f)!=(size_t)n) return (0);
    if (!(c->nolabel && c->rec[0]=='G')) return (n);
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

/* Is the picture the one in the file? 0 yes, 3 yes apart from the GrADS label
   and the time, 1 no */

static gaint picsame (const char *name) {
struct piccmp c;
gaint rc=1;

  c.rec = NULL;
  c.max = 0;
  for (c.nolabel=0; c.nolabel<2 && rc; c.nolabel++) {
    c.f = fopen(name,"rb");
    if (c.f==NULL) break;
    rc = gxhwalk(piccompare,&c);
    if (rc==0 && picnext(&c)>0) rc = 1;
    fclose(c.f);
    if (rc==0) rc = c.nolabel ? 3 : 0;
    if (rc==3) break;
  }
  free(c.rec);
  return (rc==2 ? 1 : rc);
}

static gaint picput (void *ctx, const float *rec, gaint n) {
float len=(float)n;
  return (fwrite(&len,sizeof(float),1,(FILE *)ctx)!=1 ||
          fwrite(rec,sizeof(float),n,(FILE *)ctx)!=(size_t)n);
}

/* Write what the picture is made of to a file */

static gaint picsave (const char *name) {
FILE *f=fopen(name,"wb");
gaint rc;
  if (f==NULL) return (1);
  rc = gxhwalk(picput,f);
  if (fclose(f)) rc = 1;
  return (rc);
}

/* A trial: run the commands in a file and compare the picture. The file has
   the name of the picture to compare with, that of a file to write this one to
   (or nothing), and the commands. The answer is the exit status, as picsame
   gives it. */

gaint gapicreplay (const char *file, struct gacmn *pcm) {
char *line=NULL,target[4096],save[4096];
size_t size=0;
FILE *f;

  replaying = 1;
  gxhundoset(0);
  f = fopen(file,"r");
  if (f==NULL) return (2);
  if (fgets(target,sizeof(target),f)==NULL || fgets(save,sizeof(save),f)==NULL) { fclose(f); return (2); }
  target[strcspn(target,"\n")] = '\0';
  save[strcspn(save,"\n")] = '\0';
  while (gagetline(f,&line,&size)>=0) {
    pcm->sig = 0;
    gacmd(line,pcm,0);
  }
  free(line);
  fclose(f);
  if (*save && picsave(save)) return (1);          /* no picture */
  return (picsame(target));
}

/* ---- the trials: here ---- */

#if PIC_TRIALS

#define PICWAYS 8                /* most trials at a time */

struct pictrial {
  pid_t pid;
  gaint what;                   /* what it tries to do without */
  gaint status;                 /* the exit status, -1 while running, -2 cut short */
  gadouble rss;                 /* memory it took, bytes */
};

struct pictry {                 /* everything about the trials for one picture */
  struct picline *line;
  gaint n;
  char dir[1024];
  const char *target;           /* name of the picture to compare with */
  char page[32];                /* start-up option for the page, or its shape */
  struct gacmn *pcm;
  gadouble until;               /* when to stop */
  gaint threads;
  gaint cut;                    /* it was time, or Ctrl-C */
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
  fprintf(f,"%s\n%s\n",t->target,save ? save : "");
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
      trial[i].status = pid>0 && WIFEXITED(st) ? WEXITSTATUS(st) : 2;
#ifdef __APPLE__
      trial[i].rss = (gadouble)use.ru_maxrss;
#else
      trial[i].rss = (gadouble)use.ru_maxrss*1024.0;
#endif
      any = 1;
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
   out. If not, and halves is set, try halves of them. */

static gaint picwithout (struct pictry *t, const gaint *group, gaint n, gaint halves) {
struct pictrial trial;
gaint i;

  if (n<1 || t->cut) return (0);
  for (i=0; i<n; i++) t->line[group[i]].without = 1;
  picstart(t,0,NULL,t->threads,&trial);
  for (i=0; i<n; i++) t->line[group[i]].without = 0;
  picwait(t,&trial,1);
  if (trial.status==0) for (i=0; i<n; i++) t->line[group[i]].keep = 0;
  else if (halves && n>1) {
    picwithout(t,group,n/2,1);
    picwithout(t,group+n/2,n-n/2,1);
  }
  return (trial.status==0);
}

/* Try to do without each of n lines, several at a time, as long as there is
   time. told: 1 if the picture was another one, 2 the same, 0 not tried. */

static void picmany (struct pictry *t, gaint ways, const gaint *lines, gaint n, char *told) {
struct pictrial trial[PICWAYS];
gaint i,next=0,busy=0;

  memset(told,0,n);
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
      told[trial[i].what] = trial[i].status ? 1 : 2;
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
    if (t->line[i].keep && picisin(w[0],"open sdfopen xdfopen bpopen")) group[m++] = i;
  }
  for (i=0, n=m; i<t->n; i++) {
    for (j=0; j<2; j++) picword(t->line[i].cmd,j,w[j],sizeof(w[j]));
    if (t->line[i].keep && !strcmp(w[0],"set") && !strcmp(w[1],"dfile")) group[n++] = i;
  }
  if (m<2 || n==m) return (0);
  for (i=0; i<m && !t->cut; i++) {                 /* the first in the group stays */
    if (picwithout(t,group+1,n-1,0)) return (1);
    j = group[0];
    if (i+1<m) { group[0] = group[i+1]; group[i+1] = j; }
  }
  return (0);
}

/* Leave out every line that makes no difference. Each is tried by itself, and
   those that seem superfluous then go together. As that can make others
   superfluous, repeat until nothing goes. Returns how many of the lines left
   there was no time to try. */

static gaint picreduce (struct pictry *t, gaint ways) {
gaint *lines,*group,i,n,m,left;
char *told;

  for (i=left=0; i<t->n; i++) if (!t->line[i].fixed) left++;
  lines = (gaint *)malloc(sizeof(gaint)*(t->n+1));
  group = (gaint *)malloc(sizeof(gaint)*(t->n+1));
  told = (char *)malloc(t->n+1);
  while (lines && group && told) {
    for (i=m=0; i<t->n; i++) if (t->line[i].keep && !t->line[i].fixed) lines[m++] = i;
    picmany(t,ways,lines,m,told);
    for (i=n=left=0; i<m; i++) {
      if (told[i]==2) group[n++] = lines[i];
      if (told[i]==0) left++;
    }
    if (left && !gaqsig()) {                       /* time's up, but these must still be tried together */
      t->cut = 0;
      t->until = picclock()+5.0;
    }
    picwithout(t,group,n,1);
    if (left || t->cut) break;
    if (n==0 && !piconefile(t,group)) break;
  }
  free(lines);
  free(group);
  free(told);
  return (left);
}

#endif   /* PIC_TRIALS */

/* ---- putting it together ---- */

#define PICSECONDS 20.0          /* how long to try, unless told */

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
  gadouble seconds;             /* it was given */
  gaint gen,num;                /* the picture it is for */
  gadouble words;
} result;

/* Find the commands, into result. Returns 1, with a message, if there are
   none to give. */

static gaint piccommands (struct gacmn *pcm, gadouble seconds) {
struct picline *line=NULL;
gaint gen,i,n;
gadouble words;
#if PIC_TRIALS
struct pictry t;
struct pictrial trial;
const char *tmp;
char screen[1100],base[1100];
gadouble t0,mem;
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
      (result.seconds>=seconds || (result.how>=PICT_OTHER && result.left==0))) return (0);
  for (i=0; i<result.n; i++) free(result.cmd[i]);
  free(result.cmd);
  memset(&result,0,sizeof(result));

  n = piclisting(gen,0,&line);
  if (n<=0) {
    gaprnt(0,n ? "Memory allocation error\n" : "The commands of this picture are not known\n");
    return (1);
  }
  result.how = PICT_UNTRIED;
#if PIC_TRIALS
  tmp = getenv("TMPDIR");
  if (tmp==NULL || *tmp!='/' || strlen(tmp)>900) tmp = "/tmp";
  snprintf(t.dir,sizeof(t.dir),"%s/grads-commands-XXXXXX",tmp);
  if (seconds>0.0 && mkdtemp(t.dir)!=NULL) {
    snprintf(screen,sizeof(screen),"%s/screen",t.dir);
    snprintf(base,sizeof(base),"%s/base",t.dir);
    if (pcm->pxsize==11.0 && pcm->pysize==8.5) snprintf(t.page,sizeof(t.page),"-bl");
    else if (pcm->pxsize==8.5 && pcm->pysize==11.0) snprintf(t.page,sizeof(t.page),"-bp");
    else snprintf(t.page,sizeof(t.page),"%.17g",pcm->pxsize/pcm->pysize);
    t.pcm = pcm;
    t.target = screen;
    t.threads = ga_omp_get_threads();
    t.cut = 0;
    t0 = picclock();
    t.until = t0+seconds;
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
      picstart(&t,0,base,t.threads,&trial);
      if (trial.status!=-1) break;                 /* this GrADS can't start another one */
      picwait(&t,&trial,1);
      if (t.cut) { result.how = gaqsig() ? PICT_UNTRIED : PICT_SLOW; break; }
      result.how = PICT_OTHER;
      if (trial.status==0 || (trial.status==3 && !(form&2))) {
        result.how = PICT_SAME;
        result.label = trial.status==3;
        break;
      }
    }
    if (result.how==PICT_SAME) {
      /* From here on compare with the picture just drawn: a label that a
         display without output had taken away is back in it. */
      t.target = base;
      ways = t.threads<PICWAYS ? t.threads : PICWAYS;
      if (picclock()-t0>2.0 && ways>2) ways = 2;
      mem = ga_available_memory();
      while (ways>1 && trial.rss*ways>mem/3.0) ways--;
      result.left = picreduce(&t,ways);
    } else if (form) {                             /* give the plain list then */
      free(line);
      line = NULL;
      n = piclisting(gen,0,&line);
    }
    gaprogend(lv);
    unlink(screen);
    unlink(base);
    for (i=0; i<PICWAYS; i++) {
      snprintf(base,sizeof(base),"%s/list%d",t.dir,(int)i);
      unlink(base);
    }
    rmdir(t.dir);
  }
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
  }
  free(line);
  result.seconds = seconds;
  result.gen = gen;
  result.num = picnum;
  result.words = words;
  return (0);
}

/* What there is to say about the list: comments, as in a script. A script that
   reads them, or that they are written to, only gets what is amiss. */

static void picremark (gaint script, char *msg, size_t size) {
const char *more="* (\"q commands 120\" takes up to 120 seconds for it.)\n";
  msg[0] = '\0';
  if (result.how==PICT_SAME && result.left)
    snprintf(msg,size,"* These draw the same picture%s. There was no time to try doing without %d of them.\n%s",
             result.label ? ", but for the GrADS label" : "",(int)result.left,more);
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
}

/* q commands <quick | seconds> */

gaint gapicquery (const char *arg, struct gacmn *pcm) {
char w[24],msg[512],*end,*text;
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
  if (piccommands(pcm,seconds)) return (0);        /* it has said why there are none */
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
      snprintf(pout,1255,"GXPRINT error: %.1000s exists, and gxprint did not write it; give another name\n",name);
      gaprnt(0,pout);
      return (1);
    }
  }
  if (piccommands(pcm,PICSECONDS)) return (1);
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
  snprintf(pout,1255,"Created GS file %.1000s\n",name);
  gaprnt(2,pout);
  if (*msg) gaprnt(1,msg);
  return (0);
}
