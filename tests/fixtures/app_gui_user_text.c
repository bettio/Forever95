/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * USER32's calls MFC's DLLs import for text and tables: CharLowerBuffA,
 * OemToCharA, GetTabbedTextExtentA and CopyAcceleratorTableA; and
 * CreateAcceleratorTableA, which W16HOST makes a 16-bit program's tables with.
 * It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned char fVirt;
    unsigned char padding;
    unsigned short key;
    unsigned short cmd;
} ACCEL;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall CharLowerBuffA(char *lpsz, unsigned long cchLength);
__declspec(dllimport) int __stdcall OemToCharA(const char *lpszSrc, char *lpszDst);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetTabbedTextExtentA(void *hDC, const char *lpString,
                                                                   int nCount, int nTabPositions,
                                                                   const int *lpnTabStopPositions);
__declspec(dllimport) long __stdcall TabbedTextOutA(void *hDC, int X, int Y, const char *lpString,
                                                    int nCount, int nTabPositions,
                                                    const int *lpnTabStopPositions,
                                                    int nTabOrigin);
__declspec(dllimport) void *__stdcall LoadAcceleratorsA(void *hInstance, const char *lpTableName);
__declspec(dllimport) int __stdcall CopyAcceleratorTableA(void *hAccelSrc, ACCEL *lpAccelDst,
                                                          int cAccelEntries);
__declspec(dllimport) void *__stdcall CreateAcceleratorTableA(const ACCEL *lpaccl, int cEntries);

#define FVIRTKEY 0x01
#define FSHIFT 0x04
#define FCONTROL 0x08
#define FALT 0x10

static unsigned long checks;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* Exactly the count, each byte to its small letter, 1252's pairs at 0xC0 and 0x8A included. */
static int lower_buff_right(void)
{
    static char text[] = {'A', 'b', (char) 0xC0, (char) 0x8A, 'Z', 0};
    unsigned long done;

    CALL(done = CharLowerBuffA(text, 4));

    return done == 4 && text[0] == 'a' && text[1] == 'b' && (unsigned char) text[2] == 0xE0 &&
           (unsigned char) text[3] == 0x9A && text[4] == 'Z';
}

/* 437's e acute and pound to 1252's, ASCII as it is; NULL is FALSE. */
static int oem_to_char_right(void)
{
    static const char oem[] = {'A', (char) 0x82, (char) 0x9C, 0};
    char ansi[8];
    int converted;
    int refused;

    app_fill(ansi, 0x55, sizeof(ansi));
    CALL(converted = OemToCharA(oem, ansi));
    CALL(refused = OemToCharA(0, ansi));

    return converted && !refused && ansi[0] == 'A' && (unsigned char) ansi[1] == 0xE9 &&
           (unsigned char) ansi[2] == 0xA3 && ansi[3] == 0;
}

/* The extent TabbedTextOutA answers, from the origin, with nothing drawn. */
static int tabbed_extent_right(void)
{
    void *dc;
    unsigned long extent;
    long drawn;

    CALL(dc = GetDC(0));
    CALL(extent = GetTabbedTextExtentA(dc, "ab\tc", 4, 0, 0));
    CALL(drawn = TabbedTextOutA(dc, 0, 0, "ab\tc", 4, 0, 0, 0));
    CALL(ReleaseDC(0, dc));

    return extent != 0 && extent == (unsigned long) drawn && (extent & 0xFFFF) > 0;
}

/*
 * How many entries, then as many as fit, each as the resource has it but
 * for the end mark (0x80) on the last, which a copy leaves out
 * (PROVISIONAL: Q100USR).
 */
static int copy_table_right(void)
{
    ACCEL entries[4];
    ACCEL whole[3];
    void *table;
    int count;
    int copied;
    int all;
    int none;

    app_fill(entries, 0x55, sizeof(entries));
    CALL(table = LoadAcceleratorsA(GetModuleHandleA(0), "KEYS"));
    CALL(count = CopyAcceleratorTableA(table, 0, 0));
    CALL(copied = CopyAcceleratorTableA(table, entries, 2));
    CALL(none = CopyAcceleratorTableA((void *) 0x1234, entries, 2));
    CALL(all = CopyAcceleratorTableA(table, whole, 3));

    return table != 0 && count == 3 && copied == 2 && none == 0 && all == 3 &&
           (whole[2].fVirt & 0x80) == 0 && whole[2].cmd != 0 &&
           entries[0].fVirt == FVIRTKEY && entries[0].key == 0x74 && entries[0].cmd == 101 &&
           entries[1].key == 'x' && (entries[1].fVirt & FALT) != 0 && entries[1].cmd == 103 &&
           entries[2].key == 0x5555;
}

/*
 * A table made from two ACCELs holds them as they were given, the mark of
 * the last left out of what is copied back; none is made of no entries.
 */
static int create_table_right(void)
{
    static const ACCEL given[2] = {
        {FVIRTKEY | FCONTROL | FSHIFT, 0, 'S', 201},
        {FALT, 0, 'q', 202},
    };
    ACCEL back[2];
    void *table;
    void *empty;
    int count;
    int copied;

    app_fill(back, 0x55, sizeof(back));
    CALL(table = CreateAcceleratorTableA(given, 2));
    CALL(empty = CreateAcceleratorTableA(given, 0));
    CALL(count = CopyAcceleratorTableA(table, 0, 0));
    CALL(copied = CopyAcceleratorTableA(table, back, 2));

    return table != 0 && empty == 0 && count == 2 && copied == 2 &&
           back[0].fVirt == (FVIRTKEY | FCONTROL | FSHIFT) && back[0].key == 'S' &&
           back[0].cmd == 201 && back[1].fVirt == FALT && back[1].key == 'q' && back[1].cmd == 202;
}

void mainCRTStartup(void)
{
    if (lower_buff_right()) {
        checks |= APP_GUI_UTEXT_LOWER_BUFF;
    }
    if (oem_to_char_right()) {
        checks |= APP_GUI_UTEXT_OEM_TO_CHAR;
    }
    if (tabbed_extent_right()) {
        checks |= APP_GUI_UTEXT_TABBED_EXTENT;
    }
    if (copy_table_right()) {
        checks |= APP_GUI_UTEXT_COPY_TABLE;
    }
    if (create_table_right()) {
        checks |= APP_GUI_UTEXT_CREATE_TABLE;
    }
    if (stack_balanced) {
        checks |= APP_GUI_UTEXT_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
