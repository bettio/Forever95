/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* W16ORDR.DLL's one line, to DOS's standard output, where its program's go. */
#include <windows.h>

void w16_order_out(LPCSTR text, int length);

void w16_order_out(LPCSTR text, int length)
{
    _lwrite(1, text, length);
}
