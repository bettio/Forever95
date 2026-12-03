/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A modal box laid out as our Explorer-style Save As box, over a red window:
 * the Open box's template's items where it has them, the list in the
 * view's place, and a window made at WM_INITDIALOG in the toolbar's. Its
 * face round a dozen controls takes more rectangles than a visible region
 * holds until they are joined. Once its controls painted, the gaps between
 * them and the margins to the right of the list and the buttons show the
 * box's face, and nothing of the red under it. It reports through its exit
 * status (ADR-029).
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
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall DialogBoxIndirectParamA(void *hInstance,
                                                           const void *hDialogTemplate,
                                                           void *hWndParent, void *lpDialogFunc,
                                                           long dwInitParam);
__declspec(dllimport) int __stdcall EndDialog(void *hDlg, int nResult);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall MapWindowPoints(void *hWndFrom, void *hWndTo, RECT *lpPoints,
                                                    unsigned int cPoints);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) unsigned long __stdcall GetSysColor(int nIndex);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);

#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WM_INITDIALOG 0x0110U
#define WM_TIMER 0x0113U
#define COLOR_3DFACE 15
#define RED 0x000000FFUL

#define ID_LOOK 1091
#define ID_TOOLBAR_PLACE 1088
#define ID_LIST 1120
#define ID_NAME 1152
#define IDOK 1
#define IDCANCEL 2

/*
 * The items as COMDLG32 lays its box out, in MS Sans Serif 8: "Look in:" and
 * its combo box, the toolbar's place (hidden), the hidden list, a list box
 * where the view is, the file name and type rows, the read-only box hidden as
 * Save As hides it, Open, Cancel and a hidden Help. Every item starts on a
 * DWORD.
 */
/* clang-format off: one line for the header, one or two for each item. */
__attribute__((aligned(4))) static const unsigned short box_template[] = {
    0x20C4, 0x92C8, 0x0000, 0x0000, 13, 0, 0, 280, 164, 0, 0, 'S', 'a', 'v', 'e', 0,
    8, 'M', 'S', ' ', 'S', 'a', 'n', 's', ' ', 'S', 'e', 'r', 'i', 'f', 0, 0,
    0x0100, 0x5002, 0x0000, 0x0000, 7, 6, 41, 8, ID_LOOK, 0xFFFF, 0x0082,
    'S', 'a', 'v', 'e', ' ', '&', 'i', 'n', ':', 0, 0,
    0x0203, 0x5021, 0x0000, 0x0000, 50, 3, 138, 100, 1137, 0xFFFF, 0x0085, 0, 0, 0,
    0x0000, 0x4000, 0x0000, 0x0000, 188, 2, 82, 17, ID_TOOLBAR_PLACE, 0xFFFF, 0x0082, 0, 0, 0,
    0x0303, 0x4090, 0x0000, 0x0000, 4, 20, 272, 85, 1120, 0xFFFF, 0x0083, 0, 0, 0,
    0x0001, 0x5081, 0x0000, 0x0000, 4, 20, 272, 85, ID_LIST + 1, 0xFFFF, 0x0083, 0, 0, 0,
    0x0100, 0x5002, 0x0000, 0x0000, 5, 112, 36, 8, 1090, 0xFFFF, 0x0082,
    'F', 'i', 'l', 'e', ' ', '&', 'n', 'a', 'm', 'e', ':', 0, 0,
    0x0080, 0x5081, 0x0000, 0x0000, 54, 110, 155, 12, ID_NAME, 0xFFFF, 0x0081, 0, 0, 0,
    0x0100, 0x5002, 0x0000, 0x0000, 5, 128, 46, 8, 1089, 0xFFFF, 0x0082,
    'S', 'a', 'v', 'e', ' ', 'a', 's', ' ', '&', 't', 'y', 'p', 'e', ':', 0, 0, 0,
    0x0003, 0x5021, 0x0000, 0x0000, 54, 126, 155, 100, 1136, 0xFFFF, 0x0085, 0, 0, 0,
    0x0003, 0x4001, 0x0000, 0x0000, 54, 145, 74, 10, 1040, 0xFFFF, 0x0080, 'R', 0, 0,
    0x0001, 0x5001, 0x0000, 0x0000, 222, 110, 50, 14, IDOK, 0xFFFF, 0x0080,
    '&', 'S', 'a', 'v', 'e', 0, 0,
    0x0000, 0x5001, 0x0000, 0x0000, 222, 128, 50, 14, IDCANCEL, 0xFFFF, 0x0080,
    'C', 'a', 'n', 'c', 'e', 'l', 0, 0, 0,
    0x0000, 0x4001, 0x0000, 0x0000, 222, 145, 50, 14, 1038, 0xFFFF, 0x0080,
    '&', 'H', 'e', 'l', 'p', 0, 0,
};
/* clang-format on */

