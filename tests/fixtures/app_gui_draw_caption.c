/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * DrawCaptionTempA, which draws a task's button: the icon in a square at the
 * left and the words past it, in a caption's colours or a button's. Each
 * picture it draws is compared, every pixel, with the one FillRect, DrawIconEx
 * and DrawTextA make at places worked out by hand (run 9's for a button, the
 * others PROVISIONAL). Which icon, which windows have none, whose words, when
 * they are cut and what is left of the DC are told apart. It reports through
 * its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned int style;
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
    long cx;
    long cy;
} SIZE;

/* NONCLIENTMETRICSA, its LOGFONTs as bytes: only the captions' are read. */
typedef struct
{
    unsigned int cbSize;
    int iBorderWidth;
    int iScrollWidth;
    int iScrollHeight;
    int iCaptionWidth;
    int iCaptionHeight;
    unsigned char lfCaptionFont[60];
    int iSmCaptionWidth;
    int iSmCaptionHeight;
    unsigned char lfSmCaptionFont[60];
    int iMenuWidth;
    int iMenuHeight;
    unsigned char lfMenuFont[60];
    unsigned char lfStatusFont[60];
    unsigned char lfMessageFont[60];
} NONCLIENTMETRICSA;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int x, int y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance,
                                                      void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) void *__stdcall CreateIcon(void *hInstance, int nWidth, int nHeight,
                                                 unsigned char cPlanes, unsigned char cBitsPixel,
                                                 const unsigned char *lpbANDbits,
                                                 const unsigned char *lpbXORbits);
__declspec(dllimport) int __stdcall DestroyIcon(void *hIcon);
__declspec(dllimport) int __stdcall DrawIconEx(void *hdc, int xLeft, int yTop, void *hIcon,
                                               int cxWidth, int cyWidth, unsigned int istepIfAniCur,
                                               void *hbrFlickerFreeDraw, unsigned int diFlags);
__declspec(dllimport) int __stdcall DrawTextA(void *hDC, const char *lpString, int nCount,
                                              RECT *lpRect, unsigned int uFormat);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) unsigned long __stdcall GetSysColor(int nIndex);
__declspec(dllimport) void *__stdcall GetSysColorBrush(int nIndex);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                          unsigned int uiParam, void *pvParam,
                                                          unsigned int fWinIni);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall DrawCaptionTempA(void *hwnd, void *hdc, const RECT *lprect,
                                                     void *hfont, void *hicon, const char *lpsz,
                                                     unsigned int fuFlags);

__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) void *__stdcall GetStockObject(int i);
__declspec(dllimport) void *__stdcall CreateFontIndirectA(const void *lplf);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long color);
__declspec(dllimport) long __stdcall GetBitmapBits(void *hbit, long cb, void *lpvBits);
__declspec(dllimport) unsigned long __stdcall SetPixel(void *hdc, int x, int y,
                                                       unsigned long color);
__declspec(dllimport) unsigned long __stdcall SetTextColor(void *hdc, unsigned long color);
__declspec(dllimport) unsigned long __stdcall SetBkColor(void *hdc, unsigned long color);
__declspec(dllimport) int __stdcall SetBkMode(void *hdc, int mode);
__declspec(dllimport) unsigned long __stdcall GetTextColor(void *hdc);
__declspec(dllimport) unsigned long __stdcall GetBkColor(void *hdc);
__declspec(dllimport) int __stdcall GetBkMode(void *hdc);
__declspec(dllimport) int __stdcall GetTextExtentPoint32A(void *hdc, const char *lpString, int c,
                                                          SIZE *psizl);

#define DC_ACTIVE 0x0001U
#define DC_SMALLCAP 0x0002U
#define DC_ICON 0x0004U
#define DC_TEXT 0x0008U
#define DC_INBUTTON 0x0010U
#define DC_KEPT_TITLE 0x2000U
#define DC_CENTERED 0x4000U
#define BUTTON_FACE (DC_ICON | DC_TEXT | DC_INBUTTON)

