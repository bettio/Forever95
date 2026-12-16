@echo off
   echo indented command
	echo tab-indented
rem remark with redirection > C:\D2\WORK\REM.TXT
:: double colon > C:\D2\WORK\CC.TXT
dir C:\D2\WORK\REM.TXT /b
dir C:\D2\WORK\CC.TXT /b
echo %0
echo %%0
echo 5%
echo %5
echo %PATH
echo %%PATH%%
ECHO UPPERCASE COMMAND
EcHo MiXeD
@rem at-rem
@ echo at then space
@@echo double at
rem
REM upper rem
rem|echo rem with pipe
echo last line has no newline