static unsigned long checks;

static long __stdcall under_proc(void *window, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

/* Whether every pixel of @p area on the screen is the box's face. */
static int face(void *screen, long left, long top, long right, long bottom)
{
    unsigned long colour = GetSysColor(COLOR_3DFACE);

    for (long y = top; y < bottom; y++) {
        for (long x = left; x < right; x++) {
            if (GetPixel(screen, x, y) != colour) {
                return 0;
            }
        }
    }

    return 1;
}

/* A window in the toolbar's place, made after the template's items as COMDLG32 makes its own. */
static void make_toolbar(void *box)
{
    RECT place;

    GetWindowRect(GetDlgItem(box, ID_TOOLBAR_PLACE), &place);
    MapWindowPoints(0, box, &place, 2);
    CreateWindowExA(0, "Static", "", WS_CHILD | WS_VISIBLE, (int) place.left, (int) place.top,
                    (int) (place.right - place.left), (int) (place.bottom - place.top), box, 0,
                    GetModuleHandleA(0), 0);
}

/* The gaps of the file name row, and the margins right of the list and of Save, once painted. */
static void read_box(void *box)
{
    void *screen = GetDC(0);
    RECT name;
    RECT save;
    RECT list;
    RECT client;

    GetWindowRect(GetDlgItem(box, ID_NAME), &name);
    GetWindowRect(GetDlgItem(box, IDOK), &save);
    GetWindowRect(GetDlgItem(box, ID_LIST + 1), &list);
    GetClientRect(box, &client);
    MapWindowPoints(box, 0, &client, 2);
    if (face(screen, name.right, name.top, save.left, name.bottom)) {
        checks |= APP_GUI_BOX_FACE_GAP;
    }
    if (face(screen, list.right, list.top, client.right, list.bottom) &&
        face(screen, save.right, save.top, client.right, save.bottom)) {
        checks |= APP_GUI_BOX_FACE_RIGHT;
    }
    if (face(screen, client.left, list.top, list.left, list.bottom)) {
        checks |= APP_GUI_BOX_FACE_LEFT;
    }
    ReleaseDC(0, screen);
}

static int __stdcall box_proc(void *box, unsigned int message, unsigned int wparam, long lparam)
{
    (void) wparam;
    (void) lparam;
    if (message == WM_INITDIALOG) {
        make_toolbar(box);
        SetTimer(box, 1, 500, 0);
        return 1;
    }
    if (message == WM_TIMER) {
        KillTimer(box, 1);
        read_box(box);
        EndDialog(box, IDOK);
        return 1;
    }

    return 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class = {0, (void *) under_proc, 0, 0, 0, 0, 0, 0, 0, "F95_UNDER"};
    void *under;

    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = CreateSolidBrush(RED);
    RegisterClassA(&window_class);
    under = CreateWindowExA(0, "F95_UNDER", "", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, 0, 0,
                            window_class.hInstance, 0);
    if (under == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    UpdateWindow(under);
    if (DialogBoxIndirectParamA(window_class.hInstance, box_template, under, (void *) box_proc,
                                0) == IDOK) {
        checks |= APP_GUI_BOX_FACE_ENDED;
    }

    DestroyWindow(under);
    DeleteObject(window_class.hbrBackground);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