#define WS_POPUP 0x80000000UL
#define WS_CAPTION 0x00C00000UL
#define WS_SYSMENU 0x00080000UL
#define WS_EX_DLGMODALFRAME 0x00000001UL
#define WS_EX_TOOLWINDOW 0x00000080UL
#define WM_GETTEXT 0x000DU
#define WM_SETICON 0x0080U
#define ICON_SMALL 0U
#define ICON_BIG 1U
#define SPI_GETNONCLIENTMETRICS 0x0029U
#define DI_NORMAL 0x0003U
#define DT_CENTER 0x0001U
#define DT_VCENTER 0x0004U
#define DT_SINGLELINE 0x0020U
#define DT_NOPREFIX 0x0800U
#define DT_END_ELLIPSIS 0x8000U
#define WORDS_FORMAT (DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS)
#define TRANSPARENT 1
#define OPAQUE 2
#define ANSI_VAR_FONT 12
#define COLOR_ACTIVECAPTION 2
#define COLOR_INACTIVECAPTION 3
#define COLOR_CAPTIONTEXT 9
#define COLOR_BTNFACE 15
#define COLOR_BTNTEXT 18
#define COLOR_INACTIVECAPTIONTEXT 19
#define COLOR_BTNHIGHLIGHT 20
/* What neither the call nor the pictures use. */
#define GROUND 0x00FF00FFUL

#define WIDE 120
#define HIGH 32
#define ICON_BYTES 128

static unsigned char opaque[ICON_BYTES];
static unsigned char dark[ICON_BYTES];
static unsigned char light[ICON_BYTES];
static unsigned char drawn_bits[WIDE * HIGH * 4];
static unsigned char wanted_bits[WIDE * HIGH * 4];
static NONCLIENTMETRICSA metrics;

/* The picture the call draws, the one it should, and what clears both. */
static void *drawn;
static void *drawn_bitmap;
static void *wanted;
static void *wanted_bitmap;
static void *ground;
static void *font;
static void *caption_font;
static void *small_font;
static void *black;
static void *white;

static const RECT button = {2, 2, 82, 20};

