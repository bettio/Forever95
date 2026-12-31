/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ExitWindows by each of its codes, and ExitWindowsExec, while a second copy
 * of the program will not have the session end: how that one is asked, what
 * it is told then, and what the calls answer. The program that calls is not
 * asked itself.
 */
#include "kit.h"

const char w16_name[] = "W16EXITW";

static const char other[] = "W16ExitStays";
static BOOL stays;
static BOOL silent;

LRESULT FAR PASCAL __export W16ExitProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_QUERYENDSESSION || msg == WM_ENDSESSION) {
        if (!silent) {
            w16_line(stays ? "other" : "own");
            w16_text("msg", msg == WM_ENDSESSION ? "end" : "query");
            w16_hex("w", wp, 4);
            /* The highest bit says that it is a user who leaves. */
            w16_hex("l", lp & 0x7FFFFFFFL, 8);
            w16_flush();
        }
        return msg == WM_ENDSESSION;
    }
    if (msg == WM_USER) {
        silent = TRUE;
    }
    if (msg == WM_DESTROY) {
        PostQuitMessage(0);
    }

    return DefWindowProc(hwnd, msg, wp, lp);
}

static HWND window(const char *name)
{
    WNDCLASS wc = {0};

    wc.lpfnWndProc = W16ExitProc;
    wc.hInstance = (HINSTANCE) w16_init[5];
    wc.lpszClassName = name;
    RegisterClass(&wc);

    return CreateWindow(name, "", WS_POPUP, 0, 0, 10, 10, NULL, NULL, wc.hInstance, NULL);
}

/* The second copy's window, once it is there or, for 0, once it is gone. */
static HWND window_when(BOOL there)
{
    HWND hwnd = FindWindow(other, NULL);
    DWORD until = GetTickCount() + 20000;

    while ((hwnd != NULL) != there && GetTickCount() < until) {
        Yield();
        hwnd = FindWindow(other, NULL);
    }

    return hwnd;
}

static void leaves(const char *tag, DWORD code)
{
    BOOL answer = ExitWindows(code, 0);

    w16_line(tag);
    w16_dec("answer", answer);
    w16_flush();
}

int w16_main(void)
{
    const BYTE FAR *tail = (const BYTE FAR *) MAKELP(GetCurrentPDB(), 0x80);
    char command[140];
    HWND hwnd;
    MSG msg;
    BOOL answer;

    stays = tail[0] != 0 && tail[tail[0]] == 's';
    hwnd = window(stays ? other : "W16Exit");
    if (stays) {
        while (GetMessage(&msg, NULL, 0, 0)) {
            DispatchMessage(&msg);
        }
        return 0;
    }
    GetModuleFileName((HINSTANCE) w16_init[5], command, sizeof(command));
    lstrcat(command, " s");
    w16_line("second");
    w16_dec("started", WinExec(command, SW_SHOWNA) >= 32 && window_when(TRUE) != NULL);
    w16_flush();
    /* One of its own that lies above the other's, where it would be asked first. */
    window("W16ExitAbove");
    leaves("exit", 0);
    leaves("restart", EW_RESTARTWINDOWS);
    leaves("reboot", EW_REBOOTSYSTEM);
    SendMessage(window_when(TRUE), WM_USER, 0, 0L);
    answer = ExitWindowsExec("C:\\COMMAND.COM", "/c");
    w16_line("exec");
    w16_dec("answer", answer);
    w16_flush();
    PostMessage(window_when(TRUE), WM_CLOSE, 0, 0L);
    window_when(FALSE);
    DestroyWindow(hwnd);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
