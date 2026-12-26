/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The 256-colour exclusive screen: a window of its own takes the screen through
 * DDRAW.DLL's private calls, sets 640x480 at 8 bits, gives the buffer's bytes
 * their colours and shows a ramp of all 256, the pointer over it, which the
 * suite holds as the screen shows it. With /recolour every colour is changed
 * after that and nothing is drawn or presented: the suite then holds the same
 * bytes in the new colours. With /child it makes a child window over the ramp,
 * which paints itself with GDI, and reads the bytes that gives the buffer; with
 * /own a window it owns takes the child's place. It
 * reports what it found in its exit status (ADR-029).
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
    unsigned long format;
    unsigned long width;
    unsigned long height;
    unsigned long pitch;
    unsigned long count;
    unsigned long buffers[4];
    unsigned long state;
} BUFFERS;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void *__stdcall LoadCursorA(void *hInstance, const char *lpCursorName);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall SetCursor(void *hCursor);
__declspec(dllimport) int __stdcall SetCursorPos(int X, int Y);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetDeviceCaps(void *hdc, int nIndex);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long color);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int x, int y, int w, int h,
                                           unsigned long rop);

#define EXCLUSIVE_CALL 0xF044UL
#define MODE_CALL 0xF045UL
#define BUFFERS_CALL 0xF046UL
#define PRESENT_CALL 0xF047UL
#define COLOURS_CALL 0xF130UL
#define DONE 0UL
#define NOT_LISTED 1UL
#define NOT_OWNER 2UL
#define DDSCL_FULLSCREEN 0x0001UL
#define DDSCL_EXCLUSIVE 0x0010UL
#define FORMAT_INDEX8 4UL
#define BITSPIXEL 12
#define NUMCOLORS 24
#define RASTERCAPS 38
#define SIZEPALETTE 104
#define NUMRESERVED 106
#define COLORRES 108
#define RC_PALETTE 0x0100
#define WM_NCACTIVATE 0x0086U
#define WM_DISPLAYCHANGE 0x007EU
#define WM_QUERYNEWPALETTE 0x030FU
#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define BLACKNESS 0x00000042UL
#define WHITENESS 0x00FF0062UL
#define WM_TIMER 0x0113U
#define CS_SAVEBITS 0x0800U
#define SWP_NOSIZE 0x0001U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define IDC_ARROW ((const char *) 32512)

static unsigned long private_call(unsigned long id, unsigned long ecx, unsigned long edx,
                                  unsigned long ebx)
{
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(ecx), "+d"(edx), "+b"(ebx) : : "memory", "cc");

    return id;
}

static unsigned long colours[256];

/* The mode's two messages in the order they came, a digit each. */
static unsigned long told;

