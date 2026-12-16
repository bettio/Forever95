@echo off
for %%a in (one two three) do echo [%%a]
for %%a in (C:\D2\DATA\F*.TXT) do echo file %%a
for %%a in (a,b;c=d	e) do echo sep [%%a]
for %%a in ("quoted item" plain) do echo q [%%a]
for %%a in (x y) do if %%a==y echo found y
for %%a in () do echo empty WRONG
for %%A in (case) do echo %%a %%A
for %%a in (NOFILE*.ZZZ literal) do echo nomatch [%%a]
for %%a in (C:\D2\DATA\F?LE1.TXT) do echo qmark %%a
for %%a in (rc) do C:\D2\BIN\%%a.COM 2
if errorlevel 2 echo for ran rc
for %%a in (/x /y) do echo slash [%%a]
for %%a in (1 2) do echo %%a > C:\D2\WORK\FOR%%a.TXT
dir /b C:\D2\WORK\FOR?.TXT
FOR %%a IN (upper) DO echo upper keywords [%%a]
for %%1 in (digit) do echo digit variable [%%1]
for %%a in (1 2) do for %%b in (a b) do echo nested %%a%%b
for %a in (x) do echo single percent
for %%a (x) do echo no in
for %%a in (x) echo no do
for %%ab in (x) do echo two letters
for %%a in (x y
echo end
