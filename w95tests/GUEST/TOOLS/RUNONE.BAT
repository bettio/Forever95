@ECHO OFF
:: Copyright 2026 Davide Bettio <davide@uninstall.it>
::
:: SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
::
:: Run one console fixture in the direct COMMAND.COM pass. %1 is the id, %2 and
:: %3 are optional arguments. A hung test (marked by TSTRUN) is skipped.
IF EXIST RESULTS\AUTO\%1.HNG GOTO SKIP
OUT\BIN\%1.EXE %2 %3>RESULTS\DIRECT\%1.TXT
IF ERRORLEVEL 1 GOTO NONZERO
ECHO %1 errorlevel zero>>RESULTS\DIRECT.TXT
GOTO END
:NONZERO
ECHO %1 errorlevel nonzero>>RESULTS\DIRECT.TXT
GOTO END
:SKIP
ECHO %1 skipped hang>>RESULTS\DIRECT.TXT
:END
