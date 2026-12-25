/* What a picture is made of, as numbers. Added in 2026. GPLv2; see COPYING.

   A printing plug-in: with it, gxprint NAME.svg writes no picture but a text
   that has a line for each color and what was drawn in it.

     line COLOR WIDTH LENGTH X Y   its lines: how long, and where their middle is
     fill COLOR AREA X Y           its filled areas, in square inches
     seen COLOR DOTS X Y           what is visible of it in the end, in dots of 1/50 inch
     rgb COLOR R G B A             what it looks like, if it is not one of the first sixteen

   These numbers depend neither on Cairo and its fonts nor on the computer, and
   it does not matter in how many pieces something is drawn. OpenGrADS
   2.2.1.oga.1 loads this plug-in too, so that its pictures can be compared
   with those of this program (compare.py). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "gatypes.h"
#include "gx.h"

#define DOTS 50.0                  /* per inch */
#define SHIFT 0.1234567            /* keeps the middles of dots off round numbers */
#define MAXDOTS 2000

void gxhdrw (gaint, gaint);        /* of the program: draws the picture again, with what is below */
void gxpclip (gadouble, gadouble, gadouble, gadouble);

struct kind {
  gaint fill,color,width;
  double size,x,y;
};
static struct kind *kinds;
static gaint nkinds,skinds,nowkind;
static short *dots;                /* the color of each, -32768 for none */
static gaint nx,ny;
static double page[2]={11.0,8.5};
static double clip[4];             /* xlo, xhi, ylo, yhi */
static double px,py;               /* where the pen is */
static gaint color,width,inside;   /* inside: a polygon is being given, point by point */

/* Add to what this color has: something this large, its middle being here */

static void add (gaint fill, double size, double x, double y) {
struct kind *k;
gaint i,w;
  w = fill ? 0 : width;
  if (size<=0.0) return;
  k = kinds+nowkind;
  if (nowkind>=nkinds || k->fill!=fill || k->color!=color || k->width!=w) {
    for (i=0; i<nkinds; i++) {
      k = kinds+i;
      if (k->fill==fill && k->color==color && k->width==w) break;
    }
    if (i==nkinds) {
      if (nkinds==skinds) {
        skinds += 256;
        kinds = (struct kind *)realloc(kinds,skinds*sizeof(struct kind));
        if (kinds==NULL) { printf("drawn: no memory\n"); exit(1); }
      }
      k = kinds+nkinds++;
      memset(k,0,sizeof(struct kind));
      k->fill = fill;
      k->color = color;
      k->width = w;
    }
    nowkind = i;
  }
  k->size += size;
  k->x += size*x;
  k->y += size*y;
}

static void dot (double x, double y) {
gaint i,j;
  i = (gaint)floor(x*DOTS+SHIFT);
  j = (gaint)floor(y*DOTS+SHIFT);
  if (i>=0 && j>=0 && i<nx && j<ny) dots[j*nx+i] = (short)color;
}

/* The part of the line that is within the clipping area. Returns 0 if none is. */

static gaint within (double *x1, double *y1, double *x2, double *y2) {
double p[4],q[4],a=0.0,b=1.0,dx,dy,r;
gaint i;
  dx = *x2-*x1;
  dy = *y2-*y1;
  p[0] = -dx;  q[0] = *x1-clip[0];
  p[1] = dx;   q[1] = clip[1]-*x1;
  p[2] = -dy;  q[2] = *y1-clip[2];
  p[3] = dy;   q[3] = clip[3]-*y1;
  for (i=0; i<4; i++) {
    if (p[i]==0.0) {
      if (q[i]<0.0) return (0);
      continue;
    }
    r = q[i]/p[i];
    if (p[i]<0.0) { if (r>a) a = r; }
    else if (r<b) b = r;
  }
  if (a>b) return (0);
  *x2 = *x1+b*dx;
  *y2 = *y1+b*dy;
  *x1 += a*dx;
  *y1 += a*dy;
  return (1);
}

static void line (double x1, double y1, double x2, double y2) {
gaint i,n;
  if (!within(&x1,&y1,&x2,&y2)) return;
  add (0,hypot(x2-x1,y2-y1),(x1+x2)/2.0,(y1+y2)/2.0);
  n = (gaint)(DOTS*(fabs(x2-x1)>fabs(y2-y1) ? fabs(x2-x1) : fabs(y2-y1)))+1;
  for (i=0; i<=n; i++) dot (x1+(x2-x1)*i/n,y1+(y2-y1)*i/n);
}

