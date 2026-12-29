/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/* An engine's memory in a program of ours: the process's heap. */
#include "stdlib.h"
#include "win32.h"

void *malloc(size_t size)
{
    return HeapAlloc(GetProcessHeap(), 0, size);
}

void free(void *block)
{
    if (block != 0) {
        (void) HeapFree(GetProcessHeap(), 0, block);
    }
}
