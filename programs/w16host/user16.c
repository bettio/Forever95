/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* USER's entries that need no 16-bit code called back. */

#include "w16_handlers.h"

/* InitApp(hInstance): the task's queue is its thread's, already there (W1: 1). */
cpu_next_t u16_InitApp(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_ax(regs, 1);

    return CpuGoOn;
}

/*
 * GetFreeSystemResources(fuSysResource): how much is free, in hundredths, of
 * USER's and GDI's heaps together (0), GDI's (1) and USER's (2), 64 KB each on
 * Windows 95. There are none such here to fill, so a program hears what
 * Windows 95 was seen to answer at rest, whatever it makes (gui.w16_amounts
 * holds that each is over 90).
 */
cpu_next_t u16_GetFreeSystemResources(W16Host *host, GuestRegs *regs)
{
    static const uint8_t at_rest[] = {98, 99, 98};
    uint16_t kind = w16_arg16(host, regs, 0);

    w16_set_ax(regs, kind < sizeof(at_rest) ? at_rest[kind] : 0U);

    return CpuGoOn;
}

#define SEGMENT_SIZE 0x10000UL

/* The character a far pointer names; false where it names nothing. */
static bool character_at(W16Host *host, uint32_t far, uint8_t *c)
{
    return cpu_read(host->vm, (uint16_t) (far >> 16), far & 0xFFFFU, c, 1);
}

/* AnsiNext(lpchCurrentChar): the one after, or the text's end; 0 where the pointer names nothing.
 */
cpu_next_t u16_AnsiNext(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint8_t c;

    if (!character_at(host, far, &c)) {
        far = 0;
    } else if (c != 0) {
        far = (far & 0xFFFF0000U) | ((far + 1U) & 0xFFFFU);
    }
    w16_set_dx_ax(regs, far);

    return CpuGoOn;
}

/*
 * AnsiPrev(lpchStart, lpchCurrentChar): the one before, within the segment,
 * unless the two are one and the same. The start is not looked at otherwise:
 * a program may name one that lies behind (run.w16_charstep). 0 where either
 * names nothing.
 */
cpu_next_t u16_AnsiPrev(W16Host *host, GuestRegs *regs)
{
    uint32_t start = w16_arg32(host, regs, 4);
    uint32_t current = w16_arg32(host, regs, 0);
    uint8_t c;

    if (!character_at(host, start, &c) || !character_at(host, current, &c)) {
        current = 0;
    } else if (current != start) {
        current = (current & 0xFFFF0000U) | ((current - 1U) & 0xFFFFU);
    }
    w16_set_dx_ax(regs, current);

    return CpuGoOn;
}

/* @p count bytes at @p far in place, to capitals or small letters, in pieces. */
static void change_case(W16Host *host, uint32_t far, uint32_t count, bool upper)
{
    uint8_t piece[256];

    while (count != 0) {
        uint32_t size = count < sizeof(piece) ? count : sizeof(piece);

        if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & 0xFFFFU, piece, size)) {
            return;
        }
        host->os->change_case(host->os_context, piece, size, upper);
        (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & 0xFFFFU, piece, size);
        far += size;
        count -= size;
    }
}

/* AnsiUpper and AnsiLower (lpString): a character, with a selector of 0, or a string in place. */
static cpu_next_t ansi_case(W16Host *host, GuestRegs *regs, bool upper)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint32_t length = 0;

    if ((far >> 16) == 0) {
        uint8_t c = (uint8_t) far;

        host->os->change_case(host->os_context, &c, 1, upper);
        w16_set_dx_ax(regs, c);
        return CpuGoOn;
    }
    if (cpu_string_at(host->vm, (uint16_t) (far >> 16), far & 0xFFFFU, &length) != NULL) {
        change_case(host, far, length, upper);
    }
    w16_set_dx_ax(regs, far);

    return CpuGoOn;
}

cpu_next_t u16_AnsiUpper(W16Host *host, GuestRegs *regs)
{
    return ansi_case(host, regs, true);
}

cpu_next_t u16_AnsiLower(W16Host *host, GuestRegs *regs)
{
    return ansi_case(host, regs, false);
}

/* AnsiUpperBuff and AnsiLowerBuff (lpString, cbString): the bytes, 0 for 64 KiB. */
static cpu_next_t ansi_case_buffer(W16Host *host, GuestRegs *regs, bool upper)
{
    uint16_t count = w16_arg16(host, regs, 0);

    change_case(host, w16_arg32(host, regs, 2), count != 0 ? count : SEGMENT_SIZE, upper);
    w16_set_ax(regs, count);

    return CpuGoOn;
}

