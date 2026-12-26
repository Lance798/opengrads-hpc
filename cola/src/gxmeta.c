/* Copyright (C) 1988-2018 by George Mason University. See file COPYRIGHT for more information. */

/* Routines related to hardcopy (metafile) output. */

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
#include <math.h>
#include "gatypes.h"
#include "gx.h"

void *galloc(size_t,char *);

/* Struct to form linked list for the meta buffer */
/* The buffer area is allocated as float, to insure at least four bytes
   per element.  In some cases, ints and chars will get stuffed into a 
   float (via pointer casting).  */

/* Don't use gafloat or gaint for meta buffer stuffing.  */

struct gxmbuf {
  struct gxmbuf *fpmbuf;         /* Forward pointer */
  float *buff;                   /* Buffer area */
  gaint len;                     /* Length of Buffer area */
  gaint used;                    /* Amount of buffer used */
};

/* Buffer chain anchor here; also a convenience pointer to the last buffer
   in the chain.  Times 2, for double buffering.  mbufanch and mbuflast 
   always point to the buffer currently being added to.  In double buffering
   mode, that will be the background buffer (and mbufanch2 points to the 
   buffer representing the currently display image). */

static struct gxmbuf *mbufanch=NULL;  /* Buffer Anchor */
static struct gxmbuf *mbuflast=NULL;  /* Last struct in chain */

static struct gxmbuf *mbufanch2=NULL;  /* Buffer Anchor */
static struct gxmbuf *mbuflast2=NULL;  /* Last struct in chain */

static gaint dbmode;                   /* double buffering flag */
static struct gxpsubs *psubs=NULL;     /* function pointers for printing */
static struct gxdsubs *dsubs=NULL;     /* function pointers for display */

#define BWORKSZ 250000

static gaint mbuferror = 0;    /* Indicate an error state; suspends buffering */
static gadouble pagex, pagey;  /* Page size */

/* Undo support.  The meta buffer is a replayable record of everything drawn
   since the last frame action, so a position in it is all that is needed to
   put the picture back: rewind to the position and redraw.  A position is
   only meaningful within the frame it was taken in, so a reset of the
   buffer chain drops the saved steps and gives the chain a new generation,
   which also catches a position taken before a reset and offered after one.

   A clear is the exception.  When the clear command asks for it
   (gxhundoframe), the chain is not reset but set aside, and the step of the
   command that cleared keeps it: undoing that step puts the old chain back,
   generation and all, so the steps taken in it apply again.  A command that
   clears more than once (a script) sets aside the first frame only.

   An animation is one, too. A command that turns double buffering on, or a
   display that goes through a looping environment, sets the frame from before
   it aside, and the frames that then come and go leave the steps alone
   (undohold). Double buffering that lasts beyond the command is the user's:
   then there is no way back, and the steps go (gxhundoall).

   Each step also carries the caller's state from before its command, which
   gxhundo hands back for the caller to put back; a step that is dropped
   instead hands it to the routine named with gxhundofn. */

struct gxhmark {
  struct gxmbuf *buf;          /* Buffer holding the end of the plot */
  gaint used;                  /* How much of that buffer was in use */
  gaint gen;                   /* Chain generation the position belongs to */
};

static gaint gxhprims (struct gxmbuf *, gaint, struct gxmbuf *);
void gxhfrmkeep (void);

struct gxhstep {
  struct gxhmark mark;         /* Where to rewind to, for a step that drew */
  void *state;                 /* The caller's, from before the command */
  gaint frame;                 /* 1 for a clear: the frame before it follows */
  struct gxmbuf *anch,*last;   /* Its chain, NULL if it was empty */
  gaint gen;                   /* and that chain's generation */
};

#define UNDOSTEPMAX 10000      /* Sanity cap on the number of steps kept */

static gaint undolim = 0;            /* Steps to keep; 0 is off (gagx sets UNDODEFAULT) */
static gaint undocnt = 0;            /* Steps currently available */
static gaint undogen = 0;            /* Generation of the current chain */
static gaint undoseq = 0;            /* Last generation handed out */
static gaint showngen = -1;          /* Double buffering: that of the displayed chain */
static struct gxhstep *undostk=NULL; /* undolim steps, oldest first */
static struct gxhmark undopend;      /* Position before the running command */
static gaint undopndflg = 0;         /* 1 when undopend holds a position */
static gaint undoarm = 0;            /* The coming clear sets the frame aside */
static struct gxhstep undoclr;       /* A frame the running command set aside */
static gaint undoclrflg = 0;         /* 1 when undoclr holds one */
static gaint undohold = 0;           /* The chains being reset are of an animation */
static void (*undofree) (void *) = NULL;   /* Frees the caller's state */

/* Initialize any buffering, etc. when GrADS starts up */

void gxhnew (gadouble xsiz, gadouble ysiz, gaint hbufsz) {
gaint rc;
  mbufanch = NULL;
  mbuflast = NULL;
  mbuferror = 0;
  pagex = xsiz;
  pagey = ysiz;
  if (sizeof(int) > sizeof(float)) {
    printf ("Error in gx initialization: Incompatable int and float sizes\n");
    mbuferror = 99;
    return;
  }
  rc = mbufget();
  if (rc) {
    printf ("Error in gx initialization: Unable to allocate meta buffer\n");
    mbuferror = 99;
  }
}


/* Somebody wants to look at the picture while it is drawn (gapict.c): fn is
   called when that many more things have been drawn, and returns after how
   many it wants to be called again. */

static gaint (*watchfn) (void) = NULL;
static gaint watchleft = 0;
#define WATCH if (watchfn && --watchleft<=0) gxhlook()

void gxhwatch (gaint (*fn) (void), gaint count) {
  watchfn = fn;
  watchleft = count;
}

static void gxhlook (void) {
gaint (*fn) (void) = watchfn;
  watchfn = NULL;                       /* not while it looks */
  watchleft = fn();
  watchfn = fn;
}

/* Add command with 0 args to metafile buffer */

void hout0 (gaint cmd) {
gaint rc;
signed char *ch;
  if (mbuferror) return;
  if (mbuflast->len - mbuflast->used <3) {
    rc = mbufget();
    if (rc) {
      gxmbuferr();
      return;
    }
  }
  ch = (signed char *)(mbuflast->buff+mbuflast->used);
  *ch = (signed char)99;
  *(ch+1) = (signed char)cmd;
  mbuflast->used++;
  WATCH;
}

/* Add a command with one small integer argument to the metafile buffer.
   The argument is assumed to fit into a signed char (-127 to 128).  */

void hout1c (gaint cmd, gaint opt) {
gaint rc;
signed char *ch;
  if (mbuferror) return;
  if (mbuflast->len - mbuflast->used <4) {
    rc = mbufget();
    if (rc) {
      gxmbuferr();
      return;
    }
  }
  ch = (signed char *)(mbuflast->buff+mbuflast->used);
  *ch = (signed char)99;
  *(ch+1) = (signed char)cmd;
  mbuflast->used++;
  *(ch+2) = (signed char)opt;
  mbuflast->used++;
}

