/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * W16FPL.DLL, a library that imports WIN87EM, which W16FPM loads while the
 * coprocessor is in use.
 */
#include <windows.h>

void FAR PASCAL __FPMATH(void);

int w16_lib_main(WORD hInstance);

int w16_lib_main(WORD hInstance)
{
    return hInstance != 0;
}

FARPROC FAR PASCAL __export W16FpEntry(void)
{
    return (FARPROC) __FPMATH;
}