cpu_next_t u16_AnsiUpperBuff(W16Host *host, GuestRegs *regs)
{
    return ansi_case_buffer(host, regs, true);
}

cpu_next_t u16_AnsiLowerBuff(W16Host *host, GuestRegs *regs)
{
    return ansi_case_buffer(host, regs, false);
}

#define MULTIPLICATION_SIGN 0xD7U
#define SHARP_S 0xDFU
#define FIRST_SMALL_ACCENTED 0xE0U
#define LAST_BEFORE_ACCENTED 0xBFU
#define SMALL_FROM_CAPITAL 0x20U
#define PLACE_OF_DIGITS 0x1000U
#define PLACE_OF_LETTERS 0x2000U

/*
 * Where a character stands in the order of USER's lstrcmp, the U.S. one: what
 * is neither a digit nor a letter from A to Z by its code, then the digits,
 * then the letters. A small letter shares its capital's place, an accented
 * one too, whose codes lie 20h apart like the others'. The two signs among
 * the accented capitals stand before them all, so the two among the small
 * ones have those places to themselves.
 */
static uint32_t place_of(uint8_t c, bool *small_out)
{
    *small_out = (c >= 'a' && c <= 'z') || c >= FIRST_SMALL_ACCENTED;

    uint32_t capital = *small_out ? c - SMALL_FROM_CAPITAL : c;

    if (c == MULTIPLICATION_SIGN || c == SHARP_S) {
        return LAST_BEFORE_ACCENTED * 4U + (c == SHARP_S ? 2U : 1U);
    }
    if (c >= '0' && c <= '9') {
        return PLACE_OF_DIGITS + c;
    }

    return capital >= 'A' && capital <= 'Z' ? PLACE_OF_LETTERS + capital : capital * 4U;
}

/* -1, 0 or 1. Case only parts what is the same without it: the first that differs in it decides. */
static int32_t in_order(const char *a, const char *b, bool ignore_case)
{
    int32_t by_case = 0;

    for (;; a++, b++) {
        bool a_small;
        bool b_small;
        uint32_t a_place = place_of((uint8_t) *a, &a_small);
        uint32_t b_place = place_of((uint8_t) *b, &b_small);

        if (a_place != b_place) {
            return a_place < b_place ? -1 : 1;
        }
        if (*a == '\0') {
            return ignore_case ? 0 : by_case;
        }
        if (by_case == 0 && a_small != b_small) {
            by_case = a_small ? 1 : -1;
        }
    }
}

/*
 * lstrcmp and lstrcmpi (lpszString1, lpszString2), in USER's own order, which
 * is not KERNEL32's (run.w16_compare). A string that is not there equals any.
 */
static cpu_next_t compare(W16Host *host, GuestRegs *regs, bool ignore_case)
{
    uint32_t a = w16_arg32(host, regs, 4);
    uint32_t b = w16_arg32(host, regs, 0);
    uint32_t length = 0;
    const char *first = cpu_string_at(host->vm, (uint16_t) (a >> 16), a & 0xFFFFU, &length);
    const char *second = cpu_string_at(host->vm, (uint16_t) (b >> 16), b & 0xFFFFU, &length);
    int32_t answer = first != NULL && second != NULL ? in_order(first, second, ignore_case) : 0;

    w16_set_ax(regs, (uint16_t) answer);

    return CpuGoOn;
}

cpu_next_t u16_lstrcmp(W16Host *host, GuestRegs *regs)
{
    return compare(host, regs, false);
}

cpu_next_t u16_lstrcmpi(W16Host *host, GuestRegs *regs)
{
    return compare(host, regs, true);
}

/* GetSystemMetrics' indexes that go by the program's mark, and the mark of Windows 95's own. */
#define SM_CXVSCROLL 2
#define SM_CYHSCROLL 3
#define SM_CYCAPTION 4
#define SM_CXDLGFRAME 7
#define SM_CYDLGFRAME 8
#define SM_CYMENU 15
#define SM_CYFULLSCREEN 17
#define SM_CYVSCROLL 20
#define SM_CXHSCROLL 21
#define WINDOWS_40 0x0400U

/*
 * What a program marked for a Windows before 4.0 is told besides: it reckons
 * scroll bars and a caption with a border of theirs, a dialog's frame and a
 * menu's bar without one, and so the full screen a row lower (run.w16_metrics).
 */