/* Add command with one integer argument to metafile buffer */

void hout1 (gaint cmd, gaint opt) {
gaint rc;
signed char *ch;
int *iii;
  if (mbuferror) return;
  if (mbuflast->len - mbuflast->used <4) {
    rc = mbufget();
    if (rc) {
      gxmbuferr();
      return;
    }
  }
  ch = (signed char *)(mbuflast->buff+mbuflast->used);
  *ch = (signed char)99;
  *(ch+1) = (signed char)cmd;
  mbuflast->used++;
  iii = (int *)(mbuflast->buff+mbuflast->used);
  *iii = (int)opt;
  mbuflast->used++;
}

/* Metafile buffer, command plus two double args */

void hout2 (gaint cmd, gadouble x, gadouble y) {
gaint rc;
signed char *ch;
  if (mbuferror) return;
  if (mbuflast->len - mbuflast->used <5) {
    rc = mbufget();
    if (rc) {
      gxmbuferr();
      return;
    }
  }
  ch = (signed char *)(mbuflast->buff+mbuflast->used);
  *ch = (signed char)99;
  *(ch+1) = (signed char)cmd;
  mbuflast->used++;
  *(mbuflast->buff+mbuflast->used) = (float)x;
  mbuflast->used++;
  *(mbuflast->buff+mbuflast->used) = (float)y;
  mbuflast->used++;
  WATCH;
}

/* Metafile buffer, command plus two integer args */

void hout2i (gaint cmd, gaint i1, gaint i2) {
gaint rc;
signed char *ch;
int *iii;
  if (mbuferror) return;
  if (mbuflast->len - mbuflast->used <5) {
    rc = mbufget();
    if (rc) {
      gxmbuferr();
      return;
    }
  }
  ch = (signed char *)(mbuflast->buff+mbuflast->used);
  *ch = (signed char)99;
  *(ch+1) = (signed char)cmd;
  mbuflast->used++;
  iii = (int *)(mbuflast->buff+mbuflast->used);
  *iii = (int)i1;
  mbuflast->used++;
  iii = (int *)(mbuflast->buff+mbuflast->used);
  *iii = (int)i2;
  mbuflast->used++;
}

/* Metafile buffer, command plus three integer args */

void hout3i (gaint cmd, gaint i1, gaint i2, gaint i3) {
gaint rc;
signed char *ch;
int *iii;
  if (mbuferror) return;
  if (mbuflast->len - mbuflast->used <6) {
    rc = mbufget();
    if (rc) {
      gxmbuferr();
      return;
    }
  }
  ch = (signed char *)(mbuflast->buff+mbuflast->used);
  *ch = (signed char)99;
  *(ch+1) = (signed char)cmd;
  mbuflast->used++;
  iii = (int *)(mbuflast->buff+mbuflast->used);
  *iii = (int)i1;
  mbuflast->used++;
  iii = (int *)(mbuflast->buff+mbuflast->used);
  *iii = (int)i2;
  mbuflast->used++;
  iii = (int *)(mbuflast->buff+mbuflast->used);
  *iii = (int)i3;
  mbuflast->used++;
}

/* Metafile buffer, command plus four integer args */

void hout5i (gaint cmd, gaint i1, gaint i2, gaint i3, gaint i4, gaint i5) {
gaint rc;
signed char *ch;
int *iii;
  if (mbuferror) return;
  if (mbuflast->len - mbuflast->used <8) {
    rc = mbufget();
    if (rc) {
      gxmbuferr();
      return;
    }
  }
  ch = (signed char *)(mbuflast->buff+mbuflast->used);
  *ch = (signed char)99;
  *(ch+1) = (signed char)cmd;
  mbuflast->used++;
  iii = (int *)(mbuflast->buff+mbuflast->used);
  *iii = (int)i1;
  mbuflast->used++;
  iii = (int *)(mbuflast->buff+mbuflast->used);
  *iii = (int)i2;
  mbuflast->used++;
  iii = (int *)(mbuflast->buff+mbuflast->used);
  *iii = (int)i3;
  mbuflast->used++;
  iii = (int *)(mbuflast->buff+mbuflast->used);
  *iii = (int)i4;
  mbuflast->used++;
  iii = (int *)(mbuflast->buff+mbuflast->used);
  *iii = (int)i5;
  mbuflast->used++;
}

/* Metafile buffer, command plus four double args */

void hout4 (gaint cmd, gadouble xl, gadouble xh, gadouble yl, gadouble yh) {
gaint rc;
signed char *ch;
  if (mbuferror) return;
  if (mbuflast->len - mbuflast->used <7) {
    rc = mbufget();
    if (rc) {
      gxmbuferr();
      return;
    }
  }
  ch = (signed char *)(mbuflast->buff+mbuflast->used);
  *ch = (signed char)99;
  *(ch+1) = (signed char)cmd;
  mbuflast->used++;
  *(mbuflast->buff+mbuflast->used) = (float)xl;
  mbuflast->used++;
  *(mbuflast->buff+mbuflast->used) = (float)xh;
  mbuflast->used++;
  *(mbuflast->buff+mbuflast->used) = (float)yl;
  mbuflast->used++;
  *(mbuflast->buff+mbuflast->used) = (float)yh;
  mbuflast->used++;
  WATCH;
}

/* Add a single character to the metafile buffer, along with the font number (less
   than 100), location (x,y), and size/rotation specs (4 floats).  Uses -21 as a
   cmd value.   */

void houtch (char ch, gaint fn, gadouble x, gadouble y,
         gadouble w, gadouble h, gadouble ang) {
gaint rc;
signed char *ccc;
char *ucc;
  if (mbuferror) return;
  if (mbuflast->len - mbuflast->used <8) {
    rc = mbufget();
    if (rc) {
      gxmbuferr();
      return;
    }
  }
  ccc = (signed char *)(mbuflast->buff+mbuflast->used);
  ucc = (char *)(ccc+2);
  *ccc = (signed char)99;
  *(ccc+1) = (signed char)(-21);
  *ucc = ch; 
  *(ccc+3) = (signed char)fn;
  mbuflast->used++;
  *(mbuflast->buff+mbuflast->used) = (float)x;
  mbuflast->used++;
  *(mbuflast->buff+mbuflast->used) = (float)y;
  mbuflast->used++;
  *(mbuflast->buff+mbuflast->used) = (float)w;
  mbuflast->used++;
  *(mbuflast->buff+mbuflast->used) = (float)h;
  mbuflast->used++;
  *(mbuflast->buff+mbuflast->used) = (float)ang;
  mbuflast->used++;
  WATCH;
}

/* Free a chain of buffers that a clear set aside */

