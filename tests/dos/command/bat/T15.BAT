@echo off
cd "C:\D2\DATA\Long Folder Name"
cd
dir /b
type "Long Text File.txt"
type LONGTE~1.TXT
copy "Long Text File.txt" "C:\D2\WORK\Copy Of Long.txt"
dir "C:\D2\WORK\Copy Of Long.txt" /b
call "C:\D2\DATA\Long Folder Name\Long Batch.bat" T15a quoted
call C:\D2\DATA\LONGFO~1\LONGBA~1.BAT T15b short
cd C:\D2\WORK
cd C:\D2\DATA\Long Folder Name
cd
cd C:\D2\WORK
type C:\D2\DATA\Long Folder Name\Long Text File.txt
"C:\D2\DATA\Long Folder Name\Long Program Name.exe" /W:0 T15c
C:\D2\DATA\LONGFO~1\LONGPR~1.EXE /W:0 T15d
echo 0=[%0]
"C:\D2\DATA\Long Folder Name\Long Batch.bat" T15e chained
echo WRONG
