/* Added in 2026: the commands behind the picture (gapict.c). GPLv2; see
   COPYING. */

#ifndef GAPICT_H
#define GAPICT_H
#include "gatypes.h"
struct gacmn;

/* What is known of a script that was run (struct piccall) */
#define PIC_ENDED   1    /* it has ended */
#define PIC_LIBRARY 2    /* it came with GrADS */
#define PIC_SHOWS   4    /* it opened a file or displayed data */
#define PIC_ACTS    8    /* it did something that can't simply be done again: wrote
                            a file, ran a program, waited for the user, ... */
#define PIC_OPENUP 16    /* never named as one command: exec, repeat */

gaint gapicbegin (const char *, struct gacmn *);
void  gapicend (gaint, struct gacmn *);
void  gapicscript (gaint);
void  gapicpath (const char *);
void  gapicflag (gaint);
gaint gapicquery (const char *, struct gacmn *);
gaint gapicwrite (const char *, struct gacmn *);
gaint gapicreplay (const char *, struct gacmn *);
gaint gapicreplaying (void);
gaint gapicnumber (void);
void  gapicundone (gaint, gaint);
void  gapicback (void);

/* What displays and defines calculated, for the trials of q commands */
struct gastat;
struct gadefn;
struct gafile;
void  gapicstore (const char *, struct gastat *, struct gacmn *, gadouble);
gaint gapicrecall (const char *, struct gastat *, struct gacmn *);
char *gapickey (const char *, struct gastat *, gadouble, const gaint *);
void  gapicdefined (const char *, const char *, struct gastat *, struct gadefn *, gadouble);
struct gafile *gapicrecalled (const char *, const char *, struct gastat *);
void  gapicchanged (struct gadefn *, const char *);
#endif
