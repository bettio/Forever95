/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * SHELL32's functions Windows 95 exports by ordinal only, imported by their
 * ordinals as TASKMAN and REGEDIT import them: #48 PathSetDlgItemPath cutting a
 * path to its control, #181 RegisterShellHook's answers, #195 SHFree giving a
 * block back (Q80SHL path, hook, shfree). It reports what it found in its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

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
    long cx;
    long cy;
} SIZE;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);
__declspec(dllimport) void *__stdcall GetProcAddress(void *hModule, const char *lpProcName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void *__stdcall GetProcessHeap(void);
__declspec(dllimport) void *__stdcall HeapAlloc(void *hHeap, unsigned long dwFlags,
                                               unsigned long dwBytes);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall GetTextExtentPointA(void *hdc, const char *lpString, int cbString,
                                                       SIZE *lpSize);
/* By ordinal: shell32_unnamed.def numbers these and gives them no name, as Windows 95 does. */
__declspec(dllimport) void __stdcall PathSetDlgItemPath(void *hDlg, int id, const char *pszPath);
__declspec(dllimport) int __stdcall RegisterShellHook(void *hwnd, unsigned long fn);
__declspec(dllimport) void __stdcall SHFree(void *pv);

#define WM_SETFONT 0x0030U
#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define DEFAULT_GUI_FONT 17
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define COLOR_WINDOW 5
#define ERROR_PROC_NOT_FOUND 127
#define SENTINEL 0x5A5AUL
#define PATH_ID 101
#define DEEP "C:\\W95T\\TMP\\ONE\\TWO\\THREE\\FOUR\\FIVE\\SIX\\FILE.TXT"

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static long __stdcall plain_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int equal(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static int length_of(const char *text)
{
    int length = 0;

    while (text[length] != '\0') {
        length++;
    }
    return length;
}

/* The path set into a control @p width wide; whether it shows @p want. */
static int shows(void *dialog, void *control, int width, const char *path, const char *want)
{
    char text[300];

    SetWindowPos(control, 0, 0, 0, width, 16, SWP_NOMOVE | SWP_NOZORDER);
    CALL(PathSetDlgItemPath(dialog, PATH_ID, path));
    text[0] = 'x';
    text[1] = '\0';
    GetWindowTextA(control, text, sizeof(text));
    return equal(text, want);
}

/* How wide a text is in the dialog font. */
static long width_of(void *control, const char *text)
{
    void *dc = GetDC(control);
    SIZE size = {0, 0};

    SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    GetTextExtentPointA(dc, text, length_of(text), &size);
    ReleaseDC(control, dc);
    return size.cx;
}

static unsigned long check_paths(void)
{
    unsigned long checks = 0;
    void *dialog = CreateWindowExA(0, "F95_UNNAMED", "d", WS_POPUP, 0, 0, 500, 100, 0, 0,
                                   GetModuleHandleA(0), 0);
    void *control = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE, 0, 0, 400, 16, dialog,
                                    (void *) PATH_ID, GetModuleHandleA(0), 0);
    long cut = width_of(control, "C:\\W95T\\T...\\FILE.TXT");

    /* No font: whole, however narrow (80:403-466). */
    if (shows(dialog, control, 0, DEEP, DEEP) && shows(dialog, control, 24, DEEP, DEEP)) {
        checks |= APP_UNNAMED_NO_FONT;
    }

    SendMessageA(control, WM_SETFONT, (unsigned int) GetStockObject(DEFAULT_GUI_FONT), 0);
    if (shows(dialog, control, 400, DEEP, DEEP) && shows(dialog, control, 0, DEEP, "...\\FILE.TXT") &&
        shows(dialog, control, (int) cut, DEEP, "C:\\W95T\\T...\\FILE.TXT") &&
        shows(dialog, control, (int) cut - 1, DEEP, "C:\\W95T\\...\\FILE.TXT") &&
        shows(dialog, control, 0, "FILE.TXT", "") && shows(dialog, control, 0, "C:\\", "") &&
        shows(dialog, control, 0, "", "")) {
        checks |= APP_UNNAMED_PATH;
    }

    DestroyWindow(dialog);
    return checks;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    WNDCLASSA window_class;
    void *shell32 = LoadLibraryA("SHELL32.DLL");
    void *window;
    void *block;
    void *again;
    int live;
    int quit;
    int dead;

    window_class.style = 0;
    window_class.lpfnWndProc = plain_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_UNNAMED";
    RegisterClassA(&window_class);

    /* Bound by ordinal, and no name finds them (80:8-13, 22-27). */
    SetLastError(SENTINEL);
    if (GetProcAddress(shell32, (const char *) 48) == (void *) PathSetDlgItemPath &&
        GetProcAddress(shell32, (const char *) 181) == (void *) RegisterShellHook &&
        GetProcAddress(shell32, (const char *) 195) == (void *) SHFree &&
        GetLastError() == SENTINEL && GetProcAddress(shell32, "SHFree") == 0 &&
        GetLastError() == ERROR_PROC_NOT_FOUND) {
        checks |= APP_UNNAMED_BOUND;
    }

    checks |= check_paths();

    window = CreateWindowExA(0, "F95_UNNAMED", "h", WS_POPUP, 0, 0, 10, 10, 0, 0,
                             GetModuleHandleA(0), 0);
    SetLastError(SENTINEL);
    CALL(live = RegisterShellHook(window, 1));
    CALL(quit = RegisterShellHook(window, 0));
    DestroyWindow(window);
    CALL(dead = RegisterShellHook(window, 1));
    if (live == -4 && quit == 1 && dead == -4 && GetLastError() == SENTINEL) {
        checks |= APP_UNNAMED_HOOK;
    }

    /* The block goes back to the heap it came from: the next one of its size is it. */
    block = HeapAlloc(GetProcessHeap(), 0, 64);
    SetLastError(SENTINEL);
    CALL(SHFree(block));
    CALL(SHFree(0));
    again = HeapAlloc(GetProcessHeap(), 0, 64);
    if (block != 0 && again == block && GetLastError() == SENTINEL) {
        checks |= APP_UNNAMED_SHFREE;
    }

    if (stack_balanced) {
        checks |= APP_UNNAMED_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
