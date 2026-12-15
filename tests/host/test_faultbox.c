/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The fatal box's texts (ADR-295): W3's x12 details, from x12's own registers
 * and bytes, line for line but the first, which the box's edit wraps; the
 * caption, the module's name with its first letter alone upper case; and a
 * room too small, cut and still ended.
 */

#include "host_test.h"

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
    faultbox_caption("Q103FLT", caption, sizeof(caption));
    host_expect("the caption: Q103flt", strcmp(caption, "Q103flt") == 0);
    faultbox_caption("W16FLT", caption, sizeof(caption));
    host_expect("the caption: W16flt", strcmp(caption, "W16flt") == 0);
}
