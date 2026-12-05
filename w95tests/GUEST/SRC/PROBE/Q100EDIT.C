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
 * Three things our edit controls assume and no probe measured:
 *   - an edit whose parent answers WM_CTLCOLOREDIT with the hollow brush
 *     fills nothing, so what lies under it shows (draw.c:44, PROVISIONAL),
 *     as Paint's text tool asks for transparent text;
 *   - WM_PAINT with a DC in its wParam draws the box into that DC from its
 *     origin, its colours asked with that DC, its text in its own face,
 *     nothing validated, no frame and no caret (memo.c:447, PROVISIONAL;
 *     the single-line box does not do it here at all);
 *   - a disabled box asks WM_CTLCOLORSTATIC, as a read-only one does
 *     (edit.c:128, PROVISIONAL: the SDK's account).
 *
 * Window m (a WS_OVERLAPPEDWINDOW at 10,10 520x380) has a teal background
 * and paints a yellow stripe down every fourth column of its client, under
 * its children too (it has no WS_CLIPCHILDREN), so that what shows through
 * a box is told from what the box filled. It holds ten edits with WS_BORDER
 * in DEFAULT_GUI_FONT, single-line on the left and ES_MULTILINE on the
 * right:
 *   s1 m1  m answers WM_CTLCOLOREDIT with HOLLOW_BRUSH, TRANSPARENT and a
 *          maroon text colour;
 *   s2 m2  the hollow brush and maroon, the DC left OPAQUE;
 *   s0 m0  DefWindowProcA's answer, as a yardstick;
 *   s3 m3  WS_DISABLED;  s4 m4  ES_READONLY; both left to DefWindowProcA.
 * Every colour message to m is a "cc" line of its own: which message, for
 * which box, whether its DC is the memory DC handed over (dcm), the brush
 * answered (by name: hollow, sysN for GetSysColorBrush(N), white, ltgray,
 * or other) and its LOGBRUSH colour, and the DC's text and back colours and
 * mode after the answer. A dialog (d, MS Sans Serif 8) holds a disabled
 * single-line box d1, a disabled multi-line one d2 and a read-only one d3;
 * its DLGPROC returns FALSE, and its window procedure is wrapped to see what
 * DefDlgProcA answers.
 *
 * Each box's client is tallied by colour ("pix": te, ye, wh, ma, bk, bt and
 * ot count teal, yellow, white, maroon, black, button face and other
 * pixels; tx is the box round the maroon and black ones), and one row
 * through s1's and s2's text is written as a strip. The steps: shown; s1,
 * m1, s2 and m2 given shorter texts (does the old text stay?); a Z typed at
 * the end of s1 and m1; WM_PAINT sent with a lime memory DC to s0, m0, s1
 * and m1, the box's client first painted magenta on the screen ("mem": the
 * memory DC's colours, where the ink and the text went, whether the box's
 * update was validated, and how much magenta the screen kept); s3 enabled
 * and disabled again; the dialog. About 6 s.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

#define EDT_ID "Q100EDIT"
#define EDT_CLASS "W95T_EDIT"
#define EDT_STEP_MS 250
#define EDT_LATE_MS 30000
#define EDT_BOXES 10
#define EDT_MEM_W 240
#define EDT_MEM_H 60
#define EDT_SYSTIMER 0x0118

#define EDT_TEAL RGB(0, 128, 128)
#define EDT_YELLOW RGB(255, 255, 0)
#define EDT_MAROON RGB(128, 0, 0)
#define EDT_LIME RGB(0, 255, 0)
#define EDT_MAGENTA RGB(255, 0, 255)
#define EDT_WHITE RGB(255, 255, 255)
#define EDT_BLACK RGB(0, 0, 0)

/* Newer than the VC++ 2.0 headers. */
#ifndef DEFAULT_GUI_FONT
#define DEFAULT_GUI_FONT 17
#endif

#define EDT_CLEAR 1
#define EDT_OPAQUE 2
#define EDT_DEFAULT 3

#define EDT_SINGLE "Hollow one"
#define EDT_MULTI "Hollow two\r\nline two"

