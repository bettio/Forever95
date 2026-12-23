/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "windows_parts.h"

#include "components.h"

static bool nowhere(void *context, const SetupFile *file)
{
    (void) context;
    (void) file;

    return false;
}

static bool in_cabinets(void *context, const SetupFile *file)
{
    (void) context;

    return setup_cabinets_has(file->name) != FALSE;
}

/* The installed file on the drive whose letter is @p context's: Windows 95's paths are C:'s. */
static bool on_drive(void *context, const SetupFile *file)
{
    char path[SETUP_PATH_SIZE];

    return setup_components_path(file, *(const char *) context, path, SETUP_PATH_SIZE) &&
           setup_file_exists(path);
}

BOOL setup_windows_start(SetupState *state)
{
    SetupPackageList *parts = &state->windows;

    parts->packages = VirtualAlloc(0, setup_components_len * sizeof(*parts->packages),
                                   MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (parts->packages == 0) {
        return FALSE;
    }
    parts->count = setup_components_len;
    for (DWORD i = 0; i < parts->count; i++) {
        parts->packages[i].chosen = true;
    }
    setup_components_offer(nowhere, 0, false, parts);

    return TRUE;
}

BOOL setup_windows_look(SetupState *state)
{
    char drive = state->source == SetupSourceSecondDisk ? 'D' : 'C';

    switch (state->source) {
    case SetupSourceCabinets:
        if (!setup_cabinets_open(state->cabinets)) {
            setup_components_offer(0, 0, false, &state->windows);
            return FALSE;
        }
        setup_components_offer(in_cabinets, 0, false, &state->windows);
        break;
    case SetupSourceWindows:
    case SetupSourceSecondDisk:
        setup_components_offer(on_drive, &drive, state->source == SetupSourceWindows,
                               &state->windows);
        break;
    default:
        setup_components_offer(nowhere, 0, false, &state->windows);
        break;
    }

    return TRUE;
}
