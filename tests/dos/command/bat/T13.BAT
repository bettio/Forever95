@echo off
md C:\D2\WORK\T13
cd C:\D2\WORK\T13
copy C:\D2\DATA\FILE1.TXT
copy C:\D2\DATA\FILE1.TXT COPY2.TXT
copy C:\D2\DATA\FILE1.TXT + C:\D2\DATA\FILE2.TXT BOTH.TXT
copy C:\D2\DATA\F*.TXT
copy FILE1.TXT FILE1.TXT
copy FILE1.TXT "Long Target Name.txt"
copy FILE1.TXT NUL
copy FILE2.TXT COPY2.TXT
copy /y FILE1.TXT COPY2.TXT
copy /b FILE1.TXT BIN.TXT
copy C:\D2\DATA\NOEOL.TXT + C:\D2\DATA\FILE2.TXT JOIN.TXT
type JOIN.TXT
ren COPY2.TXT RENAMED.TXT
ren RENAMED.TXT FILE1.TXT
ren BIN.TXT *.BIN
del FILE2.TXT
del "Long Target Name.txt"
erase BIN.BIN
type FILE1.TXT
type BOTH.TXT
dir /b /on
cd ..
rd T13
mkdir T13\SUB
rmdir T13\SUB
del T13\*.TXT
dir /b /on T13
rd T13
dir /b /on T13
echo end
