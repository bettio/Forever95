/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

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

    if (built == NULL) {
        char name[STUB_NAME_SIZE];

        if (module < W16ModuleCount) {
            stub_name((w16_module_t) module, ordinal, name, sizeof(name));
            host->os->stub(host->os_context, name);
        }
        return w16_end(host, W16_EXIT_UNBUILT);
    }

    cpu_next_t next = built->handler(host, regs);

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
