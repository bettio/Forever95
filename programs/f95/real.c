/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Every call F95 makes into the BIOS, the XMS driver and the VBE BIOS, each
 * in one place; its DOS calls are the runtime's (programs/dos16). Built with
 * -m16: a pointer is an offset in F95's one segment, which DS, ES and SS all
 * hold, so a buffer passed in DX, SI or DI is where the BIOS looks for it.
 */

#include "f95_real.h"

#include <stdbool.h>
#include <stdint.h>

#define SMAP 0x534D4150U
#define VBE_OK 0x004FU
#define VBE_LINEAR_FRAMEBUFFER 0x4000U

bool f95_bios_memory_map(uint32_t *cursor, uint8_t entry[24], uint32_t *size)
{
    uint32_t eax;
    uint32_t ebx = *cursor;
    uint32_t ecx = 24;
    uint32_t edx = SMAP;
    bool failed;

    __asm__ volatile("int $0x15"
                     : "=@ccc"(failed), "=a"(eax), "+b"(ebx), "+c"(ecx), "+d"(edx)
                     : "a"(0xE820U), "D"(entry)
                     : "memory");
    if (failed || eax != SMAP) {
        return false;
    }
    *cursor = ebx;
    *size = ecx;

    return true;
}

bool f95_bios_move(uint8_t table[48], uint32_t words)
{
    uint32_t ax;
    bool failed;

    __asm__ volatile("int $0x15"
                     : "=@ccc"(failed), "=a"(ax)
                     : "a"(0x8700U), "c"(words), "S"(table)
                     : "memory");

    return !failed && (ax & 0xFF00U) == 0;
}

bool f95_bios_a20(void)
{
    uint32_t ax;
    bool failed;

    __asm__ volatile("int $0x15" : "=@ccc"(failed), "=a"(ax) : "a"(0x2401U) : "memory");

    return !failed && (ax & 0xFF00U) == 0;
}

/* The fast gate: bit 1 opens A20, and bit 0, which would reset the machine, stays clear. */
void f95_port_92_a20(void)
{
    uint8_t value;

    __asm__ volatile("inb $0x92, %0" : "=a"(value));
    value = (uint8_t) ((value | 0x02U) & ~0x01U);
    __asm__ volatile("outb %0, $0x92" : : "a"(value));
}

/* A pause of about a microsecond: a write to the POST port, as PCs' boot code has long used. */
void f95_io_delay(void)
{
    __asm__ volatile("outb %%al, $0x80" : : "a"(0));
}

#define KBC_DATA_PORT 0x60U
#define KBC_STATUS_PORT 0x64U
#define KBC_COMMAND_PORT 0x64U

#define KBC_STATUS_WAITING 0x01U
#define KBC_STATUS_BUSY 0x02U
#define KBC_STATUS_MOUSE 0x20U

#define KBC_KEYBOARD_OFF 0xADU
#define KBC_KEYBOARD_ON 0xAEU
#define KBC_READ_OUTPUT 0xD0U
#define KBC_WRITE_OUTPUT 0xD1U
#define KBC_END_SEQUENCE 0xFFU

#define KBC_OUTPUT_NO_RESET 0x01U
#define KBC_OUTPUT_A20 0x02U
/* What IBM's AT has at rest with the line open. */
#define KBC_OUTPUT_AT_REST 0xDFU

/*
 * A quarter of a second where a pause is shortest, so that even there a slow
 * controller gets more than its 100 milliseconds.
 */
#define KBC_WAIT_PAUSES 500000U

static uint8_t port_in(uint16_t port)
{
    uint8_t value;

    __asm__ volatile("inb %1, %0" : "=a"(value) : "Nd"(port));

    return value;
}

