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

#define DPMI_VECTORS 256U
#define DPMI_EXCEPTIONS 32U

/*
 * The host's code in the ROM's segment, past the machine's own: a HLT at each
 * place, whose address says what is asked. The two interrupt stubs have an
 * IRET after theirs, the far procedures a RETF. A client reaches it through a
 * code segment of its own, and with it the 256 vectors' stubs below, HLT and
 * IRET, which are DOS's in real mode; that segment is as wide as the client,
 * and so is its every return.
 */
#define DPMI_STUBS_END 0x0200U
#define DPMI_AT_ENTRY 0x0300U
#define DPMI_AT_RETURN 0x0302U
/* 0305h's routine and 0306h's jump, one place each for both modes. */
#define DPMI_AT_STATE 0x0304U
#define DPMI_AT_SWITCH 0x0306U
#define DPMI_AT_REAL_BREAK 0x0308U
#define DPMI_AT_REAL_CRITICAL 0x030AU
/* The mouse driver's handler while a client has set one from protected mode, a far procedure. */
#define DPMI_AT_REAL_MOUSE 0x030CU
/* The one byte every callback's address names, by a segment of its own (dpmi_real.c). */
#define DPMI_AT_CALLBACK 0x030EU
/* The exceptions' own handlers, a HLT for each. */
#define DPMI_AT_FAULTS 0x0310U
/* The entry point of Microsoft's extensions, a far procedure (dpmi_dos.c), clear of those. */
#define DPMI_AT_VENDOR 0x0332U
#define DPMI_ROM_END 0x0340U

#define DPMI_WORD 0xFFFFU
#define DPMI_BREAK 0x23U
#define DPMI_CRITICAL 0x24U

/* Access bytes: data and code of 16 bits, present, at privilege 3, not marked as loaded. */
#define DPMI_DATA 0xF2U
#define DPMI_CODE 0xFAU

/*
 * What code in protected mode has of real mode's flags: no privilege of its
 * own, and not the nested task's bit, which real mode takes no notice of. A
 * program sets it to tell a 386 from a 286 and may leave it so, as DOS/32A
 * does; the client's first IRET would then fault.
 */
#define DPMI_CLIENT_FLAGS 0x0FD7U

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

/* A block of memory the client was given (dpmi_memory.c). */
typedef struct DpmiMemory DpmiMemory;

/* A real-mode address 0303h gave, and the client's procedure it calls. */
struct DpmiCallback
{
    DpmiCallback *next;
    DpmiClient *client;
    uint32_t number;
    DpmiAddress procedure;
    /* What the procedure gets: real mode's registers in this block, its stack by this selector. */
    DpmiAddress block;
    uint16_t stack_selector;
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
    /* What was to go on when it was made: the levels above are its own, and its end's to drop. */
    const DpmiLevel *under;
    bool wide;
    uint16_t psp;
    uint16_t psp_selector;
    /* The PSP's environment by paragraph, which a client's PSP names by a selector instead. */
    uint16_t environment;
    /* The program's area, real mode's stack, and the stack for protected mode's handlers. */
    uint16_t area;
    uint16_t stack_selector;
    uint32_t stack_linear;
    /* The ROM's segment, as this client's code. */
    uint16_t rom_selector;
    DpmiSegments real;
    /* The disk transfer area of the calls made from protected mode. */
    DpmiAddress dta;
    /* INT 33h's handler, set from protected mode, null where there is none. */
    DpmiAddress mouse;
    /* What a 32-bit client reads DOS's own pointers through, once it has been given one, or 0. */
    uint16_t low_selector;
    /* What it said of its coprocessor by 0E01h. */
    uint8_t coprocessor;
    /* Real mode's vectors 23h and 24h as they were, segment in the high word. */
    uint32_t real_break;
    uint32_t real_critical;
    /* Protected mode's handlers, which of them the client set, and the exceptions'. */
    DpmiAddress handlers[DPMI_VECTORS];
    uint32_t handled[DPMI_VECTORS / 32U];
    DpmiAddress faults[DPMI_EXCEPTIONS];
    DpmiSegment *segments;
    DpmiMemory *memory;
    /* Which selectors are the client's, a bit each: what INT 31h may change, and its end frees. */
    uint32_t owned[CPU_SELECTORS / 32U];
};

