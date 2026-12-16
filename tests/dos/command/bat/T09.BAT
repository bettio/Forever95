@echo off
echo line one > C:\D2\WORK\R1.TXT
echo line two >> C:\D2\WORK\R1.TXT
type C:\D2\WORK\R1.TXT
echo no space>C:\D2\WORK\R2.TXT
type C:\D2\WORK\R2.TXT
>C:\D2\WORK\R3.TXT echo redirect first
type C:\D2\WORK\R3.TXT
echo a b > C:\D2\WORK\R4.TXT c d
type C:\D2\WORK\R4.TXT
sort < C:\D2\DATA\UNSORTED.TXT
sort < C:\D2\DATA\UNSORTED.TXT > C:\D2\WORK\R5.TXT
type C:\D2\WORK\R5.TXT
type C:\D2\DATA\UNSORTED.TXT | sort
type C:\D2\DATA\UNSORTED.TXT | sort /r | find "a"
echo piped | C:\D2\BIN\D2CON.EXE i
echo 2 > C:\D2\WORK\R6.TXT
type C:\D2\WORK\R6.TXT
echo digit2>C:\D2\WORK\R7.TXT
type C:\D2\WORK\R7.TXT
type C:\D2\DATA\NOFILE.TXT > C:\D2\WORK\R8.TXT
echo to nul > nul
echo "quoted > C:\D2\WORK\R9.TXT inside"
echo after quoted
type < C:\D2\DATA\FILE1.TXT
more < C:\D2\DATA\FILE1.TXT
echo x > C:\D2\NODIR\R10.TXT
echo after bad redirect
echo x | nosuchprog
echo after bad pipe
echo twice > C:\D2\WORK\R11.TXT > C:\D2\WORK\R12.TXT
C:\D2\BIN\D2CON.EXE e=win32_out r=win32_err > C:\D2\WORK\R13.TXT
type C:\D2\WORK\R13.TXT
C:\D2\BIN\D2DRAW.EXE /M:k > C:\D2\WORK\R14.TXT
type C:\D2\WORK\R14.TXT
dir C:\D2\WORK\R*.* /b /on
dir C:\D2\WORK\R8.TXT
echo end
