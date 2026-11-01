/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The memo scroll program: a window at 40,40, 320 by 240, whose client
 * holds a multi-line EDIT with both scroll bars at 0,0, 200 by 120, with
 * thirty numbered lines and one too long for the box. It waits for the
 * host's clicks on the box's bars and ends when it is closed. The suite
 * reads where the clicks left the bars.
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
#define WS_HSCROLL 0x00100000UL
#define ES_MULTILINE 0x0004UL
#define ES_NOHIDESEL 0x0100UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define WM_DESTROY 0x0002U
#define EDIT_ID 15

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SetWindowTextA(void *hWnd, const char *lpString);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                               unsigned int wMsgFilterMax);
__declspec(dllimport) int __stdcall TranslateMessage(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);

static char text[512];

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* "line 00" to "line 29", the first one long enough to scroll sideways. */
static void fill_text(void)
{
    unsigned int used = 0;
    unsigned int line;
    unsigned int index;

    for (line = 0; line < 30; line++) {
        text[used++] = 'l';
        text[used++] = 'i';
        text[used++] = 'n';
        text[used++] = 'e';
        text[used++] = ' ';
        text[used++] = (char) ('0' + line / 10);
        text[used++] = (char) ('0' + line % 10);
        if (line == 0) {
            for (index = 0; index < 40; index++) {
                text[used++] = '.';
            }
        }
        if (line != 29) {
            text[used++] = '\r';
            text[used++] = '\n';
        }
    }
    text[used] = '\0';
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    MSG message;
    void *window;
    void *edit;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_MEMO_SCROLL";
    RegisterClassA(&window_class);

    window = CreateWindowExA(0, "F95_MEMO_SCROLL", "scroll", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240,
                             0, 0, GetModuleHandleA(0), 0);
    edit = CreateWindowExA(0, "EDIT", "",
                           WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE |
                               ES_NOHIDESEL,
                           0, 0, 200, 120, window, (void *) EDIT_ID, GetModuleHandleA(0), 0);
    if (window == 0 || edit == 0) {
        ExitProcess(1);
    }

    fill_text();
    SetWindowTextA(edit, text);
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);

    while (GetMessageA(&message, 0, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }

    ExitProcess(0);
}
