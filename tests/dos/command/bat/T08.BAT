@echo off
echo main start
call C:\D2\BAT\SUB1.BAT arg1 arg2
if errorlevel 3 echo sub1 left errorlevel 3
call C:\D2\BAT\SUB1 noext
call SUB2
call sub2.bat lower
set D2RET=
call C:\D2\BAT\SUB3.BAT
echo D2RET=[%D2RET%]
echo [%1] [%2] main args intact
call C:\D2\BAT\NOSUCH.BAT
echo after missing call
call echo called echo
call C:\D2\BIN\RC.COM 6
if errorlevel 6 echo call program el 6
call C:\D2\BAT\SUB4.BAT
echo back from sub4, which chained
C:\D2\BAT\CHAIN.BAT chained
echo WRONG after chain
