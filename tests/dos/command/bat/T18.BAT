@echo off
echo outer
command /c echo inner via /c
command /c C:\D2\BAT\SUB1.BAT nested
echo back in outer
command /c exit
%COMSPEC% /c echo via comspec
command /c C:\D2\BIN\RC.COM 4
if errorlevel 4 echo nested rc passed up
if not errorlevel 4 echo nested rc lost
command /c nosuchcommand
if errorlevel 1 echo nested bad command ge1
command /c set D2N=lost
echo D2N=[%D2N%]
exit
echo WRONG after exit
