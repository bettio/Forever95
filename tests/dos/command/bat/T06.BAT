@echo off
goto start
echo skipped WRONG
:start
echo at start
goto LongLabelName1
:longlabe
echo eight chars matched
goto next1
:LongLabelName1
echo full name matched
:next1
goto  spaced
echo WRONG
:spaced
echo spaced ok
goto :colon
echo WRONG
:colon
echo colon ok
goto UPPER
echo WRONG
:upper
echo case-insensitive label
goto dup
:dup
echo first dup
goto after
:dup
echo second dup WRONG
:after
:: comment label
: space label
goto trail extra words
echo WRONG
:trail
echo trailing words ok
goto back
:fwd
echo forward again
goto end
:back
echo went back
goto fwd
:end
echo at end
goto nolabel
echo after missing label
