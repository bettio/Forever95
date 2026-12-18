/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Where Setup's DOS stage puts things on C: (ADR-454). A file of the Setup
 * CD's \F95 folder goes to the same path under C:\. A file there that it
 * replaces, a Windows' own or an earlier Forever95's, is first moved to the
 * same path under C:\F95OLD, unless an earlier Setup already kept a file
 * there: the first one kept is the machine's own, and it stays.
 */

#ifndef _SETUP_PATHS_H_
#define _SETUP_PATHS_H_

#include <stdbool.h>
#include <stdint.h>

/* What Setup replaces goes here, by its own path. */
#define SETUP_PATHS_ASIDE "C:\\F95OLD"

typedef enum
{
    /* Nothing is there: the file is copied. */
    SetupCopyNew,
    /* The machine's own file is there: it goes aside first. */
    SetupCopyAside,
    /* A file is there and one is already aside: it is copied over. */
    SetupCopyOver
} setup_copy_t;

/**
 * @brief The path a file of C: is kept at when Setup replaces it, into
 *        @p out; false for a path not on C: or one that does not fit
 */
bool setup_paths_aside(const char *path, char *out, uint32_t size);

/**
 * @brief The folder a path needs at @p depth, from its drive's root down:
 *        C:\WINDOWS at 0, C:\WINDOWS\SYSTEM at 1, ...; false past the
 *        last folder, or when it does not fit
 */
bool setup_paths_folder(const char *path, uint32_t depth, char *out, uint32_t size);

/**
 * @brief Whether a line of SETUP.INI's [Files] is a path Setup copies: short
 *        names, folders between them, no drive, nothing above the root
 */
bool setup_paths_entry(const char *entry);

/**
 * @brief What to do with a file the payload brings, given what is there
 */
setup_copy_t setup_paths_copy(bool target_exists, bool aside_exists);

#endif
