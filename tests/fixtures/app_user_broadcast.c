/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Messages to HWND_BROADCAST, with W2's windows (Q102BCST): A shown, B
 * hidden, C shown and disabled, D a child of A, E a popup A owns, and G a
 * window of another thread. A send reaches every top-level window but no
 * child, from the top of the stacking order down (Windows 95: E A C B), with
 * its parameters whole, and answers 1; a post skips E; a send with a timeout
 * answers 1 and writes 0 to its result; a notice answers TRUE. G answers its
 * send on its own thread, InSendMessage TRUE there and FALSE at home. The four
 * calls do the same for a handle of all ones, which is how the installers of
 * that time write HWND_BROADCAST. It reports what it found in its exit status
 * (ADR-029).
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
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
                                                  void *lpParameter, unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageTimeoutA(void *hWnd, unsigned int Msg,
                                                        unsigned int wParam, long lParam,
                                                        unsigned int fuFlags, unsigned int uTimeout,
                                                        unsigned long *lpdwResult);
__declspec(dllimport) int __stdcall SendNotifyMessageA(void *hWnd, unsigned int Msg,
                                                      unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall InSendMessage(void);
__declspec(dllimport) unsigned int __stdcall RegisterWindowMessageA(const char *lpString);

#define HWND_BROADCAST ((void *) 0xFFFF)
#define HWND_ALL_ONES ((void *) 0xFFFFFFFFUL)
#define WM_DESTROY 0x0002U
#define WM_USER 0x0400U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WS_DISABLED 0x08000000UL
#define WS_CHILD 0x40000000UL
#define WS_POPUP 0x80000000UL
#define WS_BORDER 0x00800000UL
#define COLOR_WINDOW 5
#define SMTO_NORMAL 0x0000U
#define PM_REMOVE 0x0001U

#define QUIT (WM_USER + 1)
#define POLL_MS 10UL
#define PUMP_MS 300UL
#define SEEN 8

/* Windows A to E and G, by the letter each prints; ' ' for none. */
static void *windows[7];
static const char letters[] = "ABCDEG";
static void *volatile window_g;
static volatile int g_in_send = -1;
static int home_in_send = -1;
static char seen[SEEN + 1];
static int seen_count;
static unsigned int message_bcast;
static unsigned int wparam_seen;
static long lparam_seen;

static char letter_of(void *hwnd)
{
    int at;

    for (at = 0; at < 6; at++) {
        if (windows[at] == hwnd && hwnd != 0) {
            return letters[at];
        }
    }
    return hwnd == window_g ? 'G' : '?';
}

static long __stdcall proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message_bcast != 0 && message == message_bcast) {
        if (seen_count < SEEN) {
            seen[seen_count++] = letter_of(hwnd);
        }
        if (hwnd == window_g) {
            g_in_send = InSendMessage();
        } else {
            home_in_send = InSendMessage();
        }
        wparam_seen = wparam;
        lparam_seen = lparam;
        return 0x100 + letter_of(hwnd);
    }
    if (message == QUIT) {
        DestroyWindow(hwnd);
        return 0;
    }
    if (message == WM_DESTROY && hwnd == window_g) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static unsigned long __stdcall g_thread(void *unused)
{
    MSG message;

    (void) unused;
    window_g = CreateWindowExA(0, "F95_BCAST", "W2 G", WS_POPUP, 500, 400, 40, 40, 0, 0,
                               GetModuleHandleA(0), 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    return 0;
}

/* Every message waiting for this thread handed out, for a while. */
static void pump(void)
{
    MSG message;
    unsigned long waited;

    for (waited = 0; waited < PUMP_MS; waited += POLL_MS) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(POLL_MS);
    }
}

static void forget(void)
{
    int at;

    for (at = 0; at <= SEEN; at++) {
        seen[at] = '\0';
    }
    seen_count = 0;
    g_in_send = -1;
    home_in_send = -1;
}

/* Whether the letters seen, G's taken out, are exactly @p wanted, in its order. */
static int saw_exactly(const char *wanted)
{
    int at;
    int next = 0;

    for (at = 0; at < seen_count; at++) {
        if (seen[at] == 'G') {
            continue;
        }
        if (wanted[next] != seen[at]) {
            return 0;
        }
        next++;
    }
    return wanted[next] == '\0';
}

static int count_of(char letter)
{
    int at;
    int count = 0;

    for (at = 0; at < seen_count; at++) {
        count += seen[at] == letter;
    }
    return count;
}

static int saw_g(void)
{
    return count_of('G') == 1;
}

