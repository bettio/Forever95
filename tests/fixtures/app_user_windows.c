/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The USER32 windows program: a window with an EDIT child, and the calls
 * Notepad imports for its dialogs and its printing. GetWindowLongA and
 * SetWindowLongA, a subclassed procedure included; the child's text set and
 * read back by id; the pointer; the child under a point; the foreground; text
 * with tabs; and the two calls that do nothing yet. It reports what it found
 * in its exit status (ADR-029).
 */

#include "app_checks.h"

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
    long x;
    long y;
} POINT;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_BORDER 0x00800000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define WM_USER 0x0400U
#define WM_SETTEXT 0x000CU
#define GWL_WNDPROC (-4)
#define GWL_ID (-12)
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define GWL_USERDATA (-21)
#define EDIT_ID 42
#define ERROR_INVALID_WINDOW_HANDLE 1400UL
#define ERROR_INVALID_INDEX 1413UL

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetActiveWindow(void);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);
__declspec(dllimport) long __stdcall SendDlgItemMessageA(void *hDlg, int nIDDlgItem,
                                                        unsigned int Msg, unsigned int wParam,
                                                        long lParam);
__declspec(dllimport) int __stdcall GetDlgItemTextA(void *hDlg, int nIDDlgItem, char *lpString,
                                                    int nMaxCount);
__declspec(dllimport) int __stdcall GetCursorPos(POINT *lpPoint);
__declspec(dllimport) void *__stdcall ChildWindowFromPoint(void *hWndParent, POINT Point);
__declspec(dllimport) void *__stdcall GetLastActivePopup(void *hWnd);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) long __stdcall TabbedTextOutA(void *hDC, int X, int Y, const char *lpString,
                                                   int nCount, int nTabPositions,
                                                   const int *lpnTabStopPositions,
                                                   int nTabOrigin);
__declspec(dllimport) void *__stdcall GetSystemMenu(void *hWnd, int bRevert);
__declspec(dllimport) int __stdcall EndDialog(void *hDlg, int nResult);

static void *window;
static void *edit;
static long subclassed_calls;
static long original_procedure;

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* What the window answers once subclassed: WM_USER is caught, the rest goes on. */
static long __stdcall subclass_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                    long lparam)
{
    typedef long(__stdcall * Procedure)(void *, unsigned int, unsigned int, long);

    if (message == WM_USER) {
        subclassed_calls++;
        return 0x1234;
    }
    return ((Procedure) original_procedure)(hwnd, message, wparam, lparam);
}

static int check_longs(void)
{
    unsigned long errors[2];
    long values[4];

    values[0] = GetWindowLongA(window, GWL_STYLE);
    values[1] = GetWindowLongA(edit, GWL_ID);
    values[2] = SetWindowLongA(window, GWL_USERDATA, 0x5150);
    values[3] = GetWindowLongA(window, GWL_USERDATA);
    int basics = (values[0] & WS_OVERLAPPEDWINDOW) == WS_OVERLAPPEDWINDOW &&
                 (values[0] & WS_VISIBLE) != 0 && values[1] == EDIT_ID && values[2] == 0 &&
                 values[3] == 0x5150;

    /* A new style keeps the window as visible as it was. */
    SetWindowLongA(window, GWL_STYLE, WS_OVERLAPPEDWINDOW);
    int still_visible = (GetWindowLongA(window, GWL_STYLE) & WS_VISIBLE) != 0;

    SetWindowLongA(window, GWL_EXSTYLE, 0x200);
    int extended = GetWindowLongA(window, GWL_EXSTYLE) == 0x200;

    SetLastError(0);
    values[0] = GetWindowLongA(window, 64);
    errors[0] = GetLastError();
    values[1] = GetWindowLongA((void *) 0x1234, GWL_STYLE);
    errors[1] = GetLastError();

    return basics && still_visible && extended && values[0] == 0 &&
           errors[0] == ERROR_INVALID_INDEX && values[1] == 0 &&
           errors[1] == ERROR_INVALID_WINDOW_HANDLE;
}

