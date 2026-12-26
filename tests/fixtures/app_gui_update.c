/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Update regions as a program sees them, held to what Windows 95 answered
 * in Q36RGN's update phase, in a window of the probe's size: two rectangles
 * invalidated, a band validated through them, an ellipse invalidated, each
 * read back with GetUpdateRgn and GetUpdateRect; the paint that follows,
 * whose DC's clip box is complex and whose drawing and erasing land only on
 * what was owed; RedrawWindow with a region; the region ScrollWindowEx
 * fills; the children ScrollWindow takes along with the whole client; and what
 * a window first shown under another owes, or one that validates itself alone.
 * One bit per rule that held, with the app_checks signature (ADR-029).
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

typedef struct
{
    void *hdc;
    int fErase;
    RECT rcPaint;
    int fRestore;
    int fIncUpdate;
    unsigned char rgbReserved[32];
} PAINTSTRUCT;

typedef struct
{
    unsigned long dwSize;
    unsigned long iType;
    unsigned long nCount;
    unsigned long nRgnSize;
    RECT rcBound;
} RGNDATAHEADER;

#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_POPUP 0x80000000UL
#define WS_EX_TOPMOST 0x00000008UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define CS_SAVEBITS 0x0800U
#define WM_PAINT 0x000FU
#define WM_NCPAINT 0x0085U
#define PM_REMOVE 1U
#define WS_EX_CLIENTEDGE 0x00000200UL
#define NULLREGION 1
#define SIMPLEREGION 2
#define COMPLEXREGION 3
#define BLACK_BRUSH 4
#define RDW_INVALIDATE 0x0001U
#define BLACK 0x00000000UL
#define WHITE 0x00FFFFFFUL
#define GRAY 0x00808080UL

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

__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall ValidateRect(void *hWnd, const RECT *lpRect);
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
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall InvalidateRgn(void *hWnd, void *hRgn, int bErase);
__declspec(dllimport) int __stdcall ValidateRgn(void *hWnd, void *hRgn);
__declspec(dllimport) int __stdcall GetUpdateRgn(void *hWnd, void *hRgn, int bErase);
__declspec(dllimport) int __stdcall GetUpdateRect(void *hWnd, RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall RedrawWindow(void *hWnd, const RECT *lprcUpdate,
                                                 void *hrgnUpdate, unsigned int flags);
__declspec(dllimport) int __stdcall ScrollWindowEx(void *hWnd, int dx, int dy,
                                                   const RECT *prcScroll, const RECT *prcClip,
                                                   void *hrgnUpdate, RECT *prcUpdate,
                                                   unsigned int flags);
__declspec(dllimport) int __stdcall ScrollWindow(void *hWnd, int XAmount, int YAmount,
                                                 const RECT *lpRect, const RECT *lpClipRect);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void *__stdcall CreateRectRgn(int nLeftRect, int nTopRect, int nRightRect,
                                                    int nBottomRect);
__declspec(dllimport) void *__stdcall CreateEllipticRgn(int nLeftRect, int nTopRect,
                                                        int nRightRect, int nBottomRect);
__declspec(dllimport) int __stdcall GetRgnBox(void *hrgn, RECT *lprc);
__declspec(dllimport) unsigned long __stdcall GetRegionData(void *hRgn, unsigned long dwCount,
                                                            void *lpRgnData);
__declspec(dllimport) int __stdcall EqualRgn(void *hSrcRgn1, void *hSrcRgn2);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) int __stdcall GetClipBox(void *hdc, RECT *lprc);
__declspec(dllimport) int __stdcall GetClipRgn(void *hdc, void *hrgn);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *window;
static void *scratch;

static struct
{
    RGNDATAHEADER header;
    RECT rects[64];
} data;

/* What the paint saw, and whether it draws black over the whole client. */
static int paint_black;
static int paint_type;
static RECT paint_box;
static int paint_has_clip;
static RECT paint_rc;

