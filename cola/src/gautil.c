/* Copyright (C) 1988-2018 by George Mason University. See file COPYRIGHT for more information. */
/* Modified in 2026 for the terminal display and calculation progress; see COPYING. */

/* Originally authored by B. Doty */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <limits.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include <signal.h>
#include <unistd.h>
#include <pwd.h>
/* 
 * Include ./configure's header file
 */
#ifdef HAVE_CONFIG_H

#include "config.h"

/* If autoconfed, only include malloc.h when it's present */
#ifdef HAVE_MALLOC_H
#include <malloc.h>
#endif

#else /* undef HAVE_CONFIG_H */

#include <malloc.h>

#endif /* HAVE_CONFIG_H */

#include "grads.h"
#include "gx.h"

struct gamfcmn mfcmn;

/* A complete positive decimal integer, with checked accumulation. */
gaint gaposint (const char *str, gaint *value) {
  gaint n=0, digit, seen=0;
  while (isspace((unsigned char)*str)) str++;
  while (*str>='0' && *str<='9') {
    digit=*str++-'0';
    if (n>(INT_MAX-digit)/10) return 1;
    n=n*10+digit;
    seen=1;
  }
  while (isspace((unsigned char)*str)) str++;
  if (!seen || *str || n<1) return 1;
  *value=n;
  return 0;
}

/* Metadata only: use the full descriptor dimensions, independent of SET.
   Shared by expression and script functions; never opens a data file. */
gaint gadimsize (struct gafile *first, struct gafile *dfile,
                 const char *axis, const char *file, gaint *size) {
  struct gafile *pfi=dfile;
  const char *axes="xyzte", *pos;
  gaint n, dim;
  if (!axis || !*axis || axis[1] ||
      !(pos=strchr(axes,tolower((unsigned char)*axis)))) {
    gaprnt(0,"DIMSIZE error: Axis must be x, y, z, t, or e\n");
    return 1;
  }
  dim=(gaint)(pos-axes);
  if (file) {
    if (gaposint(file,&n)) {
      gaprnt(0,"DIMSIZE error: File number must be a positive integer\n");
      return 1;
    }
    pfi=first;
    while (pfi && --n) pfi=pfi->pforw;
  }
  if (!pfi) {
    gaprnt(0,"DIMSIZE error: No open file at the requested file number\n");
    return 1;
  }
  if (((pfi->type==2 || pfi->type==3) && dim<3) || pfi->dnum[dim]<1) {
    gaprnt(0,"DIMSIZE error: File has no grid dimension on this axis\n");
    return 1;
  }
  *size=pfi->dnum[dim];
  return 0;
}

const char *gatxtl(const char *str, gaint color);
char *gatxtlp(char *str);

/* Set while GrADS waits for a command line, so that Ctrl-C starts a fresh
   line instead of interrupting anything: 1 with readline, 2 without. */
volatile sig_atomic_t ga_at_prompt = 0;
static char ga_prompt_text[300];

/* A line that does not fit is not run at all: its first part could do
   something else than what was asked for. */

static void gatoolong (char *cmd, gaint size) {
  printf ("Command too long; the limit is %i characters\n",size-1);
  *cmd = '\0';
}

/* Retrieves the next command from the user into cmd, which has room for
   size characters with the null at the end.  Leading blanks
   are stripped.  The number of characters entered before the
   CR is returned, or -1 at the end of the input.  The CR stays in cmd:
   the echo of the command in IPC mode ends with it.                  */

gaint nxtcmd (char *cmd, gaint size, char *prompt) {
gaint c,cnt;

#ifndef STNDALN
  gaprogreset();
  gxidle();
#endif
  snprintf(ga_prompt_text,sizeof(ga_prompt_text),"%s ",gatxtl(prompt,-1));
  printf ("%s",ga_prompt_text);
  fflush(stdout);
  cnt = 0;
  ga_at_prompt = 2;
  while ((c=getchar())!='\n' && c!=EOF) {
    if (cnt==0 && c==' ') continue;
    if (cnt<size-2) cmd[cnt] = (char)c;
    cnt++;
  }
  ga_at_prompt = 0;
  if (c==EOF && cnt==0) return (-1);
  if (cnt>size-2) {
    gatoolong (cmd,size-1);
    return (0);
  }
  cmd[cnt] = '\n';
  cmd[cnt+1] = '\0';
  return (cnt);
}


/* Date/Time manipulation routines.  Note that these routines
   are not particularly efficient, thus Date/Time conversions
   should be kept to a minimum.                                      */

static gaint mosiz[13] = {0,31,28,31,30,31,30,31,31,30,31,30,31};
static gaint momn[13] = {0,44640,40320,44640,43200,44640,43200,
                        44640,44640,43200,44640,43200,44640};
static gaint mnacum[13] = {0,0,44640,84960,129600,172800,217440,
                        260640,305280,349920,393120,437760,480960};
static gaint mnacul[13] = {0,0,44640,86400,131040,174240,218880,
                        262080,306720,351360,394560,439200,482400};

/* Add an offset to a time.  Output to dto.                          */

void timadd (struct dt *dtim, struct dt *dto) {
gaint i;
gaint cont;

  /* First add months and years.  Normalize as needed.               */
  dto->mo += dtim->mo;
  dto->yr += dtim->yr;

  while (dto->mo>12) {
    dto->mo -= 12;
    dto->yr++;
  }

  /* Add minutes, hours, and days directly.  Then normalize
     to days, then normalize extra days to months/years.             */

  dto->ns += dtim->ns;
  dto->mn += dtim->mn;
  if (dto->ns>=GA_MIN_NS) { dto->ns-=GA_MIN_NS; dto->mn++; }
  dto->hr += dtim->hr;
  dto->dy += dtim->dy;

  if (dto->mn > 59) {
    i = dto->mn / 60;
    dto->hr += i;
    dto->mn = dto->mn - (i*60);
  }
  if (dto->hr > 23) {
    i = dto->hr / 24;
    dto->dy += i;
    dto->hr = dto->hr - (i*24);
  }

  cont = 1;
  while (dto->dy > mosiz[dto->mo] && cont) {
    if (dto->mo==2 && qleap(dto->yr)) {
      if (dto->dy == 29) cont=0;
      else {
        dto->dy -= 29;
        dto->mo++;
      }
    } else {
      dto->dy -= mosiz[dto->mo];
      dto->mo++;
    }
    while (dto->mo > 12) {dto->mo-=12; dto->yr++;}
  }
}

/* Subtract an offset from a time.  Subtract minutes/hours/days
   first so that we will exactly reverse the operation of timadd     */

void timsub (struct dt *dtim, struct dt *dto) {
gaint s1,s2;

  /* Subtract minutes, hour, and days directly.  Then normalize
     to days, then normalize deficient days from months/years.       */

  dto->ns = dtim->ns - dto->ns;
  dto->mn = dtim->mn - dto->mn;
  if (dto->ns<0) { dto->ns+=GA_MIN_NS; dto->mn--; }
  dto->hr = dtim->hr - dto->hr;
  dto->dy = dtim->dy - dto->dy;
  s1 = dto->mo; s2 = dto->yr;
  dto->mo = dtim->mo;
  dto->yr = dtim->yr;

  while (dto->mn < 0) {dto->mn+=60; dto->hr--;}
  while (dto->hr < 0) {dto->hr+=24; dto->dy--;}

  while (dto->dy < 1) {
    dto->mo--;
    if (dto->mo < 1) {dto->mo=12; dto->yr--;}
    if (dto->mo==2 && qleap(dto->yr)) dto->dy += 29;
    else dto->dy += mosiz[dto->mo];
  }

  /* Now subtract months and years.  Normalize as needed.            */

  dto->mo = dto->mo - s1;
  dto->yr = dto->yr - s2;

  while (dto->mo < 1) {dto->mo+=12; dto->yr--;}

  /* Adjust for leaps */

  if (dto->mo==2 && dto->dy==29 && !qleap(dto->yr)) {
    dto->mo=3; dto->dy=1;
  }
}

/* Keep calendar arithmetic in whole minutes and the remainder in integer
   nanoseconds. The eight-number axis descriptor still uses minutes. */
gadouble ga_minutes (struct dt *a, struct dt *b) {
  return timdif(a,b,0) + (b->ns-a->ns)/(gadouble)GA_MIN_NS;
}

static void time_origin (gadouble *vals, struct dt *start) {
  start->yr = (gaint)(vals[0]+0.1);
  start->mo = (gaint)(vals[1]+0.1);
  start->dy = (gaint)(vals[2]+0.1);
  start->hr = (gaint)(vals[3]+0.1);
  start->mn = (gaint)vals[4];
  start->ns = llround((vals[4]-start->mn)*GA_MIN_NS);
}

/* Convert from Absolute time (year/month/day/etc.) to grid
   coordinate.                                                       */

gadouble t2gr (gadouble *vals, struct dt *dtim) {
struct dt stim;
gaint eyear;
gadouble mins;
gadouble val,*moincr,*mnincr,rdiff;

  /* Get constants associated with this conversion                   */

  time_origin(vals,&stim);
  moincr = vals+5;
  mnincr = vals+6;

  /* If the increment for this conversion is days, hours, or minutes,
     then we do our calculations in minutes.  If the increment is
     months or years, we do our calculations in months.              */


  if (*mnincr>0) {
    long double ticks = (long double)timdif(&stim,dtim,0)*GA_MIN_NS + (dtim->ns-stim.ns);
    return 1.0 + (gadouble)(ticks / roundl((long double)*mnincr*GA_MIN_NS));
  } else {
    eyear = stim.yr;
    if (stim.yr > dtim->yr) eyear = dtim->yr;
    rdiff = (((dtim->yr - eyear)*12) + dtim->mo) -
            (((stim.yr - eyear)*12) + stim.mo);
    stim.yr = dtim->yr;
    stim.mo = dtim->mo;
    mins = ga_minutes(&stim,dtim);
    if (mins>0) {
      if (dtim->mo==2 && qleap(dtim->yr) ) {
        rdiff = rdiff + (((gadouble)mins)/41760.0);
      } else {
        rdiff = rdiff + (((gadouble)mins)/((gadouble)momn[dtim->mo]));
      }
    }
    val = rdiff/(*moincr);
    val += 1.0;
    return (val);
  }
}

/* Convert from a t grid coordinate to an absolute time.  No time is farther
   away than a whole number of minutes, or months, can tell.       */

#define FARTHEST (INT_MAX-100.0)

void gr2t (gadouble *vals, gadouble gr, struct dt *dtim) {
struct dt stim;
gadouble *moincr,*mnincr;
gadouble v;

  /* Get constants associated with this conversion                   */
  time_origin(vals,&stim);
  moincr = vals+5;
  mnincr = vals+6;

  /* Initialize output time                                          */
  dtim->yr = 0;
  dtim->mo = 0;
  dtim->dy = 0;
  dtim->hr = 0;
  dtim->mn = 0;

  /* Do conversion if increment is in minutes.                       */
  dtim->ns = 0;
  if (*mnincr>0) {
    v = fmax(fmin(*mnincr * (gr-1.0),FARTHEST),-FARTHEST);
    if (*mnincr!=floor(*mnincr) || stim.ns) {
      /* Multiply the rounded step, never the floating-point calendar date. */
      long double ticks = roundl(fabsl((long double)gr-1)*roundl((long double)*mnincr*GA_MIN_NS));
      ticks = fminl(ticks,(long double)FARTHEST*GA_MIN_NS);
      dtim->mn = (gaint)(ticks/GA_MIN_NS);
      dtim->ns = (long long)fmodl(ticks,GA_MIN_NS);
      if (v<0) timsub(&stim,dtim);
      else timadd(&stim,dtim);
      return;
    }
    dtim->mn = (gaint)round(v);
    if (dtim->mn<0) {
      dtim->mn = -1 * dtim->mn;
      timsub (&stim,dtim);
    } else {
      timadd (&stim,dtim);
    }
    return;

  /* Do conversion if increment is in months.  Same as for minutes,
     except special handling is required for partial months.   
     JMA There is a bug here, and some precision decisions that need attention */

  } else {
    v = fmax(fmin(*moincr * (gr-1.0),FARTHEST),-FARTHEST);
    if (v<0.0) dtim->mo = (gaint)(v-0.9999); /* round (sort of)       */
    else dtim->mo = (gaint)(v+0.0001);
    v = v - (gadouble)dtim->mo;                /* Get fractional month  */
    if (dtim->mo<0) {
      dtim->mo = -1 * dtim->mo;
      timsub (&stim,dtim);
    } else timadd (&stim,dtim);
    if (v<0.0001) return;         /* if fraction small, return       */

    if (dtim->mo==2 && qleap(dtim->yr) ) {
      v = v * 41760.0;
    } else {
      v = v * (gadouble)momn[dtim->mo];
    }
    stim = *dtim;
    dtim->yr = 0;
    dtim->mo = 0;
    dtim->dy = 0;
    dtim->hr = 0;
    dtim->ns = 0;
    dtim->mn = (gaint)(v+0.5);
    timadd (&stim,dtim);
    return;
  }
}

/* Calculate the difference between two times and return the
   difference in minutes (if flag==0) or months (if flag==1). 
   The calculation is time2 - time1, so
   if time2 is earlier than time1, the result is negative.           */

gaint timdif (struct dt *dtim1, struct dt *dtim2, gaint flag) {
int64_t min1,min2;
gaint mon1,mon2,yr;
struct dt *temp;
gaint swap,mo1,mo2;

  swap = 0;
  if (dtim1->yr > dtim2->yr) {
    temp = dtim1;
    dtim1 = dtim2;
    dtim2 = temp;
    swap = 1;
  }

  /* add up minutes/months for each year between time2 and time1 */
  min1 = 0;
  min2 = 0;
  mon2 = 0;
  yr = dtim1->yr;
  while (yr < dtim2->yr) {
    if (qleap(yr)) min2 += 527040L;
    else min2 += 525600L;
    mon2 += 12;
    yr++;
  }

  if (flag) {
    /* return months */  
    mon1 = dtim1->mo;
    mon2 += dtim2->mo;
    if (swap) return (mon1-mon2);
    else return (mon2-mon1);
  } 
  else {
    /* return minutes */
    mo1 = dtim1->mo;
    mo2 = dtim2->mo;
    if (qleap(dtim1->yr)) {
      min1 = min1+mnacul[mo1]+(dtim1->dy*1440L)+(dtim1->hr*60L)+dtim1->mn;
    } else {
      min1 = min1+mnacum[mo1]+(dtim1->dy*1440L)+(dtim1->hr*60L)+dtim1->mn;
    }
    if (qleap(dtim2->yr)) {
      min2 = min2+mnacul[mo2]+(dtim2->dy*1440L)+(dtim2->hr*60L)+dtim2->mn;
    } else {
      min2 = min2+mnacum[mo2]+(dtim2->dy*1440L)+(dtim2->hr*60L)+dtim2->mn;
    }
    min2 -= min1;
    if (min2>INT_MAX) min2 = INT_MAX;   /* they are more than 4000 years apart */
    return ((gaint)(swap ? -min2 : min2));
  }
}

/* Test for leap year.  Rules are:

      Divisible by 4, it is a leap year, unless....
      Divisible by 100, it is not a leap year, unless...
      Divisible by 400, it is a leap year.                           */

gaint qleap (gaint year)  {
gaint i,y;

/*mf - disable if 365 day calendar mf*/

 if(mfcmn.cal365 == 1) return(0);

  y = year;

  i = y / 4;
  i = (i*4) - y;
  if (i!=0) return (0);

  i = y / 100;
  i = (i*100) - y;
  if (i!=0) return (1);

  i = y / 400;
  i = (i*400) - y;
  if (i!=0) return (0);

  return (1);


}

static char *mons[12] = {"jan","feb","mar","apr","may","jun",
			 "jul","aug","sep","oct","nov","dec"};

/* A number in a date, a time, or an increment of time.  Returns NULL, after a
   message, if it is too big. */

static char *dtnum (char *ch, gaint *val, const char *what) {
char *end=intprs(ch,val);
  if (end==NULL || *val>999999) {
    gaprntf (0,"Syntax Error:  Invalid Date/Time %s.\n",what);
    gaprntf (0,"  %.*s -- too large\n",(gaint)strspn(ch,"0123456789"),ch);
    return (NULL);
  }
  return (end);
}

/* Optional decimal part of a seconds field. */
static char *subsecond (char *p, long long *ns) {
  long long place=100000000;
  if (*p!='.') return p;
  p++;
  if (!isdigit((unsigned char)*p)) return NULL;
  while (isdigit((unsigned char)*p)) {
    if (!place) return NULL;
    *ns += (*p++-'0')*place;
    place/=10;
  }
  return p;
}

/* Parse an absolute date/time value.  Format is:

   12:00:00.025z1jan1989 (jan,feb,mar,apr,may,jun,jul,aug,sep,oct,nov,dec)

   Must have Z or Month abbrev, or value is invalid.  'def' contains
   higher order missing values (usually from tmin in pst).  Lower order
   values are defaulted to be: dy = 1, hr = 0, mn = 0.              */

