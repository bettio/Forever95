/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A task's 16-bit libraries (ADR-278): DLLs loaded from files into the
 * task's process, by its imports or by LoadLibrary, each once with a usage
 * count, entered at its LibEntry and ended with its WEP, as KERNEL keeps a
 * module's. Pure: files come through the host's W16Os.
 */
#ifndef _W16HOST_W16_LIBRARY_H_
#define _W16HOST_W16_LIBRARY_H_

#include <stdbool.h>
#include <stdint.h>

#include "w16_load.h"
#include "w16_ne.h"

#ifdef __cplusplus
extern "C" {
#endif

#define W16_LIBRARY_PATH_SIZE 128U

typedef struct W16Library
{
    bool used;
    /* Its module's name, in its file, of any length; and the file's full path. */
    const char *name;
    uint32_t name_length;
    char path[W16_LIBRARY_PATH_SIZE];
    const uint8_t *file;
    uint32_t file_size;
    W16Ne ne;
    W16Loaded loaded;
    /* The libraries it imports from, in its own list's order. */
    struct W16Library **needs;
    uint32_t need_count;
    uint16_t usage;
    /* Whether its LibEntry has run, in which order it was loaded, and which free has run its WEP,
     * 0 for none. */
    bool started;
    uint32_t order;
    uint32_t ended;
    /* The last walk along what libraries need that came by (module16.c). */
    uint32_t walk;
} W16Library;

#ifdef __cplusplus
}
#endif

#endif /* _W16HOST_W16_LIBRARY_H_ */
