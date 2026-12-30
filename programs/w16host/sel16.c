/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KERNEL's selector calls, over the task's LDT as the CPU interface keeps
 * it: new selectors as copies, code and data aliases (an alias of code is
 * F3h data with the code's limit, W2), bases and limits read and changed,
 * every descriptor checked by the kernel's own rule as any other. Only the
 * selectors these calls made can be freed by them (PROVISIONAL).
 */

#include "w16_handlers.h"

#include "dos_calls.h"
#include "segments.h"

#define EXECUTABLE 0x00000800UL
#define PRESENT 0x00008000UL
#define GRANULAR 0x00800000UL

static uint32_t base_of(CpuDescriptor descriptor)
{
    return (descriptor.low >> 16) | ((descriptor.high & 0xFFU) << 16) |
           (descriptor.high & 0xFF000000UL);
}

static uint32_t limit_of(CpuDescriptor descriptor)
{
    uint32_t limit = (descriptor.low & 0xFFFFU) | (descriptor.high & 0x000F0000UL);

    return (descriptor.high & GRANULAR) != 0 ? (limit << 12) | 0xFFFU : limit;
}

static bool present(const W16Host *host, uint16_t selector, CpuDescriptor *out)
{
    return cpu_segment_get(host->vm, selector, out) && (out->high & PRESENT) != 0;
}

static bool owned(const W16Host *host, uint16_t selector)
{
    uint32_t index = selector >> 3;

    return index < CPU_SELECTORS && (host->own_selectors[index / 32U] >> (index % 32U) & 1U) != 0;
}

static void own(W16Host *host, uint16_t selector, bool owns)
{
    uint32_t index = selector >> 3;

    if (owns) {
        host->own_selectors[index / 32U] |= 1UL << (index % 32U);
    } else {
        host->own_selectors[index / 32U] &= ~(1UL << (index % 32U));
    }
}

/* A new selector of the task's own, with @p descriptor, or none: 0. */
static uint16_t make(W16Host *host, const CpuDescriptor *descriptor)
{
    uint16_t selector = 0;

    if (!cpu_selectors_alloc(host->vm, 1, &selector)) {
        return 0;
    }
    if (descriptor != NULL && !cpu_segments_set(host->vm, selector, 1, descriptor)) {
        cpu_selectors_free(host->vm, selector, 1);
        return 0;
    }
    own(host, selector, true);

    return selector;
}

/* A copy of @p selector's segment as code or as data. */
static uint16_t alias(W16Host *host, uint16_t selector, cpu_segment_t kind)
{
    CpuDescriptor descriptor;

    if (!present(host, selector, &descriptor)) {
        return 0;
    }
    descriptor = cpu_descriptor(base_of(descriptor), limit_of(descriptor), kind);

    return make(host, &descriptor);
}

/* AllocSelector(wSelector): a copy of it, or with 0 a selector to set later. */
cpu_next_t k16_AllocSelector(W16Host *host, GuestRegs *regs)
{
    uint16_t selector = w16_arg16(host, regs, 0);
    CpuDescriptor descriptor;

    w16_set_ax(regs, selector != 0 && present(host, selector, &descriptor) ? make(host, &descriptor)
                                                                           : make(host, NULL));

    return CpuGoOn;
}

/* FreeSelector(wSelector): 0, or the selector when it is not one these calls made. */
cpu_next_t k16_FreeSelector(W16Host *host, GuestRegs *regs)
{
    uint16_t selector = w16_arg16(host, regs, 0);

    if (!owned(host, selector)) {
        w16_set_ax(regs, selector);
        return CpuGoOn;
    }
    cpu_segments_clear(host->vm, selector, 1);
    cpu_selectors_free(host->vm, selector, 1);
    own(host, selector, false);
    w16_set_ax(regs, 0);

    return CpuGoOn;
}

cpu_next_t k16_AllocCStoDSAlias(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, alias(host, w16_arg16(host, regs, 0), CpuSegmentData16));

    return CpuGoOn;
}

cpu_next_t k16_AllocDStoCSAlias(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, alias(host, w16_arg16(host, regs, 0), CpuSegmentCode16));

    return CpuGoOn;
}

/*
 * PrestoChangoSelector(wSourceSel, wDestSel): the destination made the
 * source's other kind, often the source itself: a program that writes code
 * turns its block so and back (run.w16_presto).
 */
cpu_next_t k16_PrestoChangoSelector(W16Host *host, GuestRegs *regs)
{
    uint16_t to = w16_arg16(host, regs, 0);
    CpuDescriptor descriptor;
    CpuDescriptor before;

    if (!present(host, w16_arg16(host, regs, 2), &descriptor) ||
        (!owned(host, to) && !present(host, to, &before))) {
        w16_set_ax(regs, 0);
        return CpuGoOn;
    }
    descriptor =
        cpu_descriptor(base_of(descriptor), limit_of(descriptor),
                       (descriptor.high & EXECUTABLE) != 0 ? CpuSegmentData16 : CpuSegmentCode16);
    w16_set_ax(regs, cpu_segments_set(host->vm, to, 1, &descriptor) ? to : 0U);

    return CpuGoOn;
}

cpu_next_t k16_GetSelectorBase(W16Host *host, GuestRegs *regs)
{
    CpuDescriptor descriptor;

    w16_set_dx_ax(regs,
                  present(host, w16_arg16(host, regs, 0), &descriptor) ? base_of(descriptor) : 0);

    return CpuGoOn;
}

uint32_t w16_segment_size(W16Host *host, uint16_t selector)
{
    CpuDescriptor descriptor;

    return present(host, selector, &descriptor) ? limit_of(descriptor) + 1U : 0U;
}

cpu_next_t k16_GetSelectorLimit(W16Host *host, GuestRegs *regs)
{
    CpuDescriptor descriptor;

    w16_set_dx_ax(regs,
                  present(host, w16_arg16(host, regs, 0), &descriptor) ? limit_of(descriptor) : 0);

    return CpuGoOn;
}

/* A segment of the task's own made anew: its base or its limit changed, its kind kept. */
static bool reset(W16Host *host, uint16_t selector, bool base, uint32_t value)
{
    CpuDescriptor descriptor;
    bool code = false;
    uint32_t old_base = 0;
    uint32_t old_limit = 0;

    if (!owned(host, selector)) {
        return false;
    }
    if (present(host, selector, &descriptor)) {
        code = (descriptor.high & EXECUTABLE) != 0;
        old_base = base_of(descriptor);
        old_limit = limit_of(descriptor);
    }
    descriptor = cpu_descriptor(base ? value : old_base, base ? old_limit : value,
                                code ? CpuSegmentCode16 : CpuSegmentData16);

    return cpu_segments_set(host->vm, selector, 1, &descriptor);
}

/* SetSelectorBase(wSelector, dwBase): the selector, or 0. */
cpu_next_t k16_SetSelectorBase(W16Host *host, GuestRegs *regs)
{
    uint16_t selector = w16_arg16(host, regs, 4);

    w16_set_ax(regs, reset(host, selector, true, w16_arg32(host, regs, 0)) ? selector : 0U);

    return CpuGoOn;
}

/* SetSelectorLimit(wSelector, dwLimit): 0. */
cpu_next_t k16_SetSelectorLimit(W16Host *host, GuestRegs *regs)
{
    (void) reset(host, w16_arg16(host, regs, 4), false, w16_arg32(host, regs, 0));
    w16_set_ax(regs, 0);

    return CpuGoOn;
}
