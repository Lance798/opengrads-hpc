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
*   -sec 0.5               show each frame so long; -fps 2 is the same
*   -png name              also write the frames, as name001.png, name002.png, ...
*   -mp4 name              also make a movie of them, name.mp4, 6 frames a second
*                          unless -fps or -sec says otherwise. It is made by the
*                          program ffmpeg of this computer; without it, the frames
*                          are kept as pictures
*   white x1600 y1200      the background and size of these pictures, as in printim
*   -gs name               do not show it, but write a script that does, name.gs,
*                          with a while loop to change as you like
*
* It repeats the commands behind the picture (q commands) for each time and shows
* a frame when all of it is drawn. The time is in the lower right corner. The
* last frame stays as the picture, and what was set stays set. Ctrl-C stops on the
* way, and undo brings the picture from before the animation back.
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
  fps = ''
  png = ''
  mp4 = ''
  look = ''
  gs = ''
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
    if (w = '-fps')
      i = i + 1
      fps = subwrd(args,i)
      if (valnum(fps) = 0); wrong = 1; endif
      if (valnum(fps) != 0); if (fps <= 0); wrong = 1; endif; endif
    else
    if (w = '-png')
      i = i + 1
      png = subwrd(args,i)
      if (isname(png) = 0); wrong = 1; endif
    else
    if (w = '-mp4')
      i = i + 1
      mp4 = subwrd(args,i)
      if (isname(mp4) = 0); wrong = 1; endif
    else
    if (w = '-gs')
      i = i + 1
      gs = subwrd(args,i)
      if (isname(gs) = 0); wrong = 1; endif
    else
    if (w = 'white' | w = 'black' | ((substr(w,1,1) = 'x' | substr(w,1,1) = 'y') & valnum(substr(w,2,9)) = 1))
      look = look' 'w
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
    endif
    endif
    endif
    endif
    i = i + 1
  endwhile
  if (look != '' & png = '' & mp4 = ''); wrong = 1; endif
  if (wrong)
    say 'Usage: animate <t|z|x|y|e> <first <last <step>>> <-free> <-sec seconds | -fps frames>'
    say '               <-png name> <-mp4 name> <white> <x1600> <y1200> <-gs name>'
    say '  e.g. animate    animate 1 24    animate 1 last 6    animate z 1 20    animate -mp4 movie white'
    say '  (help animate tells more)'
    return
  endif
  if (fps != ''); sec = 1 / fps; endif
  if (fps = ''); fps = 6; if (sec > 0); fps = 1 / sec; endif; endif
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

* The frames of a movie: those of -png, or some in a directory for the time being
  frames = png
  dir = ''
  if (mp4 != '')
    k = math_strlen(mp4)
    if (k > 4); if (substr(mp4,k-3,4) = '.mp4'); mp4 = substr(mp4,1,k-4); endif; endif
    if (png = '')
      dir = mp4'.frames'
      frames = dir'/'
    endif
  endif

* The commands behind the picture. Opening files and clearing is done, and the
* time that an animation before this one wrote is not wanted again.
  'q commands'
  list = result
  world = other(dim)
  _clock = 1
  _opens = 0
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
    if (subwrd(line,1) = 'draw' & subwrd(line,4) = '0.0801'); again = 1; endif
    i = i + 1
  endwhile
  i = 1
  while (sublin(list,i) != '')
    line = sublin(list,i)
    i = i + 1
    w = subwrd(line,1)
    if (again = 1)
      if (w = 'draw' & subwrd(line,4) = '0.0801'); w = '*'; endif
      if (line = 'set timelab off' | line = 'set string 1 br 4 0' | line = 'set strsiz 0.12 0.13'); w = '*'; endif
    endif
    if (line = 'set grads off' | line = 'set timelab off'); _clock = 0; endif
    if (w = 'open' | w = 'sdfopen' | w = 'xdfopen' | w = 'bpopen' | w = 'close')
      _opens = _opens + 1
      k = _opens
      _open.k = line
    endif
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
    'reset settings keep'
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
    if (gs = ''); 'reset settings keep'; 'set dbuff on'; endif
  endif
  if (gs != '')
    rc = script(n,at,dim,first,last,step,sec,frames,look,mp4,fps,gs)
    if (shaded > 1 | lines > 1)
      'set dbuff off'
      'reset settings'
      i = 1
      while (i <= n)
        _cmd.i
        i = i + 1
      endwhile
    endif
    return
  endif

  ready = 1
  if (mp4 != '')
    if (dir != ''); if (makedir(dir)); 'set dbuff off'; rc = draw(n,at,dim,first); return; endif; endif
    result = sys('ffmpeg -version 2>&1')
    if (subwrd(result,1)' 'subwrd(result,2) != 'ffmpeg version')
      ready = 0
      say 'animate: there is no ffmpeg on this computer, so the frames stay pictures: 'frames'001.png ...'
    endif
  endif

  frame = 0
  now = first
  while (now <= last)
    rc = draw(n,at,dim,now)
    frame = frame + 1
    if (frames != ''); 'printim 'frames''math_format('%03g',frame)'.png'look; endif
    'swap'
    if (sec > 0 & mp4 = ''); '!sleep 'sec; endif
    stay = now
    now = now + step
  endwhile

