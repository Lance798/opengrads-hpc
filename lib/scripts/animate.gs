* Animate the picture on the screen, whatever it is made of.
* Copyright (C) 2026 Aaron Hsieh. GPL-2.0-only; see COPYING.
*
* Draw the picture for one time as usual: shaded, contours of something else on
* top, a colour bar, a title. Then:
*
*   animate                all times of the file
*   animate 1 24           times 1 to 24
*   animate 1 last 6       every sixth time
*   animate z 1 20         levels instead of times; also x, y, and e
*
* and at the end, if wanted:
*
*   -free                  every frame picks its own levels and colours. Without
*                          it they are those of the picture you drew
*   -sec 0.5               wait so long after each frame
*   -png name              also write the frames, as name001.png, name002.png, ...
*
* It repeats the commands behind the picture (q commands) for each time and shows
* a frame when all of it is drawn. The time is in the lower right corner. The
* last frame stays as the picture. Ctrl-C stops on the way.
*
* set t 1 last and then d does this for one variable; with two, each would run
* through all the times by itself.

function main(args)
  dim = 't'
  num.1 = 1
  num.2 = 'last'
  num.3 = 1
  free = 0
  sec = 0
  png = ''
  i = 1
  k = 0
  wrong = 0
  while (subwrd(args,i) != '')
    w = subwrd(args,i)
    if (w = 't' | w = 'z' | w = 'x' | w = 'y' | w = 'e')
      dim = w
    else
    if (w = '-free')
      free = 1
    else
    if (w = '-sec')
      i = i + 1
      sec = subwrd(args,i)
      if (valnum(sec) = 0); wrong = 1; endif
      if (valnum(sec) != 0); if (sec < 0); wrong = 1; endif; endif
    else
    if (w = '-png')
      i = i + 1
      png = subwrd(args,i)
      if (png = '' | substr(png,1,1) = '-'); wrong = 1; endif
    else
    if ((valnum(w) = 1 | w = 'last') & k < 3)
      k = k + 1
      num.k = w
    else
      wrong = 1
    endif
    endif
    endif
    endif
    endif
    i = i + 1
  endwhile
  if (wrong)
    say 'Usage: animate <t|z|x|y|e> <first <last <step>>> <-free> <-sec seconds> <-png name>'
    say '  e.g. animate    animate 1 24    animate 1 last 6    animate z 1 20'
    return
  endif
  size = dimsize(dim)
  first = num.1
  last = num.2
  step = num.3
  if (first = 'last'); first = size; endif
  if (last = 'last'); last = size; endif
  if (step = 'last' | step < 1); step = 1; endif
  if (size = '' | first < 1 | last > size | last < first)
    say 'animate: 'dim' goes from 1 to 'size
    return
  endif

* The commands behind the picture. Opening files and clearing is done, and the
* time that an animation before this one wrote is not wanted again.
  'q commands 10'
  list = result
  world = other(dim)
  _clock = 1
  again = 0
  n = 0
  at = 0
  shows = 0
  gxout = 'contour'
  shaded = 0
  lines = 0
  mine = 0
  i = 1
  while (sublin(list,i) != '')
    line = sublin(list,i)
    i = i + 1
    w = subwrd(line,1)
    if (w = 'draw' & subwrd(line,4) = '0.0801')
      again = 1
      w = '*'
    endif
    if (line = 'set grads off' | line = 'set timelab off'); _clock = 0; endif
    if (skipped(w) = 0)
      n = n + 1
      _cmd.n = line
      kind.n = ''
      _fix.n = ''
      _more.n = ''
      if (w = 'd' | w = 'display')
        shows = shows + 1
        if (mine = 0 & free = 0)
          kind.n = gxout
          if (gxout = 'shaded'); shaded = shaded + 1; endif
          if (gxout = 'contour'); lines = lines + 1; endif
        endif
        mine = 0
      endif
      if (w = 'set')
        w = subwrd(line,2)
        if ((w = dim | w = world) & shows = 0); at = n; endif
        if (w = 'clevs'); mine = 1; endif
        if (w = 'gxout'); gxout = drawsas(subwrd(line,3)); endif
      endif
    endif
  endwhile
  if (again = 1); _clock = 1; endif
  if (shows = 0)
    say 'animate: draw the picture for one 'name(dim)' first'
    return
  endif
  if (at > 0 & subwrd(_cmd.at,4) != '' & subwrd(_cmd.at,4) != subwrd(_cmd.at,3))
    say 'animate: this picture covers a range ('_cmd.at'); draw it for one 'name(dim)' first'
    return
  endif

