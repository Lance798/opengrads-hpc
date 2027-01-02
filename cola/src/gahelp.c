/* Added in 2026: usage hints at the prompt. GPLv2; see COPYING.

   What commands, set and query options, and functions take, in the words
   of the GrADS documentation index (doc/gadocindex.html): a line of syntax
   and, where it helps, an example. When a command typed at the prompt
   fails, the hint for it follows the error; a name that is not known gets
   the nearest known ones. Tab completion (grads.c) offers the same names,
   and after a set option its keywords (on|off, the kinds of gxout, ...).

   Nothing is added for commands run by a script or through the Python
   interface: their output goes to the script's result, which scripts
   read, and it stays as it was. */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <dirent.h>
#include <strings.h>
#include "grads.h"
#include "gahelp.h"

struct gahelp {
  const char *name;           /* as typed */
  const char *usage;          /* the syntax */
  const char *example;        /* an example, or NULL */
  const char *words;          /* keywords Tab offers after it, or NULL */
  const char *what;           /* what it does, for help */
  const char *page;           /* where there is more: a page of the GrADS documentation, or of docs/ here */
};

static const struct gahelp cmds[] = {
  {"bpopen",   "bpopen path.bp <faces|map> <interface>", "bpopen ~/run/output.bp", NULL,
               "Open an ADIOS2 BP5 dataset without a descriptor file. Cubed spheres default to map and cell levels.",
               "docs/BP5.md"},
  {"c",        "clear <canvas|norset|graphics|events|hbuff|button n|rband n|dropmenu n|sdfwrite|mask|shp>", NULL,
               "canvas norset graphics events hbuff button rband dropmenu sdfwrite mask shp",
               "Clear the page, and most settings for the plot. The words limit what is cleared. Short for clear.",
               "gradcomdclear"},
  {"cc",       "cc", "clear canvas", NULL,
               "Clear the page but keep the settings that you gave. The same as clear canvas.",
               "docs/CLEAR_CANVAS.md"},
  {"clear",    "clear <canvas|norset|graphics|events|hbuff|button n|rband n|dropmenu n|sdfwrite|mask|shp>", NULL,
               "canvas norset graphics events hbuff button rband dropmenu sdfwrite mask shp",
               "Clear the page, and most settings for the plot. The words limit what is cleared.",
               "gradcomdclear"},
  {"close",    "close file#", "close 2", NULL,
               "Close a file: the one opened last.",
               "gradcomdclose"},
  {"collect",  "collect number expression | free", "collect 1 ts", NULL,
               "Save profiles or time series of stations as a set, for coll2gr.",
               "gradcomdcollect"},
  {"csopen",   "csopen path.h5 faces|map [nx ny] [interface]", "csopen cube_000000.h5 map 720 361", NULL,
               "Open a cubed-sphere snapshot as six native panels or a global longitude/latitude grid.",
               "docs/CUBED_SPHERE.md"},
  {"d",        "display expression", "d ts    d u;v    d ave(ts,t=1,t=12)", NULL,
               "Draw an expression, as set gxout says. Two after each other go on top of each other until c. Short for display.",
               "gradcomddisplay"},
  {"define",   "define name = expression", "define tm = ave(ts,t=1,t=12)", NULL,
               "Calculate an expression over the present dimensions and keep it as a variable in memory. define may be left out: x = a*2.",
               "gradcomddefine"},
  {"disable",  "disable print | fwrite", NULL, "print fwrite",
               "Close the file that set fwrite opened.",
               "gradcomddisablefwrite"},
  {"display",  "display expression", "d ts    d u;v    d ave(ts,t=1,t=12)", NULL,
               "Draw an expression, as set gxout says. Two after each other go on top of each other until c.",
               "gradcomddisplay"},
  {"draw",     "draw string|title|xlab|ylab|line|rec|recf|mark|polyf|map|button|dropmenu|wxsym|shp ...",
               "draw title Surface temperature",
               "string title xlab ylab line rec recf mark polyf map button dropmenu wxsym shp",
               "Add text, lines, and shapes to the page, at places in inches from the lower left corner.",
               NULL},
  {"enable",   "enable print filename", NULL, "print",
               "No longer in use: gxprint writes pictures.",
               "gradcomdenableprint"},
  {"exec",     "exec filename <arg1 ... arg9>", NULL, NULL,
               "Run a file of commands, one to a line. &1 to &9 in it stand for the arguments.",
               "gradcomdexec"},
  {"flush",    "flush", NULL, NULL,
               "Release what is kept in memory of GRIB2 files.",
               "gradcomdflush"},
  {"gxprint",  "gxprint filename <x#> <y#> <white|black|transparent> <-b bgimage> <-f fgimage> <-t color#> <-e width>",
               "gxprint ~/plot.png x1600 y1200 white    gxprint fig.gs  (the commands behind the picture)",
               "white black transparent",
               "Write the picture to a file. The ending of its name says how: png, pdf, svg, eps, ps, gif, jpg; gs writes the commands that draw it.",
               "gradcomdgxprint"},
  {"help",     "help <name>    (commands, set, query, draw, functions, language, and scripts list all there are)",
               "help set gxout    help ave    help cbarn",
               "commands set query draw functions language scripts",
               "How a command, a set option, a function, or a script is used.",
               "docs/PROMPT.md"},
  {"his",      "history <n1 <n2>> <file>", "history 10", NULL,
               "List the commands typed so far, or write them to a file. Short for history.",
               "docs/PROMPT.md"},
  {"history",  "history <n1 <n2>> <file>    (his for short)", "history 10", NULL,
               "List the commands typed so far, or write them to a file. Short: his.",
               "docs/PROMPT.md"},
  {"modify",   "modify name seasonal|diurnal", NULL, NULL,
               "Make a defined variable a climatology, which has the same values every year or every day.",
               "gradcomdmodify"},
  {"open",     "open descriptor.ctl", "open ~/data/model.ctl", NULL,
               "Open a data file by its descriptor.",
               "gradcomdopen"},
  {"pdefwrite","pdefwrite filename", NULL, NULL,
               "Write the interpolation weights of a file with PDEF.",
               "gradcomdpdefwrite"},
  {"print",    "print <filename>", NULL, NULL,
               "No longer in use: gxprint writes pictures.",
               "gradcomdprint"},
  {"printim",  "printim filename <x#> <y#> <white|black|transparent> <-b bgimage> <-f fgimage> <-t color#>",
               "printim ~/plot.png x1600 y1200 white", "white black transparent",
               "Write the picture to an image file. The same as gxprint.",
               "gradcomdprintim"},
  {"q",        "query option    (q alone lists the options)", "q dims    q file 2", NULL,
               "Ask for the state of things: the dimensions, files, settings, places in the picture.",
               "gradcomdquery"},
  {"query",    "query option    (q alone lists the options)", "q dims    q file 2", NULL,
               "Ask for the state of things: the dimensions, files, settings, places in the picture.",
               "gradcomdquery"},
  {"quit",     "quit", NULL, NULL,
               "Leave GrADS.",
               "gradcomdquit"},
  {"r",        "repeat <n1 <n2>>", "repeat 12", NULL,
               "Run commands from the history again. Short for repeat.",
               "docs/PROMPT.md"},
  {"redraw",   "redraw button number 0|1", NULL, "button",
               "Draw a button of set button again, pressed or not.",
               "gradcomdredrawbutton"},
  {"reinit",   "reinit", NULL, NULL,
               "Start over: close all files, forget variables and settings, and clear the page.",
               "gradcomdreinit"},
  {"repeat",   "repeat <n1 <n2>>    (r for short: repeat commands from the history)", "repeat 12", NULL,
               "Run commands from the history again.",
               "docs/PROMPT.md"},
  {"reset",    "reset <settings|events|graphics|hbuff|norset>", NULL, "settings events graphics hbuff norset",
               "Take all settings back to what they are at the start. Files and variables stay. With settings the picture stays, too, and double buffering, as for the next frame of an animation.",
               "gradcomdreset"},
  {"run",      "run script.gs <arguments>", "run cbarn.gs", NULL,
               "Run a script. For most, the name alone will do: cbarn.",
               "gradcomdrun"},
  {"screen",   "screen save|show|free number", NULL, "save show free",
               "Keep a copy of the window and show it again (X window only).",
               "gradcomdscreen"},
  {"sdfopen",  "sdfopen file <faces|map> <interface>", "sdfopen ~/data/t2m.nc", NULL,
               "Open NetCDF or HDF data. Use file.nc/group for a group or xdfopen for a series. Cubed-sphere HDF5 snapshots default to a map at cell levels. Use interface for w.",
               "gradcomdsdfopen"},
  {"sdfwrite", "sdfwrite name", "define tm = ave(ts,t=1,t=12)  then  sdfwrite tm", NULL,
               "Write a defined variable to a NetCDF file, whose name set sdfwrite gives.",
               "gradcomdsdfwrite"},
  {"set",      "set option values    (Tab after \"set \" lists the options)", "set gxout shaded    set lon 100 150", NULL,
               "Change a setting: the dimensions, and how plots look.",
               NULL},
  {"swap",     "swap", NULL, NULL,
               "With set dbuff on: show the frame that was drawn, and begin the next one.",
               "gradcomdswap"},
  {"undefine", "undefine name", NULL, NULL,
               "Forget a defined variable and release its memory.",
               "gradcomdundefine"},
  {"undo",     "undo <steps>", "undo 2", NULL,
               "Take back the last command that changed the picture, or as many as you say.",
               "docs/UNDO.md"},
  {"x",        "x", "clear canvas", NULL,
               "Clear the page but keep the settings that you gave. The same as clear canvas.",
               "docs/CLEAR_CANVAS.md"},
  {"xdfopen",  "xdfopen descriptor.ctl", NULL, NULL,
               "Open a NetCDF or HDF file with a short descriptor for what the file does not tell, or many files as one.",
               "gradcomdxdfopen"},
  {NULL,NULL,NULL,NULL,NULL,NULL}
};

static const struct gahelp draws[] = {
  {"button",   "draw button number x y width height text", "draw button 1 9 8 1 0.5 Next", NULL,
               "A button to click, for scripts.",
               "gradcomddrawbutton"},
  {"dropmenu", "draw dropmenu number x y width height text1 | text2 | ...", NULL, NULL,
               "A menu to click, for scripts.",
               "gradcomddrawdropmenu"},
  {"line",     "draw line x1 y1 x2 y2", "draw line 1 1 10 7.5", NULL,
               "A line between two places, as set line says.",
               "gradcomddrawline"},
  {"map",      "draw map", NULL, NULL,
               "The outlines of the map for the present dimensions.",
               "gradcomddrawmap"},
  {"mark",     "draw mark marktype x y size", "draw mark 3 5.5 4.25 0.2", NULL,
               "A marker: 1 cross, 2 open circle, 3 closed circle, 4 open square, 5 closed square, ...",
               "gradcomddrawmark"},
  {"polyf",    "draw polyf x1 y1 x2 y2 x3 y3 ... xn yn", NULL, NULL,
               "A filled polygon.",
               "gradcomddrawpolyf"},
  {"rec",      "draw rec xlo ylo xhi yhi", "draw rec 1 1 5 4", NULL,
               "The outline of a rectangle.",
               "gradcomddrawrec"},
  {"recf",     "draw recf xlo ylo xhi yhi", "draw recf 1 1 5 4", NULL,
               "A filled rectangle.",
               "gradcomddrawrecf"},
  {"shp",      "draw shp shapefile <start> <end>", NULL, NULL,
               "The shapes of a shapefile.",
               "gradcomddrawshp"},
  {"string",   "draw string x y text", "draw string 5.5 8 Surface temperature", NULL,
               "Text at a place, as set string and set strsiz say.",
               "gradcomddrawstring"},
  {"title",    "draw title text", "draw title Surface temperature", NULL,
               "A title above the plot. A backslash begins a new line.",
               "gradcomddrawtitle"},
  {"wxsym",    "draw wxsym symbol x y size <color <thickness>>", NULL, NULL,
               "A weather symbol.",
               "gradcomddrawwxsym"},
  {"xlab",     "draw xlab text", "draw xlab Longitude", NULL,
               "A label for the X axis.",
               "gradcomddrawxlab"},
  {"ylab",     "draw ylab text", "draw ylab Pressure (hPa)", NULL,
               "A label for the Y axis.",
               "gradcomddrawylab"},
  {NULL,NULL,NULL,NULL,NULL,NULL}
};

