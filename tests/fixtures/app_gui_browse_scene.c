/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * SHBrowseForFolderA's folder form as a frame to hold: a window, and the box
 * over it with the Desktop, My Computer selected and expanded with C: under
 * it, and the Recycle Bin, OK disabled as BIF_RETURNONLYFSDIRS has it on My
 * Computer. The suite hashes the screen once the box has settled; a timer then
 * presses Esc, and the program ends once the box has answered NULL.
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
    void *hwndOwner;
    const void *pidlRoot;
    char *pszDisplayName;
    const char *lpszTitle;
    unsigned int ulFlags;
    void *lpfn;
    long lParam;
    int iImage;
} BROWSEINFOA;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define WM_TIMER 0x0113U
#define VK_ESCAPE 0x1B
#define SCAN_ESCAPE 0x01
#define KEYEVENTF_KEYUP 0x0002U
#define BIF_RETURNONLYFSDIRS 0x0001U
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
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                     unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall SHBrowseForFolderA(BROWSEINFOA *lpbi);

static long __stdcall window_proc(void *window, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_TIMER) {
        KillTimer(window, SCENE_TIMER);
        keybd_event(VK_ESCAPE, SCAN_ESCAPE, 0, 0);
        keybd_event(VK_ESCAPE, SCAN_ESCAPE, KEYEVENTF_KEYUP, 0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

void mainCRTStartup(void)
{
    static char display[260];
    WNDCLASSA window_class;
    BROWSEINFOA info;
    void *window;
    void *chosen;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "BrowseScene";
    if (RegisterClassA(&window_class) == 0) {
        ExitProcess(1);
    }

    window = CreateWindowExA(0, "BrowseScene", "Browse scene", WS_OVERLAPPEDWINDOW, 40, 40, 520,
                             360, 0, 0, GetModuleHandleA(0), 0);
    if (window == 0) {
        ExitProcess(2);
    }
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    SetTimer(window, SCENE_TIMER, SCENE_MS, 0);

    info.hwndOwner = window;
    info.pidlRoot = 0;
    info.pszDisplayName = display;
    info.lpszTitle = "Choose the folder for this scene";
    info.ulFlags = BIF_RETURNONLYFSDIRS;
    info.lpfn = 0;
    info.lParam = 0;
    info.iImage = 0;
    chosen = SHBrowseForFolderA(&info);
    DestroyWindow(window);

    ExitProcess(chosen == 0 ? 0 : 3);
}
