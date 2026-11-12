/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * Init asks its questions as single keys from its standard input: the
 * keyboard, through its console, or STDIN.TXT, which a test boots with. A
 * console gives them one at a time, unechoed, while its line editing is off.
 */

#include "init.h"

void keys_begin(HANDLE input, InitKeys *keys)
{
    keys->mode = 0;
    keys->console = GetConsoleMode(input, &keys->mode);
    if (keys->console) {
        SetConsoleMode(input, 0);
    }
}

BOOL keys_next(HANDLE input, char *key)
{
    DWORD got = 0;

    if (!ReadFile(input, key, 1, &got, 0) || got == 0) {
        return FALSE;
    }
    if (*key >= 'a' && *key <= 'z') {
        *key = (char) (*key - 'a' + 'A');
    }

    return TRUE;
}

void keys_end(HANDLE input, const InitKeys *keys)
{
    if (keys->console) {
        SetConsoleMode(input, keys->mode);
    }
}
