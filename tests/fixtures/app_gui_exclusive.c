/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The exclusive-screen program (ADR-415): a window of its own takes the screen
 * through DDRAW.DLL's private calls, sets 800x600 at 16 bits, makes two
 * buffers and shows the first, colour bars, which the suite holds as the
 * screen shows it; then a flip; then another thread's window in front, which
 * loses the screen, minimizes the window and brings the desktop's mode back;
 * then the mode again, the level given back, and the desktop's mode put back.
 * Before all of it, the card's memory as the display server read it from the
 * card's BIOS: 16 MiB on QEMU's standard VGA. It reports what it found in its
 * exit status (ADR-029).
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
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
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
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void *__stdcall LoadCursorA(void *hInstance, const char *lpCursorName);
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText,
                                                const char *lpCaption, unsigned int uType);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) void *__stdcall SetCursor(void *hCursor);
__declspec(dllimport) int __stdcall SetCursorPos(int X, int Y);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall GetSystemMetrics(int nIndex);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd,
                                                 unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall PostThreadMessageA(unsigned long idThread, unsigned int Msg,
                                                       unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall IsIconic(void *hWnd);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetDeviceCaps(void *hdc, int nIndex);

#define EXCLUSIVE_CALL 0xF044UL
#define MODE_CALL 0xF045UL
#define BUFFERS_CALL 0xF046UL
#define PRESENT_CALL 0xF047UL
#define MEMORY_CALL 0xF048UL
#define STANDARD_VGA_MEMORY (16UL * 1024UL * 1024UL)
#define DONE 0UL
#define NOT_IN_FRONT 3UL
#define PRESENT_DESKTOP 0xFFFFFFFFUL
#define DDSCL_FULLSCREEN 0x0001UL
#define DDSCL_EXCLUSIVE 0x0010UL
#define FORMAT_RGB555 3UL
#define BITSPIXEL 12
#define SM_CXSCREEN 0
#define SW_SHOW 5
#define SW_RESTORE 9
#define WS_POPUP 0x80000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WM_QUIT 0x0012U
#define WM_TIMER 0x0113U
#define PM_REMOVE 1U
#define IDC_ARROW ((const char *) 32512)
#define MB_OK 0x0000U
#define WM_COMMAND 0x0111U
#define WM_DISPLAYCHANGE 0x007EU
#define IDOK 1U
/* The number of a lone OK. */
#define IDCANCEL 2U
#define BOX_CAPTION "Over"
#define WS_BORDER 0x00800000UL
#define COLOR_WINDOW 5
/* 5:5:5 green, a stripe across the screen that /windows presents alone. */
#define STRIPE_WORD 0x03E0U
#define STRIPE_TOP 500UL
#define STRIPE_BOTTOM 520UL

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} PRESENT_RECT;

static unsigned long private_call(unsigned long id, unsigned long ecx, unsigned long edx,
                                  unsigned long ebx)
{
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(ecx), "+d"(edx), "+b"(ebx) : : "memory", "cc");

    return id;
}

static void *instance;
static void *front_ready;

/* /nested: each WM_DISPLAYCHANGE makes a display call of its own, as a game's window procedure may. */
static int nest_display_calls;
static int nested_calls;

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wParam, long lParam)
{
    if (message == WM_DISPLAYCHANGE && nest_display_calls) {
        (void) private_call(PRESENT_CALL, 0, 0, 0);
        nested_calls++;
    }

    return DefWindowProcA(hwnd, message, wParam, lParam);
}

static int depth_and_width(void *hwnd, int bits, int width)
{
    void *dc = GetDC(hwnd);
    int answer = GetDeviceCaps(dc, BITSPIXEL) == bits && GetSystemMetrics(SM_CXSCREEN) == width;

    ReleaseDC(hwnd, dc);
    return answer;
}

/*
 * /box: the program's own box closed once the suite has held its frame, which
 * it takes while the box waits; no switch reaches this thread meanwhile.
 */
