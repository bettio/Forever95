@ECHO OFF
:: Copyright 2026 Davide Bettio <davide@uninstall.it>
::
:: SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
::
:: Remove all build output. RESULTS is reference data and is kept.
C:
CD \W95T
IF EXIST OUT\NUL DELTREE /Y OUT
ECHO Build output removed. RESULTS was kept.
PAUSE