static void mbufchfree (struct gxmbuf *pmbuf) {
struct gxmbuf *next;
  while (pmbuf) {
    next = pmbuf->fpmbuf;
    if (pmbuf->buff) gree (pmbuf->buff,"gxmbuf");
    gree (pmbuf,"mbufbuff");
    pmbuf = next;
  }
}

/* Let a step go: hand its state to the caller's routine, and free the frame
   it set aside. */

static void gxhundodrop (struct gxhstep *step) {
  if (step->state && undofree) undofree (step->state);
  step->state = NULL;
  if (step->frame) mbufchfree (step->anch);
  step->anch = NULL;
  step->last = NULL;
}

/* Name the routine that frees the state a step carries */

void gxhundofn (void (*fn) (void *)) {
  undofree = fn;
}

/* Is a saved position still usable?  It has to belong to the current
   generation, and it must sit at or before the end of the chain: a position
   past the end would make a redraw replay buffer contents that have already
   been handed back. */

static gaint gxhundookay (struct gxhmark *mark) {
struct gxmbuf *pmbuf;

  if (mark->gen!=undogen) return (0);
  if (mark->buf==NULL) return (1);         /* Start of the chain */
  pmbuf = mbufanch;
  while (pmbuf) {
    if (pmbuf==mark->buf) return (mark->used<=pmbuf->used);
    if (pmbuf==mbuflast) return (0);       /* Position is past the end */
    pmbuf = pmbuf->fpmbuf;
  }
  return (0);
}

/* Forget every saved step.  Called whenever the buffer chain is reset other
   than by a clear that sets the frame aside, which is what makes the saved
   positions meaningless. */

void gxhundoclr (void) {
gaint i;
  if (undohold) { undogen = ++undoseq; return; }
  for (i=0; i<undocnt; i++) gxhundodrop (undostk+i);
  undocnt = 0;
  undopndflg = 0;
  undoarm = 0;
  if (undoclrflg) gxhundodrop (&undoclr);
  undoclrflg = 0;
  undogen = ++undoseq;
}

/* The same in the middle of an animation, too */

void gxhundoall (void) {
  undohold = 0;
  gxhundoclr();
}

/* Set how many undo steps to keep.  A count below one turns undo off and
   releases the stored steps; otherwise the stored steps stay, and when they
   are more than the new count, the oldest go.  Returns 1 if the stack could
   not be allocated (the old one is kept), otherwise 0. */

gaint gxhundoset (gaint steps) {
struct gxhstep *stk;
gaint i, keep;
  if (steps<1) {
    gxhundoall();
    if (undostk) gree (undostk,"undostk");
    undostk = NULL;
    undolim = 0;
    return (0);
  }
  if (steps>UNDOSTEPMAX) steps = UNDOSTEPMAX;
  stk = (struct gxhstep *)galloc(sizeof(struct gxhstep)*steps,"undostk");
  if (stk==NULL) return (1);
  keep = undocnt<steps ? undocnt : steps;
  for (i=0; i<undocnt-keep; i++) gxhundodrop (undostk+i);    /* The oldest go */
  for (i=0; i<keep; i++) stk[i] = undostk[undocnt-keep+i];
  if (undostk) gree (undostk,"undostk");
  undostk = stk;
  undocnt = keep;
  undolim = steps;
  return (0);
}

/* Note where the plot ends, before running a command that might add to it. */

void gxhundomark (void) {
  undopndflg = 0;
  undoarm = 0;
  undohold = 0;
  if (undoclrflg) gxhundodrop (&undoclr);
  undoclrflg = 0;
  if (undolim<1 || mbuferror) return;
  undopend.buf = mbuflast;
  undopend.used = mbuflast ? mbuflast->used : 0;
  undopend.gen = undogen;
  undopndflg = 1;
}

/* The clear about to happen may be undone: have it set the frame aside
   instead of resetting the chain.  Only within a command whose position was
   noted, and not in the user's double buffering, where frames come and go. */

void gxhundoframe (void) {
  undoarm = (undopndflg && undolim>0 && !mbuferror && !undohold);
}

/* A clear set up by gxhundoframe: keep the chain as the frame before the
   clear, and start a new one from the buffers past its end.  A clear of an
   empty frame changes nothing to keep, and a second clear in the same
   command only resets the new chain: the frame from before the command is
   the one to go back to. */

static void gxhundoaside (void) {
struct gxmbuf *spare;

  undoarm = 0;
  if (mbufanch==NULL) return;
  if (undoclrflg || (mbuflast==mbufanch && mbufanch->used==0)) {
    mbufanch->used = 0;
    mbuflast = mbufanch;
    if (undoclrflg) undogen = ++undoseq;
    return;
  }
  spare = mbuflast->fpmbuf;
  mbuflast->fpmbuf = NULL;
  undoclr.frame = 1;
  undoclr.state = NULL;
  undoclr.anch = mbufanch;
  undoclr.last = mbuflast;
  undoclr.gen = undogen;
  undoclrflg = 1;
  mbufanch = spare;
  mbuflast = spare;
  undogen = ++undoseq;
  if (spare) spare->used = 0;
  else if (mbufget()) gxmbuferr();
}

/* Double buffering begins within a command: an animation. Set the frame aside
   as for a clear, but an empty one as well, since a frame of the animation is
   what will be there after it. */

static void gxhundoanim (void) {
  if (undohold || !undopndflg || undolim<1 || mbuferror) return;
  if (!undoclrflg) {                        /* or the frame before a clear is there */
    gxhundoaside();
    if (!undoclrflg) {
      undoclr.frame = 1;
      undoclr.state = NULL;
      undoclr.anch = NULL;
      undoclr.last = NULL;
      undoclr.gen = undogen;
      undoclrflg = 1;
    }
  }
  undoarm = 0;
  undohold = 1;
}

/* Has the running command begun one? */

gaint gxhundoheld (void) {
  return (undohold);
}

/* Keep a step for the command that just finished, with the caller's state
   from before it: the frame a clear in it set aside, or else the position
   noted by gxhundomark, if the command added to the plot and nothing reset
   the chain while it ran.  Returns 1 when the step was kept, state with it;
   0 when there is no step, and state is still the caller's. */

gaint gxhundokeep (void *state) {
struct gxhstep step;
struct gxmbuf *end;
gaint used, i, pnd, hold;

  pnd = undopndflg;
  hold = undohold;
  undopndflg = 0;
  undoarm = 0;
  undohold = 0;
  if (undoclrflg) {                         /* The command cleared the frame */
    step = undoclr;
    undoclrflg = 0;
    if (!pnd || undolim<1 || mbuferror) {
      gxhundodrop (&step);
      if (hold) gxhundoclr();
      return (0);
    }
    /* double buffering on and off again, and nothing before it or after it */
    if (hold && step.anch==NULL && !dbmode && !gxhprims(mbufanch,0,mbuflast)) return (0);
  } else {
    if (!pnd || undolim<1 || mbuferror) return (0);
    if (!gxhundookay(&undopend)) return (0);
    end = mbuflast;
    used = end ? end->used : 0;
    if (end==undopend.buf && used==undopend.used) return (0);   /* Nothing drawn */
    if (!gxhprims(undopend.buf ? undopend.buf : mbufanch,
                  undopend.buf ? undopend.used : 0,end)) return (0);  /* only a colour defined, say */
    step.mark = undopend;
    step.frame = 0;
    step.anch = NULL;
    step.last = NULL;
    step.gen = undopend.gen;
  }
  step.state = state;
  if (undocnt==undolim) {                   /* Full, so drop the oldest */
    gxhundodrop (undostk);
    for (i=0; i<undolim-1; i++) undostk[i] = undostk[i+1];
    undocnt--;
  }
  undostk[undocnt] = step;
  undocnt++;
  return (1);
}

