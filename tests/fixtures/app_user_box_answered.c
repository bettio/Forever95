/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Boxes ended by a message that another thread sends them, with nothing else
 * coming to wake their loops: a message box by its button's WM_COMMAND and by
 * WM_CLOSE, one asked for in a language too, and one whose text is UTF-16; a
 * dialog by its procedure, whose answer the sender still gets, and one that
 * its procedure destroys instead.
 */

#include "app_support.h"

#define WM_NULL 0x0000U
#define WM_CLOSE 0x0010U
#define WM_INITDIALOG 0x0110U
#define WM_COMMAND 0x0111U
#define WM_USER 0x0400U
#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define MB_OKCANCEL 0x00000001U
#define IDOK 1
#define DWL_MSGRESULT 0
#define LANGUAGE_GERMAN 0x0407U

/* The box that is put up. */
#define MESSAGE_BOX 0
#define DIALOG 1
#define MESSAGE_BOX_IN_GERMAN 2
#define MESSAGE_BOX_WIDE 3
/* The control a message box says its text in. */
#define TEXT_ID 0xFFFF
#define TEXT_ROOM 16

#define BOX_TITLE "answered"
#define END_IT 7U
#define DESTROY_IT 8U
#define SENDER_ANSWER 0x55L
#define SETTLE_MS 100UL
#define LATE_MS 1500UL
#define WAIT_MS 15000UL

/* A DLGTEMPLATE with no controls, no menu, the dialog class and an empty title. */
typedef struct
{
    unsigned long style;
    unsigned long dwExtendedStyle;
    unsigned short cdit;
    short x;
    short y;
    short cx;
    short cy;
    unsigned short menu;
    unsigned short window_class;
    unsigned short title;
    unsigned short pad;
} Template;

/* What the other thread sends, and what became of it. */
typedef struct
{
    unsigned int message;
    unsigned int wparam;
    void *box;
    long answer;
    int late;
    char text[TEXT_ROOM];
} Sending;

__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpAttributes, unsigned long dwStackSize,
                                                   void *lpStart, void *lpParameter,
                                                   unsigned long dwFlags, unsigned long *lpId);
__declspec(dllimport) __declspec(noreturn) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall DialogBoxIndirectParamA(void *hInstance, const Template *box,
                                                            void *hWndParent, void *lpDialogFunc,
                                                            long dwInitParam);
__declspec(dllimport) int __stdcall EndDialog(void *hDlg, int nResult);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClass, const char *lpWindow);
__declspec(dllimport) unsigned int __stdcall GetDlgItemTextA(void *hDlg, int nIDDlgItem,
                                                             char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText,
                                                const char *lpCaption, unsigned int uType);
__declspec(dllimport) int __stdcall MessageBoxExA(void *hWnd, const char *lpText,
                                                  const char *lpCaption, unsigned int uType,
                                                  unsigned short wLanguageId);
__declspec(dllimport) int __stdcall MessageBoxW(void *hWnd, const unsigned short *lpText,
                                                const unsigned short *lpCaption,
                                                unsigned int uType);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);

static void *output;
static void *over;
static void *volatile dialog;

/*
 * Finds the box, gives its loop the time to go to sleep, and sends it the
 * message. A box still there well after that is woken with a message that
 * does nothing, so that the program can say it was late.
 */
static unsigned long __stdcall send_to_box(void *parameter)
{
    Sending *sending = parameter;
    void *box = 0;

    while (box == 0) {
        Sleep(10);
        box = dialog != 0 ? dialog : FindWindowA(0, BOX_TITLE);
    }
    sending->box = box;
    Sleep(SETTLE_MS);
    (void) GetDlgItemTextA(box, TEXT_ID, sending->text, TEXT_ROOM);
    sending->answer = SendMessageA(box, sending->message, sending->wparam, 0);
    if (WaitForSingleObject(over, LATE_MS) != 0) {
        sending->late = 1;
        PostMessageA(box, WM_NULL, 0, 0);
    }

    return 0;
}

