/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * How long the window system takes to draw: fills, copies, a stretch, a
 * picture of a program's own, text, icons, a scroll, a caret typed along,
 * letters typed into a text box, a window moved over others, a menu opened,
 * and the whole screen painted again; and a DIB section shown and drawn into.
 * Each is done a few times and leaves a line,
 *
 *     SPEED:<width>x<height>|<what>|n=<times>|counts=<steps>
 *
 * the steps being QueryPerformanceCounter's. Under QEMU's -icount shift=0 the
 * guest's clock is its instructions, 838 to a step, so the lines are the same
 * on every machine, however busy; elsewhere they are time. With /1024 the
 * same again at 1024 by 768.
 *
 * With /slowly it makes one kind of change now and then instead, for what the
 * kernel counts of the display server's part: c moves the caret, t types a
 * letter, b types one into a small text box, s fills a few pixels, p fills
 * them under the pointer, m moves the pointer, f fills the whole screen, and
 * n changes nothing; /busy N does it beside N threads that never wait. At the
 * end it rests a moment, waiting for a message with no DC out, for what looks
 * at the screen then.
 *
 * With /limits, for a clock that counts instructions, each kind of drawing at
 * 640 by 480 has as many steps as it may take, and the exit status says
 * whether they all kept to them (ADR-029); a line says which did not:
 *
 *     SPEED_OVER:<what>|a time=<steps>|limit=<steps>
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
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

typedef struct
{
    void *hdc;
    int fErase;
    RECT rcPaint;
    int fRestore;
    int fIncUpdate;
    unsigned char rgbReserved[32];
} PAINTSTRUCT;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall QueryPerformanceCounter(unsigned long *lpPerformanceCount);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize, void *lpStartAddress,
                                                   void *lpParameter,
                                                   unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);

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
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall TranslateMessage(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) int __stdcall DrawIcon(void *hDC, int X, int Y, void *hIcon);
__declspec(dllimport) void *__stdcall LoadIconA(void *hInstance, const char *lpIconName);
__declspec(dllimport) int __stdcall ScrollWindowEx(void *hWnd, int dx, int dy, const RECT *prcScroll,
                                                   const RECT *prcClip, void *hrgnUpdate,
                                                   RECT *prcUpdate, unsigned int flags);
__declspec(dllimport) int __stdcall ValidateRect(void *hWnd, const RECT *lpRect);
__declspec(dllimport) int __stdcall CreateCaret(void *hWnd, void *hBitmap, int nWidth, int nHeight);
__declspec(dllimport) int __stdcall SetCaretPos(int X, int Y);
__declspec(dllimport) int __stdcall ShowCaret(void *hWnd);
__declspec(dllimport) int __stdcall HideCaret(void *hWnd);
__declspec(dllimport) int __stdcall DestroyCaret(void);
__declspec(dllimport) int __stdcall SetCursorPos(int X, int Y);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall RedrawWindow(void *hWnd, const RECT *lprcUpdate,
                                                 void *hrgnUpdate, unsigned int flags);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall TrackPopupMenu(void *hMenu, unsigned int uFlags, int x, int y,
                                                   int nReserved, void *hWnd, const RECT *prcRect);
__declspec(dllimport) int __stdcall DestroyMenu(void *hMenu);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) long __stdcall ChangeDisplaySettingsA(void *lpDevMode, unsigned long dwFlags);

__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall CreateDIBSection(void *hdc, const void *pbmi,
                                                       unsigned int iUsage, void **ppvBits,
                                                       void *hSection, unsigned long dwOffset);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) void *__stdcall CreateHatchBrush(int fnStyle, unsigned long clrref);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth,
                                           int nHeight, unsigned long dwRop);
__declspec(dllimport) int __stdcall BitBlt(void *hdcDest, int nXDest, int nYDest, int nWidth,
                                           int nHeight, void *hdcSrc, int nXSrc, int nYSrc,
                                           unsigned long dwRop);