/* Rewind the plot one step.  For a step that drew, hand the buffers filled
   since its position back to the pool: they stay allocated, and mbufget
   resets them when it reuses them.  For a clear, put the frame from before
   it back; the chain drawn since becomes its spare buffers.  state, if not
   NULL, receives the step's state, which is then the caller's.  Returns 0
   when the buffer was rewound and 1 when there was nothing to undo. */

gaint gxhundo (void **state) {
struct gxhstep step;

  if (state) *state = NULL;
  if (undolim<1 || undocnt<1) return (1);
  undocnt--;
  step = undostk[undocnt];
  if (step.frame) {
    if (dbmode) gxhfrmkeep();               /* A display went through its frames */
    if (step.anch) {
      step.last->fpmbuf = mbufanch;
      mbufanch = step.anch;
      mbuflast = step.last;
    } else if (mbufanch) {
      mbufanch->used = 0;
      mbuflast = mbufanch;
    }
    undogen = step.gen;
  } else {
    if (!gxhundookay(&step.mark)) {
      if (step.state && undofree) undofree (step.state);
      gxhundoclr();
      return (1);
    }
    if (step.mark.buf==NULL) {              /* Back to an empty plot */
      if (mbufanch) mbufanch->used = 0;
      mbuflast = mbufanch;
    } else {
      step.mark.buf->used = step.mark.used;
      mbuflast = step.mark.buf;
    }
  }
  if (state) *state = step.state;
  else if (step.state && undofree) undofree (step.state);
  return (0);
}

/* Report the undo settings.  Any pointer may be NULL.  words is how much of
   the meta buffer the current plot occupies. */

void gxhundoq (gaint *limit, gaint *depth, gaint *words) {
struct gxmbuf *pmbuf;
gaint total;

  if (limit) *limit = undolim;
  if (depth) *depth = undocnt;
  if (words) {
    total = 0;
    pmbuf = mbufanch;
    while (pmbuf) {
      total += pmbuf->used;
      if (pmbuf==mbuflast) break;
      pmbuf = pmbuf->fpmbuf;
    }
    *words = total;
  }
}

/* What the meta buffer says about the picture, for q commands (gapict.c).

   How many words follow each command, by its code; -1 for no such command */

static gaint gxhwords (gaint cmd) {
  switch (cmd) {
    case -3: case -7: case -20: case -22: return (1);
    case -4: case -10: case -11: return (2);
    case -12: return (3);
    case -6: case -23: return (4);
    case -5: case -21: return (5);
    case -8: return (0);
  }
  return (-1);
}

/* Is anything drawn between a place in the buffer chain and its end? The
   page painted in the background colour does not count. */

static gaint gxhprims (struct gxmbuf *pmbuf, gaint ppp, struct gxmbuf *last) {
gaint cmd,n,page=0;
signed char *ch;

  for ( ; pmbuf; pmbuf=pmbuf->fpmbuf, ppp=0) {
    while (ppp<pmbuf->used) {
      ch = (signed char *)(pmbuf->buff+ppp);
      cmd = (gaint)(*(ch+1));
      if (cmd==-22 && *(ch+2)==GX_BACKGROUND_BEGIN) page = 1;
      if (cmd==-22 && *(ch+2)==GX_BACKGROUND_END) page = 0;
      if (!page && (cmd==-6 || cmd==-7 || cmd==-11 || cmd==-20 || cmd==-21)) return (1);
      n = gxhwords(cmd);
      if (n<0) return (0);
      ppp += n+1;
    }
    if (pmbuf==last) break;
  }
  return (0);
}

/* The chain with the picture: what is being drawn or, in double buffering
   right after a swap, what is displayed. Returns its generation, -1 when
   there is no picture. */

static gaint gxhchain (struct gxmbuf **anch, struct gxmbuf **last) {
  if (mbuferror) return (-1);
  if (gxhprims(mbufanch,0,mbuflast)) {
    *anch = mbufanch; *last = mbuflast;
    return (undogen);
  }
  if (dbmode && gxhprims(mbufanch2,0,mbuflast2)) {
    *anch = mbufanch2; *last = mbuflast2;
    return (showngen);
  }
  return (-1);
}

gaint gxhpicture (void) {
struct gxmbuf *anch,*last;
  return (gxhchain(&anch,&last));
}

/* Can a frame still be seen: displayed or being drawn, or held for undo? */

gaint gxhframelive (gaint gen) {
gaint i;
  if (gen==undogen || (dbmode && gen==showngen)) return (1);
  for (i=0; i<undocnt; i++) if (undostk[i].gen==gen) return (1);
  return (undoclrflg && undoclr.gen==gen);
}

/* The frame being drawn, and how many words of the buffer it takes so far */

gaint gxhplace (gadouble *words) {
struct gxmbuf *pmbuf;
  *words = 0.0;
  for (pmbuf=mbufanch; pmbuf; pmbuf=pmbuf->fpmbuf) {
    *words += pmbuf->used;
    if (pmbuf==mbuflast) break;
  }
  return (undogen);
}

/* Note the end of the plot; gxhdrawn then tells whether something was drawn
   since, and in which frame: the one being drawn, or one that the command
   displayed itself (display in a looping environment does that). */

static struct gxhmark drawmark;
static gaint drawshown;

void gxhmark (void) {
  drawmark.buf = mbuflast;
  drawmark.used = mbuflast ? mbuflast->used : 0;
  drawmark.gen = undogen;
  drawshown = dbmode ? showngen : -1;
}

gaint gxhdrawn (gaint *gen) {
  if (mbuferror) return (0);
  *gen = undogen;
  if (undogen==drawmark.gen)
    return (drawmark.buf ? gxhprims(drawmark.buf,drawmark.used,mbuflast) : gxhprims(mbufanch,0,mbuflast));
  if (gxhprims(mbufanch,0,mbuflast)) return (1);
  *gen = showngen;
  return (dbmode && showngen!=drawshown && showngen!=drawmark.gen && gxhprims(mbufanch2,0,mbuflast2));
}

