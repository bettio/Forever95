@echo off
choice /c:yn /t:y,2 Timed choice
if errorlevel 2 echo choice 2
if errorlevel 1 if not errorlevel 2 echo choice 1
echo after choice
