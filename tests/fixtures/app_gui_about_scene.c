/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The about box as a frame to hold: a window as big as SHOTS made Notepad's,
 * and ShellAboutA's box over it with the system's application icon and two
 * lines of the program's own words. The suite hashes the screen once the box
 * has settled; a timer then presses Enter, and the program ends once the box
 * has answered.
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

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define WM_TIMER 0x0113U
#define VK_RETURN 0x0D
#define SCAN_RETURN 0x1C
#define KEYEVENTF_KEYUP 0x0002U
#define IDI_APPLICATION 32512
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
__declspec(dllimport) void *__stdcall LoadIconA(void *hInstance, const char *lpIconName);
__declspec(dllimport) int __stdcall ShellAboutA(void *hWnd, const char *szApp,
                                                const char *szOtherStuff, void *hIcon);

static long __stdcall window_proc(void *window, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_TIMER) {
        KillTimer(window, SCENE_TIMER);
        keybd_event(VK_RETURN, SCAN_RETURN, 0, 0);
        keybd_event(VK_RETURN, SCAN_RETURN, KEYEVENTF_KEYUP, 0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    void *window;
    int answer;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "AboutScene";
    if (RegisterClassA(&window_class) == 0) {
        ExitProcess(1);
    }

    window = CreateWindowExA(0, "AboutScene", "About scene", WS_OVERLAPPEDWINDOW, 40, 40, 520,
                             360, 0, 0, GetModuleHandleA(0), 0);
    if (window == 0) {
        ExitProcess(2);
    }
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    SetTimer(window, SCENE_TIMER, SCENE_MS, 0);

    answer = ShellAboutA(window, "Scene Program", "Written for the scene\nby its own fixture",
                         LoadIconA(0, (const char *) IDI_APPLICATION));
    DestroyWindow(window);

    ExitProcess(answer == 1 ? 0 : 3);
}