static int same_rect(const RECT *rect, long left, long top, long right, long bottom)
{
    return rect->left == left && rect->top == top && rect->right == right &&
           rect->bottom == bottom;
}

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        void *hdc = BeginPaint(hwnd, &paint);

        paint_type = GetClipBox(hdc, &paint_box);
        paint_has_clip = GetClipRgn(hdc, scratch);
        paint_rc = paint.rcPaint;
        if (paint_black) {
            RECT whole = {0, 0, 292, 173};

            FillRect(hdc, &whole, GetStockObject(BLACK_BRUSH));
        }
        EndPaint(hwnd, &paint);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* GetUpdateRgn's answer and the region's rectangles in `data`; the count, or -1. */
static long update_rects(int *type_out)
{
    unsigned long size;

    CALL(*type_out = GetUpdateRgn(window, scratch, 0));
    CALL(size = GetRegionData(scratch, sizeof(data), &data));

    return size != 0 ? (long) data.header.nCount : -1;
}

/* Q36RGN update two, valid and ellipse, each read with GetUpdateRgn and GetUpdateRect. */
static unsigned long check_regions(void)
{
    RECT first = {10, 10, 40, 40};
    RECT second = {60, 20, 90, 50};
    RECT box;
    unsigned long bits = 0;
    void *band;
    void *ellipse;
    int type;
    int has;
    long count;

    CALL(InvalidateRect(window, &first, 1));
    CALL(InvalidateRect(window, &second, 0));
    count = update_rects(&type);
    CALL(has = GetUpdateRect(window, &box, 0));
    if (type == COMPLEXREGION && count == 4 && same_rect(&data.rects[0], 10, 10, 40, 20) &&
        same_rect(&data.rects[1], 10, 20, 40, 40) && same_rect(&data.rects[2], 60, 20, 90, 40) &&
        same_rect(&data.rects[3], 60, 40, 90, 50) && has != 0 &&
        same_rect(&box, 10, 10, 90, 50)) {
        bits |= APP_GUI_UPDATE_TWO;
    }

    CALL(band = CreateRectRgn(20, 0, 70, 30));
    CALL(ValidateRgn(window, band));
    CALL(DeleteObject(band));
    count = update_rects(&type);
    if (type == COMPLEXREGION && count == 6 && same_rect(&data.rects[0], 10, 10, 20, 20) &&
        same_rect(&data.rects[2], 70, 20, 90, 30) && same_rect(&data.rects[5], 60, 40, 90, 50)) {
        bits |= APP_GUI_UPDATE_VALID;
    }

    CALL(ellipse = CreateEllipticRgn(100, 60, 130, 80));
    CALL(InvalidateRgn(window, ellipse, 1));
    CALL(DeleteObject(ellipse));
    count = update_rects(&type);
    CALL(has = GetUpdateRect(window, &box, 0));
    if (type == COMPLEXREGION && count == 18 && same_rect(&data.rects[6], 110, 60, 119, 61) &&
        same_rect(&data.rects[17], 109, 78, 120, 79) && has != 0 &&
        same_rect(&box, 10, 10, 129, 79)) {
        bits |= APP_GUI_UPDATE_ELLIPSE;
    }

    return bits;
}

/*
 * The paint: its DC's clip box is complex and the box; it has no clip
 * region of its own; its drawing lands only on what was owed, not its box;
 * and nothing is owed after.
 */
static unsigned long check_paint(void)
{
    unsigned long inside;
    unsigned long between;
    void *hdc;
    int type;
    long count;

    paint_black = 1;
    CALL(UpdateWindow(window));
    paint_black = 0;
    CALL(hdc = GetDC(window));
    CALL(inside = GetPixel(hdc, 15, 15));
    CALL(between = GetPixel(hdc, 50, 15));
    CALL(ReleaseDC(window, hdc));
    count = update_rects(&type);

    return paint_type == COMPLEXREGION && same_rect(&paint_box, 10, 10, 129, 79) &&
                   paint_has_clip == 0 && same_rect(&paint_rc, 10, 10, 129, 79) &&
                   inside == BLACK && between != BLACK && type == NULLREGION && count == 0
               ? APP_GUI_UPDATE_PAINT
               : 0;
}