__declspec(dllimport) int __stdcall StretchBlt(void *hdcDest, int nXOriginDest, int nYOriginDest,
                                               int nWidthDest, int nHeightDest, void *hdcSrc,
                                               int nXOriginSrc, int nYOriginSrc, int nWidthSrc,
                                               int nHeightSrc, unsigned long dwRop);
__declspec(dllimport) int __stdcall TextOutA(void *hdc, int nXStart, int nYStart,
                                             const char *lpString, int cchString);
__declspec(dllimport) int __stdcall SetDIBitsToDevice(void *hdc, int XDest, int YDest,
                                                      unsigned long dwWidth,
                                                      unsigned long dwHeight, int XSrc, int YSrc,
                                                      unsigned int uStartScan,
                                                      unsigned int cScanLines, const void *lpvBits,
                                                      const void *lpbmi, unsigned int fuColorUse);

#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define ES_MULTILINE 0x0004UL
#define ES_AUTOVSCROLL 0x0040UL
#define WM_PAINT 0x000FU
#define WM_CHAR 0x0102U
#define EM_SETSEL 0x00B1U
#define WM_TIMER 0x0113U
#define WM_ENTERIDLE 0x0121U
#define PM_REMOVE 1U
#define SWP_NOSIZE 0x0001U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define RDW_INVALIDATE 0x0001U
#define RDW_ERASE 0x0004U
#define RDW_ALLCHILDREN 0x0080U
#define RDW_UPDATENOW 0x0100U
#define RDW_FRAME 0x0400U
#define COLOR_WINDOW 5
#define HS_BDIAGONAL 3
#define IDI_APPLICATION ((const char *) 32512)
#define SRCCOPY 0x00CC0020UL
#define SRCAND 0x008800C6UL
#define SRCPAINT 0x00EE0086UL
#define DSTINVERT 0x00550009UL
#define VK_ESCAPE 0x1B
#define KEYEVENTF_KEYUP 0x0002UL
/* DEVMODEA as Windows 95 lays it out: 148 bytes. */
#define DEVMODE_BYTES 148
#define DM_BITSPERPEL 0x00040000UL
#define DM_PELSWIDTH 0x00080000UL
#define DM_PELSHEIGHT 0x00100000UL
#define CDS_FULLSCREEN 0x00000004UL

/* Until the kernel has measured the timestamp counter's rate (ADR-416), a read costs more. */
#define SETTLE_MS 400UL
#define LINE_HEIGHT 16
#define LINE_LETTERS 80
#define SPRITE 32
#define WINDOWS 3
#define MENU_ITEMS 12
#define PICTURE_WIDTH 320
#define PICTURE_HEIGHT 200
#define BOX_LINES 24
#define SLOW_TIMES 20
#define SLOW_MS 50UL

static const char line_of_text[] =
    "The quick brown fox jumps over the lazy dog, then sleeps for an hour by the fire";

static void *instance;
static void *canvas;
static void *screen_dc;
static void *memory_dc;
static void *solid[2];
static void *hatched;
static void *icon;
static void *menu;
static void *shown[WINDOWS];
static int width;
static int height;
/* A picture as a program keeps one: a header, a colour table and rows of 8 or 24 bits. */
static struct
{
    unsigned long header[10];
    unsigned long table[256];
} picture_info;
static unsigned char picture_bits[PICTURE_WIDTH * PICTURE_HEIGHT * 3];
/* A DIB section of the same size and 8 bits, and the DC it is drawn into through. */
static void *section_dc;
static unsigned long *section_words;
static char box_text[BOX_LINES * (LINE_LETTERS + 2) + 1];
static void *box;
static unsigned long menu_started;
static unsigned long menu_opened;

static unsigned long now(void)
{
    unsigned long count[2];

    QueryPerformanceCounter(count);

    return count[0];
}

static char *add_text(char *at, const char *text)
{
    while (*text != '\0') {
        *at++ = *text++;
    }

    return at;
}