static unsigned long __stdcall closer(void *parameter)
{
    void *box = 0;

    (void) parameter;
    for (int tries = 0; tries < 100 && box == 0; tries++) {
        Sleep(20);
        box = FindWindowA(0, BOX_CAPTION);
    }
    Sleep(500);
    if (box != 0) {
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
    }

    return 0;
}

static int has_word(const char *line, const char *word)
{
    for (; *line != '\0'; line++) {
        const char *a = line;
        const char *b = word;

        while (*b != '\0' && *a == *b) {
            a++;
            b++;
        }
        if (*b == '\0') {
            return 1;
        }
    }

    return 0;
}

/* Another application's window in front: what loses the exclusive screen. */
static unsigned long __stdcall other(void *parameter)
{
    MSG msg;
    void *window = CreateWindowExA(0, "ExclusiveScreen", "Other", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                   20, 20, 200, 120, 0, 0, instance, 0);

    (void) parameter;
    SetForegroundWindow(window);
    SetEvent(front_ready);
    while (GetMessageA(&msg, 0, 0, 0) > 0) {
        DispatchMessageA(&msg);
    }
    DestroyWindow(window);

    return 0;
}

static void pump(unsigned int rounds)
{
    MSG msg;

    for (unsigned int round = 0; round < rounds; round++) {
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&msg);
        }
        Sleep(20);
    }
}

/* Eight bars, 5:5:5: white, yellow, cyan, green, magenta, red, blue, black. */
static void bars(const BUFFERS *buffers)
{
    static const unsigned short colours[8] = {0x7FFF, 0x7FE0, 0x03FF, 0x03E0,
                                              0x7C1F, 0x7C00, 0x001F, 0x0000};
    unsigned char *rows = (unsigned char *) buffers->buffers[0];
    unsigned short *grey = (unsigned short *) buffers->buffers[1];

    for (unsigned long y = 0; y < buffers->height; y++) {
        unsigned short *row = (unsigned short *) (rows + y * buffers->pitch);

        for (unsigned long x = 0; x < buffers->width; x++) {
            row[x] = colours[x * 8UL / buffers->width];
        }
    }
    for (unsigned long i = 0; i < buffers->pitch / 2UL * buffers->height; i++) {
        grey[i] = 0x4210;
    }
}

/*
 * A block written into the shown buffer with no present after it: the
 * screen scans it out as a card scans its video memory (the kernel's scan-out).
 */