/*
 * The background is erased where the update lies and nowhere else in its
 * box: gray painted over the client stays between two invalidated squares.
 */
static unsigned long check_erase(void)
{
    RECT whole = {0, 0, 292, 173};
    RECT left = {10, 10, 30, 30};
    RECT right = {60, 10, 80, 30};
    void *hdc;
    void *gray;
    unsigned long erased;
    unsigned long kept;

    CALL(hdc = GetDC(window));
    CALL(gray = CreateSolidBrush(GRAY));
    CALL(FillRect(hdc, &whole, gray));
    CALL(InvalidateRect(window, &left, 1));
    CALL(InvalidateRect(window, &right, 1));
    CALL(UpdateWindow(window));
    CALL(erased = GetPixel(hdc, 20, 20));
    CALL(kept = GetPixel(hdc, 45, 20));
    CALL(ReleaseDC(window, hdc));
    CALL(DeleteObject(gray));

    return erased == WHITE && kept == GRAY ? APP_GUI_UPDATE_ERASE : 0;
}

/* RedrawWindow with a region owes exactly that region. */
static unsigned long check_redraw(void)
{
    void *ellipse;
    int type;
    int redrawn;
    int same;

    CALL(ellipse = CreateEllipticRgn(30, 20, 70, 50));
    CALL(redrawn = RedrawWindow(window, 0, ellipse, RDW_INVALIDATE));
    CALL(type = GetUpdateRgn(window, scratch, 0));
    CALL(same = EqualRgn(scratch, ellipse));
    CALL(DeleteObject(ellipse));
    CALL(UpdateWindow(window));

    return redrawn != 0 && type == COMPLEXREGION && same != 0 ? APP_GUI_UPDATE_REDRAW : 0;
}

/* ScrollWindowEx fills its region with what the scroll left to paint. */
static unsigned long check_scroll(void)
{
    RECT box;
    RECT owed;
    void *left;
    int kind;
    int type;

    CALL(left = CreateRectRgn(0, 0, 0, 0));
    CALL(kind = ScrollWindowEx(window, 0, 10, 0, 0, left, &owed, 0));
    CALL(type = GetRgnBox(left, &box));
    CALL(DeleteObject(left));

    return kind == SIMPLEREGION && type == SIMPLEREGION && same_rect(&box, 0, 0, 292, 10) &&
                   same_rect(&owed, 0, 0, 292, 10)
               ? APP_GUI_UPDATE_SCROLL
               : 0;
}

/*
 * ScrollWindow with no rectangle takes every child along, one scrolled out of
 * the window already too: that is how it comes back.
 */
static unsigned long check_children(void)
{
    RECT before;
    RECT after;
    void *child;

    CALL(child = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE, 10, -80, 40, 20, window,
                                 0, GetModuleHandleA(0), 0));
    CALL(GetWindowRect(child, &before));
    CALL(ScrollWindow(window, 0, 90, 0, 0));
    CALL(GetWindowRect(child, &after));
    CALL(DestroyWindow(child));

    return child != 0 && same_rect(&after, before.left, before.top + 90, before.right,
                                   before.bottom + 90)
               ? APP_GUI_UPDATE_CHILDREN
               : 0;
}

/*
 * A window first shown wholly under a topmost one owes no paint, so a program
 * that never paints it can still empty its queue; told to paint there it owes
 * that, and with the other gone it owes what shows (Q123CVR).
 */
