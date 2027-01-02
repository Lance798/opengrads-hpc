/* Copyright (C) 1988-2018 by George Mason University. See file COPYRIGHT for more information. */
/* Modified in 2026 for optional ADIOS2 BP5, CLI support, and Ctrl-C handling; see COPYING. */

/* Main program for GrADS (Grid Analysis and Display System).
   This program loops on commands from the user, and calls the
   appropriate routines based on the command entered.             */

/* GrADS is originally authored by Brian E. Doty.  
   Many others have contributed over the years...  

   Jennifer M. Adams      Tom Holt 	      Uwe Schulzweida 
   Reinhard Budich 	  Don Hooper 	      Arlindo da Silva
   Luigi Calori 	  James L. Kinter     Michael Timlin  
   Wesley Ebisuzaki 	  Steve Lord 	      Pedro Tsai 	   
   Mike Fiorino 	  Gary Love 	      Joe Wielgosz    
   Graziano Giuliani 	  Karin Meier 	      Brian Wilkinson 
   Matthias Grzeschik	  Matthias Munnich    Katja Winger    

   We apologize if we have neglected your contribution --
   but let us know so we can add your name to this list.
*/

#ifdef HAVE_CONFIG_H
#include "config.h"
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
#include <errno.h>
#include <signal.h>
#include <unistd.h>
#if !defined(_WIN32)
#include <sys/select.h>
#include <sys/time.h>
#endif
#include "grads.h"
#include "gaomp.h"
#include "gahelp.h"
#include "gatime.h"
#include "gapict.h"

#if USEGUI == 1
#include "gagui.h"
#endif

#if READLINE ==1
#include <limits.h>
#include <time.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <wchar.h>
#include <readline/readline.h>
#include <readline/history.h>
#include <readline/tilde.h>
extern gaint history_length;
void write_command_log(char *logfile);
static int ga_history_loaded = 0;     /* entries that came from the history file */
static void ga_readline_init(void);
char *gatxtc(char *);
/* POSIX on both release targets; expose it without changing feature macros
   for the rest of this translation unit. */
extern int wcwidth(wchar_t);
#endif

static struct gaupb *upba=NULL;     /* Anchor for user defined plug-in */
char *gxgnam(char *);               /* This is also in gx.h */
#if OPENGRADS == 1
       struct gacmn gcmn;   /* needed for GUI and OpenGrADS UDCs. */
#else
static struct gacmn gcmn;
#endif
static struct gawgds wgds; 
extern struct gamfcmn mfcmn;

/* * * * * * * * * * * * * * * * *
 * Here's where it all begins... *
 * * * * * * * * * * * * * * * * */
#if defined(SHRDOBJ) || defined(__CYGWIN32__)
/* For the gradspy shared object, which can't have a 'main' routine.
   The OpenGRADS Windows build also requires some house keeping before calling main. */