* Leaving double buffering clears the page, so draw the last one to stay
  'set dbuff off'
  rc = draw(n,at,dim,stay)
  if (mp4 != ''); rc = movie(frames,frame,fps,mp4,dir,ready); endif
return

* A name for a file: not an option, and nothing that the shell or ffmpeg would take for more
function isname(name)
  if (name = '' | substr(name,1,1) = '-'); return 0; endif
  if (hasany(name,"'") | hasany(name,'%')); return 0; endif
return 1

* The same in quotes for the shell, where ~ is the home directory
function shell(name)
  if (substr(name,1,2) = '~/'); return '"$HOME"'"'"substr(name,2,math_strlen(name)-1)"'"; endif
return "'"name"'"

* The directory for the frames of a movie, empty. One by this name that animate did not
* make is left alone.
function makedir(dir)
  d = shell(dir)
  result = sys('if test -e 'd'; then test -e 'd'/.animate && rm -f 'd'/[0-9]*.png && echo ready || echo other; else mkdir 'd' && : > 'd'/.animate && echo ready; fi 2>&1')
  if (subwrd(result,1) = 'ready'); return 0; endif
  if (subwrd(result,1) = 'other')
    say 'animate: 'dir' exists, and animate did not make it; give the movie another name'
  else
    say 'animate: can not write 'dir
  endif
return 1

* What ffmpeg is to do with the frames: an even number of pixels each way and yuv420p, so that
* every player takes it, and 30 pictures a second, as some do not show fewer
function ffmpeg(frames,fps)
  rate = 30
  if (fps > 30); rate = fps; endif
return "-framerate "fps" -i "shell(frames"%03d.png")" -vf 'crop=trunc(iw/2)*2:trunc(ih/2)*2,fps="rate"' -pix_fmt yuv420p"

* The movie of n frames, not of more that may be there from before (-t). ffmpeg has not
* everywhere the same encoders.
function movie(frames,n,fps,name,dir,ready)
  file = name'.mp4'
  if (ready = 0)
    say 'Where there is ffmpeg, this makes the movie of them:'
    say '  ffmpeg 'ffmpeg(frames,fps)' 'shell(file)
    return 1
  endif
  with.1 = '-c:v libx264 -preset veryfast -crf 18 -g 30'
  with.2 = '-c:v libopenh264 -b:v 8M -g 30'
  with.3 = '-c:v mpeg4 -q:v 2 -g 30'
  if (n > 100); say 'Making 'file' ...'; endif
  k = 1
  while (k <= 3)
    make = 'ffmpeg -nostdin -loglevel error -y -t '%((n-0.2)/fps)' 'ffmpeg(frames,fps)' 'with.k' -movflags +faststart 'shell(file)
    result = sys('said=$('make' < /dev/null 2>&1) && echo ready || echo failed; echo "$said"')
    if (k = 1); first = sublin(result,2); endif
    if (sublin(result,1) = 'ready')
      say 'Created MP4 file 'file' ('n' frames, 'math_format('%.3g',n/fps)' s)'
      if (dir != ''); rc = sys('cd 'shell(dir)' && rm -f .animate [0-9]*.png && cd - > /dev/null && rmdir 'shell(dir)); endif
      return 0
    endif
    k = k + 1
  endwhile
  say 'animate: ffmpeg did not make 'file'; the frames are 'frames'001.png ...'
  say '  'first
return 1

* One frame: all the commands, with the time in place of the one in the picture. They
* are meant for a GrADS that has just started, not for one with the settings of the
* last layer of the frame before.
function draw(n,at,dim,now)
  'reset settings keep'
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
return 0