static char *add_dec(char *at, unsigned long value)
{
    char digits[11];

    app_dec(value, digits);

    return add_text(at, digits);
}

/* A letter takes more steps, 36, in Windows 95's own fonts, which a local build may have. */
#ifdef WINDOWS_95_FONTS
#define LETTER_STEPS 72
#else
#define LETTER_STEPS 30
#endif

/*
 * The steps each kind may take a time, twice what it took when the limit was
 * last set: room for what else changes, and none for a drawing gone back to a
 * pixel at a time.
 */
typedef struct
{
    const char *what;
    unsigned long steps;
} Limit;

static const Limit limits[] = {
    {"fill", 1800},
    {"hatch", 13000},
    {"text_page", 8400},
    {"copy_from_screen", 900},
    {"copy_to_screen", 900},
    {"copy_up", 900},
    {"copy_right", 3100},
    {"invert", 10000},
    {"sprite", 120},
    {"stretch", 7000},
    {"picture_8", 1600},
    {"picture_part", 100},
    {"picture_24", 1700},
    {"section_drawn", 25500},
    {"section_filled", 4500},
    {"section_shown", 1800},
    {"letter", LETTER_STEPS},
    {"icon", 100},
    {"scroll_line", 1100},
    {"small", 20},
    {"small_under_pointer", 80},
    {"caret_move", 20},
    {"typed", 70},
    {"box_typed", 9600},
    {"menu_open", 1800},
    {"move", 2200},
    {"repaint", 10500},
};

static int limited;
static int over;

/* A kind of drawing with no limit is over it: a new one gets its own. */
static void hold_to_limit(const char *what, unsigned long steps)
{
    unsigned long length = app_strlen(what);
    unsigned long limit = 0;
    char line[128];
    char *at = add_text(line, "SPEED_OVER:");

    for (unsigned int index = 0; index < sizeof(limits) / sizeof(limits[0]); index++) {
        if (app_strlen(limits[index].what) == length &&
            app_bytes_equal(limits[index].what, what, length)) {
            limit = limits[index].steps;
        }
    }
    if (!limited || steps <= limit) {
        return;
    }

    over = 1;
    at = add_text(at, what);
    at = add_text(at, "|a time=");
    at = add_dec(at, steps);
    at = add_text(at, "|limit=");
    at = add_dec(at, limit);
    *at++ = '\n';
    app_write(GetStdHandle(STD_OUTPUT_HANDLE), line, (unsigned long) (at - line));
}

static void say(const char *what, unsigned long times, unsigned long counts)
{
    char line[128];
    char *at = add_text(line, "SPEED:");

    at = add_dec(at, (unsigned long) width);
    *at++ = 'x';
    at = add_dec(at, (unsigned long) height);
    *at++ = '|';
    at = add_text(at, what);
    at = add_text(at, "|n=");
    at = add_dec(at, times);
    at = add_text(at, "|counts=");
    at = add_dec(at, counts);
    *at++ = '\n';
    app_write(GetStdHandle(STD_OUTPUT_HANDLE), line, (unsigned long) (at - line));
    hold_to_limit(what, counts / times);
}

static void measure(const char *what, int times, void (*draw)(int))
{
    unsigned long started = now();

    for (int index = 0; index < times; index++) {
        draw(index);
    }

    say(what, (unsigned long) times, now() - started);
}

/* Every message there is, paints among them. */
static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}

/* Lines of text over the class's white, as a text window paints. */
static void paint_lines(void *window)
{
    PAINTSTRUCT paint;
    void *dc = BeginPaint(window, &paint);

    for (int line = 0; line < 20; line++) {
        TextOutA(dc, 4, 4 + line * LINE_HEIGHT, line_of_text, LINE_LETTERS);
    }
    EndPaint(window, &paint);
}

