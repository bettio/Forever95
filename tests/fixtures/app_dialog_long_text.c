/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A dialog template's texts as long as an installer's (ADR-284): statics of
 * 196, 243 and 120 characters, the lengths of the Acrobat installer's
 * paragraphs that were cut to 127, and one of 600, past what a creation's
 * payload holds beside its class's name; and a title of 200. Each is read
 * back whole. Then the same template with a WH_CBT hook, which is handed
 * every name whole, the 600 one in a block of the program's global memory
 * that is gone once the dialog is made, and the class's name where the
 * payload put it. It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    void *lpcs;
    void *hwndInsertAfter;
} CBT_CREATEWNDA;

typedef struct
{
    void *lpCreateParams;
    void *hInstance;
    void *hMenu;
    void *hwndParent;
    int cy;
    int cx;
    int y;
    int x;
    long style;
    const char *lpszName;
    const char *lpszClass;
    unsigned long dwExStyle;
} CREATESTRUCTA;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) void *__stdcall GlobalHandle(const void *pMem);
__declspec(dllimport) void *__stdcall CreateDialogIndirectParamA(void *hInstance,
                                                                 const void *lpTemplate,
                                                                 void *hWndParent,
                                                                 void *lpDialogFunc,
                                                                 long dwInitParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetDlgItemTextA(void *hDlg, int nIDDlgItem, char *lpString,
                                                    int nMaxCount);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) void *__stdcall SetWindowsHookExA(int idHook, void *lpfn, void *hMod,
                                                        unsigned long dwThreadId);
__declspec(dllimport) int __stdcall UnhookWindowsHookEx(void *hhk);
__declspec(dllimport) long __stdcall CallNextHookEx(void *hhk, int nCode, unsigned int wParam,
                                                    long lParam);

#define WH_CBT 5
#define HCBT_CREATEWND 3
#define WS_POPUP 0x80000000UL
#define WS_CAPTION 0x00C00000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define SS_LEFT 0x0000UL
#define STATIC_CLASS 0x0082
#define TITLE_LENGTH 200
#define ITEMS 4
#define TEMPLATE_WORDS 4096

static const int lengths[ITEMS] = {196, 243, 120, 600};

/* A template starts on a DWORD. */
static unsigned short template_words[TEMPLATE_WORDS] __attribute__((aligned(4)));
static char back[1024];
static void *hook;
static int names_seen;
static int names_whole;
static const char *long_name;
static int long_name_in_block;
static int classes_right = 1;

/* The character at @p at of a text @p length long, the same on both sides. */
static char character(int length, int at)
{
    return (char) ('A' + (at + length) % 26);
}

static int whole(const char *text, int length)
{
    for (int at = 0; at < length; at++) {
        if (text[at] != character(length, at)) {
            return 0;
        }
    }

    return text[length] == '\0';
}

static unsigned int put_text(unsigned int at, int length)
{
    for (int index = 0; index < length; index++) {
        template_words[at++] = (unsigned short) character(length, index);
    }
    template_words[at++] = 0;

    return at;
}

static unsigned int put_dword(unsigned int at, unsigned long value)
{
    template_words[at++] = (unsigned short) (value & 0xFFFF);
    template_words[at++] = (unsigned short) (value >> 16);

    return at;
}

/* A DLGTEMPLATE with a title, and its four statics, each on a DWORD. */
static void build_template(void)
{
    unsigned int at = 0;

    at = put_dword(at, WS_POPUP | WS_CAPTION);
    at = put_dword(at, 0);
    template_words[at++] = ITEMS;
    template_words[at++] = 0;
    template_words[at++] = 0;
    template_words[at++] = 300;
    template_words[at++] = 200;
    template_words[at++] = 0;
    template_words[at++] = 0;
    at = put_text(at, TITLE_LENGTH);
    for (int item = 0; item < ITEMS; item++) {
        at = (at + 1U) & ~1U;
        at = put_dword(at, WS_CHILD | WS_VISIBLE | SS_LEFT);
        at = put_dword(at, 0);
        template_words[at++] = 4;
        template_words[at++] = (unsigned short) (4 + item * 40);
        template_words[at++] = 290;
        template_words[at++] = 36;
        template_words[at++] = (unsigned short) (100 + item);
        template_words[at++] = 0xFFFF;
        template_words[at++] = STATIC_CLASS;
        at = put_text(at, lengths[item]);
        template_words[at++] = 0;
    }
}

static int same_class(const char *name)
{
    const char *want = "STATIC";
    int at = 0;

    for (; want[at] != '\0'; at++) {
        char c = name[at] >= 'a' && name[at] <= 'z' ? (char) (name[at] - 'a' + 'A') : name[at];

        if (c != want[at]) {
            return 0;
        }
    }

    return name[at] == '\0';
}

static long __stdcall cbt_proc(int code, unsigned int wparam, long lparam)
{
    if (code == HCBT_CREATEWND) {
        const CBT_CREATEWNDA *created = (const CBT_CREATEWNDA *) lparam;
        const CREATESTRUCTA *create = (const CREATESTRUCTA *) created->lpcs;
        int item = names_seen - 1;

        /* The dialog itself comes first, then its items in order. */
        if (names_seen == 0) {
            names_whole = whole(create->lpszName, TITLE_LENGTH);
        } else if (item < ITEMS) {
            names_whole = names_whole && whole(create->lpszName, lengths[item]);
            classes_right = classes_right && same_class(create->lpszClass);
            if (lengths[item] == 600) {
                long_name = create->lpszName;
                long_name_in_block = GlobalHandle(long_name) != 0;
            }
        }
        names_seen++;
    }

    return CallNextHookEx(hook, code, wparam, lparam);
}

static int texts_whole(void *dialog)
{
    int right = GetWindowTextA(dialog, back, sizeof(back)) == TITLE_LENGTH &&
                whole(back, TITLE_LENGTH);

    for (int item = 0; item < ITEMS - 1; item++) {
        right = right && GetDlgItemTextA(dialog, 100 + item, back, sizeof(back)) == lengths[item] &&
                whole(back, lengths[item]);
    }

    return right;
}

static int long_item_whole(void *dialog)
{
    return GetDlgItemTextA(dialog, 100 + ITEMS - 1, back, sizeof(back)) == lengths[ITEMS - 1] &&
           whole(back, lengths[ITEMS - 1]);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *instance = GetModuleHandleA(0);
    void *dialog;

    build_template();
    dialog = CreateDialogIndirectParamA(instance, template_words, 0, 0, 0);
    if (dialog == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    if (texts_whole(dialog)) {
        checks |= APP_DIALOG_LONG_TEXTS;
    }
    if (long_item_whole(dialog)) {
        checks |= APP_DIALOG_LONG_PAST_PAYLOAD;
    }
    DestroyWindow(dialog);

    hook = SetWindowsHookExA(WH_CBT, (void *) cbt_proc, 0, GetCurrentThreadId());
    dialog = hook != 0 ? CreateDialogIndirectParamA(instance, template_words, 0, 0, 0) : 0;
    if (hook != 0) {
        UnhookWindowsHookEx(hook);
    }
    if (dialog != 0 && names_seen == ITEMS + 1 && names_whole && classes_right &&
        texts_whole(dialog) && long_item_whole(dialog)) {
        checks |= APP_DIALOG_LONG_HOOKED;
    }
    if (long_name != 0 && long_name_in_block && GlobalHandle(long_name) == 0) {
        checks |= APP_DIALOG_LONG_BLOCK_FREED;
    }
    if (dialog != 0) {
        DestroyWindow(dialog);
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