* A script that does the same: the picture is a function in it, called in a loop
function script(n,at,dim,first,last,step,sec,frames,look,mp4,fps,file)
  k = math_strlen(file)
  if (k < 4); file = file'.gs'; else; if (substr(file,k-2,3) != '.gs'); file = file'.gs'; endif; endif
  mark = '* Written by GrADS (animate)'
  old = read(file)
  if (sublin(old,1) != 1); rc = close(file); endif
  if (sublin(old,1) != 1 & substr(sublin(old,2),1,math_strlen(mark)) != mark)
    say 'animate: 'file' exists, and animate did not write it; give another name'
    return 1
  endif
  rc = write(file,mark': a picture for each 'name(dim)'.')
  if (sublin(rc,1) != 0)
    say 'animate: can not write 'file
    return 1
  endif
  rc = write(file,'* animate writes over this file when given its name again: keep changes under another name.')
  rc = write(file,"'reinit'")
  i = 1
  while (i <= _opens)
    rc = write(file,quoted(_open.i))
    i = i + 1
  endwhile
  rc = write(file,'')
  if (mp4 != '' & frames = mp4'.frames/')
    rc = write(file,quoted('!mkdir -p 'shell(mp4'.frames')' && rm -f 'shell(mp4'.frames')'/*.png'))
  endif
  rc = write(file,"'set dbuff on'")
  if (frames != ''); rc = write(file,'n = 1'); endif
  rc = write(file,dim' = 'first)
  rc = write(file,'while ('dim' <= 'last')')
  rc = write(file,'  rc = frame('dim')')
  if (frames != '')
    rc = write(file,"  'gxprint "frames"'math_format('%03g',n)'.png"look"'")
    rc = write(file,'  n = n + 1')
  endif
  rc = write(file,"  'swap'")
  if (sec > 0 & mp4 = ''); rc = write(file,"  '!sleep "sec"'"); endif
  rc = write(file,'  'dim' = 'dim' + 'step)
  rc = write(file,'endwhile')
  rc = write(file,'')
  rc = write(file,'* Leaving double buffering clears the page, so draw the last one to stay')
  rc = write(file,"'set dbuff off'")
  rc = write(file,'rc = frame('first + math_int((last-first)/step)*step')')
  if (_clock = 1); rc = write(file,"'set timelab on'"); endif
  if (mp4 != '')
    rc = write(file,'')
    rc = write(file,'* The frames as a movie')
    make = ffmpeg(frames,fps)' 'shell(mp4'.mp4')
    if (frames = mp4'.frames/')
      rc = write(file,quoted('!ffmpeg -nostdin -loglevel error -y 'make' && rm -r 'shell(mp4'.frames')))
    else
      rc = write(file,"'!ffmpeg -nostdin -loglevel error -y -t '%((n-1.2)/"fps")%"quoted(' 'make))
    endif
  endif
  rc = write(file,'return')
  rc = write(file,'')
  rc = write(file,'* The picture for one 'name(dim))
  rc = write(file,'function frame('dim')')
  rc = write(file,"  'reset settings'")
  setting = "  'set "dim" '"dim
  if (at = 0); rc = write(file,setting); endif
  if (_clock = 1); rc = write(file,"  'set timelab off'"); endif
  i = 1
  while (i <= n)
    if (i = at)
      rc = write(file,setting)
    else
      if (_fix.i != '')
        rc = write(file,'  'quoted(_fix.i))
        rc = write(file,'  'quoted(_more.i))
      endif
      rc = write(file,'  'quoted(_cmd.i))
    endif
    i = i + 1
  endwhile
  'q gxinfo'
  x = subwrd(sublin(result,2),4) - 0.1
  if (dim = 't')
    rc = write(file,"  'q time'")
    rc = write(file,'  label = subwrd(result,3)')
  else
    if (dim = 'e')
      rc = write(file,"  label = 'E = 'e")
    else
      k = 1 + (dim = 'x') + 2 * (dim = 'y') + 3 * (dim = 'z')
      rc = write(file,"  'q dims'")
      rc = write(file,'  line = sublin(result,'k')')
      rc = write(file,"  label = subwrd(line,4)' = 'subwrd(line,6)")
    endif
  endif
  rc = write(file,"  'set string 1 br 4 0'")
  rc = write(file,"  'set strsiz 0.12 0.13'")
  rc = write(file,"  'draw string "x" 0.0801 'label")
  rc = write(file,"  'set string 1 bl 3 0'")
  rc = write(file,"  'set strsiz 0.1 0.12'")
  rc = write(file,'return')
  rc = close(file)
  say 'Created GS file 'file'; run 'file' shows the animation'
return 0

* A command as it is in a script: in quotes that it does not have itself, or in
* pieces when it has both kinds
function quoted(cmd)
  one = "'"
  two = '"'
  out = ''
  part = ''
  with = one
  k = 1
  long = math_strlen(cmd)
  while (k <= long)
    c = substr(cmd,k,1)
    if (c = with)
      other = one
      if (with = one); other = two; endif
      if (hasany(part,other))
        out = out%with%part%with
        part = ''
      endif
      with = other
    endif
    part = part%c
    k = k + 1
  endwhile
return out%with%part%with

function hasany(text,c)
  k = 1
  while (k <= math_strlen(text))
    if (substr(text,k,1) = c); return 1; endif
    k = k + 1
  endwhile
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