typedef struct EdtBox
{
    const char *name;
    int id;
    DWORD style;
    int answer;
    int x;
    int y;
    int height;
    HWND window;
} EdtBox;

static EdtBox edt_boxes[EDT_BOXES] = {
    {"s1", 101, ES_AUTOHSCROLL, EDT_CLEAR, 10, 10, 24, NULL},
    {"m1", 102, ES_MULTILINE, EDT_CLEAR, 260, 10, 44, NULL},
    {"s2", 103, ES_AUTOHSCROLL, EDT_OPAQUE, 10, 70, 24, NULL},
    {"m2", 104, ES_MULTILINE, EDT_OPAQUE, 260, 70, 44, NULL},
    {"s0", 105, ES_AUTOHSCROLL, EDT_DEFAULT, 10, 130, 24, NULL},
    {"m0", 106, ES_MULTILINE, EDT_DEFAULT, 260, 130, 44, NULL},
    {"s3", 107, ES_AUTOHSCROLL | WS_DISABLED, EDT_DEFAULT, 10, 190, 24, NULL},
    {"m3", 108, ES_MULTILINE | WS_DISABLED, EDT_DEFAULT, 260, 190, 44, NULL},
    {"s4", 109, ES_AUTOHSCROLL | ES_READONLY, EDT_DEFAULT, 10, 250, 24, NULL},
    {"m4", 110, ES_MULTILINE | ES_READONLY, EDT_DEFAULT, 260, 250, 44, NULL},
};

/* What a rectangle of a DC holds, by colour, and where the ink and the text are. */
typedef struct EdtTally
{
    DWORD teal;
    DWORD yellow;
    DWORD white;
    DWORD maroon;
    DWORD black;
    DWORD face;
    DWORD lime;
    DWORD magenta;
    DWORD other;
    RECT ink;
    RECT text;
} EdtTally;

static HINSTANCE edt_instance;
static DWORD edt_started;
static HWND edt_m;
static HWND edt_d;
static WNDPROC edt_d_original;
static HBRUSH edt_teal;
static HDC edt_memory_dc;
static const char *edt_phase_name = "show";
static DWORD edt_template[96];
static WORD *edt_at;

/* ---- helpers ------------------------------------------------------------------ */

static void edt_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (edt_d != NULL && IsDialogMessageA(edt_d, &message)) {
                continue;
            }
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