/* Go through what the picture is made of: hands sink one record for each
   line, box, polygon, character and widget, in the order drawn, and before
   it one for each attribute that differs from the last ones it was told.
   Colours, widths and fonts are given by what they look like, not by their
   numbers. A record is a letter, as a float, and numbers:
     B background            C colour, with its pattern    W line width
     A anti-aliasing on      K clipping region             F font
     O old-style pattern     L line x1 y1 x2 y2            R filled box
     P filled polygon x y..  T character code x y w h angle
     U widget number         G the GrADS label or the time: just that it's there
   Returns 1 if there is no picture, or what sink returned if not 0. */

static gadouble gxhname (const char *str) {          /* a number for a name */
unsigned long h=5381;
  if (str==NULL) return (0.0);
  while (*str) h = (h*33 + (unsigned char)(*str++)) & 0xffffffUL;
  return ((gadouble)h);
}

struct gxhlook {                 /* the attributes, in force and last told */
  gaint col,wid,aa,font,ptn[3];
  float clip[4];
  float told[7][20];
  gaint ntold[7];
  gaint (*sink) (void *, const float *, gaint);
  void *ctx;
  gaint *reds,*grns,*blus,*alps;  /* colours defined while drawing; reds -1: none */
};

static gaint gxhtell (struct gxhlook *look, gaint which, float *rec, gaint n) {
gaint i;
  if (look->ntold[which]==n) {
    for (i=0; i<n && look->told[which][i]==rec[i]; i++) ;
    if (i==n) return (0);
  }
  for (i=0; i<n; i++) look->told[which][i] = rec[i];
  look->ntold[which] = n;
  return (look->sink(look->ctx,rec,n));
}

static void gxhcolr (struct gxhlook *look, gaint col, float *rec) {
struct gxdbquery dbq;
  gxdbqcol (col,&dbq);
  if (col>=0 && col<COLORMAX && look->reds[col]>=0) {
    dbq.red = look->reds[col]; dbq.green = look->grns[col];
    dbq.blue = look->blus[col]; dbq.alpha = look->alps[col];
  }
  rec[0] = (float)dbq.red; rec[1] = (float)dbq.green;
  rec[2] = (float)dbq.blue; rec[3] = (float)dbq.alpha;
}

static gaint gxhlooks (struct gxhlook *look, gaint line, gaint font) {
struct gxdbquery dbq;
float rec[20];
gaint i,rc,tile;

  rec[0] = 'C';
  gxhcolr (look,look->col,rec+1);
  gxdbqcol (look->col,&dbq);
  tile = dbq.tile;
  for (i=5; i<19; i++) rec[i] = 0.0;
  if (tile>=0) {
    dbq.fname = NULL;
    dbq.ptype = -999;
    gxdbqpatt (tile,&dbq);
    rec[5] = (float)dbq.ptype; rec[6] = (float)dbq.pxs;
    rec[7] = (float)dbq.pys;
    gxdbqwid (dbq.pthick,&dbq);
    rec[8] = (float)dbq.wid;
    if (dbq.pfcol>=0) gxhcolr (look,dbq.pfcol,rec+9);
    if (dbq.pbcol>=0) gxhcolr (look,dbq.pbcol,rec+13);
    rec[17] = (float)gxhname(dbq.fname);
    rec[18] = 1.0;
  }
  if ((rc=gxhtell(look,0,rec,19))) return (rc);
  rec[0] = 'A'; rec[1] = (float)look->aa;
  if ((rc=gxhtell(look,1,rec,2))) return (rc);
  rec[0] = 'K';
  for (i=0; i<4; i++) rec[i+1] = look->clip[i];
  if ((rc=gxhtell(look,2,rec,5))) return (rc);
  rec[0] = 'O';
  for (i=0; i<3; i++) rec[i+1] = (float)look->ptn[i];
  if ((rc=gxhtell(look,3,rec,4))) return (rc);
  if (line) {
    gxdbqwid (look->wid-1,&dbq);                    /* as the plug-ins count */
    rec[0] = 'W'; rec[1] = (float)dbq.wid;
    if ((rc=gxhtell(look,4,rec,2))) return (rc);
  }
  if (font>=0) {
    dbq.fname = NULL;
    gxdbqfont (font,&dbq);
    rec[0] = 'F'; rec[1] = (float)gxhname(dbq.fname);
    rec[2] = (float)dbq.fbold; rec[3] = (float)dbq.fitalic;
    rec[4] = dbq.fname ? 0.0 : (float)font;
    if ((rc=gxhtell(look,5,rec,5))) return (rc);
  }
  return (0);
}