static void port_out(uint16_t port, uint8_t value)
{
    __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

static uint32_t interrupts_off(void)
{
    uint32_t flags;

    __asm__ volatile("pushfl\n\t"
                     "popl %0\n\t"
                     "cli"
                     : "=r"(flags)
                     :
                     : "cc", "memory");

    return flags;
}

static void interrupts_restore(uint32_t flags)
{
    __asm__ volatile("pushl %0\n\t"
                     "popfl"
                     :
                     : "r"(flags)
                     : "cc", "memory");
}

static bool kbc_wait_ready(void)
{
    uint8_t status = port_in(KBC_STATUS_PORT);
    uint32_t pauses = 0U;

    /* Some controllers take no command while a byte of theirs waits, so it has to go too. */
    while ((status & (KBC_STATUS_WAITING | KBC_STATUS_BUSY)) != 0U && pauses < KBC_WAIT_PAUSES) {
        if ((status & KBC_STATUS_WAITING) != 0U) {
            (void) port_in(KBC_DATA_PORT);
        }
        /* The controller needs a moment before its status shows that a byte is gone. */
        f95_io_delay();
        status = port_in(KBC_STATUS_PORT);
        pauses++;
    }

    /* Only the busy bit forbids writing; an odd controller may never clear the other one. */
    return (status & KBC_STATUS_BUSY) == 0U;
}

static bool kbc_write(uint16_t port, uint8_t value)
{
    if (!kbc_wait_ready()) {
        return false;
    }
    port_out(port, value);

    return true;
}

static bool kbc_read_output(uint8_t *state)
{
    if (!kbc_write(KBC_COMMAND_PORT, KBC_READ_OUTPUT)) {
        return false;
    }

    /* Waiting for the controller to be ready would drop the answer, so this wait is its own. */
    uint8_t status = port_in(KBC_STATUS_PORT);
    uint32_t pauses = 0U;

    while ((status & (KBC_STATUS_WAITING | KBC_STATUS_MOUSE)) != KBC_STATUS_WAITING &&
           pauses < KBC_WAIT_PAUSES) {
        if ((status & KBC_STATUS_WAITING) != 0U) {
            (void) port_in(KBC_DATA_PORT);
        }
        f95_io_delay();
        status = port_in(KBC_STATUS_PORT);
        pauses++;
    }

    if ((status & (KBC_STATUS_WAITING | KBC_STATUS_MOUSE)) == KBC_STATUS_WAITING) {
        *state = port_in(KBC_DATA_PORT);
        return true;
    }

    /* Some imitations take the question and never answer it, but can still open the line. */
    *state = KBC_OUTPUT_AT_REST;

    return (status & KBC_STATUS_BUSY) == 0U;
}

static bool kbc_open_line_alone(void)
{
    uint8_t state;

    if (!kbc_read_output(&state)) {
        return false;
    }
    state = (uint8_t) (state | KBC_OUTPUT_NO_RESET | KBC_OUTPUT_A20);

    return kbc_write(KBC_COMMAND_PORT, KBC_WRITE_OUTPUT) && kbc_write(KBC_DATA_PORT, state) &&
           kbc_wait_ready();
}

static bool kbc_open_line_standard(void)
{
    /* The last byte is written only once the new state was taken, so it tells of that too. */
    return kbc_write(KBC_COMMAND_PORT, KBC_WRITE_OUTPUT) &&
           kbc_write(KBC_DATA_PORT, KBC_OUTPUT_AT_REST) &&
           kbc_write(KBC_COMMAND_PORT, KBC_END_SEQUENCE);
}

/*
 * There are two ways because neither suits every PC. The first changes the A20 line
 * alone and leaves the keyboard's and the mouse's bits as they are, but a controller may
 * ignore any state but DFh and DDh. The second is the fixed sequence that they all know,
 * from Intel's datasheet of the 6300ESB I/O Controller Hub. The time that a byte is given
 * follows the USB PC Legacy Compatibility Specification 0.9 (5.6), which allows a
 * controller 100 milliseconds. Interrupts stay off meanwhile, for the BIOS's own would
 * read the keyboard's bytes.
 */
bool f95_8042_a20(bool standard)
{
    uint32_t flags = interrupts_off();
    bool taken = false;

    if (standard) {
        taken = kbc_open_line_standard();
    } else if (kbc_write(KBC_COMMAND_PORT, KBC_KEYBOARD_OFF)) {
        taken = kbc_open_line_alone();
        /* The line's state is settled by now, so a failure here does not change the answer. */
        (void) kbc_write(KBC_COMMAND_PORT, KBC_KEYBOARD_ON);
    }
    interrupts_restore(flags);

    return taken;
}

uint32_t f95_bios_ticks(void)
{
    uint32_t ticks;

    /* One 32-bit read, so that the clock's interrupt cannot fall between two halves. */
    __asm__ volatile("pushw %%es\n\t"
                     "xorl %0, %0\n\t"
                     "movw %w0, %%es\n\t"
                     "movl %%es:0x046C, %0\n\t"
                     "popw %%es"
                     : "=r"(ticks)
                     :
                     : "cc");

    return ticks;
}

/*
 * Whether A20 is on: with it off, the byte at FFFF:0510 is the one at
 * 0000:0500, so writing the low one changes it. The low one is put back.
 */
bool f95_a20_on(void)
{
    uint32_t equal;

    __asm__ volatile("push %%es\n\t"
                     "push %%fs\n\t"
                     "xorl %%eax, %%eax\n\t"
                     "movw %%ax, %%es\n\t"
                     "movw $0xFFFF, %%ax\n\t"
                     "movw %%ax, %%fs\n\t"
                     "movb %%es:0x0500, %%dl\n\t"
                     "movb %%fs:0x0510, %%dh\n\t"
                     "movb %%dh, %%al\n\t"
                     "notb %%al\n\t"
                     "movb %%al, %%es:0x0500\n\t"
                     "movb %%fs:0x0510, %%al\n\t"
                     "movb %%dl, %%es:0x0500\n\t"
                     "xorl %0, %0\n\t"
                     "cmpb %%dh, %%al\n\t"
                     "sete %b0\n\t"
                     "pop %%fs\n\t"
                     "pop %%es"
                     : "=&q"(equal)
                     :
                     : "eax", "edx", "cc", "memory");

    return equal != 0;
}

/* Conventional memory, in KB (INT 12h), which every BIOS gives. */
uint32_t f95_bios_conventional_kb(void)
{
    uint32_t ax;

    __asm__ volatile("int $0x12" : "=a"(ax) : : "memory");

    return ax & 0xFFFFU;
}

/*
 * INT 15h E801h, before E820h: the KB between 1 MB and 16 MB and the 64 KB
 * blocks above 16 MB. Some BIOSes answer in CX and DX instead of AX and BX.
 */
bool f95_bios_e801(uint32_t *below_16m_kb, uint32_t *above_16m_blocks)
{
    uint32_t ax;
    uint32_t bx;
    uint32_t cx = 0;
    uint32_t dx = 0;
    bool failed;

    __asm__ volatile("int $0x15"
                     : "=@ccc"(failed), "=a"(ax), "=b"(bx), "+c"(cx), "+d"(dx)
                     : "a"(0xE801U)
                     : "memory");
    if (failed || (ax & 0xFF00U) == 0x8600U) {
        return false;
    }
    if ((ax & 0xFFFFU) == 0 && (bx & 0xFFFFU) == 0) {
        ax = cx;
        bx = dx;
    }
    *below_16m_kb = ax & 0xFFFFU;
    *above_16m_blocks = bx & 0xFFFFU;

    return *below_16m_kb != 0;
}

/* INT 15h 88h, the oldest: the KB above 1 MB, at most 64 MB. */
bool f95_bios_extended_kb(uint32_t *kb)
{
    uint32_t ax;
    bool failed;

    __asm__ volatile("int $0x15" : "=@ccc"(failed), "=a"(ax) : "a"(0x8800U) : "memory");
    *kb = ax & 0xFFFFU;

    return !failed && *kb != 0;
}

F95Vector f95_vector(uint32_t number)
{
    F95Vector vector = {number, 0};

    dos16_far_read(number * 4U, &vector.handler, sizeof(vector.handler));

    return vector;
}

/* One store: an interrupt meanwhile finds the old handler or the new one, never half of each. */
void f95_vector_put(F95Vector vector)
{
    __asm__ volatile("pushw %%es\n\t"
                     "movw %w2, %%es\n\t"
                     "movl %1, %%es:(%0)\n\t"
                     "popw %%es"
                     :
                     : "r"(vector.number * 4U), "r"(vector.handler), "r"(0U)
                     : "memory");
}

bool f95_xms_find(void)
{
    uint32_t ax;
    uint16_t segment;
    uint32_t offset;

    __asm__ volatile("int $0x2F" : "=a"(ax) : "a"(0x4300U) : "cc");
    if ((ax & 0xFFU) != 0x80U) {
        return false;
    }
    __asm__ volatile("pushw %%es\n\t"
                     "int $0x2F\n\t"
                     "movw %%es, %0\n\t"
                     "popw %%es"
                     : "=&r"(segment), "=b"(offset)
                     : "a"(0x4310U)
                     : "cc", "memory");
    f95_xms_entry = ((uint32_t) segment << 16) | (offset & 0xFFFFU);

    return true;
}

/*
 * Some video BIOSes of the time did not keep BP across INT 10h, and -m16
 * code may use EBP: these calls keep it themselves.
 */
bool f95_vbe_controller(uint8_t info[512])
{
    uint32_t ax;

    info[0] = 'V';
    info[1] = 'B';
    info[2] = 'E';
    info[3] = '2';
    __asm__ volatile("pushl %%ebp\n\t"
                     "int $0x10\n\t"
                     "popl %%ebp"
                     : "=a"(ax)
                     : "a"(0x4F00U), "D"(info)
                     : "ebx", "ecx", "edx", "esi", "cc", "memory");

    return (ax & 0xFFFFU) == VBE_OK;
}

bool f95_vbe_mode(uint32_t mode, uint8_t info[256])
{
    uint32_t ax;

    __asm__ volatile("pushl %%ebp\n\t"
                     "int $0x10\n\t"
                     "popl %%ebp"
                     : "=a"(ax)
                     : "a"(0x4F01U), "c"(mode), "D"(info)
                     : "ebx", "edx", "esi", "cc", "memory");

    return (ax & 0xFFFFU) == VBE_OK;
}

bool f95_vbe_set(uint32_t mode)
{
    uint32_t ax;

    __asm__ volatile("pushl %%ebp\n\t"
                     "int $0x10\n\t"
                     "popl %%ebp"
                     : "=a"(ax)
                     : "a"(0x4F02U), "b"(mode | VBE_LINEAR_FRAMEBUFFER)
                     : "ecx", "edx", "esi", "edi", "cc", "memory");

    return (ax & 0xFFFFU) == VBE_OK;
}

/*
 * VCPI's protected-mode interface (INT 67h DE01h): the server fills the start
 * of page table 0 at ES:DI with its own entries, the first megabyte mapped as
 * virtual 8086 mode sees it, and its three descriptors at DS:SI, and leaves
 * DI past its last entry. Both are offsets in F95's segment.
 */
bool f95_vcpi_interface(uint16_t table, uint16_t descriptors, uint16_t *table_end)
{
    uint32_t ax;
    uint32_t di = table;
    uint32_t si = descriptors;

    __asm__ volatile("push %%es\n\t"
                     "push %%ds\n\t"
                     "pop %%es\n\t"
                     "int $0x67\n\t"
                     "pop %%es"
                     : "=a"(ax), "+D"(di), "+S"(si)
                     : "a"(0xDE01U)
                     : "ebx", "ecx", "edx", "memory");
    *table_end = (uint16_t) di;

    return (ax & 0xFF00U) == 0;
}

/*
 * VCPI's switch to protected mode (INT 67h DE0Ch): the server loads the
 * structure's CR3, GDTR, IDTR, LDTR and TR and jumps to its CS:EIP with
 * interrupts off, EBX, the block's linear address, as it was. A server that
 * comes back has refused.
 */
void f95_vcpi_switch(uint32_t structure, uint32_t block)
{
    __asm__ volatile("cli\n\t"
                     "int $0x67\n\t"
                     "sti"
                     :
                     : "a"(0xDE0CU), "S"(structure), "b"(block)
                     : "ecx", "edx", "memory");
}