typedef enum
{
    /* An interrupt the machine made: the code it came to goes on as it was. */
    DpmiLevelInterrupt,
    /* An INT handed to real mode: every register but the segments' goes through and comes back. */
    DpmiLevelReflected,
    /* Real mode's code called through 0300h to 0302h: its registers go to the caller's block. */
    DpmiLevelCalled,
    /* A program DOS runs for the client: AX and the carry come back. */
    DpmiLevelProgram,
    /* Real mode's code that called back: it goes on as the block then says. */
    DpmiLevelCallback,
    /* The mode a raw switch left: nothing returns to it, and the switch back forgets it. */
    DpmiLevelSwitched,
    /* An exception's handler: the code at fault goes on where the handler's frame then says. */
    DpmiLevelException
} dpmi_level_t;

/*
 * What goes on once the code entered above it returns: kept here, never on a
 * stack of the guest's, whose frame only holds the way back to the ROM.
 */
struct DpmiLevel
{
    DpmiLevel *under;
    /* Whose code was running, which in an outer client's callback is not the one that runs. */
    DpmiClient *client;
    dpmi_level_t kind;
    /* The mode of the code that returns, and its stack once it has: how the return is told. */
    cpu_mode_t returns_in;
    uint16_t ss;
    uint32_t esp;
    /* A handler was entered on the stack the host gives, or below it. */
    bool locked;
    /* What was interrupted, or called from. */
    cpu_mode_t mode;
    GuestRegs regs;
};

/** @brief @p size zeroed bytes of the host's own, or NULL */
void *dpmi_take(Dpmi *dpmi, uint32_t size);
void dpmi_give(Dpmi *dpmi, void *memory);

/** @brief The client's program ends by exception @p vector, where its code is now */
cpu_next_t dpmi_ends_by(Dpmi *dpmi, uint8_t vector);

/** @brief The client's program ends for want of what the host needed to go on */
cpu_next_t dpmi_lost(Dpmi *dpmi);

/* The ways between the modes (dpmi_levels.c). */

/** @brief Real mode's vector @p vector, its segment in the high word; and it set so */
uint32_t dpmi_real_vector(Vm *vm, uint8_t vector);
void dpmi_set_real_vector(Vm *vm, uint8_t vector, uint32_t handler);

/** @brief The same vector, for a client's call that enters it now: one nobody serves is named */
uint32_t dpmi_real_handler(Vm *vm, uint8_t vector);

/** @brief The newest level forgotten */
void dpmi_level_drop(Dpmi *dpmi);

/** @brief Code entered above a level returned: what is under it goes on, those above are left */
cpu_next_t dpmi_level_return(Dpmi *dpmi, Vm *vm, GuestRegs *regs);

/** @brief @p vector handed to real mode's handler, every register but the segments' */
cpu_next_t dpmi_reflect(Dpmi *dpmi, Vm *vm, uint8_t vector, GuestRegs *regs);

/**
 * @brief When @p regs are at the IRET of a vector's stub: the virtual flag
 *        taken from the frame it will take, and the answer in the flags put
 *        there
 */
void dpmi_stub_entered(const Dpmi *dpmi, Vm *vm, GuestRegs *regs);
void dpmi_stub_answers(const Dpmi *dpmi, Vm *vm, const GuestRegs *regs);

/** @brief Where real mode's stack goes on for what the host enters there */
void dpmi_real_stack(const Dpmi *dpmi, uint16_t *ss_out, uint16_t *sp_out);

/**
 * @brief Real mode's code at @p target, its segment in the high word, entered
 *        with @p real, whose stack is ready, as an interrupt's handler or, by
 *        dpmi_enter_procedure, as a far procedure; @p kind says what its
 *        return gives back. False when it could not be, and nothing changed
 */