char *adtprs (char *ch, struct dt *def, struct dt *dtim) {
gaint val,flag,i;
char *pos;
char monam[5];

  pos = ch;

  dtim->ns = 0;
  dtim->mn = 0;
  dtim->hr = 0;
  dtim->dy = 1;

  if (*ch>='0' && *ch<='9') {
  flag = 0;
    if ((ch=dtnum(ch,&val,"value"))==NULL) return (NULL);
    if (*ch == ':' || tolower(*ch) == 'z') {
      if (val>23) {
        gaprnt (0,"Syntax Error:  Invalid Date/Time value.\n");
        gaprntf (0,"  Hour = %i -- greater than 23\n",val);
        return (NULL);
      }
      dtim->hr = val;
      if (*ch == ':') {
        ch++;
        if (*ch>='0' && *ch<='9') {
          if ((ch=dtnum(ch,&val,"value"))==NULL) return (NULL);
          if (val>59) {
            gaprnt (0,"Syntax Error:  Invalid Date/Time value.\n");
            gaprntf (0,"  Minute = %i -- greater than 59\n",val);
            return (NULL);
          }
          dtim->mn = val;
          if (*ch==':') {
            ch++;
            if (!isdigit((unsigned char)*ch) || !(ch=dtnum(ch,&val,"seconds")) || val>=60)
              return NULL;
            dtim->ns = val*1000000000LL;
            if (!(ch=subsecond(ch,&dtim->ns))) return NULL;
          }
          if (tolower(*ch)!='z') {
            gaprnt (0,"Syntax Error:  Invalid Date/Time value.\n");
            gaprnt (0,"  'z' delimiter is missing \n");
            return (NULL);
          }
          ch++;
          if (*ch<'0' || *ch>'9') val = def->dy;
          else if ((ch=dtnum(ch,&val,"value"))==NULL) return (NULL);
        } else {
          gaprnt (0,"Syntax Error:  Invalid Date/Time value.\n");
          gaprnt (0,"  Missing minute value \n");
          return (NULL);
        }
      } else {
        ch++;
        if (*ch<'0' || *ch>'9') val = def->dy;
        else if ((ch=dtnum(ch,&val,"value"))==NULL) return (NULL);
      }
    } else flag = 2;
    dtim->dy = val;
  } else flag = 1;

  for (i=0; i<3 && *(ch+i); i++) monam[i] = tolower((unsigned char)*(ch+i));
  monam[i] = '\0';

  i = 0;
  while (i<12 && !cmpwrd(monam,mons[i]) ) i++;
  i++;

  if (i==13) {
    if (flag==1) {
      gaprnt (0,"Syntax Error:  Invalid Date/Time value.\n");
      gaprnt (0,"  Expected month abbreviation, none found\n");
      return (NULL);
    }
    if (flag==2) {
      gaprnt (0,"Syntax Error:  Invalid Date/Time value.\n");
      gaprnt (0,"  Missing month abbreviation or 'z' delimiter\n");
      return (NULL);
    }
    dtim->mo = def->mo;
    dtim->yr = def->yr;
  } else {
    dtim->mo = i;
    ch+=3;
    /* parse year */
    if (*ch>='0' && *ch<='9') {
      /* use fullyear only if year 1 = 0001*/
      mfcmn.fullyear = (strspn(ch,"0123456789")>2);
      if ((ch=dtnum(ch,&val,"value"))==NULL) return (NULL);
    } else {
      val = def->yr;
    }

    /* turn off setting of < 100 years to 1900 or 2000 */
    if(mfcmn.fullyear == 0) {
      if (val<50) val+=2000;
      else if (val<100) val+=1900;
    }
    dtim->yr = val;
  }

  if (dtim->mo<1 || dtim->mo>12) return (ch);   /* what the caller gave for it, to see that it is missing */
  i = mosiz[dtim->mo];
  if (dtim->mo==2 && qleap(dtim->yr)) i = 29;
  if (dtim->dy > i) {
    gaprnt (0,"Syntax Error:  Invalid Date/Time value.\n");
    gaprntf (0,"  Day = %i -- greater than %i \n",dtim->dy,i);
    return (NULL);
  }
  return (ch);
}

/* Parse a relative date/time (offset).  Format is:

   nn (yr/mo/dy/hr/mn) with optional final seconds (sec or s)

   Examples:  5mo
              1dy12hr
              0.025sec

   Missing values are filled in with 0s.                             */

char *rdtprs (char *ch, struct dt *dtim) {
gaint flag,val;
char *pos;
char id[3];

  pos = ch;

  dtim->yr = 0;
  dtim->mo = 0;
  dtim->dy = 0;
  dtim->hr = 0;
  dtim->mn = 0;

  dtim->ns = 0;
  flag = 1;

  while (*ch>='0' && *ch<='9') {
    flag = 0;
    if ((ch=dtnum(ch,&val,"offset"))==NULL) return (NULL);
    if (*ch=='.' || (*ch=='s' && (!isalpha((unsigned char)ch[1]) || !strncmp(ch,"sec",3)))) {
      long long ns=(val%60)*1000000000LL;
      if (!(ch=subsecond(ch,&ns)) || *ch!='s') return NULL;
      ch+=!strncmp(ch,"sec",3) ? 3 : 1;
      if (isalnum((unsigned char)*ch) || *ch=='.') return NULL;
      dtim->mn+=val/60;
      dtim->ns=ns;
      return ch;
    }
    id[0] = *ch; id[1] = *(ch+1); id[2] = '\0';
    if (cmpwrd("yr",id)) dtim->yr = val;
    else if (cmpwrd("mo",id)) dtim->mo = val;
    else if (cmpwrd("dy",id)) dtim->dy = val;
    else if (cmpwrd("hr",id)) dtim->hr = val;
    else if (cmpwrd("mn",id)) dtim->mn = val;
    else {
      gaprnt (0,"Syntax Error:  Invalid Date/Time offset.\n");
      gaprntf (0,"  Expecting yr/mo/dy/hr/mn, found %s\n",id);
      return (NULL);
    }
    ch+=2;
  }
  if (flag) {
    gaprnt (0,"Syntax Error:  Invalid Date/Time offset.\n");
    gaprnt (0,"  No offset value given\n");
    return (NULL);
  }
  return (ch);
}


/* Compares two strings.  A match occurs if the leading
   blank-delimited words in the two strings match.  CR and NULL also
   serve as delimiters.                                               */

gaint cmpwrd (const char *ch1, const char *ch2) {

  while (*ch1==' '||*ch1=='\t') ch1++;  /* Advance past leading blanks.     */
  while (*ch2==' '||*ch2=='\t') ch2++;

  while (*ch1 == *ch2) {
    if (*ch1==' '||*ch1=='\t'||*ch1=='\0'||*ch1=='\n'||*ch1=='\r' ) return (1);
    ch1++; ch2++;
  }

  if ( (*ch1==' '||*ch1=='\t'||*ch1=='\0'||*ch1=='\n'||*ch1=='\r') &&
       (*ch2==' '||*ch2=='\t'||*ch2=='\0'||*ch2=='\n'||*ch2=='\r') ) return (1);
  return (0);
}
/* case insensitive version of cmpwrd  */

gaint cmpwrdl (char *ch1, char *ch2) {
  if(ch1 == NULL || ch2 == NULL) return(0);

  while (*ch1==' '||*ch1=='\t') ch1++;  /* Advance past leading blanks.     */
  while (*ch2==' '||*ch2=='\t') ch2++;

  while (tolower(*ch1) == tolower(*ch2)) {
    if (*ch1==' '||*ch1=='\t'||*ch1=='\0'||*ch1=='\n'||*ch1=='\r' ) return (1);
    ch1++; ch2++;
  }

  if ( (*ch1==' '||*ch1=='\t'||*ch1=='\0'||*ch1=='\n'||*ch1=='\r' ) &&
       (*ch2==' '||*ch2=='\t'||*ch2=='\0'||*ch2=='\n'||*ch2=='\r' ) ) return (1);
  return (0);
}

/* Moves a pointer to the start of the next blank-delimited word
   in a string.  If not found, NULL is returned.                     */

char * nxtwrd (char *ch) {

  while (*ch!=' '&&*ch!='\t') {                     /* Skip 1st word  */
    if (*ch == '\0' || *ch == '\n' || *ch == '\r') return (NULL);
    ch++;
  }
  while (*ch==' '||*ch=='\t') ch++;                 /* Find next word */
  if (*ch == '\0' || *ch == '\n' || *ch == '\r') return (NULL);
  return (ch);
}


/* Linear conversion routine for dimension conversions.               */

gadouble liconv (gadouble *vals, gadouble v) {
  return ( (*vals * v) + *(vals+1) );
}

/* The same for an axis that counts grid points, since the file says nothing of where
   they are.  By this function the rest of GrADS knows that X or Y are no longitudes
   and latitudes there: there is no map, the labels are plain numbers, and every grid
   box is as large as any other. */

gadouble countconv (gadouble *vals, gadouble v) {
  return (v*vals[0] + vals[1]);
}

gaint gacounted (gadouble (*conv) (gadouble *, gadouble)) {
  return (conv==countconv);
}

/* Non-linear scaling routine for discrete levels.  Linear interp
   between levels.  Scaling beyond upper and lower bounds is
   linear based on the last and first grid spacing, respectively.
   In each case a pointer to a list of values is provided.  The
   list contains in its first element the number of values
   in the list.    */

/* Convert a grid value to a world coordinate value.
   This operation needs to be efficient, since it gets done
   very often.  */

gadouble gr2lev (gadouble *vals, gadouble gr) {
gaint i;
  if (gr<1.0) return ( *(vals+1) + (1.0-gr)*(*(vals+1)-*(vals+2)) );
  if (gr>*vals) {
    i = (gaint)(*vals+0.1);
    return ( *(vals+i) + (gr-*vals)*(*(vals+i)-*(vals+i-1)) );
  }
  i = (gaint)gr;
  return (*(vals+i)+((gr-(gadouble)i)*(*(vals+i+1)-*(vals+i))));
}

/* Convert from world coordinate value to grid value.  This operation
   is not set up to be efficient, under the assumption that it won't
   get done all that often.  */

gadouble lev2gr (gadouble *vals, gadouble lev) {
gaint i,num;
gadouble gr;
  num = (gaint)(*vals+0.1);
  for (i=1; i<num; i++) {
    if ( (lev >= *(vals+i) && lev <= *(vals+i+1)) ||
         (lev <= *(vals+i) && lev >= *(vals+i+1)) ) {
      gr = (gadouble)i + (lev - *(vals+i))/(*(vals+i+1) - *(vals+i));
      return (gr);
    }
  }
  if (*(vals+1)<*(vals+num)) {
    if (lev<*(vals+1)) {
      gr = 1.0 + ((lev-*(vals+1))/(*(vals+2)-*(vals+1)));
      return (gr);
    }
    gr = (gadouble)i + ((lev-*(vals+i))/(*(vals+i)-*(vals+i-1)));
    return (gr);
  } else {
    if (lev>*(vals+1)) {
      gr = 1.0 + ((lev-*(vals+1))/(*(vals+2)-*(vals+1)));
      return (gr);
    }
    gr = (gadouble)i + ((lev-*(vals+i))/(*(vals+i)-*(vals+i-1)));
    return (gr);
  }
}

/* Convert from ensemble number to ensemble name */
const char *e2ens (struct gafile *pfi, gadouble e) {
  if ((gaint)(e-0.99) < pfi->dnum[4]) return (pfi->ens1[(gaint)(e-0.99)].name);
  return (NULL);
}



/* Parses a number in a character string.
   This routine will detect numbers of the form:
       nnnn
       -nnnn

   Args:    ch     - pointer to the number, in character form.
            val    - integer value returned
            return value  - address of 1st character past the
                            number parsed.  NULL if no number found
                            at pointer ch or if the number is an
                            invalid format.
             */

char *intprs (char *ch, gaint *val) {
int64_t v=0;
gaint nflag,flag;

  nflag = 0;
  if (*ch=='-') { nflag = 1; ch++; }
  else if (*ch=='+') ch++;

  *val = 0;
  flag = 1;

  while (*ch>='0' && *ch<='9') {
    v = v*10 + (*ch-'0');
    if (v>(int64_t)INT_MAX+nflag) return (NULL);     /* more than it can hold */
    flag = 0;
    ch++;
  }

  if (flag) return (NULL);

  *val = (gaint)(nflag ? -v : v);
  return (ch);
}

char *longprs (char *ch, long *val) {
gaint nflag,flag,dig;

  nflag = 0;
  if (*ch=='-') { nflag = 1; ch++; }
  else if (*ch=='+') ch++;

  *val = 0;
  flag = 1;

  while (*ch>='0' && *ch<='9') {
    dig = (gaint)(*ch-'0');
    *val = *val>(LONG_MAX-dig)/10 ? LONG_MAX : *val*10+dig;
    flag = 0;
    ch++;
  }

  if (flag) return (NULL);

  if (nflag) *val = -1 * *val;
  return (ch);
}


/* Converts strings to double */
char * getdbl(char *ch, gadouble *val) {
  char * pos;
  gadouble res;

  res = strtod(ch, &pos);
  if (pos==ch) {
    return NULL;
  } else {
    *val = res;
    return pos;
  }
}

/* The arguments of a command.  Go to the next one: returns 0 if there is none. */

gaint argnext (struct gaargs *a) {
char *ch=nxtwrd(a->at);
  if (ch==NULL) return (0);
  a->at = ch;
  return (1);
}

/* Is the argument this word? */

gaint argis (const struct gaargs *a, const char *word) {
  return (cmpwrd(a->at,word));
}

/* Is it a number?  If not, v stays as it is. */

gaint argisint (const struct gaargs *a, gaint *v) {
gaint i;
  if (intprs(a->at,&i)==NULL) return (0);
  *v = i;
  return (1);
}

gaint argisdbl (const struct gaargs *a, gadouble *v) {
gadouble d;
  if (getdbl(a->at,&d)==NULL) return (0);
  *v = d;
  return (1);
}

/* Is there a next argument, and is it a number? */

gaint argint (struct gaargs *a, gaint *v) {
  return (argnext(a) && argisint(a,v));
}

gaint argdbl (struct gaargs *a, gadouble *v) {
  return (argnext(a) && argisdbl(a,v));
}

/* Which of these words is it?  They stand for 0, 1, 2, and so on, or for the
   number behind a =, from which it goes on.  Returns 0 if it is none of them. */

