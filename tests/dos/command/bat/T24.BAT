@echo off
echo before pause
pause
echo after pause
del C:\D2\DATA\DELME\*.*
echo after del
dir /b C:\D2\DATA\DELME
date
time
echo end