/* Nothing new starts past 30 s, so that PROBEIN's 50 s never cuts a case short. */
static int edt_late(const char *what)
{
    if (GetTickCount() - edt_started < EDT_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static void edt_phase(const char *name)
{
    edt_phase_name = name;
    probe_phase(name);
}

static const char *edt_name_of(HWND window)
{
    DWORD index;

    for (index = 0; index < EDT_BOXES; index++) {
        if (edt_boxes[index].window != NULL && edt_boxes[index].window == window) {
            return edt_boxes[index].name;
        }
    }
    if (edt_d != NULL && window != NULL && GetParent(window) == edt_d) {
        switch (GetDlgCtrlID(window)) {
            case 301:
                return "d1";
            case 302:
                return "d2";
            case 303:
                return "d3";
            default:
                return "dk";
        }
    }
    return "other";
}

static const EdtBox *edt_box_of(HWND window)
{
    DWORD index;

    for (index = 0; index < EDT_BOXES; index++) {
        if (edt_boxes[index].window != NULL && edt_boxes[index].window == window) {
            return &edt_boxes[index];
        }
    }
    return NULL;
}

static const char *edt_message_name(UINT message)
{
    switch (message) {
        case WM_CTLCOLOREDIT:
            return "EDIT";
        case WM_CTLCOLORSTATIC:
            return "STATIC";
        case WM_CTLCOLORLISTBOX:
            return "LISTBOX";
        case WM_CTLCOLORBTN:
            return "BTN";
        case WM_CTLCOLORDLG:
            return "DLG";
        case WM_CTLCOLORSCROLLBAR:
            return "SCROLL";
        default:
            return "MSGBOX";
    }
}

/* "RRGGBB", as PROBEPX's legends write a colour. */
static void edt_rgb(const char *key, COLORREF colour)
{
    static const char table[] = "0123456789ABCDEF";
    char text[7];
    DWORD bytes[3];
    DWORD index;

    bytes[0] = colour & 0xFF;
    bytes[1] = (colour >> 8) & 0xFF;
    bytes[2] = (colour >> 16) & 0xFF;
    for (index = 0; index < 3; index++) {
        text[index * 2] = table[bytes[index] >> 4];
        text[index * 2 + 1] = table[bytes[index] & 0xF];
    }
    text[6] = '\0';
    probe_str(key, text);
}

/* A brush by what it is: one of the stock or system brushes, or its own colour. */
static void edt_brush(const char *key, HBRUSH brush)
{
    char name[8];
    int index;

    if (brush == NULL) {
        probe_str(key, "null");
        return;
    }
    if (brush == (HBRUSH) GetStockObject(HOLLOW_BRUSH)) {
        probe_str(key, "hollow");
        return;
    }
    if (brush == (HBRUSH) GetStockObject(WHITE_BRUSH)) {
        probe_str(key, "white");
        return;
    }
    if (brush == (HBRUSH) GetStockObject(LTGRAY_BRUSH)) {
        probe_str(key, "ltgray");
        return;
    }
    for (index = 0; index < 25; index++) {
        if (brush == GetSysColorBrush(index)) {
            name[0] = 's';
            name[1] = 'y';
            name[2] = 's';
            name[3] = (char) ('0' + index / 10);
            name[4] = (char) ('0' + index % 10);
            name[5] = '\0';
            probe_str(key, name);
            return;
        }
    }
    probe_str(key, "other");
}

/* One colour message as m or the dialog saw it, after its answer. */
static void edt_colour_line(const char *who, UINT message, HWND control, HDC dc, LRESULT answer)
{
    LOGBRUSH logical;
    COLORREF text = GetTextColor(dc);
    COLORREF back = GetBkColor(dc);
    int mode = GetBkMode(dc);
    int got;

    probe_zero(&logical, sizeof(logical));
    got = answer != 0 && GetObjectA((HGDIOBJ) answer, sizeof(logical), &logical) != 0;
    probe_start("cc");
    probe_str("at", edt_phase_name);
    probe_str("by", who);
    probe_str("m", edt_message_name(message));
    probe_str("w", edt_name_of(control));
    probe_u32("dcm", (DWORD) (edt_memory_dc != NULL && dc == edt_memory_dc));
    edt_brush("ans", (HBRUSH) answer);
    if (got) {
        probe_u32("bs", logical.lbStyle);
        edt_rgb("bc", logical.lbColor);
    }
    edt_rgb("tc", text);
    edt_rgb("bk", back);
    probe_u32("md", (DWORD) mode);
    probe_end();
}

static int edt_is_colour(UINT message)
{
    return message >= WM_CTLCOLORMSGBOX && message <= WM_CTLCOLORSTATIC;
}

/* A rectangle of a DC copied into a DIB section (rows kept bottom up), then tallied. */
static void edt_tally(HDC source, long left, long top, long width, long height,
                      COLORREF face, EdtTally *tally)
{
    BITMAPINFO info;
    HDC screen = GetDC(NULL);
    HDC memory = CreateCompatibleDC(screen);
    HBITMAP section = NULL;
    HGDIOBJ old = NULL;
    void *bits = NULL;
    DWORD stride = ((DWORD) width * 3 + 3) & ~3UL;
    long x;
    long y;

    probe_zero(tally, sizeof(*tally));
    tally->ink.left = tally->text.left = width;
    tally->ink.top = tally->text.top = height;
    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    info.bmiHeader.biSizeImage = stride * (DWORD) height;
    if (width > 0 && height > 0 && memory != NULL) {
        section = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    }
    if (section != NULL && bits != NULL) {
        old = SelectObject(memory, section);
        BitBlt(memory, 0, 0, (int) width, (int) height, source, (int) left, (int) top, SRCCOPY);
        GdiFlush();
        for (y = 0; y < height; y++) {
            const BYTE *row = (const BYTE *) bits + (DWORD) (height - 1 - y) * stride;

            for (x = 0; x < width; x++) {
                COLORREF colour = RGB(row[x * 3 + 2], row[x * 3 + 1], row[x * 3]);
                int inked = 1;
                int lettered = 0;

                if (colour == EDT_TEAL) {
                    tally->teal++;
                    inked = 0;
                } else if (colour == EDT_YELLOW) {
                    tally->yellow++;
                    inked = 0;
                } else if (colour == EDT_LIME) {
                    tally->lime++;
                    inked = 0;
                } else if (colour == EDT_MAGENTA) {
                    tally->magenta++;
                    inked = 0;
                } else if (colour == EDT_MAROON) {
                    tally->maroon++;
                    lettered = 1;
                } else if (colour == EDT_BLACK) {
                    tally->black++;
                    lettered = 1;
                } else if (colour == EDT_WHITE) {
                    tally->white++;
                } else if (colour == face) {
                    tally->face++;
                } else {
                    tally->other++;
                }
                if (inked) {
                    if (x < tally->ink.left) {
                        tally->ink.left = x;
                    }
                    if (y < tally->ink.top) {
                        tally->ink.top = y;
                    }
                    if (x + 1 > tally->ink.right) {
                        tally->ink.right = x + 1;
                    }
                    if (y + 1 > tally->ink.bottom) {
                        tally->ink.bottom = y + 1;
                    }
                }
                if (lettered) {
                    if (x < tally->text.left) {
                        tally->text.left = x;
                    }
                    if (y < tally->text.top) {
                        tally->text.top = y;
                    }
                    if (x + 1 > tally->text.right) {
                        tally->text.right = x + 1;
                    }
                    if (y + 1 > tally->text.bottom) {
                        tally->text.bottom = y + 1;
                    }
                }
            }
        }
        SelectObject(memory, old);
    }
    if (tally->ink.right == 0) {
        probe_zero(&tally->ink, sizeof(tally->ink));
    }
    if (tally->text.right == 0) {
        probe_zero(&tally->text, sizeof(tally->text));
    }
    if (section != NULL) {
        DeleteObject(section);
    }
    if (memory != NULL) {
        DeleteDC(memory);
    }
    ReleaseDC(NULL, screen);
}

/* A box's client on the screen, tallied. */
static void edt_pix(const EdtBox *box, const char *when)
{
    EdtTally tally;
    RECT client;
    POINT origin;
    HDC screen;

    if (box->window == NULL) {
        return;
    }
    GetClientRect(box->window, &client);
    origin.x = 0;
    origin.y = 0;
    ClientToScreen(box->window, &origin);
    screen = GetDC(NULL);
    edt_tally(screen, origin.x, origin.y, client.right, client.bottom,
              GetSysColor(COLOR_BTNFACE), &tally);
    ReleaseDC(NULL, screen);
    probe_start("pix");
    probe_str("w", box->name);
    probe_str("at", when);
    probe_u32("te", tally.teal);
    probe_u32("ye", tally.yellow);
    probe_u32("wh", tally.white);
    probe_u32("ma", tally.maroon);
    probe_u32("bk", tally.black);
    probe_u32("bt", tally.face);
    probe_u32("ot", tally.other);
    probe_rect("tx", &tally.text);
    probe_end();
}

static void edt_pix_all(const char *when)
{
    DWORD index;

    for (index = 0; index < EDT_BOXES; index++) {
        edt_pix(&edt_boxes[index], when);
    }
}

/* ---- the windows --------------------------------------------------------------------- */

static LRESULT CALLBACK edt_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    probe_ms_enter();
    if (edt_is_colour(message)) {
        const EdtBox *box = edt_box_of((HWND) lparam);
        HDC dc = (HDC) wparam;

        if (box != NULL && box->answer == EDT_CLEAR) {
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, EDT_MAROON);
            result = (LRESULT) GetStockObject(HOLLOW_BRUSH);
        } else if (box != NULL && box->answer == EDT_OPAQUE) {
            SetTextColor(dc, EDT_MAROON);
            result = (LRESULT) GetStockObject(HOLLOW_BRUSH);
        } else {
            result = DefWindowProcA(window, message, wparam, lparam);
        }
        if (probe_quiet == 0) {
            edt_colour_line("m", message, (HWND) lparam, dc, result);
        }
    } else if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        RECT client;
        RECT stripe;
        HBRUSH yellow = CreateSolidBrush(EDT_YELLOW);
        long x;

        BeginPaint(window, &paint);
        GetClientRect(window, &client);
        for (x = 0; x < client.right; x += 4) {
            stripe.left = x;
            stripe.right = x + 1;
            stripe.top = 0;
            stripe.bottom = client.bottom;
            FillRect(paint.hdc, &stripe, yellow);
        }
        DeleteObject(yellow);
        EndPaint(window, &paint);
        result = 0;
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_ms_leave();
    return result;
}

