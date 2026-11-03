/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The three kinds of combo box as a frame to hold: a simple one, its list
 * always there; a drop-down one with its list put down by CB_SHOWDROPDOWN,
 * over the window and past its bottom; and a sorted drop-down list with the
 * focus, its field highlighted inside the focus rectangle. The suite hashes
 * the screen once everything has settled; a timer then ends the program.
 */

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

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_VSCROLL 0x00200000UL
#define WS_TABSTOP 0x00010000UL
#define CBS_SIMPLE 0x0001UL
#define CBS_DROPDOWN 0x0002UL
#define CBS_DROPDOWNLIST 0x0003UL
#define CBS_SORT 0x0100UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define WM_TIMER 0x0113U
#define WM_DESTROY 0x0002U
#define CB_ADDSTRING 0x0143U
#define CB_SETCURSEL 0x014EU
#define CB_SHOWDROPDOWN 0x014FU
#define SCENE_TIMER 1
#define SCENE_MS 1500

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                     unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                               unsigned int wMsgFilterMax);
__declspec(dllimport) int __stdcall TranslateMessage(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);

static long __stdcall window_proc(void *window, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_TIMER) {
        DestroyWindow(window);
        return 0;
    }
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void *combo(void *window, unsigned long kind, int x, int id, const char *const *items,
                   int count, int selected)
{
    void *box = CreateWindowExA(0, "ComboBox", "",
                                WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_TABSTOP | kind, x, 10,
                                90, 120, window, (void *) id, GetModuleHandleA(0), 0);
    int index;

    for (index = 0; box != 0 && index < count; index++) {
        SendMessageA(box, CB_ADDSTRING, 0, (long) items[index]);
    }
    if (box != 0) {
        SendMessageA(box, CB_SETCURSEL, (unsigned int) selected, 0);
    }
    return box;
}

void mainCRTStartup(void)
{
    static const char *const simple[] = {"one", "two", "three"};
    static const char *const drop[] = {"item 00", "item 01", "item 02", "item 03",
                                       "item 04", "item 05", "item 06", "item 07"};
    static const char *const sorted[] = {"cherry", "Banana", "apple", "berry"};
    WNDCLASSA window_class;
    MSG message;
    void *window;
    void *drop_down;
    void *drop_list;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "ComboScene";
    if (RegisterClassA(&window_class) == 0) {
        ExitProcess(1);
    }

    window = CreateWindowExA(0, "ComboScene", "Combo boxes", WS_OVERLAPPEDWINDOW, 60, 60, 330,
                             130, 0, 0, GetModuleHandleA(0), 0);
    if (window == 0 || combo(window, CBS_SIMPLE, 10, 1, simple, 3, 1) == 0) {
        ExitProcess(2);
    }
    drop_down = combo(window, CBS_DROPDOWN, 110, 2, drop, 8, 3);
    drop_list = combo(window, CBS_DROPDOWNLIST | CBS_SORT, 210, 3, sorted, 4, 0);
    if (drop_down == 0 || drop_list == 0) {
        ExitProcess(3);
    }

    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    SetFocus(drop_list);
    SendMessageA(drop_down, CB_SHOWDROPDOWN, 1, 0);
    SetTimer(window, SCENE_TIMER, SCENE_MS, 0);

    while (GetMessageA(&message, 0, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }

    ExitProcess(0);
}
