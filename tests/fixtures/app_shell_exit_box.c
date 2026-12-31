/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * SHELL32 #60 ExitWindowsDialog, imported by its ordinal as TASKMAN imports
 * it (Q80RISK exit): the fake desktop over the screen, dimmed; the Shut Down
 * box over it, centred, its first radio button checked and focused, Yes its
 * default; a second call while it is up answering 0 at once; Help changing
 * nothing; a choice clicked checked and the box still up; and Cancel answering
 * 0x10 with the last error left alone, the fake desktop gone. A timer of the
 * owner's looks at the box and cancels it, as Q80RISK's did; Yes is pressed in
 * app_shell_exit_asks.c. It reports what it found in its exit status (ADR-029).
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
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) unsigned long __stdcall GetWindowThreadProcessId(void *hWnd,
                                                                      unsigned long *lpdwProcessId);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) void *__stdcall GetFocus(void);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) int __stdcall GetDlgCtrlID(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
/* By ordinal: shell32_exit_box.def numbers it and gives it no name, as Windows 95 does. */
__declspec(dllimport) unsigned long __stdcall ExitWindowsDialog(void *hwndOwner);

#define WM_COMMAND 0x0111U
#define DM_GETDEFID 0x0400U
#define BM_GETCHECK 0x00F0U
#define BM_CLICK 0x00F5U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define GW_HWNDNEXT 2U
#define GW_OWNER 4U
#define GW_CHILD 5U
#define IDCANCEL 2
#define ID_HELP 9
#define ID_SHUT_DOWN 14336
#define ID_RESTART 14337
#define ID_LOG_OFF 14338
#define ID_DOS 14339
#define COLOR_WINDOW 5
#define SENTINEL 0x5A5AUL
#define LOOK_MS 400U
#define FAKE_DESKTOP "FakeDesktopWClass"
#define ICON_ITEM 5

static void *owner;
static int looked;
static int fake_right;
static int box_right;
static int radios_right;
static int dimmed;
static int nested;
static unsigned long nested_before;
static int helped;
static int chosen;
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

static int rect_is(void *window, long left, long top, long right, long bottom)
{
    RECT rect;

    GetWindowRect(window, &rect);
    return rect.left == left && rect.top == top && rect.right == right && rect.bottom == bottom;
}

/* The caller's own, over the whole screen, topmost, disabled by the box above it (80R:88). */
static int fake_desktop_right(void *fake)
{
    unsigned long pid = 0;

    GetWindowThreadProcessId(fake, &pid);
    return fake != 0 && pid == GetCurrentProcessId() && IsWindowVisible(fake) &&
           rect_is(fake, 0, 0, 640, 480) &&
           (unsigned long) GetWindowLongA(fake, GWL_STYLE) == 0x9C000000UL &&
           (unsigned long) GetWindowLongA(fake, GWL_EXSTYLE) == 0x00000088UL;
}

/* Centred, topmost, owned by the fake desktop, in front, Yes its default (80R:89-90). */
static int box_shaped(void *box, void *fake)
{
    void *focus = GetFocus();

    return rect_is(box, 146, 129, 493, 351) &&
           (unsigned long) GetWindowLongA(box, GWL_STYLE) == 0x94C800C4UL &&
           (unsigned long) GetWindowLongA(box, GWL_EXSTYLE) == 0x00010109UL &&
           GetWindow(box, GW_OWNER) == fake && GetForegroundWindow() == box && focus != 0 &&
           GetDlgCtrlID(focus) == ID_SHUT_DOWN &&
           (unsigned long) SendMessageA(box, DM_GETDEFID, 0, 0) == 0x534B0001UL;
}

static int radio(void *box, int id, unsigned long style, long check)
{
    void *button = GetDlgItem(box, id);

    return button != 0 && (unsigned long) GetWindowLongA(button, GWL_STYLE) == style &&
           SendMessageA(button, BM_GETCHECK, 0, 0) == check;
}

/* The first checked and a tab stop, the others not; the picture named by its number (80R:91-101). */
static int radios_shaped(void *box)
{
    void *child = GetWindow(box, GW_CHILD);
    char title[8];
    int index;

    for (index = 0; index < ICON_ITEM && child != 0; index++) {
        child = GetWindow(child, GW_HWNDNEXT);
    }
    title[0] = '\0';
    if (child != 0) {
        GetWindowTextA(child, title, sizeof(title));
    }
    return radio(box, ID_SHUT_DOWN, 0x50010009UL, 1) && radio(box, ID_RESTART, 0x50000009UL, 0) &&
           radio(box, ID_DOS, 0x50000009UL, 0) && radio(box, ID_LOG_OFF, 0x50000009UL, 0) &&
           title[0] == '\xFF' && title[1] == '\x88' && title[2] == '\0';
}

/* Every other pixel of the screen black, where x + y is odd, as SHELL32's halftone lays it. */
static int screen_dimmed(void)
{
    void *screen = GetDC(0);
    int dark = GetPixel(screen, 1, 0) == 0 && GetPixel(screen, 0, 1) == 0 &&
               GetPixel(screen, 0, 0) != 0 && GetPixel(screen, 1, 1) != 0;

    ReleaseDC(0, screen);
    return dark;
}

static long checked(void *box, int id)
{
    return SendMessageA(GetDlgItem(box, id), BM_GETCHECK, 0, 0);
}

/* Still up, the choice checked and the first not, then cancelled. */
static void __stdcall choose(void *hwnd, unsigned int message, unsigned int id, unsigned long time)
{
    void *box = FindWindowA("#32770", "Shut Down");

    (void) hwnd;
    (void) message;
    (void) time;
    KillTimer(owner, id);
    chosen = box != 0 && IsWindowVisible(box) && checked(box, ID_DOS) == 1 &&
             checked(box, ID_SHUT_DOWN) == 0;
    if (box != 0) {
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
    }
}

static void __stdcall look(void *hwnd, unsigned int message, unsigned int id, unsigned long time)
{
    void *box = FindWindowA("#32770", "Shut Down");
    void *fake = FindWindowA(FAKE_DESKTOP, 0);
    unsigned long answer;

    (void) hwnd;
    (void) message;
    (void) time;
    if (box == 0 || looked != 0) {
        return;
    }
    KillTimer(owner, id);
    looked++;
    fake_right = fake_desktop_right(fake);
    box_right = box_shaped(box, fake);
    radios_right = radios_shaped(box);
    dimmed = screen_dimmed();
    /* Its own stack check: the outer call's is still open. */
    nested_before = app_stack_pointer();
    answer = ExitWindowsDialog(owner);
    nested = nested_before == app_stack_pointer() && answer == 0 && IsWindow(box) &&
             FindWindowA("#32770", "Shut Down") == box;
    SendMessageA(box, WM_COMMAND, ID_HELP, 0);
    helped = IsWindow(box) && IsWindowVisible(box);
    /*
     * A choice is made, not pressed. Whether the click ended the box shows
     * only once the box's loop has seen it, so a later tick looks; a box it
     * ended leaves no loop to bring that tick.
     */
    SendMessageA(GetDlgItem(box, ID_DOS), BM_CLICK, 0, 0);
    SetTimer(owner, 2, LOOK_MS, (void *) choose);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    WNDCLASSA window_class;
    unsigned long answer;

    window_class.style = 0;
    window_class.lpfnWndProc = plain_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_EXIT_OWNER";
    RegisterClassA(&window_class);
    owner = CreateWindowExA(0, "F95_EXIT_OWNER", "owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 200,
                            150, 240, 120, 0, 0, GetModuleHandleA(0), 0);

    SetTimer(owner, 1, LOOK_MS, (void *) look);
    SetLastError(SENTINEL);
    CALL(answer = ExitWindowsDialog(owner));
    if (fake_right) {
        checks |= APP_EXIT_BOX_FAKE_DESKTOP;
    }
    if (box_right && radios_right) {
        checks |= APP_EXIT_BOX_SHAPE;
    }
    if (dimmed) {
        checks |= APP_EXIT_BOX_DIMMED;
    }
    if (nested && helped) {
        checks |= APP_EXIT_BOX_NESTED;
    }
    if (chosen) {
        checks |= APP_EXIT_BOX_CHOICE;
    }
    if (looked == 1 && answer == 0x10 && GetLastError() == SENTINEL &&
        FindWindowA(FAKE_DESKTOP, 0) == 0 && IsWindow(owner)) {
        checks |= APP_EXIT_BOX_CANCEL;
    }

    DestroyWindow(owner);
    if (stack_balanced) {
        checks |= APP_EXIT_BOX_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
