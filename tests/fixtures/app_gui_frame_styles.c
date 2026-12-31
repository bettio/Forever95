/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What each pair of styles gives a window for a frame, as Windows 95 adds it
 * up: every border style with every edge of the extended style. For each pair,
 * whether WS_EX_WINDOWEDGE is there, where the client begins and ends, what
 * AdjustWindowRectEx adds, and the colours of the first pixels from the left
 * and from the bottom, on pop-ups, on children, and on windows that are given
 * their styles with SetWindowLongA as they are made, as Visual Basic's forms
 * are. A window that is neither pop-up nor child has the raised edge whatever
 * it asks for. It reports through its exit status (ADR-029).
 */

#include "app_checks.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    long x;
    long y;
} POINT;

typedef long(__stdcall *WNDPROC)(void *hWnd, unsigned int uMsg, unsigned int wParam, long lParam);

typedef struct
{
    unsigned int style;
    WNDPROC lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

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
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);
__declspec(dllimport) int __stdcall AdjustWindowRectEx(RECT *lpRect, unsigned long dwStyle,
                                                       int bMenu, unsigned long dwExStyle);
__declspec(dllimport) unsigned long __stdcall GetSysColor(int nIndex);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);

#define WM_NCCREATE 0x0081
#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_CLIPSIBLINGS 0x04000000UL
#define WS_BORDER 0x00800000UL
#define WS_DLGFRAME 0x00400000UL
#define WS_CAPTION 0x00C00000UL
#define WS_THICKFRAME 0x00040000UL
#define WS_EX_DLGMODALFRAME 0x00000001UL
#define WS_EX_TOOLWINDOW 0x00000080UL
#define WS_EX_WINDOWEDGE 0x00000100UL
#define WS_EX_CLIENTEDGE 0x00000200UL
#define WS_EX_STATICEDGE 0x00020000UL
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define SW_SHOWNOACTIVATE 4
#define COLOR_WINDOWFRAME 6
#define COLOR_BTNFACE 15
#define COLOR_BTNSHADOW 16
#define COLOR_BTNHIGHLIGHT 20
#define COLOR_3DDKSHADOW 21
#define COLOR_3DLIGHT 22

#define LEFT 200
#define TOP 100
#define WIDE 120
#define HIGH 90
#define PARENT_LEFT 100
#define PARENT_TOP 50
#define CLIENT_COLOUR 0x000000FFUL
/* As many pixels as the widest frame has with a client edge, and one of the client. */
#define DEEP 7

static const unsigned long styles[] = {0,
                                       WS_BORDER,
                                       WS_DLGFRAME,
                                       WS_CAPTION,
                                       WS_THICKFRAME,
                                       WS_THICKFRAME | WS_BORDER,
                                       WS_THICKFRAME | WS_DLGFRAME,
                                       WS_THICKFRAME | WS_CAPTION};
static const unsigned long edges[] = {0, WS_EX_CLIENTEDGE, WS_EX_STATICEDGE,
                                      WS_EX_STATICEDGE | WS_EX_CLIENTEDGE};
static const unsigned long kinds[] = {0, WS_EX_DLGMODALFRAME, WS_EX_WINDOWEDGE, WS_EX_TOOLWINDOW};

/* What a window is given as it is made, or nothing. */
static unsigned long given_style;
static unsigned long given_ex_style;

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wParam, long lParam)
{
    if (message == WM_NCCREATE && given_style != 0) {
        (void) SetWindowLongA(hwnd, GWL_EXSTYLE, (long) given_ex_style);
        (void) SetWindowLongA(hwnd, GWL_STYLE, (long) given_style);
    }

    return DefWindowProcA(hwnd, message, wParam, lParam);
}

/* A frame as Windows 95 adds it up, its colours going in from the left and from the bottom. */
typedef struct
{
    unsigned long ex_style;
    long width;
    long caption;
    unsigned long left[DEEP];
    unsigned long bottom[DEEP];
} Frame;

static void add(Frame *frame, int left, int bottom)
{
    frame->left[frame->width] = GetSysColor(left);
    frame->bottom[frame->width] = GetSysColor(bottom);
    frame->width++;
}

static void frame_of(Frame *frame, unsigned long style, unsigned long ex_style, int raised)
{
    int plain;
    int at;

    raised = raised || (ex_style & WS_EX_DLGMODALFRAME) != 0 ||
             ((ex_style & WS_EX_STATICEDGE) == 0 && (style & (WS_DLGFRAME | WS_THICKFRAME)) != 0);
    frame->ex_style = raised ? ex_style | WS_EX_WINDOWEDGE : ex_style & ~WS_EX_WINDOWEDGE;
    frame->width = 0;
    frame->caption = (style & WS_CAPTION) != WS_CAPTION         ? 0
                     : (ex_style & WS_EX_TOOLWINDOW) != 0 ? 16
                                                                : 19;
    for (at = 0; at < DEEP; at++) {
        frame->left[at] = CLIENT_COLOUR;
        frame->bottom[at] = CLIENT_COLOUR;
    }

    if (raised) {
        add(frame, COLOR_3DLIGHT, COLOR_3DDKSHADOW);
        add(frame, COLOR_BTNHIGHLIGHT, COLOR_BTNSHADOW);
    } else if ((ex_style & WS_EX_STATICEDGE) != 0) {
        add(frame, COLOR_BTNSHADOW, COLOR_BTNHIGHLIGHT);
    }
    if ((style & WS_THICKFRAME) != 0) {
        add(frame, COLOR_BTNFACE, COLOR_BTNFACE);
    }
    if ((style & (WS_BORDER | WS_DLGFRAME)) != 0 || (ex_style & WS_EX_DLGMODALFRAME) != 0) {
        plain = !raised && (ex_style & WS_EX_CLIENTEDGE) == 0;
        add(frame, plain ? COLOR_WINDOWFRAME : COLOR_BTNFACE,
            plain ? COLOR_WINDOWFRAME : COLOR_BTNFACE);
    }
    if ((ex_style & WS_EX_CLIENTEDGE) != 0) {
        add(frame, COLOR_BTNSHADOW, COLOR_BTNHIGHLIGHT);
        add(frame, COLOR_3DDKSHADOW, COLOR_3DLIGHT);
    }
}