static BOOL CALLBACK edt_dialog_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) dialog;
    (void) wparam;
    (void) lparam;
    return message == WM_INITDIALOG;
}

/* The dialog's own procedure wrapped: what DefDlgProcA answered for each colour message. */
static LRESULT CALLBACK edt_dialog_sub(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT answer =
        CallWindowProcA((FARPROC) edt_d_original, window, message, wparam, lparam);

    if (edt_is_colour(message) && probe_quiet == 0) {
        edt_colour_line("d", message, (HWND) lparam, (HDC) wparam, answer);
    }
    return answer;
}

static void edt_word(WORD value)
{
    *edt_at++ = value;
}

static void edt_dword(DWORD value)
{
    edt_word(LOWORD(value));
    edt_word(HIWORD(value));
}

static void edt_wide(const char *text)
{
    while (*text != '\0') {
        edt_word((WORD) (BYTE) *text);
        text++;
    }
    edt_word(0);
}

static void edt_item(DWORD style, WORD x, WORD y, WORD cx, WORD cy, WORD id, const char *text)
{
    if (((DWORD) edt_at & 2) != 0) {
        edt_word(0);
    }
    edt_dword(WS_CHILD | WS_VISIBLE | WS_BORDER | style);
    edt_dword(0);
    edt_word(x);
    edt_word(y);
    edt_word(cx);
    edt_word(cy);
    edt_word(id);
    edt_word(0xFFFF);
    edt_word(0x0081);
    edt_wide(text);
    edt_word(0);
}

