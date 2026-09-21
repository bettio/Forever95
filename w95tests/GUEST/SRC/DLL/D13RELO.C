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

#include "RAWTEST.H"

const char *WINAPI D13ATag(void);
DWORD *WINAPI D13ACounter(void);
HINSTANCE WINAPI D13ABase(void);
const char *WINAPI D13BTag(void);
DWORD *WINAPI D13BCounter(void);
HINSTANCE WINAPI D13BBase(void);

#define D13_PREFERRED 0x10000000

static DWORD image_size(HINSTANCE base)
{
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *) base;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *) ((BYTE *) base + dos->e_lfanew);

    return nt->OptionalHeader.SizeOfImage;
}

static DWORD header_base(HINSTANCE base)
{
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *) base;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *) ((BYTE *) base + dos->e_lfanew);

    return nt->OptionalHeader.ImageBase;
}

static int within(void *pointer, HINSTANCE base)
{
    DWORD address = (DWORD) pointer;
    DWORD start = (DWORD) base;

    return address >= start && address < start + image_size(base);
}

static int tag_is(const char *tag, const char *want)
{
    int index;

    for (index = 0; index < 5; index++) {
        if (tag[index] != want[index]) {
            return 0;
        }
        if (want[index] == '\0') {
            return 1;
        }
    }
    return 1;
}

void w95t_entry(void)
{
    HINSTANCE base_a;
    HINSTANCE base_b;
    HINSTANCE moved;

    rawtest_begin("D13RELO");
    base_a = D13ABase();
    base_b = D13BBase();
    rawtest_check(base_a != NULL && base_b != NULL, "bases");
    rawtest_check(base_a != base_b, "distinct");
    rawtest_check(tag_is(D13ATag(), "D13A"), "tag_a");
    rawtest_check(tag_is(D13BTag(), "D13B"), "tag_b");
    rawtest_check(within(D13ACounter(), base_a), "counter_a_in_image");
    rawtest_check(within(D13BCounter(), base_b), "counter_b_in_image");
    rawtest_check(!((DWORD) base_a == D13_PREFERRED && (DWORD) base_b == D13_PREFERRED),
                  "not_both_preferred");
    moved = ((DWORD) base_a != D13_PREFERRED) ? base_a : base_b;
    rawtest_note_hex("base_a", (DWORD) base_a);
    rawtest_note_hex("base_b", (DWORD) base_b);
    rawtest_note_hex("moved", (DWORD) moved);
    rawtest_note_u32("hdr_rebased", header_base(moved) == (DWORD) moved ? 1 : 0);
    rawtest_note_hex("moved_hdr_base", header_base(moved));
    rawtest_finish();
}