gaint gxhwalk (gaint (*sink) (void *, const float *, gaint), void *ctx) {
struct gxhlook look;
struct gxmbuf *pmbuf,*last;
float rec[8],*buff,*poly=NULL,x=0.0,y=0.0;
gaint ppp,cmd,n,i,rc,npoly=0,mpoly=0,inpoly=0,label=0,*cols;
signed char *ch;
int *iii;

  if (gxhchain(&pmbuf,&last)<0) return (1);
  cols = (gaint *)galloc(sizeof(gaint)*COLORMAX*4,"hwalk");
  if (cols==NULL) return (1);
  for (i=0; i<COLORMAX*4; i++) cols[i] = -1;
  look.reds = cols; look.grns = cols+COLORMAX;
  look.blus = cols+2*COLORMAX; look.alps = cols+3*COLORMAX;
  look.sink = sink; look.ctx = ctx;
  look.col = 1; look.wid = 3; look.aa = 1; look.font = 0;
  for (i=0; i<3; i++) look.ptn[i] = 0;
  look.clip[0] = look.clip[2] = 0.0;               /* until told otherwise, the page */
  look.clip[1] = (float)pagex; look.clip[3] = (float)pagey;
  for (i=0; i<7; i++) look.ntold[i] = 0;

  i = gxdbkq();
  rec[0] = 'B';
  if (i>1) gxhcolr (&look,i,rec+1);
  else { rec[1] = (float)i; rec[2] = rec[3] = rec[4] = -1.0; }
  rc = sink(ctx,rec,5);

  for (ppp=0; pmbuf && !rc; pmbuf=pmbuf->fpmbuf, ppp=0) {
    while (ppp<pmbuf->used && !rc) {
      ch = (signed char *)(pmbuf->buff+ppp);
      cmd = (gaint)(*(ch+1));
      n = gxhwords(cmd);
      if (*ch!=99 || n<0) { rc = 1; break; }
      buff = pmbuf->buff+ppp+1;
      iii = (int *)buff;
      ppp += n+1;
      if (cmd==-22) {
        i = (gaint)(*(ch+2));
        if (i==2 || i==3) look.aa = i-2;
        if (i==GX_LABEL_END) label = 0;
        if (i==GX_LABEL_BEGIN) {
          label = 1;
          rec[0] = 'G';
          rc = sink(ctx,rec,1);
        }
      }
      else if (cmd==-3) look.col = (gaint)(*iii);
      else if (cmd==-4) look.wid = (gaint)(*iii);
      else if (cmd==-5) {
        i = (gaint)iii[0];
        if (i>=0 && i<COLORMAX) {
          look.reds[i] = (gaint)iii[1]; look.grns[i] = (gaint)iii[2];
          look.blus[i] = (gaint)iii[3]; look.alps[i] = (gaint)iii[4];
        }
      }
      else if (cmd==-12) for (i=0; i<3; i++) look.ptn[i] = (gaint)iii[i];
      else if (cmd==-23) for (i=0; i<4; i++) look.clip[i] = buff[i];
      else if (label) continue;
      else if (cmd==-7) {
        n = (gaint)(*iii);
        if (n*2+1>mpoly) {
          if (poly) gree (poly,"hwalkpoly");
          mpoly = n*2+1;
          poly = (float *)galloc(sizeof(float)*mpoly,"hwalkpoly");
          if (poly==NULL) { rc = 1; break; }
        }
        poly[0] = 'P';
        npoly = 1;
        inpoly = 1;
      }
      else if (cmd==-8) {
        if (inpoly) {
          rc = gxhlooks(&look,0,-1);
          if (!rc) rc = sink(ctx,poly,npoly);
        }
        inpoly = 0;
      }
      else if (cmd==-10 || cmd==-11) {
        if (inpoly) {
          if (npoly+2<=mpoly) { poly[npoly] = buff[0]; poly[npoly+1] = buff[1]; npoly += 2; }
        } else if (cmd==-11) {
          rc = gxhlooks(&look,1,-1);
          rec[0] = 'L'; rec[1] = x; rec[2] = y; rec[3] = buff[0]; rec[4] = buff[1];
          if (!rc) rc = sink(ctx,rec,5);
        }
        x = buff[0]; y = buff[1];
      }
      else if (cmd==-6) {
        rc = gxhlooks(&look,0,-1);
        rec[0] = 'R';
        for (i=0; i<4; i++) rec[i+1] = buff[i];
        if (!rc) rc = sink(ctx,rec,5);
      }
      else if (cmd==-20) {
        rec[0] = 'U'; rec[1] = (float)(*iii);
        rc = sink(ctx,rec,2);
      }
      else if (cmd==-21) {
        rc = gxhlooks(&look,0,(gaint)(*(ch+3)));
        rec[0] = 'T'; rec[1] = (float)(*((unsigned char *)(ch+2)));
        for (i=0; i<5; i++) rec[i+2] = buff[i];
        if (!rc) rc = sink(ctx,rec,7);
      }
    }
    if (pmbuf==last) break;
  }
  if (poly) gree (poly,"hwalkpoly");
  gree (cols,"hwalk");
  return (rc);
}

/* User has issued a clear.  
   This may also indicate the start or end of double buffering.  
   If we are not double buffering, just free up the memory buffer and return.  
   If we are starting up double buffering, we need another buffer chain.  
   If we are ending double buffering, all memory needs to be released.  
   If we are in the midst of double buffering, do a "swap" and free the foreground buffer. 

   Values for action are:
      0 -- new frame (clear display), wait before clearing.
      1 -- new frame, no wait.
      2 -- New frame in double buffer mode.  If not supported
           has same result as action=1.  Usage involves multiple
           calls with action=2 to obtain an animation effect.  
      7 -- new frame, but just clear graphics.  Do not clear  
           event queue; redraw buttons. 
      8 -- clear only the event queue.
      9 -- clear only the X request buffer
*/ 

void gxhfrm (gaint iact) {
struct gxmbuf *pmbuf, *pmbufl;
gaint gen;

  /* Start up double buffering */
  if (iact==2 && dbmode==0) { 
    gxhundoanim();
    mbufrel(1); 
    if (mbufanch==NULL) mbufget();
    mbufanch2 = mbufanch;
    mbuflast2 = mbuflast;
    mbufanch = NULL;
    mbuflast = NULL;
    mbufget();
    dbmode = 1; 
  }

  /* End of double buffering */
  if (iact!=2 && dbmode==1) {
    if (undoarm) {                          /* a clear after a display went through its frames */
      undohold = 1;
      if (gxhprims(mbufanch,0,mbuflast)) {  /* something was drawn since: that is the picture */
        pmbuf = mbufanch;
        pmbufl = mbuflast;
        gen = undogen;
        mbufanch = mbufanch2;
        mbufrel(0);
        mbufanch = pmbuf;
        mbuflast = pmbufl;
        mbufanch2 = mbuflast2 = NULL;
        dbmode = 0;
        undogen = gen;
      } else gxhfrmkeep();
      undohold = 0;
      gxhundoaside();
      mbuferror = 0;
      return;
    }
    mbufrel(0);
    mbufanch = mbufanch2;
    mbufrel(1);
    dbmode = 0;
    mbuferror = 0;
    return;
  }

  /* If double buffering, swap buffers */
  if (dbmode) {
    showngen = undogen;   /* The background frame is the displayed one from here */
    pmbuf = mbufanch;     /* Save pointer to background buffer */
    pmbufl = mbuflast;
    mbufanch = mbufanch2;
    mbufrel(1);           /* Get rid of former foreground buffer */
    mbufanch2 = pmbuf;    /* Set foreground to former background */
    mbuflast2 = pmbufl; 
  } 
  else {
    /* Not double buffering: set the frame aside for undo, or free buffers */
    if (undoarm) gxhundoaside();
    else mbufrel(1);
  }
  if (!dbmode) mbuferror = 0;        /* Reset error state on clear command */
}

/* In double buffering, empty the frame being drawn. Returns 0 otherwise. */

gaint gxhfrmdrop (void) {
  if (!dbmode) return (0);
  mbufrel(1);
  return (1);
}

gaint gxhdouble (void) {
  return (dbmode);
}

/* Leave double buffering: the displayed frame is the page from here on. Undo
   steps stay, but for those of the frame that was being drawn. */

void gxhfrmkeep (void) {
gaint i,n,gen,hold;
  if (!dbmode) return;
  gen = undogen;
  for (i=n=0; i<undocnt; i++) {
    if (!undostk[i].frame && undostk[i].mark.gen==gen) gxhundodrop (undostk+i);
    else undostk[n++] = undostk[i];
  }
  undocnt = n;
  hold = undohold;
  undohold = 1;
  mbufrel(0);
  undohold = hold;
  mbufanch = mbufanch2;
  mbuflast = mbuflast2;
  mbufanch2 = NULL;
  mbuflast2 = NULL;
  dbmode = 0;
  mbuferror = 0;
  if (mbufanch==NULL) mbufget();
  undogen = showngen;
}


/* Redraw based on contents of current buffers.  Items that persist from plot
   to plot ARE NOT IN THE META BUFFER; these items are set in the hardware attribute
   database and are queried by the backend. 

   This routine is called from gxX (ie, a lower level of the backend rendering), 
   and this routine calls back into gxX.  This is not, however, implemented as
   true recursion -- events are disabled in gxX during this redraw, so addtional
   levels of recursion are not allowed.  

   If dbflg, draw from the background buffer.  Otherwise draw from the 
   foreground buffer.

   In double buffering, there is nothing yet in the picture being drawn
   right after a swap, or after display went through a looping environment.
   Printing then takes the displayed one: it used to give an empty page. */