static int32_t old_metric(int32_t index)
{
    switch (index) {
    case SM_CXVSCROLL:
    case SM_CYHSCROLL:
    case SM_CYCAPTION:
    case SM_CYVSCROLL:
    case SM_CXHSCROLL:
        return 1;
    case SM_CXDLGFRAME:
    case SM_CYDLGFRAME:
    case SM_CYMENU:
    case SM_CYFULLSCREEN:
        return -1;
    default:
        return 0;
    }
}

/* GetSystemMetrics(nIndex). */
cpu_next_t u16_GetSystemMetrics(W16Host *host, GuestRegs *regs)
{
    int32_t index = (int16_t) w16_arg16(host, regs, 0);
    int32_t metric = host->os->system_metric(host->os_context, index);

    if (host->ne->expected_version < WINDOWS_40) {
        metric += old_metric(index);
    }
    w16_set_ax(regs, (uint16_t) metric);

    return CpuGoOn;
}

cpu_next_t u16_GetTickCount(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, host->os->tick_count(host->os_context));

    return CpuGoOn;
}

/* GetCurrentTime(): GetTickCount by its older name, which Windows 95's USER still exports. */
cpu_next_t u16_GetCurrentTime(W16Host *host, GuestRegs *regs)
{
    return u16_GetTickCount(host, regs);
}

/* RegisterWindowMessage(lpString): the system's one table of them, its case ignored (W2). */
cpu_next_t u16_RegisterWindowMessage(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint32_t length = 0;
    const char *name = cpu_string_at(host->vm, (uint16_t) (far >> 16), far & 0xFFFFU, &length);

    w16_set_ax(regs, name != NULL ? host->os->register_message(host->os_context, name) : 0U);

    return CpuGoOn;
}

#define RT_STRING 6U
#define STRINGS_A_BLOCK 16U

/* MessageBox(hWndParent, lpText, lpCaption, wType): USER32's box, owned by no window yet (G4). */
cpu_next_t u16_MessageBox(W16Host *host, GuestRegs *regs)
{
    uint16_t owner = w16_arg16(host, regs, 10);
    uint32_t text_far = w16_arg32(host, regs, 6);
    uint32_t caption_far = w16_arg32(host, regs, 2);
    uint32_t length = 0;
    const char *text =
        cpu_string_at(host->vm, (uint16_t) (text_far >> 16), text_far & 0xFFFFU, &length);
    const char *caption =
        cpu_string_at(host->vm, (uint16_t) (caption_far >> 16), caption_far & 0xFFFFU, &length);

    w16_set_ax(regs, (uint16_t) host->os->message_box(
                         host->os_context, owner != 0 ? w16_window32(host, owner) : 0,
                         text != NULL ? text : "", caption, w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/*
 * LoadString(hInstance, wID, lpBuffer, nBufferMax): the string from the
 * module's string tables, sixteen counted strings a resource, at most
 * nBufferMax - 1 bytes and a NUL; its length, 0 for none.
 */
cpu_next_t u16_LoadString(W16Host *host, GuestRegs *regs)
{
    uint16_t size = w16_arg16(host, regs, 0);
    uint32_t out = w16_arg32(host, regs, 2);
    uint16_t id = w16_arg16(host, regs, 6);
    uint16_t instance = w16_arg16(host, regs, 8);
    int32_t library = w16_library_of(host, instance);
    const W16Ne *ne = library >= 0 ? &host->libraries[library]->ne : host->ne;
    W16NeResource where;
    uint16_t copied = 0;

    if (ne != NULL && size != 0 &&
        w16_ne_resource(ne, (uint16_t) (W16_NE_RESOURCE_INTEGER | RT_STRING), NULL, 0,
                        (uint16_t) (W16_NE_RESOURCE_INTEGER | ((id >> 4) + 1U)), NULL, 0, &where)) {
        uint32_t at = where.offset;
        uint32_t end = where.offset + where.length;

        /* A file that was cut short ends before its table does. */
        end = end < ne->size ? end : ne->size;
        for (uint32_t skip = id % STRINGS_A_BLOCK; skip != 0 && at < end; skip--) {
            at += 1U + ne->file[at];
        }
        if (at < end) {
            uint32_t length = ne->file[at];

            copied = (uint16_t) (length < (uint32_t) (size - 1U) ? length : (uint32_t) (size - 1U));
            if (at + 1U + copied > ne->size ||
                !cpu_write(host->vm, (uint16_t) (out >> 16), out & 0xFFFFU, &ne->file[at + 1U],
                           copied)) {
                copied = 0;
            }
        }
    }
    if (size != 0) {
        (void) cpu_write(host->vm, (uint16_t) (out >> 16), (out + copied) & 0xFFFFU, "", 1);
    }
    w16_set_ax(regs, copied);

    return CpuGoOn;
}