/* Its title is "Title", as the kernel keeps it; asked for it, it answers "Asked". */
static long __stdcall asked_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    if (message == WM_GETTEXT && wparam > 5) {
        char *text = (char *) lparam;
        const char *asked = "Asked";
        int index;

        for (index = 0; index < 6; index++) {
            text[index] = asked[index];
        }
        return 5;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void clear(void)
{
    RECT whole = {0, 0, WIDE, HIGH};

    FillRect(drawn, &whole, ground);
    FillRect(wanted, &whole, ground);
}

static void want_ground(long left, long top, long right, long bottom, int color)
{
    RECT area = {left, top, right, bottom};

    FillRect(wanted, &area, GetSysColorBrush(color));
}

/* A pushed button's: the face where x + y is even. */
static void want_checks(const RECT *area)
{
    for (int y = area->top; y < area->bottom; y++) {
        for (int x = area->left; x < area->right; x++) {
            SetPixel(wanted, x, y,
                     GetSysColor((x + y) % 2 == 0 ? COLOR_BTNFACE : COLOR_BTNHIGHLIGHT));
        }
    }
}

static void want_icon(int left, int top, void *icon)
{
    DrawIconEx(wanted, left, top, icon, 16, 16, 0, 0, DI_NORMAL);
}

static void want_words(long left, const RECT *area, const char *text, void *face, int color,
                       unsigned int more)
{
    RECT place = {left, area->top, area->right, area->bottom};
    void *old = SelectObject(wanted, face);

    SetBkMode(wanted, TRANSPARENT);
    SetTextColor(wanted, GetSysColor(color));
    DrawTextA(wanted, text, (int) app_strlen(text), &place, WORDS_FORMAT | more);
    SelectObject(wanted, old);
}

static int alike(void)
{
    return GetBitmapBits(drawn_bitmap, sizeof(drawn_bits), drawn_bits) ==
               (long) sizeof(drawn_bits) &&
           GetBitmapBits(wanted_bitmap, sizeof(wanted_bits), wanted_bits) ==
               (long) sizeof(wanted_bits) &&
           app_bytes_equal(drawn_bits, wanted_bits, sizeof(drawn_bits));
}

/* A button's face with an icon and words, as it should be. */
static void want_button(void *icon, const char *text)
{
    want_ground(button.left, button.top, button.right, button.bottom, COLOR_BTNFACE);
    want_icon(4, 3, icon);
    want_words(22, &button, text, font, COLOR_BTNTEXT, 0);
}

static void *window_of(const char *kind, unsigned long ex_style, unsigned long style)
{
    return CreateWindowExA(ex_style, kind, "Title", style, 40, 40, 200, 100, 0, 0,
                           GetModuleHandleA(0), 0);
}

/* One with no icon to show: its words start two pixels in. */
static int bare(void *window, unsigned int more)
{
    int whole;

    clear();
    whole = DrawCaptionTempA(window, drawn, &button, font, 0, 0, BUTTON_FACE | more);
    want_ground(button.left, button.top, button.right, button.bottom, COLOR_BTNFACE);
    want_words(4, &button, "Title", font, COLOR_BTNTEXT, 0);

    return window != 0 && whole && alike();
}

static int buttoned(void *window, void *icon, const char *text)
{
    clear();
    want_button(icon, text);

    return window != 0 && DrawCaptionTempA(window, drawn, &button, font, 0, 0, BUTTON_FACE) &&
           alike();
}

static void prepare(void)
{
    WNDCLASSA kind = {0, DefWindowProcA, 0, 0, GetModuleHandleA(0), 0, 0, 0, 0, "F95_PLAIN"};
    void *screen = GetDC(0);
    int index;

    for (index = 0; index < ICON_BYTES; index++) {
        opaque[index] = 0;
        dark[index] = 0;
        light[index] = 0xFF;
    }
    black = CreateIcon(GetModuleHandleA(0), 32, 32, 1, 1, opaque, dark);
    white = CreateIcon(GetModuleHandleA(0), 32, 32, 1, 1, opaque, light);
    RegisterClassA(&kind);
    kind.hIcon = black;
    kind.lpszClassName = "F95_ICONS";
    RegisterClassA(&kind);
    kind.lpfnWndProc = asked_procedure;
    kind.lpszClassName = "F95_ASKED";
    RegisterClassA(&kind);

    drawn = CreateCompatibleDC(screen);
    drawn_bitmap = CreateCompatibleBitmap(screen, WIDE, HIGH);
    SelectObject(drawn, drawn_bitmap);
    wanted = CreateCompatibleDC(screen);
    wanted_bitmap = CreateCompatibleBitmap(screen, WIDE, HIGH);
    SelectObject(wanted, wanted_bitmap);
    ground = CreateSolidBrush(GROUND);
    font = GetStockObject(ANSI_VAR_FONT);
    metrics.cbSize = sizeof(metrics);
    SystemParametersInfoA(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0);
    caption_font = CreateFontIndirectA(metrics.lfCaptionFont);
    small_font = CreateFontIndirectA(metrics.lfSmCaptionFont);
    ReleaseDC(0, screen);
}

/* A caption's colours, active and not; without DC_ICON the icon's square is left alone. */
static int coloured(void *window, unsigned int flags, int back, int ink)
{
    clear();
    want_ground(20, button.top, button.right, button.bottom, back);
    want_words(22, &button, "Title", font, ink, 0);

    return DrawCaptionTempA(window, drawn, &button, font, 0, 0, DC_TEXT | flags) && alike();
}

/* Words as wide as the room are whole, and a pixel more cuts them. */
static int cut(void *window)
{
    const char *words = "A longer title than fits";
    void *old = SelectObject(drawn, font);
    RECT exact = {2, 2, 0, 20};
    SIZE size;
    int whole;

    GetTextExtentPoint32A(drawn, "Title", 5, &size);
    SelectObject(drawn, old);
    exact.right = 22 + size.cx;
    whole = DrawCaptionTempA(window, drawn, &exact, font, 0, 0, BUTTON_FACE);
    exact.right--;
    whole = whole && !DrawCaptionTempA(window, drawn, &exact, font, 0, 0, BUTTON_FACE);
    clear();
    want_button(black, words);

    return whole && !DrawCaptionTempA(window, drawn, &button, font, 0, words, BUTTON_FACE) &&
           alike();
}

/* What is given goes before the window's own, and with no font it is the captions'. */
static int given(void *window)
{
    int right;

    clear();
    want_button(white, "Given");
    right = DrawCaptionTempA(window, drawn, &button, font, white, "Given", BUTTON_FACE) && alike();
    clear();
    right = right &&
            DrawCaptionTempA(0, drawn, &button, 0, white, "Given", DC_ICON | DC_TEXT | DC_ACTIVE);
    want_ground(button.left, button.top, button.right, button.bottom, COLOR_ACTIVECAPTION);
    want_icon(4, 3, white);
    want_words(22, &button, "Given", caption_font, COLOR_CAPTIONTEXT, 0);
    right = right && alike();
    clear();
    right = right &&
            DrawCaptionTempA(0, drawn, &button, 0, white, "Given", BUTTON_FACE | DC_SMALLCAP);
    want_ground(button.left, button.top, button.right, button.bottom, COLOR_BTNFACE);
    want_words(4, &button, "Given", small_font, COLOR_BTNTEXT, 0);

    return right && alike();
}

/* The DC comes back as it was, and its opaque background shows nowhere. */
static int left_alone(void *window)
{
    int right;

    SetTextColor(drawn, 0x000000FFUL);
    SetBkColor(drawn, 0x0000FF00UL);
    SetBkMode(drawn, OPAQUE);
    right = buttoned(window, black, "Title") && GetTextColor(drawn) == 0x000000FFUL &&
            GetBkColor(drawn) == 0x0000FF00UL && GetBkMode(drawn) == OPAQUE;

    return right;
}

/* A higher rectangle elsewhere: the square is as high, the icon in its middle. */
static int higher(void *window)
{
    RECT place = {7, 3, 110, 27};

    clear();
    want_ground(place.left, place.top, place.right, place.bottom, COLOR_BTNFACE);
    want_icon(7 + 4 + 1, 3 + 4, black);
    want_words(7 + 24 + 2, &place, "Title", font, COLOR_BTNTEXT, 0);

    return DrawCaptionTempA(window, drawn, &place, font, 0, 0, BUTTON_FACE) && alike();
}

/* One narrower than it is high has its icon in the square, as high as it is, and no more. */
static int narrow(void *window)
{
    RECT place = {2, 2, 12, 20};

    clear();
    want_ground(place.left, place.top, 20, place.bottom, COLOR_BTNFACE);
    want_icon(4, 3, black);

    return !DrawCaptionTempA(window, drawn, &place, font, 0, 0, BUTTON_FACE) && alike();
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    RECT cell = {2, 2, 20, 20};
    void *window;
    void *tool;
    void *menuless;
    void *modal;
    void *captionless;
    void *asked;
    int right;

    prepare();
    window = window_of("F95_ICONS", 0, WS_CAPTION | WS_SYSMENU);
    tool = window_of("F95_ICONS", WS_EX_TOOLWINDOW, WS_CAPTION | WS_SYSMENU);
    menuless = window_of("F95_ICONS", 0, WS_CAPTION);
    modal = window_of("F95_PLAIN", WS_EX_DLGMODALFRAME, WS_POPUP | WS_CAPTION | WS_SYSMENU);
    captionless = window_of("F95_ICONS", 0, WS_POPUP | WS_SYSMENU);
    asked = window_of("F95_ASKED", 0, WS_CAPTION | WS_SYSMENU);

    if (buttoned(window, black, "Title") && buttoned(captionless, black, "Title") &&
        higher(window)) {
        checks |= APP_DRAW_CAPTION_BUTTON;
    }

    clear();
    want_checks(&button);
    want_icon(4, 3, black);
    want_words(22, &button, "Title", font, COLOR_BTNTEXT, 0);
    if (DrawCaptionTempA(window, drawn, &button, font, 0, 0, BUTTON_FACE | DC_ACTIVE) && alike()) {
        checks |= APP_DRAW_CAPTION_PUSHED;
    }

    clear();
    want_ground(cell.left, cell.top, cell.right, cell.bottom, COLOR_BTNFACE);
    want_icon(4, 3, black);
    right = DrawCaptionTempA(window, drawn, &button, font, 0, 0, DC_ICON | DC_INBUTTON) && alike();
    if (right && coloured(window, DC_ACTIVE, COLOR_ACTIVECAPTION, COLOR_CAPTIONTEXT) &&
        coloured(window, 0, COLOR_INACTIVECAPTION, COLOR_INACTIVECAPTIONTEXT)) {
        checks |= APP_DRAW_CAPTION_PARTS;
    }

    if (bare(tool, 0) && bare(menuless, 0) && bare(modal, 0) && bare(window, DC_SMALLCAP)) {
        checks |= APP_DRAW_CAPTION_BARE;
    }
    if (cut(window)) {
        checks |= APP_DRAW_CAPTION_CUT;
    }
    if (narrow(window)) {
        checks |= APP_DRAW_CAPTION_NARROW;
    }
    if (given(window)) {
        checks |= APP_DRAW_CAPTION_GIVEN;
    }
    if (left_alone(window)) {
        checks |= APP_DRAW_CAPTION_DC;
    }

    /* The icon its caption shows: a big one's small picture, its own small one, a dialog's. */
    SendMessageA(window, WM_SETICON, ICON_BIG, (long) white);
    SendMessageA(modal, WM_SETICON, ICON_SMALL, (long) black);
    right = buttoned(window, white, "Title") && buttoned(modal, black, "Title");
    SendMessageA(window, WM_SETICON, ICON_SMALL, (long) black);
    if (right && buttoned(window, black, "Title")) {
        checks |= APP_DRAW_CAPTION_OWN;
    }

    clear();
    want_button(black, "Title");
    right = DrawCaptionTempA(asked, drawn, &button, font, 0, 0, BUTTON_FACE | DC_KEPT_TITLE) &&
            alike();
    if (right && buttoned(asked, black, "Asked")) {
        checks |= APP_DRAW_CAPTION_TITLE;
    }

    clear();
    want_ground(button.left, button.top, button.right, button.bottom, COLOR_BTNFACE);
    want_icon(4, 3, black);
    want_words(22, &button, "Title", font, COLOR_BTNTEXT, DT_CENTER);
    if (!DrawCaptionTempA(window, drawn, &button, font, 0, 0, BUTTON_FACE | DC_CENTERED) &&
        alike()) {
        checks |= APP_DRAW_CAPTION_CENTERED;
    }

    /* A window that is gone, no DC and no rectangle: nothing drawn, and FALSE. */
    DestroyWindow(tool);
    clear();
    if (!DrawCaptionTempA(tool, drawn, &button, font, white, "Given", BUTTON_FACE) &&
        !DrawCaptionTempA(window, 0, &button, font, 0, 0, BUTTON_FACE) &&
        !DrawCaptionTempA(window, drawn, 0, font, 0, 0, BUTTON_FACE) && alike()) {
        checks |= APP_DRAW_CAPTION_NOTHING;
    }

    DestroyWindow(window);
    DestroyWindow(menuless);
    DestroyWindow(modal);
    DestroyWindow(captionless);
    DestroyWindow(asked);
    DestroyIcon(black);
    DestroyIcon(white);
    DeleteDC(drawn);
    DeleteDC(wanted);
    DeleteObject(drawn_bitmap);
    DeleteObject(wanted_bitmap);
    DeleteObject(ground);
    DeleteObject(caption_font);
    DeleteObject(small_font);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