static int looks(const Frame *frame)
{
    void *screen = GetDC(0);
    int same = 1;
    int at;

    for (at = 0; at < DEEP; at++) {
        same = GetPixel(screen, LEFT + at, TOP + HIGH / 2 + 10) == frame->left[at] &&
               GetPixel(screen, LEFT + WIDE / 2, TOP + HIGH - 1 - at) == frame->bottom[at] && same;
    }
    (void) ReleaseDC(0, screen);

    return same;
}

static int is_so(void *window, const Frame *frame)
{
    POINT corner = {0, 0};
    RECT client;
    int right;

    (void) ShowWindow(window, SW_SHOWNOACTIVATE);
    (void) UpdateWindow(window);
    (void) ClientToScreen(window, &corner);
    (void) GetClientRect(window, &client);
    right = (unsigned long) GetWindowLongA(window, GWL_EXSTYLE) == frame->ex_style &&
            corner.x == LEFT + frame->width && corner.y == TOP + frame->width + frame->caption &&
            client.right == WIDE - 2 * frame->width &&
            client.bottom == HIGH - 2 * frame->width - frame->caption && looks(frame);
    (void) DestroyWindow(window);

    return right;
}

static int adjusted(unsigned long style, unsigned long ex_style)
{
    RECT rect = {0, 0, 0, 0};
    Frame frame;

    frame_of(&frame, style, ex_style, 0);
    (void) AdjustWindowRectEx(&rect, style, 0, ex_style);

    return rect.left == -frame.width && rect.top == -frame.width - frame.caption &&
           rect.right == frame.width && rect.bottom == frame.width;
}

/* Each pair on a window of its own: made with it, inside @p parent or not, or @p given it. */
static int all_so(void *parent, int given)
{
    unsigned long base = WS_CLIPSIBLINGS | (parent != 0 ? WS_CHILD : WS_POPUP);
    int x = parent != 0 ? LEFT - PARENT_LEFT : LEFT;
    int y = parent != 0 ? TOP - PARENT_TOP : TOP;
    int right = 1;
    unsigned int at;

    for (at = 0; at < 8 * 4 * 4; at++) {
        unsigned long style = base | styles[at % 8];
        unsigned long ex_style = edges[at / 8 % 4] | kinds[at / 32];
        Frame frame;
        void *window;

        given_style = given ? style : 0;
        given_ex_style = ex_style;
        window = CreateWindowExA(given ? 0 : ex_style, "FrameStyles", "", given ? base : style, x,
                                 y, WIDE, HIGH, parent, 0, GetModuleHandleA(0), 0);
        given_style = 0;
        frame_of(&frame, style, ex_style, 0);
        right = is_so(window, &frame) && adjusted(style, ex_style) && right;
    }

    return right;
}

/* Neither pop-up nor child: a caption and the raised edge, a static edge beside it or not. */
static int overlapped(void)
{
    int right = 1;
    unsigned int at;

    for (at = 0; at < 4 * 4; at++) {
        unsigned long ex_style = edges[at % 4] | kinds[at / 4];
        Frame frame;
        void *window = CreateWindowExA(ex_style, "FrameStyles", "", WS_CLIPSIBLINGS, LEFT, TOP,
                                       WIDE, HIGH, 0, 0, GetModuleHandleA(0), 0);

        frame_of(&frame, WS_CAPTION, ex_style, 1);
        right = is_so(window, &frame) && right;
    }

    return right;
}

void __stdcall mainCRTStartup(void)
{
    WNDCLASSA wc = {0};
    void *parent;
    unsigned int status = 0;

    wc.lpfnWndProc = procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.hbrBackground = CreateSolidBrush(CLIENT_COLOUR);
    wc.lpszClassName = "FrameStyles";
    (void) RegisterClassA(&wc);

    if (all_so(0, 0)) {
        status |= APP_GUI_FRAME_STYLES_POPUP;
    }
    if (all_so(0, 1)) {
        status |= APP_GUI_FRAME_STYLES_GIVEN;
    }
    parent = CreateWindowExA(0, "FrameStyles", "", WS_POPUP, PARENT_LEFT, PARENT_TOP, 400, 300, 0,
                             0, GetModuleHandleA(0), 0);
    (void) ShowWindow(parent, SW_SHOWNOACTIVATE);
    (void) UpdateWindow(parent);
    if (all_so(parent, 0)) {
        status |= APP_GUI_FRAME_STYLES_CHILD;
    }
    (void) DestroyWindow(parent);
    if (overlapped()) {
        status |= APP_GUI_FRAME_STYLES_OVERLAPPED;
    }

    ExitProcess(APP_CHECKS_STATUS(status));
}
