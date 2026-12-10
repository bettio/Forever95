/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Catch and Throw, KERNEL's setjmp and longjmp. The CATCHBUF's nine words
 * keep the caller's return, its stack past Catch's argument, the registers
 * a Pascal caller expects kept (BP, SI, DI, DS), SS, and the level of calls
 * into 16-bit code Catch ran at (PROVISIONAL: B8 measures the layout
 * Windows 95 keeps). Throw goes back to where Catch returned, Catch then
 * answering the value thrown where it first answered 0, but only within
 * one level: a level ends only by returning, so a Throw out of a window
 * procedure to a Catch made outside it would leave 32-bit frames between
 * the two. Such a Throw ends the task, naming itself.
 */

#include "w16_handlers.h"

#include "dos_calls.h"

#define CATCH_WORDS 9U
#define CATCH_IP 0U
#define CATCH_CS 1U
#define CATCH_SP 2U
#define CATCH_BP 3U
#define CATCH_SI 4U
#define CATCH_DI 5U
#define CATCH_DS 6U
#define CATCH_SS 7U
#define CATCH_LEVEL 8U
/* The caller's return and Catch's one far pointer, which Catch drops. */
#define CATCH_FRAME 8U
#define GENERAL_PROTECTION 13U

/* Catch(lpCatchBuf): the caller's state kept, and 0. */
cpu_next_t k16_Catch(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint16_t words[CATCH_WORDS] = {0};
    uint32_t sp = regs->esp & DOS_OFFSET_MASK;

    (void) cpu_read16(host->vm, regs->ss, sp, &words[CATCH_IP]);
    (void) cpu_read16(host->vm, regs->ss, (sp + 2U) & DOS_OFFSET_MASK, &words[CATCH_CS]);
    words[CATCH_SP] = (uint16_t) ((sp + CATCH_FRAME) & DOS_OFFSET_MASK);
    words[CATCH_BP] = (uint16_t) (regs->ebp & DOS_OFFSET_MASK);
    words[CATCH_SI] = (uint16_t) (regs->esi & DOS_OFFSET_MASK);
    words[CATCH_DI] = (uint16_t) (regs->edi & DOS_OFFSET_MASK);
    words[CATCH_DS] = regs->ds;
    words[CATCH_SS] = regs->ss;
    words[CATCH_LEVEL] = (uint16_t) host->vm->depth;
    (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, words, sizeof(words));
    w16_set_ax(regs, 0);

    return CpuGoOn;
}

/*
 * Throw(lpCatchBuf, nThrowBack): back to Catch's caller with the value.
 * A buffer that cannot be read, or that no Catch filled, ends the task as
 * the fault it would be.
 */
cpu_next_t k16_Throw(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 2);
    uint16_t value = w16_arg16(host, regs, 0);
    uint16_t words[CATCH_WORDS];

    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, words, sizeof(words)) ||
        words[CATCH_CS] == 0) {
        host->dos.faulted = true;
        host->dos.fault_vector = GENERAL_PROTECTION;
        return CpuStop;
    }
    if (words[CATCH_LEVEL] != host->vm->depth) {
        host->os->stub(host->os_context, "KERNEL!THROW");
        return w16_end(host, W16_EXIT_UNBUILT);
    }
    regs->eip = words[CATCH_IP];
    regs->cs = words[CATCH_CS];
    regs->esp = (regs->esp & DOS_HIGH_WORDS) | words[CATCH_SP];
    regs->ebp = (regs->ebp & DOS_HIGH_WORDS) | words[CATCH_BP];
    regs->esi = (regs->esi & DOS_HIGH_WORDS) | words[CATCH_SI];
    regs->edi = (regs->edi & DOS_HIGH_WORDS) | words[CATCH_DI];
    regs->ds = words[CATCH_DS];
    regs->ss = words[CATCH_SS];
    w16_set_ax(regs, value);

    return CpuGoOn;
}