gaint argoneof (const struct gaargs *a, const char *words, gaint *value) {
size_t len,given=strcspn(a->at,ARGEND);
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

/* The command from this argument on, as it was given */

char *argsaid (const struct gaargs *a) {
  return (a->com+(a->at-a->cmd));
}

/* A copy of the argument as it was given, or with a line end for its end of all
   that follows, and room for more letters behind it.  Returns NULL, after a
   message, if there is no memory. */

char *argtext (const struct gaargs *a, const char *end, size_t more) {
size_t len=strcspn(argsaid(a),end);
char *copy=(char *)galloc(len+more+1,"argtext");
  if (copy==NULL) {
    gaprnt (0,"Memory allocation Error\n");
    return (NULL);
  }
  memcpy (copy,argsaid(a),len);
  copy[len] = '\0';
  return (copy);
}

char *argword (const struct gaargs *a) {
  return (argtext(a,ARGEND,0));
}

/* Converts strings to double */
char * getflt(char *ch, gafloat *val) {
char * pos;
  *val = (gafloat)strtod(ch, &pos);
  if (pos==ch) {
    return NULL;
  } else {
    return pos;
  }
}



/* The number of grid points along x, y, z, t, or e, where a grid coordinate
   asks for it by name, as SET does: t=last or t=nt, and also t=last-4 or
   x=nx/2. Returns the place after it, or NULL if there is something else. */

static char *lastgrid (char *ch, const char *name, struct gafile *pfi, gadouble *v) {
const char *dims="xyzte",*p;
gadouble n;
gaint i,len;
char op;

  if (name[0]=='\0' || name[1]!='\0' || (p=strchr(dims,name[0]))==NULL) return (NULL);
  i = (gaint)(p-dims);
  if (!strncmp(ch,"last",4)) len = 4;
  else if (ch[0]=='n' && ch[1]==name[0]) len = 2;
  else return (NULL);
  ch += len;
  if (((pfi->type==2 || pfi->type==3) && i<3) || pfi->dnum[i]<1) return (NULL);
  *v = pfi->dnum[i];
  op = *ch;
  if (op=='+' || op=='-' || op=='*' || op=='/') {
    if (ch[1]<'0' || ch[1]>'9') return (NULL);
    if ((ch=getdbl(ch+1,&n))==NULL) return (NULL);
    if (op=='/' && n==0.0) return (NULL);
    if      (op=='+') *v += n;
    else if (op=='-') *v -= n;
    else if (op=='*') *v *= n;
    else              *v /= n;
    *v = floor(*v+0.5);
  }
  if (*ch!=',' && *ch!=')' && *ch!='\0' && *ch!='\n') return (NULL);
  return (ch);
}

/* dimprs parses a dimension 'expression', ie, where the user
   specifies an absolute or relative dimension value.
   The format is:

   dim op val

   where:  dim = x,y,z,t,e,lat,lon,lev,time,ens,offt
           op  = +, -, or =
           val = dimension value

   Examples are:
           t=1
           lev=500
           time=00:00z01jan1989

   The coordinates are evaluated with respect to the coordinate
   transformations of the file descriptor passed.  Grid
   coordinates are returned.  Relative offsets are evaluated
   from the values in the status block.

   In addition, r=radius is also supported.  The dimension value
   returned is the radius, and the dimension number returned
   is 10. This is only valid for stn type files.

   wflag is set to 
   0 if the dimension expression was grid coordinates; 
   1 if it was world coordinates; 
   2 if forecast time offsets are used
                                                                */

char *dimprs (char *ch, struct gastat *pst, struct gafile *pfi,
              gaint *dim, gadouble *d, gaint type, gaint *wflag) {
struct dt dtim;
gadouble (*conv) (gadouble *, gadouble);
gadouble *cvals,v;
/* gadouble g1,g2; */
gaint i,op,enum1;
char *pos;
char name[15];
const char *ename=NULL;
  
  /* parse the dimension name */
  i = 0;
  while (*ch>='a' && *ch<='z' && i<6) {
    name[i] = *ch;
    ch++; i++;
  }
  name[i] = '\0';
  if (i>4) {
    gaprnt (0,"Syntax Error:  Invalid dimension expression \n");
    gaprntf (0,"  Expecting x/y/z/t/offt/e/lon/lat/lev/time/ens, found %s\n",name);
    return (NULL);
  }

  /* parse the operator */
  if      (*ch == '=') op = 0;
  else if (*ch == '+') op = 1;
  else if (*ch == '-') op = 2;
  else {
    gaprnt (0,"Syntax Error:  Invalid dimension expression\n");
    if (*ch=='\0' || *ch=='\n') gaprnt (0,"  Expecting +/-/= operator, found the end; is a ) missing?\n");
    else {
      gaprntf (0,"  Expecting +/-/= operator, found %c\n",*ch);
    }
    return (NULL);
  }

  /* dimension is TIME */
  ch++;
  if (cmpwrd("time",name)) {
    if (op==0) {
      if ((pos=adtprs(ch,&(pst->tmin),&dtim)) == NULL) {
        gaprnt (0,"  Invalid absolute time in dimension expression\n");
        return (NULL);
      }
    } else {
      if ((pos=rdtprs(ch,&dtim)) == NULL) {
        gaprnt (0,"  Invalid relative time in dimension expression\n");
	return (NULL);
      }
    }
  } 
  /* dimension is ENS */
  else if (cmpwrd("ens",name)) {
    /* parse the ensemble name */
    for (pos=ch; *pos!=')' && *pos!=',' && *pos!='\0' && *pos!='\n'; pos++);
    ename = gakeep(ch,pos-ch);
  }
  /* all other dimensions */
  else {
    if ((op!=0 || (pos=lastgrid(ch,name,pfi,&v)) == NULL) && (pos=getdbl(ch,&v)) == NULL) {
      gaprnt (0,"Syntax Error:  Invalid dimension expression\n");
      gaprnt (0,"  Dimension value missing or invalid\n");
      return (NULL);
    }
  }
  ch = pos;

  /* We now have all the info we need about this dimension expression to evaluate it.  */
  if      (cmpwrd("x",name))    *dim = 0;
  else if (cmpwrd("y",name))    *dim = 1;
  else if (cmpwrd("z",name))    *dim = 2;
  else if (cmpwrd("t",name))    *dim = 3;
  else if (cmpwrd("offt",name)) *dim = 3;
  else if (cmpwrd("e",name))    *dim = 4;
  else if (cmpwrd("lon",name))     *dim = 5;
  else if (cmpwrd("lat",name))     *dim = 6;
  else if (cmpwrd("lev",name))     *dim = 7;
  else if (cmpwrd("time",name))    *dim = 8;
  else if (cmpwrd("ens",name))     *dim = 9;
  else if (type==0 && cmpwrd("r",name)) *dim = 10;
  else {
    gaprnt (0,"Syntax Error:  Invalid dimension expression\n");
    gaprntf (0,"  Expecting x/y/z/t/offt/e/lat/lon/lev/time/ens, found %s\n",name);
    return (NULL);
  }

  /* for station expressions */
  if (*dim==10) {
    *d = v;
    return (ch);
  }

  /* dimension expression is given in grid coordinates: x, y, z, t, offt, or e */
  *wflag = 0;          
  if (*dim < 5) {  
    if (cmpwrd("offt",name)) *wflag=2;     /* trip the time offset flag */
    if (op==0) {
      *d = v + pfi->dimoff[*dim];          /* straight override of fixed dimension value */
      return (ch);
    } else {
      /* make sure the dimension is not varying */
      if (*dim==pst->idim || *dim==pst->jdim) {
	gaprnt (0,"Syntax Error:  Invalid dimension expression\n");
	gaprnt (0,"  Cannot use an offset value with a varying dimension\n");
	gaprntf (0,"  Varying dimension = %i \n",*dim);
	return (NULL);
      }
      /* get current dimension value in grid coordinates from gastat structure */
      if (*dim == 3) {
        *d = t2gr(pfi->abvals[3],&(pst->tmin));  
      } 
      else {
        if (pfi->type==1 || pfi->type==4) { 
          conv = pfi->ab2gr[*dim];
          cvals = pfi->abvals[*dim];
          *d = conv(cvals,pst->dmin[*dim]);
        } else {
          *d = pst->dmin[*dim];
        }
      }
      /* combine offset with current dimension value */
      if (op==1) *d = *d + v;
      if (op==2) *d = *d - v;
      return (ch);
    }
  } 
  /* dimension expression is given in world coordinates: lon, lat, lev, time, or ens */
  else {                        
    *dim = *dim - 5;
    *wflag = 1;          
/*     if (cmpwrd("offtime",name)) { */
/*       /\* determine the size of the time offset in grid units *\/ */
/*       g1 = t2gr(pfi->abvals[3],&(pst->tmin)); */
/*       timadd (&(pst->tmin),&dtim); */
/*       g2 = t2gr(pfi->abvals[3],&dtim); */
/*       v = g2 - g1; */
/*       *wflag=2;      /\* trip the time offset flag *\/ */
/*     } */
    if (op>0) {
      /* check to make sure dimension isn't varying */
      if (*dim==pst->idim || *dim==pst->jdim) {
        gaprnt (0,"Syntax Error:  Invalid dimension expression\n");
        gaprnt (0,"  Cannot use an offset value with a varying dimension\n");
        gaprntf (0,"  Varying dimension = %i \n",*dim);
        return (NULL);
      }
      /* check to make sure dimension isn't E */
      if (*dim==4) {
	gaprnt (0,"Syntax Error:  Invalid dimension expression\n");
	gaprnt (0,"  Cannot use an offset value with an ensemble name\n");
	return (NULL);
      } 
      /* combine offset with current dimension value from gastat structure */
      if (*dim==3) {
        if (op==1) timadd (&(pst->tmin),&dtim);
        if (op==2) timsub (&(pst->tmin),&dtim);
      } 
      else {
        if (op==1) v = pst->dmin[*dim] + v;
        if (op==2) v = pst->dmin[*dim] - v;
      }
    }

    if (*dim == 4) {
      enum1 = gaensnamed(pfi,ename);
      if (enum1<0) {
	gaprnt (0,"Syntax Error:  Invalid dimension expression\n");
	gaprntf (0,"  Ensemble name \"%s\" not found\n",ename);
	return (NULL);
      }
      /* straight override of ensemble grid coordinate */
      *d = enum1 + 1 + pfi->dimoff[*dim];
      return (ch);
    } 
    /* get the grid coordinate for the new (combined) dimension value */
    else if (*dim == 3) {
      *d = t2gr(pfi->abvals[3],&dtim);
    } else {
      if (pfi->type==1 || pfi->type==4) {  /* grids  */
        conv = pfi->ab2gr[*dim];
        cvals = pfi->abvals[*dim];
        *d = conv(cvals,v);
      } else {
        *d = v;                            /* station data */
      }
    }
    return (ch);
  }
}

/*mf version
  convert all upper case alphabetic characters to lower case.
  The GrADS system is case insensitive, and assumes lower case
  internally in most cases. Does not turn to lower case if in "'s
*/
void lowcas (char *ch) {
gaint i;
gaint qflag=0;

  while (*ch!='\0' && *ch!='\n') {
    i = *ch;
    if(*ch == '\"' && qflag == 0 ) {
      qflag=1;
      } else if(*ch == '\"' && qflag == 1 ) {
	qflag=0;
      }
    if (i>64 && i<91 && qflag==0) {
      i+=32;
      *ch = i;
    } else if(i == 95) {
      *ch=i;
    }
    ch++;
  }
}

/* convert to upper case */
void uppcas (char *ch) {
gaint i;

  while (*ch!='\0' && *ch!='\n') {
    i = *ch;
    if (i>96 && i<123) {
      i -= 32;
      *ch = i;
    }
    ch++;
  }
}

/* Copies a string of a specified length, or when \0 or \n is hit.
   Trailing blanks are removed, and the output string is terminated
   with '\0'.                                                         */

void getstr (char *ch1, char *ch2, gaint len) {
char *ch;

  ch = ch1;
  while (len>0 && *ch2!='\n' && *ch2!='\0') {
    *ch1 = *ch2;
    len--;
    ch1++;  ch2++;
  }
  ch1--;
  while (ch1>=ch && *ch1==' ') ch1--;
  ch1++;
  *ch1 = '\0';
}

/* Copies a word of a specified length, or when \0 or \n or \r or ' ' is
   encountered.  The word is terminated with '\0'. ch2 is src, ch1 is dest */

void getwrd (char *ch1, const char *ch2, gaint len) {

  while (len>0 && *ch2!='\n' && *ch2!='\0' && *ch2!='\r' && *ch2!=' ' ) {
    *ch1 = *ch2;
    len--;
    ch1++;  ch2++;
  }
  *ch1 = '\0';
}

/* A message, written as printf does, of any length.  gaprnt is where it goes. */

void gaprntf (gaint level, const char *format, ...) {
char most[1256], *text=most;
va_list args;
gaint len;

  va_start (args,format);
  len = vsnprintf(most,sizeof(most),format,args);
  va_end (args);
  if (len >= (gaint)sizeof(most)) {
    text = (char *)malloc((size_t)len+1);
    if (text==NULL) text = most;
    else {
      va_start (args,format);
      vsnprintf (text,(size_t)len+1,format,args);
      va_end (args);
    }
  }
  gaprnt (level,text);
  if (text!=most) free (text);
}

/* Names of variables, of what is defined, and of ensemble members have any
   length.  They are kept once for all by gakeep, so that nobody has to give one
   back, and what holds a name can be copied and thrown away as it is.  */

/* Can this letter be in the name of a variable?  Those of other scripts have
   bytes from 0x80 on (UTF-8). */

gaint ganamechar (char ch) {
  return (ganameletter(ch) || (ch>='0' && ch<='9') || ch=='_');
}

/* Can it be the first letter of what is defined? */

gaint ganameletter (char ch) {
  return ((ch>='a' && ch<='z') || (unsigned char)ch>=0x80);
}

/* Between vars and endvars, does a line begin with the name of a variable?
   Those that begin with another sign than a letter or a digit are comments. */

gaint gavarline (const char *rec) {
  return (isalnum((unsigned char)*rec) || (unsigned char)*rec>=0x80);
}

/* What follows the name that begins here */

char *ganamend (const char *ch) {
  while (ganamechar(*ch)) ch++;
  return ((char *)ch);
}

/* One copy of a text, that stays for good.  The same text gives the same copy. */

const char *gakeep (const char *text, size_t len) {
static struct gakept {
  struct gakept *next;
  size_t len;
  char text[1];
} *kept[1024];
struct gakept **slot, *one;
unsigned long hash=5381;
size_t i;

  for (i=0; i<len; i++) hash = hash*33 + (unsigned char)text[i];
  slot = &kept[hash%1024];
  for (one=*slot; one; one=one->next) {
    if (one->len==len && !memcmp(one->text,text,len)) return (one->text);
  }
  one = (struct gakept *)malloc(sizeof(struct gakept)+len);
  if (one==NULL) {
    gaprnt (0,"Memory Allocation Error:  name \n");
    return ("");
  }
  one->len = len;
  memcpy (one->text,text,len);
  one->text[len] = '\0';
  one->next = *slot;
  *slot = one;
  return (one->text);
}

/* The same for the word that begins here */

const char *gakeepword (const char *ch) {
size_t len=0;
  while (ch[len]!=' ' && ch[len]!='\t' && ch[len]!='\0' && ch[len]!='\n' && ch[len]!='\r') len++;
  return (gakeep(ch,len));
}

/* Give a variable its name: in small letters, and with an underscore for what
   can't be in a name, so that it can be asked for.  Up to version 1.0.17 only
   the first 15 letters were kept; what was written for that still finds it. */

void gavarname (struct gavar *pvar, const char *name, size_t len) {
char *low;
size_t i;

  pvar->abbrv = "";
  pvar->was = NULL;
  low = (char *)galloc(len+1,"varname");
  if (low==NULL) {
    gaprnt (0,"Memory Allocation Error:  name of a variable \n");
    return;
  }
  memcpy (low,name,len);
  low[len] = '\0';
  lowcas (low);
  pvar->was = gakeep(low,len<15 ? len : 15);
  for (i=0; i<len; i++) if (!ganamechar(low[i])) low[i] = '_';
  pvar->abbrv = gakeep(low,len);
  if (pvar->was==pvar->abbrv) pvar->was = NULL;
  gree (low,"varname");
}

/* The variable of a file that has this name, or had it before.  NULL if there
   is none. */

struct gavar *gavarnamed (struct gafile *pfi, const char *name) {
struct gavar *pvar;
gaint i;

  for (i=0,pvar=pfi->pvar1; i<pfi->vnum; i++,pvar++) {
    if (!strcmp(name,pvar->abbrv)) return (pvar);
  }
  for (i=0,pvar=pfi->pvar1; i<pfi->vnum; i++,pvar++) {
    if (pvar->was && cmpwrd(name,pvar->was)) return (pvar);
  }
  return (NULL);
}

/* The name of a variable in its netcdf or hdf file */

const char *ganameinfile (struct gavar *pvar) {
  return (pvar->longnm[0]!='\0' ? pvar->longnm : pvar->abbrv);
}

/* What is defined under the name that begins here, or NULL */

struct gadefn *gadefnamed (struct gadefn *pdf, const char *name) {
  while (pdf!=NULL && !cmpwrd(name,pdf->abbrv)) pdf = pdf->pforw;
  return (pdf);
}

/* Does the name of a variable begin here, in an expression?  It does with a
   letter.  With a digit or an underscore it does if the file has a variable of
   that name, such as 2m_temperature. */

gaint ganamestart (const char *ch, struct gastat *pst) {
struct gafile *pfi;
const char *end, *num;
gaint i, fnum;

  if (ganameletter(*ch)) return (1);
  if (!ganamechar(*ch)) return (0);
  end = ganamend(ch);
  for (num=ch; *num>='0' && *num<='9'; num++);
  if (num==end) return (0);                      /* nothing but digits */
  pfi = pst->pfid;
  if (*end=='.' && *(end+1)>='0' && *(end+1)<='9') {
    fnum = 0;
    for (num=end+1; *num>='0' && *num<='9'; num++) if (fnum<100000) fnum = fnum*10+(*num-'0');
    pfi = pst->pfi1;
    for (i=1; i<fnum && pfi!=NULL; i++) pfi = pfi->pforw;
  }
  for (i=0; pfi!=NULL && i<pfi->vnum; i++) {
    if (strlen((pfi->pvar1+i)->abbrv)==(size_t)(end-ch) &&
        !memcmp((pfi->pvar1+i)->abbrv,ch,end-ch)) return (1);
  }
  return (0);
}

/* Take the name that begins at *pos, which is then behind it */

const char *ganamehere (char **pos) {
char *end;
const char *name;

  end = ganamend(*pos);
  name = gakeep(*pos,end-*pos);
  *pos = end;
  return (name);
}

/* Read a line, however long it is, into *buf, which grows as needed. Returns
   its length without the line end, or -1 at the end of the file (or without
   memory for it). In a file that is no text, a zero byte ends the line too. */

gaint gagetline (FILE *f, char **buf, size_t *size) {
char *more;
size_t n=0;

  while (1) {
    if (n+256>*size && *size<((size_t)1<<28)) {
      more = (char *)realloc(*buf,*size>0 ? 2*(*size) : 1024);
      if (more==NULL) {
        gaprnt (0,"Memory allocation error reading a line of a file\n");
        return (-1);
      }
      *buf = more;
      *size = *size>0 ? 2*(*size) : 1024;
    }
    if (n+1>=*size || fgets(*buf+n,(gaint)(*size-n),f)==NULL) {
      if (n==0) return (-1);
      break;
    }
    n += strlen(*buf+n);
    if (n+1<*size || *(*buf+n-1)=='\n') break;     /* there was room for more: all of it */
  }
  if (n>0 && *(*buf+n-1)=='\n') n--;
  *(*buf+n) = '\0';
  return ((gaint)n);
}

/* Determines word length up to next delimiter */

gaint wrdlen (char *ch2) {
gaint len;
  len = 0;
  while (*ch2!='\n' && *ch2!='\0' && *ch2!=' ' && *ch2!='\t') {
    len++;
    ch2++;
  }
  return(len);
}

/* Get minimum and maximum grid value.  Set rmin and rmax in the
   grid descriptor.                                                  */

void gamnmx (struct gagrid *pgr) {
gadouble *r;
gaint i,size,cnt;
char *rmask;

  size = pgr->isiz * pgr->jsiz;
  if (size==1) return;
  /* from the first defined value: a field beyond the old starting values,
     +-9.99e35, read as all undefined */
  pgr->rmin = 0.0;
  pgr->rmax = 0.0;
  r     = pgr->grid;
  rmask = pgr->umask; 
  cnt=0;
  for (i=0;i<size;i++) {
    if (*rmask == 1) {
      if (cnt==0 || pgr->rmin>*r) pgr->rmin = *r;
      if (cnt==0 || pgr->rmax<*r) pgr->rmax = *r;
      cnt++;
    }
    r++; rmask++;
  }
  if (cnt==0) {
    pgr->rmin = pgr->undef;
    pgr->rmax = pgr->undef;
    pgr->umin = pgr->umax = 0;
  }
  else {
    pgr->umin = pgr->umax = 1;
  }
}

/*  Determine min and max values of station data */

void gasmnmx (struct gastn *stn) {
struct garpt *rpt;

  stn->smin = stn->undef;
  stn->smax = stn->undef;
  rpt = stn->rpt;
  while (rpt!=NULL) {
    if (rpt->umask == 1) {
      if (stn->smin == stn->undef) {
	stn->smin = rpt->val;
      }
      else {
	if (stn->smin > rpt->val) {
	  stn->smin = rpt->val;
	}
      }
      if (stn->smax == stn->undef) {
	stn->smax = rpt->val;
      }
      else {
	if (stn->smax < rpt->val) {
	  stn->smax = rpt->val;
	}
      }
    }
    rpt = rpt->rpt;
  }
}

/* Remove blanks from a string */
gaint garemb (char *ch) {
char *cc;
gaint cnt;
gaint qflag=0;

  cc = ch;
  cnt = 0;

  while (*ch!='\n' && *ch!='\0') {
    /* do not remove blanks if string in quotes */
    if (*ch == '\"' && qflag == 0) {
      qflag=1;
    } else if (*ch == '\"' && qflag == 1) {
      qflag=0;
    }

    if (((*ch!=' ') || qflag ) && (*ch!='\"')) {
      *cc = *ch;
      cc++; cnt++;
    }
    ch++;
  }
  *cc = '\0';
  return (cnt);
}

static gadouble glts15[40] = {
       -86.60,-82.19,-77.76,-73.32,-68.88,-64.43,-59.99,
       -55.55,-51.11,-46.66,-42.22,-37.77,-33.33,-28.89,
       -24.44,-20.00,-15.55,-11.11, -6.67, -2.22,  2.22,
         6.67, 11.11, 15.55, 20.00, 24.44, 28.89, 33.33,
        37.77, 42.22, 46.66, 51.11, 55.55, 59.99, 64.43,
        68.88, 73.32, 77.76, 82.19, 86.60};
static gadouble glts20[52] = {
       -87.38,-83.98,-80.56,-77.13,-73.71,-70.28,-66.85,
       -63.42,-59.99,-56.57,-53.14,-49.71,-46.28,-42.85,
       -39.43,-36.00,-32.57,-29.14,-25.71,-22.28,-18.86,
       -15.43,-12.00, -8.57, -5.14, -1.71,  1.71,  5.14,
         8.57, 12.00, 15.43, 18.86, 22.28, 25.71, 29.14,
        32.57, 36.00, 39.43, 42.85, 46.28, 49.71, 53.14,
        56.57, 59.99, 63.42, 66.85, 70.28, 73.71, 77.13,
        80.56, 83.98, 87.38};
static gadouble glts30[80] = {
       -88.29, -86.07, -83.84, -81.61, -79.37, -77.14, -74.90,
       -72.67, -70.43, -68.20, -65.96, -63.72, -61.49, -59.25,
       -57.02, -54.78, -52.55, -50.31, -48.07, -45.84, -43.60,
       -41.37, -39.13, -36.89, -34.66, -32.42, -30.19, -27.95,
       -25.71, -23.48, -21.24, -19.01, -16.77, -14.53, -12.30,
       -10.06,  -7.83,  -5.59,  -3.35,  -1.12,   1.12,   3.35,
         5.59,   7.83,  10.06,  12.30,  14.53,  16.77,  19.01,
        21.24,  23.48,  25.71,  27.95,  30.19,  32.42,  34.66,
        36.89,  39.13,  41.37,  43.60,  45.84,  48.07,  50.31,
        52.55,  54.78,  57.02,  59.25,  61.49,  63.72,  65.96,
        68.20,  70.43,  72.67,  74.90,  77.14,  79.37,  81.61,
        83.84,  86.07,  88.29};

static gadouble glats[102] = {
 -88.66,-86.91,-85.16,-83.41,-81.65,-79.90,-78.14,-76.39,-74.63,
 -72.88,-71.12,-69.36,-67.61,-65.85,-64.10,-62.34,-60.58,-58.83,
 -57.07,-55.32,-53.56,-51.80,-50.05,-48.29,-46.54,-44.78,-43.02,
 -41.27,-39.51,-37.76,-36.00,-34.24,-32.49,-30.73,-28.98,-27.22,
 -25.46,-23.71,-21.95,-20.19,-18.44,-16.68,-14.93,-13.17,-11.41,
  -9.66, -7.90, -6.15, -4.39, -2.63, -0.88,  0.88,  2.63,  4.39,
   6.15,  7.90,  9.66, 11.41, 13.17, 14.93, 16.68, 18.44, 20.19,
  21.95, 23.71, 25.46, 27.22, 28.98, 30.73, 32.49, 34.24, 36.00,
  37.76, 39.51, 41.27, 43.02, 44.78, 46.54, 48.29, 50.05, 51.80,
  53.56, 55.32, 57.07, 58.83, 60.58, 62.34, 64.10, 65.85, 67.61,
  69.36, 71.12, 72.88, 74.63, 76.39, 78.14, 79.90, 81.65, 83.41,
  85.16, 86.91, 88.66 };

static gadouble m32lts[32] = {-20.453, -18.01, -15.763, -13.738,
  -11.95, -10.405, -9.097, -8.010, -7.120, -6.392, -5.253, -4.25,
  -3.25, -2.25, -1.25, -0.25, 0.25, 1.25, 2.25, 3.25, 4.25, 5.253,
  6.392, 7.12, 8.01, 9.097, 10.405, 11.95, 13.738, 15.763, 18.01,
  20.453};

/* From Mike Timlin */
static gadouble gltst62[94] = {
        -88.542, -86.6531, -84.7532, -82.8508, -80.9473, -79.0435, 
        -77.1394, -75.2351, -73.3307, -71.4262, -69.5217, -67.6171, 
        -65.7125, -63.8079, -61.9033, -59.9986, -58.0939, -56.1893, 
        -54.2846, -52.3799, -50.4752, -48.5705, -46.6658, -44.7611, 
        -42.8564, -40.9517, -39.047, -37.1422, -35.2375, -33.3328, 
        -31.4281, -29.5234, -27.6186, -25.7139, -23.8092, -21.9044, 
        -19.9997, -18.095, -16.1902, -14.2855, -12.3808, -10.47604, 
        -8.57131, -6.66657, -4.76184, -2.8571, -0.952368, 0.952368, 
        2.8571, 4.76184, 6.66657, 8.57131, 10.47604, 12.3808, 14.2855, 
        16.1902, 18.095, 19.9997, 21.9044, 23.8092, 25.7139, 27.6186, 
        29.5234, 31.4281, 33.3328, 35.2375, 37.1422, 39.047, 40.9517, 
        42.8564, 44.7611, 46.6658, 48.5705, 50.4752, 52.3799, 54.2846, 
        56.1893, 58.0939, 59.9986, 61.9033, 63.8079, 65.7125, 67.6171, 
        69.5217, 71.4262, 73.3307, 75.2351, 77.1394, 79.0435, 80.9473, 
        82.8508, 84.7532, 86.6531, 88.542 };

/* Given the starting point and the length, return the MOM32 lats */

gadouble *gamo32 (gaint istrt, gaint num) {
gaint size;
gadouble *vals;
size_t sz;

  istrt--;
  if (istrt<0 || istrt+num > 32) {
    gaprnt (0,"Open Error: Invalid MOM32 scaling.\n");
    gaprnt (0,"  Maximum 32 latitudes exceeded \n");
    return (NULL);
  }
  sz = (num+5) * sizeof(gadouble);        /* cpscal copies num+5 */
  vals = (gadouble *)galloc(sz,"gamo32");
  if (vals==NULL) {
    gaprnt (0,"Memory Allocation Error: MOM32 Grid Scaling\n");
    return (NULL);
  }
  *vals = (gadouble)num;
  for (size=0; size<num; size++) *(vals+size+1) = m32lts[size+istrt];
  *(vals+num+1) = -999.9;
  return (vals);
}


/* Given the starting point and the length, return the gaussian lats */

gadouble *gagaus (gaint istrt, gaint num) {
gaint size;
gadouble *vals;
size_t sz;

  istrt--;
  if (istrt<0 || istrt+num > 102) {
    gaprnt (0,"Open Error: Invalid GAUSR40 scaling.\n");
    gaprnt (0,"  Maximum 102 latitudes exceeded \n");
    return (NULL);
  }
  sz = (num+5) * sizeof(gadouble);        /* cpscal copies num+5 */
  vals = (gadouble *)galloc(sz,"gagaus");
  if (vals==NULL) {
    gaprnt (0,"Memory Allocation Error: Gaussian Grid Scaling\n");
    return (NULL);
  }
  *vals = (gadouble)num;
  for (size=0; size<num; size++) *(vals+size+1) = glats[size+istrt];
  *(vals+num+1) = -999.9;
  return (vals);
}

/* Given the starting point and the length, return the gaussian lats
  for R30 grids */

gadouble *gags30 (gaint istrt, gaint num) {
gaint size;
gadouble *vals;
size_t sz;

  istrt--;
  if (istrt<0 || istrt+num > 80) {
    gaprnt (0,"Open Error: Invalid GAUSR30 scaling.\n");
    gaprnt (0,"  Maximum 80 latitudes exceeded \n");
    return (NULL);
  }
  sz = (num+5) * sizeof(gadouble);        /* cpscal copies num+5 */
  vals = (gadouble *)galloc(sz,"gags30");
  if (vals==NULL) {
    gaprnt (0,"Memory Allocation Error: Gaussian Grid Scaling\n");
    return (NULL);
  }
  *vals = (gadouble)num;
  for (size=0; size<num; size++) *(vals+size+1) = glts30[size+istrt];
  *(vals+num+1) = -999.9;
  return (vals);
}

/* Given the starting point and the length, return the gaussian lats
  for R20 grids */

gadouble *gags20 (gaint istrt, gaint num) {
gaint size;
gadouble *vals;
size_t sz;

  istrt--;
  if (istrt<0 || istrt+num > 52) {
    gaprnt (0,"Open Error: Invalid GAUSR20 scaling.\n");
    gaprnt (0,"  Maximum 52 latitudes exceeded \n");
    return (NULL);
  }
  sz = (num+5) * sizeof(gadouble);        /* cpscal copies num+5 */
  vals = (gadouble *)galloc(sz,"gags20");
  if (vals==NULL) {
    gaprnt (0,"Memory Allocation Error: Gaussian Grid Scaling\n");
    return (NULL);
  }
  *vals = (gadouble)num;
  for (size=0; size<num; size++) *(vals+size+1) = glts20[size+istrt];
  *(vals+num+1) = -999.9;
  return (vals);
}

/* Given the starting point and the length, return the gaussian lats
  for R15 grids */

gadouble *gags15 (gaint istrt, gaint num) {
gaint size;
gadouble *vals;
size_t sz;

  istrt--;
  if (istrt<0 || istrt+num > 40) {
    gaprnt (0,"Open Error: Invalid GAUSR15 scaling.\n");
    gaprnt (0,"  Maximum 40 latitudes exceeded \n");
    return (NULL);
  }
  sz = (num+5) * sizeof(gadouble);        /* cpscal copies num+5 */
  vals = (gadouble *)galloc(sz,"gags15");
  if (vals==NULL) {
    gaprnt (0,"Memory Allocation Error: Gaussian Grid Scaling\n");
    return (NULL);
  }
  *vals = (gadouble)num;
  for (size=0; size<num; size++) *(vals+size+1) = glts15[size+istrt];
  *(vals+num+1) = -999.9;
  return (vals);
}

/* Given the starting point and the length, return the gaussian lats
  for T62 grids */ 
/* From Mike Timlin */

gadouble *gagst62 (gaint istrt, gaint num) {
gaint size;
gadouble *vals;
size_t sz;

  istrt--;
  if (istrt<0 || istrt+num > 94) {
    gaprnt (0,"Open Error: Invalid GAUST62 scaling.\n");
    gaprnt (0,"  Maximum 94 latitudes exceeded \n");
    return (NULL);
  }
  sz = (num+5) * sizeof(gadouble);        /* cpscal copies num+5 */
  vals = (gadouble *)galloc(sz,"gagst62");
  if (vals==NULL) {
    gaprnt (0,"Memory Allocation Error: Gaussian Grid Scaling\n");
    return (NULL);
  }
  *vals = (gadouble)num;
  for (size=0; size<num; size++) *(vals+size+1) = gltst62[size+istrt];
  *(vals+num+1) = -999.9;
  return (vals);
}

char *monc[12] = {"JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG",
                  "SEP","OCT","NOV","DEC"};

gaint gat2ch (const struct dt *dtim, gaint tinc, char *ch, gaint chlen) {
gaint mn1,mn2,hr1,hr2,dy1,dy2,len,mnth;

  mnth = dtim->mo - 1L;
  mn1 = dtim->mn/10L;
  mn2 = dtim->mn - (mn1*10);
  hr1 = dtim->hr/10L;
  hr2 = dtim->hr - (hr1*10);
  dy1 = dtim->dy/10L;
  dy2 = dtim->dy - (dy1*10);
  if (tinc==1) {
    snprintf(ch,chlen-1,"%04i",dtim->yr);
  }
  else if (tinc==2) {
    if (dtim->yr==9999L) {
      snprintf(ch,chlen-1,"%s",monc[mnth]);
    } else {
      snprintf(ch,chlen-1,"%s%04i",monc[mnth],dtim->yr);
    }
  }
  else if (tinc==3) {
    snprintf(ch,chlen-1,"%i%i%s%04i",dy1,dy2,monc[mnth],dtim->yr);
  }
  else if (tinc==4) {
    snprintf(ch,chlen-1,"%i%iZ%i%i%s%04i",hr1,hr2,dy1,dy2,monc[mnth],dtim->yr);
  }
  else if (tinc==6 || (tinc==5 && dtim->ns)) {
    char sec[32];
    int n=snprintf(sec,sizeof(sec),"%02lld.%09lld",dtim->ns/1000000000LL,dtim->ns%1000000000LL);
    while (n>0 && sec[n-1]=='0') sec[--n]=0;
    if (n>0 && sec[n-1]=='.') sec[--n]=0;
    snprintf(ch,chlen,"%02d:%02d:%sZ%02d%s%04d",dtim->hr,dtim->mn,sec,dtim->dy,monc[mnth],dtim->yr);
  }
  else if (tinc==5) {
    snprintf(ch,chlen-1,"%i%i:%i%iZ%i%i%s%04i",hr1,hr2,mn1,mn2,dy1,dy2,monc[mnth],dtim->yr);
  }
  else snprintf(ch,chlen-1,"???");
  len=0;
  while (ch[len]) len++;
  return (len);
}

/* Compare two strings given the length.  */
/* Return 0 if the string match, otherwise 1.  */

gaint cmpch (char *str1, char *str2, gaint len) {

  while (len>0) {
    len--;
    if (*(str1+len) != *(str2+len)) return (1);
  }
  return (0);
}

/* Free anything hung off a gastat block */

void gafree (struct gastat *pst) {

  if (pst->type == 1) {
    gagfre (pst->result.pgr);
    pst->result.pgr=NULL;
  } else {
    gasfre (pst->result.stn);
    pst->result.stn=NULL;
  }
}

/* Grids are made by gagnew and gaglike, get the memory for their values from
   gagroom, and are given back by gagfre.  gagalong and gagturn know all that
   belongs to one of the two dimensions of a grid.                            */

/* A grid with a single value.  It belongs to no file and nothing varies.
   Returns NULL, after a message, if there is no memory. */

struct gagrid *gagnew (void) {
struct gagrid *pgr;

  pgr = (struct gagrid *)galloc(sizeof(struct gagrid),"grid");
  if (pgr==NULL) {
    gaprnt (0,"Memory Allocation Error:  grid \n");
    return (NULL);
  }
  memset (pgr,0,sizeof(struct gagrid));
  pgr->undef = -9.99e8;
  pgr->idim = -1;
  pgr->jdim = -1;
  pgr->isiz = 1;
  pgr->jsiz = 1;
  pgr->ilinr = 1;
  pgr->jlinr = 1;
  pgr->grid = &(pgr->rmin);
  pgr->umask = &(pgr->umin);
  return (pgr);
}

/* A grid with the shape and the scaling of another one, but without its
   values.  The memory of the scaling still belongs to the other one. */

struct gagrid *gaglike (struct gagrid *from) {
struct gagrid *pgr;

  pgr = gagnew();
  if (pgr==NULL) return (NULL);
  *pgr = *from;
  pgr->alocf = 0;
  pgr->grid = NULL;
  pgr->umask = NULL;
  return (pgr);
}

/* Memory for isiz times jsiz values and their mask.  A grid in which nothing
   varies has its value in itself; gagfre goes by idim as well, so that has to
   be set before.  Returns 1, after a message, if there is no memory. */

gaint gagroom (struct gagrid *pgr) {
size_t size;

  if (pgr->idim<0) {
    pgr->grid = &(pgr->rmin);
    pgr->umask = &(pgr->umin);
    return (0);
  }
  size = (size_t)pgr->isiz * pgr->jsiz;
  pgr->grid = (gadouble *)galloc(size*sizeof(gadouble),"gridvals");
  pgr->umask = (char *)galloc(size,"gridmask");
  if (pgr->grid==NULL || pgr->umask==NULL) {
    gaprntf (0,"Memory Allocation Error:  grid of %i by %i \n",pgr->isiz,pgr->jsiz);
    return (1);
  }
  return (0);
}

/* The rows of a grid (or its columns) are along a dimension of a file. */

void gagalong (struct gagrid *pgr, gaint rows, struct gafile *pfi, gaint dim) {

  if (rows) gagturn (pgr);
  pgr->idim = dim;
  pgr->igrab = (dim==3) ? NULL : pfi->gr2ab[dim];     /* time has its own routines */
  pgr->iabgr = (dim==3) ? NULL : pfi->ab2gr[dim];
  pgr->ivals = pfi->grvals[dim];
  pgr->iavals = pfi->abvals[dim];
  pgr->ilinr = pfi->linear[dim];
  if (rows) gagturn (pgr);
}

/* Rows become columns, and columns rows.  The values stay as they are. */

void gagturn (struct gagrid *pgr) {
struct gagrid was=*pgr;

  pgr->idim   = was.jdim;    pgr->jdim   = was.idim;
  pgr->isiz   = was.jsiz;    pgr->jsiz   = was.isiz;
  pgr->iwrld  = was.jwrld;   pgr->jwrld  = was.iwrld;
  pgr->igrab  = was.jgrab;   pgr->jgrab  = was.igrab;
  pgr->iabgr  = was.jabgr;   pgr->jabgr  = was.iabgr;
  pgr->ivals  = was.jvals;   pgr->jvals  = was.ivals;
  pgr->iavals = was.javals;  pgr->javals = was.iavals;
  pgr->ilinr  = was.jlinr;   pgr->jlinr  = was.ilinr;
  pgr->alocf  = ((was.alocf&1)<<1) | ((was.alocf&2)>>1);
}

void gagfre (struct gagrid *pgr) {

  if (pgr==NULL) return;
  if ((pgr->alocf&1) && pgr->ivals!=NULL) gree(pgr->ivals,"f88");
  if ((pgr->alocf&2) && pgr->jvals!=NULL) gree(pgr->jvals,"f89");
  if (pgr->idim>-1) {
    if (pgr->grid != &(pgr->rmin)) gree(pgr->grid,"f90");
    if (pgr->umask != &(pgr->umin)) gree(pgr->umask,"f91");
  }
  gree(pgr,"f92");
}

void gasfre (struct gastn *stn) {
gaint i;
  if (stn==NULL) return;
  if (stn->tvals) {
    gree(stn->tvals,"f237");
  }
  if (stn->rpt) {
    for (i=0; i<BLKNUM; i++) {
      if (stn->blks[i] != NULL) gree(stn->blks[i],"f238");
    }
  }
  gree(stn,"f239");
}


/* A path that starts with ~ (~/data/x.ctl, ~, ~user/x.ctl) as the shell
   would read it: ~ is $HOME (or the password entry's home when HOME is not
   set), ~user that user's home. The path ends at white space. Gives 1 and
   the path in out when it was expanded, 0 (out untouched) otherwise. */

gaint gahome (const char *in, char *out, size_t n) {
const char *rest, *home=NULL;
char user[64];
struct passwd *pw;
size_t i;

  if (in==NULL || *in!='~' || n==0) return (0);
  rest = in+1;
  i = 0;
  while (*rest && *rest!='/' && !isspace((unsigned char)*rest) && i<sizeof(user)-1)
    user[i++] = *rest++;
  user[i] = '\0';
  if (*rest && *rest!='/' && !isspace((unsigned char)*rest)) return (0);
  if (i==0) {
    home = getenv("HOME");
    if (home==NULL || *home=='\0') {
      pw = getpwuid(getuid());
      if (pw) home = pw->pw_dir;
    }
  } else {
    pw = getpwnam(user);
    if (pw) home = pw->pw_dir;
  }
  if (home==NULL || *home=='\0') return (0);
  i = 0;
  while (*home && i<n-1) out[i++] = *home++;
  while (*rest && !isspace((unsigned char)*rest) && *rest!=13 && i<n-1) out[i++] = *rest++;
  out[i] = '\0';
  return (1);
}

/* Append a name to out, which has i characters by now and room for size of
   them with the null, up to a blank, a line end, or a CR (descriptor files
   made under MS Windows have one).  Returns how many it has then. */

static gaint fnmadd (char *out, gaint i, gaint size, const char *in) {
  while (*in!='\0' && *in!=' ' && *in!='\n' && *in!=13) {
    if (i<size-1) out[i++] = *in;
    in++;
  }
  out[i] = '\0';
  return (i);
}

/* Expand a file name of a data descriptor file or of a table.  ^ at its start
   is the directory of in2, the file that has the name, ~ the home directory,
   and $ comes before an environment variable.  out has room for size
   characters; a longer name is cut off, and its file will not be found. */

void fnmexp (char *out, gaint size, char *in1, char *in2) {
char *pos, *ch, *var, envv[20], *envr;
gaint i;

  if (*in1=='~') {                 /* home directory: written as is when it is not one */
    if (!gahome(in1,out,size)) fnmadd (out,0,size,in1);
    return;
  }
  if (*in1=='$') {
    var = in1+1;
    i = 0;
    while (*var!='/' && *var!='\0' && i<16) {
      envv[i] = *var;
      i++; var++;
    }
    envv[i] = '\0';
    envr = gxgsym(envv);
    if (envr==NULL) {              /* as written, for the message that it is not there */
      fnmadd (out,0,size,in1);
      return;
    }
    for (i=0; envr[i]!='\0' && i<size-1; i++) out[i] = envr[i];
    fnmadd (out,i,size,var);
    return;
  }
  ch = in2;
  pos=NULL;
  while (*ch!='\0' && *ch!=' ' && *ch!='\n') {
    if (*ch=='/') pos=ch;
    ch++;
  }
  i = 0;
  if (pos) while (in2<=pos && i<size-1) out[i++] = *in2++;
  fnmadd (out,i,size,in1+1);
}

/* Given a file name template and a dt structure, fill in to get the file name */

char *gafndt (char *fn, struct dt *dtim, struct dt *dtimi, gadouble *vals, 
	      struct gachsub *pch1st, struct gaens *ens1st, gaint t, gaint e, gaint *flag) {
struct gachsub *pchsub;
struct gaens *ens;
struct dt stim;
gaint len,olen,iv,tdif,i,tused,eused,mo,doy,dys,hrs,mns;
char *fnout, *in, *out, *work, *in2, *out2, *newfn;
size_t sz;

  tused = eused = 0;
  olen = 0;
  while (*(fn+olen)) olen++;              /* get length of original DSET entry */
  olen+=5;
  sz = olen;
  newfn = (char *)galloc(sz+1,"newfn");  /* allocate memory for new DSET with chsubs */
  if (newfn==NULL) return (NULL);

  in = fn;         /* original dset entry */
  out = newfn;     /* output string */

  /* Do the string substitution first */
  while (*in) {
    pchsub = pch1st;
    if (*in=='%' && *(in+1)=='c' && *(in+2)=='h') {
      /* we have a string to substitute */
      tused=1;
      while (pchsub) {
        if (t>=pchsub->t1 && (pchsub->t2 == -99 || t<=pchsub->t2) ) {
          len = wrdlen(pchsub->ch);           /* get length of substitution string */
          olen += len;
	  sz = olen;
          work = (char *)galloc(sz+1,"work");  /* allocate memory for new chsubbed string */
          if (work==NULL) { gree(newfn,"f240"); return (NULL); }

	  out2 = work;                        
          in2 = newfn;                       
          while (in2!=out) {
            *out2 = *in2;  /* copy chars from new DSET that occur before this %ch into new work string */
            in2++; out2++;
          }
          gree(newfn,"f241");      
          newfn = work;               /* replace newfn */
          out = out2;                 /* replace output string */
          getwrd(out,pchsub->ch,len); /* copy substitution string to output string */
          out += len;
          break;
        }
        pchsub = pchsub->forw;        
      }
      in+=3;
    }
    else {
      /* just copy this character from original DSET entry to output string */
      *out = *in;    
      in++; out++;
    }
  }
  *out = '\0';

  /* Now begin again with new chsubbed dset entry and do all the time template substitutions */
  in = newfn;
  olen = 0;
  /* A six-digit template is a minimum width. Runs with small time steps
     can exceed a million snapshots. Reserve space for a full index. */
  for (in2=newfn; *in2; in2++) {
    olen++;
    if (in2[0]=='%' && in2[1]=='t') olen+=8;
  }
  olen+=5;
  sz = olen;
  fnout = (char *)galloc(sz+1,"fnout");
  if (fnout==NULL) { gree(newfn,"f240a"); return (NULL); }
  out = fnout;  /* output string */

  while (*in) {
    pchsub = pch1st;
    ens = ens1st;
    /* handle template strings for initial time */
    if (*in=='%' && *(in+1)=='i') {
      tused=1;
      if (*(in+2)=='x' && *(in+3)=='1') { 
        snprintf(out,sz,"%i",dtimi->yr/10);
        while (*out) out++;
        in+=4;
      } else if (*(in+2)=='x' && *(in+3)=='3') {
        snprintf(out,sz,"%03i",dtimi->yr/10);
        out+=3; in+=4;
      } else if (*(in+2)=='y' && *(in+3)=='2') {
        iv = dtimi->yr/100;
        iv = dtimi->yr - iv*100;
        snprintf(out,sz,"%02i",iv);
        out+=2;  in+=4;
      } else if (*(in+2)=='y' && *(in+3)=='4') {
        snprintf(out,sz,"%04i",dtimi->yr);
        out+=4;  in+=4;
      } else if (*(in+2)=='m' && *(in+3)=='1') {
          snprintf(out,sz,"%i",dtimi->mo);
        while (*out) out++;
        in+=4;
      } else if (*(in+2)=='m' && *(in+3)=='2') {
        snprintf(out,sz,"%02i",dtimi->mo);
        out+=2;  in+=4;
      } else if (*(in+2)=='m' && *(in+3)=='h') {
        if (dtimi->dy < 16) *out='a';
        else *out = 'b';
        out+=1;  in+=4;
      } else if (*(in+2)=='m' && *(in+3)=='H') {
        if (dtimi->dy < 16) *out='A';
        else *out = 'B';
        out+=1;  in+=4;
      } else if (*(in+2)=='m' && *(in+3)=='c') {
        *out = *(mons[dtimi->mo-1]);
        *(out+1) = *(mons[dtimi->mo-1]+1);
        *(out+2) = *(mons[dtimi->mo-1]+2);

        out+=3;  in+=4;
      } else if (*(in+2)=='d' && *(in+3)=='1') {
        snprintf(out,sz,"%i",dtimi->dy);
        while (*out) out++;
        in+=4;
      } else if (*(in+2)=='d' && *(in+3)=='2') {
        snprintf(out,sz,"%02i",dtimi->dy);
        out+=2;  in+=4;
      } else if (*(in+2)=='h' && *(in+3)=='1') {
        snprintf(out,sz,"%i",dtimi->hr);
        while (*out) out++;
        in+=4;
      } else if (*(in+2)=='h' && *(in+3)=='2') {
        snprintf(out,sz,"%02i",dtimi->hr);
        out+=2;  in+=4;
      } else if (*(in+2)=='h' && *(in+3)=='3') {
        snprintf(out,sz,"%03i",dtimi->hr);
        out+=3;  in+=4;
      } else if (*(in+2)=='n' && *(in+3)=='2') {
        snprintf(out,sz,"%02i",dtimi->mn);
        out+=2;  in+=4;
      } else if (*(in+2)=='j' && *(in+3)=='3') {
	doy = dtimi->dy;
	mo = dtimi->mo-1;
	while (mo>0) {
	  doy += mosiz[mo];
	  if (mo==2 && qleap(dtimi->yr)) doy+=1;
	  mo--;
	}
	snprintf(out,sz,"%03i",doy);
	out+=3;  in+=4;
      } else {
        *out = *in;
        in++; out++;
      }
    } 
    /* handle template strings for any time */
    else if (*in=='%' && *(in+1)=='x' && *(in+2)=='1') {   /* decade */
      tused=1;
      snprintf(out,sz,"%i",dtim->yr/10);
      while (*out) out++;
      in+=3;
    } else if (*in=='%' && *(in+1)=='x' && *(in+2)=='3') { 
      tused=1;
      snprintf(out,sz,"%03i",dtim->yr/10);
      out+=3; in+=3;
    } else if (*in=='%' && *(in+1)=='y' && *(in+2)=='2') {   /* year */
      tused=1;
      iv = dtim->yr/100;
      iv = dtim->yr - iv*100;
      snprintf(out,sz,"%02i",iv);
      out+=2;  in+=3;
    } else if (*in=='%' && *(in+1)=='y' && *(in+2)=='4') {
      tused=1;
      snprintf(out,sz,"%04i",dtim->yr);
      out+=4;  in+=3;
    } else if (*in=='%' && *(in+1)=='m' && *(in+2)=='1') {   /* month */
      tused=1;
      snprintf(out,sz,"%i",dtim->mo);
      while (*out) out++;
      in+=3;
    } else if (*in=='%' && *(in+1)=='m' && *(in+2)=='2') {
      tused=1;
      snprintf(out,sz,"%02i",dtim->mo);
      out+=2;  in+=3;
    } else if (*in=='%' && *(in+1)=='m' && *(in+2)=='h') {
      tused=1;
      if (dtim->dy < 16) *out='a';
      else *out = 'b';
      out+=1;  in+=3;
    } else if (*in=='%' && *(in+1)=='m' && *(in+2)=='H') {
      tused=1;
      if (dtim->dy < 16) *out='A';
      else *out = 'B';
      out+=1;  in+=3;
    } else if (*in=='%' && *(in+1)=='m' && *(in+2)=='c') {
      tused=1;
      *out = *(mons[dtim->mo-1]);
      *(out+1) = *(mons[dtim->mo-1]+1);
      *(out+2) = *(mons[dtim->mo-1]+2);
      out+=3;  in+=3;
    } else if (*in=='%' && *(in+1)=='d' && *(in+2)=='1') {   /* day */
      tused=1;
      snprintf(out,sz,"%i",dtim->dy);
      while (*out) out++;
      in+=3;
    } else if (*in=='%' && *(in+1)=='d' && *(in+2)=='2') {
      tused=1;
      snprintf(out,sz,"%02i",dtim->dy);
      out+=2;  in+=3;
    } else if (*in=='%' && *(in+1)=='h' && *(in+2)=='1') {   /* hour */
      tused=1;
      snprintf(out,sz,"%i",dtim->hr);
      while (*out) out++;
      in+=3;
    } else if (*in=='%' && *(in+1)=='h' && *(in+2)=='2') {
      tused=1;
      snprintf(out,sz,"%02i",dtim->hr);
      out+=2;  in+=3;
    } else if (*in=='%' && *(in+1)=='h' && *(in+2)=='3') {
      tused=1;
      snprintf(out,sz,"%03i",dtim->hr);
      out+=3;  in+=3;
    } else if (*in=='%' && *(in+1)=='n' && *(in+2)=='2') {   /* minute */
      tused=1;
      snprintf(out,sz,"%02i",dtim->mn);
      out+=2;  in+=3;
    } else if (*in=='%' && *(in+1)=='j' && *(in+2)=='3') {   /* julian day */
      tused=1;
      doy = dtim->dy;
      mo = dtim->mo-1;
      while (mo>0) {
	doy += mosiz[mo];
	if (mo==2 && qleap(dtim->yr)) doy+=1;
	mo--;
      }
      snprintf(out,sz,"%03i",doy);
      out+=3;  in+=3;
    } 
    /* time index t, starting with 1 */
    else if (*in=='%' && *(in+1)=='t' && *(in+2)=='1') {   
      tused=1;
      snprintf(out,sz,"%i",t);
      while (*out) out++;
      in+=3;
    } else if (*in=='%' && *(in+1)=='t' && *(in+2)=='2') {
      tused=1;
      snprintf(out,sz,"%02i",t);
      out+=2;  in+=3;
    } else if (*in=='%' && *(in+1)=='t' && *(in+2)=='3') {
      tused=1;
      snprintf(out,sz,"%03i",t);
      out+=3;  in+=3;
    } else if (*in=='%' && *(in+1)=='t' && *(in+2)=='4') {
      tused=1;
      snprintf(out,sz,"%04i",t);
      out+=4;  in+=3;
    } else if (*in=='%' && *(in+1)=='t' && *(in+2)=='5') {
      tused=1;
      snprintf(out,sz,"%05i",t);
      out+=5;  in+=3;
    } else if (*in=='%' && *(in+1)=='t' && *(in+2)=='6') {
      tused=1;
      snprintf(out,sz,"%06i",t);
      out+=strlen(out);  in+=3;
    } 
    /* time index t, starting with 0 */
    else if (*in=='%' && *(in+1)=='t' && *(in+2)=='m' && *(in+3)=='1') {   
      tused=1;
      snprintf(out,sz,"%i",t-1);
      while (*out) out++;
      in+=4;
    } else if (*in=='%' && *(in+1)=='t' && *(in+2)=='m' && *(in+3)=='2') {
      tused=1;
      snprintf(out,sz,"%02i",t-1);
      out+=2;  in+=4;
    } else if (*in=='%' && *(in+1)=='t' && *(in+2)=='m' && *(in+3)=='3') {
      tused=1;
      snprintf(out,sz,"%03i",t-1);
      out+=3;  in+=4;
    } else if (*in=='%' && *(in+1)=='t' && *(in+2)=='m' && *(in+3)=='4') {
      tused=1;
      snprintf(out,sz,"%04i",t-1);
      out+=4;  in+=4;
    } else if (*in=='%' && *(in+1)=='t' && *(in+2)=='m' && *(in+3)=='5') {
      tused=1;
      snprintf(out,sz,"%05i",t-1);
      out+=5;  in+=4;
    } else if (*in=='%' && *(in+1)=='t' && *(in+2)=='m' && *(in+3)=='6') {
      tused=1;
      snprintf(out,sz,"%06i",t-1);
      out+=strlen(out);  in+=4;
    }
    /* forecast hour */
    else if (*in=='%' && *(in+1)=='f' && *(in+2)=='2') {
      tused=1;
      stim.yr = (gaint)(*vals+0.1);
      stim.mo = (gaint)(*(vals+1)+0.1);
      stim.dy = (gaint)(*(vals+2)+0.1);
      stim.hr = (gaint)(*(vals+3)+0.1);
      stim.mn = (gaint)(*(vals+4)+0.1);
      tdif = timdif(dtimi,dtim,0);
      /* tdif = (tdif+30)/60; */
      tdif = tdif/60;   /* forecast hour not rounded up anymore */
      if (tdif<99) snprintf(out,sz,"%02i",tdif);
      else snprintf(out,sz,"%i",tdif);
      while (*out) out++;
      in+=3;
    } else if (*in=='%' && *(in+1)=='f' && *(in+2)=='3') {
      tused=1;
      stim.yr = (gaint)(*vals+0.1);
      stim.mo = (gaint)(*(vals+1)+0.1);
      stim.dy = (gaint)(*(vals+2)+0.1);
      stim.hr = (gaint)(*(vals+3)+0.1);
      stim.mn = (gaint)(*(vals+4)+0.1);
      tdif = timdif(dtimi,dtim,0); 
      /* tdif = (tdif+30)/60; */
      tdif = tdif/60;   /* forecast hour not rounded up anymore */
      if (tdif<999) snprintf(out,sz,"%03i",tdif);
      else snprintf(out,sz,"%i",tdif);
      while (*out) out++;
      in+=3;
    } 
    /* forecast minute */
    else if (*in=='%' && *(in+1)=='f' && *(in+2)=='n' && *(in+3)=='2') {
      tused=1;
      stim.yr = (gaint)(*vals+0.1);
      stim.mo = (gaint)(*(vals+1)+0.1);
      stim.dy = (gaint)(*(vals+2)+0.1);
      stim.hr = (gaint)(*(vals+3)+0.1);
      stim.mn = (gaint)(*(vals+4)+0.1);
      tdif = timdif(dtimi,dtim,0); 
      if (tdif<99) snprintf(out,sz,"%02i",tdif);
      else snprintf(out,sz,"%i",tdif);
      while (*out) out++;
      in+=4;
    } 
    /* forecast time in hours/minutes (hhnn) */ 
    else if (*in=='%' && *(in+1)=='f' && *(in+2)=='h' && *(in+3)=='n') {
      tused=1;
      stim.yr = (gaint)(*vals+0.1);
      stim.mo = (gaint)(*(vals+1)+0.1);
      stim.dy = (gaint)(*(vals+2)+0.1);
      stim.hr = (gaint)(*(vals+3)+0.1);
      stim.mn = (gaint)(*(vals+4)+0.1);
      tdif = timdif(dtimi,dtim,0); 
      hrs = tdif/60;
      mns = tdif - (hrs*60);
      if (hrs<99) snprintf(out,sz,"%02i%02i",hrs,mns);
      else snprintf(out,sz,"%i%02i",hrs,mns);
      while (*out) out++;
      in+=4;
    } 
    /* forecast time in days/hours/minutes (ddhhnn) */ 
    else if (*in=='%' && *(in+1)=='f' && *(in+2)=='d' && *(in+3)=='h' && *(in+4)=='n') {
      tused=1;
      stim.yr = (gaint)(*vals+0.1);
      stim.mo = (gaint)(*(vals+1)+0.1);
      stim.dy = (gaint)(*(vals+2)+0.1);
      stim.hr = (gaint)(*(vals+3)+0.1);
      stim.mn = (gaint)(*(vals+4)+0.1);
      tdif = timdif(dtimi,dtim,0); 
      dys = tdif/1440;
      hrs = (tdif - (dys*1440))/60;
      mns = tdif - (dys*1440) - (hrs*60);
      if (dys<99) snprintf(out,sz,"%02i%02i%02i",dys,hrs,mns);
      else snprintf(out,sz,"%i%02i%02i",dys,hrs,mns);
      while (*out) out++;
      in+=5;
    } 
    /* ensemble name substitution */
    else if  (*in=='%' && *(in+1)=='e') {
      eused=1;
      if (ens == NULL) {
	gree(fnout,"f242");
        gree(newfn,"f240b");
	return (NULL);
      } else {
	/* advance through array of ensemble structures, till we reach ensemble 'e' */
	i=1;
	while (i!=e) { i++; ens++; }
	len = strlen(ens->name);
	if (len < 1) {
	  gree(fnout,"f243");
          gree(newfn,"f240c");
	  return (NULL);
	}
	olen += len;
	sz = olen;
	work = (char *)galloc(sz+1,"work2");     /* Reallocate output string */
	if (work==NULL) {
	  gree(fnout,"f244");
          gree(newfn,"f240d");
	  return (NULL);
	}
	in2 = fnout;            /* copy the string we've got so far */
	out2 = work;
	while (in2!=out) {
	  *out2 = *in2;
	  in2++; out2++;
	}
	gree(fnout,"f245");
	fnout = work;
	out = out2;
	getwrd(out,ens->name,len);
	out += len;
      }
      in+=2;
    }
    else {
      *out = *in;
      in++; out++;
    }
  }
  *out = '\0';
  if (eused==1 && tused==1) {
    *flag = 3;                       /* templating on E and T */
  } 
  else if (eused==1 && tused==0) {
    *flag = 2;                       /* templating only on E */
  }
  else if (eused==0 && tused==1) { 
    *flag = 1;                       /* templating only on T */
  }
  else {
    *flag = 0;                       /* no templating */
  }
  gree(newfn,"f240e");
  return (fnout);
}

/* Byte swap requested number of 2 byte elements */

void gabswp2 (void *r, gaint cnt) {
gaint i;
char *ch1,*ch2,cc1,cc2;

  ch1 = (char *)r;
  ch2 = ch1+1;
  for (i=0; i<cnt; i++) {
    cc1 = *ch1;
    cc2 = *ch2;
    *ch1 = cc2;
    *ch2 = cc1;
    ch1+=2; ch2+=2;
  }
}

/* Byte swap requested number of 4 byte elements */

void gabswp (void *r, gaint cnt) {
gaint i;
char *ch1,*ch2,*ch3,*ch4,cc1,cc2;

  ch1 = (char *)r;
  ch2 = ch1+1;
  ch3 = ch2+1;
  ch4 = ch3+1;
  for (i=0; i<cnt; i++) {
    cc1 = *ch1;
    cc2 = *ch2;
    *ch1 = *ch4;
    *ch2 = *ch3;
    *ch3 = cc2;
    *ch4 = cc1;
    ch1+=4; ch2+=4; ch3+=4; ch4+=4;
  }
}

/* Byte swap requested number of 8 byte elements */

void gabswp8 (void *r, gaint cnt) {
gaint i;
char *ch;

  ch = (char *)r;
  for (i=0; i<cnt; i++) {
    ganbswp (ch+i*8, 8);
  }
}

/* joew 071902 Byte swap a single element with the width given */
void ganbswp(char *buf, gaint cnt) {
  gaint i, j;
  char tmp;
  for (i=0, j=cnt-1; i<cnt/2; i++,j--) {
    tmp = buf[i];
    buf[i] = buf[j];
    buf[j] = tmp;
  }
}

/* Byte swap a report header from a station data file */

void gahswp (struct rpthdr *hdr) {
  gabswp((gafloat *)(&(hdr->lat)),5);
}

/* Return day of week for date/time  0=sunday, 6=saturday, 7=not a date */

gaint dayweek (struct dt *dtime) {
static const gaint shift[12] = {0,3,2,5,0,3,5,1,4,6,2,4};
gaint yr,days;
  if (dtime->yr<1 || dtime->mo<1 || dtime->mo>12) return(7);
  if (mfcmn.cal365==1) {          /* no leap days: counts from a Sunday, 1jan1950 */
    days = ((dtime->yr-1950)*365 + mnacum[dtime->mo]/1440 + dtime->dy-1)%7;
    return(days<0 ? days+7 : days);
  }
  yr = dtime->yr - (dtime->mo<3 ? 1 : 0);
  return((yr + yr/4 - yr/100 + yr/400 + shift[dtime->mo-1] + dtime->dy)%7);
}

/*
 * convert an IBM float to single precision number v1.0
 *
 *                      Wesley Ebisuzaki
 */

gafloat ibm2flt(unsigned char *ibm) {
gaint positive, power;
gauint abspower;
galint mant;
gadouble value, exp;

 positive = (ibm[0] & 0x80) == 0;
 mant = (ibm[1] << 16) + (ibm[2] << 8) + ibm[3];
 power = (gaint) (ibm[0] & 0x7f) - 64;
 abspower = power > 0 ? power : -power;
 
 exp = 16.0;
 value = 1.0;
 while (abspower) {
   if (abspower & 1) {
     value *= exp;
   }
   exp = exp * exp;
   abspower >>= 1;
 }
 
 if (power < 0) value = 1.0 / value;
 value = value * mant / 16777216.0;
 if (positive == 0) value = -value;
 return (gafloat)value;
}

/*
 * convert a float to an IBM single precision number v1.0
 *
 *                      Wesley Ebisuzaki
 *
 * doesn't handle subnormal numbers
 */

gaint flt2ibm(gafloat x, unsigned char *ibm) {
gaint sign, exp, i;
gadouble mant;

 if (x == 0.0) {
   ibm[0] = ibm[1] = ibm[2] = ibm[3] = 0;
   return 0;
 }
 
 /* sign bit */
 if (x < 0.0) {
   sign = 128;
   x = -x;
 }
 else sign = 0;
 
 mant = frexp((gadouble) x, &exp);
 
 if (mant >= 1.0) {
   mant = 0.5;
   exp++;
 }
 while (exp & 3) {
   mant *= 0.5;
   exp++;
 }
 
 exp = exp/4 + 64;
 
 if (exp < 0) {
   fprintf(stderr,"underflow in flt2ibm\n");
   ibm[0] = ibm[1] = ibm[2] = ibm[3] = 0;
   return 0;
 }
 if (exp > 127) {
   fprintf(stderr,"overflow in flt2ibm\n");
   ibm[0] = sign | 127;
   ibm[1] = ibm[2] = ibm[3] = 255;
   return -1;
 }
 
 /* normal number */
 
 ibm[0] = sign | exp;
 
 mant = mant * 256.0;
 i = floor(mant);
 mant = mant - i;
 ibm[1] = i;
 
 mant = mant * 256.0;
 i = floor(mant);
 mant = mant - i;
 ibm[2] = i;
 
 ibm[3] = floor(mant*256.0);
 
 return 0;
}

/* wesley ebisuzaki v0.1
 *
 * takes 4 byte character string (single precision ieee big-endian)
 * and returns a float
 *
 * doesn't handle NAN, infinity and any other funny stuff in ieee
 *
 * ansi C
 */

gafloat ieee2flt(unsigned char *ieee) {
gadouble fmant;
gaint exp;

 if (ieee[0] == 0 && ieee[1] == 0 && ieee[2] == 0 && ieee[3] == 0)
   return (gafloat) 0.0;
 
 exp = ((ieee[0] & 127) << 1) + (ieee[1] >> 7);
 fmant = (gadouble) ((gaint) ieee[3] + (gaint) (ieee[2] << 8) +
		     (gaint) ((ieee[1] | 128) << 16));
 if (ieee[0] & 128) fmant = -fmant;
 return (gafloat) (ldexp(fmant, (gaint) (exp - 128 - 22)));
}

gadouble ieee2dbl(unsigned char *ieee) {
gadouble fmant;
gaint exp;

 if (ieee[0] == 0 && ieee[1] == 0 && ieee[2] == 0 && ieee[3] == 0)
   return (gadouble) 0.0;
 
 exp = ((ieee[0] & 127) << 1) + (ieee[1] >> 7);
 fmant = (gadouble) ((gaint) ieee[3] + (gaint) (ieee[2] << 8) +
		     (gaint) ((ieee[1] | 128) << 16));
 if (ieee[0] & 128) fmant = -fmant;
 return (gadouble) (ldexp(fmant, (gaint) (exp - 128 - 22)));
}


/*
 * convert a float to an ieee single precision number v1.1
 * (big endian)
 *                      Wesley Ebisuzaki
 *
 * bugs: doesn't handle subnormal numbers
 * bugs: assumes length of integer >= 25 bits
 */

gaint flt2ieee(gafloat x, unsigned char *ieee) {
gaint sign, exp;
gauint umant;
gadouble mant;

 if (x == 0.0) {
   ieee[0] = ieee[1] = ieee[2] = ieee[3] = 0;
   return 0;
 }
 /* sign bit */
 if (x < 0.0) {
   sign = 128;
   x = -x;
 }
 else sign = 0;
 mant = frexp((gadouble) x, &exp);
 umant = mant * 16777216 + 0.5;
 if (umant >= 16777216) {
   umant = umant / 2;
   exp++;
 }
 /* bit 24 should be a 1 .. not used in ieee format */
 exp = exp - 1 + 127;
 if (exp < 0) {
   /* signed zero */
   ieee[0] = sign;
   ieee[1] = ieee[2] = ieee[3] = 0;
   return 0;
 }
 if (exp > 255) {
   /* signed infinity */
   ieee[0] = sign + 127;
   ieee[1] = 128;
   ieee[2] = ieee[3] = 0;
   return 0;
 }
 /* normal number */
 ieee[0] = sign + (exp >> 1);
 ieee[3] = umant & 255;
 ieee[2] = (umant >> 8) & 255;
 ieee[1] = ((exp & 1) << 7) + ((umant >> 16) & 127);
 return 0;
}

/* How many values belong to the scaling info of a dimension.  This assumes
   knowledge of how the various scaling items are set up: 8 for time, 3 if it
   is linear, and otherwise the number of levels, the levels, and 4 more. */

gaint gascnum (const gadouble *vals, gaint lin, gaint dim) {
  if (vals==NULL || dim<0) return (0);
  if (dim==3) return (8);
  if (lin==1) return (3);
  return ((gaint)(*vals+0.5) + 5);
}

/* Copies indicated scaling info into newly allocated 
   gadouble array.  args:
 
   vals -- input scaling array
   lin  -- input is linear or levels
   dir  -- direction of scaling info:
              0 for gr to ab 
              1 for ab to gr
   dim  -- dimension the scaling info is for         */

gadouble *cpscal (gadouble *vals, gaint lin, gaint dir, gaint dim) {
gaint i,num;
gadouble *vvv;
size_t sz;

 if (dim<0) {
   gaprnt (0,"cpscal error:  dim is not >= 0 \n");
   return (NULL);
 }
 num = gascnum(vals,lin,dim);
 sz = sizeof(gadouble)*num;
 vvv = (gadouble *)galloc(sz,"cpscal");
 if (vvv==NULL) {
   gaprntf (0,"cpscal memory allocation error; dim=%d lin=%d num=%d\n",dim,lin,num);
   return (NULL);
 }
 for (i=0; i<num; i++) {
   *(vvv+i) = *(vals+i);
 }
 return (vvv);
}



/*  handle var name of the form longnm=>abbrv
    or just the abbrv with no long name */

gaint getvnm (struct gavar *pvar, char *mrec) {
char *ch, *end, *name;
size_t i, len;

  for (ch=mrec; *ch==' '; ch++);
  if (*ch=='\0' || *ch=='\n') return (1);

  /* Scan for the '=>' string */
  for (end=ch; *end!=' ' && *end!='\0' && *end!='\n'; end++) {
    if (*end=='=' && *(end+1)=='>') break;
  }

  pvar->longnm = "";
  if (*end=='=') {
    len = end-ch;
    name = (char *)galloc(len+1,"longname");
    if (name==NULL) return (1);
    /* substitute ~ for spaces in longname */
    for (i=0; i<len; i++) name[i] = (ch[i]=='~') ? ' ' : ch[i];
    pvar->longnm = gakeep(name,len);
    gree (name,"longname");
    ch = end+2;
  }

  for (end=ch; *end!=' ' && *end!='\0' && *end!='\n' && *end!='\r'; end++);
  gavarname (pvar,ch,end-ch);

  /* A name is not only a number, which would be the levels without a name */
  for (ch=(char *)pvar->abbrv; *ch>='0' && *ch<='9'; ch++);
  return (*ch=='\0');
}


/*  Parse ensemble names in EDEF record */
gaint getenm (struct gaens *ens, char *mrec) {
  if (*mrec=='\n' || *mrec=='\0') return (1);
  ens->name = gakeepword(mrec);
  return(0);
}

/* The member of an ensemble that has this name, counted from zero, or -1.
   Expressions are in small letters.  Names were cut after 15 letters up to
   version 1.0.17. */

gaint gaensnamed (struct gafile *pfi, const char *name) {
gaint i, way;

  for (way=0; way<3; way++) {
    if (way==2 && strlen(name)!=15) break;
    for (i=pfi->dnum[4]-1; i>=0; i--) {
      if (way==0 && !strcmp(name,(pfi->ens1+i)->name)) return (i);
      if (way==1 && !strcasecmp(name,(pfi->ens1+i)->name)) return (i);
      if (way==2 && !strncasecmp(name,(pfi->ens1+i)->name,15)) return (i);
    }
  }
  return (-1);
}

/* Test if two doubles are equal; returns 1 if args are not equal */
gaint dequal(gadouble op1, gadouble op2, gadouble tolerance) {
  if (fabs(op1 - op2) <= tolerance) return(0) ;
  else return(1) ;
}


/* Following two routines used in GRIB2 handling */

/* applies the scale factor to scaled grib2 code values */
gadouble scaled2dbl(gaint scale_factor, gaint scale_value) {
   if (scale_factor == 0) return (gadouble) scale_value;
   return scale_value * Int_Power(0.1, scale_factor);
}
/*  returns x**y  */
gadouble Int_Power(gadouble x, gaint y) {
  gadouble value;
  if (y < 0) {
    y = -y;
    x = 1.0 / x;
  }
  value = 1.0;
  while (y) {
    if (y & 1) {
      value *= x;
    }
    x = x * x;
    y >>= 1;
  }
  return value;
}


#ifndef HAVE_FSEEKO

gaint fseeko(FILE *stream, off_t offset, gaint whence) {
  fseek(stream, (long)offset, whence);
}

off_t ftello(FILE *stream) {
  return (off_t)ftell(stream);
}
#endif


#ifndef STNDALN

/* ---- number formats that the user gives: set xlab, set prnopts, math_format ---- */

/* What follows a % sign: how long flags, width and precision are, where the
   conversion is, and whether width and precision have at most three digits */

static size_t numspec (const char *ch, const char **conv, gaint *ok) {
size_t n,wid,prc=0;
  n = strspn(ch,"-+ #0'");
  wid = strspn(ch+n,"0123456789");
  n += wid;
  if (*(ch+n)=='.') {
    n++;
    prc = strspn(ch+n,"0123456789");
    n += prc;
  }
  *conv = ch+n+strspn(ch+n,"hlLqjzt");
  *ok = wid<4 && prc<4;
  return (n);
}

/* Check a format of len characters for one number, such as "%.1f m". Returns a
   copy that ganumstr can print any number with, or NULL when it has a format
   for something else, for a second number, or for an absurd width. A % that is
   part of the text is doubled, or with strict set not allowed either. */

char *ganumfmt (const char *fmt, size_t len, gaint strict) {
char *copy;
const char *conv;
size_t i,siz;
gaint n=0,num=0,ok;

  copy = (char *)galloc(2*len+1,"numfmt");
  if (copy==NULL) {
    gaprnt (0,"Memory Allocation Error: format of a number\n");
    return (NULL);
  }
  for (i=0; i<len; i++) {
    copy[n++] = fmt[i];
    if (fmt[i]!='%') continue;
    if (i+1<len && fmt[i+1]=='%') {
      copy[n++] = fmt[++i];
      continue;
    }
    siz = numspec (fmt+i+1,&conv,&ok);
    if (conv>=fmt+len || *conv=='\0' || strchr("diouxXeEfFgGaAcspn",*conv)==NULL) {
      if (strict) goto err;
      copy[n++] = '%';
      continue;
    }
    if (num || !ok || strchr("cspn",*conv)) goto err;
    num = 1;
    memcpy (copy+n,fmt+i+1,siz);
    n += siz;
    copy[n++] = *conv;
    i = conv-fmt;
  }
  copy[n] = '\0';
  return (copy);

err:
  gree (copy,"numfmt");
  return (NULL);
}

/* Print a number with a format that ganumfmt has checked. %d and the like get
   the nearest whole number, however large it is. */

void ganumstr (char *out, size_t size, const char *fmt, gadouble val) {
char *copy;
const char *ch,*conv;
size_t n;
gaint ok;

  for (ch=fmt; (ch=strchr(ch,'%'))!=NULL && *(ch+1)=='%'; ch+=2) ;
  if (ch) n = numspec (ch+1,&conv,&ok);
  if (ch==NULL || strchr("diouxX",*conv)==NULL || (copy=(char *)malloc(strlen(fmt)+4))==NULL) {
    snprintf (out,size,fmt,val);
    return;
  }
  val = floor(val+0.5);
  memcpy (copy,fmt,ch+1-fmt+n);
  if (fabs(val)<9.0e18) {
    snprintf (copy+(ch+1-fmt)+n,3+strlen(conv),"ll%s",conv);
    snprintf (out,size,copy,(long long)val);
  } else {                                         /* more than an integer holds, or not a number */
    copy[ch+1-fmt+n] = '\0';
    n = strcspn(copy+(ch+1-fmt),".");
    snprintf (copy+(ch+1-fmt)+n,4+strlen(conv+1),".0f%s",conv+1);
    snprintf (out,size,copy,val);
  }
  free (copy);
}

/* Progress of a long calculation (ave, sum, tloop, define and the like),
   shown on the terminal so it is plain how much is left. A loop says how
   many steps it takes (gaprogbeg), how many it has done (gaprogstep), and
   when it is through (gaprogend). The line also gives the number of
   calculation threads (set threads). Loops inside loops narrow it down: a
   define over 12 times of an ave over 1000 is 1/12000 of the way per step
   of the ave. Nothing shows for the first second, or when standard output
   is not a terminal, and the line is taken away before anything else is
   printed and when the command ends, so output and logs read as before.
   GA_PROGRESS=off turns it off; a number sets the delay in seconds. iTerm2
   also shows it in its own progress bar (outside tmux).

   A command that takes long shows the line whether or not it has a loop that
   reports, and however long one step of it takes: display and define say when
   they start and end (gaprogcommand), and a thread of its own (progwatcher)
   keeps the line up to date. The second is counted from the start of the
   command, not of each loop in it. While nothing tells how far it is, the
   line only has the time taken. All of it is behind one lock. */

#include <time.h>
#include <signal.h>
#include <pthread.h>
#include <sys/ioctl.h>
#include "gaomp.h"

#define PROG_LEVELS 8
#include "gatime.h"

static struct {
  char what[16];                   /* empty for one not worth naming */
  gaint parts;                     /* its steps are the parts of an expression */
  gaint total, done;
  gadouble ahead;                  /* steps read already, but not done */
} prog[PROG_LEVELS];
static gaint progdepth=0;          /* loops running */
static gaint progn=0;              /* of them recorded */
static gadouble progf=0.0;         /* fraction done, never going back, */
static gadouble progft=0.0;        /* and since when */
static gaint progpart=0,progparts=1;    /* of the data of the next steps, what is read now */
static gadouble (*progprobe)(void *)=NULL;   /* tells how much of a read has arrived */
static void *progprobed;
static gadouble progfrom,progspan;           /* the steps ahead that this read makes */
static gaint progshown=0;          /* the line is on the terminal */
static gaint progpct=-1;           /* last percentage given iTerm2 */
static gaint progon=-1;            /* -1 not decided yet */
static gaint progiterm=0;
static gaint progutf8=0;
static gadouble progdelay=1.0;
static gadouble progevery=0.2;     /* from one drawing of the line to the next */
static gadouble progt0,proglast;   /* the loop began, the line was drawn */
static gadouble progstart;         /* the command began */
static gadouble progquiet=0.0;     /* not before this: something is being printed */
static char progwhat[16];          /* the command that is running, or empty */
static gaint progwatch=0;          /* its thread: 1 running, -1 not possible */
static pthread_mutex_t proglock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t progwake=PTHREAD_COND_INITIALIZER;

static gadouble prognow (void) {
struct timespec t;
  clock_gettime(CLOCK_MONOTONIC,&t);
  return (t.tv_sec + t.tv_nsec*1e-9);
}

/* Q PERFORMANCE observes existing work; it neither selects an execution path
   nor prints during an analysis. Keep the last completed snapshot separate
   so queries inside scripts cannot expose a partly updated report. */
#if defined(__linux__) || defined(__APPLE__) || defined(__FreeBSD__)
#include <sys/resource.h>
#endif
#define PERF_NOTES 16
static struct ga_perf_record {
  char command[1024];
  gaint valid,budget,openmp,status,interrupted,workers,batches,created,reused;
  gaint kernels,spatial,backends,notes,paths;
  unsigned long long completed;
  gadouble started,elapsed,phase[2],setup,workspace,memory_budget,rss;
  const char *note[PERF_NOTES];
  const char *path[PERF_NOTES];
} perf_current,perf_last;
static gaint perf_active,perf_depth[2];
static gadouble perf_started[2];

gadouble ga_perf_clock (void) { return prognow(); }

gaint ga_perf_begin (const char *command, gadouble started) {
size_t i;
const char *setting;
  if (perf_active || ga_time_is_worker()) return 0;
  memset(&perf_current,0,sizeof(perf_current));
  memset(perf_depth,0,sizeof(perf_depth));
  for (i=0; command[i] && i<sizeof(perf_current.command)-1; i++)
    perf_current.command[i]=isprint((unsigned char)command[i]) ? command[i] : ' ';
  while (i && isspace((unsigned char)perf_current.command[i-1])) i--;
  perf_current.command[i]=0;
  perf_current.budget=ga_omp_get_threads();
  perf_current.openmp=ga_omp_enabled();
  perf_current.started=started;
  perf_active=1;
  if (perf_current.budget<2) ga_perf_note("CPU budget below two");
  setting=getenv("GA_TIME_WORKERS");
  if (setting && (!strcmp(setting,"off") || !strcmp(setting,"0")))
    ga_perf_note("time workers disabled by GA_TIME_WORKERS");
  return 1;
}

void ga_perf_end (gaint status, gaint interrupted) {
  if (!perf_active) return;
  perf_current.elapsed=prognow()-perf_current.started;
  perf_current.status=status;
  perf_current.interrupted=interrupted;
  perf_current.rss=-1;
#if defined(__linux__) || defined(__APPLE__) || defined(__FreeBSD__)
  {
    struct rusage usage;
    if (!getrusage(RUSAGE_SELF,&usage)) {
#ifdef __APPLE__
      perf_current.rss=(gadouble)usage.ru_maxrss;
#else
      perf_current.rss=(gadouble)usage.ru_maxrss*1024;
#endif
    }
  }
#endif
  perf_current.valid=1;
  perf_last=perf_current;
  perf_active=0;
}

void ga_perf_start (gaint phase) {
  if (!perf_active || phase<0 || phase>1) return;
  if (!perf_depth[phase]++) perf_started[phase]=prognow();
}

void ga_perf_stop (gaint phase) {
  if (!perf_active || phase<0 || phase>1 || !perf_depth[phase]) return;
  if (!--perf_depth[phase]) perf_current.phase[phase]+=prognow()-perf_started[phase];
}

void ga_perf_source (struct gafile *file) {
gaint kind;
  if (!perf_active || !file) return;
  kind=file->type==4 ? 0 : file->adios2flg ? 1 : file->ncflg==1 ? 2 :
       file->ncflg==2 ? 3 : file->ncflg==3 ? 4 : file->idxflg ? 5 :
       file->type==2 ? 6 : 7;
  perf_current.backends|=1<<kind;
}

void ga_perf_note (const char *note) {
gaint i;
  if (!perf_active) return;
  for (i=0;i<perf_current.notes;i++) if (!strcmp(note,perf_current.note[i])) return;
  if (i<PERF_NOTES) perf_current.note[perf_current.notes++]=note;
}

void ga_perf_path (const char *path) {
gaint i;
  if (!perf_active) return;
  for (i=0;i<perf_current.paths;i++) if (!strcmp(path,perf_current.path[i])) return;
  if (i<PERF_NOTES) perf_current.path[perf_current.paths++]=path;
}

void ga_perf_workers (gaint workers, gaint reused, gadouble setup,
                       gadouble workspace, gadouble budget) {
  if (!perf_active) return;
  ga_perf_path("isolated time workers");
  if (workers>perf_current.workers) perf_current.workers=workers;
  perf_current.batches++;
  if (reused) perf_current.reused++; else perf_current.created++;
  perf_current.setup+=setup;
  if (workspace>perf_current.workspace) perf_current.workspace=workspace;
  if (!perf_current.memory_budget || budget<perf_current.memory_budget)
    perf_current.memory_budget=budget;
}

void ga_perf_completed (void) { if (perf_active) perf_current.completed++; }
void ga_perf_spatial (void) {
  if (perf_active) {
    perf_current.spatial=1;
    ga_perf_path("spatial section/volume batching");
  }
}
void ga_perf_kernel (void) { if (perf_active) perf_current.kernels=1; }

void ga_perf_query (void) {
static const char *backends[]={"DEFINE","BP5","NetCDF","HDF4","HDF5","indexed GRIB","station","binary"};
struct ga_perf_record *p=&perf_last;
char line[1256];
gaint i,any=0;
  if (!p->valid) {
    gaprnt(2,"No completed analysis command recorded. Run DISPLAY or DEFINE first.\n");
    return;
  }
  gaprnt(2,"Performance report\n");
  snprintf(line,sizeof(line),"  Command: %s\n",p->command); gaprnt(2,line);
  snprintf(line,sizeof(line),"  Status: %s (return code %d)\n",
           p->interrupted ? "interrupted" : p->status ? "error" : "success",p->status); gaprnt(2,line);
  snprintf(line,sizeof(line),"  Wall time: %.6f s\n",p->elapsed); gaprnt(2,line);
  snprintf(line,sizeof(line),"  Evaluation, including reads and worker wait: %.6f s\n",p->phase[GA_PERF_EVAL]); gaprnt(2,line);
  snprintf(line,sizeof(line),"  Display/output calls: %.6f s\n",p->phase[GA_PERF_PLOT]); gaprnt(2,line);
  snprintf(line,sizeof(line),"  CPU budget at command start: %d (OpenMP %s)\n",p->budget,p->openmp ? "enabled" : "disabled"); gaprnt(2,line);
  snprintf(line,sizeof(line),"  OpenMP kernel eligibility observed: %s (actual team sizes not sampled)\n",p->kernels ? "yes" : "no"); gaprnt(2,line);
  snprintf(line,sizeof(line),"  Time workers, peak active: %d\n",p->workers); gaprnt(2,line);
  snprintf(line,sizeof(line),"  Worker batches: %d; new pools: %d; reused pools: %d\n",p->batches,p->created,p->reused); gaprnt(2,line);
  snprintf(line,sizeof(line),"  Completed worker time results: %llu\n",p->completed); gaprnt(2,line);
  snprintf(line,sizeof(line),"  Pool setup, included in evaluation: %.6f s\n",p->setup); gaprnt(2,line);
  if (p->workers) {
    snprintf(line,sizeof(line),"  Peak active-worker workspace estimate: %.3f MiB\n",p->workspace/(1024*1024)); gaprnt(2,line);
    snprintf(line,sizeof(line),"  Worker memory budget, minimum observed: %.3f MiB\n",p->memory_budget/(1024*1024)); gaprnt(2,line);
  }
  if (p->rss>=0) {
    snprintf(line,sizeof(line),"  Parent peak RSS, process lifetime: %.3f MiB\n",p->rss/(1024*1024)); gaprnt(2,line);
  } else gaprnt(2,"  Parent peak RSS: unavailable on this platform\n");
  gaprnt(2,"  Input backends observed:");
  for (i=0;i<8;i++) if (p->backends&(1<<i)) {
    snprintf(line,sizeof(line),"%s%s",any ? ", " : " ",backends[i]); gaprnt(2,line); any=1;
  }
  if (!any) gaprnt(2," none");
  gaprnt(2,"\n");
  for (i=0;i<p->paths;i++) {
    snprintf(line,sizeof(line),"  Execution path observed: %s\n",p->path[i]); gaprnt(2,line);
  }
  snprintf(line,sizeof(line),"  Spatial section/volume batching observed: %s\n",p->spatial ? "yes" : "no"); gaprnt(2,line);
  for (i=0;i<p->notes;i++) {
    snprintf(line,sizeof(line),"  Worker eligibility note: %s\n",p->note[i]); gaprnt(2,line);
  }
  if (!p->workers && !p->notes)
    gaprnt(2,"  Time-worker reason: no eligible dispatch observed; detailed reason unavailable\n");
  gaprnt(2,"  Read/decompression time is not measured separately; worker workspace is an estimate, not total RSS.\n");
  gaprnt(2,"End performance\n");
}

static void progsetup (void) {
char *v,*lc;
  progon = isatty(1);
  v = getenv("GA_PROGRESS");
  if (v && *v) {
    if (!strcmp(v,"off") || !strcmp(v,"no") || !strcmp(v,"0")) progon = 0;
    else if (atof(v)>0.0) progdelay = atof(v);
    if (progdelay<0.001) progevery = 0.0;    /* for tests: every step, however fast the computer is */
  }
  v = getenv("LC_TERMINAL");
  lc = getenv("TERM_PROGRAM");
  progiterm = ((v && !strcmp(v,"iTerm2")) || (lc && !strcmp(lc,"iTerm.app"))) &&
              (getenv("TMUX")==NULL || *getenv("TMUX")=='\0');
  lc = getenv("LC_ALL");
  if (lc==NULL || *lc=='\0') lc = getenv("LC_CTYPE");
  if (lc==NULL || *lc=='\0') lc = getenv("LANG");
  progutf8 = lc && (strstr(lc,"UTF-8") || strstr(lc,"utf-8") || strstr(lc,"UTF8") ||
                    strstr(lc,"utf8"));
}

static void progtime (char *buf, size_t n, gadouble sec) {
long t;
  t = (long)(sec+0.5);
  if (t<60) snprintf(buf,n,"%ld s",t);
  else if (t<3600) snprintf(buf,n,"%ld:%02ld",t/60,t%60);
  else snprintf(buf,n,"%ld:%02ld:%02ld",t/3600,(t/60)%60,t%60);
}

/* Write it out now; the caller has flushed stdout */

static void progput (const char *s) {
size_t n;
ssize_t r;
  n = strlen(s);
  while (n) {
    r = write(1,s,n);
    if (r<=0) return;
    s += r;
    n -= r;
  }
}

/* Take the line away */

static void progerase (void) {
  if (!progshown) return;
  fflush(stdout);
  progput("\r\033[K");
  progshown = 0;
}

/* The same, before other output: that gets a moment to itself */

void gaprogpause (void) {
  if (progon<=0) return;
  pthread_mutex_lock(&proglock);
  progerase();
  progquiet = prognow() + 0.3;
  pthread_mutex_unlock(&proglock);
}

static void progdraw (void) {
struct winsize ws;
char line[256],bar[512],el[32],left[48],label[64],count[80];
gadouble f,t,elapsed,rest;
gaint i,cols,width,fill,pct,used,known,first;

  /* how far along, the steps inside counting as part of a step */
  if (progprobe && progn==progdepth && progn>0)
    prog[progn-1].ahead = progfrom + progspan*progprobe(progprobed);
  f = 0.0;
  known = 0;
  for (i=progn-1; i>=0; i--) {
    if (prog[i].total<=0) continue;
    known = 1;
    if (f<prog[i].ahead) f = prog[i].ahead;
    f = (prog[i].done + f) / prog[i].total;
    if (f>1.0) f = 1.0;
  }
  /* a step may hold more than one loop: keep to the furthest so far */
  t = prognow();
  if (f<progf) f = progf;
  if (f>progf || progft<progt0) progft = t;
  progf = f;
  elapsed = t - progstart;
  if (elapsed < progdelay) return;
  if (progshown && t-proglast < progevery) return;
  proglast = t;

  cols = 80;
  if (ioctl(1,TIOCGWINSZ,&ws)==0 && ws.ws_col>0) cols = ws.ws_col;
  if (cols>200) cols = 200;

  label[0] = '\0';
  for (i=0; i<progn; i++) {               /* define > ave */
    if (prog[i].what[0]=='\0') continue;
    if (label[0]) strncat(label," > ",sizeof(label)-strlen(label)-1);
    strncat(label,prog[i].what,sizeof(label)-strlen(label)-1);
  }
  if (label[0]=='\0') snprintf(label,sizeof(label),"%s",progwhat);
  count[0] = '\0';
  for (first=0; first<progn && prog[first].total<=0; first++) ;
  if (first<progn && !prog[first].parts) {
    i = prog[first].done + (gaint)prog[first].ahead;
    snprintf(count,sizeof(count),"%d/%d  ",i<prog[first].total ? i : prog[first].total,prog[first].total);
  }
  used = (gaint)strlen(count);
  i = ga_time_active_workers();
  if (i) snprintf(count+used,sizeof(count)-used,"%d workers x 1 thread",i);
  else {
    i = ga_omp_get_threads();
    snprintf(count+used,sizeof(count)-used,"%d thread%s",i,i==1 ? "" : "s");
  }
  progtime(el,sizeof(el),elapsed);
  if (!known) snprintf(line,sizeof(line),"  %s  %s",count,el);
  /* The first step can take longer than the others, having opened the file or
     read ahead: no guess from too little. Since the last step the time that is
     left only got shorter, and there is no telling if it should be over. */
  else {
    left[0] = '\0';
    if (t-progt0>=1.0 && (f>=0.05 || (f>=0.005 && t-progt0>=10.0))) {
      rest = (progft-progt0)*(1.0-f)/f - (t-progft);
      if (rest>=0.0) {
        strcpy(left,", about ");
        progtime(left+8,sizeof(left)-16,rest);
        strcat(left," left");
      }
    }
    snprintf(line,sizeof(line)," %3d%%  %s  %s%s",(gaint)(f*100.0),count,el,left);
  }
  used = (gaint)strlen(label) + 4 + (gaint)strlen(line);
  width = cols - 1 - used;
  if (width>40) width = 40;
  if (width<10 || !known) {                /* narrow, or nothing to show in it: no bar */
    width = 0;
    snprintf(bar,sizeof(bar),"%s%s",label,line);
  } else {
    fill = (gaint)(f*width+0.5);
    bar[0] = '\0';
    strncat(bar,label,sizeof(bar)-1);
    strncat(bar," [",sizeof(bar)-strlen(bar)-1);
    for (i=0; i<width; i++)
      strncat(bar,i<fill ? (progutf8 ? "\xe2\x96\x88" : "#") : (progutf8 ? "\xe2\x96\x91" : "."),
              sizeof(bar)-strlen(bar)-1);
    strncat(bar,"]",sizeof(bar)-strlen(bar)-1);
    strncat(bar,line,sizeof(bar)-strlen(bar)-1);
  }
  fflush(stdout);
  progput("\r");
  progput(bar);
  progput("\033[K");
  progshown = 1;
  pct = known ? (gaint)(f*100.0) : -2;
  if (progiterm && pct!=progpct) {
    if (known) snprintf(line,sizeof(line),"\033]9;4;1;%d\a",pct);
    else snprintf(line,sizeof(line),"\033]9;4;3\a");      /* busy */
    progput(line);
    progpct = pct;
  }
}

/* Nothing runs any more, and nothing of it stays on the terminal */

static void progclear (void) {
  progdepth = 0;
  progn = 0;
  progprobe = NULL;
  progpart = 0;
  progparts = 1;
  progerase();
  if (progpct!=-1) {
    fflush(stdout);
    progput("\033]9;4;0\a");
    progpct = -1;
  }
}

/* Keep the line up to date while a command runs */

static void *progwatcher (void *unused) {
struct timespec t;
  (void)unused;
  pthread_mutex_lock(&proglock);
  for (;;) {
    if (progwhat[0]=='\0') { pthread_cond_wait(&progwake,&proglock); continue; }
    clock_gettime(CLOCK_REALTIME,&t);
    t.tv_nsec += 250000000;
    if (t.tv_nsec>=1000000000) { t.tv_nsec -= 1000000000; t.tv_sec++; }
    pthread_cond_timedwait(&progwake,&proglock,&t);
    if (progwhat[0] && prognow()>=progquiet) progdraw();
  }
  return (NULL);
}

/* A command that may take long starts, or with NULL ends */

void gaprogcommand (const char *what) {
#if !defined(_WIN32)
sigset_t none,old;
#endif
pthread_t id;

  if (progon<0) progsetup();
  if (progon<=0) return;
  pthread_mutex_lock(&proglock);
  if (what==NULL) {
    progwhat[0] = '\0';
    progclear();
  } else if (progwhat[0]=='\0') {
    progclear();
    snprintf(progwhat,sizeof(progwhat),"%s",what);
    progstart = progt0 = prognow();
    progf = 0.0;
    if (progwatch==0) {
      /* It gets no signals: Ctrl-C has to interrupt what the command waits for */
#if !defined(_WIN32)
      sigfillset(&none);
      pthread_sigmask(SIG_SETMASK,&none,&old);
#endif
      progwatch = pthread_create(&id,NULL,progwatcher,NULL) ? -1 : 1;
      if (progwatch==1) pthread_detach(id);
#if !defined(_WIN32)
      pthread_sigmask(SIG_SETMASK,&old,NULL);
#endif
    }
    pthread_cond_signal(&progwake);
  }
  pthread_mutex_unlock(&proglock);
}

/* A loop of total steps starts, or the evaluation of an expression that has
   so many parts if there is no name. Returns its level, for gaprogend. */

gaint gaprogbeg (const char *what, gaint total) {
gaint lv;
  if (progon<0) progsetup();
  pthread_mutex_lock(&proglock);
  if (progdepth==0) {
    progt0 = prognow();
    if (progwhat[0]=='\0') { progstart = progt0; proglast = 0.0; }
    progf = 0.0;
  }
  lv = progdepth++;
  if (lv<PROG_LEVELS) {
    snprintf(prog[lv].what,sizeof(prog[lv].what),"%s",what ? what : "");
    prog[lv].parts = what==NULL;
    prog[lv].total = total;
    prog[lv].done = 0;
    prog[lv].ahead = 0;
    progn = lv+1;
  }
  pthread_mutex_unlock(&proglock);
  return (lv);
}

/* The innermost loop now knows how many steps it takes. If none around it
   did, how far those inside it came says nothing any more. */

void gaprogtotal (gaint total) {
gaint i;
  pthread_mutex_lock(&proglock);
  if (progdepth>0 && progdepth<=PROG_LEVELS) {
    for (i=0; i<progdepth && prog[i].total<=0; i++) ;
    if (i>=progdepth-1) progf = 0.0;
    prog[progdepth-1].total = total;
  }
  pthread_mutex_unlock(&proglock);
}

/* The innermost loop has done this many of its steps */

void gaprogstep (gaint done) {
  pthread_mutex_lock(&proglock);
  if (progdepth>0 && progdepth<=PROG_LEVELS) {         /* or it is too deep to follow */
    prog[progdepth-1].done = done;
    prog[progdepth-1].ahead = 0;
    if (progon>0) progdraw();
  }
  pthread_mutex_unlock(&proglock);
}

/* It has the data of so many of its next steps. Reading them does not finish
   them, but it is what takes the time, so it counts for how far along it is. */

void gaprogahead (gaint steps, gaint of) {
  pthread_mutex_lock(&proglock);
  if (progdepth>0 && progdepth<=PROG_LEVELS) {
    prog[progdepth-1].ahead = ((gadouble)of*progpart+steps)/progparts;
    if (progon>0) progdraw();
  }
  pthread_mutex_unlock(&proglock);
}

/* What gaprogahead is told next is about one of several parts of the data of
   these steps, such as one of the two fields in ave(a+b); they are read one
   after the other. 0 of 1 for all of it. */

void gaprogpart (gaint part, gaint parts) {
  pthread_mutex_lock(&proglock);
  progpart = part;
  progparts = parts;
  pthread_mutex_unlock(&proglock);
}

/* Whether anybody sees how far a command is */

gaint gaprogseen (void) {
  return (progon>0 && progwhat[0] && progwatch==1);
}

/* Data are read for so many of the next steps, by a library that does not say
   how far it is: until this is called with NULL, arrived tells what fraction
   of them is there. The watcher calls it from its own thread, whenever it
   draws the line. */

void gaprogprobe (gadouble (*arrived)(void *), void *data, gaint steps) {
  pthread_mutex_lock(&proglock);
  progprobe = arrived;
  progprobed = data;
  progspan = (gadouble)steps/progparts;
  progfrom = progspan*progpart;
  pthread_mutex_unlock(&proglock);
}

/* Refresh the time taken and the workers */

void gaprogpulse (void) {
  if (progon<=0) return;
  pthread_mutex_lock(&proglock);
  if (progdepth>0 && progdepth<=PROG_LEVELS) progdraw();
  pthread_mutex_unlock(&proglock);
}

/* The loop at this level is through, or gave up, with any inside it. The line
   stays while its command goes on. */

void gaprogend (gaint level) {
  pthread_mutex_lock(&proglock);
  if (level>=0 && level<progdepth) {
    progdepth = level;
    progn = level<PROG_LEVELS ? level : PROG_LEVELS;
    if (progdepth==0 && progwhat[0]=='\0') progclear();
  }
  pthread_mutex_unlock(&proglock);
}

/* The command is over: whatever was left goes */

void gaprogreset (void) {
  if (progon<=0) { progdepth = progn = 0; return; }
  pthread_mutex_lock(&proglock);
  progwhat[0] = '\0';
  progclear();
  pthread_mutex_unlock(&proglock);
}

#endif  /* STNDALN */


#if READLINE==1
#include <sys/types.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/errno.h>
#include <readline/readline.h>
#include <readline/history.h>

static volatile sig_atomic_t ga_readline_cancelled;

/* Enable Readline's idle polling when there is no application event hook.
   Its polling loop checks rl_done after signal delivery, so Ctrl-C can
   finish an empty read without waiting for and consuming another key.
   Only for a terminal: that loop never sees the end of a pipe or a file,
   and a here-document without a quit would keep GrADS running for ever. */
static int ga_readline_idle (void) { return 0; }

/* A terminal hands over what is pasted as one piece, and Readline gives it back as
   one line with the ends of the lines in it.  Each of them is a command: they are kept
   here, and the next calls get one after the other. */

static char *pasted=NULL,*pastednext=NULL;

static char *nextpasted (void) {
char *line;
  while (pastednext) {
    line = pastednext + strspn(pastednext," \t\r\n");
    pastednext = strchr(line,'\n');
    if (pastednext) *pastednext++ = '\0';
    if (*line && *line!='*') return (line);          /* no blank lines, and no remarks */
  }
  free (pasted);
  pasted = NULL;
  return (NULL);
}

/* Ctrl-C ended one of them: those behind it are not run */

void nxrdstop (void) {
gaint n;
  for (n=0; nextpasted(); n++);
  if (n>0) printf ("%i more pasted line%s not run\n",n,n>1 ? "s were" : " was");
}

/* As nxtcmd, with command line editing by readline */

gaint nxrdln (char *cmd, gaint size, char *prompt) {
char *ch,*typed=NULL;

#ifndef STNDALN
  gaprogreset();
  gxidle();
#endif
  *cmd = '\0';
  ch = nextpasted();
  if (ch==NULL) {
    ga_readline_cancelled = 0;
    ga_at_prompt = 1;
    if (!rl_event_hook && isatty(0)) rl_event_hook=ga_readline_idle;
    typed = readline(gatxtlp(prompt));
    if (rl_event_hook==ga_readline_idle) rl_event_hook=NULL;
    ga_at_prompt = 0;
    if (ga_readline_cancelled) {
      /* A Readline callback can finish after SIGINT and change its buffer.
         A cancelled read must never submit that reconstructed command. */
      free (typed);
      return (1);
    }
    if (typed==NULL) return (-1);
    if (strchr(typed,'\n')) {
      pasted = pastednext = typed;
      typed = NULL;
      ch = nextpasted();
      if (ch==NULL) return (1);
    }
  }
  if (typed) for (ch=typed; *ch==' '; ch++);          /* Skip leading blanks */
  else {                                              /* so that it is seen what the output is of */
    printf ("%s%s\n",gatxtl(prompt,-1),ch);
    fflush (stdout);
  }
  if (*ch) add_history(ch);                           /* Skip blank lines */
  if (strlen(ch)<(size_t)size) strcpy(cmd,ch);
  else gatoolong (cmd,size);
  free (typed);
  return (strlen(cmd)+1);
}

/* Ctrl-C while readline waits for a command: readline has already echoed
   ^C and put the terminal back, and calls the GrADS handler, which calls
   this. Drop what was typed and start a new line, as a shell does. */

void ga_prompt_sigint (void) {
  if (ga_at_prompt==1) {
    ga_readline_cancelled=1;
    rl_replace_line("",0);
    /* Finish this empty input and let the next readline call reset all
       history state, including Readline's saved draft and undo ownership.
       Merely clearing the visible line can resurrect a cancelled draft
       when the user subsequently presses Up then Down. */
    rl_done=1;
    rl_crlf();
    return;
  }
  if (ga_at_prompt==2) {
    /* the terminal driver has already thrown the typed line away */
    if (write(1,"\n",1)<0) return;
    if (write(1,ga_prompt_text,strlen(ga_prompt_text))<0) return;
  }
}

#else

void ga_prompt_sigint (void) {
  if (ga_at_prompt==2) {
    if (write(1,"\n",1)<0) return;
    if (write(1,ga_prompt_text,strlen(ga_prompt_text))<0) return;
  }
}

#endif  /* matches #if READLINE==1 */
