/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "w16_load.h"

#include <stddef.h>

#define CHAIN_END 0xFFFFU
#define CHAIN_MAX 0x8000U
#define DGROUP_GRAIN 32U
#define COPY_PIECE 256U

/* The emulator's interrupts a floating-point fixup marks (Microsoft C's INT 34h to 3Dh). */
#define INT_OPCODE 0xCDU
#define FIRST_ESCAPE 0x34U
#define LAST_ESCAPE 0x3BU
#define WAIT_ONLY 0x3DU
#define FWAIT 0x9BU
#define ESCAPE_BASE 0xD8U
#define NOP 0x90U

/* An exported function's first bytes before the loader sees them: PUSH DS; POP AX; NOP, or MOV
 * AX,DS; NOP. */
#define PROLOG_SIZE 3U
#define MOV_AX_IMMEDIATE 0xB8U

uint16_t w16_heap_start(uint32_t minalloc, uint16_t stack)
{
    return (uint16_t) ((minalloc + stack + DGROUP_GRAIN) & ~(DGROUP_GRAIN - 1U));
}

uint32_t w16_dgroup_size(uint32_t minalloc, uint16_t stack, uint16_t heap)
{
    return (uint32_t) w16_heap_start(minalloc, stack) + heap;
}

static bool read_word(W16Global *global, uint16_t selector, uint16_t offset, uint16_t *out)
{
    return cpu_read16(global->vm, selector, offset, out);
}

static bool write_word(W16Global *global, uint16_t selector, uint16_t offset, uint16_t value)
{
    return cpu_write16(global->vm, selector, offset, value);
}

/* The segment @p number's (from 1) bytes from the file, the rest of it zero (as allocated). */
static bool fill(W16Global *global, const W16Ne *ne, uint16_t number, uint16_t selector)
{
    const W16NeSegment *segment = &ne->segments[number - 1U];

    for (uint32_t done = 0; done < segment->length; done += COPY_PIECE) {
        uint32_t count = segment->length - done < COPY_PIECE ? segment->length - done : COPY_PIECE;

        if (!cpu_write(global->vm, selector, done, &ne->file[segment->offset + done], count)) {
            return false;
        }
    }

    return true;
}

static bool target_of(W16Global *global, const W16Ne *ne, const W16Loaded *loaded,
                      const W16Imports *imports, const W16NeRelocation *relocation, W16Target *out)
{
    const char *module = NULL;
    const char *name = NULL;
    uint32_t module_length = 0;
    uint32_t name_length = 0;

    (void) global;
    out->constant = false;
    out->value = 0;
    switch (relocation->flags & W16_NE_TARGET_MASK) {
    case W16_NE_TARGET_INTERNAL: {
        uint8_t segment = (uint8_t) (relocation->target1 & 0xFFU);

        if (segment == W16_NE_ENTRY_MOVEABLE) {
            return w16_load_entry(ne, loaded, relocation->target2, out);
        }
        if (segment == 0 || segment > ne->segment_count) {
            return false;
        }
        out->selector = loaded->selectors[segment - 1U];
        out->offset = relocation->target2;
        return true;
    }
    case W16_NE_TARGET_ORDINAL:
        return w16_ne_import_module(ne, relocation->target1, &module, &module_length) &&
               imports->resolve(imports->context, module, module_length, relocation->target2, NULL,
                                0, out);
    case W16_NE_TARGET_NAME:
        return w16_ne_import_module(ne, relocation->target1, &module, &module_length) &&
               w16_ne_imported_name(ne, relocation->target2, &name, &name_length) &&
               imports->resolve(imports->context, module, module_length, 0, name, name_length, out);
    default:
        return false;
    }
}

/* One site: the value written, or added, as the source says. */
static bool write_site(W16Global *global, uint16_t selector, uint16_t site, uint8_t source,
                       const W16Target *target, bool additive)
{
    uint16_t offset = target->constant ? target->value : target->offset;
    uint16_t segment = target->constant ? target->value : target->selector;
    uint16_t old = 0;

    if (additive && !read_word(global, selector, site, &old)) {
        return false;
    }
    switch (source) {
    case W16_NE_SOURCE_LOBYTE: {
        uint8_t byte = (uint8_t) ((additive ? old : 0) + offset);

        return cpu_write(global->vm, selector, site, &byte, 1);
    }
    case W16_NE_SOURCE_SEGMENT:
        return write_word(global, selector, site, segment);
    case W16_NE_SOURCE_OFFSET:
        return write_word(global, selector, site, (uint16_t) ((additive ? old : 0) + offset));
    case W16_NE_SOURCE_FAR:
        return write_word(global, selector, site, (uint16_t) ((additive ? old : 0) + offset)) &&
               write_word(global, selector, (uint16_t) (site + 2U), target->constant ? 0 : segment);
    default:
        return false;
    }
}