static long __stdcall exclusive_procedure(void *window, unsigned int message, unsigned int wparam,
                                          long lparam)
{
    if (message == WM_DISPLAYCHANGE) {
        told = told * 10UL + 1UL;
    } else if (message == WM_QUERYNEWPALETTE) {
        told = told * 10UL + 2UL;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

/* What Windows 95 answers for a screen of 256 colours (Q122PAL). */
static int palette_caps(void *dc)
{
    return GetDeviceCaps(dc, NUMCOLORS) == 20 && GetDeviceCaps(dc, SIZEPALETTE) == 256 &&
           GetDeviceCaps(dc, NUMRESERVED) == 20 && GetDeviceCaps(dc, COLORRES) == 18 &&
           (GetDeviceCaps(dc, RASTERCAPS) & RC_PALETTE) != 0;
}

/* And for the desktop's own, which has no palette. */
static int no_palette_caps(void *dc)
{
    return GetDeviceCaps(dc, NUMCOLORS) == -1 && GetDeviceCaps(dc, SIZEPALETTE) == 0 &&
           (GetDeviceCaps(dc, RASTERCAPS) & RC_PALETTE) == 0;
}

/* Every index a colour no other has, and no channel alike; the second set is another. */
static void make_colours(int second)
{
    for (unsigned long i = 0; i < 256; i++) {
        colours[i] = second ? (i ^ 0xFFUL) << 16 | (i * 5UL & 0xFFUL) << 8 | i
                            : i << 16 | (255UL - i) << 8 | (i * 3UL & 0xFFUL);
    }
}

/* Whether the word after the command line's / starts with a letter. */
static int asked_for(char letter)
{
    const char *line = GetCommandLineA();

    while (*line != '\0' && *line != '/') {
        line++;
    }

    return *line == '/' && line[1] == letter;
}

#define CHILD_LEFT 100
#define CHILD_TOP 60
#define CHILD_WIDTH 200
#define CHILD_HEIGHT 40
#define CHILD_INDEX 77U

static unsigned char ramp_at(unsigned long x, unsigned long y)
{
    return (unsigned char) (y < 240 ? x * 2 / 5 : 255 - x * 2 / 5);
}

/* The buffer's bytes: one index inside the child, or the ramp there too, and the ramp around it. */
static int child_bytes(const unsigned char *pixels, int shown)
{
    for (unsigned long y = 0; y < 480; y++) {
        for (unsigned long x = 0; x < 640; x++) {
            int inside = x - CHILD_LEFT < CHILD_WIDTH && y - CHILD_TOP < CHILD_HEIGHT;

            if (pixels[y * 640 + x] != (inside && shown ? CHILD_INDEX : ramp_at(x, y))) {
                return 0;
            }
        }
    }

    return 1;
}

/*
 * GDI draws on the screen, and the buffer is the screen: a child's paint is in
 * it, in the index of its colour; the program's bytes take its place until the
 * child draws again; and what the window itself draws is not in it (ADR-850).
 * A window the exclusive one owns, above it, is no different.
 */
static int child_drawn(void *instance, void *window, unsigned char *pixels, unsigned long style)
{
    WNDCLASSA wc = {0};
    void *child;
    void *dc;
    int right;

    wc.lpfnWndProc = (void *) DefWindowProcA;
    wc.hInstance = instance;
    wc.hbrBackground = CreateSolidBrush((colours[CHILD_INDEX] >> 16 & 0xFFUL) |
                                        (colours[CHILD_INDEX] & 0xFF00UL) |
                                        (colours[CHILD_INDEX] & 0xFFUL) << 16);
    wc.lpszClassName = "ExclusiveChild";
    RegisterClassA(&wc);
    child = CreateWindowExA(0, "ExclusiveChild", "", style | WS_VISIBLE, CHILD_LEFT, CHILD_TOP,
                            CHILD_WIDTH, CHILD_HEIGHT, window, 0, instance, 0);
    UpdateWindow(child);
    right = child != 0 && child_bytes(pixels, 1);

    for (unsigned long y = CHILD_TOP; y < CHILD_TOP + CHILD_HEIGHT; y++) {
        for (unsigned long x = CHILD_LEFT; x < CHILD_LEFT + CHILD_WIDTH; x++) {
            pixels[y * 640 + x] = ramp_at(x, y);
        }
    }
    dc = GetDC(window);
    PatBlt(dc, 0, 0, 640, 480, WHITENESS);
    ReleaseDC(window, dc);
    /* Nor does an activation draw on a window without a caption. */
    DefWindowProcA(child, WM_NCACTIVATE, 0, 0);
    DefWindowProcA(child, WM_NCACTIVATE, 1, 0);
    right = right && child_bytes(pixels, 0);

    dc = GetDC(child);
    PatBlt(dc, 0, 0, CHILD_WIDTH, CHILD_HEIGHT, BLACKNESS);
    ReleaseDC(child, dc);

    return right && pixels[CHILD_TOP * 640 + CHILD_LEFT] != ramp_at(CHILD_LEFT, CHILD_TOP);
}

static void draw_ramp(unsigned char *pixels)
{
    for (unsigned long y = 0; y < 480; y++) {
        for (unsigned long x = 0; x < 640; x++) {
            pixels[y * 640 + x] = ramp_at(x, y);
        }
    }
}

static void *own_window(void *instance, void *window, const char *name, int left, int top,
                        int width, int height)
{
    void *own = CreateWindowExA(0, name, "", WS_POPUP | WS_VISIBLE, left, top, width, height,
                                window, 0, instance, 0);

    UpdateWindow(own);

    return own;
}

/*
 * One that keeps what is under it puts the picture's bytes back as it goes,
 * though the exclusive window painted under it meanwhile; one that is moved is
 * in the picture where it is now; and a drawing in one whose corner another
 * covers is there but for that corner (ADR-859).
 */
static int own_windows_right(void *instance, void *window, unsigned char *pixels)
{
    WNDCLASSA wc = {0};
    void *own;
    void *corner;
    void *dc;
    int right;

    wc.lpfnWndProc = (void *) DefWindowProcA;
    wc.hInstance = instance;
    wc.hbrBackground = CreateSolidBrush((colours[CHILD_INDEX] >> 16 & 0xFFUL) |
                                        (colours[CHILD_INDEX] & 0xFF00UL) |
                                        (colours[CHILD_INDEX] & 0xFFUL) << 16);
    wc.lpszClassName = "ExclusiveOwn";
    RegisterClassA(&wc);
    wc.style = CS_SAVEBITS;
    wc.lpszClassName = "ExclusiveKeeps";
    RegisterClassA(&wc);

    own = own_window(instance, window, "ExclusiveKeeps", CHILD_LEFT, CHILD_TOP, CHILD_WIDTH,
                     CHILD_HEIGHT);
    right = own != 0 && child_bytes(pixels, 1);
    DestroyWindow(own);
    right = right && child_bytes(pixels, 0);

    own = own_window(instance, window, "ExclusiveOwn", CHILD_LEFT, CHILD_TOP + 200, CHILD_WIDTH,
                     CHILD_HEIGHT);
    draw_ramp(pixels);
    /* What it shows is carried there, and in no paint of its own. */
    dc = GetDC(own);
    PatBlt(dc, 0, 0, CHILD_WIDTH, CHILD_HEIGHT, BLACKNESS);
    ReleaseDC(own, dc);
    draw_ramp(pixels);
    SetWindowPos(own, 0, CHILD_LEFT, CHILD_TOP, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    right = right && pixels[CHILD_TOP * 640 + CHILD_LEFT] == pixels[(CHILD_TOP + 39) * 640 + 299] &&
            pixels[CHILD_TOP * 640 + CHILD_LEFT] != ramp_at(CHILD_LEFT, CHILD_TOP) &&
            pixels[CHILD_TOP * 640 + 299] != ramp_at(299, CHILD_TOP);

    draw_ramp(pixels);
    corner = own_window(instance, window, "ExclusiveOwn", CHILD_LEFT, CHILD_TOP, 20, 20);
    dc = GetDC(own);
    PatBlt(dc, 0, 0, CHILD_WIDTH, CHILD_HEIGHT, BLACKNESS);
    ReleaseDC(own, dc);
    right = right && corner != 0 && pixels[CHILD_TOP * 640 + CHILD_LEFT] == CHILD_INDEX &&
            pixels[CHILD_TOP * 640 + 299] != ramp_at(299, CHILD_TOP) &&
            pixels[(CHILD_TOP + 39) * 640 + CHILD_LEFT] != ramp_at(CHILD_LEFT, CHILD_TOP + 39);
    DestroyWindow(corner);
    DestroyWindow(own);
    draw_ramp(pixels);

    return right;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    WNDCLASSA wc = {0};
    BUFFERS buffers = {0};
    MSG msg;
    void *window;
    void *dc;

    wc.lpfnWndProc = (void *) exclusive_procedure;
    wc.hCursor = LoadCursorA(0, IDC_ARROW);
    wc.hInstance = GetModuleHandleA(0);
    wc.lpszClassName = "ExclusiveIndex";
    RegisterClassA(&wc);
    window = CreateWindowExA(0, "ExclusiveIndex", "", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, 0, 0,
                             wc.hInstance, 0);
    SetForegroundWindow(window);
    make_colours(0);
    if (private_call(COLOURS_CALL, (unsigned long) colours, 0, 0) == NOT_OWNER &&
        private_call(EXCLUSIVE_CALL, (unsigned long) window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN,
                     0) == DONE &&
        private_call(COLOURS_CALL, 0x10UL, 0, 0) == NOT_LISTED) {
        checks |= APP_EXCLIDX_REFUSED;
    }
    if (private_call(MODE_CALL, 640, 480, 8) == DONE) {
        dc = GetDC(window);
        if (GetDeviceCaps(dc, BITSPIXEL) == 8) {
            checks |= APP_EXCLIDX_MODE;
        }
        if (palette_caps(dc)) {
            checks |= APP_EXCLIDX_CAPS;
        }
        if (told == 12UL) {
            checks |= APP_EXCLIDX_ASKED;
        }
        ReleaseDC(window, dc);
    }
    if (private_call(BUFFERS_CALL, 2, (unsigned long) &buffers, 0) == DONE &&
        buffers.format == FORMAT_INDEX8 && buffers.width == 640 && buffers.height == 480 &&
        buffers.pitch == 640 && buffers.count == 2 && buffers.buffers[1] != 0) {
        checks |= APP_EXCLIDX_BUFFERS;
    }
    if ((checks & APP_EXCLIDX_BUFFERS) != 0) {
        unsigned char *pixels = (unsigned char *) buffers.buffers[0];

        draw_ramp(pixels);
        SetCursorPos(400, 220);
        SetCursor(wc.hCursor);
        if (private_call(COLOURS_CALL, (unsigned long) colours, 0, 0) == DONE &&
            private_call(PRESENT_CALL, 0, 0, 0) == DONE) {
            checks |= APP_EXCLIDX_SHOWN;
        }
        if ((asked_for('c') && child_drawn(wc.hInstance, window, pixels, WS_CHILD)) ||
            (asked_for('o') && own_windows_right(wc.hInstance, window, pixels) &&
             child_drawn(wc.hInstance, window, pixels, WS_POPUP))) {
            checks |= APP_EXCLIDX_CHILD;
        }
        if (asked_for('r')) {
            Sleep(80);
            make_colours(1);
            if (private_call(COLOURS_CALL, (unsigned long) colours, 0, 0) != DONE) {
                checks &= ~(unsigned long) APP_EXCLIDX_SHOWN;
            }
        }
        /* A wait for a message, with the ramp on the screen: the suite holds that frame. */
        SetTimer(window, 1, 300, 0);
        while (GetMessageA(&msg, 0, 0, 0) > 0 && msg.message != WM_TIMER) {
            DispatchMessageA(&msg);
        }
        KillTimer(window, 1);
    }
    (void) private_call(MODE_CALL, 0, 0, 0);
    dc = GetDC(window);
    if (GetDeviceCaps(dc, BITSPIXEL) == 32 && no_palette_caps(dc) && told == 121UL) {
        checks |= APP_EXCLIDX_BACK;
    }
    ReleaseDC(window, dc);
    (void) private_call(EXCLUSIVE_CALL, (unsigned long) window, 0, 0);
    DestroyWindow(window);

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