/* What is left of a polygon on one side of a border of the clipping area */

static gaint cut (const double *in, gaint n, double *out, gaint axis, double at, double side) {
const double *a,*b;
double da,db;
gaint i,m=0;
  for (i=0; i<n; i++) {
    a = in+2*i;
    b = in+2*((i+1)%n);
    da = side*(a[axis]-at);
    db = side*(b[axis]-at);
    if (da>=0.0) { out[2*m] = a[0]; out[2*m+1] = a[1]; m++; }
    if ((da>=0.0) != (db>=0.0)) {
      out[2*m] = a[0]+(b[0]-a[0])*da/(da-db);
      out[2*m+1] = a[1]+(b[1]-a[1])*da/(da-db);
      m++;
    }
  }
  return (m);
}

struct crossing { double x; gaint up; };

static int bycrossing (const void *a, const void *b) {
double d;
  d = ((const struct crossing *)a)->x - ((const struct crossing *)b)->x;
  return (d<0.0 ? -1 : d>0.0);
}

static void polygon (const double *xy, gaint n) {
double *a,*b,*t,area=0.0,cx=0.0,cy=0.0,w,y,ylo,yhi;
struct crossing *c;
gaint i,j,k,l,m,side,wind;

  if (n<3) return;
  a = (double *)malloc((n*32+64)*sizeof(double));         /* each border can add a point per side */
  b = (double *)malloc((n*32+64)*sizeof(double));
  c = (struct crossing *)malloc((n*16+32)*sizeof(struct crossing));
  if (a==NULL || b==NULL || c==NULL) { printf("drawn: no memory\n"); exit(1); }
  memcpy(a,xy,2*n*sizeof(double));
  for (side=0; side<4 && n>0; side++) {
    n = cut(a,n,b,side/2,clip[side],side%2 ? -1.0 : 1.0);
    t = a; a = b; b = t;
  }
  if (n>=3) {
    ylo = yhi = a[1];
    for (i=0; i<n; i++) {
      j = (i+1)%n;
      w = (a[2*i]-a[0])*(a[2*j+1]-a[1]) - (a[2*j]-a[0])*(a[2*i+1]-a[1]);
      area += w;
      cx += w*(a[0]+a[2*i]+a[2*j]);
      cy += w*(a[1]+a[2*i+1]+a[2*j+1]);
      if (a[2*i+1]<ylo) ylo = a[2*i+1];
      if (a[2*i+1]>yhi) yhi = a[2*i+1];
    }
    if (area!=0.0) add (1,fabs(area)/2.0,cx/(3.0*area),cy/(3.0*area));
    for (l=(gaint)floor(ylo*DOTS)-1; l<=yhi*DOTS+1; l++) {
      if (l<0 || l>=ny) continue;
      y = (l+0.5-SHIFT)/DOTS;
      for (i=m=0; i<n; i++) {
        j = (i+1)%n;
        if ((a[2*i+1]<=y) == (a[2*j+1]<=y)) continue;
        c[m].x = a[2*i]+(a[2*j]-a[2*i])*(y-a[2*i+1])/(a[2*j+1]-a[2*i+1]);
        c[m++].up = a[2*i+1]<=y ? 1 : -1;
      }
      qsort(c,m,sizeof(struct crossing),bycrossing);
      for (i=wind=0; i+1<m; i++) {
        wind += c[i].up;
        if (wind==0) continue;
        for (k=(gaint)ceil(c[i].x*DOTS-0.5+SHIFT); (k+0.5-SHIFT)/DOTS<c[i+1].x; k++)
          if (k>=0 && k<nx) dots[l*nx+k] = (short)color;
      }
    }
  }
  free(a);
  free(b);
  free(c);
}

static int bykind (const void *a, const void *b) {
const struct kind *p=(const struct kind *)a,*q=(const struct kind *)b;
  if (p->fill!=q->fill) return (p->fill-q->fill);
  if (p->color!=q->color) return (p->color-q->color);
  return (p->width-q->width);
}

/* What the program calls */

