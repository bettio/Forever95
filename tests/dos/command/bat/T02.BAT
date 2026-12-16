@echo off
echo 0=[%0]
echo 1=[%1] 2=[%2] 3=[%3] 4=[%4] 5=[%5] 6=[%6] 7=[%7] 8=[%8] 9=[%9]
shift
echo after shift 0=[%0] 1=[%1] 2=[%2]
shift
shift
echo after 3 shifts 0=[%0] 1=[%1] 9=[%9]
echo %10 is percent-one then zero
echo %a not a parameter
echo %1%2 adjacent
echo %%1 literal
shift
shift
shift
shift
shift
shift
shift
shift
shift
echo after 12 shifts 0=[%0] 1=[%1]
shift
echo after 13 shifts 0=[%0] 1=[%1]
