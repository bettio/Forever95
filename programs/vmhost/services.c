/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "dos.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "decode16.h"

#define STUBS (256U * 2U)
/* The disk transfer area a program starts with, the PSP's second half. */
#define DOS_DTA 0x80U
#define OFFSET_MASK 0xFFFFU
#define LOW_MASK 0xFFFF0000U
/* A guest's text crosses to the host a piece at a time. */
#define PIECE 128U
/* What a function with no body answers: CF and AX 1, ERROR_INVALID_FUNCTION's. */
#define NOT_BUILT 1U
/* The last of INT 21h's functions in DOS 7.10. */
#define LAST_FUNCTION 0x73U
#define LONG_NAMES 0x71U
#define INVALID_HANDLE 6U
/* C:, which the PC starts from here (PROVISIONAL for one started from a CD). */
#define START_DRIVE 3U
/* INT 25h and 26h, and what they answer for a drive there is not, a CD's and any other. */
#define ABSOLUTE_READ 0x25U
#define ABSOLUTE_WRITE 0x26U
#define ABSOLUTE_NO_DRIVE 0x0207U
#define ABSOLUTE_FOREIGN 0x0005U
#define ABSOLUTE_REFUSED 0x0001U
#define STDOUT_HANDLE 1U
#define STDERR_HANDLE 2U
#define DOLLAR '$'
/* In a port instruction's opcode: a word or a doubleword, not a byte; OUT, not IN. */
#define PORT_WORD 0x01U
#define PORT_OUT 0x02U
/* INS and OUTS, and how many of their elements are done before an interrupt may come. */
#define PORT_STRINGS 0x6CU
#define PORT_STRINGS_LAST 0x6FU
#define PORT_RUN 1024U
#define GENERAL_PROTECTION 13U
/* The processor's own exceptions a DOS program may handle: divide error to device not available. */
#define HANDLED_FAULTS 8U

static Dos *dos_of(Vm *vm)
{
    return (Dos *) vm->callouts_context;
}

static uint8_t ah_of(const GuestRegs *regs)
{
    return (uint8_t) ((regs->eax >> 8) & 0xFFU);
}

static uint8_t al_of(const GuestRegs *regs)
{
    return (uint8_t) (regs->eax & 0xFFU);
}

static void set_ax(GuestRegs *regs, uint16_t value)
{
    regs->eax = (regs->eax & LOW_MASK) | value;
}

static void set_al(GuestRegs *regs, uint8_t value)
{
    regs->eax = (regs->eax & ~0xFFU) | value;
}

static void set_carry(GuestRegs *regs, bool carry)
{
    regs->eflags = carry ? regs->eflags | CPU_FLAG_CARRY : regs->eflags & ~CPU_FLAG_CARRY;
}

static char hex_digit(uint32_t value)
{
    return (char) (value < 10 ? '0' + value : 'A' + value - 10);
}

void dos_say(Dos *dos, uint32_t *said, uint32_t index, const char *kind, uint32_t value,
             uint32_t digits)
{
    uint32_t bit = 1U << (index % 32U);
    char name[24];
    uint32_t at = 0;

    if ((said[index / 32U] & bit) != 0) {
        return;
    }
    said[index / 32U] |= bit;
    for (const char *c = "DOS!"; *c != '\0'; c++) {
        name[at++] = *c;
    }
    for (const char *c = kind; *c != '\0'; c++) {
        name[at++] = *c;
    }
    for (uint32_t shift = digits * 4U; shift != 0; shift -= 4U) {
        name[at++] = hex_digit((value >> (shift - 4U)) & 0xFU);
    }
    name[at] = '\0';
    dos->os->stub(dos->os_context, name);
}

static void end(Dos *dos, uint8_t code)
{
    dos->ended = true;
    dos->exit_code = code;
}

/* @p count bytes of guest memory at @p segment : @p offset, to where a DOS handle goes. */
static bool write_guest(Vm *vm, uint16_t handle, uint16_t segment, uint32_t offset, uint32_t count,
                        uint32_t *written_out)
{
    Dos *dos = dos_of(vm);
    uint8_t piece[PIECE];
    uint16_t error = 0;

    *written_out = 0;
    while (*written_out < count) {
        uint32_t size = count - *written_out < PIECE ? count - *written_out : PIECE;
        uint32_t written = 0;

        if (!cpu_read(vm, segment, offset + *written_out, piece, size) ||
            !dos_handle_write(vm, dos, handle, piece, size, &written, &error)) {
            return false;
        }
        *written_out += written;
        if (written < size) {
            break;
        }
    }

    return true;
}

/* Function 09h's text: from DS:DX to the '$', which is not written, to where handle 1 goes. */
static void write_string(Vm *vm, GuestRegs *regs)
{
    uint32_t offset = cpu_offset(vm, regs->edx);
    uint32_t length = 0;
    uint8_t c = 0;

    /* A 16-bit program's text ends with its segment; no program's goes past what it can read. */
    while (cpu_offset(vm, offset + length) == offset + length &&
           cpu_read(vm, regs->ds, offset + length, &c, 1) && c != DOLLAR) {
        length++;
    }

    uint32_t written;

    (void) write_guest(vm, STDOUT_HANDLE, regs->ds, offset, length, &written);
    set_al(regs, DOLLAR);
}

