/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The tray protocol as run 9's Q85SHL2 measured Windows 95's SHELL32 against
 * a window of class Shell_TrayWnd of its own (85:179-242): with no such
 * window Shell_NotifyIconA and SHAppBarMessage answer 0 and write nothing;
 * with one, on another thread here, each is a WM_COPYDATA it answers, its
 * answer being the call's. NotifyIcon's is kind 1, 96 bytes: a signature,
 * the NIM_ message and NOTIFYICONDATAA with its flags cut to 7. AppBar's is
 * kind 0, 44 bytes: APPBARDATA, the ABM_ message and, for GETTASKBARPOS, the
 * address of a rectangle above 0x80000000 whatever the tray writes there
 * coming back in rc. A cbSize past APPBARDATA sends nothing.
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

typedef struct
{
    unsigned long dwData;
    unsigned long cbData;
    void *lpData;
} COPYDATASTRUCT;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    unsigned long cbSize;
    void *hWnd;
    unsigned int uID;
    unsigned int uFlags;
    unsigned int uCallbackMessage;
    void *hIcon;
    char szTip[64];
} NOTIFYICONDATAA;

typedef struct
{
    unsigned long cbSize;
    void *hWnd;
    unsigned int uCallbackMessage;
    unsigned int uEdge;
    RECT rc;
    long lParam;
} APPBARDATA;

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
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall Shell_NotifyIconA(unsigned long dwMessage,
                                                      NOTIFYICONDATAA *lpData);
__declspec(dllimport) unsigned long __stdcall SHAppBarMessage(unsigned long dwMessage,
                                                             APPBARDATA *pData);

#define WS_POPUP 0x80000000UL
#define WM_CLOSE 0x0010U
#define WM_COPYDATA 0x004AU
#define NIM_ADD 0UL
#define ABM_NEW 0UL
#define ABM_GETTASKBARPOS 5UL
#define NOTIFY_ANSWER 0x851L
#define APPBAR_ANSWER 0x852L

/* What the tray saw, as its thread recorded it. */
static void *volatile tray;
static volatile int notify_seen;
static volatile int notify_whole;
static volatile int appbar_seen;
static volatile int appbar_whole;
static volatile int appbar_new_bare;
static void *icon_owner = (void *) 0x2468;

static long __stdcall tray_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                     long lparam)
{
    if (message == WM_COPYDATA) {
        const COPYDATASTRUCT *copy = (const COPYDATASTRUCT *) lparam;
        const unsigned long *words = (const unsigned long *) copy->lpData;

        if (copy->dwData == 1) {
            const NOTIFYICONDATAA *data = (const NOTIFYICONDATAA *) &words[2];

            notify_seen++;
            notify_whole = copy->cbData == 96 && words[0] == 0x34753423UL && words[1] == NIM_ADD &&
                           data->uFlags == 7 && data->uID == 5 && (void *) wparam == icon_owner;
            return NOTIFY_ANSWER;
        }
        if (copy->dwData == 0) {
            const APPBARDATA *data = (const APPBARDATA *) words;
            unsigned long how = words[9];
            RECT *shared = (RECT *) words[10];

            appbar_seen++;
            if (how == ABM_NEW) {
                appbar_new_bare = copy->cbData == 44 && words[10] == 0;
                return 1;
            }
            appbar_whole = copy->cbData == 44 && how == ABM_GETTASKBARPOS &&
                           (unsigned long) shared >= 0x80000000UL && data->rc.left == 1;
            if ((unsigned long) shared >= 0x80000000UL) {
                shared->left = 11;
                shared->top = 22;
                shared->right = 333;
                shared->bottom = 444;
            }
            return APPBAR_ANSWER;
        }
    }
    if (message == WM_CLOSE) {
        DestroyWindow(hwnd);
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static unsigned long __stdcall tray_thread(void *parameter)
{
    MSG message;

    (void) parameter;
    tray = CreateWindowExA(0, "Shell_TrayWnd", "", WS_POPUP, 0, 452, 640, 28, 0, 0,
                           GetModuleHandleA(0), 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }

    return 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    NOTIFYICONDATAA icon;
    APPBARDATA bar;
    unsigned long checks = 0;
    unsigned long thread_id;

    app_fill(&icon, 0, sizeof(icon));
    icon.cbSize = sizeof(icon);
    icon.hWnd = icon_owner;
    icon.uID = 5;
    icon.uFlags = 0x7F;
    app_fill(&bar, 0, sizeof(bar));
    bar.cbSize = sizeof(bar);
    bar.rc.left = 1;
    bar.rc.top = 2;
    bar.rc.right = 3;
    bar.rc.bottom = 4;

    /* No tray: 0 for both, and the rectangle as given (85:179-209). */
    if (Shell_NotifyIconA(NIM_ADD, &icon) == 0 && SHAppBarMessage(ABM_GETTASKBARPOS, &bar) == 0 &&
        bar.rc.left == 1 && bar.rc.bottom == 4) {
        checks |= APP_TRAY_PROTOCOL_ABSENT;
    }

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) tray_procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "Shell_TrayWnd";
    RegisterClassA(&window_class);

    void *thread = CreateThread(0, 0, tray_thread, 0, 0, &thread_id);

    for (int wait = 0; wait < 200 && tray == 0; wait++) {
        Sleep(10);
    }

    if (Shell_NotifyIconA(NIM_ADD, &icon) == NOTIFY_ANSWER && notify_seen == 1 && notify_whole) {
        checks |= APP_TRAY_PROTOCOL_NOTIFY;
    }
    if (SHAppBarMessage(ABM_GETTASKBARPOS, &bar) == (unsigned long) APPBAR_ANSWER &&
        appbar_whole && bar.rc.left == 11 && bar.rc.top == 22 && bar.rc.right == 333 &&
        bar.rc.bottom == 444) {
        checks |= APP_TRAY_PROTOCOL_APPBAR;
    }

    /* ABM_NEW gives no rectangle, and leaves rc alone (85:235). */
    bar.rc.left = 7;
    if (SHAppBarMessage(ABM_NEW, &bar) == 1 && appbar_new_bare && bar.rc.left == 7) {
        checks |= APP_TRAY_PROTOCOL_BARE;
    }

    /* A cbSize past APPBARDATA is refused, and nothing is sent (85:241). */
    int sent = appbar_seen;

    bar.cbSize = 40;
    if (SHAppBarMessage(ABM_GETTASKBARPOS, &bar) == 0 && appbar_seen == sent) {
        checks |= APP_TRAY_PROTOCOL_REFUSED;
    }

    PostMessageA(tray, WM_CLOSE, 0, 0);
    WaitForSingleObject(thread, 5000);
    CloseHandle(thread);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