void gxhdrw (gaint dbflg, gaint pflg) {
struct gxmbuf *pmbuf,*last,*next;
float *buff;
int *iii,n;
gadouble r,s,x,y,w,h,ang;
gadouble *xybuf;
gaint ppp,cmd,op1,op2,op3,op4,op5,fflag,xyc=0,fn,sig,cut=0,cnt=0,level=-1,nbuf=0;
signed char *ch;
char ccc,*uch;

  if (dbflg && !dbmode) {
    printf ("Logic error 0 in Redraw.  Contact Developer.\n");
    return;
  }

  if (psubs==NULL) psubs = getpsubs();  /* get ptrs to the graphics printing functions */
  if (dsubs==NULL) dsubs = getdsubs();  /* get ptrs to the graphics display functions */
 
  if (dbflg || (pflg && dbmode && !gxhprims(mbufanch,0,mbuflast))) {
    pmbuf = mbufanch2;
    last = mbuflast2;
  } else {
    pmbuf = mbufanch;
    last = mbuflast;
  }

  fflag = 0;
  xybuf = NULL;
  if (pflg) {
    for (n=1,next=pmbuf; next && next!=last; next=next->fpmbuf) n++;
    level = gaprogbeg("",n);
  }

  while (pmbuf) {
    ppp = 0;
    if (pflg) gaprogstep(nbuf++);
    while (ppp < pmbuf->used) {

      /* Get message type */
 
      ch = (signed char *)(pmbuf->buff + ppp);
      cmd = (gaint)(*ch);
      if (cmd != 99) {
        printf ("Metafile buffer is corrupted\n");
        printf ("Unable to complete redraw and/or print operation\n");
        return;
      }
      cmd = (gaint)(*(ch+1));
      ppp++;

      /* Ctrl-C ends printing: what is left is not drawn. The colors that it
         defines still are those in use now. A redraw is always finished: the
         display would not show what the picture is. */

      if (pflg && !cut && (++cnt&255)==0) cut = gaqsig();
      if (cut && cmd!=-5 && (n=gxhwords(cmd))>=0) {
        ppp += n;
        continue;
      }

      /* Handle various message types */
      /* -9 is end of file.  Should not happen. */

      if (cmd==-9) {
        printf ("Logic Error 4 in Redraw.  Notify Developer\n");
        return;
      }

      /*  -1 indicates start of file.  Should not occur. */

      else if (cmd==-1) {
        printf ("Logic Error 8 in Redraw.  Notify Developer\n");
        return;
      }
  
      /* -2 indicates new frame.  Also should not occur */

      else if (cmd==-2) {
        printf ("Logic Error 12 in Redraw.  Notify Developer\n");
        return;
      }

      /* -3 indicates new color.  One arg; color number.  */
  
      else if (cmd==-3) {
        iii = (int *)(pmbuf->buff + ppp);
        op1 = (gaint)(*iii);
	if (pflg) 
	  psubs->gxpcol (op1);          /* for printing */
	else 
	  dsubs->gxdcol (op1);          /* for hardware */
        ppp++;
      }

      /* -4 indicates new line thickness.  It has two arguments */
 
      else if (cmd==-4) {
        iii = (int *)(pmbuf->buff + ppp);
        op1 = (gaint)(*iii);
	if (pflg)
	  psubs->gxpwid (op1);          /* for printing */
	else
	  dsubs->gxdwid (op1);          /* for hardware */
        ppp += 2;
      }

      /*  -5 defines a new color, in rgb.  It has five int args */

      else if (cmd==-5){
        iii = (int *)(pmbuf->buff + ppp);
        op1 = (gaint)(*iii);
        iii = (int *)(pmbuf->buff + ppp + 1);
        op2 = (gaint)(*iii);
        iii = (int *)(pmbuf->buff + ppp + 2);
        op3 = (gaint)(*iii);
        iii = (int *)(pmbuf->buff + ppp + 3);
        op4 = (gaint)(*iii);
        iii = (int *)(pmbuf->buff + ppp + 4);
        op5 = (gaint)(*iii);
        gxdbacol (op1,op2,op3,op4,op5);   /* update the data base */
	if (pflg) 
	  psubs->gxpacol (op1);                 /* for printing (no-op for cairo) */
	else 
	  dsubs->gxdacol (op1,op2,op3,op4,op5); /* for hardware (no-op for cairo) */
        ppp += 5;
      }

      /* -6 is for a filled rectangle.  It has four args. */ 
 
      else if (cmd==-6){
        buff = pmbuf->buff + ppp;
        r = (gadouble)(*buff);
        s = (gadouble)(*(buff+1));
        x = (gadouble)(*(buff+2));
        y = (gadouble)(*(buff+3));
	if (pflg) 
	  psubs->gxprec(r,s,x,y);          /* for printing */
	else
	  dsubs->gxdrec(r,s,x,y);          /* for hardware */
        ppp += 4;
      }

      /* -7 indicates the start of a polygon fill.  It has one arg, 
         the length of the polygon.  We allocate an array for the entire
         polygon, so we can present it to the hardware backend in 
         on piece. */

      else if (cmd==-7) {
        iii = (int *)(pmbuf->buff + ppp);
        op1 = (gaint)(*iii);
        xybuf = (gadouble *)galloc(sizeof(gadouble)*op1*2,"gxybuf");
        if (xybuf==NULL) {
          printf ("Memory allocation error: Redraw\n");
          return;
        }
        xyc = 0;
        fflag = 1;
        ppp += 1;
	/* tell printing layer about new polygon. */
	if (pflg) psubs->gxpbpoly();  
      }

      /* -8 is to terminate polygon fill.  It has no args */

      else if (cmd==-8) {
        if (xybuf==NULL) {
          printf ("Logic Error 16 in Redraw.  Notify Developer\n");
          return;
        }
	if (pflg) 
	  psubs->gxpepoly (xybuf,xyc);  /* for printing */
	else
	  dsubs->gxdfil (xybuf,xyc);    /* for hardware */
        gree (xybuf,"gxybuf");
        xybuf = NULL;
        fflag = 0;
      }

      /* -10 is a move to instruction.  It has two double args */ 

      else if (cmd==-10) {
        buff = pmbuf->buff + ppp;
        x = (gadouble)(*buff);
        y = (gadouble)(*(buff+1));
	if (fflag) {
	  xybuf[xyc*2] = x;
	  xybuf[xyc*2+1] = y;
	  xyc++;
	}
	if (pflg) 
	  psubs->gxpmov(x,y);            /* for printing */
	else         
	  dsubs->gxdmov(x,y);            /* for hardware */
        ppp += 2;
      }

      /*  -11 is draw to.  It has two double args. */  
        
      else if (cmd==-11) {
        buff = pmbuf->buff + ppp;
        x = (gadouble)(*buff);
        y = (gadouble)(*(buff+1));
	if (fflag) {
	  xybuf[xyc*2] = x;
	  xybuf[xyc*2+1] = y;
	  xyc++;
	}
	if (pflg) 
	  psubs->gxpdrw(x,y);            /* for printing */
	else 
	  dsubs->gxddrw(x,y);            /* for hardware */
        ppp += 2;
      }
      
      /* -12 indicates new fill pattern.  It has three arguments. */
 
      else if (cmd==-12) {
	/* This is a no-op for cairo; X-based pattern drawing */
        buff = pmbuf->buff + ppp;
	dsubs->gxdptn ((gaint)*(buff+0),(gaint)*(buff+1),(gaint)*(buff+2));
	if (pflg) 
	  psubs->gxpflush(); 
        ppp += 3;
      }

      /* -20 is a draw widget.  We will redraw it in current state. */

      else if (cmd==-20) {
	/* This is a no-op for cairo; X-based buttonwidget drawing */
        buff = pmbuf->buff + ppp;
	dsubs->gxdpbn ((gaint)*(buff+0),NULL,1,0,-1);
	if (pflg) 
	  psubs->gxpflush(); 
        ppp += 1;
      }

      /* -21 is for drawing a single character in the indicated font and size */

      else if (cmd==-21) {
        ch = (signed char *)(pmbuf->buff + ppp - 1);
        fn = (gaint)(*(ch+3));
        uch = (char *)(pmbuf->buff + ppp - 1);
        ccc = *(uch+2);
        buff = pmbuf->buff + ppp;
        x = (gadouble)(*buff);
        y = (gadouble)(*(buff+1));
        w = (gadouble)(*(buff+2));
        h = (gadouble)(*(buff+3));
        ang = (gadouble)(*(buff+4));
	if (pflg) 
	  r = psubs->gxpch (ccc,fn,x,y,w,h,ang);     /* print a character */
	else 
	  r = dsubs->gxdch (ccc,fn,x,y,w,h,ang);     /* draw a character */
        ppp += 5;
      }

      /* -22 is for a signal. It has one signed character argument */

      else if (cmd==-22) {
	ch = (signed char *)(pmbuf->buff + ppp - 1);
	sig = (gaint)(*(ch+2));
	if (pflg) 
	  psubs->gxpsignal(sig); 
	else 
	  dsubs->gxdsignal(sig);
	ppp++;
      }

      /* -23 is for the clipping area. It has four args. */ 
 
      else if (cmd==-23){
        buff = pmbuf->buff + ppp;
        r = (gadouble)(*buff);
        s = (gadouble)(*(buff+1));
        x = (gadouble)(*(buff+2));
        y = (gadouble)(*(buff+3));
	if (pflg) 
	  psubs->gxpclip(r,s,x,y);          /* for printing */
	else
	  dsubs->gxdclip(r,s,x,y);          /* for hardware */
        ppp += 4;
      }

      /* Any other command would be invalid */

      else {
         printf ("Logic Error 20 in Redraw.  Notify Developer\n");
        return;
      }
    } 
    if (pmbuf == last) break;
    pmbuf = pmbuf->fpmbuf;
  }
  if (xybuf) gree (xybuf,"gxybuf");
  /* tell hardware and printing layer we are finished */
  if (pflg && !cut) psubs->gxpflush();  
  if (pflg) {
    gaprogend(level);
    gaprogstep(1);                       /* of making the file */
  }
  dsubs->gxdopt(4);
}


