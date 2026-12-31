/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The memory that SetWindowPos keeps while it tells a window and those it owns
 * where they go (ADR-831): the call gives it back each time, and it goes with a
 * thread that ends inside one of those messages. Each line says what is looked
 * at, and 1 where it is so.
 */

#include "app_support.h"

typedef struct
{
    unsigned long dwLength;
    unsigned long dwMemoryLoad;
    unsigned long dwTotalPhys;
    unsigned long dwAvailPhys;
    unsigned long dwTotalPageFile;
    unsigned long dwAvailPageFile;
    unsigned long dwTotalVirtual;
    unsigned long dwAvailVirtual;
} MEMORYSTATUS;

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void __stdcall GlobalMemoryStatus(MEMORYSTATUS *lpBuffer);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize, void *lpStartAddress,
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) void __stdcall ExitThread(unsigned long dwExitCode);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define WM_WINDOWPOSCHANGING 0x0046U
#define HWND_TOP ((void *) 0)
#define HWND_BOTTOM ((void *) 1)
/* SWP_NOSIZE, SWP_NOMOVE and SWP_NOACTIVATE. */
#define ORDER_ALONE 0x0013U
#define PLACEMENTS 400U
#define PAGE 4096UL
#define ENDED_INSIDE 7UL

/* The owner whose thread ends as it is told of a placement. */
static void *ends_with;

static void say(const char *what, int so)
{
    static const char end[2][4] = {" 0\r\n", " 1\r\n"};
    unsigned long written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), what, app_strlen(what), &written, 0);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), end[so != 0], sizeof(end[0]), &written, 0);
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_WINDOWPOSCHANGING && hwnd == ends_with) {
        ExitThread(ENDED_INSIDE);
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* A window and one that it owns; the answer is the owner. */
static void *make_family(void)
{
    void *owner = CreateWindowExA(0, "PlaceMemory", "owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40,
                                  40, 200, 120, 0, 0, GetModuleHandleA(0), 0);

    (void) CreateWindowExA(0, "PlaceMemory", "owned", WS_POPUP | WS_VISIBLE, 60, 60, 80, 40, owner,
                           0, GetModuleHandleA(0), 0);

    return owner;
}

static unsigned long memory_left(void)
{
    MEMORYSTATUS status;

    status.dwLength = sizeof(status);
    GlobalMemoryStatus(&status);

    return status.dwAvailPhys;
}

static unsigned long __stdcall ends_inside(void *parameter)
{
    void *owner = make_family();

    (void) parameter;
    ends_with = owner;
    SetWindowPos(owner, HWND_BOTTOM, 0, 0, 0, 0, ORDER_ALONE);

    return 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA wc = {0};
    void *owner;
    void *thread;
    unsigned long id;
    unsigned long before;
    unsigned long after;
    unsigned long status = 0;
    unsigned int index;
    int placed = 1;

    wc.lpfnWndProc = (void *) procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.hbrBackground = (void *) 6;
    wc.lpszClassName = "PlaceMemory";
    (void) RegisterClassA(&wc);

    owner = make_family();
    before = memory_left();
    for (index = 0; index < PLACEMENTS; index++) {
        placed = placed && SetWindowPos(owner, index % 2 != 0 ? HWND_TOP : HWND_BOTTOM, 0, 0, 0, 0,
                                        ORDER_ALONE);
    }
    after = memory_left();
    say("four hundred placements of a window and its own", placed);
    /* A page each was taken for them. */
    say("keep no memory", after + PLACEMENTS / 2 * PAGE > before);

    thread = CreateThread(0, 0, (void *) ends_inside, 0, 0, &id);
    say("a thread ends inside one",
        WaitForSingleObject(thread, 5000) == 0 && GetExitCodeThread(thread, &status) &&
            status == ENDED_INSIDE);
    CloseHandle(thread);
    DestroyWindow(owner);
    ExitProcess(0);
}