/* Whether each of the four calls takes a handle of all ones for HWND_BROADCAST. */
static int all_ones_reach(void)
{
    unsigned long result = 0xDEADDEADUL;
    int reached;

    forget();
    reached = SendMessageA(HWND_ALL_ONES, message_bcast, 5, 0) == 1;
    reached = reached && saw_exactly("EACB") && saw_g();

    forget();
    reached = PostMessageA(HWND_ALL_ONES, message_bcast, 6, 0) == 1 && reached;
    pump();
    reached = reached && saw_exactly("ACB") && saw_g();

    forget();
    reached = SendMessageTimeoutA(HWND_ALL_ONES, message_bcast, 7, 0, SMTO_NORMAL, 3000,
                                  &result) == 1 && reached;
    reached = reached && result == 0 && saw_exactly("EACB") && saw_g();

    forget();
    reached = SendNotifyMessageA(HWND_ALL_ONES, message_bcast, 8, 0) == 1 && reached;
    pump();
    return reached && saw_exactly("EACB") && saw_g();
}

static void make_windows(void)
{
    WNDCLASSA window_class;
    void *instance = GetModuleHandleA(0);

    window_class.style = 0;
    window_class.lpfnWndProc = proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = instance;
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_BCAST";
    RegisterClassA(&window_class);
    windows[0] = CreateWindowExA(0, "F95_BCAST", "W2 A", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 10, 10,
                                 200, 100, 0, 0, instance, 0);
    windows[1] = CreateWindowExA(0, "F95_BCAST", "W2 B", WS_OVERLAPPEDWINDOW, 20, 120, 200, 100, 0,
                                 0, instance, 0);
    windows[2] = CreateWindowExA(0, "F95_BCAST", "W2 C",
                                 WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_DISABLED, 30, 230, 200, 100,
                                 0, 0, instance, 0);
    windows[3] = CreateWindowExA(0, "F95_BCAST", "W2 D", WS_CHILD | WS_VISIBLE, 5, 5, 50, 30,
                                 windows[0], (void *) 1, instance, 0);
    windows[4] = CreateWindowExA(0, "F95_BCAST", "W2 E", WS_POPUP | WS_VISIBLE | WS_BORDER, 250,
                                 300, 100, 50, windows[0], 0, instance, 0);
    message_bcast = RegisterWindowMessageA("F95_BCAST");
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long result = 0xDEADDEADUL;
    void *thread;
    long answer;
    int waited;

    make_windows();
    thread = CreateThread(0, 0, g_thread, 0, 0, 0);
    for (waited = 0; waited < 300 && window_g == 0; waited++) {
        Sleep(POLL_MS);
    }
    pump();

    forget();
    answer = SendMessageA(HWND_BROADCAST, message_bcast, 0x11110001UL, (long) 0x9ABC0001UL);
    if (count_of('A') == 1 && count_of('B') == 1 && count_of('C') == 1 && count_of('E') == 1 &&
        count_of('D') == 0 && saw_g() && seen_count == 5) {
        checks |= APP_BROADCAST_SEND_ALL;
    }
    if (saw_exactly("EACB")) {
        checks |= APP_BROADCAST_SEND_ORDER;
    }
    if (answer == 1 && wparam_seen == 0x11110001UL && lparam_seen == (long) 0x9ABC0001UL) {
        checks |= APP_BROADCAST_SEND_ANSWER;
    }
    if (saw_g() && g_in_send == 1 && home_in_send == 0) {
        checks |= APP_BROADCAST_OTHER_THREAD;
    }

    forget();
    answer = PostMessageA(HWND_BROADCAST, message_bcast, 2, 0);
    pump();
    if (answer == 1 && saw_exactly("ACB") && saw_g()) {
        checks |= APP_BROADCAST_POST_OWNED;
    }

    forget();
    answer = SendMessageTimeoutA(HWND_BROADCAST, message_bcast, 3, 0, SMTO_NORMAL, 3000, &result);
    if (answer == 1 && result == 0 && saw_exactly("EACB") && saw_g()) {
        checks |= APP_BROADCAST_TIMEOUT;
    }

    forget();
    answer = SendNotifyMessageA(HWND_BROADCAST, message_bcast, 4, 0);
    pump();
    if (answer == 1 && saw_exactly("EACB") && saw_g()) {
        checks |= APP_BROADCAST_NOTIFY;
    }

    if (all_ones_reach()) {
        checks |= APP_BROADCAST_ALL_ONES;
    }

    SendMessageA(window_g, QUIT, 0, 0);
    WaitForSingleObject(thread, 5000);
    CloseHandle(thread);
    DestroyWindow(windows[4]);
    DestroyWindow(windows[2]);
    DestroyWindow(windows[1]);
    DestroyWindow(windows[0]);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