static void block(const BUFFERS *buffers)
{
    unsigned char *rows = (unsigned char *) buffers->buffers[0];

    for (unsigned long y = 200; y < 264; y++) {
        unsigned short *row = (unsigned short *) (rows + y * buffers->pitch);

        for (unsigned long x = 300; x < 396; x++) {
            row[x] = 0x7C00;
        }
    }
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    WNDCLASSA wc = {0};
    BUFFERS buffers = {0};
    MSG msg;
    unsigned long other_id = 0;
    unsigned long before;
    void *window;
    void *thread = 0;

    instance = GetModuleHandleA(0);
    wc.lpfnWndProc = (void *) procedure;
    wc.hCursor = LoadCursorA(0, IDC_ARROW);
    wc.hInstance = instance;
    wc.lpszClassName = "ExclusiveScreen";
    RegisterClassA(&wc);
    /* /windows: windows of its own over its screen, white inside a border. */
    wc.lpszClassName = "OverWindow";
    wc.hbrBackground = (void *) (COLOR_WINDOW + 1);
    RegisterClassA(&wc);
    if (has_word(GetCommandLineA(), "/nested")) {
        /*
         * A second window of its own, made first so that the screen's is the
         * active one: the mode change sends to it again after the nested call.
         */
        nest_display_calls = 1;
        thread = CreateWindowExA(0, "ExclusiveScreen", "Second", WS_POPUP | WS_VISIBLE, 0, 0, 100,
                                 100, 0, 0, instance, 0);
    }
    window = CreateWindowExA(0, "ExclusiveScreen", "", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, 0, 0,
                             instance, 0);
    SetForegroundWindow(window);

    if (private_call(MEMORY_CALL, 0, 0, 0) == STANDARD_VGA_MEMORY) {
        checks |= APP_EXCL_MEMORY;
    }
    if (private_call(EXCLUSIVE_CALL, (unsigned long) window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN,
                     0) == DONE) {
        checks |= APP_EXCL_TAKEN;
    }
    if (private_call(MODE_CALL, 800, 600, 16) == DONE && depth_and_width(window, 16, 800)) {
        checks |= APP_EXCL_MODE;
    }
    if (nest_display_calls) {
        /* Both windows heard the change, each making its call: the change went on after the first. */
        if (nested_calls >= 2) {
            checks |= APP_EXCL_NESTED;
        }
        (void) private_call(MODE_CALL, 0, 0, 0);
        (void) private_call(EXCLUSIVE_CALL, (unsigned long) window, 0, 0);
        DestroyWindow(thread);
        DestroyWindow(window);
        SetLastError(0);
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    if (private_call(BUFFERS_CALL, 2, (unsigned long) &buffers, 0) == DONE &&
        buffers.format == FORMAT_RGB555 && buffers.width == 800 && buffers.height == 600 &&
        buffers.pitch == 1600 && buffers.count == 2 && buffers.buffers[0] != 0 &&
        buffers.buffers[1] != 0 && (*(volatile unsigned long *) buffers.state & 1UL) != 0) {
        checks |= APP_EXCL_BUFFERS;
    }
    if ((checks & APP_EXCL_BUFFERS) != 0) {
        /*
         * The pointer stands still in the rows the block below changes: the
         * screen writes those rows again and must draw the pointer over them.
         */
        SetCursorPos(400, 220);
        SetCursor(wc.hCursor);
        bars(&buffers);
        if (private_call(PRESENT_CALL, 0, 0, 0) == DONE) {
            checks |= APP_EXCL_SHOWN;
        }
        block(&buffers);
        Sleep(80);
        if (has_word(GetCommandLineA(), "/windows")) {
            /*
             * Windows of its own above its screen (ADR-417): one under the
             * pointer, one closed again, one never shown; then a stripe away
             * from them all presented alone. The suite holds the frame of the
             * wait after it: the stripe, the window under the pointer and the
             * pointer over it, the buffer where the closed one was.
             */
            static const PRESENT_RECT stripe = {0, STRIPE_TOP, 800, STRIPE_BOTTOM};
            static const PRESENT_RECT corner = {0, 0, 1, 1};
            unsigned char *rows = (unsigned char *) buffers.buffers[0];
            void *under = CreateWindowExA(0, "OverWindow", "", WS_POPUP | WS_BORDER | WS_VISIBLE,
                                          410, 310, 90, 60, window, 0, instance, 0);
            void *closed = CreateWindowExA(0, "OverWindow", "", WS_POPUP | WS_BORDER | WS_VISIBLE,
                                           100, 400, 150, 80, window, 0, instance, 0);
            void *hidden = CreateWindowExA(0, "OverWindow", "", WS_POPUP | WS_BORDER, 20, 20, 100,
                                           100, window, 0, instance, 0);

            SetCursorPos(430, 330);
            /* Painted with no wait for messages: the program's first wait is its last. */
            UpdateWindow(under);
            UpdateWindow(closed);
            /* A present waits for the screen: both windows are on it before one closes. */
            (void) private_call(PRESENT_CALL, 0, (unsigned long) &corner, 0);
            DestroyWindow(closed);
            UpdateWindow(window);
            /* Again: what the closed window leaves is on the screen before the stripe goes. */
            (void) private_call(PRESENT_CALL, 0, (unsigned long) &corner, 0);
            for (unsigned long y = STRIPE_TOP; y < STRIPE_BOTTOM; y++) {
                unsigned short *row = (unsigned short *) (rows + y * buffers.pitch);

                for (unsigned long x = 0; x < buffers.width; x++) {
                    row[x] = STRIPE_WORD;
                }
            }
            if (private_call(PRESENT_CALL, 0, (unsigned long) &stripe, 0) == DONE &&
                (*(volatile unsigned long *) buffers.state & 1UL) != 0) {
                checks |= APP_EXCL_WINDOWS_KEPT;
            }
            SetTimer(window, 1, 300, 0);
            while (GetMessageA(&msg, 0, 0, 0) > 0 && msg.message != WM_TIMER) {
                DispatchMessageA(&msg);
            }
            KillTimer(window, 1);
            DestroyWindow(hidden);
            DestroyWindow(under);
            DestroyWindow(window);
            SetLastError(0);
            ExitProcess(APP_CHECKS_STATUS(checks));
        }
        if (has_word(GetCommandLineA(), "/box")) {
            /*
             * A box of its own over its screen (ADR-417), the pointer over the box:
             * gui.exclusive_box holds the frame while the box waits. Then the box
             * gone and a present: gui.exclusive_box_gone holds the frame of the
             * wait after it, the buffer where the box was.
             */
            SetCursorPos(430, 330);
            thread = CreateThread(0, 0, closer, 0, 0, &other_id);
            MessageBoxA(window, "Drawn over the program's screen", BOX_CAPTION, MB_OK);
            WaitForSingleObject(thread, 5000);
            CloseHandle(thread);
            if ((*(volatile unsigned long *) buffers.state & 1UL) != 0 &&
                private_call(PRESENT_CALL, 0, 0, 0) == DONE) {
                checks |= APP_EXCL_BOX_KEPT;
            }
            SetTimer(window, 1, 300, 0);
            while (GetMessageA(&msg, 0, 0, 0) > 0 && msg.message != WM_TIMER) {
                DispatchMessageA(&msg);
            }
            KillTimer(window, 1);
            DestroyWindow(window);
            SetLastError(0);
            ExitProcess(APP_CHECKS_STATUS(checks));
        }
        /* A wait for a message, with the bars on the screen: the suite holds that frame. */
        SetTimer(window, 1, 300, 0);
        while (GetMessageA(&msg, 0, 0, 0) > 0 && msg.message != WM_TIMER) {
            DispatchMessageA(&msg);
        }
        KillTimer(window, 1);
        if (private_call(PRESENT_CALL, 1, 0, 0) == DONE &&
            private_call(PRESENT_CALL, 5, 0, 0) == NOT_IN_FRONT) {
            checks |= APP_EXCL_FLIP;
        }
        if (private_call(PRESENT_CALL, PRESENT_DESKTOP, 0, 0) == DONE &&
            private_call(PRESENT_CALL, 0, 0, 0) == DONE) {
            checks |= APP_EXCL_DESKTOP;
        }

        before = *(volatile unsigned long *) buffers.state;
        front_ready = CreateEventA(0, 1, 0, 0);
        thread = CreateThread(0, 0, other, 0, 0, &other_id);
        WaitForSingleObject(front_ready, 5000);
        pump(25);
        if ((*(volatile unsigned long *) buffers.state & 1UL) == 0 &&
            *(volatile unsigned long *) buffers.state >> 1 != before >> 1 && IsIconic(window) &&
            depth_and_width(window, 32, 640) &&
            private_call(PRESENT_CALL, 0, 0, 0) == NOT_IN_FRONT) {
            checks |= APP_EXCL_LOST;
        }

        ShowWindow(window, SW_RESTORE);
        SetForegroundWindow(window);
        pump(5);
        if (private_call(MODE_CALL, 800, 600, 16) == DONE &&
            private_call(EXCLUSIVE_CALL, (unsigned long) window, 0, 0) == DONE &&
            depth_and_width(window, 16, 800) && private_call(MODE_CALL, 0, 0, 0) == DONE &&
            depth_and_width(window, 32, 640)) {
            checks |= APP_EXCL_RESTORED;
        }
        PostThreadMessageA(other_id, WM_QUIT, 0, 0);
        WaitForSingleObject(thread, 5000);
        CloseHandle(thread);
        CloseHandle(front_ready);
    }
    DestroyWindow(window);

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
