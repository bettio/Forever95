@echo off
set D2A=alpha
echo [%D2A%]
set D2B=  spaced value  
echo [%D2B%]
set D2C=
echo [%D2C%] empty
set d2lower=Mixed Case
echo [%D2LOWER%] [%d2lower%]
set D2X=a=b=c
echo [%D2X%]
set D2 Y=space in name
echo [%D2 Y%]
set D2Q="quoted value"
echo %D2Q%
echo %UNDEFINED% undefined
echo %D2A%%D2A% twice
echo %D2A
echo D2A% alone
set D2A=%D2A%;more
echo %D2A%
set  D2S=two spaces before name
set D2T =space before equals
set D2U= space after equals
set D2
set D2A
set D2A=
set NOSUCHVAR=
set =novalue
set
echo end