int gamain (int argc, char *argv[])  {  
#else
/* For the stand-alone grads exectuable */
int main (int argc, char *argv[])  {     
#endif

  void gapysavpcm(struct gacmn *pcm);
  void command_line_help(void) ;
  void gxdgeo (char *);
  void gxend (void);
  void gatxti(gaint on, gaint cs);
  const char *gatxtl(const char *str,gaint level);
  
  char cmd[8192];
  gaint rc,i,j,land,port,cmdflg,hstflg,gflag,killflg,ratioflg;
  gaint metabuff,size=0,g2size=0,geomflg=0,threadflg=0,threads=0;
  gaint gxd=0,gxp=0;
  char gxdopt[16],gxpopt[16],xgeom[100]; 
  gaint txtcs=-2;
  gaint ipcflg = 0; /* for IPC friendly interaction via pipes */
  gaint replayflg=0;
  char *icmd,*arg,*rc1,*replay=NULL;
  void gasigcpu() ;
  gaint wrhstflg=0; 
  gadouble aspratio;
  char *logfile,*userhome=NULL;
  
  /*--- common block sets before gainit ---*/
  gcmn.batflg = 0;
  land = 0;
  port = 0;
  cmdflg = 0;
  metabuff = 0;
  hstflg = 1; 
  gflag = 0;
  icmd = NULL;
  arg = NULL;
  rc1 = NULL;
  killflg = 0;
  ratioflg = 0;
  aspratio = -999.9;
  gxdopt[0] = '\0';
  gxpopt[0] = '\0';
  xgeom[0] = '\0';
  for(i=1;i<argc;i++)if(!strcmp(argv[i],"--time-worker"))ga_time_prepare_worker();
  ga_omp_init();
  ga_time_init(argv[0]);
  
  
#if READLINE == 1
#ifdef __GO32__  /* MSDOS case */ 
  logfile= (char *) malloc(22);
  logfile= "c:\windows\grads.log";
#else  /* Unix */
  userhome=getenv("HOME");
  if (userhome==NULL || *userhome=='\0') {
    logfile=NULL;
  }
  else {
    logfile= (char *) malloc(strlen(userhome)+12);
    if(logfile==NULL) {
      printf("Memory allocation error for logfile name.\n");
    }
    else {
      strcpy(logfile,userhome);
      strcat(logfile,"/.grads.log");
    }
  }
#endif /* __GO32__ */
#endif /* READLINE == 1 */
  
  if (argc>1) {
    for (i=1; i<argc; i++) {
      /* user needs help */
      if (!strcmp(argv[i],"--time-worker")) {
        /* The private binary protocol uses fd 3; no terminal or graphics. */
        ipcflg=0;hstflg=0;
      } else if (!strcmp(argv[i],"--replay")) {
        /* A trial of q commands: the file to run follows (gapict.c) */
        replayflg=1;hstflg=0;
      } else if (replayflg) {
        replay=argv[i];replayflg=0;
      } else if (*(argv[i]+0)=='-' &&
	  *(argv[i]+1)=='h' &&
	  *(argv[i]+2)=='e' &&
	  *(argv[i]+3)=='l' &&
	  *(argv[i]+4)=='p') {
	command_line_help(); 
	return(0);
      } else if (cmdflg==1) {    /* next arg is the command to execute */
	icmd = argv[i];
	cmdflg = 0;
      } else if (metabuff) {     /* next arg is the metafile buffer size */
        arg = argv[i];
        rc1 = intprs(arg,&size);
        if (rc1!=NULL) metabuff = 0;
      } else if (threadflg) {    /* next arg is the calculation thread count */
        arg = argv[i];
        rc1 = intprs(arg,&threads);
        if (rc1==NULL || threads<1) {
          printf("Invalid calculation thread count: %s\n",arg);
        } else if (ga_omp_set_threads(threads)==2) {
          printf("This build does not include OpenMP; calculation threads remain 1\n");
        }
        threadflg = 0;
      } else if (gxd) {     /* next arg is the graphics display back end choice */
	snprintf(gxdopt,15,"%s",argv[i]);
	gxd=0;
      } else if (gxp) {     /* next arg is the graphics hardcopy printing back end choice */
	snprintf(gxpopt,15,"%s",argv[i]);
	gxp=0;
      } else if ((txtcs==-1) && (*argv[i]!='-')) {  /* next arg is the colorization scheme */
	txtcs = (gaint) strtol(argv[i], (char **)NULL, 10);
	if (txtcs>2) {
	  printf("Valid colorization schemes are 0, 1, or 2. Option %d will be ignored.\n",txtcs);
	  txtcs = -2;
	}
      } else if (ratioflg) {                      /* next arg is aspect ratio */
        aspratio = atof(argv[i]);
        ratioflg = 0;
      } else if (geomflg) {                       /* next arg is the geometry string */
	snprintf(xgeom,100,"%s",argv[i]);
	geomflg=0;
      } else if (wrhstflg && *(argv[i])!='-') {   /* next arg is optional log file name */
        logfile=argv[i];
      } else if (*(argv[i])=='-') {
	j = 1;
	while (*(argv[i]+j)) {
	  if      (*(argv[i]+j)=='a') ratioflg = 1;    /* aspect ratio to follow */
	  else if (*(argv[i]+j)=='b') gcmn.batflg = 1; /* batch mode */
	  else if (*(argv[i]+j)=='c') cmdflg = 1;      /* command to follow */
	  else if (*(argv[i]+j)=='C') txtcs = -1;      /* text color scheme */
	  else if (*(argv[i]+j)=='d') gxd = 1;         /* graphics display back end choice  */
	  else if (*(argv[i]+j)=='E') hstflg = 0;      /* disable command line editing */
	  else if (*(argv[i]+j)=='g') geomflg = 1;     /* geometry specification to follow */
	  else if (*(argv[i]+j)=='h') gxp = 1;         /* graphics hardcopy printing back end choice */
	  else if (*(argv[i]+j)=='H') wrhstflg = 1;    /* write history to log file */
	  else if (*(argv[i]+j)=='l') land = 1;        /* landscape mode */
	  else if (*(argv[i]+j)=='j') threadflg = 1;   /* calculation thread count to follow */
	  else if (*(argv[i]+j)=='m') metabuff = 1;    /* metafile buffer size to follow */
	  else if (*(argv[i]+j)=='p') port = 1;        /* portrait mode */
	  else if (*(argv[i]+j)=='u') {                /* unbuffer output: needed for IPC via pipes */
	    hstflg = 0;                                /* no need for readline in IPC mode */
	    ipcflg = 1;
	    setvbuf(stdin,  (char *) NULL,  _IONBF, 0 );
	    setvbuf(stdout, (char *) NULL,  _IONBF, 0 );
	    setvbuf(stderr, (char *) NULL,  _IONBF, 0 );
	  }
	  else if (*(argv[i]+j)=='x') killflg = 1;     /* quit after finishing (usually used with -c) */
	  else printf ("Unknown command line option: %c\n",*(argv[i]+j));
	  j++;
	}
      } else printf ("Unknown command line keyword: %s\n",argv[i]);
    }
  }
 
#if READLINE == 1
  /* Persist ordinary terminal sessions without requiring -H. Set this
     after parsing so the default cannot consume a positional argument as
     a history filename. Explicit -H still wins, including in batch use. */
  if (!wrhstflg && hstflg && !killflg && logfile!=NULL &&
      isatty(STDIN_FILENO) && isatty(STDOUT_FILENO)) {
    const char *history_setting = getenv("OPENGRADS_HISTORY");
    if (history_setting==NULL || strcmp(history_setting,"0")) wrhstflg = 1;
  }
#endif

  if (txtcs > -2) gatxti(1,txtcs); /* turn on text colorizing */
  
  if (ratioflg==1) printf ("Note: -a option was specified, but no aspect ratio was provided\n");
  if (cmdflg==1)   printf ("Note: -c option was specified, but no command was provided\n");
  if (geomflg==1)  printf ("Note: -g option was specified, but no geometry specification was provided\n");
  if (metabuff==1) printf ("Note: -m option was specified, but no metafile buffer size was provided\n");
  if (threadflg==1) printf ("Note: -j option was specified, but no calculation thread count was provided\n");
  
  if (ipcflg) printf("\n<IPC>" );  /* delimit splash screen */
 
  printf("\nGrid Analysis and Display System (GrADS) Version %s\n",gatxtl(GRADS_VERSION,0));
  printf("Copyright (C) 1988-2018 by George Mason University\n");
  printf("GrADS comes with ABSOLUTELY NO WARRANTY\n");
  printf("See file COPYRIGHT for more information\n\n");
  
  gacfg(0);
 
#if OPENGRADS == 1
  gaudi(&gcmn); /* Initialize OpenGrADS User Defined Extensions */
#endif
  /* Commands from a pipe or a file: the question below, and pull in scripts,
     would read ahead of the command line, and what follows them be lost */
  if (!isatty(STDIN_FILENO)) setvbuf(stdin, (char *) NULL, _IONBF, 0);
  if (!land && !port && aspratio<-990) {
    nxtcmd (cmd,sizeof(cmd),"Landscape mode? ('n' for portrait): ");
    if (cmd[0]=='n') port = 1;
  }
  if (port) {
    gcmn.xsiz = 8.5;
    gcmn.ysiz = 11.0;
  } else {
    gcmn.xsiz = 11.0;
    gcmn.ysiz = 8.5;
  }
  if (aspratio>-990) { /* user has specified aspect ratio */
    if (aspratio>0.2 && aspratio < 5.0) {   /* range is limited here. */
      if (aspratio < 1.0) {
	gcmn.xsiz = 11.0*aspratio;
	gcmn.ysiz = 11.0;
      } else {
	gcmn.ysiz = 11.0/aspratio;
	gcmn.xsiz = 11.0;
      }
    }
    else {
      printf("Warning: Aspect ratio must be between 0.2 and 5.0 -- defaulting to landscape mode\n");
    }
  }
  gainit();
  mfcmn.cal365=-999;
  mfcmn.warnflg=2;
  mfcmn.winx=-999;      /* Window x  */         
  mfcmn.winy=-999;      /* Window y */     
  mfcmn.winw=0;         /* Window width */ 
  mfcmn.winh=0;         /* Window height */ 
  mfcmn.winb=0;         /* Window border width */
  gcmn.pfi1 = NULL;     /* No data sets open      */
  gcmn.pfid = NULL;
  gcmn.fnum = 0;
  gcmn.dfnum = 0;
  gcmn.undef = -9.99e8; /* default undef value */
  gcmn.fseq = 10; 
  gcmn.pdf1 = NULL;
  gcmn.sdfwname = NULL;
  gcmn.sdfwtype = 1;
  gcmn.sdfwpad = 0;
  gcmn.sdfrecdim = 0;
  gcmn.sdfchunk = 0;
  gcmn.sdfzip = 0;
  gcmn.sdfprec = 8;
  gcmn.ncwid = -999;
  gcmn.xchunk = 0;
  gcmn.ychunk = 0;
  gcmn.zchunk = 0;
  gcmn.tchunk = 0;
  gcmn.echunk = 0;
  gcmn.attr = NULL;
  gcmn.ffile = NULL;
  gcmn.sfile = NULL;
  gcmn.fwname = NULL;
  gcmn.gtifname = NULL;    /* for GeoTIFF output */
  gcmn.tifname = NULL;     /* for KML output */
  gcmn.kmlname = NULL;     /* for KML output */
  gcmn.kmlflg = 1;         /* default KML output is an image file */
  gcmn.shpfname = NULL;    /* for shapefile output */
  gcmn.shptype = 2;        /* default shape type is line */
  gcmn.fwenflg = BYTEORDER;
  gcmn.fwsqflg = 0;        /* default is stream */
  gcmn.fwexflg = 0;        /* default is not exact -- old bad way */
  gcmn.gtifflg = 1;        /* default geotiff output format is float */
  if (size) gcmn.hbufsz = size;
  if (g2size) gcmn.g2bufsz = g2size;
  gcmn.fillpoly = -1;      /* default is to not fill shapefile polygons */
  gcmn.marktype = 3;       /* default is to draw points as closed circe */
  gcmn.marksize = 0.05;    /* default mark size */
  for (i=0; i<32; i++) {
    gcmn.clct[i] = NULL;  /* initialize collection pointers */
    gcmn.clctnm[i] = 0;
  }
  if (xgeom[0]!='\0') 
    snprintf(gcmn.xgeom,100,"%s",xgeom);    /* copy user-specified window geometry string   */
  if (gxdopt[0]!='\0') 
    snprintf(gcmn.gxdopt,15,"%s",gxdopt);   /* copy user-specified GX display plug-in name  */
  else 
    snprintf(gcmn.gxdopt,15,"Cairo");       /* ... if not specified, default is Cairo       */
  if (gxpopt[0]!='\0') 
    snprintf(gcmn.gxpopt,15,"%s",gxpopt);   /* copy user-specified GX printing plug-in name */
  else 
    snprintf(gcmn.gxpopt,15,"Cairo");       /* ... if not specified, default is Cairo       */

  /* Read the user defined plug-in table */
  gaudpdef();  

  /* Give gafunc.c the anchor for chain of upb structures */
  setupba (upba);
 
  /* if graphics (subroutine gxstrt) failed to initialize, quit */
  rc=gagx(&gcmn);
  if (rc) exit(rc);

  /* Inform gaio.c what the global scale factor for netcdf4/hdf5 cache */
  setcachesf(gcmn.cachesf);

#if !defined(__CYGWIN32__) && !defined(__GO32__)
  signal(CPULIMSIG, gasigcpu) ;  /* CPU time limit signal; just exit */
#endif
  
#if READLINE == 1
  ga_readline_init();
  if (wrhstflg && logfile != NULL) {
    printf("Command line history in %s\n",logfile);
    history_truncate_file(logfile,256); 
    read_history(logfile); /* read last 256 cmd */
    ga_history_loaded = history_length;
  }
#endif

  if (replay) {
    rc = gapicreplay(replay,&gcmn);
    gxend();
    return (rc);
  }
  if (icmd) rc = gacmd(icmd,&gcmn,0);   /* execute command given on startup */
  else      rc = 0;                     /* set up for entering the main command line loop */
  
  signal(2,gasig);                      /* Trap cntrl c */
  for (i=1;i<argc;i++) if (!strcmp(argv[i],"--time-worker")) {
    rc=ga_time_worker(&gcmn,3);gxend();return rc;
  }
  
#if USEGUI == 1
  if (!ipcflg) 
    gagui_main (argc, argv);   /*ams Initializes GAGUI, and if the environment
				 variable GAGUI is set it starts a GUI
				 script. Otherwise, it just returns. ams*/
#endif
  if (ipcflg) printf("\n<RC> %d </RC>\n</IPC>\n",rc);
  
/* This is for pygrads */
#ifdef SHRDOBJ
  gapysavpcm(&gcmn);
  return(0);  
#endif

  /* Main command line loop */
  while (rc>-1) {
    
    if (killflg) return(99);
    
#if READLINE == 1
#if defined(MM_NEW_PROMPT) 
    char prompt[13];
    if (hstflg) {
      snprintf(prompt,12,"ga[%d]> ",history_length+1);
      rc=nxrdln(&cmd[0],sizeof(cmd),prompt);
    }
#else
    if (hstflg) rc=nxrdln(&cmd[0],sizeof(cmd),"ga-> ");
#endif
    else rc=nxtcmd(&cmd[0],sizeof(cmd),"ga> ");
#else
    rc=nxtcmd(&cmd[0],sizeof(cmd),"ga> ");
#endif
    
    if (rc < 0) {
      strcpy(cmd,"quit");   /* on EOF, just quit */
      printf("[EOF]\n");
    }
    
    if (ipcflg) printf("\n<IPC> %s", cmd );  /* echo command in IPC mode */
    
    gcmn.sig = 0;
    rc = gacmd(cmd,&gcmn,0);
#if READLINE == 1
    if (gcmn.sig) nxrdstop();
#endif
    
    if (ipcflg) printf("\n<RC> %d </RC>\n</IPC>\n",rc);
  }
  
  /* All done */
  gxend();
  
#if READLINE == 1
  if (wrhstflg) write_command_log(logfile);
#endif
  
  exit(0);
  
}  /* end of main routine */

/* Initialize most gacmn values. Values involving real page size,
   and values involving open files are not modified   */
void gainit (void) {
gaint i;

  gcmn.wgds = &wgds;
  gcmn.wgds->fname = NULL;
  gcmn.wgds->opts = NULL;
  gcmn.hbufsz = 1000000;
  gcmn.g2bufsz = 10000000;
  gcmn.loopdim = 3;
  gcmn.loopincr = 1;
  gcmn.csmth = 0;
  gcmn.cterp = 1;
  gcmn.cint = 0;
  gcmn.cflag = 0;
  gcmn.ccflg = 0;
  gcmn.cmin = -GA_NOLIM;
  gcmn.cmax = GA_NOLIM;
  gcmn.arrflg = 0;
  gcmn.arlflg = 1;
  gcmn.ahdsiz = 0.05;
  gcmn.hemflg = -1;
  gcmn.aflag = 0;
  gcmn.axflg = 0;
  gcmn.ayflg = 0;
  gcmn.rotate = 0;
  gcmn.xflip = 0;
  gcmn.yflip = 0;
  gcmn.gridln = -9;
  gcmn.zlog = 0;
  gcmn.log1d = 0;
  gcmn.coslat = 0;
  gcmn.numgrd = 0;
  gcmn.gout0 = 0;
  gcmn.gout1 = 1;
  gcmn.gout1a = 0;
  gcmn.gout2a = 1;
  gcmn.gout2b = 4;
  gcmn.goutstn = 1;
  gcmn.cmark = -9;
  gcmn.grflag = 1;
  gcmn.grstyl = 5;
  gcmn.grthck = 4;
  gcmn.grcolr = 15;
  gcmn.blkflg = 0;
  gcmn.dignum = 0;
  gcmn.digsiz = 0.07;
  gcmn.reccol = 1;
  gcmn.recthk = 3;
  gcmn.lincol = 1;
  gcmn.linstl = 1;
  gcmn.linthk = 3;
  gcmn.mproj = 2;
  gcmn.mpdraw = 1;
  gcmn.mpflg = 0;
  gcmn.mapcol = -9; gcmn.mapstl = 1; gcmn.mapthk = 1;
  for (i=0; i<256; i++) {
    gcmn.mpcols[i] = -9;
    gcmn.mpstls[i] = 1;
    gcmn.mpthks[i] = 3;
  }
  gcmn.mpcols[0] = -1;  gcmn.mpcols[1] = -1; gcmn.mpcols[2] = -1;
  for (i=0; i<8; i++) {
    if (gcmn.mpdset[i]) gree(gcmn.mpdset[i],"g1");
    gcmn.mpdset[i] = NULL;
  }
  gcmn.mpdset[0] = (char *)galloc(7,"mpdset");
  *(gcmn.mpdset[0]+0) = 'l'; 
  *(gcmn.mpdset[0]+1) = 'o';
  *(gcmn.mpdset[0]+2) = 'w'; 
  *(gcmn.mpdset[0]+3) = 'r';
  *(gcmn.mpdset[0]+4) = 'e'; 
  *(gcmn.mpdset[0]+5) = 's';
  *(gcmn.mpdset[0]+6) = '\0';
  for (i=1;i<8;i++) gcmn.mpdset[i]=NULL;

  gcmn.strcol = 1;
  gcmn.strthk = 3;
  gcmn.strjst = 0;
  gcmn.strrot = 0.0;
  gcmn.strhsz = 0.1;
  gcmn.strvsz = 0.12;
  gcmn.anncol = 1;
  gcmn.annthk = 5;
  gcmn.tlsupp = 0;
  gcmn.xlcol = 1;
  gcmn.ylcol = 1;
  gcmn.xlthck = 4;
  gcmn.ylthck = 4;
  gcmn.xlsiz = 0.11;
  gcmn.ylsiz = 0.11;
  gcmn.xlflg = 0;
  gcmn.ylflg = 0;
  gcmn.xtick = 1;
  gcmn.ytick = 1;
  gcmn.xlint = 0.0;
  gcmn.ylint = 0.0;
  gcmn.xlpos = 0.0;
  gcmn.ylpos = 0.0;
  gcmn.ylpflg = 0;
  gcmn.yllow = 0.0;
  gcmn.xlside = 0;
  gcmn.ylside = 0;
  gcmn.clsiz = 0.09;
  gcmn.clcol = -1;
  gcmn.clthck = -1;
  gcmn.stidflg = 0;
  gcmn.grdsflg = 1;
  gcmn.timelabflg = 1;
  gcmn.stnprintflg = 0;
  gcmn.fgcnt = 0;
  gcmn.barbolin = 0;
  gcmn.barflg = 0;
  gcmn.bargap = 0;
  gcmn.barolin = 0;
  gcmn.clab = 1;
  gcmn.clskip = 1;
  gcmn.xlab = 1;
  gcmn.ylab = 1;
  gcmn.clstr = NULL;
  gcmn.xlstr = NULL;
  gcmn.ylstr = NULL;
  gcmn.xlabs = NULL;
  gcmn.ylabs = NULL;
  gcmn.dbflg = 0;
  gcmn.rainmn = 0.0;
  gcmn.rainmx = 0.0;
  gcmn.rbflg = 0;
  gcmn.miconn = 0;
  gcmn.impflg = 0;
  gcmn.impcmd = 1;
  gcmn.strmden = 5;
  gcmn.strmarrd = 0.4;
  gcmn.strmarrsz = 0.05;
  gcmn.strmarrt = 1;
  gcmn.frame = 1;
  gcmn.pxsize = gcmn.xsiz;
  gcmn.pysize = gcmn.ysiz;
  gcmn.vpflag = 0;
  gcmn.xsiz1 = 0.0;
  gcmn.xsiz2 = gcmn.xsiz;
  gcmn.ysiz1 = 0.0;
  gcmn.ysiz2 = gcmn.ysiz;
  gcmn.paflg = 0;
  for (i=0; i<10; i++) gcmn.gpass[i] = 0;
  gcmn.btnfc = 1;
  gcmn.btnbc = 0;
  gcmn.btnoc = 1;
  gcmn.btnoc2 = 1;
  gcmn.btnftc = 1;
  gcmn.btnbtc = 0;
  gcmn.btnotc = 1;
  gcmn.btnotc2 = 1;
  gcmn.btnthk = 3;
  gcmn.dlgpc = -1;
  gcmn.dlgfc = -1;
  gcmn.dlgbc = -1;
  gcmn.dlgoc = -1;
  gcmn.dlgth = 3;
  gcmn.dlgnu = 0;
  for (i=0; i<15; i++) gcmn.drvals[i] = 1;
  gcmn.drvals[1] = 0; gcmn.drvals[5] = 0;
  gcmn.drvals[9] = 0;
  gcmn.drvals[14] = 1;
  gcmn.sig = 0;
  gcmn.lfc1 = 2;
  gcmn.lfc2 = 3;
  gcmn.wxcols[0] = 2; gcmn.wxcols[1] = 10; gcmn.wxcols[2] = 11;
  gcmn.wxcols[3] = 7; gcmn.wxcols[4] = 15;
  gcmn.wxopt = 1;
  gcmn.ptflg = 0;
  gcmn.ptopt = 1;
  gcmn.ptden = 5;
  gcmn.ptang = 0;
  gcmn.statflg = 0;
  gcmn.prstr = NULL;  gcmn.prlnum = 8; 
  gcmn.prbnum = 1; gcmn.prudef = 0;
  gcmn.dwrnflg = 1;
  gcmn.xexflg = 0; gcmn.yexflg = 0;
  gcmn.cachesf = 1;
  gcmn.dblen = 12;
  gcmn.dbprec = 6;
  gcmn.loopflg = 0;
  gcmn.aaflg = 1;
}

/* Ctrl-C. While a command line is being typed, it starts a fresh line. While
   a command or script runs, it interrupts it, and the display stops sending
   its pictures. It never ends GrADS; type quit, or Ctrl-\ to force it. */

extern volatile sig_atomic_t ga_at_prompt;
void ga_prompt_sigint (void);
void gxintr (void);

void gasig(gaint i) {
  if (ga_at_prompt) {
    ga_prompt_sigint();
    return;
  }
  if (gcmn.sig==0) gcmn.sig = 1;
  gxintr();
}

/* Has Ctrl-C been pressed? Whatever may take long asks this as it goes
   along, and stops when it has: with a true answer (sig is then 2) the
   command counts as cut short. */

gaint gaqsig (void) {
  if (*(volatile gaint *)&gcmn.sig==0) return (0);
  gcmn.sig = 2;
  return (1);
}

/* For the threads of a parallel loop: they skip what is left of it. The one
   that started it then asks gaqsig. */

gaint gahurry (void) {
  return (*(volatile gaint *)&gcmn.sig!=0);
}

/* Did Ctrl-C cut something short in this command? */

gaint gacut (void) {
  return (gcmn.sig==2);
}

/* Wait until the user has typed a line for the command that runs, and return 1;
   0 when it was Ctrl-C. The terminal hands over one line at a time, so none is
   waiting in stdin itself. */

gaint gawaitin (void) {
#if !defined(_WIN32)
struct timeval wait;
fd_set in;
gaint rc=0;

  if (!isatty(STDIN_FILENO)) return (1);
  while (rc==0 || (rc<0 && errno==EINTR)) {  /* a signal ends the wait */
    if (gaqsig()) return (0);
    FD_ZERO (&in);
    FD_SET (STDIN_FILENO,&in);
    wait.tv_sec = 0;
    wait.tv_usec = 200000;
    rc = select(STDIN_FILENO+1,&in,NULL,NULL,&wait);
  }
#endif
  return (1);
}

#if READLINE == 1
/* Tab completion. What is offered depends on where the cursor is:


     empty line              current directory contents
     at the start            commands, scripts and file names
     set _                   set options; after one, its keywords
                             (on|off, the kinds of gxout, ...)
     q _, draw _, clear _    their options
     d, define, name =       variables of the default file, defined
                             variables, functions (with their "("), and
                             inside one's parentheses the dimensions
     run _                   scripts, in the current directory and GASCRP
     open, sdfopen, ...      file names (~ for the home directory)
     !command, ! command     executables along PATH, then file names

   The names come from gahelp.c, which also prints the usage hints. */

enum ga_compkind {
  GA_COMP_COMMAND, GA_COMP_SCRIPT, GA_COMP_DIRECTORY, GA_COMP_FILE,
  GA_COMP_VARIABLE, GA_COMP_FUNCTION, GA_COMP_DIMENSION, GA_COMP_OPTION,
  GA_COMP_FILENUM, GA_COMP_KINDS
};
struct ga_candidate {
  char *word;
  unsigned int kinds;
};
static struct ga_candidate *cands;        /* retained until the next completion */
static int ncand, maxcand;

static void cand (const char *w, const char *text, int kind) {
size_t n = strlen(text);
struct ga_candidate *more;
  if (w==NULL || strncmp(w,text,n)) return;
  if (ncand==maxcand) {
    more = (struct ga_candidate *)realloc(cands,sizeof(*cands)*(maxcand ? 2*maxcand : 64));
    if (more==NULL) return;
    cands = more;
    maxcand = maxcand ? 2*maxcand : 64;
  }
  if ((cands[ncand].word = strdup(w))!=NULL) {
    cands[ncand].kinds = 1U<<kind;
    ncand++;
  }
}

static void candwords (const char *words, const char *text) {
char w[64];
const char *p;
int i;
  if (words==NULL) return;
  for (p=words; *p; ) {
    while (*p==' ') p++;
    for (i=0; *p && *p!=' ' && i<63; p++) w[i++] = *p;
    w[i] = '\0';
    if (i) cand(w,text,GA_COMP_OPTION);
  }
}

static void candtable (int kind, const char *text) {
const char *w;
int i;
  for (i=0; (w=gahelpname(kind,i))!=NULL; i++)
    cand(w,text,kind==GAHELP_CMD ? GA_COMP_COMMAND : GA_COMP_OPTION);
}

static void candfiles (const char *text) {               /* open file numbers */
struct gafile *pfi;
char w[16];
int n=0;
  for (pfi=gcmn.pfi1; pfi; pfi=pfi->pforw) { snprintf(w,sizeof(w),"%d",++n); cand(w,text,GA_COMP_FILENUM); }
}

static void canddefined (const char *text) {
struct gadefn *pdf;
  for (pdf=gcmn.pdf1; pdf; pdf=pdf->pforw) cand(pdf->abbrv,text,GA_COMP_VARIABLE);
}

static void candexpr (const char *text, int inparens) {
struct gafile *pfi;
char w[64],*name;
const char *f;
int n=0,v,i;
size_t len;
static const char *dims[] = {"x=","y=","z=","t=","e=","lon=","lat=","lev=","time=","ens=",NULL};
  for (pfi=gcmn.pfi1; pfi; pfi=pfi->pforw) {
    n++;
    for (v=0; v<pfi->vnum; v++) {
      if (pfi==gcmn.pfid) cand(pfi->pvar1[v].abbrv,text,GA_COMP_VARIABLE);
      else {
        len = strlen(pfi->pvar1[v].abbrv)+16;
        name = (char *)malloc(len);
        if (name==NULL) return;
        snprintf(name,len,"%s.%d",pfi->pvar1[v].abbrv,n);
        cand(name,text,GA_COMP_VARIABLE);
        free(name);
      }
    }
  }
  canddefined(text);
  for (i=0; (f=gahelpname(GAHELP_FUNC,i))!=NULL; i++) {
    snprintf(w,sizeof(w),"%s(",f);
    cand(w,text,GA_COMP_FUNCTION);
  }
  if (inparens) for (i=0; dims[i]; i++) cand(dims[i],text,GA_COMP_DIMENSION);
}

static int ga_candcmp(const void *a, const void *b) {
  return strcmp(((const struct ga_candidate *)a)->word,((const struct ga_candidate *)b)->word);
}

/* Cache directory names and short-lived file-type checks. Repeated Tabs use a
   sorted snapshot and a binary prefix lookup. Recheck directory metadata
   at most once every two seconds, and reread only changed directories.
   Bound retained directories with LRU eviction; relative paths are keyed
   by the current working directory. No background threads or shell hooks. */
#define GA_COMPLETION_DIRS 32
struct ga_compentry {
  char *name;
  unsigned char hint,types;
};
struct ga_compdir {
  char *path;
  struct ga_compentry *entries;
  size_t count;
  struct stat stamp;
  int valid;
  time_t checked;
  unsigned long used;
};
static struct ga_compdir compdirs[GA_COMPLETION_DIRS];
static unsigned long compclock;

static int ga_entrycmp(const void *a, const void *b) {
  return strcmp(((const struct ga_compentry *)a)->name,((const struct ga_compentry *)b)->name);
}

static void ga_dirclear(struct ga_compdir *c) {
size_t i;
  for (i=0; i<c->count; i++) free(c->entries[i].name);
  free(c->entries);
  c->entries = NULL;
  c->count = 0;
  c->valid = 0;
}

static int ga_dirstamp(const struct stat *a, const struct stat *b) {
  if (a->st_dev!=b->st_dev || a->st_ino!=b->st_ino ||
      a->st_mtime!=b->st_mtime || a->st_ctime!=b->st_ctime) return 0;
#if defined(__APPLE__)
  if (a->st_mtimespec.tv_nsec!=b->st_mtimespec.tv_nsec ||
      a->st_ctimespec.tv_nsec!=b->st_ctimespec.tv_nsec) return 0;
#elif defined(__linux__)
  if (a->st_mtim.tv_nsec!=b->st_mtim.tv_nsec ||
      a->st_ctim.tv_nsec!=b->st_ctim.tv_nsec) return 0;
#endif
  return 1;
}

static struct ga_compdir *ga_cachedir(const char *dir) {
char *path,*cwd,*absolute;
struct ga_compentry *more,*entry;
const char *setting = getenv("GA_COMPLETION_CACHE");
struct ga_compdir *c=NULL;
struct stat st;
struct dirent *e;
DIR *d;
time_t now = time(NULL);
size_t size,k,capacity=0;
int i,slot=0,cache = setting==NULL || strcmp(setting,"0");
  path = tilde_expand(dir);
  if (path==NULL) return NULL;
  if (*path!='/') {
    cwd = getcwd(NULL,0);
    if (cwd==NULL) { free(path); return NULL; }
    size = strlen(cwd)+strlen(path)+2;
    absolute = (char *)malloc(size);
    if (absolute) snprintf(absolute,size,"%s/%s",cwd,path);
    free(cwd);
    free(path);
    if (absolute==NULL) return NULL;
    path = absolute;
  }
  for (i=0; i<GA_COMPLETION_DIRS; i++) {
    if (compdirs[i].path && !strcmp(compdirs[i].path,path)) { c=compdirs+i; break; }
    if (compdirs[i].used<compdirs[slot].used) slot=i;
  }
  if (c) free(path);
  else {
    c = compdirs+slot;
    ga_dirclear(c);
    free(c->path);
    c->path = path;
    c->checked = 0;
  }
  c->used = ++compclock;
  if (cache && c->checked && now>=c->checked && now-c->checked<2) return c;
  c->checked = now;
  if (stat(c->path,&st)!=0 || !S_ISDIR(st.st_mode)) { ga_dirclear(c); return c; }
  if (cache && c->valid && ga_dirstamp(&c->stamp,&st)) {
    for (k=0; k<c->count; k++) c->entries[k].types = c->entries[k].hint;
    return c;
  }
  ga_dirclear(c);
  if ((d=opendir(c->path))==NULL) return c;
  while ((e=readdir(d))!=NULL) {
    if (!strcmp(e->d_name,".") || !strcmp(e->d_name,"..")) continue;
    if (c->count==capacity) {
      size = capacity ? capacity*2 : 64;
      more = (struct ga_compentry *)realloc(c->entries,size*sizeof(*more));
      if (more==NULL) break;
      c->entries = more;
      capacity = size;
    }
    entry = c->entries+c->count;
    if ((entry->name=strdup(e->d_name))==NULL) break;
    entry->hint = 0;
#if defined(DT_DIR) && defined(DT_UNKNOWN) && defined(DT_LNK)
    /* Use readdir's type hint where available; follow symlinks lazily.
       This avoids a stat per file just to label a large directory. */
    if (e->d_type==DT_DIR) entry->hint = 3;
    else if (e->d_type!=DT_UNKNOWN && e->d_type!=DT_LNK) entry->hint = 1;
#endif
    entry->types = entry->hint;
    c->count++;
  }
  closedir(d);
  if (c->count>1) qsort(c->entries,c->count,sizeof(*c->entries),ga_entrycmp);
  c->stamp = st;
  c->valid = 1;
  return c;
}

static size_t ga_dirprefix(const struct ga_compdir *c, const char *text) {
size_t lo=0,hi=c->count,mid;
  while (lo<hi) {
    mid = lo+(hi-lo)/2;
    if (strcmp(c->entries[mid].name,text)<0) lo=mid+1;
    else hi=mid;
  }
  return lo;
}

static unsigned char ga_entrytype(struct ga_compdir *c, size_t i, int executable) {
struct ga_compentry *entry=c->entries+i;
struct stat st;
char *name;
size_t size;
  if (!(entry->types&1) || (executable && !(entry->types&4))) {
    size = strlen(c->path)+strlen(entry->name)+2;
    name = (char *)malloc(size);
    if (name==NULL) return entry->types;
    snprintf(name,size,"%s/%s",c->path,entry->name);
    entry->types |= 1;
    if (executable) entry->types |= 4;
    if (stat(name,&st)==0) {
      if (S_ISDIR(st.st_mode)) entry->types |= 2;
      if (executable && S_ISREG(st.st_mode) && access(name,X_OK)==0) entry->types |= 8;
    }
    free(name);
  }
  return entry->types;
}

/* kind: all file names (0), scripts and directories (1), GASCRP scripts
   (2), or PATH executables (3). Filter names before touching file metadata. */
static void canddir(const char *dir, const char *prefix, const char *text, int kind) {
struct ga_compdir *c = ga_cachedir(dir);
char *word;
const char *entry;
size_t i,n=strlen(text),len,size;
unsigned char type;
int script,directory,category;
  if (c==NULL) return;
  for (i=ga_dirprefix(c,text); i<c->count; i++) {
    entry = c->entries[i].name;
    if (strncmp(entry,text,n)) break;
    if (entry[0]=='.' && text[0]!='.') continue;
    len = strlen(entry);
    script = len>3 && !strcmp(entry+len-3,".gs");
    if (kind==2 && !script) continue;
    type = ga_entrytype(c,i,kind==3);
    directory = (type&2)!=0;
    if ((kind==3 && !(type&8)) || (kind==2 && directory) ||
        (kind==1 && !script && !directory)) continue;
    category = kind==3 ? GA_COMP_COMMAND : (directory ? GA_COMP_DIRECTORY :
               (script ? GA_COMP_SCRIPT : GA_COMP_FILE));
    size = strlen(prefix)+len+2;
    word = (char *)malloc(size);
    if (word==NULL) continue;
    snprintf(word,size,"%s%s%s",prefix,entry,directory ? "/" : "");
    cand(word,"",category);
    free(word);
  }
}

static void candscripts(const char *text) {
char *path,*dir;
  if (strchr(text,'/')) return;
  path = getenv("GASCRP");
  while ((dir=gsdirnxt(&path))!=NULL) {
    canddir(dir,"",text,2);
    free(dir);
  }
}

static void candpathkind(const char *text, int scripts) {
const char *base = strrchr(text,'/');
char *dir;
size_t n;
  if (base) {
    n = base-text+1;
    dir = (char *)malloc(n+1);
    if (dir==NULL) return;
    memcpy(dir,text,n);
    dir[n] = '\0';
    canddir(dir,dir,base+1,scripts);
    free(dir);
  }
  else canddir(".","",text,scripts);
  rl_filename_completion_desired = 1;
}

static void candpaths(const char *text) {
  candpathkind(text,0);
}

static void candscriptpaths(const char *text) {
  candscripts(text);
  candpathkind(text,1);
}

static void candshellcommands(const char *text) {
char *path,*dir,*next;
  if (strchr(text,'/')) return;
  path = getenv("PATH");
  if (path==NULL || (path=strdup(path))==NULL) return;
  for (dir=path; dir; dir=next) {
    next = strchr(dir,':');
    if (next) *next++ = '\0';
    canddir(*dir ? dir : ".","",text,3);
  }
  free(path);
}

static int ga_shell_start(void) {
int i=0;
  while (isspace((unsigned char)rl_line_buffer[i])) i++;
  return rl_line_buffer[i]=='!' ? i+1 : 0;
}


static char *ga_completion_generator(const char *text, int state) {
static int index;
  (void)text;
  if (!state) index = 0;
  /* Readline owns these copies. Keep our names/types for repeated listing. */
  if (index<ncand) return strdup(cands[index++].word);
  return NULL;
}

static unsigned int ga_matchkind(const char *word) {
int lo=0,hi=ncand,mid,cmp;
  while (lo<hi) {
    mid = lo+(hi-lo)/2;
    cmp = strcmp(cands[mid].word,word);
    if (!cmp) return cands[mid].kinds;
    if (cmp<0) lo=mid+1;
    else hi=mid;
  }
  return 1U<<(rl_filename_completion_desired ? GA_COMP_FILE : GA_COMP_OPTION);
}

/* Measure/print a display name without allowing control bytes in a file
   name to affect the terminal. Keep matching and inserted text unchanged. */
static int ga_comptext(const char *text, int print) {
mbstate_t state;
wchar_t wc;
size_t n,left=strlen(text);
int width=0,w;
unsigned char ch;
  memset(&state,0,sizeof(state));
  while (left) {
    ch = (unsigned char)*text;
    if (ch<32 || ch==127) {
      if (print) { fputc('^',rl_outstream); fputc(ch==127 ? '?' : ch+64,rl_outstream); }
      width += 2;
      n = 1;
      memset(&state,0,sizeof(state));
    }
    else {
      n = mbrtowc(&wc,text,left,&state);
      if (n==(size_t)-1 || n==(size_t)-2) {
        if (print) fprintf(rl_outstream,"\\x%02x",ch);
        width += 4;
        n = 1;
        memset(&state,0,sizeof(state));
      }
      else if (!n) break;
      else {
        w = wcwidth(wc);
        if (print) {
          if (w<0) fputc('?',rl_outstream);
          else fwrite(text,1,n,rl_outstream);
        }
        width += w<0 ? 1 : w;
      }
    }
    text += n;
    left -= n;
  }
  return width;
}

static const char *ga_compname(const char *word, int kind) {
const char *end,*name;
  if (kind!=GA_COMP_SCRIPT && kind!=GA_COMP_DIRECTORY && kind!=GA_COMP_FILE) return word;
  end = word+strlen(word);
  while (end>word && end[-1]=='/') end--;
  name = end;
  while (name>word && name[-1]!='/') name--;
  return name;
}

/* A single pager budget spans all categories, without adding blank lines
   between them. Respect Readline's page-completions setting. */
static int ga_comppage(int *lines, int height) {
int key;
const char *setting=rl_variable_value("page-completions");
  if (*lines<height || (setting && !strcmp(setting,"off"))) return 1;
  fputs(gatxtc(NULL),rl_outstream);
  fputs("--More--",rl_outstream);
  fflush(rl_outstream);
  for (;;) {
    key = rl_read_key();
    if (key==' ' || key=='y' || key=='Y' || key=='\n' || key=='\r' ||
        key=='q' || key=='Q' || key=='n' || key=='N' || key==EOF || key==7) break;
    rl_ding();
  }
  fputs("\r        \r",rl_outstream);
  if (key=='q' || key=='Q' || key=='n' || key=='N' || key==EOF || key==7) return 0;
  *lines = key=='\n' || key=='\r' ? height-1 : 0;
  return 1;
}

/* All matching candidates are shown in compact, colored groups, without
   headings, a summary footer, or blank lines between categories. */
static void ga_display_matches(char **matches, int count, int longest) {
static char *colors[] = {"green","magenta","blue",NULL,
  "green","magenta","blue","blue","cyan"};
const char **group;
unsigned int *kinds;
int kind,i,n,max,width,key,rows,columns,ncols,nrows,row,col,index,pad,more;
int lines=0,stop=0,counts[GA_COMP_KINDS] = {0};
  rl_crlf();
  if (rl_completion_query_items>0 && count>=rl_completion_query_items) {
    fprintf(rl_outstream,"Display all %d possibilities by type? (y or n)",count);
    fflush(rl_outstream);
    key = rl_read_key();
    rl_crlf();
    if (key!='y' && key!='Y' && key!=' ') {
      rl_on_new_line();
      rl_forced_update_display();
      return;
    }
  }
  group = (const char **)malloc(count*sizeof(*group));
  kinds = (unsigned int *)malloc((count+1)*sizeof(*kinds));
  if (group==NULL || kinds==NULL) {
    free(group);
    free(kinds);
    rl_display_match_list(matches,count,longest);
  }
  else {
    rl_get_screen_size(&rows,&columns);
    if (rows<4) rows=24;
    if (columns<2) columns=80;
    for (i=1; i<=count; i++) {
      kinds[i] = ga_matchkind(matches[i]);
      for (kind=0; kind<GA_COMP_KINDS; kind++) if (kinds[i]&(1U<<kind)) counts[kind]++;
    }
    for (kind=0; kind<GA_COMP_KINDS && !stop; kind++) {
      n = max = 0;
      for (i=1; i<=count; i++) if (kinds[i]&(1U<<kind)) {
        group[n] = ga_compname(matches[i],kind);
        width = ga_comptext(group[n++],0);
        if (width>max) max=width;
      }
      if (!n) continue;
      ncols = (columns-1)/(max+2);
      if (ncols<1) ncols=1;
      if (ncols>n) ncols=n;
      nrows = (n+ncols-1)/ncols;
      for (row=0; row<nrows; row++) {
        fputs(gatxtc(colors[kind]),rl_outstream);
        for (col=0; col<ncols; col++) {
          index = row+col*nrows;
          if (index>=n) break;
          width = ga_comptext(group[index],1);
          if (row+(col+1)*nrows<n)
            for (pad=width; pad<max+2; pad++) fputc(' ',rl_outstream);
        }
        rl_crlf();
        lines += ncols==1 ? 1+(width ? (width-1)/columns : 0) : 1;
        more = row+1<nrows;
        for (i=kind+1; !more && i<GA_COMP_KINDS; i++) more = counts[i]!=0;
        if (more && !ga_comppage(&lines,rows-3)) { stop=1; break; }
      }
      fputs(gatxtc(NULL),rl_outstream);
    }
    free(group);
    free(kinds);
  }
  fflush(rl_outstream);
  rl_on_new_line();
  rl_forced_update_display();
}

static int ga_tab_complete(int count, int key) {
  (void)count;
  (void)key;
  /* Insert the common prefix and immediately list every ambiguous match. */
  return rl_complete_internal('!');
}

/* The words of the line before the cursor, in lower case: how many there
   are, and the first two. */

static int lineargs (int start, char *w1, char *w2, size_t n) {
int i=0,k=0,args=0;
size_t j;
char *w;
  w1[0] = w2[0] = '\0';
  while (i<start) {
    while (i<start && isspace((unsigned char)rl_line_buffer[i])) i++;
    if (i>=start) break;
    w = args==0 ? w1 : (args==1 ? w2 : NULL);
    for (j=0; i<start && !isspace((unsigned char)rl_line_buffer[i]); i++, j++)
      if (w && j<n-1) w[j] = tolower((unsigned char)rl_line_buffer[i]);
    if (w) w[j<n-1 ? j : n-1] = '\0';
    args++;
    k = i;
  }
  (void)k;
  return args;
}

static int ga_knowncommand(const char *word) {
const char *name;
int i;
  for (i=0; (name=gahelpname(GAHELP_CMD,i))!=NULL; i++)
    if (!strcmp(name,word)) return 1;
  return 0;
}

static int ga_isexpr (const char *w1) {
const char *p=rl_line_buffer;
  if (!strcmp(w1,"d") || !strcmp(w1,"display") || !strcmp(w1,"define")) return 1;
  while (isspace((unsigned char)*p)) p++;
  if (!isalpha((unsigned char)*p)) return 0;
  while (isalnum((unsigned char)*p) || *p=='_') p++;
  while (isspace((unsigned char)*p)) p++;
  return *p=='=';
}

/* Inside an expression, a name ends at an operator or a parenthesis; in
   commands, only at a space, so that file names and -options stay whole. */

static char *ga_wordbreaks(void) {
char w1[32],w2[32];
  if (ga_shell_start()) return (char *)" \t\n!|&;<>";
  lineargs(rl_point,w1,w2,sizeof(w1));
  if (ga_isexpr(w1)) return (char *)" \t\n,;()=+-*/<>^|&\"'";
  return (char *)" \t\n";
}

static const char *filecmds[] = {"open","sdfopen","xdfopen","bpopen","csopen","exec","gxprint","printim",
                                 "print","outxwd","wi",NULL};

static char **ga_attempted_completion(const char *text, int start, int end) {
char w1[32],w2[32];
const char *words,**f;
int args,depth,i,j,shell,command;
unsigned int kinds=0;
  (void)end;

  for (i=0; i<ncand; i++) free(cands[i].word);
  ncand = 0;
  rl_attempted_completion_over = 1;
  rl_filename_completion_desired = 0;
  rl_completion_append_character = ' ';
  args = lineargs(start,w1,w2,sizeof(w1));

  shell = ga_shell_start();
  if (shell) {
    command = 1;
    for (i=shell; i<start; i++) {
      if (strchr("|&;",rl_line_buffer[i])) command = 1;
      else if (!isspace((unsigned char)rl_line_buffer[i])) command = 0;
    }
    if (command) {
      candshellcommands(text);
    }
    candpaths(text);
  }
  else if (args==0) {
    if (*text) {
      candtable(GAHELP_CMD,text);
      if (gcmn.impcmd) candscripts(text);
    }
    candpaths(text);
  }
  else if (ga_isexpr(w1)) {
    for (depth=0, i=0; i<start; i++) {
      if (rl_line_buffer[i]=='(') depth++;
      else if (rl_line_buffer[i]==')' && depth>0) depth--;
    }
    if (!strcmp(w1,"define") && args==1) {             /* the new name */
      rl_attempted_completion_over = 1;
      return NULL;
    }
    candexpr(text,depth>0);
    rl_completion_append_character = '\0';
  }
  else if (!strcmp(w1,"set")) {
    if (args==1) candtable(GAHELP_SET,text);
    else if (!strcmp(w2,"dfile")) candfiles(text);
    else {
      words = gahelpwords(GAHELP_SET,w2);
      if (words && (text[0]=='-' || words[0]!='-')) candwords(words,text);
      else if (!strcmp(w2,"sdfwrite") || !strcmp(w2,"fwrite") || !strcmp(w2,"geotiff") ||
               !strcmp(w2,"kml") || !strcmp(w2,"shp") || !strcmp(w2,"imprun")) candpaths(text);
    }
  }
  else if (!strcmp(w1,"q") || !strcmp(w1,"query")) {
    if (args==1) candtable(GAHELP_QUERY,text);
    else if (!strcmp(w2,"file") || !strcmp(w2,"ctlinfo") || !strcmp(w2,"attr") || !strcmp(w2,"cache"))
      candfiles(text);
    else if (!strcmp(w2,"define") || !strcmp(w2,"defval")) canddefined(text);
    else if (!strcmp(w2,"dbf") || !strcmp(w2,"shp")) candpaths(text);
    else candwords(gahelpwords(GAHELP_QUERY,w2),text);
  }
  else if (!strcmp(w1,"draw")) {
    if (args==1) candtable(GAHELP_DRAW,text);
    else if (!strcmp(w2,"shp")) candpaths(text);
  }
  else if (!strcmp(w1,"run")) {
    if (args==1) candscriptpaths(text);
    else candpaths(text);
  }
  else if (!strcmp(w1,"help")) {
    if (args==1) {
      for (i=GAHELP_CMD; i<=GAHELP_LANG; i++) candtable(i,text);
      candwords(gahelpwords(GAHELP_CMD,w1),text);
      candscriptpaths(text);
    }
    else if (args==2) {
      if (!strcmp(w2,"set")) candtable(GAHELP_SET,text);
      else if (!strcmp(w2,"q") || !strcmp(w2,"query")) candtable(GAHELP_QUERY,text);
      else if (!strcmp(w2,"draw")) candtable(GAHELP_DRAW,text);
    }
  }
  else if (!strcmp(w1,"close")) candfiles(text);
  else if (!strcmp(w1,"undefine") || !strcmp(w1,"sdfwrite")) canddefined(text);
  else if (!strcmp(w1,"modify")) {
    if (args==1) canddefined(text);
    else candwords("seasonal diurnal",text);
  }
  else if (!strcmp(w1,"enable") && args>1) candpaths(text);
  else {
    for (f=filecmds; *f && strcmp(*f,w1); f++) ;
    if (*f) candpaths(text);
    else if (!ga_knowncommand(w1)) candpaths(text);
    else if (args==1) candwords(gahelpwords(GAHELP_CMD,w1),text);

  }
  rl_attempted_completion_over = 1;
  if (ncand==0) return NULL;
  /* Deduplicate once, after sorting, rather than comparing every name
     with every preceding candidate in a large directory. clear and
     clear.gs remain distinct choices; duplicate GASCRP names do not. */
  qsort(cands,ncand,sizeof(*cands),ga_candcmp);
  for (i=1,j=1; i<ncand; i++) {
    if (!strcmp(cands[j-1].word,cands[i].word)) {
      cands[j-1].kinds |= cands[i].kinds;
      free(cands[i].word);
    }
    else cands[j++] = cands[i];
  }
  ncand = j;
  for (i=0; i<ncand; i++) kinds |= cands[i].kinds;
  if (kinds & ~((1U<<GA_COMP_SCRIPT)|(1U<<GA_COMP_DIRECTORY)|(1U<<GA_COMP_FILE)))
    rl_filename_completion_desired = 0;
  if (ncand==1 && (cands[0].kinds&(1U<<GA_COMP_DIRECTORY)))
    rl_completion_append_character = '\0';
  return rl_completion_matches(text,ga_completion_generator);
}

/* Prefix recall reads history entries without making them editable history
   lines. Readline 8.3's native prefix search uses ordinary history navigation,
   which can save an edited match over an earlier command on the next search.
   Keep a separate search position and copy matches through public text/undo
   APIs; the ordinary history cursor and its undo ownership remain Readline's.
   Retain the complete draft, including text after the prefix boundary. */
static char *ga_history_draft;
static int ga_history_point, ga_history_mark, ga_history_restart, ga_history_pos;
static int ga_history_backward(int, int);
static int ga_history_forward(int, int);

static int ga_history_browse(int count, int key, int direction) {
char *draft;
const char *previous;
HIST_ENTRY **entries;
int continuing, pos, found=-1;
  if (count==0) return 0;
  if (count==INT_MIN) return rl_ding();
  if (count<0) { count=-count; direction=-direction; }
  continuing=ga_history_draft && !ga_history_restart &&
    (rl_last_func==ga_history_backward || rl_last_func==ga_history_forward);
  if (!continuing) {
    draft=rl_copy_text(0,rl_end);
    if (!draft) return rl_ding();
    free(ga_history_draft);
    ga_history_draft=draft;
    ga_history_point=rl_point;
    ga_history_mark=rl_mark;
    ga_history_restart=0;
    ga_history_pos=where_history();
  }
  /* No prefix: retain normal history navigation, including duplicates and
     Ctrl-P/Ctrl-N interoperability, throughout this run of arrow presses. */
  if (ga_history_point==0)
    return direction<0 ? rl_get_previous_history(count,key) : rl_get_next_history(count,key);
  entries=history_list();
  pos=ga_history_pos;
  previous=entries && continuing && pos>=0 && pos<history_length ? entries[pos]->line:NULL;
  while (entries && count>0) {
    pos+=direction;
    if (pos<0 || pos>=history_length) break;
    if (strncmp(entries[pos]->line,ga_history_draft,(size_t)ga_history_point)) continue;
    if (previous && !strcmp(entries[pos]->line,previous)) continue;
    found=pos;
    previous=entries[pos]->line;
    count--;
  }
  if (found>=0) {
    ga_history_pos=found;
    rl_begin_undo_group();
    rl_delete_text(0,rl_end);
    rl_point=0;
    rl_insert_text(entries[found]->line);
    rl_end_undo_group();
    rl_point=ga_history_point;
    rl_mark=rl_end;
    return 0;
  }
  if (direction>0) {
    rl_begin_undo_group();
    rl_delete_text(0,rl_end);
    rl_point=0;
    rl_insert_text(ga_history_draft);
    rl_end_undo_group();
    rl_point=ga_history_point;
    rl_mark=ga_history_mark;
    using_history();
    ga_history_restart=1;
  }
  return rl_ding();
}

static int ga_history_backward(int count, int key) {
  return ga_history_browse(count,key,-1);
}

static int ga_history_forward(int count, int key) {
  return ga_history_browse(count,key,1);
}

static void ga_readline_init(void) {
static const char *maps[] = {"emacs-standard","vi-insert",NULL};
static const char *up[] = {"\033[A","\033OA",NULL};
static const char *down[] = {"\033[B","\033OB",NULL};
Keymap map;
rl_command_func_t *binding;
const char *configured;
char *user_init;
int i,j,type;
  rl_readline_name = "opengrads";
  rl_add_defun("opengrads-complete",ga_tab_complete,-1);
  rl_add_defun("opengrads-history-backward",ga_history_backward,-1);
  rl_add_defun("opengrads-history-forward",ga_history_forward,-1);
  rl_initialize();
  /* System inputrc files often explicitly install ordinary history arrows.
     Apply application defaults after that fallback, then reapply only the
     user's selected inputrc so an explicit personal override still wins. */
  if (isatty(STDIN_FILENO) && isatty(STDOUT_FILENO)) {
    for (i=0; maps[i]; i++) {
      map=rl_get_keymap_by_name(maps[i]);
      if (!map) continue;
      for (j=0; up[j]; j++) {
        type=ISFUNC;
        binding=rl_function_of_keyseq(up[j],map,&type);
        if (type==ISFUNC && (!binding || binding==rl_get_previous_history || binding==rl_history_search_backward))
          rl_bind_keyseq_in_map(up[j],ga_history_backward,map);
        type=ISFUNC;
        binding=rl_function_of_keyseq(down[j],map,&type);
        if (type==ISFUNC && (!binding || binding==rl_get_next_history || binding==rl_history_search_forward))
          rl_bind_keyseq_in_map(down[j],ga_history_forward,map);
      }
    }
    configured=getenv("INPUTRC");
    user_init=tilde_expand(configured && *configured ? configured : "~/.inputrc");
    if (user_init && access(user_init,R_OK)==0) rl_read_init_file(user_init);
    free(user_init);
  }
  rl_attempted_completion_function = ga_attempted_completion;
  rl_completion_word_break_hook = ga_wordbreaks;
  rl_completion_display_matches_hook = ga_display_matches;
  /* Read inputrc first and replace only the ordinary completion binding.
     Explicit user bindings such as menu-complete remain intact. */
  for (i=0; maps[i]; i++) {
    map = rl_get_keymap_by_name(maps[i]);
    if (map==NULL) continue;
    binding = rl_function_of_keyseq("\t",map,&type);
    if (binding==rl_complete && type==ISFUNC) rl_bind_key_in_map('\t',ga_tab_complete,map);
  }
}

/* write command history to log file */
void write_command_log(char *logfile) {
   char QuitLabel[60];
   char *last;
   HIST_ENTRY **entries,*entry;
   int status;
   time_t thetime;
   struct tm *ltime;
   if (logfile==NULL) return;
   if ((thetime=time(NULL))!=0) {  
      ltime=localtime(&thetime);
      strftime(QuitLabel,59,"quit # (End of session: %d%h%Y, %T)",ltime);
      /* Only replace an actual trailing quit command. The history cursor
         can still be at zero after -c quit; removing at that position
         would delete the first command loaded from the previous session. */
      entries = history_list();
      if (history_length>0 && entries) {
        last = entries[history_length-1]->line;
        if (!strncmp(last,"quit",4)) {
          last += 4;
          while (isspace((unsigned char)*last)) last++;
          if (!*last) {
            entry = remove_history(history_length-1);
            if (entry) free_history_entry(entry);
          }
        }
      }
      add_history(QuitLabel);
   }
   /* Add what was typed here to the file, rather than put this session's
      history in its place: another GrADS may have ended meanwhile. The next
      start cuts the file to its last 256 lines. */
   status = ENOENT;
   if (history_length>=ga_history_loaded)
     status = append_history(history_length-ga_history_loaded,logfile);
   if (status) status = write_history(logfile);   /* no file yet, or the history was cleared */
   if (status) fprintf(stderr,"Could not save command history to %s: %s\n",logfile,strerror(status));
   return;
}
#endif

/* output command line options */

void command_line_help (void) {
  printf("\nCommand line options for GrADS version " GRADS_VERSION ": \n\n");
  printf("    -help       Prints out this help message \n");
  printf("    -a ratio    Sets the aspect ratio of the real page \n");
  printf("    -b          Enables batch mode (graphics window is not opened) \n");
  printf("    -c cmd      Executes the command 'cmd' after startup \n");
  printf("    -C N        Enables colorization of text with color scheme N (default scheme is 0)\n");
  printf("    -d name     Name of the graphics display package, given in 'gxdisplay' entry of UDPT\n");
  printf("    -E          Disables command line editing \n");
  printf("    -g WxH+X+Y  Sets size of graphics window \n");
  printf("    -H fname    Enables command line logging to file 'fname' (default fname is $HOME/.grads.log) \n");
  printf("    -h name     Name of the graphics hardcopy printing package, given in 'gxprint' entry of UDPT\n");
  printf("    -l          Starts in landscape mode with real page size 11 x 8.5 \n");
  printf("    -j N        Uses N worker threads for accelerated calculations (default 4)\n");
  printf("    -p          Starts in portrait mode with real page size 8.5 x 11 \n");
  printf("    -m NNN      Sets metafile buffer size to NNN (must be an integer) \n");
  printf("    -u          Unbuffers stdout/stderr, disables command line editing \n");
  printf("    -x          Causes GrADS to automatically quit after executing supplied command (used with -c) \n");
  printf("\n    Options that do not require arguments may be concatenated \n");
  printf("\nExamples:\n");
  printf("   grads -pb \n");
  printf("   grads -lbxc \"myscript.gs\" \n");
  printf("   grads -Ca 1.7778 \n");
  printf("   grads -C 2 -a 1.7778 \n");
  printf("   grads -pHm 5000000 -g 1100x850+70+0 \n");
  printf("   grads -pH mysession.log -m 5000000 -g 1100x850+70+0 \n\n");
}
 
/* For CPU time limit signal */
void gasigcpu(gaint i) {  
  exit(1) ;
}

/* Routine to read the user defined plug-in table(s)
   and build link list of plug-in definition blocks.
   The table file name is pointed to by the GAUDPT environment variable 
   and/or a file called "udpt" in the GADDIR directory */

void gaudpdef (void) {
struct gaupb *upb, *oupb=NULL;
char *cname=NULL;
FILE *cfile;
char *ch,ptype[16],rec[2000];
gaint i,sz,pass,line,err;
char newname[4096];
gaint len;

  /* Make two passes:
     1. Read user specified plug-in table (in GAUDPT), 
     2. Read system plug-in table (in GADDIR) */
  pass = 0;
  while (pass<2) {
    if (pass==0) {
      /* check if user has set the GAUDPT environment variable */
      cname = getenv("GAUDPT");
      if (cname==NULL) {
        pass++;
        continue;
      }
      cfile = fopen(cname,"r");
      if (cfile==NULL) {
        pass++;
        continue;
      }
    }
    /* check for a file called "udpt" in the GADDIR directory */
    else {
      cname = gxgnam("udpt");
      cfile = fopen(cname,"r");
      if (cfile==NULL) {
	break;
      }
    }
    
    /* Read the file. */
    line=0;
    while (1) {
      /* Read a record from the file */
      ch = fgets(rec,2000,cfile);
      if (ch==NULL) break;
      ch = rec;
      line++;
      err=0;
      if (*ch=='*' || *ch=='#') continue;            /* Check if this is a comment field */
      /* allocate memory */
      upb = (struct gaupb *)malloc(sizeof(struct gaupb));
      if (upb==NULL) goto memerr;
      while (*ch==' ') ch++;                                 /* move past leading blanks */

      /* parse the plug-in type keyword*/
      i = 0;
      while (*ch!=' ' && *ch!='\0' && *ch!='\n') {
        if (i<15) {
          ptype[i] = *ch;
          i++;
        }
        ch++;
      }
      ptype[i] = '\0';
      lowcas(ptype);                               
      upb->type=0;
      if (!strncmp(ptype,"function",8))  upb->type=1; 
      /* if (!strncmp(ptype,"defop",5))     upb->type=2; */
      if (!strncmp(ptype,"gxdisplay",9)) upb->type=3; 
      if (!strncmp(ptype,"gxprint",7))   upb->type=4; 
      if (upb->type==0) { err=1; goto fmterr; }
      while (*ch==' ') ch++;                          /* move past any in-between blanks */

      /* parse the plug-in name, must be 15 characters or less */
      upb->name[0] = '\0';
      i = 0;
      while (*ch!=' ' && *ch!='\0' && *ch!='\n') {
        if (i<15) {
          upb->name[i] = *ch;
          i++;
        }
        ch++;
      }
      upb->name[i] = '\0';
      if (i==0) { err=2; goto fmterr; }
      if (upb->type<=2) lowcas(upb->name);    /* gaexpr needs functions to be lower case */
      while (*ch==' ') ch++;                          /* move past any in-between blanks */


      /* check for the shared object filename */
      sz = 0;
      while (*(ch+sz)!=' '&&*(ch+sz)!='\n'&&*(ch+sz)!='\0') sz++;   /* no spaces allowed */
      if (sz==0) { err=3; goto fmterr; }

    fmterr:
      if (err) {
	printf("Warning: Format error in line %d of %s\n",line,cname);
	if (err==1) printf("  Plug-in type must be either 'function', 'gxdisplay', or 'gxprint'\n");
	if (err==2) printf("  Plug-in name and shared object filename are missing\n"); 
	if (err==3) printf("  Shared object filename is missing\n"); 
        printf("  This record will be ignored\n");
	if (upb!=NULL) free(upb);
	continue;
      }
      
      /* look for ^ or $ at beginning of the shared object filename */
      if (*ch=='^' || *ch=='$') 
        fnmexp (newname,sizeof(newname),ch,cname);
      else
        getwrd (newname,ch,sizeof(newname)-1);
      len = strlen(newname);

      /* allocate memory for shared object filename, copy it */
      upb->fname = NULL;
      upb->fname = (char *)malloc(len+2);
      if (upb->fname==NULL) { free(upb); goto memerr; }
      for (i=0; i<len; i++) upb->fname[i] = newname[i];
      upb->fname[len] = '\0';

      for (i=0; i<sz; i++) ch++;          /* move past the shared object file name */
      while (*ch==' ') ch++;              /* move past any in-between blanks */

      if (upb->type<=2) {
      /* Look for an optional alias that is the actual function name 
	 in the plug-in source code, which may not meet the requirements 
	 for GrADS function names. The alias size is hardcoded
	 to be no more than 512 characters (that ought to be big enough) */
	upb->alias[0] = '\0';
	i = 0;
	while (*ch!=' ' && *ch!='\0' && *ch!='\n') {
	  if (i<512) {
	    upb->alias[i] = *ch;
	    i++;
	  }
	  ch++;
	}
	upb->alias[i] = '\0';
	
	if (i==0) {
	  /* user did not provide an alias, so we'll just copy the name */
	  for (i=0; i<16; i++) upb->alias[i] = upb->name[i];
	}
      }

      /* Add this entry to the chain */
      upb->pfunc = NULL;
      upb->upb = NULL;
      if (upba==NULL) upba = upb;
      else oupb->upb = upb;
      oupb = upb;
    } /* matches while(1) */

    fclose (cfile);
    if (pass>0 && cname!=NULL) gree(cname,"f306");
    pass++;
  } /* matches while (pass<2) */

  return;

memerr:
  printf("Memory allocation error when parsing user defined plug-in table\n");
  return;
}


/* Search the contents of the chain of upb structures
   If the name and type match, return the pointer to the fname.
   Display and print plug-ins (types 3 and 4) match whatever the case,
   so that -d x11 finds X11. */
char * gaqupb (char *name, gaint type) {
struct gaupb *upb;
char *a,*b;
  upb = upba;
  while (upb) {
    if (upb->type==type) {
      if (type<3) {
        if (cmpwrd(upb->name,name)) return (upb->fname);
      } else {
        a = upb->name;
        b = name;
        while (*a && *a!=' ' && *b && *b!=' ' &&
               tolower((unsigned char)*a)==tolower((unsigned char)*b)) { a++; b++; }
        if ((*a=='\0' || *a==' ') && (*b=='\0' || *b==' ')) return (upb->fname);
      }
    }
    upb = upb->upb;
  }
  return (NULL);
}