/*
 * Whether @p vector still points at the host's stub for it, and where it
 * points: the interrupt table's entry in real mode, the program's own table
 * in protected mode.
 */
static bool own_vector(Vm *vm, uint8_t vector, uint16_t *segment_out, uint16_t *offset_out)
{
    Dos *dos = dos_of(vm);

    *segment_out = dos->stub_segment;
    *offset_out = (uint16_t) (vector * 2U);
    if (vm->mode == CpuModeProtected) {
        if (dos->vectors[vector] != 0) {
            *segment_out = (uint16_t) (dos->vectors[vector] >> 16);
            *offset_out = (uint16_t) (dos->vectors[vector] & OFFSET_MASK);
        }
    } else if (!cpu_read16(vm, 0, vector * 4U, offset_out) ||
               !cpu_read16(vm, 0, vector * 4U + 2U, segment_out)) {
        *segment_out = dos->stub_segment;
        *offset_out = (uint16_t) (vector * 2U);
    }

    return *segment_out == dos->stub_segment && *offset_out == vector * 2U;
}

/* Whether @p segment : @p offset is what load.c lays at a vector nobody serves. */
static bool unused_handler(uint16_t segment, uint16_t offset)
{
    return (segment == 0 && offset == 0) ||
           (segment == DOS_STUB_SEGMENT && offset == DOS_UNUSED_HANDLER);
}

void dos_say_unused(Vm *vm, uint8_t vector, uint16_t segment, uint16_t offset)
{
    Dos *dos = dos_of(vm);

    if (unused_handler(segment, offset)) {
        dos_say(dos, dos->said_vectors, vector, "INT", vector, 2);
    }
}

static void set_vector(Vm *vm, Dos *dos, uint8_t vector, uint16_t segment, uint16_t offset)
{
    if (vm->mode == CpuModeProtected) {
        dos->vectors[vector] = ((uint32_t) segment << 16) | offset;
        return;
    }
    (void) cpu_write16(vm, 0, vector * 4U, offset);
    (void) cpu_write16(vm, 0, vector * 4U + 2U, segment);
}

/* A function not built: said once, and DOS's own failure, AX 1 with the carry set. */
static cpu_next_t unbuilt(Dos *dos, GuestRegs *regs)
{
    dos_say(dos, dos->said_functions, ah_of(regs), "INT21.", ah_of(regs), 2);
    set_ax(regs, NOT_BUILT);
    set_carry(regs, true);

    return CpuGoOn;
}

/*
 * How DOS describes an error to 59h: its class, the action it suggests and
 * where it arose, in BH, BL and CH. Windows 95 gave 0803h with locus 2 for
 * 2 and 12h, and 0303h for 5 (D2); the others are as MS-DOS documents them
 * (PROVISIONAL).
 */
typedef struct
{
    uint8_t error;
    uint8_t class;
    uint8_t action;
    uint8_t locus;
} ErrorKind;

#define CLASS_OUT_OF_RESOURCE 0x01U
#define CLASS_AUTHORIZATION 0x03U
#define CLASS_APPLICATION 0x07U
#define CLASS_NOT_FOUND 0x08U
#define CLASS_BAD_FORMAT 0x09U
#define CLASS_ALREADY 0x0CU
#define CLASS_UNKNOWN 0x0DU
#define ACTION_USER 0x03U
#define ACTION_ABORT 0x04U
#define ACTION_PANIC 0x05U
#define LOCUS_UNKNOWN 0x01U
#define LOCUS_DISK 0x02U
#define LOCUS_MEMORY 0x05U

/* clang-format off */
static const ErrorKind error_kinds[] = {
    {0x01, CLASS_APPLICATION, ACTION_ABORT, LOCUS_UNKNOWN},
    {0x02, CLASS_NOT_FOUND, ACTION_USER, LOCUS_DISK},
    {0x03, CLASS_NOT_FOUND, ACTION_USER, LOCUS_DISK},
    {0x04, CLASS_OUT_OF_RESOURCE, ACTION_ABORT, LOCUS_UNKNOWN},
    {0x05, CLASS_AUTHORIZATION, ACTION_USER, LOCUS_DISK},
    {0x06, CLASS_APPLICATION, ACTION_ABORT, LOCUS_UNKNOWN},
    {0x07, CLASS_APPLICATION, ACTION_PANIC, LOCUS_MEMORY},
    {0x08, CLASS_OUT_OF_RESOURCE, ACTION_ABORT, LOCUS_MEMORY},
    {0x09, CLASS_APPLICATION, ACTION_ABORT, LOCUS_MEMORY},
    {0x0A, CLASS_APPLICATION, ACTION_ABORT, LOCUS_MEMORY},
    {0x0B, CLASS_BAD_FORMAT, ACTION_USER, LOCUS_UNKNOWN},
    {0x0C, CLASS_APPLICATION, ACTION_ABORT, LOCUS_UNKNOWN},
    {0x0D, CLASS_BAD_FORMAT, ACTION_ABORT, LOCUS_UNKNOWN},
    {0x0F, CLASS_NOT_FOUND, ACTION_USER, LOCUS_DISK},
    {0x10, CLASS_AUTHORIZATION, ACTION_USER, LOCUS_DISK},
    {0x11, CLASS_UNKNOWN, ACTION_USER, LOCUS_DISK},
    {0x12, CLASS_NOT_FOUND, ACTION_USER, LOCUS_DISK},
    {0x50, CLASS_ALREADY, ACTION_USER, LOCUS_DISK},
};
/* clang-format on */

