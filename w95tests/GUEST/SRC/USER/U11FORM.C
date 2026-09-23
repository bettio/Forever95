/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime, so it neither calls the CRT nor uses any
 * construct that makes the compiler emit a runtime helper.
 */

/*
 * A small form, as a Windows 95 program of its day would make one without a
 * dialog template: a window with a caption and a close box on the button
 * face colour, a line of text, a labelled text box, a line for the answer,
 * and OK and Cancel buttons, OK the default. The message loop hands every
 * message to IsDialogMessageA first, so Tab moves between the text box and
 * the buttons, Enter presses OK and Escape presses Cancel.
 *
 * OK greets the name typed ("Hello, <name>!") or asks for one; Cancel, like
 * the close box, ends the program, which exits 0.
 *
 * With /auto it types nothing: it sets the text box to "World", presses OK
 * itself, checks the greeting and closes.
 */

#include "RAWTEST.H"

#define U11_EDIT_ID 100
#define U11_ANSWER_ID 301
#define U11_TIMER 1
#define U11_TIMER_MS 200
#define U11_NAME_SIZE 64
#define U11_ANSWER_SIZE 96

/* Newer than the VC++ 2.0 headers, or spelled here to be sure. */
#define U11_WS_EX_CLIENTEDGE 0x00000200L
#define U11_BS_DEFPUSHBUTTON 0x00000001L

static HWND u11_window;
static HWND u11_edit;
static HWND u11_answer;
static int u11_auto;
static int u11_greeted;
static char u11_final[U11_ANSWER_SIZE];

static int u11_has_auto(void)
{
    const char *line = GetCommandLineA();
    const char *word = "/auto";
    int index;

    for (; *line != '\0'; line++) {
        for (index = 0; word[index] != '\0' && line[index] == word[index]; index++) {
        }
        if (word[index] == '\0') {
            return 1;
        }
    }
    return 0;
}

static int u11_append(char *text, int length, int size, const char *more)
{
    while (*more != '\0' && length < size - 1) {
        text[length++] = *more++;
    }
    text[length] = '\0';
    return length;
}

static int u11_same(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

/* OK: greet the name in the text box, or ask for one. */
static void u11_ok(void)
{
    char name[U11_NAME_SIZE];
    char answer[U11_ANSWER_SIZE];
    int length = 0;

    name[0] = '\0';
    GetWindowTextA(u11_edit, name, sizeof(name));
    answer[0] = '\0';
    if (name[0] == '\0') {
        length = u11_append(answer, length, sizeof(answer), "Please type your name first.");
    } else {
        length = u11_append(answer, length, sizeof(answer), "Hello, ");
        length = u11_append(answer, length, sizeof(answer), name);
        length = u11_append(answer, length, sizeof(answer), "!");
    }
    SetWindowTextA(u11_answer, answer);
    u11_greeted = 1;
}

static HWND u11_child(DWORD ex_style, const char *class_name, const char *text, DWORD style,
                      int x, int y, int width, int height, int id)
{
    return CreateWindowExA(ex_style, class_name, text, WS_CHILD | WS_VISIBLE | style, x, y, width,
                           height, u11_window, (HMENU) id, GetModuleHandleA(NULL), NULL);
}

static void u11_create_children(void)
{
    u11_child(0, "STATIC", "Welcome to Forever95.", 0, 12, 12, 300, 16, 300);
    u11_child(0, "STATIC", "Your name:", 0, 12, 44, 84, 16, 302);
    u11_edit = u11_child(U11_WS_EX_CLIENTEDGE, "EDIT", "", WS_TABSTOP, 100, 40, 216, 24,
                         U11_EDIT_ID);
    u11_answer = u11_child(0, "STATIC", "", 0, 12, 76, 304, 16, U11_ANSWER_ID);
    u11_child(0, "BUTTON", "OK", WS_TABSTOP | U11_BS_DEFPUSHBUTTON, 150, 106, 80, 24, IDOK);
    u11_child(0, "BUTTON", "Cancel", WS_TABSTOP | BS_PUSHBUTTON, 236, 106, 80, 24, IDCANCEL);
}

static LRESULT CALLBACK u11_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
        case WM_CREATE:
            u11_window = window;
            u11_create_children();
            return 0;

        case WM_COMMAND:
            if (LOWORD(wparam) == IDOK) {
                u11_ok();
            } else if (LOWORD(wparam) == IDCANCEL) {
                DestroyWindow(window);
            }
            return 0;

        case WM_TIMER:
            if (wparam == U11_TIMER) {
                KillTimer(window, U11_TIMER);
                GetWindowTextA(u11_answer, u11_final, sizeof(u11_final));
                DestroyWindow(window);
            }
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

void w95t_entry(void)
{
    WNDCLASSA window_class;
    MSG message;

    u11_auto = u11_has_auto();
    window_class.style = 0;
    window_class.lpfnWndProc = u11_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(NULL);
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_U11";
    if (RegisterClassA(&window_class) == 0) {
        ExitProcess(1);
    }

    if (CreateWindowExA(0, "W95T_U11", "Forever95", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, 150,
                        155, 340, 170, NULL, NULL, GetModuleHandleA(NULL), NULL) == NULL) {
        ExitProcess(1);
    }
    ShowWindow(u11_window, SW_SHOW);
    UpdateWindow(u11_window);
    SetFocus(u11_edit);

    if (u11_auto) {
        SetWindowTextA(u11_edit, "World");
        PostMessageA(u11_window, WM_COMMAND, IDOK, 0);
        SetTimer(u11_window, U11_TIMER, U11_TIMER_MS, NULL);
    }

    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        if (IsDialogMessageA(u11_window, &message)) {
            continue;
        }
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }

    if (u11_auto) {
        rawtest_begin("U11FORM");
        rawtest_check(u11_greeted, "ok_pressed");
        rawtest_check(u11_same(u11_final, "Hello, World!"), "greeted");
        rawtest_finish();
    }
    ExitProcess(0);
}
