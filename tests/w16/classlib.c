/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * W16CLSL.DLL: registers window classes for itself, and makes windows, so
 * that W16CLSM can see whose a class is.
 */
#include <windows.h>

static HINSTANCE own;

int w16_lib_main(WORD hInstance);

int w16_lib_main(WORD hInstance)
{
    own = (HINSTANCE) hInstance;

    return 1;
}

LRESULT FAR PASCAL __export W16LibProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    return msg == WM_USER ? 0x4C49L : DefWindowProc(hwnd, msg, wp, lp);
}

ATOM FAR PASCAL __export W16LibRegister(LPCSTR name, UINT style)
{
    static WNDCLASS wc;

    wc.style = style;
    wc.lpfnWndProc = W16LibProc;
    wc.hInstance = own;
    wc.lpszClassName = name;

    return RegisterClass(&wc);
}

/* A class that names a menu, and what the library is told of the menu's name. */
BOOL FAR PASCAL __export W16LibMenued(LPCSTR name, LPCSTR menu, LPSTR told)
{
    static WNDCLASS wc;

    wc.lpfnWndProc = W16LibProc;
    wc.hInstance = own;
    wc.lpszMenuName = menu;
    wc.lpszClassName = name;
    if (!RegisterClass(&wc) || !GetClassInfo(own, name, &wc)) {
        return FALSE;
    }
    lstrcpy(told, wc.lpszMenuName);

    return TRUE;
}

HWND FAR PASCAL __export W16LibMake(LPCSTR name)
{
    return CreateWindow(name, "", WS_POPUP, 0, 0, 10, 10, NULL, NULL, own, NULL);
}

BOOL FAR PASCAL __export W16LibForget(LPCSTR name)
{
    return UnregisterClass(name, own);
}