void dos_note_failure(Dos *dos, const GuestRegs *regs)
{
    if ((regs->eflags & CPU_FLAG_CARRY) != 0) {
        dos->last_error = (uint16_t) (regs->eax & OFFSET_MASK);
    }
}

/*
 * 59h: the last failure, which a call that succeeds leaves as it was
 * (PROVISIONAL). DX, SI and DI come back 0, as Windows 95 gave them with ES
 * after a missing file (D2 e6); DOS names a device in ES:DI for none of
 * the errors built here. A Windows program finds them as it left them
 * (run.w16_lasterr), and may keep a name's address there.
 */
static cpu_next_t extended_error(Dos *dos, GuestRegs *regs)
{
    ErrorKind kind = {0, CLASS_UNKNOWN, ACTION_ABORT, LOCUS_UNKNOWN};

    for (uint32_t at = 0; at < sizeof(error_kinds) / sizeof(error_kinds[0]); at++) {
        if (error_kinds[at].error == dos->last_error) {
            kind = error_kinds[at];
        }
    }
    if (dos->last_error == 0) {
        kind.class = 0;
        kind.action = 0;
        kind.locus = 0;
    }
    set_ax(regs, dos->last_error);
    regs->ebx = (regs->ebx & LOW_MASK) | ((uint32_t) kind.class << 8) | kind.action;
    regs->ecx = (regs->ecx & ~0xFF00U) | ((uint32_t) kind.locus << 8);
    if (!dos->for_windows) {
        regs->ecx &= ~0xFFU;
        regs->edx &= LOW_MASK;
        regs->esi &= LOW_MASK;
        regs->edi &= LOW_MASK;
        regs->es = 0;
    }

    return CpuGoOn;
}

/* 29h's options in AL: one separator skipped; the drive, name and extension kept when absent. */
#define PARSE_SKIP_SEPARATOR 0x01U
#define PARSE_KEEP_DRIVE 0x02U
#define PARSE_KEEP_NAME 0x04U
#define PARSE_KEEP_EXTENSION 0x08U
#define PARSE_WILDCARDS 0x01U
#define PARSE_BAD_DRIVE 0xFFU
#define FCB_NAME 1U
#define FCB_EXTENSION 9U
#define FCB_NAME_SIZE 8U
#define FCB_EXTENSION_SIZE 3U
/* The drive, the name, the extension, then the current block and record size 29h sets to 0. */
#define FCB_PARSED 16U

/*
 * The characters MS-DOS's parser sorts (PROVISIONAL): blanks, which it always
 * skips first; the separators, one of which AL's bit 0 skips; and what ends a
 * name, a backslash among them as in Windows 95's parser, since its
 * COMMAND.COM took "echo\backslash" for ECHO (D2's T01).
 */
static bool parse_blank(uint8_t c)
{
    return c == ' ' || c == '\t';
}

static bool parse_separator(uint8_t c)
{
    return c == ':' || c == ';' || c == ',' || c == '=' || c == '+' || parse_blank(c);
}

static bool parse_terminator(uint8_t c)
{
    return c < ' ' || parse_separator(c) || c == '.' || c == '"' || c == '/' || c == '\\' ||
           c == '[' || c == ']' || c == '<' || c == '>' || c == '|';
}

/* PROVISIONAL: a to z only; MS-DOS 4 may take 80h and above through its table too (B8). */
static uint8_t parse_upper(uint8_t c)
{
    return c >= 'a' && c <= 'z' ? (uint8_t) (c - 'a' + 'A') : c;
}

typedef struct
{
    Vm *vm;
    uint16_t segment;
    uint32_t at;
    uint8_t result;
} NameParse;

static uint8_t parse_peek(const NameParse *parse, uint16_t ahead)
{
    uint8_t c = 0;

    (void) cpu_read(parse->vm, parse->segment, cpu_offset(parse->vm, parse->at + ahead), &c, 1);

    return c;
}

/*
 * A field into @p field, @p size bytes: its characters in capitals, * as ?s
 * to the field's end, characters past the field read and dropped, blanks
 * after the last. False when no character was there to take.
 */
