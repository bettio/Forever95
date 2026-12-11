/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Window texts as long as Windows 95 keeps them (ADR-284), against W2's
 * Q102WTXT: a static, a button and a top-level window made with texts of
 * 200, 1,000, 30,001, 40,000 and 70,000 characters, and set to them. The
 * first three are kept whole; the last two leave the text empty while the
 * calls succeed. GetWindowTextA given a 70,002-byte buffer copies 4,465
 * characters of a longer text, its count being a word. The text read back is
 * the text given. Then the store: long texts until one finds no room and is
 * left empty, and room again once a window holding one is gone. It reports
 * through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const void *lpWndClass);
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
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall GetWindowTextLengthA(void *hWnd);
__declspec(dllimport) int __stdcall SetWindowTextA(void *hWnd, const char *lpString);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

typedef struct
{
    unsigned int style;
    long(__stdcall *lpfnWndProc)(void *, unsigned int, unsigned int, long);
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WM_GETTEXTLENGTH 0x000E
#define BUFFER_BYTES 70002
#define LONGEST 70000
#define KEPT_LONG 30001
#define STORE_TRIES 16

static char text[LONGEST + 1];
static char back[BUFFER_BYTES];

/* What Q102WTXT read of one text. */
typedef struct
{
    int create_len;
    int create_got;
    int msg_len;
    int set_ok;
    int set_len;
} TextAnswers;

static const int lengths[] = {200, 1000, KEPT_LONG, 40000, LONGEST};

static long __stdcall top_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* @p length characters, each different from its neighbours, so a cut or a shift shows. */
static const char *text_of(int length)
{
    for (int at = 0; at < length; at++) {
        text[at] = (char) ('a' + at % 26);
    }
    text[length] = '\0';

    return text;
}

static int same_start(int length)
{
    for (int at = 0; at < length; at++) {
        if (back[at] != (char) ('a' + at % 26)) {
            return 0;
        }
    }

    return back[length] == '\0';
}

static void *made(const char *class_name, void *parent, int length)
{
    unsigned long style = parent != 0 ? WS_CHILD : WS_OVERLAPPEDWINDOW;

    return CreateWindowExA(0, class_name, text_of(length), style, 0, 0, 100, 40, parent, 0,
                           GetModuleHandleA(0), 0);
}

/* One class's five texts against W2's answers, and the text read back where it was kept. */
static int class_right(const char *class_name, void *parent)
{
    int right = 1;

    for (unsigned int index = 0; index < sizeof(lengths) / sizeof(lengths[0]); index++) {
        int length = lengths[index];
        int kept = length <= KEPT_LONG ? length : 0;
        void *hwnd = made(class_name, parent, length);
        TextAnswers seen;

        if (hwnd == 0) {
            return 0;
        }
        seen.create_len = GetWindowTextLengthA(hwnd);
        seen.create_got = GetWindowTextA(hwnd, back, BUFFER_BYTES);
        seen.msg_len = (int) SendMessageA(hwnd, WM_GETTEXTLENGTH, 0, 0);
        SetLastError(0);
        seen.set_ok = SetWindowTextA(hwnd, text_of(length));
        seen.set_len = GetWindowTextLengthA(hwnd);
        right = right && seen.create_len == kept && seen.create_got == (kept < 4465 ? kept : 4465) &&
                seen.msg_len == kept && seen.set_ok == 1 && GetLastError() == 0 &&
                seen.set_len == kept;
        if (kept != 0) {
            right = right && GetWindowTextA(hwnd, back, kept + 1) == kept && same_start(kept);
        }
        DestroyWindow(hwnd);
    }

    return right;
}

/* A count past a word wraps: 70,002 reads 4,465, 65,537 one byte and its terminator. */
static int low_word_right(void *parent)
{
    void *hwnd = made("STATIC", parent, 1000);
    int right;

    if (hwnd == 0) {
        return 0;
    }
    back[0] = 'x';
    back[1] = 'x';
    right = GetWindowTextA(hwnd, back, BUFFER_BYTES) == 1000 && same_start(1000) &&
            GetWindowTextA(hwnd, back, 65537) == 0 && back[0] == '\0' && back[1] == 'b' &&
            GetWindowTextA(hwnd, back, 65536) == 0;
    DestroyWindow(hwnd);

    return right;
}

/*
 * Long texts until the store has no room: that window's text is empty and
 * its making still succeeded; a window gone gives its room back.
 */
static int store_right(void *parent)
{
    void *windows[STORE_TRIES];
    int count = 0;
    int full_at = -1;
    int right;

    for (; count < STORE_TRIES; count++) {
        windows[count] = made("STATIC", parent, KEPT_LONG);
        if (windows[count] == 0) {
            break;
        }
        if (GetWindowTextLengthA(windows[count]) == 0) {
            full_at = count;
            count++;
            break;
        }
    }
    right = full_at > 0;
    if (right) {
        DestroyWindow(windows[0]);
        windows[0] = made("STATIC", parent, KEPT_LONG);
        right = windows[0] != 0 && GetWindowTextLengthA(windows[0]) == KEPT_LONG;
    }
    for (int index = 0; index < count; index++) {
        if (windows[index] != 0) {
            DestroyWindow(windows[index]);
        }
    }

    return right;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    WNDCLASSA window_class;
    void *top;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = top_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "TextTop";
    if (RegisterClassA(&window_class) == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    top = made("TextTop", 0, 10);
    if (top == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    if (class_right("STATIC", top)) {
        checks |= APP_WINDOW_TEXT_STATIC;
    }
    if (class_right("BUTTON", top)) {
        checks |= APP_WINDOW_TEXT_BUTTON;
    }
    if (class_right("TextTop", 0)) {
        checks |= APP_WINDOW_TEXT_TOP;
    }
    if (low_word_right(top)) {
        checks |= APP_WINDOW_TEXT_LOW_WORD;
    }
    if (store_right(top)) {
        checks |= APP_WINDOW_TEXT_STORE;
    }
    DestroyWindow(top);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