static long __stdcall window_procedure(void *window, unsigned int message, unsigned int wparam,
                                       long lparam)
{
    switch (message) {
    case WM_PAINT:
        paint_lines(window);
        return 0;
    case WM_ENTERIDLE:
        /* The menu is drawn and waits: that is what opening it took. */
        if (menu_opened == 0) {
            menu_opened = now();
            keybd_event(VK_ESCAPE, 1, 0, 0);
            keybd_event(VK_ESCAPE, 1, KEYEVENTF_KEYUP, 0);
        }
        return 0;
    default:
        return DefWindowProcA(window, message, wparam, lparam);
    }
}

static void draw_fill(int index)
{
    RECT all = {0, 0, width, height};

    FillRect(screen_dc, &all, solid[index & 1]);
}

static void draw_hatch(int index)
{
    RECT all = {0, 0, width, height};

    (void) index;
    FillRect(screen_dc, &all, hatched);
}

static void draw_invert(int index)
{
    (void) index;
    PatBlt(screen_dc, 0, 0, width, height, DSTINVERT);
}

static void draw_to_screen(int index)
{
    (void) index;
    BitBlt(screen_dc, 0, 0, width, height, memory_dc, 0, 0, SRCCOPY);
}

static void draw_from_screen(int index)
{
    (void) index;
    BitBlt(memory_dc, 0, 0, width, height, screen_dc, 0, 0, SRCCOPY);
}

static void draw_up_the_screen(int index)
{
    (void) index;
    BitBlt(screen_dc, 0, 0, width, height - LINE_HEIGHT, screen_dc, 0, LINE_HEIGHT, SRCCOPY);
}

/* Along the same rows, as a window dragged straight to the right. */
static void draw_to_the_right(int index)
{
    (void) index;
    BitBlt(screen_dc, 8, 0, width - 8, height, screen_dc, 0, 0, SRCCOPY);
}

static void draw_sprite(int index)
{
    int x = (index * 37) % (width - SPRITE);
    int y = (index * 23) % (height - SPRITE);

    BitBlt(screen_dc, x, y, SPRITE, SPRITE, memory_dc, 0, 0, SRCAND);
    BitBlt(screen_dc, x, y, SPRITE, SPRITE, memory_dc, SPRITE, 0, SRCPAINT);
}

static void draw_stretch(int index)
{
    (void) index;
    StretchBlt(screen_dc, 0, 0, width, height, memory_dc, 0, 0, width / 2, height / 2, SRCCOPY);
}

static void draw_text_page(int index)
{
    (void) index;
    for (int line = 0; line < 30; line++) {
        TextOutA(screen_dc, 0, line * LINE_HEIGHT, line_of_text, LINE_LETTERS);
    }
}

static void draw_letter(int index)
{
    TextOutA(screen_dc, (index * 8) % 600, 100, line_of_text + index % LINE_LETTERS, 1);
}

static void draw_icon(int index)
{
    DrawIcon(screen_dc, (index * 37) % (width - SPRITE), (index * 23) % (height - SPRITE), icon);
}

static void draw_scroll(int index)
{
    (void) index;
    ScrollWindowEx(canvas, 0, -LINE_HEIGHT, 0, 0, 0, 0, 0);
    TextOutA(screen_dc, 0, height - LINE_HEIGHT, line_of_text, LINE_LETTERS);
}

static void draw_caret_move(int index)
{
    SetCaretPos((index * 8) % 600, 100);
}

/* A letter typed as a text box draws it: the caret off, the letter, the caret on past it. */
static void draw_typed(int index)
{
    int x = (index * 8) % 600;

    HideCaret(canvas);
    TextOutA(screen_dc, x, 100, line_of_text + index % LINE_LETTERS, 1);
    SetCaretPos(x + 8, 100);
    ShowCaret(canvas);
}

static void draw_picture(int index)
{
    (void) index;
    SetDIBitsToDevice(screen_dc, 0, 0, PICTURE_WIDTH, PICTURE_HEIGHT, 0, 0, 0, PICTURE_HEIGHT,
                      picture_bits, &picture_info, 0);
}