/* A hidden dialog of three edits, shown once its procedure is wrapped. */
static LPCDLGTEMPLATE edt_template_make(void)
{
    probe_zero(edt_template, sizeof(edt_template));
    edt_at = (WORD *) edt_template;
    edt_dword(DS_SETFONT | DS_MODALFRAME | WS_POPUP | WS_CAPTION);
    edt_dword(0);
    edt_word(3);
    edt_word(170);
    edt_word(200);
    edt_word(120);
    edt_word(70);
    edt_word(0);
    edt_word(0);
    edt_wide("Q100 dlg");
    edt_word(8);
    edt_wide("MS Sans Serif");
    edt_item(WS_DISABLED | ES_AUTOHSCROLL, 5, 5, 100, 12, 301, "Off one");
    edt_item(WS_DISABLED | ES_MULTILINE, 5, 20, 100, 24, 302, "Off two");
    edt_item(ES_READONLY | ES_AUTOHSCROLL, 5, 50, 100, 12, 303, "Read only");
    return (LPCDLGTEMPLATE) edt_template;
}

/* ---- the steps ----------------------------------------------------------------- */

static void edt_strip(const char *name, const EdtBox *box)
{
    RECT client;

    if (box->window == NULL) {
        return;
    }
    GetClientRect(box->window, &client);
    probe_px_client(name, box->window, 0, client.bottom / 2, client.right, 1);
}

static void edt_retext(void)
{
    DWORD index;

    edt_phase("retext");
    for (index = 0; index < 4; index++) {
        if (edt_boxes[index].window != NULL) {
            SetWindowTextA(edt_boxes[index].window, "Ho");
        }
    }
    edt_pump(EDT_STEP_MS);
    for (index = 0; index < 4; index++) {
        edt_pix(&edt_boxes[index], "retext");
    }
}