/*
 * An emulator interrupt made the instruction it stands for, as Windows' loader
 * makes it with a coprocessor present: INT 34h to 3Bh, FWAIT and ESC 0 to 7;
 * INT 3Dh, FWAIT alone. INT 3Ch's segment-override form is left to the
 * emulator (PROVISIONAL: no program at hand uses it).
 */
static void float_fixup(W16Global *global, uint16_t selector, uint16_t site)
{
    uint8_t bytes[2] = {0, 0};

    if (!cpu_read(global->vm, selector, site, bytes, sizeof(bytes)) || bytes[0] != INT_OPCODE) {
        return;
    }
    if (bytes[1] >= FIRST_ESCAPE && bytes[1] <= LAST_ESCAPE) {
        bytes[1] = (uint8_t) (ESCAPE_BASE + bytes[1] - FIRST_ESCAPE);
    } else if (bytes[1] == WAIT_ONLY) {
        bytes[1] = NOP;
    } else {
        return;
    }
    bytes[0] = FWAIT;
    (void) cpu_write(global->vm, selector, site, bytes, sizeof(bytes));
}

static w16_load_error_t relocate(W16Global *global, const W16Ne *ne, W16Loaded *loaded,
                                 const W16Imports *imports, uint16_t number)
{
    uint16_t selector = loaded->selectors[number - 1U];
    uint16_t count = w16_ne_relocation_count(ne, number);

    for (uint16_t index = 0; index < count; index++) {
        W16NeRelocation relocation;
        W16Target target;
        bool additive;

        if (!w16_ne_relocation(ne, number, index, &relocation)) {
            return W16LoadBadRelocation;
        }
        additive = (relocation.flags & W16_NE_ADDITIVE) != 0;
        if ((relocation.flags & W16_NE_TARGET_MASK) == W16_NE_TARGET_OSFIXUP) {
            float_fixup(global, selector, relocation.offset);
            continue;
        }
        if (!target_of(global, ne, loaded, imports, &relocation, &target)) {
            loaded->unresolved++;
            continue;
        }
        if (additive) {
            if (!write_site(global, selector, relocation.offset, relocation.source, &target,
                            true)) {
                return W16LoadBadRelocation;
            }
            continue;
        }

        /* A chain: each site holds the next one's offset, until FFFFh. */
        uint16_t site = relocation.offset;

        for (uint32_t links = 0; site != CHAIN_END; links++) {
            uint16_t next = CHAIN_END;

            if (links >= CHAIN_MAX ||
                (relocation.source != W16_NE_SOURCE_LOBYTE &&
                 !read_word(global, selector, site, &next)) ||
                !write_site(global, selector, site, relocation.source, &target, false)) {
                return W16LoadBadRelocation;
            }
            site = relocation.source == W16_NE_SOURCE_LOBYTE ? CHAIN_END : next;
        }
    }

    return W16LoadOk;
}

/* The module's database: the NE header and the resident tables after it, from the file. */
static bool lay_module(W16Global *global, const W16Ne *ne, W16Loaded *out)
{
    uint32_t size = ne->entry_end - ne->header;
    uint16_t handle = w16_global_alloc(global, 0, size);

    out->module = w16_global_selector(handle);
    if (handle == 0 || !cpu_write(global->vm, out->module, 0, &ne->file[ne->header], size)) {
        out->module = handle != 0 ? out->module : 0;
        return false;
    }

    return true;
}

/*
 * Exported functions find their DGROUP in AX: in a library the loader makes
 * the prolog load it, in a program it makes it NOPs, and the caller's AX
 * (a MakeProcInstance thunk's) stands. Watcom's smart callbacks (MOV AX,SS)
 * and any other prolog are left as they are, and so is every one of a library
 * with no DGROUP, which runs on its caller's (run.w16_nodata).
 */
