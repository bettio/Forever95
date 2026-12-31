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

/*
 * What the loader adds to the word at a floating-point place where the PC has
 * a coprocessor. Compilers write the instructions themselves: each behind an
 * FWAIT, which becomes a NOP, and a wait of its own as NOP, FWAIT, which
 * becomes INT 3Dh, the wait that WIN87EM serves. Windows 95 was asked with
 * other bytes at such places too: it adds, whatever stands there (2026-12-31).
 */
#define PLACE_INSTRUCTION 0xFFF5U
#define PLACE_WAIT 0xA23DU
/* The kind of place that is a wait; the others are instructions, a kind a segment prefix. */
#define PLACE_IS_WAIT 6U
#define NOP 0x90U

/* An exported function's first bytes before the loader sees them: PUSH DS; POP AX; NOP, or MOV
 * AX,DS; NOP. */
#define PROLOG_SIZE 3U
/* The two words before a piece of an iterated segment. */
#define PIECE_HEAD 4U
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

/* @p size bytes of the module's into its segment at @p to, a piece at a time. */
static bool put_piece(W16Global *global, uint16_t selector, uint32_t to, const uint8_t *bytes,
                      uint32_t size)
{
    for (uint32_t done = 0; done < size; done += COPY_PIECE) {
        uint32_t count = size - done < COPY_PIECE ? size - done : COPY_PIECE;

        if (!cpu_write(global->vm, selector, to + done, &bytes[done], count)) {
            return false;
        }
    }

    return true;
}

/*
 * The segment @p number's (from 1) bytes from the file, the rest of it zero
 * (as allocated). An iterated segment is a row of pieces, each a word that
 * says how often, a word that says how long, and the bytes: Borland's linker
 * stores the data of Delphi's programs so.
 */
static bool fill(W16Global *global, const W16Ne *ne, uint16_t number, uint16_t selector)
{
    const W16NeSegment *segment = &ne->segments[number - 1U];
    const uint8_t *bytes = &ne->file[segment->offset];
    uint32_t made = 0;

    if ((segment->flags & W16_NE_SEGMENT_ITERATED) == 0) {
        return put_piece(global, selector, 0, bytes, segment->length);
    }
    for (uint32_t at = 0; at + PIECE_HEAD <= segment->length;) {
        uint32_t times = (uint32_t) bytes[at] | (uint32_t) bytes[at + 1U] << 8;
        uint32_t size = (uint32_t) bytes[at + 2U] | (uint32_t) bytes[at + 3U] << 8;

        at += PIECE_HEAD;
        if (size > segment->length - at || times * size > segment->minalloc - made) {
            return false;
        }
        for (; times != 0 && size != 0; times--, made += size) {
            if (!put_piece(global, selector, made, &bytes[at], size)) {
                return false;
            }
        }
        at += size;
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

static void float_fixup(W16Global *global, uint16_t selector, const W16NeRelocation *place)
{
    uint16_t word;

    if (read_word(global, selector, place->offset, &word)) {
        word =
            (uint16_t) (word + (place->target1 == PLACE_IS_WAIT ? PLACE_WAIT : PLACE_INSTRUCTION));
        (void) write_word(global, selector, place->offset, word);
    }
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
            float_fixup(global, selector, &relocation);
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
