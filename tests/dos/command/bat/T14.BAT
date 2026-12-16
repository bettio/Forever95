echo first line with echo on
@echo at-sign hides this command
rem a remark with echo on
set D2E=1
if exist C:\D2\DATA\FILE1.TXT echo exists
for %%a in (1 2) do echo loop %%a
:label
goto next
:next
C:\D2\BIN\RC.COM 0
echo off
echo now off
prompt $n$g
echo on
echo with n g prompt
@prompt [$p]$_$g
echo with two-line prompt
@prompt
echo with default prompt
@set PROMPT=
echo with no PROMPT variable
@echo off
echo end
