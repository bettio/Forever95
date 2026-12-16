@echo off
if a==a echo eq1
if a==b echo eq2 WRONG
if not a==b echo not1
if "a b"=="a b" echo quoted eq
if A==a echo case-insensitive
if not A==a echo case-sensitive
if %1==one echo arg eq
if "%2"=="" echo arg2 empty
if exist C:\D2\DATA\FILE1.TXT echo exist file
if exist C:\D2\DATA\NOFILE.TXT echo exist WRONG
if not exist C:\D2\DATA\NOFILE.TXT echo not exist
if exist C:\D2\DATA\*.TXT echo exist wildcard
if exist C:\D2\DATA\NUL echo exist dir NUL
if exist C:\D2\DATA echo exist dir bare
if exist C:\D2\DATA\ echo exist dir slash
if exist C:\D2\NODIR\NUL echo exist nodir WRONG
if exist NUL echo exist NUL
if exist "C:\D2\DATA\Long Folder Name\Long Text File.txt" echo exist long quoted
if errorlevel 0 echo el ge 0
if errorlevel 1 echo el ge 1 WRONG
if a == a echo spaced eq
if a==a if b==b echo nested
if NOT a==b echo upper NOT
IF a==a ECHO upper IF
if a==a (echo paren)
if ==a echo empty left
if a== echo empty right
if a=b echo single equals
if echo no condition
if errorlevel echo no number
if errorlevel x echo not a number
if errorlevel -1 echo negative
if errorlevel 00 echo two zeros
if exist echo no name
if a==a
echo done
