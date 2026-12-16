@echo off
C:\D2\BIN\RC.COM 0
if errorlevel 1 echo 0: ge1 WRONG
if not errorlevel 1 echo 0: lt1
C:\D2\BIN\RC.COM 5
if errorlevel 6 echo 5: ge6 WRONG
if errorlevel 5 echo 5: ge5
if errorlevel 4 echo 5: ge4
echo after echo
if errorlevel 5 echo still 5 after echo
C:\D2\BIN\RC.COM 255
if errorlevel 255 echo 255: ge255
if errorlevel 256 echo 255: ge256
C:\D2\BIN\RC.COM 3
dir C:\D2\DATA\FILE1.TXT > nul
if errorlevel 3 echo dir kept 3
if not errorlevel 3 echo dir reset it
C:\D2\BIN\RC.COM 3
copy C:\D2\DATA\NOFILE.TXT C:\D2\WORK\X.TXT > nul
if errorlevel 3 echo failed copy kept 3
if not errorlevel 3 echo failed copy changed it
if errorlevel 1 echo failed copy ge1
C:\D2\BIN\RC.COM 7
nosuchcommand
if errorlevel 7 echo bad command kept 7
if not errorlevel 7 echo bad command reset it
C:\D2\BIN\RC.COM 9
C:\D2\BIN\D2CON.EXE x=4
if errorlevel 9 echo win32: ge9
if errorlevel 5 echo win32: ge5
if errorlevel 4 echo win32: ge4
if errorlevel 1 echo win32: ge1
if not errorlevel 1 echo win32: 0
find "zzz" C:\D2\DATA\FILE1.TXT > nul
if errorlevel 1 echo find nomatch ge1
if not errorlevel 1 echo find nomatch 0
find "line" C:\D2\DATA\FILE1.TXT > nul
if errorlevel 1 echo find match ge1
if not errorlevel 1 echo find match 0
C:\D2\BIN\RC.COM 6
set D2Z=1
ver > nul
cd > nul
if errorlevel 6 echo internal commands kept 6
C:\D2\BIN\RC.COM 2
call C:\D2\BAT\SUB3.BAT
if errorlevel 2 echo call kept 2
echo end
