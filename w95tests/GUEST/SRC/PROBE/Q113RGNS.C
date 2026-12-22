/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * Windows with a shape of their own, as a player's skins ask for them. Q36RGN
 * saw one ellipse and one hit; here is the rest:
 *
 *   - Q113RGNA (/api): SetWindowRgn's and GetWindowRgn's answers, whose the
 *     region is afterwards, and what the window's rectangles say.
 *   - Q113RGNM (/msg): the messages each call brings to the window and to the
 *     one below it, shown and hidden, redrawn or not.
 *   - Q113RGNP (/pix): what the screen shows, and what each kind of DC may
 *     draw on, for an ellipse, a hole, two pieces and a shaped child.
 *   - Q113RGNH (/hit): which window a point, a click and a move belong to.
 *   - Q113RGNO (/own): the region changed and deleted by the program after the
 *     window took it.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"

#define Q113_MARK 0x5A5A5A5AUL
#define Q113_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))
#define Q113_CLASS "W95T_Q113S"
#define Q113_BACK RGB(0, 0, 255)
#define Q113_FACE RGB(0, 255, 0)
#define Q113_PEN RGB(255, 0, 0)
#define Q113_LEFT 100
#define Q113_TOP 100

typedef int(WINAPI *Q113SetRegion)(HWND, HRGN, BOOL);
typedef int(WINAPI *Q113GetRegion)(HWND, HRGN);

static HINSTANCE q113_instance;
static Q113SetRegion q113_set;
static Q113GetRegion q113_get;
static HWND q113_below;
static HWND q113_shaped;
static HBRUSH q113_back_brush;
static HBRUSH q113_face_brush;
static int q113_tracing;
static BYTE q113_data[4096];

static void q113_arm(void)
{
    SetLastError(Q113_MARK);
}

static void q113_line(const char *tag, const char *name, DWORD answer)
{
    DWORD error = GetLastError();

    probe_start(tag);
    probe_str("f", name);
    probe_hex("r", answer);
    if (error == Q113_MARK) {
        probe_str("err", "keep");
    } else {
        probe_u32("err", error);
    }
}

static void q113_answer(const char *tag, const char *name, DWORD answer)
{
    q113_line(tag, name, answer);
    probe_end();
}

/* A region as its box, its count of rectangles and a CRC of them. */
static void q113_region_fields(HRGN region)
{
    RGNDATA *data = (RGNDATA *) q113_data;
    RECT box;
    DWORD size;
    int kind;

    SetRectEmpty(&box);
    kind = GetRgnBox(region, &box);
    probe_s32("k", kind);
    probe_rect("box", &box);
    size = GetRegionData(region, 0, NULL);
    if (size != 0 && size <= sizeof(q113_data) &&
        GetRegionData(region, sizeof(q113_data), data) != 0) {
        probe_u32("n", data->rdh.nCount);
        probe_hex("crc", probe_crc32(0, data->Buffer, data->rdh.nCount * sizeof(RECT)));
    }
}

static LRESULT CALLBACK q113_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    PAINTSTRUCT paint;
    LRESULT result;
    int traced = q113_tracing && probe_quiet == 0 && message != WM_GETTEXT &&
                 message != WM_NCHITTEST && message != WM_SETCURSOR;

    if (traced) {
        if (message == WM_WINDOWPOSCHANGING || message == WM_WINDOWPOSCHANGED) {
            const WINDOWPOS *place = (const WINDOWPOS *) lparam;

            probe_trace(kind, window, message, 0, 0);
            probe_start("pos");
            probe_hex("flags", place->flags);
            probe_rect("at", (const RECT *) &place->x);
            probe_window("after", place->hwndInsertAfter);
            probe_end();
        } else if (message == WM_NCPAINT) {
            probe_trace(kind, window, message, 0, 0);
            probe_start("ncp");
            if (wparam > 1) {
                q113_region_fields((HRGN) wparam);
            } else {
                probe_hex("w", wparam);
            }
            probe_end();
        } else if (message == WM_ERASEBKGND) {
            RECT clip;

            probe_trace(kind, window, message, 0, 0);
            probe_start("erase");
            probe_s32("k", GetClipBox((HDC) wparam, &clip));
            probe_rect("box", &clip);
            probe_end();
        } else {
            probe_trace_ptr(kind, window, message, wparam, lparam);
        }
    }
    if (message == WM_PAINT) {
        BeginPaint(window, &paint);
        if (traced) {
            RECT clip;

            probe_start("paint");
            probe_u32("erase", paint.fErase != 0);
            probe_rect("rc", &paint.rcPaint);
            probe_s32("k", GetClipBox(paint.hdc, &clip));
            probe_end();
        }
        EndPaint(window, &paint);
        result = 0;
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_ms_leave();

    return result;
}

