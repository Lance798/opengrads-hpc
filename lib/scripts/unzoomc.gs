* unzoomc - Back to the whole globe, from 0 to 360E.
function unzoomc(var)
   'clear'
   'set lat -90 90'
   'set lon 0 360'
   if ( var!='' )
      'display ' var
   endif
return