static int check_subclass(void)
{
    long before;
    long answer;
    long after;

    original_procedure = SetWindowLongA(window, GWL_WNDPROC, (long) subclass_proc);
    answer = SendMessageA(window, WM_USER, 0, 0);
    before = SetWindowLongA(window, GWL_WNDPROC, original_procedure);
    after = SendMessageA(window, WM_USER, 0, 0);

    return original_procedure == (long) window_proc && before == (long) subclass_proc &&
           answer == 0x1234 && subclassed_calls == 1 && after == 0;
}

static int check_items(void)
{
    char text[16];
    int length[2];
    long told;

    told = SendDlgItemMessageA(window, EDIT_ID, WM_SETTEXT, 0, (long) "abc");
    length[0] = GetDlgItemTextA(window, EDIT_ID, text, sizeof(text));
    int read_back = told != 0 && length[0] == 3 && text[0] == 'a' && text[3] == '\0';

    text[0] = 'X';
    length[1] = GetDlgItemTextA(window, 99, text, sizeof(text));

    return read_back && length[1] == 0 && text[0] == '\0' &&
           SendDlgItemMessageA(window, 99, WM_SETTEXT, 0, (long) "x") == 0;
}

static int check_points(void)
{
    POINT point;
    POINT inside = {12, 12};
    POINT beside = {200, 100};
    POINT outside = {2000, 2000};

    int cursor = GetCursorPos(&point) && point.x >= 0 && point.x < 640 && point.y >= 0 &&
                 point.y < 480 && !GetCursorPos((POINT *) 0x1000);

    return cursor && ChildWindowFromPoint(window, inside) == edit &&
           ChildWindowFromPoint(window, beside) == window &&
           ChildWindowFromPoint(window, outside) == 0;
}

static int check_activation(void)
{
    return GetLastActivePopup(window) == window && SetForegroundWindow(edit) &&
           GetActiveWindow() == window && GetSystemMenu(window, 0) == 0;
}

/* Six-pixel cells: "a", a tab to 48, then "bc". */
static int check_tabs(void)
{
    static const int stops[] = {20};
    void *dc = GetDC(window);
    long extent[2];

    extent[0] = TabbedTextOutA(dc, 0, 0, "a\tbc", 4, 0, 0, 0);
    extent[1] = TabbedTextOutA(dc, 0, 20, "a\tb", 3, 1, stops, 0);
    ReleaseDC(window, dc);

    return extent[0] == ((16L << 16) | 60) && extent[1] == ((16L << 16) | 26);
}

static int check_end_dialog(void)
{
    return EndDialog(edit, 1) && (GetWindowLongA(edit, GWL_STYLE) & WS_VISIBLE) == 0 &&
           !EndDialog((void *) 0x1234, 1);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_WINDOWS";

    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_WINDOWS", "windows", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240,
                             0, 0, GetModuleHandleA(0), 0);
    edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 10, 100, 24,
                           window, (void *) EDIT_ID, GetModuleHandleA(0), 0);

    if (window != 0 && edit != 0) {
        ShowWindow(window, SW_SHOW);

        if (check_longs()) {
            bits |= APP_USER_WINDOWS_LONGS;
        }
        if (check_subclass()) {
            bits |= APP_USER_WINDOWS_SUBCLASS;
        }
        if (check_items()) {
            bits |= APP_USER_WINDOWS_ITEMS;
        }
        if (check_points()) {
            bits |= APP_USER_WINDOWS_POINTS;
        }
        if (check_activation()) {
            bits |= APP_USER_WINDOWS_ACTIVATION;
        }
        if (check_tabs()) {
            bits |= APP_USER_WINDOWS_TABS;
        }
        if (check_end_dialog()) {
            bits |= APP_USER_WINDOWS_END_DIALOG;
        }
        DestroyWindow(window);
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
