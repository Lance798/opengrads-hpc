* unzoom - Back to the whole globe, from 180W to 180E.
function unzoom(var)
   'clear'
   'set lat -90 90'
   'set lon -180 180'
   if ( var!='' )
      'display ' var
   endif
return