static bool parse_field(NameParse *parse, uint8_t *field, uint32_t size)
{
    uint32_t n = 0;
    bool taken = false;

    for (uint8_t c = parse_upper(parse_peek(parse, 0)); !parse_terminator(c);
         c = parse_upper(parse_peek(parse, 0))) {
        parse->at++;
        taken = true;
        if (n == size) {
            continue;
        }
        if (c == '*' || c == '?') {
            parse->result |= PARSE_WILDCARDS;
        }
        if (c == '*') {
            while (n < size) {
                field[n++] = '?';
            }
            continue;
        }
        field[n++] = c;
    }
    while (n < size) {
        field[n++] = ' ';
    }

    return taken;
}

/*
 * 29h's reading of a file name into a file control block, as MS-DOS's
 * parser does it. The FCB's fields are set first as @p options say; then
 * the name's drive, base and extension replace them where the name has them,
 * a dot giving an extension even when none follows it. A drive letter DOS
 * has no drive for is stored all the same, with FFh. @p at is left at the
 * first character not taken: COMMAND.COM fills a child's two FCBs from the
 * first two words of its tail so (D2's C6.2). The answer is 29h's AL.
 */
static uint8_t parse_fcb(Vm *vm, Dos *dos, uint16_t segment, uint32_t *at, uint8_t options,
                         uint16_t fcb_segment, uint32_t fcb_offset)
{
    NameParse parse = {vm, segment, *at, 0};
    uint8_t fcb[FCB_PARSED];
    uint8_t field[FCB_NAME_SIZE];

    (void) cpu_read(vm, fcb_segment, fcb_offset, fcb, sizeof(fcb));
    for (uint32_t i = 0; i < sizeof(fcb); i++) {
        bool kept = (i == 0 && (options & PARSE_KEEP_DRIVE) != 0) ||
                    (i >= FCB_NAME && i < FCB_EXTENSION && (options & PARSE_KEEP_NAME) != 0) ||
                    (i >= FCB_EXTENSION && i < FCB_EXTENSION + FCB_EXTENSION_SIZE &&
                     (options & PARSE_KEEP_EXTENSION) != 0);

        if (!kept) {
            fcb[i] = i >= FCB_NAME && i < FCB_EXTENSION + FCB_EXTENSION_SIZE ? ' ' : 0;
        }
    }
    while (parse_blank(parse_peek(&parse, 0))) {
        parse.at++;
    }
    if ((options & PARSE_SKIP_SEPARATOR) != 0 && parse_separator(parse_peek(&parse, 0))) {
        parse.at++;
        while (parse_blank(parse_peek(&parse, 0))) {
            parse.at++;
        }
    }

    uint8_t letter = parse_upper(parse_peek(&parse, 0));

    if (!parse_terminator(letter) && parse_peek(&parse, 1) == ':') {
        parse.at += 2;
        fcb[0] = (uint8_t) (letter - '@');
        if (letter < 'A' || letter > 'Z' || !dos_drive_exists(dos, (uint8_t) (letter - 'A'))) {
            parse.result = PARSE_BAD_DRIVE;
        }
    }
    if (parse_field(&parse, field, FCB_NAME_SIZE)) {
        for (uint32_t i = 0; i < FCB_NAME_SIZE; i++) {
            fcb[FCB_NAME + i] = field[i];
        }
    }
    if (parse_peek(&parse, 0) == '.') {
        parse.at++;
        (void) parse_field(&parse, field, FCB_EXTENSION_SIZE);
        for (uint32_t i = 0; i < FCB_EXTENSION_SIZE; i++) {
            fcb[FCB_EXTENSION + i] = field[i];
        }
    }
    (void) cpu_write(vm, fcb_segment, fcb_offset, fcb, sizeof(fcb));
    *at = parse.at;

    return parse.result;
}

/* 29h: DS:SI's name into the FCB at ES:DI, SI left at the first character not taken. */
static cpu_next_t parse_name(Vm *vm, Dos *dos, GuestRegs *regs)
{
    uint32_t at = cpu_offset(vm, regs->esi);

    set_al(regs, parse_fcb(vm, dos, regs->ds, &at, al_of(regs), regs->es,
                           cpu_offset(vm, regs->edi)));
    cpu_answer(vm, &regs->esi, at);

    return CpuGoOn;
}

/* A PSP's two FCBs, and where its tail's text starts. */
#define PSP_FCB_FIRST 0x5CU
#define PSP_FCB_SECOND 0x6CU
#define PSP_TAIL_TEXT 0x81U

/*
 * As COMMAND.COM fills a child's: the first word of the tail, one separator
 * skipped, then the second from where the first stopped. Windows 95 filled
 * D2APP's first with "AP1" from the tail " AP1", and left both blank for
 * " /X:7 AP2", whose switch ends the first at once (D2's AP1 and AP2;
 * D1ENV's " /O:..." too, D1). PROVISIONAL: AX for a drive that does not
 * exist is DOS's documented answer, not measured.
 */
