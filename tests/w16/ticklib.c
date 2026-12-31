/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a multimedia timer calls: a function of a library's, for on Windows it
 * comes at any time, whichever program runs. It keeps what it was told.
 */
#include <windows.h>

typedef struct
{
    int count;
    WORD id;
    WORD message;
    DWORD user;
    DWORD first;
    DWORD second;
} Told;

static Told told;
static HWND tell;

int w16_lib_main(WORD hInstance);

int w16_lib_main(WORD hInstance)
{
    return hInstance != 0;
}

void FAR PASCAL __export W16Tick(UINT id, UINT message, DWORD user, DWORD first, DWORD second)
{
    told.count++;
    told.id = id;
    told.message = message;
    told.user = user;
    told.first = first;
    told.second = second;
    if (tell != NULL) {
        PostMessage(tell, WM_USER, id, user);
    }
}

/* What it was told since it was last asked, and whom it is to tell from now on. */
void FAR PASCAL __export W16TickTold(LPVOID out, HWND hwnd)
{
    *(Told FAR *) out = told;
    told.count = 0;
    told.id = 0;
    told.user = 0;
    tell = hwnd;
}
