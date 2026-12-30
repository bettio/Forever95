/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A message box is a dialog told WM_INITDIALOG: a WH_CBT hook subclasses the
 * box as it is made, as MFC's does, and the box's WM_INITDIALOG finds it still
 * hidden and its owner already disabled, so that the hook's procedure may
 * centre it over its owner, as MFC does Paint's and WordPad's boxes (run 12's
 * SHOTSPA PA10, SHOTSWP WP09). A timer closes the box once it shows, where the
 * procedure put it. The Color box and the Explorer-style Open box show
 * themselves inside their WM_INITDIALOG, so a procedure that centres only a
 * box still hidden after it leaves them where their templates put them, as
 * MFC left Paint's Edit Colors and WordPad's Save As; the Font box is still
 * hidden then, and MFC centred it (run 12's PA33, WP29, WP12). The Color
 * box opened by Define Custom Colors draws its other half, the colour
 * matrix there among it, as Paint's Edit Colors did on Windows 95 (PA34).
 * It reports through its exit status (ADR-029).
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

typedef long(__stdcall *WNDPROC)(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam);

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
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
__declspec(dllimport) long __stdcall CallWindowProcA(WNDPROC lpPrevWndFunc, void *hWnd,
                                                    unsigned int Msg, unsigned int wParam,
                                                    long lParam);
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);
__declspec(dllimport) void *__stdcall SetWindowsHookExA(int idHook, void *lpfn, void *hmod,
                                                       unsigned long dwThreadId);
__declspec(dllimport) long __stdcall CallNextHookEx(void *hhk, int nCode, unsigned int wParam,
                                                   long lParam);
__declspec(dllimport) int __stdcall UnhookWindowsHookEx(void *hhk);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpClassName, int nMaxCount);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowEnabled(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                     unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText,
                                                const char *lpCaption, unsigned int uType);
__declspec(dllimport) int __stdcall ChooseColorA(void *lpcc);
__declspec(dllimport) int __stdcall ChooseFontA(void *lpcf);
__declspec(dllimport) int __stdcall GetOpenFileNameA(void *lpofn);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WH_CBT 5
#define HCBT_CREATEWND 3
#define GWL_WNDPROC (-4)
#define WM_INITDIALOG 0x0110U
#define WM_COMMAND 0x0111U
#define WM_TIMER 0x0113U
#define IDOK 1
#define IDCANCEL 2
#define CF_SCREENFONTS 0x00000001UL
#define OFN_EXPLORER 0x00080000UL
#define MB_OK 0U
#define SWP_NOSIZE 0x0001U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define BOX_TIMER 1U
#define CC_ENABLEHOOK 0x00000010UL
#define ID_DEFINE 719
#define ID_MATRIX 710
#define OPEN_TIMER 2U
#define DRAWN_TIMER 3U

static unsigned long checks;
/* The colour matrix's middle on the screen, before the Color box opened and after. */
static unsigned long matrix_before;
static unsigned long matrix_after;
static void *owner;
static void *hook;
static void *box;
static WNDPROC box_old;
static int told;
static int hidden_then;
static int disabled_then;
static RECT centred;
static RECT shown;
/* The common box the hook subclassed, and whether it was showing after its WM_INITDIALOG: -1 untold. */
static void *common;
static WNDPROC common_old;
static int common_shown;

static long __stdcall box_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                    long lparam)
{
    if (message == WM_INITDIALOG) {
        RECT frame;
        RECT around;

        told++;
        hidden_then = !IsWindowVisible(hwnd);
        disabled_then = !IsWindowEnabled(owner);
        GetWindowRect(hwnd, &frame);
        GetWindowRect(owner, &around);
        centred.left = around.left + ((around.right - around.left) - (frame.right - frame.left)) / 2;
        centred.top = around.top + ((around.bottom - around.top) - (frame.bottom - frame.top)) / 2;
        SetWindowPos(hwnd, 0, centred.left, centred.top, 0, 0,
                     SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }

    return CallWindowProcA(box_old, hwnd, message, wparam, lparam);
}

static int dialog(void *hwnd)
{
    static const char expected[] = "#32770";
    char name[16];
    int at = 0;

    if (GetClassNameA(hwnd, name, sizeof(name)) == 0) {
        return 0;
    }
    while (expected[at] != 0 && name[at] == expected[at]) {
        at++;
    }

    return expected[at] == 0 && name[at] == 0;
}

/*
 * A box already showing after its own WM_INITDIALOG is left where it is, as
 * MFC leaves one. The box is cancelled once read.
 */
static long __stdcall common_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                       long lparam)
{
    long answer = CallWindowProcA(common_old, hwnd, message, wparam, lparam);

    if (message == WM_INITDIALOG) {
        common_shown = IsWindowVisible(hwnd) != 0;
        PostMessageA(hwnd, WM_COMMAND, IDCANCEL, 0);
    }

    return answer;
}

static long __stdcall cbt(int code, unsigned int wparam, long lparam)
{
    if (code == HCBT_CREATEWND && box == 0 && dialog((void *) wparam)) {
        box = (void *) wparam;
        box_old = (WNDPROC) SetWindowLongA(box, GWL_WNDPROC, (long) box_procedure);
    } else if (code == HCBT_CREATEWND && box != 0 && common == 0 && dialog((void *) wparam)) {
        common = (void *) wparam;
        common_old = (WNDPROC) SetWindowLongA(common, GWL_WNDPROC, (long) common_procedure);
    }

    return CallNextHookEx(hook, code, wparam, lparam);
}