void gxpcfg (void) { printf(" drawn"); }
gaint gxpckfont (void) { return (0); }            /* the letters are drawn with lines, then */
void gxpbgn (gadouble xsz, gadouble ysz) { page[0] = xsz; page[1] = ysz; }
void gxpinit (gadouble xsz, gadouble ysz) { page[0] = xsz; page[1] = ysz; }
void gxpend (void) {}

gaint gxprint (char *name, gaint xin, gaint yin, gaint bwin, gaint format,
               char *under, char *over, gaint transparent, gadouble border) {
struct gxdbquery q;
FILE *f;
double x[3];
gaint i,j,k,used;

  f = fopen(name,"w");
  if (f==NULL) return (1);
  nx = (gaint)(page[0]*DOTS);
  ny = (gaint)(page[1]*DOTS);
  dots = nx>0 && ny>0 && nx<=MAXDOTS && ny<=MAXDOTS ? (short *)malloc(nx*ny*sizeof(short)) : NULL;
  if (dots==NULL) { fclose(f); return (1); }
  for (i=0; i<nx*ny; i++) dots[i] = -32768;
  nkinds = nowkind = 0;
  color = width = 1;
  inside = 0;
  px = py = 0.0;
  gxpclip (0.0,page[0],0.0,page[1]);
  gxhdrw (0,1);

  qsort(kinds,nkinds,sizeof(struct kind),bykind);
  for (i=0; i<nkinds; i++) {
    if (kinds[i].fill) fprintf(f,"fill %d",kinds[i].color);
    else fprintf(f,"line %d %d",kinds[i].color,kinds[i].width);
    fprintf(f," %.3f %.3f %.3f\n",kinds[i].size,kinds[i].x/kinds[i].size,kinds[i].y/kinds[i].size);
  }
  for (k=-1; k<COLORMAX; k++) {
    for (i=used=0; i<nkinds; i++) used = used || kinds[i].color==k;
    if (!used) continue;
    x[0] = x[1] = x[2] = 0.0;
    for (j=0; j<ny; j++) for (i=0; i<nx; i++)
      if (dots[j*nx+i]==k) { x[0]++; x[1] += i; x[2] += j; }
    if (x[0]>0.0) fprintf(f,"seen %d %.0f %.3f %.3f\n",k,x[0],(x[1]/x[0]+0.5)/DOTS,(x[2]/x[0]+0.5)/DOTS);
    else fprintf(f,"seen %d 0 0 0\n",k);
    if (k<16) continue;
    memset(&q,0,sizeof(q));
    gxdbqcol (k,&q);
    fprintf(f,"rgb %d %d %d %d %d\n",k,q.red,q.green,q.blue,q.alpha);
  }
  free(dots);
  dots = NULL;
  return (fclose(f)!=0);
}

void gxpcol (gaint c) { color = c; }
void gxpacol (gaint c) {}
void gxpwid (gaint w) { width = w; }

void gxprec (gadouble x1, gadouble x2, gadouble y1, gadouble y2) {
double xy[8];
  xy[0] = xy[6] = x1;
  xy[2] = xy[4] = x2;
  xy[1] = xy[3] = y1;
  xy[5] = xy[7] = y2;
  polygon (xy,4);
}

void gxpbpoly (void) { inside = 1; }
gaint gxpepoly (gadouble *xy, gaint n) { polygon (xy,n); inside = 0; return (0); }

void gxpmov (gadouble x, gadouble y) { px = x; py = y; }
void gxpdrw (gadouble x, gadouble y) {
  if (!inside) line (px,py,x,y);
  px = x;
  py = y;
}

void gxpflush (void) {}
void gxpsignal (gaint s) {}

void gxpclip (gadouble x1, gadouble x2, gadouble y1, gadouble y2) {
  clip[0] = x1<0.0 ? 0.0 : x1;
  clip[1] = x2>page[0] ? page[0] : x2;
  clip[2] = y1<0.0 ? 0.0 : y1;
  clip[3] = y2>page[1] ? page[1] : y2;
}

gadouble gxpch (char ch, gaint fn, gadouble x, gadouble y, gadouble w, gadouble h, gadouble rot) { return (0.0); }
gadouble gxpqchl (char ch, gaint fn, gadouble w) { return (0.0); }
