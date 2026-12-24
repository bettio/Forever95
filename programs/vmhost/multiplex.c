/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright (c) Microsoft Corporation (the tables of MS-DOS 4.0's)
 *
 * SPDX-License-Identifier: (Apache-2.0 OR LGPL-2.1-or-later) AND MIT
 *
 * MS-DOS 4.0's licence is in third_party/ms-dos/LICENSE.
 */

/*
 * The answers Windows 95's DOS box gave D1MPLX (ANSWERS-D1 section 3): enhanced
 * mode 4.00 (1600h), Windows 4.00 retail (160Ah), the VM's id 2 (1683h), an
 * idle call that releases the time slice (1680h), MS-DOS 7 (4A33h), no
 * ANSI.SYS (1A00h), no DOSKEY (4800h), DOS's critical error handler (0500h),
 * no message tables (122Eh: ES:DI as given, ZF clear), 0502h's network and
 * lock messages and no other, the registry's file (1613h), the titles
 * (168Eh), the close command (168Fh), the extended memory driver (4300h) and
 * its entry (4310h). DPMI (1687h) is its host's to answer, before these: here
 * it is absent, as where there is no host. Any other call is DOS's, which says
 * it is not built.
 *
 * D3INFO's: a critical section entered and left (1681h, 1682h), which holds
 * nothing up here, since no other program shares the box; and no device with
 * an entry point of its own (1684h), where Windows 95 has some.
 *
 * A program that takes the close command (168Fh DX=0001, AX=0000 back) asks
 * now and then whether its window's close box was used (DH=01): AX=0000 once
 * it was, AX unchanged until then; it says it will end (DH=02) or that it
 * will not (DH=03, the question forgotten), each answered AX=0000, as D1CLOSE
 * saw it.
 *
 * DOS's own: the code page 437 (6601h), C: fixed (4408h), a drive's device
 * attributes 0840h, an unknown drive's error 15 (4409h), a character's capital
 * for its own programs (1213h).
 *
 * 65h's tables, which EDIT and CHOICE ask for, for the United States and code
 * page 437: the capitals of 80h to FFh, the same for file names, the sorting
 * order, and an empty double-byte table. D1SPY saw them answered with
 * AX=01B5h, the code page (PROVISIONAL: the tables themselves were not
 * measured).
 */
#include "multiplex.h"

#include "machine.h"

#define ROM_SEGMENT MACHINE_ROM_SEGMENT
/* Where the messages go in the ROM's segment, past its code and before its tables. */
#define MESSAGES_AT 0x1000U
#define OFFSET_MASK 0xFFFFU
/* What an INT leaves on the stack: IP, CS and the FLAGS. */
#define INT_FRAME 6U
#define CARRY 0x0001U
#define ZERO 0x0040U
#define TITLE_MAX 79U
#define ERROR_INVALID_DRIVE 0x000FU
#define DRIVE_C 3U
#define DRIVE_LAST 26U
#define DEVICE_ATTRIBUTES 0x0840U
#define CODE_PAGE 437U

typedef struct
{
    uint8_t code;
    uint8_t where;
    const char *text;
} Message;

/* 0502h's messages, with AL: as D1MPLX read them, CR LF where it showed two dots. */
/* clang-format off */
static const Message messages[] = {
    {0x28, 0x01, "The volume has been locked by another process and cannot be accessed\r\n"},
    {0x29, 0x01, "The volume lock or unlock operation the process is trying to perform is invalid"},
    {0x2A, 0x01, "The volume lock has been failed by another application or driver\r\nor because th"},
    {0x32, 0x01, "This request is not supported by the network. "},
    {0x33, 0x01, "The specified computer did not receive your request. Try again later. "},
    {0x34, 0x01, "A duplicate workgroup or computer name exists on the network."},
    {0x35, 0x01, "The computer name specified in the network path cannot be located. "},
    {0x36, 0x01, "The network is busy. "},
    {0x37, 0x00, "This device does not exist on the network. "},
    {0x38, 0x01, "The command limit for your protocol has been reached. "},
    {0x39, 0x01, "A network adapter hardware error has occurred. "},
    {0x3A, 0x01, "The network has responded incorrectly. "},
    {0x3B, 0x01, "A network error has occurred. "},
    {0x3C, 0x01, "The remote adapter being used is incompatible. "},
    {0x3D, 0x01, "Too many documents waiting to print. Wait until some have been printed."},
    {0x3E, 0x01, "Not enough disk space available for the print file. Delete some files."},
    {0x3F, 0x01, "The requested print file has been canceled. "},
    {0x40, 0x00, "This share has been deleted from the server."},
    {0x41, 0x00, "Network access is denied. Contact your network administrator for access rights."},
    {0x42, 0x01, "Network device type is incorrect. Be sure you typed it correctly."},
    {0x43, 0x01, "The share name was not found. Be sure you typed it correctly."},
    {0x44, 0x01, "Name limit for network adapter was exceeded. Quit some network programs."},
    {0x45, 0x01, "NetBIOS session limit for your protocol has been exceeded."},
    {0x46, 0x01, "File sharing has been paused temporarily on this server."},
    {0x47, 0x01, "This request is not accepted by the network. Try again later."},
    {0x48, 0x01, "Print or disk network connections have been paused temporarily."},
};
/* clang-format on */

#define MESSAGES (sizeof(messages) / sizeof(messages[0]))

static uint16_t message_at[MESSAGES];

/*
 * The capitals of 80h to FFh: an accented letter with no capital of its own takes
 * its plain one. This table and the next are MS-DOS 4.0's for country 1 and code
 * page 437, us_ucase and us_collate in its DEV/COUNTRY/MKCNTRY.ASM.
 */
/* clang-format off */
static const uint8_t uppercase[] = {
    0x80, 0x9A, 0x45, 0x41, 0x8E, 0x41, 0x8F, 0x80, 0x45, 0x45, 0x45, 0x49, 0x49, 0x49, 0x8E, 0x8F,
    0x90, 0x92, 0x92, 0x4F, 0x99, 0x4F, 0x55, 0x55, 0x59, 0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x9E, 0x9F,
    0x41, 0x49, 0x4F, 0x55, 0xA5, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xAB, 0xAC, 0xAD, 0xAE, 0xAF,
    0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xBB, 0xBC, 0xBD, 0xBE, 0xBF,
    0xC0, 0xC1, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xCB, 0xCC, 0xCD, 0xCE, 0xCF,
    0xD0, 0xD1, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xDB, 0xDC, 0xDD, 0xDE, 0xDF,
    0xE0, 0xE1, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xEB, 0xEC, 0xED, 0xEE, 0xEF,
    0xF0, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFB, 0xFC, 0xFD, 0xFE, 0xFF,
};
/* clang-format on */

/* Each character's place in sorting: case and accents folded, a few signs with the plain ones. */
/* clang-format off */
static const uint8_t collating[] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
    0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F,
    0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F,
    0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F,
    0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D, 0x4E, 0x4F,
    0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x5B, 0x5C, 0x5D, 0x5E, 0x5F,
    0x60, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D, 0x4E, 0x4F,
    0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x7B, 0x7C, 0x7D, 0x7E, 0x7F,
    0x43, 0x55, 0x45, 0x41, 0x41, 0x41, 0x41, 0x43, 0x45, 0x45, 0x45, 0x49, 0x49, 0x49, 0x41, 0x41,
    0x45, 0x41, 0x41, 0x4F, 0x4F, 0x4F, 0x55, 0x55, 0x59, 0x4F, 0x55, 0x24, 0x24, 0x24, 0x24, 0x24,
    0x41, 0x49, 0x4F, 0x55, 0x4E, 0x4E, 0xA6, 0xA7, 0x3F, 0xA9, 0xAA, 0xAB, 0xAC, 0x21, 0x22, 0x22,
    0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xBB, 0xBC, 0xBD, 0xBE, 0xBF,
    0xC0, 0xC1, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xCB, 0xCC, 0xCD, 0xCE, 0xCF,
    0xD0, 0xD1, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xDB, 0xDC, 0xDD, 0xDE, 0xDF,
    0xE0, 0x53, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xEB, 0xEC, 0xED, 0xEE, 0xEF,
    0xF0, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFB, 0xFC, 0xFD, 0xFE, 0xFF,
};
/* clang-format on */