static unsigned long check_covered(void)
{
    RECT owed;
    void *over;
    void *under;
    int shown;
    int asked;
    int bare;
    int kept;

    CALL(over = CreateWindowExA(WS_EX_TOPMOST, "F95_UPDATE", "", WS_POPUP | WS_VISIBLE, 350, 260,
                                200, 150, 0, 0, GetModuleHandleA(0), 0));
    CALL(under = CreateWindowExA(0, "F95_UPDATE", "", WS_POPUP, 370, 280, 100, 80, 0, 0,
                                 GetModuleHandleA(0), 0));
    CALL(ShowWindow(under, SW_SHOW));
    CALL(shown = GetUpdateRect(under, &owed, 0));
    CALL(InvalidateRect(under, 0, 1));
    CALL(asked = GetUpdateRect(under, &owed, 0));
    asked = asked && same_rect(&owed, 0, 0, 100, 80);
    CALL(UpdateWindow(under));
    CALL(DestroyWindow(over));
    CALL(bare = GetUpdateRect(under, &owed, 0));
    CALL(DestroyWindow(under));

    /* Under a box that keeps what is under it, too: that is not put back over the window. */
    CALL(over = CreateWindowExA(WS_EX_TOPMOST, "F95_KEEPS", "", WS_POPUP | WS_VISIBLE, 350, 260,
                                200, 150, 0, 0, GetModuleHandleA(0), 0));
    CALL(UpdateWindow(over));
    CALL(under = CreateWindowExA(0, "F95_UPDATE", "", WS_POPUP, 370, 280, 100, 80, 0, 0,
                                 GetModuleHandleA(0), 0));
    CALL(ShowWindow(under, SW_SHOW));
    CALL(DestroyWindow(over));
    CALL(kept = GetUpdateRect(under, &owed, 0));
    kept = kept && same_rect(&owed, 0, 0, 100, 80);
    CALL(DestroyWindow(under));

    return over != 0 && under != 0 && !shown && asked && bare && kept ? APP_GUI_UPDATE_COVERED : 0;
}

static int frames_drawn;
static int paints_asked;

/* It says that it is painted, and never calls BeginPaint. */
static long __stdcall validating_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    if (message == WM_PAINT) {
        paints_asked++;
        ValidateRect(hwnd, 0);
        return 0;
    }
    if (message == WM_NCPAINT) {
        frames_drawn++;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/*
 * A child with a frame that only validates itself: its frame is drawn for it,
 * once, and asks for no paint again, so that the queue comes to its end
 * (Q123FRM, v par).
 */
static unsigned long check_validated(void)
{
    MSG message;
    void *child;
    int taken = 0;

    CALL(child = CreateWindowExA(WS_EX_CLIENTEDGE, "F95_VALIDATE", "", WS_CHILD | WS_VISIBLE, 20,
                                 20, 80, 60, window, 0, GetModuleHandleA(0), 0));
    while (taken++ < 40 && PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
    frames_drawn = 0;
    paints_asked = 0;
    taken = 0;
    CALL(InvalidateRect(window, 0, 1));
    while (taken < 40 && PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        taken++;
        DispatchMessageA(&message);
    }
    CALL(DestroyWindow(child));

    return child != 0 && taken < 40 && paints_asked == 1 && frames_drawn == 1
               ? APP_GUI_UPDATE_VALIDATED
               : 0;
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
    window_class.lpszClassName = "F95_UPDATE";

    CALL(RegisterClassA(&window_class));
    window_class.style = CS_SAVEBITS;
    window_class.lpszClassName = "F95_KEEPS";
    CALL(RegisterClassA(&window_class));
    window_class.style = 0;
    window_class.lpfnWndProc = (void *) validating_proc;
    window_class.lpszClassName = "F95_VALIDATE";
    CALL(RegisterClassA(&window_class));
    CALL(window = CreateWindowExA(0, "F95_UPDATE", "update", WS_OVERLAPPEDWINDOW, 40, 40, 300,
                                  200, 0, 0, GetModuleHandleA(0), 0));
    CALL(scratch = CreateRectRgn(0, 0, 0, 0));
    if (window != 0 && scratch != 0) {
        CALL(ShowWindow(window, SW_SHOW));
        CALL(UpdateWindow(window));
        bits |= check_regions();
        bits |= check_paint();
        bits |= check_erase();
        bits |= check_redraw();
        bits |= check_scroll();
        bits |= check_children();
        bits |= check_covered();
        bits |= check_validated();
        CALL(DestroyWindow(window));
        CALL(DeleteObject(scratch));
    }
    if (stack_balanced) {
        bits |= APP_GUI_UPDATE_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