/* A part of it as large as a sprite, as a game shows what has changed. */
static void draw_picture_part(int index)
{
    (void) index;
    SetDIBitsToDevice(screen_dc, 0, 0, SPRITE, SPRITE, 100, 100, 0, PICTURE_HEIGHT, picture_bits,
                      &picture_info, 0);
}

/* GDI's drawing into the section, here a copy of many colours, each looked for in its table. */
static void draw_section_drawn(int index)
{
    (void) index;
    BitBlt(section_dc, 0, 0, PICTURE_WIDTH, PICTURE_HEIGHT, screen_dc, 0, 0, SRCCOPY);
}

static void draw_section_filled(int index)
{
    RECT all = {0, 0, PICTURE_WIDTH, PICTURE_HEIGHT};

    FillRect(section_dc, &all, solid[index & 1]);
}

/* The section shown once the program has written every pixel of it, as a game does each frame. */
static void draw_section_shown(int index)
{
    for (int word = 0; word < PICTURE_WIDTH * PICTURE_HEIGHT / 4; word++) {
        section_words[word] = (unsigned long) (word + index) * 0x01010101UL;
    }
    BitBlt(screen_dc, 0, 0, PICTURE_WIDTH, PICTURE_HEIGHT, section_dc, 0, 0, SRCCOPY);
}

static void draw_box_typed(int index)
{
    SendMessageA(box, WM_CHAR, (unsigned int) ('a' + index % 26), 1);
}

static void draw_small(int index)
{
    RECT small = {200, 200, 208, 208};

    FillRect(screen_dc, &small, solid[index & 1]);
}

static void draw_pointer_move(int index)
{
    SetCursorPos(100 + index * 8, 60 + index * 4);
    pump();
}