static const struct gahelp sets[] = {
  {"annot",    "set annot color <thickness>", "set annot 1 6", NULL,
               "Color and thickness of titles, axes, and the frame.",
               "gradcomdsetannot"},
  {"antialias","set antialias on|off", NULL, "on off",
               "Smooth edges of lines and shapes.",
               "gradcomdsetantialias"},
  {"arrlab",   "set arrlab on|off", NULL, "on off",
               "Whether the arrow that gives the scale is drawn below vectors.",
               "gradcomdsetarrlab"},
  {"arrowhead","set arrowhead size", "set arrowhead 0.05", NULL,
               "The size of arrow heads in inches: 0 for none, below 0 to grow with the arrow.",
               "gradcomdsetarrowhead"},
  {"arrscl",   "set arrscl size <magnitude>", "set arrscl 0.5 20", NULL,
               "The length of arrows in inches, and the magnitude that has it. For one plot.",
               "gradcomdsetarrscl"},
  {"axlim",    "set axlim y1 y2 | auto", "set axlim 0 100", "auto",
               "The range of the Y axis of line plots, as with set vrange. Until c.",
               "gradcomdsetvrange"},
  {"background","set background color#    (0 black, 1 white)", "set background 1", "0 1",
               "The color of the page, from the next c on.",
               "gradcomdsetbackground"},
  {"barbase",  "set barbase value|bottom|top", "set barbase 0", "bottom top",
               "Where the bars of gxout bar begin: at a value, at the bottom, or at the top.",
               "gradcomdsetbarbase"},
  {"barbopts", "set barbopts outline|filled", NULL, "outline filled",
               "Whether the flags of wind barbs are filled.",
               "gradcomdsetbarbopts"},
  {"bargap",   "set bargap percent", "set bargap 20", NULL,
               "The gap between bars, in percent of their width.",
               "gradcomdsetbargap"},
  {"baropts",  "set baropts outline|filled", NULL, "outline filled",
               "Bars filled or as an outline.",
               "gradcomdsetbaropts"},
  {"black",    "set black value1 value2 | off", "set black -1 1", "off",
               "No contours between these two values. For one plot.",
               "gradcomdsetblack"},
  {"button",   "set button on_fc on_bc on_oc1 on_oc2 off_fc off_bc off_oc1 off_oc2 thickness", NULL, NULL,
               "The colors of draw button.",
               "gradcomdsetbutton"},
  {"cachesf",  "set cachesf factor", "set cachesf 2", NULL,
               "The memory for reading NetCDF-4 and HDF5 files, as a factor.",
               "gradcomdsetcachesf"},
  {"ccolor",   "set ccolor color#|rainbow|revrain", "set ccolor 2", "rainbow revrain",
               "The color of contours or lines. For one plot.",
               "gradcomdsetccolor"},
  {"ccols",    "set ccols color1 color2 ... colorN    (with set clevs)", "set ccols 9 4 11 5 13 3 10 7 12 8 2", NULL,
               "The color of each contour, or of the space between two levels of shading. For one plot.",
               "gradcomdsetccols"},
  {"chunksize","set chunksize Xsize Ysize <Zsize> <Tsize> <Esize>", NULL, NULL,
               "The chunks of the files that sdfwrite writes.",
               "gradcomdsetchunksize"},
  {"cint",     "set cint interval", "set cint 2", NULL,
               "The contour interval. For one plot.",
               "gradcomdsetcint"},
  {"clab",     "set clab on|off|forced|masked|auto|format", "set clab %.1f", "on off forced masked auto",
               "Labels on contours: whether, how, and in which number format.",
               "gradcomdsetclab"},
  {"clevs",    "set clevs level1 level2 ... levelN", "set clevs 270 280 290 300", NULL,
               "The contour levels, one by one. For one plot.",
               "gradcomdsetclevs"},
  {"clip",     "set clip xlo xhi ylo yhi", NULL, NULL,
               "Draw only within this part of the page.",
               "gradcomdsetclip"},
  {"clopts",   "set clopts color <thickness <size>>", "set clopts -1 3 0.09", NULL,
               "Color, thickness, and size of the labels on contours.",
               "gradcomdsetclopts"},
  {"clskip",   "set clskip number <spacing>", "set clskip 2", NULL,
               "Label only every so many contours.",
               "gradcomdsetclskip"},
  {"cmark",    "set cmark marktype    (0 none, 1 cross, 2 open circle, 3 closed circle, ...)", "set cmark 0", NULL,
               "The marker of lines. For one plot.",
               "gradcomdsetcmark"},
  {"cmax",     "set cmax value", NULL, NULL,
               "No contours above this value. For one plot.",
               "gradcomdsetcmax"},
  {"cmin",     "set cmin value", NULL, NULL,
               "No contours below this value. For one plot.",
               "gradcomdsetcmin"},
  {"coslat",   "set coslat on|off", NULL, "on off",
               "Space the latitudes of a line plot by their cosine.",
               "gradcomdsetcoslat"},
  {"csmooth",  "set csmooth on|off|linear", NULL, "on off linear",
               "Make the grid finer before contouring, for smoother contours.",
               "gradcomdsetcsmooth"},
  {"cstyle",   "set cstyle style    (1 solid, 2 long dash, 3 short dash, 5 dots, 0 none)", "set cstyle 3", NULL,
               "The line style of contours or lines. For one plot.",
               "gradcomdsetcstyle"},
  {"csview",   "set csview faces|map", "set csview map", "faces map",
               "Show native faces or a longitude/latitude grid. Resets X and Y only.",
               "docs/CUBED_SPHERE.md"},
  {"cterp",    "set cterp on|off", NULL, "on off",
               "Contours as smooth curves.",
               "gradcomdsetcterp"},
  {"cthick",   "set cthick thickness    (1 to 12)", "set cthick 6", NULL,
               "The thickness of contours and lines.",
               "gradcomdsetcthick"},
  {"datawarn", "set datawarn on|off", NULL, "on off",
               "Whether a plot without any data says so.",
               "gradcomdsetdatawarn"},
  {"dbuff",    "set dbuff on|off", NULL, "on off",
               "Draw out of sight and show each frame with swap, for animations.",
               "gradcomdsetdbuff"},
  {"defval",   "set defval name i j value", "set defval tm 10 20 0", NULL,
               "Change the value of a defined variable at a grid point.",
               "gradcomdsetdefval"},
  {"dfile",    "set dfile file#", "set dfile 2", NULL,
               "The file that variables without a number, as in ts.2, come from.",
               "gradcomdsetdfile"},
  {"dialog",   "set dialog pc fc bc oc thickness <numeric|n>", NULL, NULL,
               "The colors of q dialog.",
               "gradcomdsetdialog"},
  {"dignum",   "set dignum digits", "set dignum 2", NULL,
               "Digits after the point in gxout grid and model.",
               "gradcomdsetdignum"},
  {"digsiz",   "set digsiz size", "set digsiz 0.1", NULL,
               "The size of numbers, markers, and barbs in inches.",
               "gradcomdsetdigsize"},
  {"display",  "set display color|grey|greyscale <black|white>", "set display color white", "color grey greyscale black white",
               "Color or grey, on a black or a white page. The page changes with the next c.",
               "gradcomdsetdisplay"},
  {"dropmenu", "set dropmenu fc bc oc1 oc2 tfc tbc toc1 toc2 bfc bbc boc1 boc2 soc1 soc2 thickness", NULL, NULL,
               "The colors of draw dropmenu.",
               "gradcomdsetdropmenu"},
  {"e",        "set e e1 <e2>    (ne/last; expressions round to nearest index)", "set e 1 ne", "ne last",
               "The members of an ensemble by number.",
               "gradcomdsetxyzte"},
  {"ens",      "set ens name1 <name2>", NULL, NULL,
               "The members of an ensemble by name.",
               "gradcomdsetlatlonlevtimeens"},
  {"fgvals",   "set fgvals value color <value color> ...", "set fgvals 1 2 2 4", NULL,
               "The values that gxout fgrid fills, and their colors.",
               "gradcomdsetfgvals"},
  {"font",     "set font number <file filename>", "set font 1", NULL,
               "The font for text: 0 to 5 are built in, 10 and more are font files that you name.",
               "gradcomdsetfont"},
  {"frame",    "set frame on|off|circle", NULL, "on off circle",
               "The frame around a plot.",
               "gradcomdsetframe"},
  {"fwrite",   "set fwrite <-be|-le> <-sq|-st> <-ap|-cl> <-ex> filename", "set fwrite -le ~/out.dat", "-be -le -sq -st -ap -cl -ex",
               "The file for gxout fwrite, and how numbers are written to it. -ex leaves out the grid points around limits of set x and set y that lie in between.",
               "gradcomdsetfwrite"},
  {"geotiff",  "set geotiff <-flt|-dbl> filename_root", "set geotiff ~/map", "-flt -dbl",
               "The file for gxout geotiff.",
               "gradcomdsetgeotiff"},
  {"grads",    "set grads on|off", NULL, "on off",
               "Whether the GrADS label and the time stamp are drawn at the bottom. Until c.",
               "gradcomdsetgrads"},
  {"grid",     "set grid on|off|horizontal|vertical <style> <color#>", "set grid on 3 15", "on off horizontal vertical",
               "The lines at the axis labels: which, style, and color.",
               "gradcomdsetgrid"},
  {"gridln",   "set gridln auto|off|color#", NULL, "auto off",
               "The lines between the numbers of gxout grid.",
               "gradcomdsetgridln"},
  {"gxout",    "set gxout contour|shaded|grfill|line|bar|vector|stream|barb|grid|print|stat|...", "set gxout shaded",
               "contour shaded shade1 shade2 shade2b grfill fgrid grid line bar errbar linefill scatter "
               "vector stream barb print stat fwrite geotiff kml shp imap findstn model stnmark "
               "tserbarb tserwx value wxsym",
               "What kind of plot d draws.",
               "gradcomdsetgxout"},
  {"hempref",  "set hempref auto|nhem|shem", NULL, "auto nhem shem",
               "The side on which wind barbs have their feathers.",
               "gradcomdsethempref"},
  {"hershey",  "set hershey on|off", NULL, "on off",
               "Off: text in the fonts of the system.",
               "gradcomdsethershey"},
  {"imprun",   "set imprun script <arguments>", NULL, NULL,
               "A script to run before every d.",
               "gradcomdsetimprun"},
  {"kml",      "set kml <-img|-ln|-poly> filename_root", "set kml -ln ~/contours", "-img -ln -poly",
               "The file for gxout kml.",
               "gradcomdsetkml"},
  {"lat",      "set lat lat1 <lat2>    (number, first, or last)", "set lat first last", "first last",
               "The latitude: one, or from one to another. As a grid number: set y.",
               "gradcomdsetlatlonlevtimeens"},
  {"lev",      "set lev lev1 <lev2>    (number, first, or last)", "set lev first last", "first last",
               "The level: one, or from one to another. As a grid number: set z.",
               "gradcomdsetlatlonlevtimeens"},
  {"lfcols",   "set lfcols color1 color2    (gxout linefill)", "set lfcols 2 4", NULL,
               "The two colors of gxout linefill.",
               "gradcomdsetlfcols"},
  {"line",     "set line color# <style> <thickness>", "set line 2 1 6", NULL,
               "Color, style, and thickness of what draw draws.",
               "gradcomdsetline"},
  {"log1d",    "set log1d loglog|logh|logv|off", NULL, "loglog logh logv off",
               "Logarithmic axes for line and scatter plots.",
               "gradcomdsetlog1d"},
  {"lon",      "set lon lon1 <lon2>    (number, first, or last)", "set lon first last", "first last",
               "The longitude: one, or from one to another. As a grid number: set x.",
               "gradcomdsetlatlonlevtimeens"},
  {"loopdim",  "set loopdim x|y|z|t|e", NULL, "x y z t e",
               "The dimension that an animation goes through.",
               "gradcomdsetloopdim"},
  {"loopincr", "set loopincr positive_integer    (animation grid step; default 1)", "set loopincr 6", NULL,
               "Take only every so many steps in an animation.",
               "docs/DIMENSIONS.md"},
  {"looping",  "set looping on|off", NULL, "on off",
               "Animate line plots as well.",
               "gradcomdsetlooping"},
  {"lwid",     "set lwid thickness width    (thickness 13 to 256)", "set lwid 13 2.5", NULL,
               "The width of a line thickness of your own.",
               "gradcomdsetlwid"},
  {"map",      "set map auto | color <style> <thickness>", "set map 15 1 3", "auto",
               "Color, style, and thickness of the map outlines.",
               "gradcomdsetmap"},
  {"mdlopts",  "set mdlopts noblank|blank|dig3|nodig3", NULL, "noblank blank dig3 nodig3",
               "How gxout model writes missing values and pressure.",
               "gradcomdsetmdlopts"},
  {"missconn", "set missconn on|off", NULL, "on off",
               "Connect a line across missing values.",
               "gradcomdsetmissconn"},
  {"misswarn", "set misswarn on|off file#", NULL, "on off",
               "Whether a file missing from a template is reported.",
               "gradcomdsetmisswarn"},
  {"mpdraw",   "set mpdraw on|off", NULL, "on off",
               "Whether the map outlines are drawn.",
               "gradcomdsetmpdraw"},
  {"mpdset",   "set mpdset lowres|mres|hires|nmap", "set mpdset mres", "lowres mres hires nmap",
               "Which map outlines: hires has the most detail.",
               "gradcomdsetmpdset"},
  {"mproj",    "set mproj latlon|scaled|nps|sps|robinson|mollweide|orthogr|lambert|off", NULL,
               "latlon scaled nps sps robinson mollweide orthogr lambert off",
               "The map projection. latlon keeps the shape, scaled fills the plot area.",
               "gradcomdsetmproj"},
  {"mpt",      "set mpt type off | color <style <thickness>>", "set mpt 1 15 1 3", NULL,
               "The look of one kind of map outline, such as borders.",
               "gradcomdsetmpt"},
  {"mpvals",   "set mpvals lonmin lonmax latmin latmax | off", "set mpvals -10 40 30 60", "off",
               "The part of the globe that a projection shows.",
               "gradcomdsetmpvals"},
  {"parea",    "set parea xmin xmax ymin ymax | off", "set parea 1 10 1 7.5", "off",
               "The plot area on the page, in inches, without titles and labels.",
               "gradcomdsetparea"},
  {"poli",     "set poli on|off", NULL, "on off",
               "Whether borders are drawn.",
               "gradcomdsetpoli"},
  {"prnopts",  "set prnopts format numl numb <u>", "set prnopts %8.2f 10 1", NULL,
               "Number format and columns of gxout print.",
               "gradcomdsetprnopts"},
  {"rband",    "set rband number mode x1 y1 x2 y2", NULL, NULL,
               "A line or box to drag with the mouse, for scripts.",
               "gradcomdsetrband"},
  {"rbcols",   "set rbcols color1 color2 ... colorN | auto", "set rbcols 4 11 5 13 3 10 7 12 8 2", "auto",
               "The colors for rainbow contours and shading.",
               "gradcomdsetrbcols"},
  {"rbrange",  "set rbrange low high", "set rbrange 270 310", NULL,
               "The values between which the rainbow colors go. For one plot.",
               "gradcomdsetrbrange"},
  {"rgb",      "set rgb color# red green blue <alpha>", "set rgb 16 255 128 0", NULL,
               "A color of your own: red, green, and blue from 0 to 255.",
               "gradcomdsetrgb"},
  {"sdfattr",  "set sdfattr name|global type attribute_name value", "set sdfattr tm String units K", NULL,
               "An attribute for the files that sdfwrite writes.",
               "gradcomdsetsdfattr"},
  {"sdfwrite", "set sdfwrite <-3dz|-3dt|-4d|-5d> <-rt|-re> <-flt|-dbl> <-nc3|-nc4> <-chunk> <-zip> filename",
               "set sdfwrite -nc4 ~/tm.nc",
               "-3dz -3dt -4d -5d -rt -re -flt -dbl -nc3 -nc4 -chunk -zip",
               "The file for the command sdfwrite, and how it is written.",
               "gradcomdsetsdfwrite"},
  {"shp",      "set shp <-pt|-ln|-poly> <-fmt n m> filename_root", "set shp -ln ~/contours", "-pt -ln -poly -fmt",
               "The file for gxout shp.",
               "gradcomdsetshp"},
  {"shpattr",  "set shpattr name type value", NULL, NULL,
               "An attribute for the files of gxout shp.",
               "gradcomdsetshpattr"},
  {"shpopts",  "set shpopts fill_color <marktype> <marksize>", NULL, NULL,
               "How draw shp fills shapes and marks points.",
               "gradcomdsetshpopts"},
  {"stat",     "set stat on|off", NULL, "on off",
               "Print statistics with every d.",
               "gradcomdsetstat"},
  {"stid",     "set stid on|off", NULL, "on off",
               "Whether station plots show the names of stations.",
               "gradcomdsetstid"},
  {"stnprint", "set stnprint on|off", NULL, "on off",
               "Whether gxout stat lists the values of stations.",
               "gradcomdsetstnprint"},
  {"string",   "set string color <justification <thickness <rotation>>>    (justification tl tc tr l c r bl bc br)",
               "set string 1 c 6 0", NULL,
               "Color, position, thickness, and angle of draw string.",
               "gradcomdsetstring"},
  {"strmden",  "set strmden density <spacing <size <type>>>    (density 1 to 10)", "set strmden 5", NULL,
               "How dense streamlines are.",
               "gradcomdsetstrmden"},
  {"strmopts", "set strmopts density <spacing <size <type>>>    (density 1 to 10)", "set strmopts 5", NULL,
               "How dense streamlines are, and their arrows.",
               "gradcomdsetstrmden"},
  {"strsiz",   "set strsiz width <height>", "set strsiz 0.15", NULL,
               "The size of draw string, in inches.",
               "gradcomdsetstrsiz"},
  {"t",        "set t t1 <t2>    (nt/last; expressions round to nearest index)", "set t 1 last", "nt last",
               "The time by its number in the file. By date: set time.",
               "gradcomdsetxyzte"},
  {"threads",  "set threads N", "set threads 8", NULL,
               "How many threads calculate.",
               "docs/PERFORMANCE.md"},
  {"tile",     "set tile number type <width <height <thickness <fgcolor <bgcolor>>>>>", NULL, NULL,
               "A fill pattern, for set rgb.",
               "gradcomdsettile"},
  {"time",     "set time time1 <time2>", "set time 00z01jan2000 00z31dec2000", NULL,
               "The time by its date. By number: set t.",
               "gradcomdsetlatlonlevtimeens"},
  {"timelab",  "set timelab on|off", NULL, "on off",
               "Whether the time stamp is drawn at the bottom.",
               "gradcomdsettimelab"},
  {"tlsupp",   "set tlsupp year|month", NULL, "year month",
               "Leave the year, or month and year, out of time axes. Until c.",
               "gradcomdsettlsupp"},
  {"undef",    "set undef value | file file# | dfile", "set undef -9.99e8", "file dfile",
               "The number that stands for missing values in output.",
               "gradcomdsetundef"},
  {"undo",     "set undo steps|on|off", "set undo 20", "on off",
               "How many steps undo can go back.",
               "docs/UNDO.md"},
  {"vpage",    "set vpage xmin xmax ymin ymax | off", "set vpage 0 5.5 0 4.25", "off",
               "The part of the page to draw on, for several plots on one page.",
               "gradcomdsetvpage"},
  {"vrange",   "set vrange y1 y2", "set vrange 0 100", NULL,
               "The range of the Y axis of line plots. Until c.",
               "gradcomdsetvrange"},
  {"vrange2",  "set vrange2 x1 x2", NULL, NULL,
               "The range of the X axis of scatter plots. Until c.",
               "gradcomdsetvrange2"},
  {"warn",     "set warn on|off", NULL, "on off",
               "Whether functions report what they do.",
               "gradcomdsetwarn"},
  {"wxcols",   "set wxcols c1 c2 c3 c4 c5", NULL, NULL,
               "The colors of weather symbols.",
               "gradcomdsetwxcols"},
  {"wxopt",    "set wxopt wxsym|mark|char", NULL, "wxsym mark char",
               "How gxout wxsym draws stations.",
               "gradcomdsetwxopt"},
  {"x",        "set x x1 <x2>    (nx/last; expressions round to nearest index)", "set x 1 nx*0.5", "nx last",
               "The longitude by grid number.",
               "gradcomdsetxyzte"},
  {"xaxis",    "set xaxis start end <increment>", "set xaxis 0 360 30", NULL,
               "Where the labels of the X axis begin and end, and their interval. Until c.",
               "gradcomdsetxaxis"},
  {"xflip",    "set xflip on|off", NULL, "on off",
               "Turn the X axis around. Until c.",
               "gradcomdsetxflip"},
  {"xlab",     "set xlab on|off|auto|format", "set xlab %.0f", "on off auto",
               "Labels of the X axis: whether, and in which number format.",
               "gradcomdsetxlab"},
  {"xlabs",    "set xlabs label1 | label2 | ...", "set xlabs Jan | Feb | Mar", NULL,
               "The labels of the X axis as text. For one plot.",
               "gradcomdsetxlabs"},
  {"xlevs",    "set xlevs value1 value2 ... valueN", NULL, NULL,
               "The labels of the X axis at these values. Until c.",
               "gradcomdsetxlevs"},
  {"xlint",    "set xlint interval", "set xlint 30", NULL,
               "The interval between labels of the X axis. Until c.",
               "gradcomdsetxlint"},
  {"xlopts",   "set xlopts color <thickness <size>>", "set xlopts 1 4 0.15", NULL,
               "Color, thickness, and size of the labels of the X axis.",
               "gradcomdsetxlopts"},
  {"xlpos",    "set xlpos offset b|t", "set xlpos 0 b", NULL,
               "Where the labels of the X axis are.",
               "gradcomdsetxlpos"},
  {"xsize",    "set xsize xpixels ypixels", "set xsize 800 600", NULL,
               "The size of the window in pixels.",
               "gradcomdsetxsize"},
  {"xyrev",    "set xyrev on|off", NULL, "on off",
               "Swap the two axes.",
               "gradcomdsetxyrev"},
  {"y",        "set y y1 <y2>    (ny/last; expressions round to nearest index)", "set y 1 ny", "ny last",
               "The latitude by grid number.",
               "gradcomdsetxyzte"},
  {"yaxis",    "set yaxis start end <increment>", "set yaxis 1000 100 100", NULL,
               "Where the labels of the Y axis begin and end, and their interval. Until c.",
               "gradcomdsetyaxis"},
  {"yflip",    "set yflip on|off", NULL, "on off",
               "Turn the Y axis around. Until c.",
               "gradcomdsetyflip"},
  {"ylab",     "set ylab on|off|auto|format", "set ylab %.1f", "on off auto",
               "Labels of the Y axis: whether, and in which number format.",
               "gradcomdsetylab"},
  {"ylabs",    "set ylabs label1 | label2 | ...", NULL, NULL,
               "The labels of the Y axis as text. For one plot.",
               "gradcomdsetylabs"},
  {"ylevs",    "set ylevs value1 value2 ... valueN", NULL, NULL,
               "The labels of the Y axis at these values. Until c.",
               "gradcomdsetylevs"},
  {"ylint",    "set ylint interval", "set ylint 10", NULL,
               "The interval between labels of the Y axis. Until c.",
               "gradcomdsetylint"},
  {"ylopts",   "set ylopts color <thickness <size>>", "set ylopts 1 4 0.15", NULL,
               "Color, thickness, and size of the labels of the Y axis.",
               "gradcomdsetylopts"},
  {"ylpos",    "set ylpos offset l|r", "set ylpos 0 l", NULL,
               "Where the labels of the Y axis are.",
               "gradcomdsetylpos"},
  {"z",        "set z z1 <z2>    (nz/last; expressions round to nearest index)", "set z nz-1", "nz last",
               "The level by grid number.",
               "gradcomdsetxyzte"},
  {"zlog",     "set zlog on|off", NULL, "on off",
               "A logarithmic height axis, for pressure levels.",
               "gradcomdsetzlog"},
  {NULL,NULL,NULL,NULL,NULL,NULL}
};

