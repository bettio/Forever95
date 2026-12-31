/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a program may ask about the machine it is on: how much of the system's
 * resources is free, how many tasks there are, which a second copy of the
 * program makes one more, and TOOLHELP's figures of the memory, before a large
 * block is taken and after.
 */
#include "kit.h"

#include <toolhelp.h>

#define BLOCK 0x400000UL
#define PAGES (BLOCK / 4096)

const char w16_name[] = "W16AMNT";

static const char waiter[] = "W16AmntWaits";

/* The tasks of the walk, but for the one Windows 95 has for its KERNEL32. */
static int walked(void)
{
    TASKENTRY entry;
    int tasks = 0;
    BOOL more;

    entry.dwSize = sizeof(entry);
    for (more = TaskFirst(&entry); more && tasks < 100; more = TaskNext(&entry)) {
        tasks += lstrcmpi(entry.szModule, "KERNEL32") != 0;
    }

    return tasks;
}

LRESULT FAR PASCAL __export W16AmntProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_DESTROY) {
        PostQuitMessage(0);
    }

    return DefWindowProc(hwnd, msg, wp, lp);
}

/* The second copy: there until its window is closed. */
static int waits(void)
{
    WNDCLASS wc = {0};
    MSG msg;

    wc.lpfnWndProc = W16AmntProc;
    wc.hInstance = (HINSTANCE) w16_init[5];
    wc.lpszClassName = waiter;
    RegisterClass(&wc);
    CreateWindow(waiter, "", WS_POPUP, 0, 0, 10, 10, NULL, NULL, wc.hInstance, NULL);
    while (GetMessage(&msg, NULL, 0, 0)) {
        DispatchMessage(&msg);
    }

    return 0;
}

/* The second copy's window, once it is there or, for 0, once it is gone. */
static HWND window_when(BOOL there)
{
    HWND hwnd = FindWindow(waiter, NULL);
    DWORD until = GetTickCount() + 20000;

    while ((hwnd != NULL) != there && GetTickCount() < until) {
        Yield();
        hwnd = FindWindow(waiter, NULL);
    }

    return hwnd;
}

static void tasks(void)
{
    char command[140];
    WORD first = GetNumTasks();
    HINSTANCE other;
    HWND hwnd;

    w16_line("tasks");
    w16_dec("walked", first == walked());
    GetModuleFileName((HINSTANCE) w16_init[5], command, sizeof(command));
    lstrcat(command, " wait");
    other = (HINSTANCE) WinExec(command, SW_SHOWNA);
    hwnd = window_when(TRUE);
    w16_dec("started", other >= (HINSTANCE) 32 && hwnd != NULL);
    w16_dec("more", GetNumTasks() - first);
    w16_dec("walked", GetNumTasks() == walked());
    PostMessage(hwnd, WM_CLOSE, 0, 0L);
    window_when(FALSE);
    while (GetModuleUsage(other) != 0) {
        Yield();
    }
    w16_dec("then", GetNumTasks() - first);
    w16_flush();
}

static void resources(void)
{
    WORD both = GetFreeSystemResources(GFSR_SYSTEMRESOURCES);
    WORD gdi = GetFreeSystemResources(GFSR_GDIRESOURCES);
    WORD user = GetFreeSystemResources(GFSR_USERRESOURCES);

    w16_line("resources");
    w16_dec("least", both == (gdi < user ? gdi : user));
    w16_dec("most", both > 90 && gdi > 90 && user > 90 && gdi <= 100 && user <= 100);
    w16_dec("three", GetFreeSystemResources(3));
    w16_dec("last", GetFreeSystemResources(0xFFFF));
    w16_flush();
}

static void memory(void)
{
    MEMMANINFO info;
    MEMMANINFO less;
    HGLOBAL block;

    info.dwSize = sizeof(info);
    w16_line("memory");
    w16_dec("answer", MemManInfo(&info));
    w16_dec("size", info.dwSize);
    w16_dec("page", info.wPageSize);
    w16_dec("largest", info.dwLargestFreeBlock == info.dwMaxPagesAvailable * 4096);
    w16_dec("linear", info.dwFreeLinearSpace == info.dwMaxPagesAvailable);
    w16_dec("locked", info.dwMaxPagesLockable <= info.dwTotalUnlockedPages);
    w16_dec("free", info.dwFreePages < info.dwTotalPages);
    w16_dec("whole", info.dwTotalPages <= info.dwTotalLinearSpace);
    w16_flush();
    block = GlobalAlloc(GMEM_FIXED | GMEM_ZEROINIT, BLOCK);
    less.dwSize = 7;
    w16_line("taken");
    w16_dec("block", block != NULL);
    w16_dec("answer", MemManInfo(&less));
    w16_dec("size", less.dwSize);
    w16_dec("page", less.wPageSize);
    w16_dec("free", info.dwFreePages - less.dwFreePages >= PAGES - 16 &&
                        info.dwFreePages - less.dwFreePages < 2 * PAGES);
    w16_dec("whole", info.dwTotalPages == less.dwTotalPages);
    w16_flush();
    GlobalFree(block);
}

int w16_main(void)
{
    const BYTE FAR *tail = (const BYTE FAR *) MAKELP(GetCurrentPDB(), 0x80);

    if (tail[0] != 0 && tail[tail[0]] == 't') {
        return waits();
    }
    resources();
    tasks();
    memory();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