uint16_t dos_tail_fcbs(Vm *vm, Dos *dos, uint16_t psp)
{
    uint32_t at = PSP_TAIL_TEXT;
    uint8_t first = parse_fcb(vm, dos, psp, &at, PARSE_SKIP_SEPARATOR, psp, PSP_FCB_FIRST);
    uint8_t second = parse_fcb(vm, dos, psp, &at, PARSE_SKIP_SEPARATOR, psp, PSP_FCB_SECOND);

    return (uint16_t) ((first == PARSE_BAD_DRIVE ? 0x00FFU : 0U) |
                       (second == PARSE_BAD_DRIVE ? 0xFF00U : 0U));
}

/*
 * 33h, by AL: BREAK's setting read into DL (0), set from it (1) or changed
 * for it (2), the drive the PC started from (5), and the true version, 7.10
 * with DOS in the HMA (6; W1: Q101VERS). One past them changes nothing
 * (run.w16_break; PROVISIONAL: 7 was asked).
 */
static void break_and_version(Dos *dos, GuestRegs *regs)
{
    bool was = dos->break_on;
    uint8_t dl = (uint8_t) regs->edx;

    switch (regs->eax & 0xFFU) {
    case 0x00:
        regs->edx = (regs->edx & ~0xFFU) | (was ? 1U : 0U);
        return;
    case 0x01:
        dos->break_on = dl != 0;
        return;
    case 0x02:
        dos->break_on = dl != 0;
        regs->edx = (regs->edx & ~0xFFU) | (was ? 1U : 0U);
        return;
    case 0x05:
        regs->edx = (regs->edx & ~0xFFU) | START_DRIVE;
        return;
    case 0x06:
        regs->ebx = (regs->ebx & LOW_MASK) | 0x0A07U;
        regs->edx = (regs->edx & LOW_MASK) | 0x1000U;
        return;
    default:
        return;
    }
}

/*
 * A call with long names that nobody has answered: 7100h, by which its caller
 * knows to do with short ones. The four that Windows 95 has are said to be
 * missing: a drive written out, a short name made, a file opened for a
 * server, a folder as a drive.
 */
static void no_long_name_call(Dos *dos, GuestRegs *regs)
{
    switch (regs->eax & 0xFFU) {
    case 0x0D:
    case 0xA8:
    case 0xA9:
    case 0xAA:
        dos_say(dos, dos->said_functions, LONG_NAMES, "INT21.", LONG_NAMES, 2);
        break;
    default:
        break;
    }
    set_ax(regs, LONG_NAMES << 8);
    regs->eflags |= CPU_FLAG_CARRY;
}

static cpu_next_t int21_call(Vm *vm, Dos *dos, GuestRegs *regs)
{
    cpu_next_t next;

    if (dos_files_call(vm, dos, regs, &next) || dos_dirs_call(vm, dos, regs, &next)) {
        return next;
    }

    uint8_t vector = al_of(regs);
    uint16_t offset = 0;
    uint16_t segment = 0;
    uint8_t c;
    uint32_t written;
    uint16_t error;

    switch (ah_of(regs)) {
    case 0x00:
        end(dos, 0);
        return CpuStop;
    /* Disk reset, which COMMAND.COM asks for: DOS writes its buffers back; these write through. */
    case 0x0D:
        return CpuGoOn;
    /* To where handle 1 goes: a file, when the program's parent made it one (D2's C1.9). */
    case 0x02:
        c = (uint8_t) (regs->edx & 0xFFU);
        (void) dos_handle_write(vm, dos, STDOUT_HANDLE, &c, 1, &written, &error);
        set_al(regs, c);
        return CpuGoOn;
    case 0x09:
        write_string(vm, regs);
        return CpuGoOn;
    case 0x25:
        set_vector(vm, dos, vector, regs->ds, (uint16_t) (regs->edx & OFFSET_MASK));
        return CpuGoOn;
    case 0x29:
        return parse_name(vm, dos, regs);
    /* VERIFY on and off; the box starts with it off, as DOS boots (PROVISIONAL). */
    case 0x2E:
        dos->verify = vector != 0;
        return CpuGoOn;
    case 0x54:
        set_al(regs, dos->verify ? 1U : 0U);
        return CpuGoOn;
    /*
     * DOS 7.10, MS-DOS's OEM number (Q101DOSV 30_version); asked with AL=1,
     * BH is DOS's flags instead, none set (D1ENV).
     */
    case 0x30:
        set_ax(regs, 0x0A07);
        regs->ebx = (regs->ebx & LOW_MASK) | (vector == 0x01 ? 0x0000U : 0xFF00U);
        regs->ecx &= LOW_MASK;
        return CpuGoOn;
    case 0x35:
        (void) own_vector(vm, vector, &segment, &offset);
        regs->ebx = (regs->ebx & LOW_MASK) | offset;
        regs->es = segment;
        return CpuGoOn;
    case 0x4C:
        end(dos, vector);
        return CpuStop;
    /* The program's PSP. */
    case 0x51:
    case 0x62:
        regs->ebx = (regs->ebx & LOW_MASK) | dos->psp;
        return CpuGoOn;
    case 0x59:
        return extended_error(dos, regs);
    case 0x33:
        break_and_version(dos, regs);
        return CpuGoOn;
    case LONG_NAMES:
        no_long_name_call(dos, regs);
        return CpuGoOn;
    default:
        return unbuilt(dos, regs);
    }
}