static const struct gahelp qrys[] = {
  {"attr",     "q attr <file#>", NULL, NULL,
               "The attributes of a file and its variables.",
               "gradcomdqattr"},
  {"cache",    "q cache <file#>", NULL, NULL,
               "The memory that NetCDF-4 and HDF5 files use to keep data.",
               "gradcomdquery"},
  {"cachesf",  "q cachesf", NULL, NULL,
               "The factor of set cachesf.",
               "gradcomdquery"},
  {"commands", "q commands <quick|seconds>    (the fewest commands that draw the picture on the screen)",
               "q commands    gxprint fig.gs  (writes them as a script)", "quick",
               "The fewest commands that draw the picture on the screen.",
               "docs/PICTURE_COMMANDS.md"},
  {"config",   "q config", NULL, NULL,
               "The version, and what this GrADS was built with.",
               "gradcomdquery"},
  {"contours", "q contours", NULL, NULL,
               "The levels and colors of the last contours.",
               "gradcomdquery"},
  {"csview",   "q csview <file#>", "q csview", NULL,
               "The active cubed-sphere view and its horizontal grid size.",
               "docs/CUBED_SPHERE.md"},
  {"ctlinfo",  "q ctlinfo <file#>", NULL, NULL,
               "The file as a descriptor, ready to copy.",
               "gradcomdquery"},
  {"dbf",      "q dbf shapefile <delimiter>", NULL, NULL,
               "The table of a shapefile.",
               "gradcomdqdbf"},
  {"define",   "q define <name>", NULL, NULL,
               "The variables in memory.",
               "gradcomdqdefine"},
  {"defval",   "q defval name i j", "q defval tm 10 20", NULL,
               "The value of a defined variable at a grid point.",
               "gradcomdquery"},
  {"dialog",   "q dialog <x y w h> text", NULL, NULL,
               "Ask for a line of text in a window.",
               "gradcomdqdialog"},
  {"dims",     "q dims", NULL, NULL,
               "The dimensions in force: which vary and which are fixed.",
               "gradcomdquery"},
  {"ens",      "q ens <file#>", NULL, NULL,
               "The members of an ensemble.",
               "gradcomdqens"},
  {"fgvals",   "q fgvals", NULL, NULL,
               "The values and colors of set fgvals.",
               "gradcomdquery"},
  {"file",     "q file <file#>", "q file 2", NULL,
               "The dimensions and variables of a file.",
               "gradcomdqfile"},
  {"files",    "q files", NULL, NULL,
               "The files that are open.",
               "gradcomdquery"},
  {"font",     "q font number", "q font 1", NULL,
               "The file of a font.",
               "gradcomdquery"},
  {"fwrite",   "q fwrite", NULL, NULL,
               "The settings of set fwrite.",
               "gradcomdqfwrite"},
  {"gr2w",     "q gr2w i j", "q gr2w 10 20", NULL,
               "From grid numbers to world coordinates, in the last plot.",
               "gradcomdquery"},
  {"gr2xy",    "q gr2xy i j", "q gr2xy 10 20", NULL,
               "From grid numbers to a place on the page, in the last plot.",
               "gradcomdquery"},
  {"gxconfig", "q gxconfig", NULL, NULL,
               "What graphics this GrADS was built with.",
               "gradcomdquery"},
  {"gxinfo",   "q gxinfo", NULL, NULL,
               "The size of the page, and where the last plot is on it.",
               "gradcomdquery"},
  {"gxout",    "q gxout", NULL, NULL,
               "The kinds of plot in force.",
               "gradcomdquery"},
  {"performance", "q performance", NULL, NULL,
               "How long the last display or define took, and how it was read.",
               "docs/QUERY_PERFORMANCE.md"},
  {"pos",      "q pos <nowait>", NULL, "nowait",
               "Wait for a click, and say where it was.",
               "gradcomdqpos"},
  {"pp2xy",    "q pp2xy x y", NULL, NULL,
               "From a place on the virtual page to the real page.",
               "gradcomdquery"},
  {"sdfwrite", "q sdfwrite", NULL, NULL,
               "The settings of set sdfwrite.",
               "gradcomdqsdfwrite"},
  {"shades",   "q shades", NULL, NULL,
               "The levels and colors of the last shading, as color bars use them.",
               "gradcomdqshades"},
  {"shp",      "q shp shapefile", NULL, NULL,
               "What is in a shapefile.",
               "gradcomdqshp"},
  {"shpopts",  "q shpopts", NULL, NULL,
               "The settings of set shpopts.",
               "gradcomdqshpopts"},
  {"string",   "q string text", "q string Surface temperature", NULL,
               "How wide a text would be, in inches.",
               "gradcomdquery"},
  {"threads",  "q threads", NULL, NULL,
               "How many threads calculate.",
               "docs/PERFORMANCE.md"},
  {"time",     "q time", NULL, NULL,
               "The times in force and in the file, with the day of the week.",
               "gradcomdquery"},
  {"udpt",     "q udpt", NULL, NULL,
               "The plug-ins for displays, printing, and functions.",
               "gradcomdquery"},
  {"undef",    "q undef", NULL, NULL,
               "The number that stands for missing values in output.",
               "gradcomdquery"},
  {"undo",     "q undo", NULL, NULL,
               "How many steps can be undone.",
               "docs/UNDO.md"},
  {"w2gr",     "q w2gr lon lat", "q w2gr 120 25", NULL,
               "From world coordinates to grid numbers, in the last plot.",
               "gradcomdquery"},
  {"w2xy",     "q w2xy lon lat", "q w2xy 120 25", NULL,
               "From world coordinates to a place on the page, in the last plot.",
               "gradcomdquery"},
  {"xinfo",    "q xinfo", NULL, NULL,
               "The size of the window in pixels.",
               "gradcomdquery"},
  {"xy2gr",    "q xy2gr x y", "q xy2gr 5.5 4.25", NULL,
               "From a place on the page to grid numbers, in the last plot.",
               "gradcomdquery"},
  {"xy2w",     "q xy2w x y", "q xy2w 5.5 4.25", NULL,
               "From a place on the page to world coordinates, in the last plot.",
               "gradcomdquery"},
  {NULL,NULL,NULL,NULL,NULL,NULL}
};

