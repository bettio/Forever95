/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The fatal box's texts (ADR-295): W3's x12 details, from x12's own registers
 * and bytes, line for line but the first, which the box's edit wraps; the
 * caption, the module's name with its first letter alone upper case; a room
 * too small, cut and still ended; and code that is no module's (Q126's Y).
 * And those of a DOS program's box (ADR-357): the exceptions Windows 95 tells
 * apart and the one sentence for the rest, places as D3 read them and one
 * past 64 KB, the interrupts.
 */

#include "host_test.h"

#include "dosfault.h"
#include "faultbox.h"

#include <string.h>

static FaultBoxDetails x12(void)
{
    static const uint8_t bytes[FAULTBOX_BYTES] = {0x0f, 0x0b, 0xeb, 0x36, 0x06, 0x33, 0xc0, 0x8e,
                                                  0xc0, 0x26, 0xc6, 0x06, 0x00, 0x00, 0x55, 0x07};
    FaultBoxDetails details = {0};

    details.module = "Q103FLT";
    details.file = "Q103FLT.EXE";
    details.what = "executed an invalid instruction";
    details.segment = 2;
    details.offset = 0x46c;
    details.regs.eax = 0x27c70002;
    details.regs.cs = 0x18df;
    details.regs.eip = 0x46c;
    details.regs.eflags = 0x202;
    details.regs.ebx = 4;
    details.regs.ss = 0x27c7;
    details.regs.esp = 0x4108;
    details.regs.ebp = 0x802c4128;
    details.regs.ds = 0x27c7;
    details.regs.esi = 0x18cf;
    details.regs.edx = 0x81600000;
    details.regs.es = 0x27c7;
    details.regs.edi = 0x410f;
    memcpy(details.bytes, bytes, sizeof(bytes));
    details.byte_count = FAULTBOX_BYTES;

    return details;
}

/* What is said of an exception that ended a DOS program, by its vector, place and interrupts. */
static const struct
{
    const char *what;
    uint32_t vector;
    uint16_t cs;
    uint32_t eip;
    uint16_t served;
    DosFaultTexts texts;
} dos_ends[] = {
    {"an invalid instruction",
     6,
     0x008F,
     0x2723,
     0,
     {"It ran an instruction that the processor does not know.", "008F:2723", "None",
      "USER_EXCEPTION: DOS vector=06 at=008F:2723\r\n"}},
    {"a protection fault, serving the timer",
     13,
     0x6658,
     0x5B10,
     0x0001,
     {"It did something that the processor does not allow.", "6658:5B10", "IRQ 0",
      "USER_EXCEPTION: DOS vector=0D at=6658:5B10\r\n"}},
    {"a page fault past 64 KB, serving two",
     14,
     0x0097,
     0x00012A00,
     0x1002,
     {"It used memory that is not there.", "0097:00012A00", "IRQ 1, 12",
      "USER_EXCEPTION: DOS vector=0E at=0097:00012A00\r\n"}},
    {"any other, at 64 KB's last byte, serving all",
     11,
     0xFFFF,
     0xFFFF,
     0xFFFF,
     {"The processor stopped it with exception 0Bh.", "FFFF:FFFF",
      "IRQ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15",
      "USER_EXCEPTION: DOS vector=0B at=FFFF:FFFF\r\n"}},
};

static void test_dos_texts(void)
{
    for (size_t i = 0; i < sizeof(dos_ends) / sizeof(dos_ends[0]); i++) {
        const DosFaultTexts *expected = &dos_ends[i].texts;
        GuestRegs regs = {.cs = dos_ends[i].cs, .eip = dos_ends[i].eip};
        DosFaultTexts texts;

        memset(&texts, 0xAA, sizeof(texts));
        dosfault_texts(dos_ends[i].vector, &regs, dos_ends[i].served, &texts);
        host_expect(dos_ends[i].what, strcmp(texts.words, expected->words) == 0 &&
                                          strcmp(texts.place, expected->place) == 0 &&
                                          strcmp(texts.served, expected->served) == 0 &&
                                          strcmp(texts.line, expected->line) == 0);
    }
}

void test_faultbox(void)
{
    static const char expected[] =
        "Q103FLT executed an invalid instruction in module Q103FLT.EXE at 0002:0000046c.\r\n"
        "Registers:\r\n"
        "EAX=27c70002 CS=18df EIP=0000046c EFLGS=00000202\r\n"
        "EBX=00000004 SS=27c7 ESP=00004108 EBP=802c4128\r\n"
        "ECX=00000000 DS=27c7 ESI=000018cf FS=0000\r\n"
        "EDX=81600000 ES=27c7 EDI=0000410f GS=0000\r\n"
        "Bytes at CS:EIP:\r\n"
        "0f 0b eb 36 06 33 c0 8e c0 26 c6 06 00 00 55 07 \r\n";
    FaultBoxDetails details = x12();
    char text[FAULTBOX_DETAILS_SIZE];
    char small[16];
    char caption[FAULTBOX_CAPTION_SIZE];
    uint32_t length = faultbox_details(&details, text, sizeof(text));

    host_expect("x12's details", length == sizeof(expected) - 1U && strcmp(text, expected) == 0);
    length = faultbox_details(&details, small, sizeof(small));
    host_expect("a small room is cut and ended",
                length == sizeof(expected) - 1U && strlen(small) == sizeof(small) - 1U &&
                    memcmp(small, expected, sizeof(small) - 1U) == 0);
    details.regs.eflags = 0x10202;
    (void) faultbox_details(&details, text, sizeof(text));
    host_expect("the resume flag, which a fault leaves set, is not shown (Q126)",
                strcmp(text, expected) == 0);
    details.segment = 0;
    (void) faultbox_details(&details, text, sizeof(text));
    host_expect("code that is no module's (Q126)",
                strstr(text, "Q103FLT executed an invalid instruction in module <unknown> at "
                             "0000:0000046c.\r\n") == text);
    faultbox_caption("Q103FLT", caption, sizeof(caption));
    host_expect("the caption: Q103flt", strcmp(caption, "Q103flt") == 0);
    faultbox_caption("W16FLT", caption, sizeof(caption));
    host_expect("the caption: W16flt", strcmp(caption, "W16flt") == 0);
    test_dos_texts();
}
