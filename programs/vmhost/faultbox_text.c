/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The fatal box's texts (ADR-295), as Windows 95 words them for a 16-bit
 * program (W3's x07, x12, x16): the caption is the module's name with its
 * first letter alone upper case; the details name the module, what it did and
 * where, by its segment number and the offset (one line, which the box's edit
 * wraps: x12 breaks it after "in", x16 after "fault"), the registers in four
 * lines of lower-case hex, and the bytes at CS:EIP.
 */

#include "faultbox.h"

/* What it calls code that lies in no module's segment, such as one that a program made. */
#define NO_MODULE "<unknown>"
/* A processor sets it in the flags that a fault leaves, and Windows 95 does not show it. */
#define FLAG_RESUME 0x00010000U

typedef struct
{
    char *out;
    uint32_t size;
    uint32_t at;
} Writer;

static void put(Writer *writer, const char *text)
{
    while (*text != '\0') {
        if (writer->at + 1U < writer->size) {
            writer->out[writer->at] = *text;
        }
        writer->at++;
        text++;
    }
    if (writer->size != 0) {
        writer->out[writer->at + 1U < writer->size ? writer->at : writer->size - 1U] = '\0';
    }
}

static void put_hex(Writer *writer, uint32_t value, uint32_t digits)
{
    static const char hex[] = "0123456789abcdef";
    char text[9];

    for (uint32_t i = 0; i < digits; i++) {
        text[i] = hex[(value >> (4U * (digits - 1U - i))) & 0xFU];
    }
    text[digits] = '\0';
    put(writer, text);
}

/* A register as Windows 95 shows it: its name, '=', its value, a space after but at a line's end.
 */
static void put_register(Writer *writer, const char *name, uint32_t value, uint32_t digits,
                         const char *after)
{
    put(writer, name);
    put(writer, "=");
    put_hex(writer, value, digits);
    put(writer, after);
}

uint32_t faultbox_details(const FaultBoxDetails *details, char *out, uint32_t size)
{
    const GuestRegs *regs = &details->regs;
    Writer writer = {out, size, 0};

    put(&writer, details->module);
    put(&writer, " ");
    put(&writer, details->what);
    put(&writer, " in module ");
    put(&writer, details->segment != 0 ? details->file : NO_MODULE);
    put(&writer, " at ");
    put_hex(&writer, details->segment, 4);
    put(&writer, ":");
    put_hex(&writer, details->offset, 8);
    put(&writer, ".\r\nRegisters:\r\n");
    put_register(&writer, "EAX", regs->eax, 8, " ");
    put_register(&writer, "CS", regs->cs, 4, " ");
    put_register(&writer, "EIP", regs->eip, 8, " ");
    put_register(&writer, "EFLGS", regs->eflags & ~FLAG_RESUME, 8, "\r\n");
    put_register(&writer, "EBX", regs->ebx, 8, " ");
    put_register(&writer, "SS", regs->ss, 4, " ");
    put_register(&writer, "ESP", regs->esp, 8, " ");
    put_register(&writer, "EBP", regs->ebp, 8, "\r\n");
    put_register(&writer, "ECX", regs->ecx, 8, " ");
    put_register(&writer, "DS", regs->ds, 4, " ");
    put_register(&writer, "ESI", regs->esi, 8, " ");
    put_register(&writer, "FS", regs->fs, 4, "\r\n");
    put_register(&writer, "EDX", regs->edx, 8, " ");
    put_register(&writer, "ES", regs->es, 4, " ");
    put_register(&writer, "EDI", regs->edi, 8, " ");
    put_register(&writer, "GS", regs->gs, 4, "\r\n");
    put(&writer, "Bytes at CS:EIP:\r\n");
    for (uint32_t i = 0; i < details->byte_count && i < FAULTBOX_BYTES; i++) {
        put_hex(&writer, details->bytes[i], 2);
        put(&writer, " ");
    }
    put(&writer, "\r\n");

    return writer.at;
}

void faultbox_caption(const char *module, char *out, uint32_t size)
{
    uint32_t at = 0;

    for (; module[at] != '\0' && at + 1U < size; at++) {
        char c = module[at];

        out[at] = at != 0 && c >= 'A' && c <= 'Z' ? (char) (c - 'A' + 'a') : c;
    }
    if (size != 0) {
        out[at] = '\0';
    }
}