static void q113_pump(void)
{
    DWORD start = GetTickCount();
    MSG message;

    do {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            probe_ms_dispatch(&message);
        }
        Sleep(10);
    } while (GetTickCount() - start < 150);
}

static HWND q113_window(const char *name, DWORD style, HWND parent, HBRUSH brush, int left, int top,
                        int width, int height)
{
    static int made;
    WNDCLASSA wc;
    char class_name[24];
    HWND window;

    wsprintfA(class_name, "%s%d", Q113_CLASS, made++);
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q113_proc;
    wc.hInstance = q113_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = brush;
    wc.lpszClassName = class_name;
    RegisterClassA(&wc);
    window = CreateWindowExA(0, class_name, name, style, left, top, width, height, parent, NULL,
                             q113_instance, NULL);
    probe_name_window(window, name);

    return window;
}

/* The window below, 200x160, and the one that takes a shape, 60x40 in its middle. */
static int q113_open(DWORD style)
{
    HMODULE user = GetModuleHandleA("USER32");

    q113_set = (Q113SetRegion) GetProcAddress(user, "SetWindowRgn");
    q113_get = (Q113GetRegion) GetProcAddress(user, "GetWindowRgn");
    if (q113_set == NULL || q113_get == NULL) {
        return 0;
    }
    q113_back_brush = CreateSolidBrush(Q113_BACK);
    q113_face_brush = CreateSolidBrush(Q113_FACE);
    q113_below = q113_window("below", WS_POPUP | WS_VISIBLE, NULL, q113_back_brush, Q113_LEFT - 70,
                             Q113_TOP - 60, 200, 160);
    q113_shaped = q113_window("shaped", style, q113_below, q113_face_brush, Q113_LEFT, Q113_TOP,
                              60, 40);
    q113_pump();

    return 1;
}

static void q113_close(void)
{
    q113_tracing = 0;
    DestroyWindow(q113_shaped);
    DestroyWindow(q113_below);
    q113_pump();
    DeleteObject(q113_back_brush);
    DeleteObject(q113_face_brush);
}

static void q113_shape(const char *name, HWND window, HRGN region, BOOL redraw)
{
    q113_arm();
    q113_answer("set", name, (DWORD) q113_set(window, region, redraw));
}

/* What GetWindowRgn copies into a region that held 1,2,3,4. */
static void q113_read(const char *name, HWND window)
{
    HRGN into = CreateRectRgn(1, 2, 3, 4);

    q113_arm();
    q113_line("get", name, (DWORD) q113_get(window, into));
    q113_region_fields(into);
    probe_end();
    DeleteObject(into);
}

/* ---- /api ------------------------------------------------------------- */