/* An INT 21h call, its failure kept for 59h; 59h's own answer keeps what it tells. */
static cpu_next_t int21(Vm *vm, Dos *dos, GuestRegs *regs)
{
    uint8_t function = ah_of(regs);
    cpu_next_t next;

    /*
     * Past its last function DOS answers AL 0 and leaves the flags alone, so
     * programs ask for one another there: DOS/32A calls FFh. PROVISIONAL:
     * MS-DOS's way, which Windows 95 was not asked about.
     */
    if (function > LAST_FUNCTION) {
        set_al(regs, 0);
        return CpuGoOn;
    }
    next = int21_call(vm, dos, regs);
    if (function != 0x59) {
        dos_note_failure(dos, regs);
    }

    return next;
}

/*
 * A drive's sectors by their numbers, AL the drive: refused, as Windows 95
 * refuses them on a FAT32 one, for no drive shows its sectors here (gui.w16_sectors).
 */
static void absolute_disk(const Dos *dos, GuestRegs *regs)
{
    dos_drive_t kind = dos->os->drive_kind != NULL
                           ? dos->os->drive_kind(dos->os_context, (uint8_t) regs->eax)
                           : DosDriveNone;

    set_ax(regs, kind == DosDriveNone      ? ABSOLUTE_NO_DRIVE
                 : kind == DosDriveForeign ? ABSOLUTE_FOREIGN
                                           : ABSOLUTE_REFUSED);
    regs->eflags |= CPU_FLAG_CARRY;
}

/* DOS comes back from these two with the FLAGS of the INT still on the stack. */
static bool leaves_flags(uint8_t vector)
{
    return vector == ABSOLUTE_READ || vector == ABSOLUTE_WRITE;
}

/* What DOS does for @p vector itself: its own functions, or nothing for those it leaves alone. */
static cpu_next_t serve(Vm *vm, uint8_t vector, GuestRegs *regs)
{
    Dos *dos = dos_of(vm);
    cpu_next_t next;

    if (dos->os->interrupt != NULL &&
        dos->os->interrupt(dos->os_context, vm, vector, regs, &next)) {
        return next;
    }

    switch (vector) {
    case 0x20:
        end(dos, 0);
        return CpuStop;
    case 0x21:
        return int21(vm, dos, regs);
    /* A divide error DOS's own handler meets ends the program. */
    case 0x00:
        dos->faulted = true;
        dos->fault_vector = 0;
        return CpuStop;
    /*
     * DOS's handlers for these are an IRET; 28h is what a program calls while it waits for a key,
     * and 2 is where the BIOS takes an error of the coprocessor's.
     */
    case 0x01:
    case 0x02:
    case 0x03:
    case 0x04:
    case 0x28:
        return CpuGoOn;
    case ABSOLUTE_READ:
    case ABSOLUTE_WRITE:
        absolute_disk(dos, regs);
        return CpuGoOn;
    default:
        dos_say(dos, dos->said_vectors, vector, "INT", vector, 2);
        return CpuGoOn;
    }
}

/* The program's own handler is entered; with no room for its frame, the program ends. */
static cpu_next_t enter(Vm *vm, GuestRegs *regs, uint16_t segment, uint16_t offset)
{
    Dos *dos = dos_of(vm);

    if (!cpu_interrupt_enter(vm, regs, segment, offset)) {
        dos->faulted = true;
        dos->fault_vector = 12;
        return CpuStop;
    }

    return CpuGoOn;
}

static cpu_next_t on_interrupt(Vm *vm, uint8_t vector, GuestRegs *regs)
{
    uint16_t segment;
    uint16_t offset;

    if (own_vector(vm, vector, &segment, &offset)) {
        uint16_t flags = (uint16_t) regs->eflags;
        cpu_next_t next = serve(vm, vector, regs);

        if (leaves_flags(vector)) {
            (void) cpu_push16(vm, regs, flags);
        }
        return next;
    }
    dos_say_unused(vm, vector, segment, offset);

    return enter(vm, regs, segment, offset);
}

/* The flags a call answers with. */
#define ANSWER_FLAGS ((uint32_t) (CPU_FLAG_CARRY | CPU_FLAG_ZERO))

/*
 * A handler of the program's that chains to what it found in the vector
 * table reaches the host's stub, HLT then IRET: the host serves the vector,
 * then puts its CF and ZF in the FLAGS the stub's IRET restores, which are
 * the ones its INT pushed: a function that leaves the two alone gives them
 * back as its caller had them, whatever the handler has done to its own. A
 * call that ends the program or starts another goes on in another program,
 * on another stack: there are no FLAGS of its to set. Where the caller is to
 * find its FLAGS after the call, the stub's IRET takes a copy.
 */
