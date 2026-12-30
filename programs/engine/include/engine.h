/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _ENGINE_H_
#define _ENGINE_H_

/*
 * An x86 engine (ADR-951): a processor in software, for a guest's code on a
 * machine whose own cannot run it, or on a PC in place of its own, so that the
 * two can be held to each other. It takes the processor's place and nothing
 * else: a host's DOS, its devices and its Windows calls stay above it.
 *
 * It behaves as a processor does under our hosts: real-mode code runs in
 * virtual-8086 mode with IOPL 0, protected-mode code at privilege 3, with no
 * gate open to it. So what is the host's to do, an INT, a port, CLI or HLT,
 * stops it with the fault that a real one raises, and nothing here decodes it.
 *
 * The functions are in a table, so that a host can have one engine or another.
 * What no host asks for yet is not here: being stopped by another thread, and
 * what an engine can and cannot do.
 */

#include <stdint.h>

#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ENGINE_PAGE_SIZE 0x1000U
/* How many there are in a guest's 4 GB, each with a byte in EngineHost.pages. */
#define ENGINE_PAGES 0x100000U

/* What guest code may do with a page of its memory. */
typedef enum
{
    /* Nothing: a page fault. */
    EnginePageNone,
    EnginePageRead,
    EnginePageWrite
} engine_page_t;

/* What EngineHost.pages says of a page. */
enum
{
    /* Nothing: page() is asked about it. */
    EngineTableNone,
    /* The guest's, to read and to write, at the guest's address, and the one before it too. */
    EngineTableHere,
    /* As that, but not the one before. */
    EngineTableFirst
};

/* What a host lends its engine. */
typedef struct
{
    /*
     * Every page's place is in the 4 GB from here: NULL where the host's own
     * addresses have 32 bits.
     */
    uint8_t *base;
    /*
     * What there is at the guest's page at @p linear, and in @p place_out
     * where the host has it. It is asked when guest code first gets there, and
     * the answer holds until the host says that it has changed. One that refuses
     * holds for that one access.
     */
    engine_page_t (*page)(void *context, uint32_t linear, uint8_t **place_out);
    void *context;
    /*
     * With a size: this range is the host's own, where a guest has nothing, as in
     * the pages before and behind it, and every other page has the guest's address
     * in the host's memory too, with the guest's rights. The host's processor then
     * refuses what a guest may not
     * do (left()), so an engine need not ask before an access. It asks page() for
     * the first instruction that it runs after changed(), to know a refusal from
     * a page that has come meanwhile.
     */
    uint32_t own_from;
    uint32_t own_size;
    /*
     * With a table, a byte a page, or NULL: which pages have the guest's address
     * in the host's memory, behind @p base, and are the guest's alone. An engine
     * that runs a flat program can go to those without asking, and to nothing
     * else, so that the host's own memory may lie between them and no processor
     * has to refuse anything. The host changes the table before it says so by
     * changed(). It goes with a size of 0 above.
     */
    const uint8_t *pages;
} EngineHost;

typedef enum
{
    /* As many instructions as were asked have run. */
    EngineRan,
    /* One of them faulted, or guest code could not begin where the registers say. */
    EngineFaulted
} engine_end_t;

/* The x87's state as FNSAVE stores it for 32-bit code in protected mode. */
typedef struct
{
    uint8_t bytes[108];
} EngineX87;

/* An engine's own: one processor, with its registers between two runs but not the guest's. */
typedef struct EngineProcessor EngineProcessor;

typedef struct
{
    const char *name;

    /**
     * @brief Make a processor for the guest whose memory @p host keeps
     *
     * @return NULL when there is no memory for it
     */
    EngineProcessor *(*make)(const EngineHost *host);

    void (*end)(EngineProcessor *processor);

    /**
     * @brief Run guest code from @p regs, @p instructions of them at most
     *
     * A selector in DS, ES, FS or GS that cannot be loaded is made null first,
     * as on every return to a program. With one in CS or SS nothing runs, and
     * the fault is the one that loading it raises.
     *
     * With CPU_FLAG_TRAP in the flags one instruction runs, of a repeated one
     * a round, and a debug exception follows it. The guest's interrupt flag is
     * its host's to keep: the one in @p regs comes back on, whatever it was.
     *
     * An instruction that changes memory is one step for the guest's other
     * threads, as on a PC, where all of them run on one processor of the
     * host's, each with a processor of the engine's. The guest of a host with a
     * table of its pages has no other thread.
     *
     * With such a table, 64 instructions and more are not counted one by one: it
     * runs about so many.
     *
     * @param table The guest's descriptor table, CPU_SELECTORS entries that are
     *              read where they are. One that is loaded has its accessed bit
     *              set, as by any processor. NULL for real-mode code, or, once
     *              system() was called, for protected-mode code without a table
     * @param[in,out] regs Where it starts, then where it is: at the instruction
     *                     that faulted, behind the last one otherwise
     * @param[out] event With EngineFaulted, the vector, the error code, 0 for a
     *                   vector without one, and a page fault's address
     */
    engine_end_t (*run)(EngineProcessor *processor, CpuDescriptor *table, GuestRegs *regs,
                        uint32_t instructions, CpuEvent *event);

    /** @brief What page() answered for @p size bytes from @p linear holds no longer. */
    void (*changed)(EngineProcessor *processor, uint32_t linear, uint32_t size);

    /**
     * @brief Have the system's descriptors from @p table, for a program whose
     *        flat segments are its system's
     *
     * They are read and marked where they are, as the guest's own, but not
     * again for a program that goes on with the segments it stopped with: a
     * host that changes one says so by calling this again. Without this there
     * is the BIOS's data at 40h among them, and nothing else.
     */
    void (*system)(EngineProcessor *processor, CpuDescriptor *table, uint32_t count);

    void (*x87_give)(EngineProcessor *processor, EngineX87 *state_out);

    void (*x87_take)(EngineProcessor *processor, const EngineX87 *state);

    /**
     * @brief Where guest code was when run() was left from outside
     *
     * For a host whose page has gone after page() had said that it is there: the
     * access that the engine then makes is a fault of the host's own, out of
     * which it does not go back into run(). The instruction can be begun again
     * with @p regs, as if nothing of it had been done.
     */
    void (*left)(EngineProcessor *processor, GuestRegs *regs);
} Engine;

/* Tiny386's interpreter, as a 486 with its x87 (tiny386.c). */
extern const Engine tiny386_engine;

#ifdef __cplusplus
}
#endif

#endif /* _ENGINE_H_ */
