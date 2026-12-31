/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "w16_handlers.h"
#include "w16_host.h"

#include <stddef.h>

#define STUB_NAME_SIZE 48U

static W16Host *host_of(Vm *vm)
{
    return (W16Host *) vm->callouts_context;
}

const W16Built *w16_built(const W16Host *host, w16_module_t module, uint16_t ordinal)
{
    const W16Registry *registry = host->registries[module];

    if (registry == NULL) {
        return NULL;
    }
    for (uint32_t at = 0; at < registry->count; at++) {
        if (registry->built[at].ordinal == ordinal) {
            return &registry->built[at];
        }
    }

    return NULL;
}

cpu_next_t w16_end(W16Host *host, uint16_t code)
{
    host->ended = true;
    host->exit_code = code;

    return CpuStop;
}

/*
 * A level ends only by returning, so the 32-bit frames between a nested
 * call and the task's start cannot be unwound: when the task stops inside a
 * nested call, its end runs from where the call came back.
 */
cpu_run_t w16_call_far(W16Host *host, GuestRegs *regs, uint16_t cs, uint16_t ip,
                       const uint16_t *words, uint32_t count)
{
    GuestRegs stack = *regs;
    const W16Level level = {host->level, regs->ss, (uint16_t) regs->esp};
    cpu_run_t run = CpuRunStopped;

    /* No 16-bit code runs while a Throw passes the calls between it and its Catch. */
    if (!host->thrown.on) {
        host->level = &level;
        run = cpu_call_far(host->vm, regs, cs, ip, words, count);
        host->level = level.outer;
    }
    if (run == CpuRunNotRun) {
        host->os->stub(host->os_context, "W16HOST!NESTING");
        (void) w16_end(host, W16_EXIT_NESTED);
    }
    if (run != CpuRunReturned && (host->ended || host->dos.ended || host->dos.faulted)) {
        w16_finish(host, &stack);
    }

    return run;
}

void w16_finish(W16Host *host, const GuestRegs *stack)
{
    if (!host->finishing && !host->dos.faulted && host->vm->depth < CPU_DEPTH_MAX) {
        host->finishing = true;
        w16_libraries_end(host, stack);
    }
    host->finishing = true;
    if (host->ended) {
        host->os->exit(host->os_context, host->exit_code);
    } else if (host->dos.faulted) {
        host->os->fault(host->os_context, host->dos.fault_vector);
    } else {
        host->os->exit(host->os_context, host->dos.exit_code);
    }
}

static uint32_t append(char *out, uint32_t at, uint32_t size, const char *text)
{
    while (*text != '\0' && at + 1U < size) {
        out[at++] = *text++;
    }
    out[at] = '\0';

    return at;
}

/* "MODULE!NAME", or "MODULE!#n" for an ordinal Windows 95's module does not have. */
static void stub_name(w16_module_t module, uint16_t ordinal, char *out, uint32_t size)
{
    const W16Export *entry = w16_export_at(module, ordinal);
    uint32_t at = append(out, 0, size, w16_modules[module].name);

    at = append(out, at, size, "!");
    if (entry != NULL) {
        (void) append(out, at, size, w16_export_name(module, entry));
        return;
    }

    char digits[6];
    uint32_t count = 0;

    do {
        digits[count++] = (char) ('0' + ordinal % 10U);
        ordinal = (uint16_t) (ordinal / 10U);
    } while (ordinal != 0);
    at = append(out, at, size, "#");
    while (count != 0 && at + 1U < size) {
        out[at++] = digits[--count];
    }
    out[at] = '\0';
}

cpu_next_t w16_entry(Vm *vm, uint32_t index, GuestRegs *regs)
{
    W16Host *host = host_of(vm);
    uint32_t module = index >> W16_ENTRY_MODULE_SHIFT;
    uint16_t ordinal = (uint16_t) (index & W16_ENTRY_ORDINAL_MASK);
    const W16Built *built =
        module < W16ModuleCount ? w16_built(host, (w16_module_t) module, ordinal) : NULL;

    if (module == W16_ENTRY_THUNKS) {
        host->live_entries++;

        cpu_next_t thunked = w16_thunk_entry(host, ordinal, regs);

        host->live_entries--;
        return host->thrown.on ? w16_throw_on(host, regs) : thunked;
    }
    if (built == NULL) {
        char name[STUB_NAME_SIZE];

        if (module < W16ModuleCount) {
            stub_name((w16_module_t) module, ordinal, name, sizeof(name));
            host->os->stub(host->os_context, name);
        }
        return w16_end(host, W16_EXIT_UNBUILT);
    }

    host->live_entries++;
    if (host->late_calls != NULL) {
        host->late_calls(host, regs);
    }

    cpu_next_t next = built->handler(host, regs);

    host->live_entries--;
    if (host->thrown.on) {
        return w16_throw_on(host, regs);
    }
    if (next != CpuGoOn || built->kind == W16Register) {
        return next;
    }

    return cpu_far_return(vm, regs, built->kind == W16Pascal ? built->arg_bytes : 0) ? CpuGoOn
                                                                                     : CpuStop;
}

bool w16_system_target(const W16Host *host, w16_module_t module, uint16_t ordinal,
                       uint16_t *selector_out, uint16_t *offset_out)
{
    const CpuEntries *block = &host->entries[module];
    uint32_t first = block->first_index & W16_ENTRY_ORDINAL_MASK;

    if (block->selector == 0 || ordinal < first || ordinal - first >= block->count) {
        return false;
    }
    *selector_out = block->selector;
    *offset_out = (uint16_t) (block->first_offset + block->stride * (ordinal - first));

    return true;
}