/*
 * What a file's name can hold: characters 00h to FFh, but for 00h to 20h and
 * the fourteen listed. The table is MS-DOS 4.0's, FILE_CHAR_TAB in its
 * DOS/DOSMES.ASM.
 */
/* clang-format off */
static const uint8_t name_characters[] = {
    0x01, 0x00, 0xFF, 0x00, 0x00, 0x20, 0x02, 14,
    '.', '"', '/', '\\', '[', ']', ':', '|', '<', '>', '+', '=', ';', ',',
};
/* clang-format on */

/*
 * Where 65h's tables were laid: the capitals, the sorting order, a name's
 * characters, the double-byte table.
 */
static uint16_t uppercase_at;
static uint16_t collating_at;
static uint16_t name_characters_at;
static uint16_t dbcs_at;
/* And 38h's case-map routine after them. */
static uint16_t case_map_at;

/*
 * 38h's record for the United States, code page 437: the date as month,
 * day, year; "$" before the sum; "," and "." in numbers; "-" in dates, ":"
 * in times; two decimals; a 12-hour clock; the case-map routine's far
 * address at 12h, laid at the call; "," between a list's items.
 */
#define COUNTRY_MAP 0x12U
#define COUNTRY_US 1U
/* clang-format off */
static const uint8_t country_record[] = {
    0x00, 0x00, '$', 0x00, 0x00, 0x00, 0x00, ',', 0x00, '.', 0x00, '-', 0x00, ':', 0x00, 0x00,
    0x02, 0x00, 0x00, 0x00, 0x00, 0x00, ',', 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00,
};
/* clang-format on */

