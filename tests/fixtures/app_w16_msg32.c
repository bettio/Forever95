/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The 32-bit half of W1's message pair (Q101MS32), started by W16MSG with its
 * window's low word on the command line: a window of its own, told to W16MSG
 * with a registered message, what its procedure gets from 16-bit code, and
 * what it sends back. It prints data lines; handles print as relations.
 */
#include "app_support.h"

typedef long(__stdcall *WNDPROC)(void *, unsigned int, unsigned int, long);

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

__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned int __stdcall RegisterWindowMessageA(const char *lpString);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CHILD 0x40000000UL
#define WS_BORDER 0x00800000UL
#define LB_ADDSTRING 0x0180U
#define LB_GETTEXT 0x0189U
#define LB_GETCOUNT 0x018BU
#define WM_DESTROY 0x0002U
#define WM_ACTIVATE 0x0006U
#define WM_SETTEXT 0x000CU
#define WM_GETTEXT 0x000DU
#define WM_CLOSE 0x0010U
#define WM_COMMAND 0x0111U
#define WM_HSCROLL 0x0114U
#define WM_MENUSELECT 0x011FU
#define WM_CTLCOLORBTN 0x0135U
#define WM_USER 0x0400U
#define SB_THUMBPOSITION 4U
#define MF_POPUP 0x0010U
#define GWL_WNDPROC (-4)

void mainCRTStartup(void);

static unsigned int msg_ready;
static unsigned int msg_begin;
static unsigned int msg_end;
static unsigned int msg_done;
static void *hwnd16;
static void *hwnd32;
static void *list32;
static int logging;
static char line[160];
static unsigned long at;

static void put(const char *text)
{
    while (*text != '\0' && at + 1 < sizeof(line)) {
        line[at++] = *text++;
    }
    line[at] = '\0';
}

static void put_hex(const char *key, unsigned long value)
{
    char digits[9];

    app_hex8(value, digits);
    put("|");
    put(key);
    put("=");
    put(digits);
}

static void put_flag(const char *key, int value)
{
    put("|");
    put(key);
    put(value ? "=1" : "=0");
}

static void start(const char *tag)
{
    at = 0;
    put("W16MSG32:");
    put(tag);
}

static void finish(void)
{
    put("\r\n");
    (void) app_write_text(GetStdHandle(STD_OUTPUT_HANDLE), line);
}

static int is_hwnd16(long value)
{
    return (void *) value == hwnd16;
}