bool dpmi_enter_called(Dpmi *dpmi, Vm *vm, GuestRegs *regs, const GuestRegs *real, uint32_t target,
                       dpmi_level_t kind);
bool dpmi_enter_procedure(Dpmi *dpmi, Vm *vm, GuestRegs *regs, const GuestRegs *real,
                          uint32_t target, dpmi_level_t kind);

/**
 * @brief The client's handler for @p vector entered by the host, the virtual
 *        interrupt flag @p interrupts in it; the code that runs now goes on
 *        as it was
 */
bool dpmi_enter_handler(Dpmi *dpmi, Vm *vm, GuestRegs *regs, uint8_t vector, uint32_t interrupts);

/** @brief The client's mouse handler entered from real mode's driver; false when it has none */
bool dpmi_enter_mouse(Dpmi *dpmi, Vm *vm, GuestRegs *regs);

/** @brief The procedure of @p callback entered from real mode, whose code called it */
bool dpmi_enter_callback(Dpmi *dpmi, Vm *vm, GuestRegs *regs, const DpmiCallback *callback);

/** @brief The client's exception handler entered with its frame; false when there is no room */
bool dpmi_enter_exception(Dpmi *dpmi, Vm *vm, GuestRegs *regs, DpmiAddress handler,
                          uint32_t error);

/** @brief 0306h's jump: to the other mode, whose registers are in @p regs's general ones */
cpu_next_t dpmi_raw_switch(Dpmi *dpmi, Vm *vm, GuestRegs *regs);

/**
 * @brief Real mode's vectors 23h and 24h made the host's, which take what
 *        comes to protected mode; and given back as the switch found them,
 *        where the program has not pointed them elsewhere since (dpmi.c)
 */
void dpmi_vectors_take(const Dpmi *dpmi, Vm *vm);
void dpmi_vectors_give(const Dpmi *dpmi, Vm *vm);

/* Interrupts (dpmi_interrupts.c). */

/** @brief Whether the client has set a handler for @p vector */
bool dpmi_handled(const DpmiClient *client, uint8_t vector);

/** @brief Protected mode's handler of @p vector, its stub in the ROM where there is no other */
void dpmi_handler_get(const DpmiClient *client, uint8_t vector, DpmiAddress *handler_out);
void dpmi_handler_set(DpmiClient *client, uint8_t vector, DpmiAddress handler);

/** @brief The HLT at @p at of the ROM, if it is a vector's stub, served with what is next */
bool dpmi_stub(Dpmi *dpmi, Vm *vm, uint32_t at, GuestRegs *regs, cpu_next_t *next_out);

/** @brief INT @p vector as the client's code makes it, or an exception handed on as one */
cpu_next_t dpmi_software(Dpmi *dpmi, Vm *vm, uint8_t vector, GuestRegs *regs);

/** @brief INT 31h's functions 0200h to 0205h, and 0900h to 0902h: whether each did as asked */
bool dpmi_vectors_call(Dpmi *dpmi, Vm *vm, GuestRegs *regs);
bool dpmi_flag_call(GuestRegs *regs);

/* Exceptions (dpmi_faults.c). */

/** @brief Exception @p vector of the client's code at @p regs, to its handler or what is without */
cpu_next_t dpmi_raise(Dpmi *dpmi, Vm *vm, uint8_t vector, uint32_t error, GuestRegs *regs);

/** @brief The HLT at @p at of the ROM, if it is an exception's default handler, served */
bool dpmi_fault_stub(Dpmi *dpmi, Vm *vm, uint32_t at, GuestRegs *regs, cpu_next_t *next_out);

/* The ways to real mode a client asks for (dpmi_real.c). */

/** @brief INT 31h's functions 0300h to 0302h: whether real mode was entered */
bool dpmi_real_call(Dpmi *dpmi, Vm *vm, GuestRegs *regs);

/** @brief INT 31h's functions 0303h to 0306h, which answer an address: whether each did */
bool dpmi_real_address(Dpmi *dpmi, Vm *vm, GuestRegs *regs);

