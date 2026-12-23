/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* What the DPMI host's parts share: its clients, what goes on at a return, and the ROM. */

#ifndef _VMHOST_DPMI_STATE_H_
#define _VMHOST_DPMI_STATE_H_

#include <stdbool.h>
#include <stdint.h>

#include "dpmi.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The first sixteen selectors are 000Dh's to give, a client's others go up from there. */
#define DPMI_NAMED 16U
/* A page of descriptors, by which the table grows. */
#define DPMI_TABLE_STEP 512U
/* The memory the program gives the host at the switch, in paragraphs, and the stack it is. */
#define DPMI_AREA 0x29U
#define DPMI_REAL_SP (DPMI_AREA * 16U)
/* The protected-mode stack the host gives a client's handlers, as large as Windows 95's. */
#define DPMI_STACK_SIZE 0x1000U

/*
 * The host's code in the ROM's segment, past the machine's own: a HLT at each
 * place, whose address says what is asked. The two interrupt stubs have an
 * IRET after theirs.
 */
#define DPMI_AT_ENTRY 0x0300U
#define DPMI_AT_RETURN 0x0302U
#define DPMI_AT_REAL_BREAK 0x0308U
#define DPMI_AT_REAL_CRITICAL 0x030AU
#define DPMI_ROM_END 0x0340U

#define DPMI_WORD 0xFFFFU
#define DPMI_BREAK 0x23U
#define DPMI_CRITICAL 0x24U

/* Access bytes: data and code of 16 bits, present, at privilege 3, not marked as loaded. */
#define DPMI_DATA 0xF2U
#define DPMI_CODE 0xFAU

/* An address of the client's: a buffer, or a handler. */
typedef struct
{
    uint32_t offset;
    uint16_t selector;
} DpmiAddress;

/* The selector 0002h gave for a paragraph, and gives again. */
typedef struct DpmiSegment DpmiSegment;

struct DpmiSegment
{
    DpmiSegment *next;
    uint16_t paragraph;
    uint16_t selector;
};

/* Real mode's segment registers, as the program had them at its switch. */
typedef struct
{
    uint16_t ds;
    uint16_t es;
    uint16_t fs;
    uint16_t gs;
} DpmiSegments;

struct DpmiClient
{
    DpmiClient *outer;
    bool wide;
    uint16_t psp;
    uint16_t psp_selector;
    /* The PSP's environment by paragraph, which a client's PSP names by a selector instead. */
    uint16_t environment;
    /* The program's area, real mode's stack, and the stack for protected mode's handlers. */
    uint16_t area;
    uint16_t stack_selector;
    uint32_t stack_linear;
    DpmiSegments real;
    /* The disk transfer area of the calls made from protected mode. */
    DpmiAddress dta;
    /* Real mode's vectors 23h and 24h as they were, segment in the high word. */
    uint32_t real_break;
    uint32_t real_critical;
    DpmiSegment *segments;
    /* Which selectors are the client's, a bit each: what INT 31h may change, and its end frees. */
    uint32_t owned[CPU_SELECTORS / 32U];
};

typedef enum
{
    /* An interrupt the machine made: the code it came to goes on as it was. */
    DpmiLevelInterrupt,
    /* An INT handed to real mode: every register but the segments' goes through and comes back. */
    DpmiLevelReflected
} dpmi_level_t;

/*
 * What goes on once the code entered above it returns: kept here, never on a
 * stack of the guest's, whose frame only holds the way back to the ROM.
 */
struct DpmiLevel
{
    DpmiLevel *under;
    DpmiClient *client;
    dpmi_level_t kind;
    /* The mode of the code that returns, and its stack once it has: how the return is told. */
    cpu_mode_t returns_in;
    uint16_t ss;
    uint32_t esp;
    /* What was interrupted, or called. */
    cpu_mode_t mode;
    GuestRegs regs;
};

/** @brief @p size zeroed bytes of the host's own, or NULL */
void *dpmi_take(Dpmi *dpmi, uint32_t size);
void dpmi_give(Dpmi *dpmi, void *memory);

/** @brief The client's program ends for want of what the host needed to go on */
cpu_next_t dpmi_lost(Dpmi *dpmi);

/* The ways between the modes (dpmi_levels.c). */

/** @brief Real mode's vector @p vector, its segment in the high word; and it set so */
uint32_t dpmi_real_vector(Vm *vm, uint8_t vector);
void dpmi_set_real_vector(Vm *vm, uint8_t vector, uint32_t handler);

/** @brief The newest level forgotten */
void dpmi_level_drop(Dpmi *dpmi);

/** @brief Code entered above a level returned: what is under it goes on, those above are left */
void dpmi_level_return(Dpmi *dpmi, Vm *vm, GuestRegs *regs);

/** @brief @p vector handed to real mode's handler, every register but the segments' */
cpu_next_t dpmi_reflect(Dpmi *dpmi, Vm *vm, uint8_t vector, GuestRegs *regs);

/** @brief INT 31h with @p regs from protected mode (dpmi_calls.c) */
cpu_next_t dpmi_call(Dpmi *dpmi, Vm *vm, GuestRegs *regs);

/** @brief The default of protected-mode interrupt @p vector, INT 31h aside (dpmi_dos.c) */
cpu_next_t dpmi_default(Dpmi *dpmi, Vm *vm, uint8_t vector, GuestRegs *regs);

/* Descriptors (dpmi_segments.c). */

/** @brief INT 31h's functions 0000h to 000Dh: whether the one in @p regs did what was asked */
bool dpmi_segments_call(Dpmi *dpmi, Vm *vm, GuestRegs *regs);

/** @brief @p count free selectors made the client's, 8 apart, the first in @p first_out */
bool dpmi_selectors_take(Dpmi *dpmi, Vm *vm, uint32_t count, uint16_t *first_out);
void dpmi_selectors_give(Dpmi *dpmi, Vm *vm, uint16_t first, uint32_t count);

/** @brief A free selector for the host itself, which INT 31h does not let a client change */
bool dpmi_selector_own(Vm *vm, uint16_t *selector_out);

/** @brief @p selector made a segment of @p limit + 1 bytes at @p base, by its access byte */
bool dpmi_describe(Vm *vm, uint16_t selector, uint32_t base, uint32_t limit, uint8_t access,
                   bool big);

/** @brief 0002h's selector for @p paragraph: the one it had before, or a new one */
bool dpmi_segment_selector(Dpmi *dpmi, Vm *vm, uint16_t paragraph, uint16_t *selector_out);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_DPMI_STATE_H_ */