static cpu_next_t serve_stub(Vm *vm, uint8_t vector, GuestRegs *regs)
{
    uint16_t ss = regs->ss;
    uint32_t sp = regs->esp;
    uint32_t at = (sp + 4U) & OFFSET_MASK;
    uint16_t flags = 0;
    bool framed = cpu_read16(vm, ss, at, &flags);
    cpu_next_t next;

    if (framed) {
        regs->eflags = (regs->eflags & ~ANSWER_FLAGS) | (flags & ANSWER_FLAGS);
    }
    next = serve(vm, vector, regs);
    if (framed && next == CpuGoOn && regs->ss == ss && regs->esp == sp) {
        uint16_t answered = (uint16_t) ((flags & ~ANSWER_FLAGS) | (regs->eflags & ANSWER_FLAGS));
        uint16_t ip = 0;
        uint16_t cs = 0;

        if (!leaves_flags(vector)) {
            (void) cpu_write16(vm, ss, at, answered);
        } else if (cpu_pop16(vm, regs, &ip) && cpu_pop16(vm, regs, &cs)) {
            (void) (cpu_push16(vm, regs, answered) && cpu_push16(vm, regs, cs) &&
                    cpu_push16(vm, regs, ip));
        }
    }

    return next;
}

static cpu_next_t on_halt(Vm *vm, GuestRegs *regs)
{
    uint32_t at = (regs->eip - 1U) & OFFSET_MASK;

    if (regs->cs == dos_of(vm)->stub_segment && at < STUBS && at % 2U == 0) {
        return serve_stub(vm, (uint8_t) (at / 2U), regs);
    }

    return CpuGoOn;
}

/*
 * A port access of a word or a doubleword is as many of a byte, at one port
 * after the other, as a PC's bus makes them for a device of eight bits: a
 * program writes the VGA's index and data in one OUT 3D4h, AX. A port no
 * device answers behind reads all ones and drops what is written, and is
 * said once (PROVISIONAL: B8 measures 61h, 21h and 80h).
 */
static void port_out(Dos *dos, uint16_t port, uint32_t size, uint32_t value)
{
    bool said = false;

    for (uint32_t i = 0; i < size; i++) {
        uint16_t at = (uint16_t) (port + i);
        uint8_t byte = (uint8_t) (value >> (8U * i));
        bool served = dos->os->port_out != NULL && dos->os->port_out(dos->os_context, at, byte);

        if (!served && !said) {
            dos_say(dos, dos->said_ports, at, "PORT.", at, 4);
            said = true;
        }
    }
}

static uint32_t port_in(Dos *dos, uint16_t port, uint32_t size)
{
    uint32_t value = 0;
    bool said = false;

    for (uint32_t i = 0; i < size; i++) {
        uint16_t at = (uint16_t) (port + i);
        uint8_t byte = 0;
        bool served = dos->os->port_in != NULL && dos->os->port_in(dos->os_context, at, &byte);

        if (!served && !said) {
            dos_say(dos, dos->said_ports, at, "PORT.", at, 4);
            said = true;
        }
        value |= (uint32_t) (served ? byte : 0xFFU) << (8U * i);
    }

    return value;
}

/* What an instruction's override names, or DS. */
static uint16_t segment_of(const GuestRegs *regs, decode16_segment_t segment)
{
    switch (segment) {
    case Decode16Es:
        return regs->es;
    case Decode16Cs:
        return regs->cs;
    case Decode16Ss:
        return regs->ss;
    case Decode16Fs:
        return regs->fs;
    case Decode16Gs:
        return regs->gs;
    case Decode16Ds:
    case Decode16NoSegment:
    default:
        return regs->ds;
    }
}

/* A register of an address or a count, @p mask of it changed. */
static void step_register(uint32_t *reg, uint32_t by, uint32_t mask)
{
    *reg = (*reg & ~mask) | ((*reg + by) & mask);
}

/*
 * INS and OUTS, each element an access of its own, as many as (E)CX says
 * under a REP: a program writes the palette's 768 bytes with one. A long run
 * stops after PORT_RUN of them for the interrupts, as a processor's does
 * between any two, (E)CX and the index saying how far it came. False where an
 * element's memory is not there.
 */