/** @brief The registers real mode's code left, into the block of the client that called */
void dpmi_call_returned(Vm *vm, const GuestRegs *caller, const GuestRegs *regs);

/**
 * @brief A callback's block at @p at: given all of @p regs, or read from
 *        where @p at's ES:(E)DI has it when the procedure returned
 */
bool dpmi_block_give(Vm *vm, DpmiAddress at, const GuestRegs *regs);
bool dpmi_block_take(Vm *vm, const GuestRegs *at, GuestRegs *regs_out);

/** @brief Real mode's HLT at @p regs, if it is a callback's, served with what is next */
bool dpmi_callback_called(Dpmi *dpmi, Vm *vm, GuestRegs *regs, cpu_next_t *next_out);

/** @brief The newest client's callbacks forgotten, whose selectors its end gives back */
void dpmi_callbacks_end(Dpmi *dpmi);

/** @brief 0305h's routine, in either mode */
void dpmi_state_call(Vm *vm, const GuestRegs *regs);

/** @brief INT 31h with @p regs from protected mode (dpmi_calls.c) */
cpu_next_t dpmi_call(Dpmi *dpmi, Vm *vm, GuestRegs *regs);

/** @brief What the host does for protected-mode interrupt @p vector by itself (dpmi_dos.c) */
cpu_next_t dpmi_default(Dpmi *dpmi, Vm *vm, uint8_t vector, GuestRegs *regs);

/** @brief A call of the entry point 2Fh 168Ah names (dpmi_dos.c) */
void dpmi_vendor_call(GuestRegs *regs);

/** @brief INT 21h's 4Bh from protected mode (dpmi_exec.c) */
cpu_next_t dpmi_exec(Dpmi *dpmi, Vm *vm, GuestRegs *regs);

/* Descriptors (dpmi_segments.c). */

/** @brief INT 31h's functions 0000h to 000Dh: whether the one in @p regs did what was asked */
bool dpmi_segments_call(Dpmi *dpmi, Vm *vm, GuestRegs *regs);

/** @brief @p count free selectors made the client's, 8 apart, the first in @p first_out */
bool dpmi_selectors_take(Dpmi *dpmi, Vm *vm, uint32_t count, uint16_t *first_out);
void dpmi_selectors_give(Dpmi *dpmi, Vm *vm, uint16_t first, uint32_t count);

/** @brief @p selector given back, and null from now on where a data register of @p regs holds it */
void dpmi_selector_end(Dpmi *dpmi, Vm *vm, GuestRegs *regs, uint16_t selector);

/** @brief A free selector for the host itself, which INT 31h does not let a client change */
bool dpmi_selector_own(Vm *vm, uint16_t *selector_out);

/** @brief @p selector made a segment of @p limit + 1 bytes at @p base, by its access byte */
bool dpmi_describe(Vm *vm, uint16_t selector, uint32_t base, uint32_t limit, uint8_t access,
                   bool big);

/** @brief 0002h's selector for @p paragraph: the one it had before, or a new one */
bool dpmi_segment_selector(Dpmi *dpmi, Vm *vm, uint16_t paragraph, uint16_t *selector_out);

/** @brief The paragraph @p selector's segment starts at; false for one real mode has none for */
bool dpmi_selector_paragraph(const Vm *vm, uint16_t selector, uint16_t *paragraph_out);

/* Memory (dpmi_memory.c). */

/** @brief INT 31h's functions 01xxh and 05xxh to 08xxh: whether the one in @p regs was done */
bool dpmi_memory_call(Dpmi *dpmi, Vm *vm, GuestRegs *regs);

/** @brief INT 21h's 48h, 49h and 4Ah from protected mode, answered; false for any other */
bool dpmi_program_memory(Dpmi *dpmi, Vm *vm, GuestRegs *regs);

/** @brief All the newest client still holds given back */
void dpmi_memory_end(Dpmi *dpmi, Vm *vm);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_DPMI_STATE_H_ */