static void q113_api_entry(void)
{
    HRGN region;
    HRGN other;
    RECT rect;

    if (!q113_open(WS_POPUP | WS_VISIBLE)) {
        return;
    }
    probe_phase("get");
    q113_read("none", q113_shaped);
    q113_arm();
    q113_answer("get", "into_null", (DWORD) q113_get(q113_shaped, NULL));
    q113_read("bad_window", (HWND) 0x1234);
    q113_read("null_window", NULL);
    probe_phase("set");
    region = CreateRectRgn(5, 6, 40, 30);
    q113_shape("rect", q113_shaped, region, TRUE);
    q113_read("rect", q113_shaped);
    q113_arm();
    q113_line("mine", "box", (DWORD) GetRgnBox(region, &rect));
    probe_end();
    other = CreateEllipticRgn(0, 0, 60, 40);
    q113_shape("ellipse", q113_shaped, other, TRUE);
    q113_read("ellipse", q113_shaped);
    q113_arm();
    q113_line("mine", "old_box", (DWORD) GetRgnBox(region, &rect));
    probe_end();
    q113_shape("empty", q113_shaped, CreateRectRgn(0, 0, 0, 0), TRUE);
    q113_read("empty", q113_shaped);
    q113_shape("outside", q113_shaped, CreateRectRgn(-10, -10, 100, 20), TRUE);
    q113_read("outside", q113_shaped);
    q113_shape("null", q113_shaped, NULL, TRUE);
    q113_read("null", q113_shaped);
    q113_shape("null_again", q113_shaped, NULL, TRUE);
    probe_phase("window");
    q113_shape("bad_window", (HWND) 0x1234, CreateRectRgn(0, 0, 9, 9), TRUE);
    q113_shape("null_window", NULL, CreateRectRgn(0, 0, 9, 9), TRUE);
    probe_phase("size");
    q113_shape("rect", q113_shaped, CreateRectRgn(5, 6, 40, 30), TRUE);
    GetWindowRect(q113_shaped, &rect);
    probe_start("rects");
    probe_rect("win", &rect);
    GetClientRect(q113_shaped, &rect);
    probe_rect("client", &rect);
    probe_end();
    SetWindowPos(q113_shaped, NULL, 0, 0, 90, 80, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    q113_read("grown", q113_shaped);
    SetWindowPos(q113_shaped, NULL, 0, 0, 20, 20, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    q113_read("shrunk", q113_shaped);
    SetWindowPos(q113_shaped, NULL, 130, 120, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    q113_read("moved", q113_shaped);
    q113_close();
}

/*
 * The region a window took, still used by the program that made it. Many do;
 * a system may not take it well, so this is the list's last entry.
 */
static void q113_own_entry(void)
{
    HRGN region = CreateRectRgn(5, 6, 40, 30);

    if (!q113_open(WS_POPUP | WS_VISIBLE)) {
        return;
    }
    probe_phase("offset");
    q113_shape("rect", q113_shaped, region, TRUE);
    q113_arm();
    q113_answer("mine", "offset", (DWORD) OffsetRgn(region, 3, 3));
    q113_read("offset", q113_shaped);
    probe_phase("delete");
    q113_arm();
    q113_answer("mine", "delete", (DWORD) DeleteObject(region));
    q113_read("deleted", q113_shaped);
    q113_pump();
    probe_px_screen("deleted", Q113_LEFT, Q113_TOP, 60, 40);
    q113_shape("null", q113_shaped, NULL, TRUE);
    q113_close();
}

/* ---- /msg ------------------------------------------------------------- */

static void q113_step(const char *name, HRGN region, BOOL redraw)
{
    probe_phase(name);
    q113_tracing = 1;
    q113_shape(name, q113_shaped, region, redraw);
    q113_pump();
    q113_tracing = 0;
}

static void q113_messages(const char *style_name, DWORD style)
{
    if (!q113_open(style | WS_VISIBLE)) {
        return;
    }
    probe_start("style");
    probe_str("f", style_name);
    probe_end();
    q113_step("shape", CreateRectRgn(10, 5, 50, 35), TRUE);
    q113_step("wider", CreateRectRgn(5, 5, 55, 35), TRUE);
    q113_step("quiet", CreateRectRgn(20, 10, 40, 30), FALSE);
    q113_step("none", NULL, TRUE);
    q113_step("none_again", NULL, TRUE);
    q113_step("shape_quiet", CreateRectRgn(20, 10, 40, 30), FALSE);
    q113_step("none_quiet", NULL, FALSE);
    ShowWindow(q113_shaped, SW_HIDE);
    q113_pump();
    q113_step("hidden", CreateRectRgn(10, 5, 50, 35), TRUE);
    probe_phase("show");
    q113_tracing = 1;
    ShowWindow(q113_shaped, SW_SHOWNOACTIVATE);
    q113_pump();
    probe_phase("move");
    SetWindowPos(q113_shaped, NULL, Q113_LEFT + 20, Q113_TOP, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    q113_pump();
    probe_phase("hide");
    ShowWindow(q113_shaped, SW_HIDE);
    q113_pump();
    q113_tracing = 0;
    q113_close();
    probe_forget_windows(0);
}

static void q113_msg_entry(void)
{
    q113_messages("popup", WS_POPUP);
}

static void q113_msc_entry(void)
{
    q113_messages("caption", WS_POPUP | WS_CAPTION | WS_SYSMENU);
}

/* ---- /pix ------------------------------------------------------------- */

/* The window's rectangle on the screen, one letter a pixel, and where a DC of each kind draws. */
static void q113_dc_box(const char *name, HDC dc, HWND window)
{
    RECT all;
    RECT clip;
    HBRUSH ink = CreateSolidBrush(Q113_PEN);
    HRGN visible = CreateRectRgn(0, 0, 0, 0);
    int kind = GetClipBox(dc, &clip);

    probe_start("dc");
    probe_str("f", name);
    probe_s32("k", kind);
    probe_rect("box", &clip);
    probe_s32("own", GetClipRgn(dc, visible));
    probe_u32("pt", PtVisible(dc, 0, 0) != 0);
    probe_u32("mid", PtVisible(dc, 30, 20) != 0);
    probe_end();
    SetRect(&all, -10, -10, 200, 200);
    FillRect(dc, &all, ink);
    DeleteObject(ink);
    DeleteObject(visible);
    GdiFlush();
    ReleaseDC(window, dc);
    probe_px_screen(name, Q113_LEFT, Q113_TOP, 60, 40);
}

static void q113_again(void)
{
    RedrawWindow(q113_below, NULL, NULL,
                 RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN | RDW_UPDATENOW);
    RedrawWindow(q113_shaped, NULL, NULL,
                 RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN | RDW_UPDATENOW);
    q113_pump();
}

static HRGN q113_ring(void)
{
    HRGN outer = CreateRectRgn(0, 0, 60, 40);
    HRGN inner = CreateEllipticRgn(15, 10, 45, 30);

    CombineRgn(outer, outer, inner, RGN_DIFF);
    DeleteObject(inner);

    return outer;
}

/* Two pieces apart, the way a skin's file lists them. */
static HRGN q113_pieces(void)
{
    static const POINT points[7] = {{0, 0}, {25, 0}, {25, 40}, {0, 40}, {35, 0}, {60, 20}, {35, 40}};
    static const int counts[2] = {4, 3};
    typedef HRGN(WINAPI * Q113PolyPolygon)(const POINT *, const int *, int, int);
    Q113PolyPolygon make =
        (Q113PolyPolygon) GetProcAddress(GetModuleHandleA("GDI32"), "CreatePolyPolygonRgn");

    return make != NULL ? make(points, counts, 2, WINDING) : NULL;
}

static void q113_pix_entry(void)
{
    HWND child;

    probe_in_init("Q113RGNP");
    probe_in_park();
    if (!q113_open(WS_POPUP | WS_VISIBLE)) {
        return;
    }
    probe_phase("ellipse");
    q113_set(q113_shaped, CreateEllipticRgn(0, 0, 60, 40), TRUE);
    q113_pump();
    probe_px_screen("ellipse", Q113_LEFT, Q113_TOP, 60, 40);
    q113_dc_box("client", GetDC(q113_shaped), q113_shaped);
    q113_again();
    q113_dc_box("whole", GetWindowDC(q113_shaped), q113_shaped);
    q113_again();
    probe_phase("ring");
    q113_set(q113_shaped, q113_ring(), TRUE);
    q113_pump();
    probe_px_screen("ring", Q113_LEFT, Q113_TOP, 60, 40);
    q113_dc_box("below", GetDC(q113_below), q113_below);
    q113_again();
    probe_phase("pieces");
    q113_set(q113_shaped, q113_pieces(), TRUE);
    q113_pump();
    probe_px_screen("pieces", Q113_LEFT, Q113_TOP, 60, 40);
    probe_phase("child");
    q113_set(q113_shaped, NULL, TRUE);
    child = q113_window("child", WS_CHILD | WS_VISIBLE, q113_shaped,
                        (HBRUSH) GetStockObject(WHITE_BRUSH), 10, 8, 36, 24);
    q113_pump();
    q113_arm();
    q113_answer("set", "child", (DWORD) q113_set(child, CreateEllipticRgn(0, 0, 36, 24), TRUE));
    q113_pump();
    probe_px_screen("child", Q113_LEFT, Q113_TOP, 60, 40);
    q113_set(q113_shaped, CreateEllipticRgn(0, 0, 60, 40), TRUE);
    q113_pump();
    probe_px_screen("both", Q113_LEFT, Q113_TOP, 60, 40);
    q113_close();
}

static void q113_frame_entry(void)
{
    probe_in_init("Q113RGNF");
    probe_in_park();
    if (!q113_open(WS_POPUP | WS_VISIBLE | WS_CAPTION | WS_SYSMENU)) {
        return;
    }
    probe_phase("frame");
    q113_set(q113_shaped, CreateEllipticRgn(0, 0, 60, 40), TRUE);
    q113_pump();
    probe_px_screen("ellipse", Q113_LEFT, Q113_TOP, 60, 40);
    probe_phase("moved");
    SetWindowPos(q113_shaped, NULL, Q113_LEFT + 7, Q113_TOP + 5, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    q113_pump();
    probe_px_screen("moved", Q113_LEFT, Q113_TOP, 70, 46);
    probe_phase("away");
    ShowWindow(q113_shaped, SW_HIDE);
    q113_pump();
    probe_px_screen("away", Q113_LEFT, Q113_TOP, 70, 4);
    q113_close();
}

/* ---- /hit ------------------------------------------------------------- */

static HWND q113_hit_last;
static UINT q113_hit_seen;

static LRESULT CALLBACK q113_hit_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (probe_quiet == 0) {
        if (message == WM_LBUTTONDOWN || message == WM_LBUTTONUP || message == WM_NCLBUTTONDOWN) {
            probe_start("click");
            probe_window("h", window);
            probe_hex("m", message);
            probe_point("at", (short) LOWORD(lparam), (short) HIWORD(lparam));
            probe_end();
            return 0;
        }
        if (message == WM_NCHITTEST) {
            q113_hit_last = window;
            q113_hit_seen++;
        }
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static void q113_point(const char *name, int x, int y)
{
    POINT at;
    POINT inside;

    at.x = Q113_LEFT + x;
    at.y = Q113_TOP + y;
    inside.x = 70 + x;
    inside.y = 60 + y;
    probe_quiet++;
    probe_start("point");
    probe_str("f", name);
    probe_window("w", WindowFromPoint(at));
    probe_window("c", ChildWindowFromPoint(q113_below, inside));
    probe_end();
    probe_quiet--;
    q113_hit_seen = 0;
    q113_hit_last = NULL;
    probe_in_move(at.x, at.y);
    q113_pump();
    probe_start("over");
    probe_str("f", name);
    probe_u32("asked", q113_hit_seen != 0);
    probe_window("last", q113_hit_last);
    probe_end();
    probe_in_click(at.x, at.y);
    q113_pump();
}

static void q113_hit_entry(void)
{
    HWND child;

    probe_in_init("Q113RGNH");
    if (!q113_open(WS_POPUP | WS_VISIBLE)) {
        return;
    }
    child = q113_window("child", WS_CHILD | WS_VISIBLE, q113_below,
                        (HBRUSH) GetStockObject(WHITE_BRUSH), 10, 10, 40, 30);
    SetWindowLongA(q113_below, GWL_WNDPROC, (LONG) q113_hit_proc);
    SetWindowLongA(q113_shaped, GWL_WNDPROC, (LONG) q113_hit_proc);
    SetWindowLongA(child, GWL_WNDPROC, (LONG) q113_hit_proc);
    SetForegroundWindow(q113_shaped);
    q113_set(q113_shaped, CreateEllipticRgn(0, 0, 60, 40), TRUE);
    q113_pump();
    probe_phase("ellipse");
    q113_point("corner", 1, 1);
    q113_point("middle", 30, 20);
    probe_phase("ring");
    q113_set(q113_shaped, q113_ring(), TRUE);
    q113_pump();
    q113_point("hole", 30, 20);
    q113_point("ring", 3, 3);
    probe_phase("child");
    q113_set(child, CreateRectRgn(20, 0, 40, 30), TRUE);
    q113_pump();
    q113_point("cut", -55, -45);
    q113_point("left", -35, -45);
    probe_phase("capture");
    SetCapture(q113_shaped);
    q113_point("captured", 30, 20);
    ReleaseCapture();
    probe_in_park();
    q113_close();
}

typedef struct Q113Entry
{
    const char *argument;
    const char *id;
    void (*run)(void);
} Q113Entry;

static const Q113Entry q113_entries[] = {
    {"/api", "Q113RGNA", q113_api_entry},   {"/msgc", "Q113RGNC", q113_msc_entry},
    {"/msg", "Q113RGNM", q113_msg_entry},   {"/pix", "Q113RGNP", q113_pix_entry},
    {"/frame", "Q113RGNF", q113_frame_entry}, {"/hit", "Q113RGNH", q113_hit_entry},
    {"/own", "Q113RGNO", q113_own_entry},
};

void w95t_entry(void)
{
    DWORD index;

    q113_instance = GetModuleHandleA(NULL);
    for (index = 0; index < Q113_COUNT_OF(q113_entries); index++) {
        if (probe_has_argument(q113_entries[index].argument)) {
            break;
        }
    }
    if (index == Q113_COUNT_OF(q113_entries)) {
        index = 0;
    }
    probe_begin(q113_entries[index].id);
    probe_no_fault_box();
    q113_entries[index].run();
    probe_finish();
}
