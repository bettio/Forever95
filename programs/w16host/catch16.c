/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Catch and Throw, KERNEL's setjmp and longjmp. The CATCHBUF's nine words are
 * the caller's return, its stack, BP, SI, DI and DS, one that Catch leaves as
 * it is, and SS. The stack is told by its pointer within Catch, 16 bytes below
 * where the caller has it again: runtimes fill such a buffer by themselves and
 * count on that (run.w16_catchbuf). Throw goes back to where Catch returned,
 * Catch then answering the value thrown where it first answered 0.
 *
 * A program may throw out of a procedure that Windows called, to a Catch made
 * before the call, as Visual Basic's runtime does for every error. A call into
 * 16-bit code ends only by returning, with 32-bit frames around it, so the
 * calls that began after Catch, which the stack's pointer tells, stop one after
 * another, each answered 0 and no 16-bit code run meanwhile, until Catch's own
 * is reached (run.w16_throw).
 */

#include "w16_handlers.h"

#include "dos_calls.h"

#define CATCH_IP 0U
#define CATCH_CS 1U
#define CATCH_SP 2U
#define CATCH_BP 3U
#define CATCH_SI 4U
#define CATCH_DI 5U
#define CATCH_DS 6U
#define CATCH_KEPT 7U
#define CATCH_SS 8U
/* The caller's return and Catch's one far pointer, which Catch drops. */
#define CATCH_FRAME 8U
/* The stack pointer in the buffer is this far below the caller's. */
#define CATCH_BELOW 16U
#define GENERAL_PROTECTION 13U

/* Catch(lpCatchBuf): the caller's state kept, and 0. */
cpu_next_t k16_Catch(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint16_t words[W16_CATCH_WORDS] = {0};
    uint32_t sp = regs->esp & DOS_OFFSET_MASK;

    (void) cpu_read16(host->vm, regs->ss, sp, &words[CATCH_IP]);
    (void) cpu_read16(host->vm, regs->ss, (sp + 2U) & DOS_OFFSET_MASK, &words[CATCH_CS]);
    words[CATCH_SP] = (uint16_t) (sp + CATCH_FRAME - CATCH_BELOW);
    words[CATCH_BP] = (uint16_t) (regs->ebp & DOS_OFFSET_MASK);
    words[CATCH_SI] = (uint16_t) (regs->esi & DOS_OFFSET_MASK);
    words[CATCH_DI] = (uint16_t) (regs->edi & DOS_OFFSET_MASK);
    words[CATCH_DS] = regs->ds;
    words[CATCH_SS] = regs->ss;
    (void) cpu_read16(host->vm, (uint16_t) (far >> 16), (far & DOS_OFFSET_MASK) + 2U * CATCH_KEPT,
                      &words[CATCH_KEPT]);
    (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, words, sizeof(words));
    w16_set_ax(regs, 0);

    return CpuGoOn;
}

/* The registers as Catch left them, Catch's answer the value thrown. */
static void go_back(GuestRegs *regs, const uint16_t *words, uint16_t value)
{
    regs->eip = words[CATCH_IP];
    regs->cs = words[CATCH_CS];
    regs->esp = (regs->esp & DOS_HIGH_WORDS) | (uint16_t) (words[CATCH_SP] + CATCH_BELOW);
    regs->ebp = (regs->ebp & DOS_HIGH_WORDS) | words[CATCH_BP];
    regs->esi = (regs->esi & DOS_HIGH_WORDS) | words[CATCH_SI];
    regs->edi = (regs->edi & DOS_HIGH_WORDS) | words[CATCH_DI];
    regs->ds = words[CATCH_DS];
    regs->ss = words[CATCH_SS];
    w16_set_ax(regs, value);
}

/* The call that a buffer's stack is in: the newest that began above it; NULL for none. */
static const W16Level *level_of(const W16Host *host, const uint16_t *words)
{
    uint16_t sp = (uint16_t) (words[CATCH_SP] + CATCH_BELOW);
    const W16Level *level = host->level;

    while (level != NULL && (level->ss != words[CATCH_SS] || level->sp <= sp)) {
        level = level->outer;
    }

    return level;
}

/*
 * Throw(lpCatchBuf, nThrowBack): back to Catch's caller with the value.
 * A buffer that cannot be read, or that no Catch filled, ends the task as
 * the fault it would be.
 */
cpu_next_t k16_Throw(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 2);
    W16Throw thrown = {true, NULL, {0}, w16_arg16(host, regs, 0)};

    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, thrown.words,
                  sizeof(thrown.words)) ||
        thrown.words[CATCH_CS] == 0) {
        host->dos.faulted = true;
        host->dos.fault_vector = GENERAL_PROTECTION;
        return CpuStop;
    }
    thrown.level = level_of(host, thrown.words);
    host->thrown = thrown;

    return w16_throw_on(host, regs);
}

cpu_next_t w16_throw_on(W16Host *host, GuestRegs *regs)
{
    if (host->thrown.level != host->level) {
        return CpuStop;
    }
    host->thrown.on = false;
    go_back(regs, host->thrown.words, host->thrown.value);

    return CpuGoOn;
}
