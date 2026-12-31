/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * W16NESTL.DLL, W16NEST's library: its entry calls KERNEL's SwapRecording,
 * which the host has not built.
 */
#include <windows.h>

int w16_lib_main(WORD hInstance);

int w16_lib_main(WORD hInstance)
{
    (void) hInstance;
    SwapRecording(0);

    return 1;
}
