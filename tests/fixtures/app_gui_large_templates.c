/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Menus and dialogs from templates longer than a page of memory: from the
 * program's resources, and from memory of its own that ends where the
 * template does, so nothing past it can be read. Then dialogs made inside one
 * another, each while a control of the one before is being made.
 */

#include "app_support.h"

#define MEM_COMMIT 0x1000UL
#define MEM_RESERVE 0x2000UL
#define PAGE_NOACCESS 0x01UL
#define PAGE_READWRITE 0x04UL
#define MF_BYPOSITION 0x0400U
#define MF_END 0x0080U
#define WM_CREATE 0x0001U
#define WS_CHILD 0x40000000UL

/* Readable memory, and the page after it that is not. */
#define ROOM 0x4000UL
#define PAGE 0x1000UL

#define ROWS 120
#define NESTED 6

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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) void *__stdcall LoadMenuA(void *hInstance, const char *lpMenuName);
__declspec(dllimport) void *__stdcall LoadMenuIndirectA(const void *lpMenuTemplate);
__declspec(dllimport) int __stdcall DestroyMenu(void *hMenu);
__declspec(dllimport) int __stdcall GetMenuItemCount(void *hMenu);
__declspec(dllimport) unsigned int __stdcall GetMenuItemID(void *hMenu, int nPos);
__declspec(dllimport) int __stdcall GetMenuStringA(void *hMenu, unsigned int uIDItem,
                                                   char *lpString, int nMaxCount,
                                                   unsigned int uFlag);
__declspec(dllimport) void *__stdcall CreateDialogParamA(void *hInstance,
                                                         const char *lpTemplateName,
                                                         void *hWndParent, void *lpDialogFunc,
                                                         long dwInitParam);
__declspec(dllimport) void *__stdcall CreateDialogIndirectParamA(void *hInstance,
                                                                 const void *lpTemplate,
                                                                 void *hWndParent,
                                                                 void *lpDialogFunc,
                                                                 long dwInitParam);
__declspec(dllimport) unsigned int __stdcall GetDlgItemTextA(void *hDlg, int nIDDlgItem,
                                                             char *lpString, int nMaxCount);

static void *self;
static char line[256];
static unsigned long used;

static unsigned short words[ROOM / 2];
static unsigned long count;

static unsigned short nest[64];
static void *nested[NESTED];
static int depth;

static void put(const char *text)
{
    while (*text != '\0' && used < sizeof(line) - 1) {
        line[used++] = *text++;
    }
    line[used] = '\0';
}

static void put_number(unsigned long value)
{
    char digits[11];
    unsigned long at = sizeof(digits) - 1;

    digits[at] = '\0';
    do {
        digits[--at] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    put(digits + at);
}

static void show(void)
{
    unsigned long written;

    put("\r\n");
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, used, &written, 0);
    used = 0;
}

static void word(unsigned long value)
{
    words[count++] = (unsigned short) value;
}

static void dword(unsigned long value)
{
    word(value & 0xFFFFUL);
    word(value >> 16);
}

static void text(const char *characters)
{
    while (*characters != '\0') {
        word((unsigned char) *characters++);
    }
    word(0);
}

static void row_text(unsigned long row)
{
    static char name[] = "Row 000, in the program's memory";

    name[4] = (char) ('0' + row / 100);
    name[5] = (char) ('0' + row / 10 % 10);
    name[6] = (char) ('0' + row % 10);
    text(name);
}

/* The template written so far, moved to end where readable memory does. */
static void *at_the_end(void)
{
    char *room = VirtualAlloc(0, ROOM + PAGE, MEM_RESERVE, PAGE_NOACCESS);
    unsigned short *to;
    unsigned long i;

    if (room == 0 || VirtualAlloc(room, ROOM, MEM_COMMIT, PAGE_READWRITE) == 0) {
        return 0;
    }
    to = (unsigned short *) (room + ROOM) - count;
    for (i = 0; i < count; i++) {
        to[i] = words[i];
    }

    return to;
}