static void edt_type(const EdtBox *box)
{
    if (box->window == NULL || edt_late(box->name)) {
        return;
    }
    SetFocus(box->window);
    SendMessageA(box->window, EM_SETSEL, 0x7FFF, 0x7FFF);
    edt_pump(100);
    probe_start("typed");
    probe_str("w", box->name);
    probe_u32("onbox", (DWORD) (GetFocus() == box->window));
    probe_u32("own", (DWORD) probe_in_front());
    probe_end();
    probe_in_key('Z');
    edt_pump(EDT_STEP_MS);
    HideCaret(box->window);
    edt_pix(box, "typed");
    ShowCaret(box->window);
}

/* The box drawn by WM_PAINT into a lime memory DC, its screen client magenta meanwhile. */
static void edt_memory(const EdtBox *box)
{
    HDC screen;
    HDC window_dc;
    HBITMAP bitmap;
    HGDIOBJ old;
    HBRUSH brush;
    RECT all;
    RECT client;
    RECT update;
    POINT origin;
    EdtTally tally;
    EdtTally shown;
    BOOL owed;

    if (box->window == NULL || edt_late(box->name)) {
        return;
    }
    screen = GetDC(NULL);
    edt_memory_dc = CreateCompatibleDC(screen);
    bitmap = CreateCompatibleBitmap(screen, EDT_MEM_W, EDT_MEM_H);
    ReleaseDC(NULL, screen);
    if (edt_memory_dc == NULL || bitmap == NULL) {
        probe_start("mem");
        probe_str("w", box->name);
        probe_str("made", "null");
        probe_end();
        if (bitmap != NULL) {
            DeleteObject(bitmap);
        }
        if (edt_memory_dc != NULL) {
            DeleteDC(edt_memory_dc);
        }
        edt_memory_dc = NULL;
        return;
    }
    old = SelectObject(edt_memory_dc, bitmap);
    all.left = 0;
    all.top = 0;
    all.right = EDT_MEM_W;
    all.bottom = EDT_MEM_H;
    brush = CreateSolidBrush(EDT_LIME);
    FillRect(edt_memory_dc, &all, brush);
    DeleteObject(brush);
    GetClientRect(box->window, &client);
    window_dc = GetDC(box->window);
    brush = CreateSolidBrush(EDT_MAGENTA);
    FillRect(window_dc, &client, brush);
    DeleteObject(brush);
    ReleaseDC(box->window, window_dc);
    InvalidateRect(box->window, NULL, FALSE);
    SendMessageA(box->window, WM_PAINT, (WPARAM) edt_memory_dc, 0);
    probe_zero(&update, sizeof(update));
    owed = GetUpdateRect(box->window, &update, FALSE);
    edt_tally(edt_memory_dc, 0, 0, EDT_MEM_W, EDT_MEM_H, GetSysColor(COLOR_BTNFACE), &tally);
    origin.x = 0;
    origin.y = 0;
    ClientToScreen(box->window, &origin);
    screen = GetDC(NULL);
    edt_tally(screen, origin.x, origin.y, client.right, client.bottom,
              GetSysColor(COLOR_BTNFACE), &shown);
    ReleaseDC(NULL, screen);
    probe_start("mem");
    probe_str("w", box->name);
    probe_u32("owed", (DWORD) (owed != 0));
    probe_rect("upd", &update);
    probe_u32("lim", tally.lime);
    probe_u32("wht", tally.white);
    probe_u32("mar", tally.maroon);
    probe_u32("blk", tally.black);
    probe_u32("oth", tally.other + tally.face + tally.teal + tally.yellow);
    probe_end();
    probe_start("memb");
    probe_str("w", box->name);
    probe_rect("ink", &tally.ink);
    probe_rect("txt", &tally.text);
    probe_point("cl", client.right, client.bottom);
    probe_u32("scrm", shown.magenta);
    probe_end();
    SelectObject(edt_memory_dc, old);
    DeleteObject(bitmap);
    DeleteDC(edt_memory_dc);
    edt_memory_dc = NULL;
    edt_pump(EDT_STEP_MS);
}

static void edt_enable(void)
{
    HWND box = edt_boxes[6].window;

    if (box == NULL || edt_late("enable")) {
        return;
    }
    edt_phase("enable");
    EnableWindow(box, TRUE);
    edt_pump(EDT_STEP_MS);
    edt_pix(&edt_boxes[6], "enable");
    edt_phase("disable");
    EnableWindow(box, FALSE);
    edt_pump(EDT_STEP_MS);
    edt_pix(&edt_boxes[6], "disable");
}