/* Whether a common box, made by @p make with @p structure, was showing after its WM_INITDIALOG. */
static int shown_after_init(int(__stdcall *make)(void *), unsigned long *structure)
{
    common = 0;
    common_shown = -1;
    make(structure);

    return common_shown;
}

/* The three boxes run 12 saw under MFC, each in its plainest form. */
static void check_common_boxes(void)
{
    static unsigned long colours[16];
    static unsigned long colour[9];
    static unsigned char face[60];
    static unsigned long font[15];
    static char name[260];
    static unsigned long open[19];

    app_fill(colour, 0, sizeof(colour));
    colour[0] = sizeof(colour);
    colour[1] = (unsigned long) owner;
    colour[4] = (unsigned long) colours;
    if (shown_after_init(ChooseColorA, colour) == 1) {
        checks |= APP_GUI_BOX_INIT_COLOR_SHOWN;
    }

    app_fill(open, 0, sizeof(open));
    open[0] = sizeof(open);
    open[1] = (unsigned long) owner;
    open[7] = (unsigned long) name;
    open[8] = sizeof(name);
    open[13] = OFN_EXPLORER;
    if (shown_after_init(GetOpenFileNameA, open) == 1) {
        checks |= APP_GUI_BOX_INIT_OPEN_SHOWN;
    }

    app_fill(font, 0, sizeof(font));
    font[0] = sizeof(font);
    font[1] = (unsigned long) owner;
    font[3] = (unsigned long) face;
    font[5] = CF_SCREENFONTS;
    if (shown_after_init(ChooseFontA, font) == 0) {
        checks |= APP_GUI_BOX_INIT_FONT_HIDDEN;
    }
}

/* The matrix's middle on the screen, where the box's other half goes when it opens. */
static unsigned long matrix_middle(void *box)
{
    RECT matrix;
    void *screen;
    unsigned long colour;

    GetWindowRect(GetDlgItem(box, ID_MATRIX), &matrix);
    screen = GetDC(0);
    colour = GetPixel(screen, (matrix.left + matrix.right) / 2, (matrix.top + matrix.bottom) / 2);
    ReleaseDC(0, screen);

    return colour;
}

/* Define Custom Colors pressed once the box shows, the matrix read before and after. */
static unsigned int __stdcall opening_hook(void *box, unsigned int message, unsigned int wparam,
                                           long lparam)
{
    (void) lparam;
    if (message == WM_INITDIALOG) {
        SetTimer(box, OPEN_TIMER, 100, 0);
        return 1;
    }
    if (message == WM_TIMER && wparam == OPEN_TIMER) {
        KillTimer(box, OPEN_TIMER);
        matrix_before = matrix_middle(box);
        SendMessageA(box, WM_COMMAND, ID_DEFINE, (long) GetDlgItem(box, ID_DEFINE));
        SetTimer(box, DRAWN_TIMER, 200, 0);
        return 1;
    }
    if (message == WM_TIMER && wparam == DRAWN_TIMER) {
        KillTimer(box, DRAWN_TIMER);
        matrix_after = matrix_middle(box);
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
        return 1;
    }

    return 0;
}

static void check_color_opened(void)
{
    static unsigned long colours[16];
    static unsigned long colour[9];

    app_fill(colour, 0, sizeof(colour));
    colour[0] = sizeof(colour);
    colour[1] = (unsigned long) owner;
    colour[4] = (unsigned long) colours;
    colour[5] = CC_ENABLEHOOK;
    colour[7] = (unsigned long) opening_hook;
    matrix_before = 0xFFFFFFFFUL;
    matrix_after = 0xFFFFFFFFUL;
    ChooseColorA(colour);
    if (matrix_before != 0xFFFFFFFFUL && matrix_after != 0xFFFFFFFFUL &&
        matrix_after != matrix_before) {
        checks |= APP_GUI_BOX_INIT_COLOR_OPENED;
    }
}

static long __stdcall owner_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    if (message == WM_TIMER && wparam == BOX_TIMER) {
        KillTimer(hwnd, BOX_TIMER);
        if (box != 0) {
            GetWindowRect(box, &shown);
            PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
        }
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

void mainCRTStartup(void)
{
    WNDCLASSA kind = {0, (void *) owner_procedure, 0, 0, 0, 0, 0, 0, 0, "Owner"};
    int answer;

    kind.hInstance = GetModuleHandleA(0);
    RegisterClassA(&kind);
    owner = CreateWindowExA(0, "Owner", "Owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 560,
                            410, 0, 0, kind.hInstance, 0);
    hook = SetWindowsHookExA(WH_CBT, (void *) cbt, 0, GetCurrentThreadId());
    if (owner == 0 || hook == 0) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    SetTimer(owner, BOX_TIMER, 300, 0);
    answer = MessageBoxA(owner, "Told", "Box", MB_OK);
    check_common_boxes();
    UnhookWindowsHookEx(hook);
    check_color_opened();
    if (told == 1 && hidden_then) {
        checks |= APP_GUI_BOX_INIT_TOLD;
    }
    if (told == 1 && disabled_then) {
        checks |= APP_GUI_BOX_INIT_OWNER;
    }
    if (told == 1 && shown.left == centred.left && shown.top == centred.top) {
        checks |= APP_GUI_BOX_INIT_CENTRED;
    }
    if (answer == IDOK) {
        checks |= APP_GUI_BOX_INIT_ANSWERED;
    }
    DestroyWindow(owner);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