/* Allocate and chain another buffer area */

gaint mbufget (void) {
struct gxmbuf *pmbuf;

  if (mbufanch==NULL) {
    pmbuf = (struct gxmbuf *)galloc(sizeof(struct gxmbuf),"mbufanch");  
    if (pmbuf==NULL) return (1);
    mbufanch = pmbuf;                  /* set the new buffer structure as the anchor */
    mbuflast = pmbuf;                  /* ... and also as the last one */
    pmbuf->buff = (float *)galloc(sizeof(float)*BWORKSZ,"anchbuff");  /* allocate a buffer */
    if (pmbuf->buff==NULL) return(1);
    pmbuf->len = BWORKSZ;              /* set the buffer length */
    pmbuf->used = 0;                   /* initialize the buffer as unused */
    pmbuf->fpmbuf = NULL;              /* terminate the chain */
  }
  else {
    if (mbuflast->fpmbuf==NULL) {      /* no more buffers in the chain */
      pmbuf = (struct gxmbuf *)galloc(sizeof(struct gxmbuf),"mbufnew");  
      if (pmbuf==NULL) return (1);
      mbuflast->fpmbuf = pmbuf;        /* add the new buffer structure to the chain */
      mbuflast = pmbuf;                /* reset mbuflast to the newest buffer structure in the chain */
      pmbuf->buff = (float *)galloc(sizeof(float)*BWORKSZ,"newbuff");  /* allocate a buffer */
      if (pmbuf->buff==NULL) return(1);
      pmbuf->len = BWORKSZ;            /* set the buffer length */
      pmbuf->used = 0;                 /* initialize the buffer as unused */
      pmbuf->fpmbuf = NULL;            /* terminate the chain */
    }
    else {                             /* we'll just re-use what's already been chained up */
      pmbuf = mbuflast->fpmbuf;        /* get the next buffer in the chain */
      pmbuf->used = 0;                 /* reset this buffer to unused */
      mbuflast = pmbuf;                /* set mbuflast to point to this buffer */
    }
  }
  return (0);
}

/* Free buffer chain.  
   If flag is 1, leave allocated buffers alone and mark the anchor as unused 
   If flag is 0, free all buffers, including the anchor
*/

void mbufrel (gaint flag) {
struct gxmbuf *pmbuf,*pmbuf2;
gaint i;

  gxhundoclr();          /* Saved undo positions do not survive a reset */
  i = flag;
  pmbuf = mbufanch;                /* point at the anchor */
  while (pmbuf) {
    pmbuf2 = pmbuf->fpmbuf;        /* get next link in chain */
    if (!i) {                      /* this part only gets executed when flag is 0 */
      if (pmbuf->buff) gree (pmbuf->buff,"gxmbuf");
      gree (pmbuf,"mbufbuff");     /* free the pmbuf link */
      i = 0; 
    }
    pmbuf = pmbuf2;                /* move up the chain */
  }
  if (!flag) {
    mbufanch = NULL;               /* no more metabuffer */
  } 
  else {
    if (mbufanch) mbufanch->used = 0;
  }
  mbuflast = mbufanch;
}

void gxmbuferr() {
  printf ("Error in gxmeta: Unable to allocate meta buffer\n");
  printf ("                 Buffering for the current plot is disabled\n");
  mbuferror = 1;
  mbufrel(0);
}