static void draw_move(int index)
{
    SetWindowPos(shown[WINDOWS - 1], 0, 100 + index * 8, 60 + index * 4, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    pump();
}

static void draw_everything(int index)
{
    (void) index;
    RedrawWindow(0, 0, 0,
                 RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN | RDW_UPDATENOW);
    pump();
}

/* The time to the menu's first idle; its way out waits for a key, and is not counted. */
static void measure_menu(void)
{
    unsigned long counts = 0;
    int times = 5;

    for (int index = 0; index < times; index++) {
        menu_opened = 0;
        menu_started = now();
        TrackPopupMenu(menu, 0, 200, 100, 0, canvas, 0);
        counts += menu_opened - menu_started;
        pump();
    }

    say("menu_open", (unsigned long) times, counts);
}

static void set_picture(unsigned int bits)
{
    picture_info.header[0] = sizeof(picture_info.header);
    picture_info.header[1] = PICTURE_WIDTH;
    picture_info.header[2] = PICTURE_HEIGHT;
    picture_info.header[3] = 1UL | (unsigned long) bits << 16;
    for (unsigned long index = 0; index < 256; index++) {
        picture_info.table[index] = index * 0x00010203UL;
    }
    for (unsigned long index = 0; index < sizeof(picture_bits); index++) {
        picture_bits[index] = (unsigned char) (index * 7);
    }
}

static void measure_pictures(void)
{
    void *section;

    set_picture(8);
    measure("picture_8", 4, draw_picture);
    measure("picture_part", 20, draw_picture_part);

    section = CreateDIBSection(screen_dc, &picture_info, 0, (void **) &section_words, 0, 0);
    section_dc = CreateCompatibleDC(screen_dc);
    SelectObject(section_dc, section);

    set_picture(24);
    measure("picture_24", 4, draw_picture);
    /* What the screen shows now has 256 colours the section's table has not. */
    measure("section_drawn", 1, draw_section_drawn);
    measure("section_filled", 4, draw_section_filled);
    measure("section_shown", 4, draw_section_shown);
    DeleteDC(section_dc);
    DeleteObject(section);
}

/* Letters typed into the middle of a text box that shows two dozen lines, as Notepad's does. */
static void measure_box(void)
{
    char *at = box_text;

    for (int line = 0; line < BOX_LINES; line++) {
        at = add_text(at, line_of_text);
        *at++ = '\r';
        *at++ = '\n';
    }
    box = CreateWindowExA(0, "EDIT", box_text,
                          WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL, 0, 0, width,
                          height, canvas, 0, instance, 0);
    SetFocus(box);
    SendMessageA(box, EM_SETSEL, 10 * (LINE_LETTERS + 2) + 20, 10 * (LINE_LETTERS + 2) + 20);
    pump();
    measure("box_typed", 20, draw_box_typed);
    DestroyWindow(box);
    pump();
}

/* What the measures draw with, for the screen's size now. */
static void set_stage(int cx, int cy)
{
    void *bitmap;

    width = cx;
    height = cy;
    canvas = CreateWindowExA(0, "SpeedWindow", "", WS_POPUP | WS_VISIBLE, 0, 0, cx, cy, 0, 0,
                             instance, 0);
    pump();
    screen_dc = GetDC(canvas);
    memory_dc = CreateCompatibleDC(screen_dc);
    bitmap = CreateCompatibleBitmap(screen_dc, cx, cy);
    SelectObject(memory_dc, bitmap);
    SetCursorPos(cx - 1, cy - 1);
    pump();
}

static void clear_stage(void)
{
    ReleaseDC(canvas, screen_dc);
    DeleteDC(memory_dc);
    DestroyWindow(canvas);
    pump();
}

static void measure_canvas(void)
{
    measure("fill", 8, draw_fill);
    measure("hatch", 2, draw_hatch);
    measure("text_page", 4, draw_text_page);
    measure("copy_from_screen", 2, draw_from_screen);
    measure("copy_to_screen", 2, draw_to_screen);
    measure("copy_up", 2, draw_up_the_screen);
    measure("copy_right", 2, draw_to_the_right);
    measure("invert", 2, draw_invert);
    measure("sprite", 100, draw_sprite);
    measure("stretch", 1, draw_stretch);
    measure_pictures();
    measure("letter", 200, draw_letter);
    measure("icon", 100, draw_icon);
    measure("scroll_line", 20, draw_scroll);
    measure("small", 100, draw_small);
    /* The same small thing, now under the pointer. */
    SetCursorPos(202, 202);
    pump();
    measure("small_under_pointer", 100, draw_small);
    SetCursorPos(width - 1, height - 1);
    pump();

    CreateCaret(canvas, 0, 2, LINE_HEIGHT);
    ShowCaret(canvas);
    measure("caret_move", 100, draw_caret_move);
    measure("typed", 100, draw_typed);
    DestroyCaret();
    measure_box();
    measure_menu();
}

static void measure_windows(void)
{
    for (int index = 0; index < WINDOWS; index++) {
        shown[index] = CreateWindowExA(0, "SpeedWindow", "Speed", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                       20 + index * 40, 20 + index * 20, 400, 300, 0, 0, instance,
                                       0);
    }
    pump();
    measure("move", 20, draw_move);
    measure("repaint", 3, draw_everything);
    for (int index = 0; index < WINDOWS; index++) {
        DestroyWindow(shown[index]);
    }
    pump();
}

static void measure_size(int cx, int cy)
{
    set_stage(cx, cy);
    measure_canvas();
    clear_stage();
    measure_windows();
}

static int change_size(int cx, int cy)
{
    static unsigned char mode[DEVMODE_BYTES];

    app_fill(mode, 0, DEVMODE_BYTES);
    *(unsigned short *) (mode + 36) = DEVMODE_BYTES;
    *(unsigned long *) (mode + 40) = DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT;
    *(unsigned long *) (mode + 104) = 32;
    *(unsigned long *) (mode + 108) = (unsigned long) cx;
    *(unsigned long *) (mode + 112) = (unsigned long) cy;

    return ChangeDisplaySettingsA(mode, CDS_FULLSCREEN) == 0;
}

static volatile unsigned long spun;

static unsigned long __stdcall spin(void *unused)
{
    (void) unused;
    for (;;) {
        spun++;
    }
}

static void rest(void)
{
    MSG message;

    ReleaseDC(canvas, screen_dc);
    DeleteDC(memory_dc);
    SetTimer(canvas, 1, SLOW_MS, 0);
    do {
        GetMessageA(&message, 0, 0, 0);
        DispatchMessageA(&message);
    } while (message.message != WM_TIMER);
}

static void draw_slowly(char what, int threads)
{
    void (*draw)(int) = what == 'c'   ? draw_caret_move
                        : what == 't' ? draw_typed
                        : what == 'b' ? draw_box_typed
                        : what == 'm' ? draw_pointer_move
                        : what == 'f' ? draw_fill
                                      : draw_small;
    unsigned long id;

    set_stage(640, 480);
    if (what == 'c' || what == 't') {
        CreateCaret(canvas, 0, 2, LINE_HEIGHT);
        ShowCaret(canvas);
    }
    if (what == 'b') {
        box = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL,
                              20, 20, 100, 40, canvas, 0, instance, 0);
        SetFocus(box);
        pump();
    }
    if (what == 'p') {
        SetCursorPos(202, 202);
        pump();
    }
    if (what == 'm') {
        draw_pointer_move(-1);
    }
    for (int index = 0; index < threads; index++) {
        CreateThread(0, 0, (void *) spin, 0, 0, &id);
    }
    for (int index = 0; index < SLOW_TIMES; index++) {
        Sleep(SLOW_MS);
        if (what != 'n') {
            draw(index);
        }
    }
    Sleep(SLOW_MS);
    rest();
}