static bool port_string(Vm *vm, uint16_t port, uint32_t size, bool out, GuestRegs *regs,
                        const Decode16Instruction *instruction, bool *finished_out)
{
    Dos *dos = dos_of(vm);
    uint32_t mask = instruction->address32 ? 0xFFFFFFFFU : OFFSET_MASK;
    uint32_t by = (regs->eflags & CPU_FLAG_DIRECTION) != 0 ? 0U - size : size;
    uint32_t left = instruction->repeat ? regs->ecx & mask : 1U;
    uint16_t source = segment_of(regs, instruction->override);

    for (uint32_t done = 0; left != 0 && done < PORT_RUN; done++) {
        uint8_t bytes[4] = {0, 0, 0, 0};

        if (out) {
            if (!cpu_read(vm, source, regs->esi & mask, bytes, size)) {
                return false;
            }
            port_out(dos, port, size,
                     bytes[0] | ((uint32_t) bytes[1] << 8) | ((uint32_t) bytes[2] << 16) |
                         ((uint32_t) bytes[3] << 24));
            step_register(&regs->esi, by, mask);
        } else {
            uint32_t value = port_in(dos, port, size);

            for (uint32_t i = 0; i < size; i++) {
                bytes[i] = (uint8_t) (value >> (8U * i));
            }
            if (!cpu_write(vm, regs->es, regs->edi & mask, bytes, size)) {
                return false;
            }
            step_register(&regs->edi, by, mask);
        }
        left--;
        if (instruction->repeat) {
            step_register(&regs->ecx, 0xFFFFFFFFU, mask);
        }
    }
    *finished_out = left == 0;

    return true;
}

static cpu_next_t on_port(Vm *vm, uint16_t port, GuestRegs *regs)
{
    Dos *dos = dos_of(vm);
    Decode16Instruction instruction;
    uint32_t mask = cpu_segment_big(vm, regs->cs) ? 0xFFFFFFFFU : OFFSET_MASK;
    uint8_t opcode = 0;
    bool finished = true;

    if (!decode_at(vm, regs, &instruction) || instruction.kind != Decode16Port ||
        !cpu_read(vm, regs->cs, (regs->eip + instruction.prefix_bytes) & mask, &opcode, 1)) {
        dos->faulted = true;
        dos->fault_vector = GENERAL_PROTECTION;
        return CpuStop;
    }

    bool out = (opcode & PORT_OUT) != 0;
    uint32_t size = (opcode & PORT_WORD) == 0 ? 1U : instruction.operand32 ? 4U : 2U;

    if (opcode >= PORT_STRINGS && opcode <= PORT_STRINGS_LAST) {
        if (!port_string(vm, port, size, out, regs, &instruction, &finished)) {
            dos->faulted = true;
            dos->fault_vector = GENERAL_PROTECTION;
            return CpuStop;
        }
    } else if (out) {
        port_out(dos, port, size, regs->eax);
    } else {
        uint32_t changed = size == 4U ? 0xFFFFFFFFU : (1U << (8U * size)) - 1U;

        regs->eax = (regs->eax & ~changed) | port_in(dos, port, size);
    }
    if (finished) {
        regs->eip = (regs->eip + instruction.length) & mask;
    }

    return CpuGoOn;
}

/*
 * A fault the program has set a handler for is entered there, IP at the
 * instruction, as a 386 enters it; any other ends the program.
 */
static cpu_next_t on_fault(Vm *vm, const CpuEvent *event, GuestRegs *regs)
{
    Dos *dos = dos_of(vm);
    uint16_t segment;
    uint16_t offset;

    if (event->vector < HANDLED_FAULTS &&
        !own_vector(vm, (uint8_t) event->vector, &segment, &offset) &&
        !unused_handler(segment, offset)) {
        return enter(vm, regs, segment, offset);
    }
    dos->faulted = true;
    dos->fault_vector = event->vector;

    return CpuStop;
}

const CpuCallouts dos_callouts = {
    .interrupt = on_interrupt, .port = on_port, .halt = on_halt, .fault = on_fault};

cpu_next_t dos_int21(Vm *vm, GuestRegs *regs)
{
    return serve(vm, 0x21, regs);
}

bool dos_own_fault(Vm *vm, const CpuEvent *event, GuestRegs *regs, cpu_next_t *next_out)
{
    uint16_t segment;
    uint16_t offset;

    if (event->vector >= HANDLED_FAULTS ||
        own_vector(vm, (uint8_t) event->vector, &segment, &offset)) {
        return false;
    }
    *next_out = enter(vm, regs, segment, offset);

    return true;
}

void dos_start(Vm *vm, Dos *dos, const DosOs *os, void *os_context, uint16_t psp)
{
    uint8_t *bytes = (uint8_t *) dos;

    for (size_t at = 0; at < sizeof(*dos); at++) {
        bytes[at] = 0;
    }
    dos->os = os;
    dos->os_context = os_context;
    dos->psp = psp;
    dos->stub_segment = DOS_STUB_SEGMENT;
    dos_files_start(dos);
    dos->dta_segment = psp;
    dos->dta_offset = DOS_DTA;
    dos->verify = false;
    vm->callouts = &dos_callouts;
    vm->callouts_context = dos;
}

void dos_protected(Dos *dos, uint16_t stubs)
{
    dos->stub_segment = stubs;
    dos->for_windows = true;
    for (uint32_t vector = 0; vector < 256U; vector++) {
        dos->vectors[vector] = 0;
    }
}