/* Keep this catalog in sync with gafunc.c:rtnprs. Both Tab and usage hints
   read it; pytests/check_function_catalog.py checks both directions. */
static const struct gahelp funcs[] = {
  {"aave",     "aave(expr, xdim1, xdim2, ydim1, ydim2)  or  aave(expr, g)    (weighted by latitude)", "aave(ts, lon=0, lon=360, lat=-90, lat=90)", NULL,
               "Mean over an area, weighted by the size of the grid boxes. g stands for all of the grid.",
               "gradfuncaave"},
  {"abs",      "abs(expr)", "abs(u)", NULL,
               "Absolute value.",
               "gradfuncabs"},
  {"acos",     "acos(expr)", NULL, NULL,
               "Arc cosine, in radians.",
               "gradfuncacos"},
  {"amax",     "amax(expr, xdim1, xdim2, ydim1, ydim2)  or  amax(expr, g)", "amax(ts, lon=0, lon=360, lat=-90, lat=90)", NULL,
               "Largest value in an area.",
               "gradfuncamax"},
  {"amaxlocx", "amaxlocx(expr, xdim1, xdim2, ydim1, ydim2)  or  amaxlocx(expr, g)", "amaxlocx(ts, x=1, x=72, y=1, y=46)", NULL,
               "Where the largest value in an area is: its X as a grid number.",
               "gradfuncamaxlocx"},
  {"amaxlocy", "amaxlocy(expr, xdim1, xdim2, ydim1, ydim2)  or  amaxlocy(expr, g)", "amaxlocy(ts, x=1, x=72, y=1, y=46)", NULL,
               "Where the largest value in an area is: its Y as a grid number.",
               "gradfuncamaxlocy"},
  {"amean",    "amean(expr, xdim1, xdim2, ydim1, ydim2)  or  amean(expr, g)    (not weighted by latitude)", "amean(ts, lon=0, lon=360, lat=-90, lat=90)", NULL,
               "Mean over an area, all grid points alike.",
               "gradfuncamean"},
  {"amin",     "amin(expr, xdim1, xdim2, ydim1, ydim2)  or  amin(expr, g)", "amin(ts, lon=0, lon=360, lat=-90, lat=90)", NULL,
               "Smallest value in an area.",
               "gradfuncamin"},
  {"aminlocx", "aminlocx(expr, xdim1, xdim2, ydim1, ydim2)  or  aminlocx(expr, g)", "aminlocx(ts, x=1, x=72, y=1, y=46)", NULL,
               "Where the smallest value in an area is: its X as a grid number.",
               "gradfuncaminlocx"},
  {"aminlocy", "aminlocy(expr, xdim1, xdim2, ydim1, ydim2)  or  aminlocy(expr, g)", "aminlocy(ts, x=1, x=72, y=1, y=46)", NULL,
               "Where the smallest value in an area is: its Y as a grid number.",
               "gradfuncaminlocy"},
  {"asin",     "asin(expr)", NULL, NULL,
               "Arc sine, in radians.",
               "gradfuncasin"},
  {"asum",     "asum(expr, xdim1, xdim2, ydim1, ydim2)  or  asum(expr, g)", "asum(pr, lon=0, lon=360, lat=-90, lat=90)", NULL,
               "Sum over an area, times the size of the grid boxes in degrees.",
               "gradfuncasum"},
  {"asumg",    "asumg(expr, xdim1, xdim2, ydim1, ydim2)  or  asumg(expr, g)", "asumg(pr, lon=0, lon=360, lat=-90, lat=90)", NULL,
               "Sum over an area, all grid points alike.",
               "gradfuncasumg"},
  {"atan2",    "atan2(expr1, expr2)", "atan2(v, u)", NULL,
               "Angle whose tangent is expr1/expr2, in radians.",
               "gradfuncatan2"},
  {"atot",     "atot(expr, xdim1, xdim2, ydim1, ydim2)  or  atot(expr, g)", "atot(pr, lon=0, lon=360, lat=-90, lat=90)", NULL,
               "Sum over an area, times the size of the grid boxes on a sphere of radius 1.",
               "gradfuncatot"},
  {"ave",      "ave(expr, dim1, dim2 <,tinc> <,-b>)", "ave(ts, t=1, t=12)    ave(ts, lon=0, lon=360, -b)", NULL,
               "Mean along a dimension, weighted by the grid spacing. tinc takes every so many steps; -b keeps to the exact ends.",
               "gradfuncave"},
  {"cdiff",    "cdiff(expr, dim)", "cdiff(ts, x)", NULL,
               "Difference of the two neighbors along a dimension, for derivatives.",
               "gradfunccdiff"},
  {"coll2gr",  "coll2gr(collection# <,levels>)", "coll2gr(1, -u)", NULL,
               "A grid from a set of station profiles or time series (collect).",
               "gradfunccoll2gr"},
  {"const",    "const(expr, value <,-u|-a>)", "const(pr, 0, -u)", NULL,
               "The value where there are data; with -u where they are missing, with -a everywhere.",
               "gradfuncconst"},
  {"cos",      "cos(expr)", "cos(lat*3.1416/180)", NULL,
               "Cosine of radians.",
               "gradfunccos"},
  {"dimsize",  "dimsize(x|y|z|t|e <,file#>)    (full file dimension length)", "dimsize(x,1)*dimsize(y,1)", NULL,
               "Number of grid points of the file along a dimension.",
               "docs/DIMENSIONS.md"},
  {"eloop",    "eloop(expr)", NULL, NULL,
               "Calculate an expression for each member of an ensemble by itself.",
               "gradfunceloop"},
  {"esat",     "esat(T <,phase>)    (T in K; phase defaults to auto)", "esat(ta)", NULL,
               "Saturation vapor pressure in Pa, over water, ice, or as the temperature says.",
               "docs/SATURATION.md"},
  {"exp",      "exp(expr)", NULL, NULL,
               "The number e to the power of the expression.",
               "gradfuncexp"},
  {"fndlvl",   "fndlvl(expr, expr_to_find, lev1, lev2)", "fndlvl(ta, 273.15, lev=1000, lev=100)", NULL,
               "The level at which a variable has a value, such as the height of the freezing level.",
               "gradfuncfndlvl"},
  {"gint",     "gint(expr, dim1, dim2)", "gint(pr, t=1, t=12)", NULL,
               "Integral along a dimension: like ave, without dividing.",
               "gradfuncgint"},
  {"gr2stn",   "gr2stn(grid_expr, stn_expr <,-n>)  or  gr2stn(grid_expr, lon, lat <,-n>)", NULL, NULL,
               "Values of a grid at the places of stations, or at one place.",
               "gradfuncgr2stn"},
  {"grarea",   "grarea(expr)", "grarea(ts)", NULL,
               "Size of the grid boxes on a sphere of radius 1.",
               NULL},
  {"hcurl",    "hcurl(uexpr, vexpr)", "hcurl(u, v)", NULL,
               "Vorticity of a wind.",
               "gradfunchcurl"},
  {"hdivg",    "hdivg(uexpr, vexpr)", "hdivg(u, v)", NULL,
               "Divergence of a wind.",
               "gradfunchdivg"},
  {"if",       "if(logical_expr, then_expr, else_expr)", "if(ts>273.15, 1, 0)", NULL,
               "One expression where the condition holds, another where it does not.",
               "gradfuncif"},
  {"log",      "log(expr)", NULL, NULL,
               "Natural logarithm.",
               "gradfunclog"},
  {"log10",    "log10(expr)", NULL, NULL,
               "Logarithm to base 10.",
               "gradfunclog10"},
  {"lterp",    "lterp(source, dest)", "lterp(ts, ps.2)", NULL,
               "Interpolate one grid to the points of another.",
               "gradfunclterp"},
  {"mag",      "mag(uexpr, vexpr)", "mag(u, v)", NULL,
               "Speed of a wind: sqrt(u*u+v*v).",
               "gradfuncmag"},
  {"maskout",  "maskout(expr, mask)    (missing where mask < 0)", "maskout(ts, ts-273.15)", NULL,
               "Leave out the values where the mask is below 0.",
               "gradfuncmaskout"},
  {"max",      "max(expr, dim1, dim2 <,tinc>)", "max(ts, t=1, t=12)", NULL,
               "Largest value along a dimension.",
               "gradfuncmax"},
  {"maxloc",   "maxloc(expr, dim1, dim2 <,tinc>)", "maxloc(ts, t=1, t=12)", NULL,
               "Where along a dimension the largest value is, as a grid number.",
               "gradfuncmaxloc"},
  {"mean",     "mean(expr, dim1, dim2 <,tinc> <,-b>)", "mean(ts, t=1, t=12)", NULL,
               "Mean along a dimension, all grid points alike.",
               "gradfuncmean"},
  {"min",      "min(expr, dim1, dim2 <,tinc>)", "min(ts, t=1, t=12)", NULL,
               "Smallest value along a dimension.",
               "gradfuncmin"},
  {"minloc",   "minloc(expr, dim1, dim2 <,tinc>)", "minloc(ts, t=1, t=12)", NULL,
               "Where along a dimension the smallest value is, as a grid number.",
               "gradfuncminloc"},
  {"oabin",    "oabin(grid_expr, stn_expr <,-flag>)", NULL, NULL,
               "Station data on a grid: the mean of the stations in each box.",
               "gradfuncoabin"},
  {"oacres",   "oacres(grid_expr, stn_expr <,radii>)", NULL, NULL,
               "Station data on a grid by the Cressman analysis: weighted by distance, in several passes.",
               "gradfuncoacres"},
  {"pow",      "pow(expr1, expr2)", "pow(u, 2)", NULL,
               "expr1 to the power of expr2.",
               "gradfuncpow"},
  {"qvsat",    "qvsat(T, p <,phase>)    (T in K, p in Pa; phase defaults to auto)", "qvsat(ta, 100000)", NULL,
               "Saturation mixing ratio in kg/kg.",
               "docs/SATURATION.md"},
  {"roll",     "roll(expr, integer_shift, x|y)", "roll(ts, -1, x)", NULL,
               "Move a field by columns or rows, around the edge of the grid.",
               "docs/ROLL.md"},
  {"s2g1d",    "s2g1d(stn_expr)", NULL, NULL,
               "Time series or profile of a station as a grid.",
               "gradfuncs2g1d"},
  {"scorr",    "scorr(expr1, expr2, xdim1, xdim2, ydim1, ydim2)  or  scorr(expr1, expr2, g)", "scorr(ts, ts.2, lon=0, lon=360, lat=-90, lat=90)", NULL,
               "Correlation of two fields over an area.",
               "gradfuncscorr"},
  {"sin",      "sin(expr)", NULL, NULL,
               "Sine of radians.",
               "gradfuncsin"},
  {"skip",     "skip(expr, skipx <,skipy>)", "skip(u, 2, 2)", NULL,
               "Leave out grid points: take every so many, for arrows and barbs.",
               "gradfuncskip"},
  {"smth9",    "smth9(expr)", "smth9(ts)", NULL,
               "Smooth with the nine points around.",
               "gradfuncsmth9"},
  {"sqrt",     "sqrt(expr)", "sqrt(u*u+v*v)", NULL,
               "Square root.",
               "gradfuncsqrt"},
  {"sregr",    "sregr(expr1, expr2, xdim1, xdim2, ydim1, ydim2)  or  sregr(expr1, expr2, g)", NULL, NULL,
               "Regression of the second field on the first over an area.",
               "gradfuncsregr"},
  {"stnave",   "stnave(stn_expr, dim1, dim2 <,-m count>)", NULL, NULL,
               "Mean over time of station data.",
               "gradfuncstnave"},
  {"stnmax",   "stnmax(stn_expr, dim1, dim2 <,-m count>)", NULL, NULL,
               "Largest value over time of station data.",
               "gradfuncstnmax"},
  {"stnmin",   "stnmin(stn_expr, dim1, dim2 <,-m count>)", NULL, NULL,
               "Smallest value over time of station data.",
               "gradfuncstnmin"},
  {"sum",      "sum(expr, dim1, dim2 <,tinc> <,-b>)", "sum(pr, t=1, t=12)", NULL,
               "Sum along a dimension, weighted by the grid spacing.",
               "gradfuncsum"},
  {"sumg",     "sumg(expr, dim1, dim2 <,tinc> <,-b>)", "sumg(pr, t=1, t=12)", NULL,
               "Sum along a dimension, all grid points alike.",
               "gradfuncsumg"},
  {"tan",      "tan(expr)", NULL, NULL,
               "Tangent of radians.",
               "gradfunctan"},
  {"tcorr",    "tcorr(series, expr, tdim1, tdim2)    (series: one value for each time)", "tcorr(aave(ts,g), pr, t=1, t=60)", NULL,
               "Correlation over time of a series with each grid point.",
               "gradfunctcorr"},
  {"tloop",    "tloop(expr)", "tloop(aave(ts, lon=0, lon=360, lat=-90, lat=90))", NULL,
               "Calculate an expression for each time by itself, for a time series of area means.",
               "gradfunctloop"},
  {"tmave",    "tmave(weight, expr, tdim1, tdim2)    (weight: one value for each time)", NULL, NULL,
               "Mean over time with a weight for each time; times with a missing weight are left out.",
               "gradfunctmave"},
  {"tregr",    "tregr(series, expr, tdim1, tdim2)    (series: one value for each time)", "tregr(aave(ts,g), pr, t=1, t=60)", NULL,
               "Regression over time of each grid point on a series.",
               "gradfunctregr"},
  {"tvrh2q",   "tvrh2q(tv_expr, rh_expr)", NULL, NULL,
               "Mixing ratio in g/g from virtual temperature in K and relative humidity in percent.",
               "gradfunctvrh2q"},
  {"tvrh2t",   "tvrh2t(tv_expr, rh_expr)", NULL, NULL,
               "Temperature from virtual temperature in K and relative humidity in percent.",
               "gradfunctvrh2t"},
  {"vint",     "vint(ps_expr, expr, top)", "vint(ps, q, 300)", NULL,
               "Mass-weighted integral from the surface to a pressure level, as for precipitable water.",
               "gradfuncvint"},
  {"zint",     "zint(expr <,bottom <,top>>)    (height-coordinate bounds)", "zint(qv*rhobar, 0, 5000)", NULL,
               "Integral over height, for files with levels in metres.",
               "docs/ZINT.md"},
  {"zslice",   "zslice(expr, index_map)    (one-based Z indices)", "zslice(th, topo)", NULL,
               "The value at a level number that may differ from point to point.",
               "docs/ZSLICE.md"},
  {NULL,NULL,NULL,NULL,NULL,NULL}
};

