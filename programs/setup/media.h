/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * What Setup's own CD puts on drive C: of a PC it started (ADR-603):
 * FreeDOS's packages, unpacked under C:\FREEDOS as FreeDOS's own installer
 * lays them out, its kernel and its start files, and Forever95's files, the
 * ones SETUP.INI lists for SETUP.EXE, which copies them on a PC with a DOS.
 */

#ifndef _MEDIA_H_
#define _MEDIA_H_

#include "win32.h"

#include "packages.h"

typedef struct SetupMedia
{
    /* The drive the CD is in, "E:\\". */
    char root[4];
    /* SETUP.INI, FREEDOS.INI and FreeDOS's boot code, read whole. */
    const char *files;
    DWORD files_length;
    const char *freedos;
    DWORD freedos_length;
    const BYTE *boot;
    /* FREEDOS.INI's packages, each chosen until the wizard is told otherwise. */
    SetupPackageList packages;
    /* Forever95's own files, and their bytes. */
    DWORD files_count;
    DWORD files_bytes;
} SetupMedia;

struct SetupState;

/**
 * @brief Find the CD among the CD-ROM drives and read its lists
 */
BOOL setup_media_open(SetupMedia *media);

/**
 * @brief The room, in KB, the packages chosen and Forever95 take in clusters
 *        of @p cluster_bytes
 */
DWORD setup_media_room(const SetupMedia *media, BOOL sources, DWORD cluster_bytes);

/**
 * @brief The steps setup_media_install tells of
 */
DWORD setup_media_steps(const struct SetupState *state);

/**
 * @brief Prepare the disk and put everything on it
 *
 * @return NULL, or what stopped it, for the wizard to say
 */
const char *setup_media_install(struct SetupState *state);

#endif