static void patch_prologs(W16Global *global, const W16Ne *ne, const W16Loaded *loaded)
{
    bool library = (ne->flags & W16_NE_LIBRARY) != 0;
    uint16_t count = w16_ne_entry_count(ne);

    if (library && loaded->dgroup == 0) {
        return;
    }

    for (uint32_t ordinal = 1; ordinal <= count; ordinal++) {
        W16NeEntry entry;
        uint8_t bytes[PROLOG_SIZE] = {0, 0, 0};

        if (!w16_ne_entry(ne, (uint16_t) ordinal, &entry)) {
            continue;
        }
        if ((entry.flags & W16_NE_ENTRY_EXPORTED) == 0 || entry.segment == 0 ||
            entry.segment > ne->segment_count ||
            (ne->segments[entry.segment - 1U].flags & W16_NE_SEGMENT_DATA) != 0) {
            continue;
        }

        uint16_t selector = loaded->selectors[entry.segment - 1U];

        if (!cpu_read(global->vm, selector, entry.offset, bytes, sizeof(bytes)) ||
            bytes[2] != NOP ||
            !((bytes[0] == 0x1EU && bytes[1] == 0x58U) ||
              (bytes[0] == 0x8CU && bytes[1] == 0xD8U))) {
            continue;
        }
        if (library) {
            bytes[0] = MOV_AX_IMMEDIATE;
            bytes[1] = (uint8_t) (loaded->dgroup & 0xFFU);
            bytes[2] = (uint8_t) (loaded->dgroup >> 8);
        } else {
            bytes[0] = NOP;
            bytes[1] = NOP;
        }
        (void) cpu_write(global->vm, selector, entry.offset, bytes, sizeof(bytes));
    }
}

void w16_unload(W16Global *global, const W16Ne *ne, const W16Loaded *loaded)
{
    if (loaded->module != 0) {
        (void) w16_global_free(global, (uint16_t) (loaded->module - 1U));
    }
    for (uint32_t at = 0; at < ne->segment_count; at++) {
        if (loaded->handles[at] != 0) {
            (void) w16_global_free(global, loaded->handles[at]);
        }
    }
}

bool w16_load_entry(const W16Ne *ne, const W16Loaded *loaded, uint16_t ordinal, W16Target *out)
{
    W16NeEntry entry;

    if (!w16_ne_entry(ne, ordinal, &entry)) {
        return false;
    }
    out->constant = entry.segment == W16_NE_ENTRY_CONSTANT;
    out->value = entry.offset;
    out->offset = entry.offset;
    out->selector = 0;
    if (!out->constant) {
        if (entry.segment == 0 || entry.segment > ne->segment_count) {
            return false;
        }
        out->selector = loaded->selectors[entry.segment - 1U];
    }

    return true;
}

w16_load_error_t w16_load(W16Global *global, const W16Ne *ne, const W16Imports *imports,
                          W16Loaded *out)
{
    w16_load_error_t error = w16_load_segments(global, ne, out);

    return error == W16LoadOk ? w16_load_bind(global, ne, imports, out) : error;
}

w16_load_error_t w16_load_segments(W16Global *global, const W16Ne *ne, W16Loaded *out)
{
    for (uint32_t at = 0; at < W16_NE_SEGMENTS_MAX; at++) {
        out->handles[at] = 0;
        out->selectors[at] = 0;
    }
    out->dgroup = 0;
    out->heap_start = 0;
    out->heap_end = 0;
    out->stack_top = 0;
    out->unresolved = 0;
    for (uint16_t number = 1; number <= ne->segment_count; number++) {
        const W16NeSegment *segment = &ne->segments[number - 1U];
        bool data = (segment->flags & W16_NE_SEGMENT_DATA) != 0;
        uint32_t size = segment->minalloc;
        uint16_t handle;

        if (number == ne->autodata) {
            size = w16_dgroup_size(segment->minalloc, ne->stack, ne->heap);
        }
        handle = data ? w16_global_alloc(global, W16_GMEM_MOVEABLE, size)
                      : w16_global_alloc_code(global, size);
        if (handle == 0) {
            w16_unload(global, ne, out);
            return W16LoadNoMemory;
        }
        out->handles[number - 1U] = handle;
        out->selectors[number - 1U] = w16_global_selector(handle);
        if (!fill(global, ne, number, out->selectors[number - 1U])) {
            w16_unload(global, ne, out);
            return W16LoadNoMemory;
        }
        if (number == ne->autodata) {
            out->dgroup = out->selectors[number - 1U];
            out->heap_start = w16_heap_start(segment->minalloc, ne->stack);
            out->heap_end = (uint16_t) (out->heap_start + ne->heap - 1U);
            out->stack_top = (uint16_t) (segment->minalloc + ne->stack);
        }
    }

    return W16LoadOk;
}

w16_load_error_t w16_load_bind(W16Global *global, const W16Ne *ne, const W16Imports *imports,
                               W16Loaded *out)
{
    w16_load_error_t error = W16LoadOk;

    for (uint16_t number = 1; number <= ne->segment_count && error == W16LoadOk; number++) {
        error = relocate(global, ne, out, imports, number);
    }
    if (error != W16LoadOk) {
        w16_unload(global, ne, out);
        return error;
    }
    patch_prologs(global, ne, out);
    if (!lay_module(global, ne, out)) {
        w16_unload(global, ne, out);
        return W16LoadNoMemory;
    }

    return out->unresolved != 0 ? W16LoadNoImport : W16LoadOk;
}
