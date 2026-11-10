@ECHO OFF
:: Copyright 2026 Davide Bettio <davide@uninstall.it>
::
:: SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
::
:: One-click entry point at the root of C:.  Builds the whole W95T suite,
:: then runs the automatic tests.  The real scripts live in C:\W95T.  Given a
:: list's name (MAKEALL RESUME), it runs only that list after the build.
IF NOT EXIST C:\W95T\BUILDALL.BAT GOTO NODIR
ECHO.
ECHO ==========================================================
ECHO   W95T  -  build the suite, then run the automatic tests
ECHO ==========================================================
ECHO.
ECHO A build run and a test run follow.  Press a key at each pause.
ECHO Afterwards you can run C:\W95T\RUNVIS.BAT for the window tests.
ECHO.
PAUSE
CALL C:\W95T\BUILDALL.BAT
CALL C:\W95T\RUNAUTO.BAT %1
ECHO.
ECHO Finished.  Logs are in C:\W95T\OUT\LOG, results in C:\W95T\RESULTS.
ECHO For the window tests, run C:\W95T\RUNVIS.BAT, then shut down.
ECHO.
PAUSE
GOTO END
:NODIR
ECHO.
ECHO ERROR: C:\W95T was not found.  Re-copy the suite onto the disk.
ECHO.
PAUSE
:END