/* The language of scripts */

static const struct gahelp lang[] = {
  {"break",       "break", NULL, NULL,
               "Leave the loop.",
               "script"},
  {"close",       "rc = close(file)", NULL, NULL,
               "Close a file that read or write opened.",
               "script"},
  {"continue",    "continue", NULL, NULL,
               "Go on with the next turn of the loop.",
               "script"},
  {"dimsize",     "dimsize('x'|'y'|'z'|'t'|'e' <,file#>)", "nx = dimsize('x')", NULL,
               "In a script: the number of grid points of the file along a dimension.",
               "docs/DIMENSIONS.md"},
  {"exit",        "exit <value>", NULL, NULL,
               "End the script.",
               "script"},
  {"function",    "function name(argument, argument)", "function half(x)  then  return x/2", NULL,
               "A function of your own, further down in the script. Called as y = half(3). Names that begin with _ are known everywhere in the script.",
               "script"},
  {"gsfallow",    "rc = gsfallow('on')", NULL, NULL,
               "Let the script use functions from .gsf files, such as zinterp.",
               "script"},
  {"gsfpath",     "rc = gsfpath(directories)", NULL, NULL,
               "Where to look for .gsf files.",
               "script"},
  {"if",          "if (condition) ... else ... endif", "if (t = 1 | t > 24)", NULL,
               "Conditions: = != < <= > >=, & for and, | for or.",
               "script"},
  {"math_abs",    "math_abs(x)", NULL, NULL,
               "Absolute value.",
               "script"},
  {"math_acos",   "math_acos(x)", NULL, NULL,
               "Arc cosine, in radians.",
               "script"},
  {"math_acosh",  "math_acosh(x)", NULL, NULL,
               "Inverse hyperbolic cosine.",
               "script"},
  {"math_asin",   "math_asin(x)", NULL, NULL,
               "Arc sine, in radians.",
               "script"},
  {"math_asinh",  "math_asinh(x)", NULL, NULL,
               "Inverse hyperbolic sine.",
               "script"},
  {"math_atan",   "math_atan(x)", NULL, NULL,
               "Arc tangent, in radians.",
               "script"},
  {"math_atan2",  "math_atan2(y, x)", NULL, NULL,
               "Angle whose tangent is y/x, in radians.",
               "script"},
  {"math_atanh",  "math_atanh(x)", NULL, NULL,
               "Inverse hyperbolic tangent.",
               "script"},
  {"math_cos",    "math_cos(x)", NULL, NULL,
               "Cosine of radians.",
               "script"},
  {"math_cosh",   "math_cosh(x)", NULL, NULL,
               "Hyperbolic cosine.",
               "script"},
  {"math_exp",    "math_exp(x)", NULL, NULL,
               "The number e to the power of x.",
               "script"},
  {"math_fmod",   "math_fmod(x, y)", NULL, NULL,
               "What is left of x/y, with decimals.",
               "script"},
  {"math_format", "math_format(format, x)", "math_format('%03.0f', 7)  gives 007", NULL,
               "A number in a format of C.",
               "script"},
  {"math_int",    "math_int(x)", NULL, NULL,
               "The number without its decimals.",
               "script"},
  {"math_log",    "math_log(x)", NULL, NULL,
               "Natural logarithm.",
               "script"},
  {"math_log10",  "math_log10(x)", NULL, NULL,
               "Logarithm to base 10.",
               "script"},
  {"math_mod",    "math_mod(x, y)", NULL, NULL,
               "What is left of x/y, of whole numbers.",
               "script"},
  {"math_nint",   "math_nint(x)", NULL, NULL,
               "The nearest whole number.",
               "script"},
  {"math_pow",    "math_pow(x, y)", NULL, NULL,
               "x to the power of y.",
               "script"},
  {"math_sin",    "math_sin(x)", NULL, NULL,
               "Sine of radians.",
               "script"},
  {"math_sinh",   "math_sinh(x)", NULL, NULL,
               "Hyperbolic sine.",
               "script"},
  {"math_sqrt",   "math_sqrt(x)", NULL, NULL,
               "Square root.",
               "script"},
  {"math_strlen", "math_strlen(text)", NULL, NULL,
               "The number of characters. The same as strlen.",
               "script"},
  {"math_tan",    "math_tan(x)", NULL, NULL,
               "Tangent of radians.",
               "script"},
  {"math_tanh",   "math_tanh(x)", NULL, NULL,
               "Hyperbolic tangent.",
               "script"},
  {"prompt",      "prompt 'text'", NULL, NULL,
               "Print a text and stay on its line, for pull.",
               "script"},
  {"pull",        "pull name", NULL, NULL,
               "Wait for a line to be typed, and put it into a variable.",
               "script"},
  {"read",        "result = read(file)", "line = sublin(result,2)  while  sublin(result,1) = 0", NULL,
               "The next line of a text file. The first line of what it returns is 0 as long as there is one, 2 at the end of the file.",
               "script"},
  {"return",      "return <value>", NULL, NULL,
               "End a function, or the script.",
               "script"},
  {"say",         "say 'text'", "say 'T = 't", NULL,
               "Print a text. What stands next to each other is joined.",
               "script"},
  {"strlen",      "strlen(text)", NULL, NULL,
               "The number of characters.",
               "script"},
  {"sublin",      "sublin(text, n)", "sublin(result, 2)", NULL,
               "A line of a text by its number.",
               "script"},
  {"substr",      "substr(text, first, how_many)", "substr('00Z01JAN2020', 4, 5)  gives 01JAN", NULL,
               "Part of a text.",
               "script"},
  {"subwrd",      "subwrd(text, n)", "subwrd(result, 4)", NULL,
               "A word of a text by its number.",
               "script"},
  {"sys",         "sys(command)", "sys('ls *.nc')", NULL,
               "Run a command of the shell. Returns what it prints.",
               "script"},
  {"valnum",      "valnum(text)", NULL, NULL,
               "Is it a number? 0 no, 1 a whole one, 2 one with decimals.",
               "script"},
  {"while",       "while (condition) ... endwhile", "while (t <= 24)", NULL,
               "Repeat as long as the condition holds.",
               "script"},
  {"wrdpos",      "wrdpos(text, n)", NULL, NULL,
               "Where a word begins, counted in characters.",
               "script"},
  {"write",       "rc = write(file, text <, append>)", NULL, NULL,
               "Write a line to a text file. With append, after what is there.",
               "script"},
  {NULL,NULL,NULL,NULL,NULL,NULL}
};

