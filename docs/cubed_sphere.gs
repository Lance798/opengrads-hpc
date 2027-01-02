* In a fresh landscape session, run docs/cubed_sphere.gs file.h5 theta 1 K
* Writes faces.png and map.png in the current directory.
function main(args)
  file=subwrd(args,1)
  var=subwrd(args,2)
  z=subwrd(args,3)
  unit=subwrd(args,4)
  axis=subwrd(args,5)
  if (var='' | z='')
    say 'Usage: run docs/cubed_sphere.gs file.h5 variable z [unit] [interface]'
    return
  endif
  'q files'
  if (subwrd(result,1)='File')
    say 'Run this example in a new GrADS session.'
    return
  endif
  'csopen 'file' faces 'axis
  if (rc!=0)
    say result
    return
  endif
  'set z 'z
  k=1
  while (k<=2)
    'clear'
    mode=subwrd('faces map',k)
    'set csview 'mode
    if (rc!=0)
      say result
      return
    endif
    'set grads off'
    'set grid off'
    'set timelab off'
    'set gxout shaded'
    'set parea 0.65 10.35 1.18 7.65'
    'set rgb 21 37 56 114'
    'set rgb 22 39 89 156'
    'set rgb 23 47 134 184'
    'set rgb 24 77 176 196'
    'set rgb 25 126 205 196'
    'set rgb 26 185 229 193'
    'set rgb 27 234 242 188'
    'set rgb 28 255 223 148'
    'set rgb 29 254 181 105'
    'set rgb 30 244 137 74'
    'set rgb 31 224 85 57'
    'set rgb 32 185 46 51'
    'set rgb 33 128 26 56'
    'set rbcols 21 22 23 24 25 26 27 28 29 30 31 32 33'
    if (k=1)
      'set x 1 nx'
      'set y 1 ny'
      'set frame off'
      'set xlab off'
      'set ylab off'
      heading='Cubed sphere   /   Native faces'
    else
      'set lon -180 180'
      'set lat -90 90'
      'set mproj robinson'
      if (nshade>1)
        'set clevs 'breaks
        'set ccols 'colors
      endif
      'set map 1 1 3'
      'set xlint 60'
      'set ylint 30'
      heading='Cubed sphere   /   Robinson projection'
    endif
    'd 'var
    if (rc!=0)
      say result
      return
    endif
    'set string 1 l 5'
    'set strsiz 0.18'
    'draw string 0.65 8.05 'heading
    'set string 1 r 4'
    'set strsiz 0.15'
    'draw string 10.35 8.05 'var'   'unit'    /    z = 'z
    if (k=1)
* Keep the same scale even when the map misses a native extremum.
      'q shades'
      nshade=subwrd(result,5)
      if (nshade='')
        say 'No shading levels available. Check the selected field and level.'
        return
      endif
      colors=''
      breaks=''
      i=1
      while (i<=nshade)
        line=sublin(result,i+1)
        colors=colors' 'subwrd(line,1)
        if (i>1)
          breaks=breaks' 'subwrd(line,2)
        endif
        i=i+1
      endwhile
      'q gxinfo'
      xlo=subwrd(sublin(result,3),4)
      xhi=subwrd(sublin(result,3),6)
      ylo=subwrd(sublin(result,4),4)
      yhi=subwrd(sublin(result,4),6)
      'set string 1 c 5'
      'set strsiz 0.14'
      i=1
      while (i<=6)
        f=subwrd('-Y +X +Y -X +Z -Z',i)
        col=subwrd('0 1 2 3 1 1',i)
        row=subwrd('1 1 1 1 2 0',i)
        x=xlo+(xhi-xlo)*(col+0.12)/4
        y=ylo+(yhi-ylo)*(row+0.9)/3
        'set line 0'
        'draw recf 'x-0.2' 'y-0.13' 'x+0.2' 'y+0.13
        'draw string 'x' 'y' 'f
        i=i+1
      endwhile
    endif
    'run cbarn 0.85 0 5.5 0.65'
    'printim 'mode'.png white x1320 y1020'
    say result
    k=k+1
  endwhile