static void edt_dialog(void)
{
    if (edt_late("dialog")) {
        return;
    }
    edt_phase("dialog");
    edt_d = CreateDialogIndirectParamA(edt_instance, edt_template_make(), edt_m,
                                       (DLGPROC) edt_dialog_proc, 0);
    probe_start("dlg");
    probe_set("made", edt_d);
    probe_end();
    if (edt_d == NULL) {
        return;
    }
    probe_name_window(edt_d, "d");
    edt_d_original = (WNDPROC) SetWindowLongA(edt_d, GWL_WNDPROC, (LONG) edt_dialog_sub);
    ShowWindow(edt_d, SW_SHOW);
    UpdateWindow(edt_d);
    edt_pump(EDT_STEP_MS);
    SetWindowLongA(edt_d, GWL_WNDPROC, (LONG) edt_d_original);
    DestroyWindow(edt_d);
    edt_d = NULL;
    edt_pump(100);
}

void w95t_entry(void)
{
    WNDCLASSA wc;
    HFONT font = (HFONT) GetStockObject(DEFAULT_GUI_FONT);
    DWORD index;

    probe_no_fault_box();
    probe_begin(EDT_ID);
    probe_in_init(EDT_ID);
    edt_instance = GetModuleHandleA(NULL);
    edt_started = GetTickCount();
    probe_env("start");
    probe_in_park();

    edt_teal = CreateSolidBrush(EDT_TEAL);
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = edt_proc;
    wc.hInstance = edt_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = edt_teal;
    wc.lpszClassName = EDT_CLASS;
    probe_check(RegisterClassA(&wc) != 0, "class");

    edt_phase("show");
    edt_m = CreateWindowExA(0, EDT_CLASS, "Q100EDIT", WS_OVERLAPPEDWINDOW, 10, 10, 520, 380, NULL,
                            NULL, edt_instance, NULL);
    probe_check(edt_m != NULL, "window");
    if (edt_m != NULL) {
        probe_name_window(edt_m, "m");
        for (index = 0; index < EDT_BOXES; index++) {
            EdtBox *box = &edt_boxes[index];
            int multi = (box->style & ES_MULTILINE) != 0;

            box->window = CreateWindowExA(0, "EDIT", multi ? EDT_MULTI : EDT_SINGLE,
                                          WS_CHILD | WS_VISIBLE | WS_BORDER | box->style, box->x,
                                          box->y, 230, box->height, edt_m, (HMENU) box->id,
                                          edt_instance, NULL);
            if (box->window != NULL && font != NULL) {
                SendMessageA(box->window, WM_SETFONT, (WPARAM) font, FALSE);
            }
        }
        ShowWindow(edt_m, SW_SHOW);
        SetForegroundWindow(edt_m);
        SetFocus(edt_m);
        edt_pump(400);
        probe_start("made");
        probe_set("font", font);
        probe_window("foc", GetFocus());
        probe_end();
        edt_pix_all("show");
        edt_strip("s1row", &edt_boxes[0]);
        edt_strip("s2row", &edt_boxes[2]);
        edt_retext();
        edt_phase("typed");
        edt_type(&edt_boxes[0]);
        edt_type(&edt_boxes[1]);
        SetFocus(edt_m);
        edt_pump(EDT_STEP_MS);
        edt_phase("memory");
        edt_memory(&edt_boxes[4]);
        edt_memory(&edt_boxes[5]);
        edt_memory(&edt_boxes[0]);
        edt_memory(&edt_boxes[1]);
        edt_enable();
        edt_dialog();
    }
    edt_phase("end_m");
    probe_env("end");
    if (edt_m != NULL) {
        DestroyWindow(edt_m);
    }
    edt_pump(100);
    if (edt_teal != NULL) {
        DeleteObject(edt_teal);
    }
    probe_check(probe_in_fired() == 0 && probe_in_watch_fired() == 0, "input");
    probe_finish();
}