/* What follows @p word on the command line, or 0 when it is not there. */
static const char *after_word(const char *line, const char *word)
{
    unsigned long length = app_strlen(word);

    for (; *line != '\0'; line++) {
        if (app_strlen(line) >= length && app_bytes_equal(line, word, length)) {
            return line + length;
        }
    }

    return 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA class = {0};
    const char *slowly = after_word(GetCommandLineA(), "/slowly ");
    const char *busy = after_word(GetCommandLineA(), "/busy ");

    instance = GetModuleHandleA(0);
    class.lpfnWndProc = (void *) window_procedure;
    class.hInstance = instance;
    class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    class.lpszClassName = "SpeedWindow";
    RegisterClassA(&class);
    solid[0] = CreateSolidBrush(0x00804020UL);
    solid[1] = CreateSolidBrush(0x002040C0UL);
    hatched = CreateHatchBrush(HS_BDIAGONAL, 0x00000080UL);
    icon = LoadIconA(0, IDI_APPLICATION);
    menu = CreatePopupMenu();
    for (int index = 0; index < MENU_ITEMS; index++) {
        AppendMenuA(menu, 0, (unsigned int) index + 1U, "An item of the menu");
    }
    Sleep(SETTLE_MS);

    if (slowly != 0) {
        draw_slowly(*slowly, busy != 0 ? *busy - '0' : 0);
        ExitProcess(APP_CHECKS_STATUS(APP_DRAW_SPEED_ENDED | APP_DRAW_SPEED_KEPT));
    }

    limited = after_word(GetCommandLineA(), "/limits") != 0;
    measure_size(640, 480);
    if (after_word(GetCommandLineA(), "/1024") != 0 && change_size(1024, 768)) {
        measure_size(1024, 768);
        ChangeDisplaySettingsA(0, 0);
        pump();
    }

    DestroyMenu(menu);
    DeleteObject(solid[0]);
    DeleteObject(solid[1]);
    DeleteObject(hatched);
    ExitProcess(APP_CHECKS_STATUS(APP_DRAW_SPEED_ENDED | (over ? 0U : APP_DRAW_SPEED_KEPT)));
}