static const struct gahelp *tables[] = {cmds, sets, qrys, funcs, draws, lang};
#define NTABLES 6

static const struct gahelp *find (const struct gahelp *t, const char *name) {
  if (name==NULL) return (NULL);
  for (; t->name; t++) if (!strcmp(t->name,name)) return (t);
  return (NULL);
}

const char *gahelpname (gaint kind, gaint i) {
const struct gahelp *t;
gaint n;
  if (kind<0 || kind>=NTABLES || i<0) return (NULL);
  t = tables[kind];
  for (n=0; t[n].name && n<i; n++) ;
  return (t[n].name);
}

const char *gahelpwords (gaint kind, const char *name) {
const struct gahelp *h;
  if (kind<0 || kind>=NTABLES) return (NULL);
  h = find(tables[kind],name);
  return (h ? h->words : NULL);
}

/* ---- what failed while a command ran ---- */

static const char *failfn="";            /* the first function that failed */
static const char *badname="";           /* a name that is neither variable nor function */
static gaint failed;                     /* the command failed, though it says it did not */

void gahelpclear (void) {
  failfn = "";
  badname = "";
  failed = 0;
}

/* What went wrong: 1, a name that is neither a variable nor a function;
   2, a function that failed; 3, the command failed but returns success, as
   query and draw do with an unknown option. */

void gahelpnote (gaint what, const char *name) {
  if (what==3) failed = 1;
  if (name==NULL) return;
  if (what==1 && !*badname) badname = gakeep(name,strlen(name));
  if (what==2 && !*failfn) failfn = gakeep(name,strlen(name));
}

/* ---- the hints ---- */

static void say (const struct gahelp *h) {
char line[512];
  snprintf(line,sizeof(line),"  Usage: %s\n",h->usage);
  gaprnt(0,line);
  if (h->example) {
    snprintf(line,sizeof(line),"  e.g.   %s\n",h->example);
    gaprnt(0,line);
  }
}

/* How many edits turn a into b (insertions, deletions, substitutions and
   swaps of neighbours), up to 3; more counts as 3. */

static gaint edits (const char *a, const char *b) {
gaint la,lb,i,j,c,d[33][33];
  while (*a && *a==*b) { a++; b++; }             /* only where they differ */
  la = strlen(a); lb = strlen(b);
  while (la>0 && lb>0 && a[la-1]==b[lb-1]) { la--; lb--; }
  if (la>32 || lb>32) return (3);
  if (la-lb>2 || lb-la>2) return (3);
  for (i=0; i<=la; i++) d[i][0] = i;
  for (j=0; j<=lb; j++) d[0][j] = j;
  for (i=1; i<=la; i++) {
    for (j=1; j<=lb; j++) {
      c = d[i-1][j-1] + (a[i-1]!=b[j-1]);
      if (d[i-1][j]+1<c) c = d[i-1][j]+1;
      if (d[i][j-1]+1<c) c = d[i][j-1]+1;
      if (i>1 && j>1 && a[i-1]==b[j-2] && a[i-2]==b[j-1] && d[i-2][j-2]+1<c) c = d[i-2][j-2]+1;
      d[i][j] = c;
    }
  }
  return (d[la][lb]>3 ? 3 : d[la][lb]);
}

/* The names closest to word: from table t, and with vars from the open
   files' variables and the defined ones too. They follow "Did you mean:";
   when the closest is in t, its usage follows that. Gives how many. */

struct near { const char *name; gaint d; const struct gahelp *h; };

static void consider (struct near *best, gaint *n, const char *name, const struct gahelp *h,
                      const char *word) {
gaint d,i,j;
  d = edits(word,name);
  if (d==0 || d>=3 || (strlen(word)<=3 && d>1)) return;
  for (i=0; i<*n; i++) if (!strcmp(best[i].name,name)) return;
  for (i=0; i<*n && best[i].d<=d; i++) ;
  if (i>=3) return;
  for (j=(*n<3 ? *n : 2); j>i; j--) best[j] = best[j-1];
  best[i].name = gakeep(name,strlen(name));
  best[i].d = d;
  best[i].h = h;
  if (*n<3) (*n)++;
}

static gaint suggest (const char *word, const struct gahelp *t, gaint vars, struct gacmn *pcm) {
struct near best[3];
struct gafile *pfi;
struct gadefn *pdf;
gaint n=0,i,v;

  for (; t && t->name; t++) consider(best,&n,t->name,t,word);
  if (vars && pcm) {
    for (pfi=pcm->pfi1; pfi; pfi=pfi->pforw)
      for (v=0; v<pfi->vnum; v++) consider(best,&n,pfi->pvar1[v].abbrv,NULL,word);
    for (pdf=pcm->pdf1; pdf; pdf=pdf->pforw) consider(best,&n,pdf->abbrv,NULL,word);
  }
  if (n==0) return (0);
  gaprnt(0,"  Did you mean:");
  for (i=0; i<n; i++) {
    gaprnt(0,i ? ", " : " ");
    gaprnt(0,best[i].name);
  }
  gaprnt(0,"?\n");
  if (best[0].h) say(best[0].h);
  return (n);
}

/* The function whose argument list is open at the end of expr, as in
   "mean(ts,t=1": the one the expression broke off in. */

static gaint openfunc (const char *expr, char *name, size_t n) {
char stack[16][32],word[32];
gaint depth=0,i;
const char *p;
  for (p=expr; *p; ) {
    if (isalpha((unsigned char)*p)) {
      for (i=0; (isalnum((unsigned char)*p) || *p=='_') && i<31; p++) word[i++] = tolower((unsigned char)*p);
      word[i] = '\0';
      while (isalnum((unsigned char)*p) || *p=='_') p++;
      while (*p==' ') p++;
      if (*p=='(') {
        if (depth<16) snprintf(stack[depth],32,"%s",word);
        depth++;
        p++;
      }
      continue;
    }
    if (*p=='(') { if (depth<16) stack[depth][0] = '\0'; depth++; }
    else if (*p==')' && depth>0) depth--;
    p++;
  }
  while (depth>0) {
    depth--;
    if (depth<16 && stack[depth][0] && find(funcs,stack[depth])) {
      snprintf(name,n,"%s",stack[depth]);
      return (1);
    }
  }
  return (0);
}

/* After an expression failed (display, define). */

static void hintexpr (const char *expr, struct gacmn *pcm) {
const struct gahelp *h;
char name[32];

  if (badname[0]) {                 /* neither variable nor function */
    suggest(badname,funcs,1,pcm);
    return;
  }
  if (failfn[0] && (h=find(funcs,failfn))!=NULL) {
    say(h);
    return;
  }
  if (expr && openfunc(expr,name,sizeof(name)) && (h=find(funcs,name))!=NULL) say(h);
}