static long __stdcall proc32(void *hwnd, unsigned int msg, unsigned int wp, long lp)
{
    if (msg == msg_begin || msg == msg_end) {
        logging = msg == msg_begin;
        if (msg == msg_end) {
            long answer;
            void *dc = GetDC(hwnd32);
            static char text[64];

            SendMessageA(hwnd16, msg_begin, 0, 0);
            start("sent");
            put_hex("WM_COMMAND", (unsigned long) SendMessageA(hwnd16, WM_COMMAND, 0x00051234, (long) hwnd32));
            put_hex("WM_CTLCOLORBTN", (unsigned long) SendMessageA(hwnd16, WM_CTLCOLORBTN, (unsigned int) dc, (long) hwnd32));
            put_hex("WM_HSCROLL", (unsigned long) SendMessageA(hwnd16, WM_HSCROLL, (77U << 16) | SB_THUMBPOSITION, (long) hwnd32));
            put_hex("WM_MENUSELECT", (unsigned long) SendMessageA(hwnd16, WM_MENUSELECT, (MF_POPUP << 16) | 0x42U, 0));
            put_hex("WM_ACTIVATE", (unsigned long) SendMessageA(hwnd16, WM_ACTIVATE, 1, (long) hwnd32));
            finish();
            start("sent_text");
            put_hex("WM_SETTEXT", (unsigned long) SendMessageA(hwnd16, WM_SETTEXT, 0, (long) "From32"));
            app_fill(text, 0, sizeof(text));
            answer = SendMessageA(hwnd16, WM_GETTEXT, sizeof(text), (long) text);
            put_hex("WM_GETTEXT", (unsigned long) answer);
            put("|text=");
            put(text);
            put_hex("WM_USER+1", (unsigned long) SendMessageA(hwnd16, WM_USER + 1, 0x1234ABCD, 0x12345678));
            put_flag("other_wndproc_thunk", GetWindowLongA(hwnd16, GWL_WNDPROC) != 0);
            finish();
            /* The 16-bit side's item is in this process's list by now; this side's goes to it. */
            start("list");
            put_hex("LB_ADDSTRING",
                    (unsigned long) SendMessageA(GetDlgItem(hwnd16, 1), LB_ADDSTRING, 0, (long) "item32"));
            app_fill(text, 0, sizeof(text));
            put_hex("count", (unsigned long) SendMessageA(list32, LB_GETCOUNT, 0, 0));
            SendMessageA(list32, LB_GETTEXT, 0, (long) text);
            put("|item=");
            put(text);
            finish();
            ReleaseDC(hwnd32, dc);
            SendMessageA(hwnd16, msg_end, 0, 0);
            PostMessageA(hwnd16, msg_done, 0, 0);
        }
        return 0;
    }
    if (logging) {
        start("got");
        put_hex("msg", msg);
        switch (msg) {
        case WM_COMMAND:
        case WM_HSCROLL:
        case WM_ACTIVATE:
            put_hex("wp", wp);
            put_flag("lp_is_hwnd16", is_hwnd16(lp));
            finish();
            return 0;
        case WM_CTLCOLORBTN:
            put_flag("wp_set", wp != 0);
            put_flag("lp_is_hwnd16", is_hwnd16(lp));
            finish();
            return 0;
        case WM_MENUSELECT:
            put_hex("wp", wp);
            put_hex("lp", (unsigned long) lp);
            finish();
            return 0;
        case WM_SETTEXT:
            put("|text=");
            put((const char *) lp);
            finish();
            return 1;
        case WM_GETTEXT:
            put_hex("wp", wp);
            finish();
            app_fill((char *) lp, 0, 7);
            ((char *) lp)[0] = 'T';
            ((char *) lp)[1] = 'E';
            ((char *) lp)[2] = 'X';
            ((char *) lp)[3] = 'T';
            ((char *) lp)[4] = '3';
            ((char *) lp)[5] = '2';
            return 6;
        case WM_USER + 1:
            put_hex("wp", wp);
            put_hex("lp", (unsigned long) lp);
            finish();
            return 0x7777BBBB;
        default:
            finish();
            break;
        }
    }
    if (msg == WM_CLOSE) {
        DestroyWindow(hwnd);
        return 0;
    }
    if (msg == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

void mainCRTStartup(void)
{
    const char *command = GetCommandLineA();
    unsigned long low = 0;
    WNDCLASSA wc;
    MSG m;

    while (*command != '\0' && *command != ' ') {
        command++;
    }
    while (*command == ' ') {
        command++;
    }
    for (; *command != '\0' && *command != ' '; command++) {
        unsigned long digit = *command >= 'A' ? (unsigned long) (*command - 'A' + 10)
                                              : (unsigned long) (*command - '0');

        low = low * 16 + digit;
    }
    msg_ready = RegisterWindowMessageA("W16_READY");
    msg_begin = RegisterWindowMessageA("W16_BEGIN");
    msg_end = RegisterWindowMessageA("W16_END");
    msg_done = RegisterWindowMessageA("w16_done");
    hwnd16 = FindWindowA("W16MSG16", 0);
    app_fill(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = proc32;
    wc.hInstance = GetModuleHandleA(0);
    wc.lpszClassName = "W16MSG32";
    RegisterClassA(&wc);
    hwnd32 = CreateWindowExA(0, "W16MSG32", "W16 32", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 340, 20, 280,
                             200, 0, 0, wc.hInstance, 0);
    list32 = CreateWindowExA(0, "LISTBOX", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 10, 120, 80, hwnd32,
                             (void *) 1, wc.hInstance, 0);
    start("start");
    put_flag("found_hwnd16", hwnd16 != 0 && ((unsigned long) hwnd16 & 0xFFFFUL) == low);
    put_flag("window", hwnd32 != 0);
    finish();
    PostMessageA(hwnd16, msg_ready, (unsigned int) list32, (long) hwnd32);
    while (GetMessageA(&m, 0, 0, 0) > 0) {
        DispatchMessageA(&m);
    }
    ExitProcess(0);
}