static void show_menu(const char *label, void *menu)
{
    char last[128];
    int items = menu != 0 ? GetMenuItemCount(menu) : 0;

    last[0] = '\0';
    if (items > 0) {
        GetMenuStringA(menu, (unsigned int) (items - 1), last, sizeof(last), MF_BYPOSITION);
    }
    put(label);
    put_number((unsigned long) items);
    put(" items, last ");
    put_number(items > 0 ? GetMenuItemID(menu, items - 1) : 0);
    put(" ");
    put(last);
    show();
    if (menu != 0) {
        DestroyMenu(menu);
    }
}

static void show_dialog(const char *label, void *dialog, int last_id)
{
    char last[128];

    last[0] = '\0';
    if (dialog != 0) {
        GetDlgItemTextA(dialog, last_id, last, sizeof(last));
    }
    put(label);
    put(dialog != 0 ? "made, last " : "none ");
    put(last);
    show();
    if (dialog != 0) {
        DestroyWindow(dialog);
    }
}

static int __stdcall dialog_proc(void *dialog, unsigned int message, unsigned int wParam,
                                 long lParam)
{
    (void) dialog;
    (void) message;
    (void) wParam;
    (void) lParam;

    return 0;
}

/* The next dialog, made before the control that makes it is there. */
static long __stdcall nest_proc(void *window, unsigned int message, unsigned int wParam,
                                long lParam)
{
    if (message == WM_CREATE && depth < NESTED) {
        int level = depth++;

        nested[level] = CreateDialogIndirectParamA(self, nest, 0, dialog_proc, 0);
    }

    return DefWindowProcA(window, message, wParam, lParam);
}

static void menu_in_memory(void)
{
    unsigned long row;

    count = 0;
    word(0);
    word(0);
    for (row = 1; row <= ROWS; row++) {
        word(row == ROWS ? MF_END : 0);
        word(300 + row);
        row_text(row);
    }
    show_menu("menu in memory: ", LoadMenuIndirectA(at_the_end()));
}

static void dialog_header(unsigned long controls)
{
    count = 0;
    dword(0x80C80000UL);
    dword(0);
    word(controls);
    word(0);
    word(0);
    word(200);
    word(100);
    word(0);
    word(0);
    text("In memory");
}

static void label(unsigned long row)
{
    if (count % 2 != 0) {
        word(0);
    }
    dword(WS_CHILD);
    dword(0);
    word(4);
    word(4);
    word(100);
    word(8);
    word(400 + row);
    word(0xFFFFUL);
    word(0x0082UL);
    row_text(row);
    word(0);
}

static void dialog_in_memory(void)
{
    unsigned long row;

    dialog_header(ROWS);
    for (row = 1; row <= ROWS; row++) {
        label(row);
    }
    if (count % 2 != 0) {
        word(0);
    }
    show_dialog("dialog in memory: ",
                CreateDialogIndirectParamA(self, at_the_end(), 0, dialog_proc, 0), 400 + ROWS);
}

static void dialogs_inside(void)
{
    static WNDCLASSA window_class;
    void *first;
    unsigned long i;
    int made = 0;

    window_class.lpfnWndProc = (void *) nest_proc;
    window_class.hInstance = self;
    window_class.lpszClassName = "NEST";
    RegisterClassA(&window_class);

    dialog_header(1);
    if (count % 2 != 0) {
        word(0);
    }
    dword(WS_CHILD);
    dword(0);
    word(0);
    word(0);
    word(10);
    word(10);
    word(1);
    text("NEST");
    word(0);
    word(0);
    for (i = 0; i < count && i < sizeof(nest) / sizeof(nest[0]); i++) {
        nest[i] = words[i];
    }

    first = CreateDialogIndirectParamA(self, nest, 0, dialog_proc, 0);
    for (i = 0; i < NESTED; i++) {
        made += nested[i] != 0;
    }
    put("dialogs inside one another: ");
    put_number((unsigned long) (made + (first != 0)));
    show();
    for (i = 0; i < NESTED; i++) {
        if (nested[i] != 0) {
            DestroyWindow(nested[i]);
        }
    }
    if (first != 0) {
        DestroyWindow(first);
    }
}

void mainCRTStartup(void)
{
    self = GetModuleHandleA(0);

    show_menu("menu resource: ", LoadMenuA(self, "LARGE"));
    show_dialog("dialog resource: ", CreateDialogParamA(self, "LARGE", 0, dialog_proc, 0), 224);
    menu_in_memory();
    dialog_in_memory();
    dialogs_inside();

    ExitProcess(0);
}