static int __stdcall dialog_procedure(void *box, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    (void) lparam;

    if (message == WM_INITDIALOG) {
        dialog = box;
        return 1;
    }
    if (message == WM_USER && wparam == END_IT) {
        EndDialog(box, (int) wparam);
        SetWindowLongA(box, DWL_MSGRESULT, SENDER_ANSWER);
        return 1;
    }
    if (message == WM_USER && wparam == DESTROY_IT) {
        DestroyWindow(box);
        return 1;
    }

    return 0;
}

static void report(const char *name, const char *what, int right)
{
    app_write_text(output, name);
    app_report(output, what, right ? "yes" : "no");
}

static int same_text(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

/* Runs a box while the other thread sends to it; says what came of both. */
static int run(const char *name, Sending *sending, int kind)
{
    static const Template template = {WS_POPUP | WS_VISIBLE, 0, 0, 20, 20, 100, 50, 0, 0, 0, 0};
    /* A dash that the code page has at 97h, and a letter it has not. */
    static const unsigned short wide_text[] = {'Y', 'e', 's', 0x2014, 0x0416, '?', 0};
    static const unsigned short wide_title[] = {'a', 'n', 's', 'w', 'e', 'r', 'e', 'd', 0};
    unsigned long tid;
    void *thread = CreateThread(0, 0, send_to_box, sending, 0, &tid);
    int answer;

    if (kind == DIALOG) {
        answer = DialogBoxIndirectParamA(GetModuleHandleA(0), &template, 0, dialog_procedure, 0);
    } else if (kind == MESSAGE_BOX_WIDE) {
        answer = MessageBoxW(0, wide_text, wide_title, MB_OKCANCEL);
    } else if (kind == MESSAGE_BOX_IN_GERMAN) {
        answer = MessageBoxExA(0, "Yes?", BOX_TITLE, MB_OKCANCEL, LANGUAGE_GERMAN);
    } else {
        answer = MessageBoxA(0, "Yes?", BOX_TITLE, MB_OKCANCEL);
    }
    SetEvent(over);
    report(name, " sender ended ", WaitForSingleObject(thread, WAIT_MS) == 0);
    CloseHandle(thread);
    report(name, " at once ", sending->late == 0);
    report(name, " box gone ", !IsWindow(sending->box));
    dialog = 0;

    return answer;
}

void mainCRTStartup(void)
{
    static Sending ok = {WM_COMMAND, IDOK, 0, 0, 0, ""};
    static Sending closed = {WM_CLOSE, 0, 0, 0, 0, ""};
    static Sending wide = {WM_COMMAND, IDOK, 0, 0, 0, ""};
    static Sending ended = {WM_USER, END_IT, 0, 0, 0, ""};
    static Sending destroyed = {WM_USER, DESTROY_IT, 0, 0, 0, ""};

    output = GetStdHandle(STD_OUTPUT_HANDLE);
    over = CreateEventA(0, 0, 0, 0);

    report("command:", " answer 1 ", run("command:", &ok, MESSAGE_BOX) == 1);
    report("close:", " answer 2 ", run("close:", &closed, MESSAGE_BOX) == 2);
    /* A Cancel button to close by, so the box's type has come through. */
    report("language:", " answer 2 ", run("language:", &closed, MESSAGE_BOX_IN_GERMAN) == 2);
    report("wide:", " answer 1 ", run("wide:", &wide, MESSAGE_BOX_WIDE) == 1);
    report("wide:", " text ", same_text(wide.text, "Yes\x97??") && same_text(ok.text, "Yes?"));
    report("ended:", " answer 7 ", run("ended:", &ended, DIALOG) == 7);
    report("ended:", " sender told ", ended.answer == SENDER_ANSWER);
    (void) run("destroyed:", &destroyed, DIALOG);

    ExitProcess(0);
}
