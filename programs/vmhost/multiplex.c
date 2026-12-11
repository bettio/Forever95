/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The answers Windows 95's DOS box gave D1MPLX (ANSWERS-D1 section 3): enhanced
 * mode 4.00 (1600h), Windows 4.00 retail (160Ah), the VM's id 2 (1683h), an
 * idle call that releases the time slice (1680h), MS-DOS 7 (4A33h), no
 * ANSI.SYS (1A00h), no DOSKEY (4800h), DOS's critical error handler (0500h),
 * no message tables (122Eh: AX=08A7, ES:DI 0, ZF clear), 0502h's network and
 * lock messages and no other, the registry's file (1613h), the titles
 * (168Eh), the close command (168Fh). DPMI (1687h) and XMS (4300h)
 * are not here, which a DOS box under Windows 95 has: what asks for them is
 * told they are absent. Any other call is DOS's, which says it is not built.
 *
 * A program that takes the close command (168Fh DX=0001, AX=0000 back) asks
 * now and then whether its window's close box was used (DH=01): AX=0000 once
 * it was, AX unchanged until then; it says it will end (DH=02) or that it
 * will not (DH=03, the question forgotten), each answered AX=0000, as D1CLOSE
 * saw it.
 *
 * DOS's own: the code page 437 (6601h), C: fixed (4408h), a drive's device
 * attributes 0840h, an unknown drive's error 15 (4409h).
 */
#include "multiplex.h"

#define ROM_SEGMENT 0xF000U
/* Where the messages go in the ROM's segment, past its code and before its tables. */
#define MESSAGES_AT 0x1000U
#define OFFSET_MASK 0xFFFFU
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

static const char registry[] = "C:\\WINDOWS\\SYSTEM.DAT";

static void set_word(uint32_t *reg, uint16_t value)
{
    *reg = (*reg & 0xFFFF0000U) | value;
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

bool multiplex_start(DosMultiplex *multiplex, Vm *vm, const char *name)
{
    uint16_t at = MESSAGES_AT;

    copy_text(multiplex->app_title, name, sizeof(multiplex->app_title));
    multiplex->vm_title[0] = '\0';
    multiplex->close_aware = false;
    multiplex->close_asked = false;
    multiplex->close_acknowledged = false;
    for (uint32_t i = 0; i < MESSAGES; i++) {
        uint16_t length = (uint16_t) (length_of(messages[i].text) + 1U);

        if (!cpu_write(vm, ROM_SEGMENT, at, messages[i].text, length)) {
            return false;
        }
        message_at[i] = at;
        at = (uint16_t) (at + length);
    }

    return true;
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
    (void) cpu_write(vm, regs->es, (uint16_t) (regs->edi & OFFSET_MASK), text, length);
    (void) cpu_write(vm, regs->es, (uint16_t) ((regs->edi + length) & OFFSET_MASK), &nul, 1);
}

/* A title the program gives, ASCIIZ at ES:DI. */
static void take_text(Vm *vm, const GuestRegs *regs, char *to, uint16_t size)
{
    uint16_t at = 0;

    while (at + 1U < size) {
        char c = 0;

        if (!cpu_read(vm, regs->es, (uint16_t) ((regs->edi + at) & OFFSET_MASK), &c, 1) || c == 0) {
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
        return multiplex->close_aware ? MultiplexCloseAware : MultiplexAnswered;
    case 0x01:
        if (multiplex->close_aware && multiplex->close_asked) {
            set_word(&regs->eax, 0);
        }
        return MultiplexAnswered;
    case 0x02:
        multiplex->close_acknowledged = multiplex->close_asked;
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

multiplex_call_t multiplex_call(DosMultiplex *multiplex, Vm *vm, GuestRegs *regs)
{
    switch (regs->eax & OFFSET_MASK) {
    case 0x1600:
        set_word(&regs->eax, 0x0004);
        return MultiplexAnswered;
    case 0x160A:
        set_word(&regs->eax, 0x0000);
        set_word(&regs->ebx, 0x0400);
        set_word(&regs->ecx, 0x0003);
        return MultiplexAnswered;
    case 0x1680:
        set_word(&regs->eax, 0x1600);
        return MultiplexIdle;
    case 0x1683:
        set_word(&regs->eax, 0x1600);
        set_word(&regs->ebx, 0x0002);
        return MultiplexAnswered;
    case 0x1687:
    case 0x4300:
    case 0x4310:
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
    case 0x122E:
        set_word(&regs->eax, 0x08A7);
        regs->es = 0;
        set_word(&regs->edi, 0);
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
    default:
        return MultiplexNotOurs;
    }
}

bool multiplex_dos_call(Vm *vm, GuestRegs *regs)
{
    uint8_t drive = (uint8_t) (regs->ebx & 0xFFU);

    (void) vm;
    switch (regs->eax & OFFSET_MASK) {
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