/* After a command typed at the prompt failed: com is the command line,
   in lower case. */

gaint gahelpfailed (void) {
  return (failed);
}

void gahelpafter (char *com, struct gacmn *pcm) {
char w1[32],w2[32],*p,*e;
const struct gahelp *h;
gaint i;

  for (i=strlen(com); i>0 && (com[i-1]=='\n' || com[i-1]=='\r'); i--) com[i-1] = '\0';   /* from a program (-u) */
  for (p=com; *p==' '; p++) ;
  for (i=0; p[i] && p[i]!=' ' && i<31; i++) w1[i] = p[i];
  w1[i] = '\0';
  for (p+=i; *p==' '; p++) ;
  for (i=0; p[i] && p[i]!=' ' && i<31; i++) w2[i] = p[i];
  w2[i] = '\0';

  /* define name = expression, or just name = expression */
  e = strchr(com,'=');
  if (!strcmp(w1,"define") || strchr(w1,'=') || w2[0]=='=') {
    if (e) hintexpr(e+1,pcm);
    else say(find(cmds,"define"));
    return;
  }
  if (!strcmp(w1,"d") || !strcmp(w1,"display")) {
    if (*p) hintexpr(p,pcm);
    else say(find(cmds,"display"));
    return;
  }
  if (!strcmp(w1,"set")) {
    if (w2[0]=='\0') { say(find(cmds,"set")); return; }
    if ((h=find(sets,w2))!=NULL) { say(h); return; }
    if (!gaisoption(w2) && !suggest(w2,sets,0,NULL)) say(find(cmds,"set"));
    return;
  }
  if (!strcmp(w1,"q") || !strcmp(w1,"query")) {
    if ((h=find(qrys,w2))!=NULL) { say(h); return; }
    suggest(w2,qrys,0,NULL);
    return;
  }
  if (!strcmp(w1,"draw")) {
    if ((h=find(draws,w2))!=NULL) { say(h); return; }
    if (!suggest(w2,draws,0,NULL)) say(find(cmds,"draw"));
    return;
  }
  if (!strcmp(w1,"run") || !strcmp(w1,"exec")) return;   /* the script's own errors */
  if ((h=find(cmds,w1))!=NULL) { say(h); return; }
  suggest(w1,cmds,0,NULL);
}

/* ---- help <name> ---- */

/* The tables, as help names them. Their commands begin with word. */

static const struct { const char *word,*topic,*title; gaint kind; } parts[] = {
  {"",      "commands",  "Commands:",                               GAHELP_CMD},
  {"set ",  "set",       "Settings (set ...):",                     GAHELP_SET},
  {"q ",    "query",     "What q tells:",                           GAHELP_QUERY},
  {"draw ", "draw",      "What draw adds to the page:",             GAHELP_DRAW},
  {"",      "functions", "Functions in expressions, as in d ave(...):", GAHELP_FUNC},
  {"",      "language",  "The language of scripts:",                GAHELP_LANG}
};
#define NPARTS ((gaint)(sizeof(parts)/sizeof(parts[0])))
#define HELPMAX 80                 /* lines of a script's own text */

struct helptext {
  char **line;
  gaint n,max;
};

/* As isspace, which on macOS also takes some bytes within a character of UTF-8 for one */

static gaint blank (char c) {
  return (c==' ' || (c>='\t' && c<='\r'));
}

/* The first n characters of a line, less any blanks at the end. Tabs go to every
   eighth column, counted from at. */

static void addline (struct helptext *t, const char *from, size_t n, size_t at) {
char **more,*line;
size_t i,k;
  while (n && blank(from[n-1])) n--;
  if (n==0 && (t->n==0 || t->line[t->n-1][0]=='\0')) return;          /* one blank line will do */
  if (t->n==t->max) {
    more = (char **)realloc(t->line,sizeof(char *)*(t->max+100));
    if (more==NULL) return;
    t->line = more;
    t->max += 100;
  }
  line = (char *)malloc(8*n+1);
  if (line==NULL) return;
  for (i=k=0; i<n; i++) {
    if (from[i]!='\t') line[k++] = from[i];
    else do line[k++] = ' '; while ((at+k)%8);
  }
  line[k] = '\0';
  t->line[t->n++] = line;
}

/* Takes away what all lines from the given one on are indented by */

static void unindent (struct helptext *t, gaint from) {
size_t n,least=1000;
gaint i;
  for (i=from; i<t->n; i++) if (t->line[i][0]) {
    n = strspn(t->line[i]," ");
    if (n<least) least = n;
  }
  for (i=from; i<t->n; i++) if (t->line[i][0]) memmove(t->line[i],t->line[i]+least,strlen(t->line[i]+least)+1);
}

static void droptext (struct helptext *t) {
  while (t->n>0) free(t->line[--t->n]);
  free(t->line);
  t->line = NULL;
  t->max = 0;
}

static const char *lineend (const char *p) {
  while (*p && *p!='\n') p++;
  return (p);
}

/* Does a line begin with this word? Returns what follows it, or NULL. */

static const char *after (const char *p, const char *word) {
  while (*p==' ' || *p=='\t') p++;
  while (*word) if (tolower((unsigned char)*p++)!=*word++) return (NULL);
  return (isalnum((unsigned char)*p) || *p=='_' ? NULL : p);
}

/* What a say statement prints: its texts in quotes, and for a variable the text
   that it gets somewhere in the script, as in _version = '1.2' */

static void addsay (struct helptext *t, const char *p, const char *script) {
char out[1024],name[64];
size_t n=0,k;
const char *l,*v;
char quote;
  while (*p && *p!='\n' && *p!=';' && n<sizeof(out)-1) {
    if (*p=='\'' || *p=='"') {
      quote = *p++;
      while (*p && *p!='\n' && *p!=quote && n<sizeof(out)-1) out[n++] = *p++;
      if (*p==quote) p++;
    } else if (isalpha((unsigned char)*p) || *p=='_') {
      for (k=0; isalnum((unsigned char)*p) || *p=='_' || *p=='.'; p++)
        if (k<sizeof(name)-1) name[k++] = tolower((unsigned char)*p);
      name[k] = '\0';
      for (l=script; *l; l=lineend(l), l+=*l=='\n') {
        v = after(l,name);
        if (v==NULL) continue;
        while (*v==' ') v++;
        if (*v++!='=') continue;
        while (*v==' ') v++;
        if (*v!='\'' && *v!='"') continue;
        quote = *v++;
        while (*v && *v!='\n' && *v!=quote && n<sizeof(out)-1) out[n++] = *v++;
        break;
      }
    } else p++;
  }
  addline(t,out,n,0);
}

/* What a script prints of its own when it is used wrongly: the say statements of its
   function help or usage. Returns whether there is one. */

static gaint fromfunction (struct helptext *t, const char *script) {
const char *p,*s,*name;
char word[64];
size_t k;
gaint in=0;
  for (p=script; *p; p=lineend(p), p+=*p=='\n') {
    s = after(p,"function");
    if (s) {
      if (in) break;
      while (*s==' ' || *s=='\t') s++;
      for (name=s, k=0; (isalnum((unsigned char)*s) || *s=='_') && k<sizeof(word)-1; s++) word[k++] = tolower((unsigned char)*s);
      word[k] = '\0';
      in = name!=s && ((strstr(word,"help") && !strstr(word,"helper")) || strstr(word,"usage") || strstr(word,"syntax"));
    }
    else if (in && after(p,"return") && *p!=' ' && *p!='\t') break;
    else if (in && (s=after(p,"say"))!=NULL) addsay(t,s,script);
  }
  return (t->n>1);
}

/* Is this word anywhere in the text, in capitals or not? */

static gaint mentions (const struct helptext *t, const char *word) {
gaint i;
const char *p;
size_t n=strlen(word);
  for (i=0; i<t->n; i++)
    for (p=t->line[i]; *p; p++) if (!strncasecmp(p,word,n)) return (1);
  return (0);
}

/* A row of say statements that tells the usage, as scripts have where an argument is missing */

static gaint fromsay (struct helptext *t, const char *script) {
struct helptext row={NULL,0,0};
const char *p,*s;
gaint i;
  for (p=script; ; p=lineend(p), p+=*p=='\n') {
    s = *p ? after(p,"say") : NULL;
    if (s) { addsay(&row,s,script); continue; }
    if (*p=='*') continue;
    for (s=p; *s!='\n' && blank(*s); s++) ;
    if (*s=='\n') continue;
    if (mentions(&row,"usage") || mentions(&row,"synopsis")) break;
    droptext(&row);
    if (*p=='\0') return (0);
  }
  for (i=0; i<row.n; i++) addline(t,row.line[i],strlen(row.line[i]),0);
  droptext(&row);
  return (1);
}

/* The comments that it begins with. Returns how many lines have a text; few of them after
   the line with function are only remarks on the code. */

static gaint fromcomments (struct helptext *t, const char *script) {
const char *p,*s,*e;
gaint n=0,inside=0;
  for (p=script; *p; p=lineend(p), p+=*p=='\n') {
    e = lineend(p);
    if (*p!='*' && *p!='#') {
      for (s=p; s<e && blank(*s); s++) ;
      if (s==e) addline(t,"",0,0);
      else if (after(p,"function")) {
        if (n) break;
        inside = 1;
      }
      else if (strncmp(s,"_version",8)) break;
      continue;
    }
    /* the text within rows and frames of stars */
    for (s=p; s<e && (*s=='*' || *s=='#'); s++) ;
    while (e>s && blank(e[-1])) e--;
    while (e>s+1 && e[-1]=='*' && (e[-2]=='*' || blank(e[-2]))) e--;
    while (e>s && blank(e[-1])) e--;
    if (strspn(s," \t*#=-_~+.")>=(size_t)(e-s)) addline(t,"",0,0);
    else if (strncmp(s," $Id",4)) { addline(t,s,(size_t)(e-s),(size_t)(s-p)); n++; }
  }
  return (inside && n<3 ? 0 : n);
}

/* What a script says of itself */

static void scripttext (struct helptext *t, FILE *f) {
char *script;
size_t n;
gaint i;
  t->line = NULL;
  t->n = t->max = 0;
  script = (char *)malloc(1000001);
  if (script==NULL) return;
  n = fread(script,1,1000000,f);
  script[n] = '\0';
  if (!fromfunction(t,script)) {
    droptext(t);
    if (!fromcomments(t,script)) droptext(t);
    unindent(t,0);
    if (!mentions(t,"usage")) {
      addline(t,"",0,0);
      i = t->n;
      fromsay(t,script);
      unindent(t,i);
    }
  }
  else unindent(t,0);
  while (t->n && t->line[t->n-1][0]=='\0') free(t->line[--t->n]);
  free(script);
}

/* Who wrote it, and when, is not what it does */

static gaint isabout (const char *s) {
static const char *no[] = {"written by","done by","by ","(c)","copyright","author","version","modified","last ",NULL};
gaint i;
  if (strchr(s,'@') || isdigit((unsigned char)*s)) return (0);
  for (i=0; no[i]; i++) if (!strncasecmp(s,no[i],strlen(no[i]))) return (0);
  return (1);
}

/* The first sentence that tells what a script does: "name - what" where it has that */