/* 6501h's: its number, the length of what follows, the country, the code page, 38h's record. */
#define EXTENDED_ID 0x01U
#define EXTENDED_LENGTH 1U
#define EXTENDED_COUNTRY 3U
#define EXTENDED_PAGE 5U
#define EXTENDED_RECORD 7U
/* A country or a code page asked for by no number: the one there is. */
#define CURRENT 0xFFFFU

static const char registry[] = "C:\\WINDOWS\\SYSTEM.DAT";

static void set_word(uint32_t *reg, uint16_t value)
{
    *reg = (*reg & 0xFFFF0000U) | value;
}

static void put_word(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t) (value & 0xFFU);
    at[1] = (uint8_t) (value >> 8);
}

static void set_flag(GuestRegs *regs, uint32_t flag, bool on)
{
    regs->eflags = on ? regs->eflags | flag : regs->eflags & ~flag;
}

static uint16_t length_of(const char *text)
{
    uint16_t length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static void copy_text(char *to, const char *from, uint16_t size)
{
    uint16_t at = 0;

    while (from[at] != '\0' && at + 1U < size) {
        to[at] = from[at];
        at++;
    }
    to[at] = '\0';
}

bool multiplex_start(DosMultiplex *multiplex, Vm *vm, const char *app_title, const char *vm_title)
{
    uint16_t at = MESSAGES_AT;

    copy_text(multiplex->app_title, app_title, sizeof(multiplex->app_title));
    copy_text(multiplex->vm_title, vm_title, sizeof(multiplex->vm_title));
    multiplex->close_aware = false;
    multiplex->close_asked = false;
    multiplex->hides_windows = false;
    for (uint32_t i = 0; i < MESSAGES; i++) {
        uint16_t length = (uint16_t) (length_of(messages[i].text) + 1U);

        if (!cpu_write(vm, ROM_SEGMENT, at, messages[i].text, length)) {
            return false;
        }
        message_at[i] = at;
        at = (uint16_t) (at + length);
    }

    /* Each table after its length, as 65h's tables are laid out; the double-byte one empty. */
    static const uint8_t no_dbcs[] = {0, 0, 0, 0};

    uppercase_at = at;
    collating_at = (uint16_t) (uppercase_at + 2U + sizeof(uppercase));
    name_characters_at = (uint16_t) (collating_at + 2U + sizeof(collating));
    dbcs_at = (uint16_t) (name_characters_at + 2U + sizeof(name_characters));
    case_map_at = (uint16_t) (dbcs_at + sizeof(no_dbcs));

    /*
     * The case-map routine: AL from 80h up through the capitals table, AL
     * below it as it came. CMP AL,80h; JB to the RETF; PUSH BX; MOV BX, the
     * table less 80h; XLAT CS:; POP BX; RETF.
     */
    uint16_t base = (uint16_t) (uppercase_at + 2U - 0x80U);
    const uint8_t case_map[] = {
        0x3C, 0x80, 0x72, 0x07, 0x53, 0xBB, (uint8_t) (base & 0xFFU), (uint8_t) (base >> 8),
        0x2E, 0xD7, 0x5B, 0xCB};

    return cpu_write(vm, ROM_SEGMENT, case_map_at, case_map, sizeof(case_map)) &&
           cpu_write16(vm, ROM_SEGMENT, uppercase_at, sizeof(uppercase)) &&
           cpu_write(vm, ROM_SEGMENT, (uint16_t) (uppercase_at + 2U), uppercase,
                     sizeof(uppercase)) &&
           cpu_write16(vm, ROM_SEGMENT, collating_at, sizeof(collating)) &&
           cpu_write(vm, ROM_SEGMENT, (uint16_t) (collating_at + 2U), collating,
                     sizeof(collating)) &&
           cpu_write16(vm, ROM_SEGMENT, name_characters_at, sizeof(name_characters)) &&
           cpu_write(vm, ROM_SEGMENT, (uint16_t) (name_characters_at + 2U), name_characters,
                     sizeof(name_characters)) &&
           cpu_write(vm, ROM_SEGMENT, dbcs_at, no_dbcs, sizeof(no_dbcs));
}

/* A title into ES:DI, CX bytes at most; AX 1. */
static void give_text(Vm *vm, GuestRegs *regs, const char *text)
{
    uint16_t room = (uint16_t) (regs->ecx & OFFSET_MASK);
    uint16_t length = length_of(text);
    uint8_t nul = 0;

    if (room == 0) {
        return;
    }
    if (length >= room) {
        length = (uint16_t) (room - 1U);
    }
    (void) cpu_write(vm, regs->es, cpu_offset(vm, regs->edi), text, length);
    (void) cpu_write(vm, regs->es, cpu_offset(vm, regs->edi + length), &nul, 1);
}

/* A title the program gives, ASCIIZ at ES:DI. */
static void take_text(Vm *vm, const GuestRegs *regs, char *to, uint16_t size)
{
    uint16_t at = 0;

    while (at + 1U < size) {
        char c = 0;

        if (!cpu_read(vm, regs->es, cpu_offset(vm, regs->edi + at), &c, 1) || c == 0) {
            break;
        }
        to[at++] = c;
    }
    to[at] = '\0';
}

static multiplex_call_t titles(DosMultiplex *multiplex, Vm *vm, GuestRegs *regs)
{
    switch (regs->edx & OFFSET_MASK) {
    case 0x0000:
        take_text(vm, regs, multiplex->app_title, sizeof(multiplex->app_title));
        set_word(&regs->eax, 1);
        return MultiplexTitled;
    case 0x0001:
        take_text(vm, regs, multiplex->vm_title, sizeof(multiplex->vm_title));
        set_word(&regs->eax, 1);
        return MultiplexTitled;
    case 0x0002:
        give_text(vm, regs, multiplex->app_title);
        set_word(&regs->eax, 1);
        return MultiplexAnswered;
    case 0x0003:
        give_text(vm, regs, multiplex->vm_title);
        set_word(&regs->eax, 1);
        return MultiplexAnswered;
    default:
        set_word(&regs->eax, 0);
        return MultiplexAnswered;
    }
}

static multiplex_call_t close_command(DosMultiplex *multiplex, GuestRegs *regs)
{
    switch ((regs->edx >> 8) & 0xFFU) {
    case 0x00:
        multiplex->close_aware = (regs->edx & 0xFFU) != 0;
        set_word(&regs->eax, 0);
        return MultiplexCloseAware;
    case 0x01:
        if (multiplex->close_aware && multiplex->close_asked) {
            set_word(&regs->eax, 0);
        }
        return MultiplexAnswered;
    /* The program says it will end: the close goes on waiting until it does. */
    case 0x02:
        set_word(&regs->eax, 0);
        return MultiplexAnswered;
    case 0x03:
        multiplex->close_asked = false;
        set_word(&regs->eax, 0);
        return MultiplexAnswered;
    default:
        return MultiplexAnswered;
    }
}

static multiplex_call_t message(GuestRegs *regs)
{
    uint8_t code = (uint8_t) (regs->ebx & 0xFFU);

    for (uint32_t i = 0; i < MESSAGES; i++) {
        if (messages[i].code == code) {
            set_word(&regs->eax, (uint16_t) (0x0500U | messages[i].where));
            regs->es = ROM_SEGMENT;
            set_word(&regs->edi, message_at[i]);
            set_flag(regs, CARRY, false);
            return MultiplexAnswered;
        }
    }
    set_flag(regs, CARRY, true);

    return MultiplexAnswered;
}

/* A character's capital, as a file name has it. */
static uint8_t capital_of(uint8_t c)
{
    if (c >= 0x80U) {
        return uppercase[c - 0x80U];
    }

    return c >= 'a' && c <= 'z' ? (uint8_t) (c - 'a' + 'A') : c;
}

/*
 * 1213h, DOS's own: the word the caller has pushed, its low byte's capital in
 * place of it, into AX; the stack stays as it is (PROVISIONAL). COMMAND.COM
 * has the answer to "Terminate batch job (Y/N)?" from it. A handler that
 * chained to DOS's stub left the INT's frame above the word.
 */
static multiplex_call_t capital_word(Vm *vm, GuestRegs *regs)
{
    uint32_t at = regs->esp + (regs->cs == ROM_SEGMENT ? INT_FRAME : 0U);
    uint16_t word;

    if (!cpu_read16(vm, regs->ss, at & OFFSET_MASK, &word)) {
        return MultiplexNotOurs;
    }
    set_word(&regs->eax, (uint16_t) ((word & 0xFF00U) | capital_of((uint8_t) (word & 0xFFU))));

    return MultiplexAnswered;
}

multiplex_call_t multiplex_call(DosMultiplex *multiplex, Vm *vm, GuestRegs *regs)
{
    switch (regs->eax & OFFSET_MASK) {
    case 0x1600:
        if (!multiplex->hides_windows) {
            set_word(&regs->eax, 0x0004);
        }
        return MultiplexAnswered;
    case 0x160A:
        if (multiplex->hides_windows) {
            return MultiplexAnswered;
        }
        set_word(&regs->eax, 0x0000);
        set_word(&regs->ebx, 0x0400);
        set_word(&regs->ecx, 0x0003);
        return MultiplexAnswered;
    case 0x1680:
        set_word(&regs->eax, 0x1600);
        return MultiplexIdle;
    case 0x1681:
    case 0x1682:
        set_word(&regs->eax, 0x1600);
        return MultiplexAnswered;
    case 0x1683:
        set_word(&regs->eax, 0x1600);
        set_word(&regs->ebx, 0x0002);
        return MultiplexAnswered;
    case 0x1684:
        regs->es = 0;
        cpu_answer(vm, &regs->edi, 0);
        return MultiplexAnswered;
    case 0x4300:
        regs->eax = (regs->eax & ~0xFFU) | 0x80U;
        return MultiplexAnswered;
    case 0x4310:
        regs->es = MACHINE_ROM_SEGMENT;
        set_word(&regs->ebx, MACHINE_ROM_XMS);
        return MultiplexAnswered;
    case 0x1687:
    case 0x1A00:
    case 0x4800:
        return MultiplexAnswered;
    case 0x4A33:
        set_word(&regs->eax, 0x0000);
        set_word(&regs->edx, 0x21EC);
        set_word(&regs->esi, 0x223A);
        return MultiplexAnswered;
    case 0x0500:
        set_word(&regs->eax, 0x05FF);
        return MultiplexAnswered;
    case 0x0502:
        return message(regs);
    case 0x1213:
        return capital_word(vm, regs);
    /*
     * No message tables: ES:DI stay as the caller left them, 0 from D1MPLX
     * and from MORE's and CHOICE's gets, MORE's own from its DL=08h. AX is
     * 08A7h when DH is 0, as D1MPLX asked, and kept otherwise: MORE and
     * CHOICE asked with DH=2Ah and 0Ch and made each next call with the AX
     * the last one left (D1SPY; PROVISIONAL: whether DH or BX decides is
     * unmeasured).
     */
    case 0x122E:
        if (((regs->edx >> 8) & 0xFFU) == 0) {
            set_word(&regs->eax, 0x08A7);
        }
        set_flag(regs, ZERO, false);
        return MultiplexAnswered;
    case 0x1613:
        give_text(vm, regs, registry);
        set_word(&regs->eax, 0x0000);
        return MultiplexAnswered;
    case 0x168E:
        return titles(multiplex, vm, regs);
    case 0x168F:
        return close_command(multiplex, regs);
    /*
     * What COMMAND.COM asks and Windows 95's box let through, its registers
     * back as they went (D2's C1.11): DOSKEY's 4810h before every typed
     * line, the installable commands' AE00h and AE01h before every command,
     * 1902h before every batch line, COMMAND.COM's own 5500h, APPEND's B700h,
     * B707h and B711h. Windows 95 answered 1611h and 4A04h with 0000h, which
     * this box leaves out: COMMAND.COM goes on with its own defaults
     * (PROVISIONAL, B8).
     */
    case 0x4810:
    case 0xAE00:
    case 0xAE01:
    case 0x1902:
    case 0x5500:
    case 0xB700:
    case 0xB707:
    case 0xB711:
    case 0x1611:
    case 0x4A04:
        return MultiplexAnswered;
    /*
     * The HMA's room, which COMMAND.COM asks DOS 5's way once 4A04h has gone
     * unanswered, DOS being in the HMA by 3306h as on Windows 95. There is no
     * HMA here: none is free (4A01h's BX 0) and none is given, ES:DI
     * FFFF:FFFF as DOS answers with no room (PROVISIONAL, B8: Windows 95's
     * box has an HMA).
     */
    case 0x4A01:
        set_word(&regs->ebx, 0x0000);
        regs->es = 0xFFFF;
        set_word(&regs->edi, 0xFFFF);
        return MultiplexAnswered;
    case 0x4A02:
        regs->es = 0xFFFF;
        set_word(&regs->edi, 0xFFFF);
        return MultiplexAnswered;
    default:
        return MultiplexNotOurs;
    }
}

/* 65h's pointer to a table: its number, then its place, five bytes into ES:DI (a smaller buffer refused, error 1). */
static bool give_table(Vm *vm, GuestRegs *regs, uint16_t at)
{
    uint8_t pointer[5] = {(uint8_t) (regs->eax & 0xFFU), (uint8_t) (at & 0xFFU), (uint8_t) (at >> 8),
                          (uint8_t) (ROM_SEGMENT & 0xFFU), (uint8_t) (ROM_SEGMENT >> 8)};

    if ((regs->ecx & OFFSET_MASK) < sizeof(pointer) ||
        !cpu_write(vm, regs->es, cpu_offset(vm, regs->edi), pointer, sizeof(pointer))) {
        set_word(&regs->eax, 0x0001);
        set_flag(regs, CARRY, true);
        return true;
    }
    set_word(&regs->eax, CODE_PAGE);
    set_word(&regs->ecx, sizeof(pointer));
    set_flag(regs, CARRY, false);

    return true;
}

/* The country's record as a call gives it, with its case-map routine's far address. */
static void fill_record(uint8_t *record)
{
    for (uint32_t i = 0; i < sizeof(country_record); i++) {
        record[i] = country_record[i];
    }
    record[COUNTRY_MAP] = (uint8_t) (case_map_at & 0xFFU);
    record[COUNTRY_MAP + 1U] = (uint8_t) (case_map_at >> 8);
    record[COUNTRY_MAP + 2U] = (uint8_t) (ROM_SEGMENT & 0xFFU);
    record[COUNTRY_MAP + 3U] = (uint8_t) (ROM_SEGMENT >> 8);
}

/*
 * 6501h: 38h's record with its country and code page before it, as much of
 * it as CX has room for, which its length word then says: a program that
 * wants the two numbers alone asks for 7 bytes. The current country and
 * code page alone are known, by their own numbers or as FFFFh, others
 * refused as 38h does. PROVISIONAL: MS-DOS's, not measured on Windows 95.
 */
static bool extended_country(Vm *vm, GuestRegs *regs)
{
    uint8_t info[EXTENDED_RECORD + sizeof(country_record)];
    uint16_t page = (uint16_t) (regs->ebx & OFFSET_MASK);
    uint16_t code = (uint16_t) (regs->edx & OFFSET_MASK);
    uint16_t size = (uint16_t) (regs->ecx & OFFSET_MASK);
    uint16_t error = 0;

    if (size > sizeof(info)) {
        size = sizeof(info);
    }
    put_word(&info[EXTENDED_LENGTH], (uint16_t) (size - EXTENDED_COUNTRY));
    info[0] = EXTENDED_ID;
    put_word(&info[EXTENDED_COUNTRY], COUNTRY_US);
    put_word(&info[EXTENDED_PAGE], CODE_PAGE);
    fill_record(&info[EXTENDED_RECORD]);
    if ((code != CURRENT && code != COUNTRY_US) || (page != CURRENT && page != CODE_PAGE)) {
        error = 0x0002;
    } else if (size < EXTENDED_PAGE ||
               !cpu_write(vm, regs->es, cpu_offset(vm, regs->edi), info, size)) {
        error = 0x0001;
    }
    set_word(&regs->eax, error != 0 ? error : CODE_PAGE);
    set_flag(regs, CARRY, error != 0);
    if (error == 0) {
        set_word(&regs->ecx, size);
    }

    return true;
}

/*
 * 38h: the United States' record at DS:DX, AX and BX its country code, 1
 * (D2's spy: 3800h before every prompt). Another country's would come from
 * COUNTRY.SYS, which the box does not read: refused as one DOS has no record
 * for (PROVISIONAL, B8).
 */
static bool country(Vm *vm, GuestRegs *regs)
{
    uint8_t asked = (uint8_t) (regs->eax & 0xFFU);
    uint16_t code = asked == 0xFFU ? (uint16_t) (regs->ebx & OFFSET_MASK) : asked;
    uint8_t record[sizeof(country_record)];

    if (code != 0 && code != COUNTRY_US) {
        set_word(&regs->eax, 0x0002);
        set_flag(regs, CARRY, true);
        return true;
    }
    fill_record(record);
    (void) cpu_write(vm, regs->ds, cpu_offset(vm, regs->edx), record, sizeof(record));
    set_word(&regs->eax, COUNTRY_US);
    set_word(&regs->ebx, COUNTRY_US);
    set_flag(regs, CARRY, false);

    return true;
}

bool multiplex_dos_call(Vm *vm, GuestRegs *regs)
{
    uint8_t drive = (uint8_t) (regs->ebx & 0xFFU);

    /* DX FFFFh sets the country instead: not built. */
    if (((regs->eax >> 8) & 0xFFU) == 0x38U && (regs->edx & OFFSET_MASK) != 0xFFFFU) {
        return country(vm, regs);
    }
    switch (regs->eax & OFFSET_MASK) {
    /*
     * The character that starts a switch, "/" whatever was set since DOS 5
     * (PROVISIONAL: MS-DOS's way, not measured on Windows 95).
     */
    case 0x3700:
        regs->edx = (regs->edx & ~0xFFU) | '/';
        return true;
    /*
     * The double-byte lead bytes' ranges at DS:SI: none, the table 6507h
     * names, past its length. AL 00h, AX as it came (D2's spy).
     */
    case 0x6300:
        regs->ds = ROM_SEGMENT;
        set_word(&regs->esi, (uint16_t) (dbcs_at + 2U));
        set_flag(regs, CARRY, false);
        return true;
    /*
     * The interim console flag of DOS 4's double-byte input, which
     * COMMAND.COM reads before DEL's question: this box has no such input,
     * so a flag set is kept nowhere and it reads off (PROVISIONAL: D2's spy
     * kept only 6300h).
     */
    case 0x6301:
        regs->eax &= ~0xFFU;
        set_flag(regs, CARRY, false);
        return true;
    case 0x6302:
        regs->eax &= ~0xFFU;
        regs->edx &= ~0xFFU;
        set_flag(regs, CARRY, false);
        return true;
    /*
     * Whether DL's character answers yes (AX 1) or no (0), else 2: the US
     * country's Y and N in either case, as DEL's "Are you sure (Y/N)?" took
     * a Y from a file (D2's T24).
     */
    case 0x6523: {
        uint8_t letter = (uint8_t) ((regs->edx & 0xFFU) | 0x20U);

        set_word(&regs->eax, letter == 'y' ? 1U : (letter == 'n' ? 0U : 2U));
        set_flag(regs, CARRY, false);
        return true;
    }
    case 0x6501:
        return extended_country(vm, regs);
    case 0x6502:
    case 0x6504:
        return give_table(vm, regs, uppercase_at);
    /*
     * The small letters, which FreeDOS's COMMAND.COM asks for as it starts:
     * there is no such table for this country, and DOS refuses one it lacks as
     * a function it does not know.
     */
    case 0x6503:
        set_word(&regs->eax, 0x0001);
        set_flag(regs, CARRY, true);
        return true;
    case 0x6505:
        return give_table(vm, regs, name_characters_at);
    case 0x6506:
        return give_table(vm, regs, collating_at);
    case 0x6507:
        return give_table(vm, regs, dbcs_at);
    /*
     * The redirected printer's mode and its flush, before every prompt:
     * refused, as Windows 95's box refused them to COMMAND.COM (D2's C1.11).
     */
    case 0x5D08:
    case 0x5D09:
        set_word(&regs->eax, 0x0001);
        set_flag(regs, CARRY, true);
        return true;
    /* A device's generic call: refused, as Windows 95's box refused MORE's CON display query (D1SPY). */
    case 0x440C:
        set_word(&regs->eax, 0x0001);
        set_flag(regs, CARRY, true);
        return true;
    case 0x6601:
        set_word(&regs->ebx, CODE_PAGE);
        set_word(&regs->edx, CODE_PAGE);
        set_flag(regs, CARRY, false);
        return true;
    case 0x4408:
    case 0x4409:
        if (drive > DRIVE_LAST || (drive != 0 && drive != DRIVE_C)) {
            set_word(&regs->eax, ERROR_INVALID_DRIVE);
            set_flag(regs, CARRY, true);
            return true;
        }
        if ((regs->eax & 0xFFU) == 0x08U) {
            set_word(&regs->eax, 0x0001);
        } else {
            set_word(&regs->eax, 0x0000);
            set_word(&regs->edx, DEVICE_ATTRIBUTES);
        }
        set_flag(regs, CARRY, false);
        return true;
    default:
        return false;
    }
}