* The levels of the picture. GrADS knows them for the last shading and the last
* contours; if there is more of either, draw it all once more to ask each time.
  if (shaded > 1 | lines > 1)
    'set dbuff on'
    i = 1
    while (i <= n)
      _cmd.i
      if (kind.i != ''); rc = levels(i,kind.i); endif
      i = i + 1
    endwhile
    'swap'
  else
    i = 1
    while (i <= n)
      if (kind.i != ''); rc = levels(i,kind.i); endif
      i = i + 1
    endwhile
    'set dbuff on'
  endif

  frame = 0
  now = first
  while (now <= last)
    rc = draw(n,at,dim,now)
    frame = frame + 1
    if (png != ''); 'printim 'png''math_format('%03g',frame)'.png'; endif
    'swap'
    if (sec > 0); '!sleep 'sec; endif
    stay = now
    now = now + step
  endwhile

* Leaving double buffering clears the page, so draw the last one to stay
  'set dbuff off'
  rc = draw(n,at,dim,stay)
  if (_clock = 1); 'set timelab on'; endif
return

* One frame: all the commands, with the time in place of the one in the picture
function draw(n,at,dim,now)
  if (at = 0); 'set 'dim' 'now; endif
  if (_clock = 1); 'set timelab off'; endif
  i = 1
  while (i <= n)
    if (i = at)
      'set 'dim' 'now
    else
      if (_fix.i != '')
        _fix.i
        _more.i
      endif
      _cmd.i
    endif
    i = i + 1
  endwhile
  'q dims'
  if (dim = 't')
    label = subwrd(sublin(result,5),6)
  else
    if (dim = 'e')
      label = 'E = 'now
    else
      k = 1 + (dim = 'x') + 2 * (dim = 'y') + 3 * (dim = 'z')
      label = subwrd(sublin(result,k),4)' = 'subwrd(sublin(result,k),6)
    endif
  endif
  'q gxinfo'
  x = subwrd(sublin(result,2),4) - 0.1
  'set string 1 br 4 0'
  'set strsiz 0.12 0.13'
  'draw string 'x' 0.0801 'label
* back to what they are when GrADS starts
  'set string 1 bl 3 0'
  'set strsiz 0.1 0.12'
return 0

* The settings that give display command i the levels and colours just used
function levels(i,kind)
  if (kind = 'contour')
    'q contours'
    n = subwrd(result,5)
    lo = subwrd(sublin(result,2),2)
    next = subwrd(sublin(result,3),2)
    if (valnum(n) = 0 | next = ''); return 0; endif
    hi = subwrd(sublin(result,n+1),2)
    _fix.i = 'set cint '%(next-lo)
    _more.i = 'set rbrange 'lo' 'hi
  endif
  if (kind = 'shaded')
    'q shades'
    n = subwrd(result,5)
    if (valnum(n) = 0 | n < 2); return 0; endif
    levs = ''
    cols = subwrd(sublin(result,2),1)
    k = 2
    while (k <= n)
      line = sublin(result,k+1)
      levs = levs' 'subwrd(line,2)
      cols = cols' 'subwrd(line,1)
      k = k + 1
    endwhile
    _fix.i = 'set clevs'levs
    _more.i = 'set ccols 'cols
  endif
return 0

* What a graphics type draws, as far as levels go
function drawsas(type)
  if (type = 'contour'); return 'contour'; endif
  if (substr(type,1,5) = 'shade' | type = 'grfill'); return 'shaded'; endif
return ''

* Commands of the picture that are not for every frame
function skipped(w)
  if (substr(w,1,1) = '*'); return 1; endif
  if (w = 'open' | w = 'sdfopen' | w = 'xdfopen' | w = 'bpopen' | w = 'close'); return 1; endif
  if (w = 'c' | w = 'cc' | w = 'x' | w = 'clear' | w = 'reset' | w = 'swap'); return 1; endif
return 0

function other(dim)
  if (dim = 't'); return 'time'; endif
  if (dim = 'z'); return 'lev'; endif
  if (dim = 'x'); return 'lon'; endif
  if (dim = 'y'); return 'lat'; endif
return 'ens'

function name(dim)
  if (dim = 't'); return 'time'; endif
  if (dim = 'z'); return 'level'; endif
return dim