static void firstline (const struct helptext *t, const char *name, char *out, size_t max) {
const char *s,*p;
size_t n=strlen(name),len;
gaint i;
  *out = '\0';
  for (i=0; i<t->n && i<12; i++) {
    for (s=t->line[i]; blank(*s); s++) ;
    len = strlen(s);
    if (!strncasecmp(s,name,n) && (p=strstr(s," - "))!=NULL) { s = p+3; break; }
    if (len<8 || (len<30 && s[len-1]==':') || !isabout(s)) continue;
    if (!strncasecmp(s,name,n) && (s[n]=='\0' || !strncmp(s+n,".gs",3))) continue;            /* only its name, */
    if (!strchr(s,' ') && !strcmp(s+len-3,".gs")) continue;                                   /* or another */
    break;
  }
  if (i==t->n || i==12) return;
  for (; ; ) {
    len = strlen(out);
    snprintf(out+len,max-len,"%s%s",len ? " " : "",s);
    if ((p=strstr(out,". "))!=NULL) out[p-out+1] = '\0';                     /* one sentence */
    len = strlen(out);
    if (len==0 || strchr(".:;",out[len-1]) || ++i>=t->n) break;
    for (s=t->line[i]; blank(*s); s++) ;
    if (*s=='\0' || !(islower((unsigned char)*s) || strchr("\"'(<",*s)) || !isabout(s) ||
        s[strlen(s)-1]==':' || len+strlen(s)>150) break;    /* another */
  }
  if (len>160) {                                                         /* not within a character */
    for (len=160; len && (out[len]&0xC0)==0x80; len--) ;
    snprintf(out+len,max-len,"...");
  }
  else if (len && (out[len-1]==':' || out[len-1]==';')) out[len-1] = '\0';
}

static void galine (const char *format, const char *a, const char *b) {
char line[1400];
  if (snprintf(line,sizeof(line),format,a,b)>=(int)sizeof(line)) strcpy(line+sizeof(line)-5,"...\n");
  gaprnt(2,line);
}

/* One command, setting, or function */

static void tell (const struct gahelp *h, const char *word) {
char line[600];
const char *p;
size_t n;
  snprintf(line,sizeof(line),"%s%s",word,h->name);
  galine("%s:  %s\n",line,h->what);
  galine("  Usage: %s\n",h->usage,"");
  if (h->example) galine("  e.g.   %s\n",h->example,"");
  if (h->words && strstr(h->usage,"...")) {                       /* the usage has only some of them */
    for (p=h->words; *p; p+=n) {
      while (*p==' ') p++;
      n = strlen(p);
      if (n>90) for (n=90; n && p[n]!=' '; n--) ;
      snprintf(line,sizeof(line),"%.*s",(int)n,p);
      galine(p==h->words ? "  Words: %s\n" : "         %s\n",line,"");
      if (n==0) break;
    }
  }
  if (h->page && !strncmp(h->page,"docs/",5))
    galine("  More:  https://github.com/Lance798/opengrads-hpc/blob/main/%s\n",h->page,"");
  else if (h->page)
    galine("  More:  http://cola.gmu.edu/grads/gadoc/%s.html\n",h->page,"");
}

static gaint tellscript (const char *name) {
struct helptext t;
char *path,*with,low[256];
size_t n=strlen(name);
gaint i;
FILE *f;
  with = (char *)malloc(n+4);
  if (with==NULL) return (0);
  strcpy(with,name);
  if (n<3 || strcmp(name+n-3,".gs")) strcat(with,".gs");
  f = gsfind(with,&path);
  free(with);
  if (f==NULL) return (0);
  scripttext(&t,f);
  fclose(f);
  n = strlen(name);
  if (n>3 && !strcmp(name+n-3,".gs")) n -= 3;
  while (n>0 && memchr(name,'/',n)) { name++; n--; }                        /* without the directories */
  snprintf(low,sizeof(low),"%.*s",(int)n,name);
  galine("%s:  a script, %s\n",low,path);
  for (i=0; i<t.n && i<HELPMAX; i++) galine("%s%s\n",t.line[i][0] ? "  " : "",t.line[i]);
  if (t.n>HELPMAX) galine("  ... and more in the file\n","","");
  if (t.n==0) galine("  It has no description.\n","","");
  droptext(&t);
  free(path);
  return (1);
}

/* A line on something, unless it lacks one of the words asked for (two, or none) */

static void addabout (struct helptext *out, const char *name, const char *what, char (*with)[64]) {
char text[700],low[700];
size_t i;
gaint k;
  snprintf(text,sizeof(text),"  %-16s %s",name,what);
  for (i=0; text[i]; i++) low[i] = tolower((unsigned char)text[i]);
  low[i] = '\0';
  for (k=0; with && k<2; k++) if (with[k][0] && !strstr(low,with[k])) return;
  addline(out,text,strlen(text),0);
}

static void addtable (struct helptext *out, gaint k, char (*with)[64]) {
const struct gahelp *h;
char name[80];
  for (h=tables[parts[k].kind]; h->name; h++) {
    snprintf(name,sizeof(name),"%s%s",parts[k].word,h->name);
    addabout(out,name,h->what,with);
  }
}

static int byname (const void *a, const void *b) {
  return (strcmp(*(char *const *)a,*(char *const *)b));
}

/* The files of the scripts in a list of directories, in order */

static void scriptnames (struct helptext *names, char *list) {
struct dirent *e;
char *dir;
size_t n;
DIR *d;
  while ((dir=gsdirnxt(&list))!=NULL) {
    d = opendir(dir);
    while (d && (e=readdir(d))!=NULL) {
      n = strlen(e->d_name);
      if (n>3 && *e->d_name!='.' && !strcmp(e->d_name+n-3,".gs")) addline(names,e->d_name,n,0);
    }
    if (d) closedir(d);
    free(dir);
  }
  if (names->n) qsort(names->line,names->n,sizeof(char *),byname);
}

/* These scripts, each with the line that tells most of it. It is the one that would run: a
   name counts once. */

static void addscripts (struct helptext *out, char *list, char (*with)[64]) {
struct helptext names={NULL,0,0},t;
char *dir,*path,first[400];
size_t n;
gaint k;
FILE *f;
  scriptnames(&names,list);
  for (k=0; k<names.n; k++) {
    if (k && !strcmp(names.line[k],names.line[k-1])) continue;
    f = gsfind(names.line[k],&path);
    if (f==NULL) continue;
    scripttext(&t,f);
    fclose(f);
    free(path);
    dir = names.line[k];
    n = strlen(dir)-3;
    dir[n] = '\0';
    firstline(&t,dir,first,sizeof(first));
    addabout(out,dir,first,with);
    dir[n] = '.';
    droptext(&t);
  }
  droptext(&names);
}

/* What has this word among those that may follow it, as set gxout has shaded. The names go
   to out; h becomes the first of them. */

static gaint haveword (const char *word, char *out, size_t max, const struct gahelp **h, const char **begin) {
const struct gahelp *t;
const char *p;
size_t n=strlen(word);
gaint k,found=0;
  *out = '\0';
  for (k=0; n && k<NPARTS; k++)
    for (t=tables[parts[k].kind]; t->name; t++)
      for (p=t->words; p && (p=strstr(p,word))!=NULL; p+=n)
        if ((p==t->words || p[-1]==' ') && (p[n]=='\0' || p[n]==' ')) {
          if (found==0) { *h = t; *begin = parts[k].word; }
          if (found++<12)
            snprintf(out+strlen(out),max-strlen(out),"%s%s%s",found>1 ? ", " : "",parts[k].word,t->name);
          else if (found==13) snprintf(out+strlen(out),max-strlen(out),", ...");
          break;
        }
  return (found);
}

static void printtext (struct helptext *t) {
gaint i;
  for (i=0; i<t->n; i++) galine("%s\n",t->line[i],"");
  droptext(t);
}

/* The names closest to one that is nowhere: one letter off, or two in a longer word */

static void suggestany (const char *word) {
struct helptext names={NULL,0,0};
struct near best[3];
const struct gahelp *h;
char line[256];
gaint n=0,k,i;
  for (k=0; k<NPARTS; k++)
    for (h=tables[parts[k].kind]; h->name; h++) consider(best,&n,h->name,h,word);
  scriptnames(&names,getenv("GASCRP"));
  for (i=0; i<names.n; i++) {
    names.line[i][strlen(names.line[i])-3] = '\0';
    consider(best,&n,names.line[i],NULL,word);
  }
  droptext(&names);
  if (n==0 || (best[0].d>1 && strlen(word)<6)) return;
  snprintf(line,sizeof(line),"Did you mean:");
  for (i=0; i<n && best[i].d==best[0].d; i++) {
    for (k=0; best[i].h && k<NPARTS-1 && find(tables[parts[k].kind],best[i].name)!=best[i].h; k++) ;
    snprintf(line+strlen(line),sizeof(line)-strlen(line),"%s %s%s",i ? "," : "",best[i].h ? parts[k].word : "",best[i].name);
  }
  galine("%s?\n",line,"");
}

/* help <name>: a command, a setting, a function, or a script; or the name of a whole
   part: commands, set, query, draw, functions, language, scripts. When nothing has
   the name, those that mention it. */

gaint gahelptopic (const char *topic, struct gacmn *pcm) {
struct helptext out={NULL,0,0};
char word[2][64],names[600],script[4096],*p;
const struct gahelp *h;
const char *begin,*file;
size_t n;
gaint i,k,part=-1,found=0;

  p = (char *)topic;
  while (blank(*p)) p++;
  if (!gahome(p,script,sizeof(script))) snprintf(script,sizeof(script),"%s",p);
  for (n=0; script[n] && !blank(script[n]) && script[n]!='('; n++) ;
  script[n] = '\0';                                                     /* ave(ts,... is ave */
  for (i=0; i<2; i++) {
    while (blank(*p)) p++;
    for (n=0; *p && !blank(*p) && *p!='('; p++)
      if (n<sizeof(word[0])-1) word[i][n++] = tolower((unsigned char)*p);
    word[i][n] = '\0';
    while (*p && !blank(*p)) p++;
  }
  if (!strcmp(word[0],"q")) strcpy(word[0],"query");

  for (k=0; k<NPARTS; k++) if (!strcmp(word[0],parts[k].topic)) part = k;
  if (word[1][0] && part>=1 && part<=3) {                          /* help set gxout */
    h = find(tables[parts[part].kind],word[1]);
    if (h) { tell(h,parts[part].word); return (0); }
    galine("%shas no option %s.\n",parts[part].word,word[1]);
    suggest(word[1],tables[parts[part].kind],0,pcm);
    return (0);
  }
  if (part>=0) {
    h = find(cmds,word[0]);
    if (h) tell(h,"");
    galine("%s\n",parts[part].title,"");
    addtable(&out,part,NULL);
    printtext(&out);
    return (0);
  }
  if (!strcmp(word[0],"scripts")) {
    addscripts(&out,".",NULL);
    if (out.n) galine("Scripts in this directory, run by their name:\n","","");
    printtext(&out);
    addscripts(&out,getenv("GASCRP"),NULL);
    galine("Scripts that come with GrADS, and those in the directories of GASCRP:\n","","");
    if (out.n==0) galine("  There are none.\n","","");
    printtext(&out);
    return (0);
  }

  for (k=0; k<NPARTS; k++) {
    h = find(tables[parts[k].kind],word[0]);
    if (h) { tell(h,parts[k].word); found++; }
  }
  file = gaupbfunc(word[0]);
  if (file) { galine("%s:  a function of the plug-in %s\n",word[0],file); found++; }
  found += tellscript(script);
  k = haveword(word[0],names,sizeof(names),&h,&begin);
  if (k) {
    galine(found ? "%s is also a word for:  %s\n" : "%s is a word for:  %s\n",word[0],names);
    if (k==1 && !found) tell(h,begin);
  }
  if (found || k) return (0);

  galine("There is no command, setting, function, or script %s.\n",script,"");
  suggestany(word[0]);
  for (k=0; k<NPARTS; k++) addtable(&out,k,word);
  addscripts(&out,getenv("GASCRP"),word);
  if (out.n) galine("These have to do with it:\n","","");
  printtext(&out);
  return (0);
}
