/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Windows 95's components that Forever95 runs, the ones Setup takes from a
 * Windows source (ADR-456): each one's files, where Windows 95 puts them, and
 * its Start menu shortcut under Windows 95's name. All or nothing: Setup
 * takes every component the source has all the files of, and none of
 * another. The table holds only what this tree's tests hold running.
 */

#ifndef _COMPONENTS_H_
#define _COMPONENTS_H_

#include <stdbool.h>
#include <stdint.h>

typedef struct SetupFile
{
    /* Its short name, as a cabinet keeps it. */
    const char *name;
    /* Where Windows 95 puts it. */
    const char *folder;
    /* Its name there, when that is not its short one. */
    const char *installed;
} SetupFile;

typedef struct SetupLink
{
    /* Below the Start menu's Programs. */
    const char *folder;
    const char *title;
    /* The component's file it starts. */
    uint32_t file;
} SetupLink;

/*
 * A sound of Windows 95's scheme: the event, a key under the registry's
 * AppEvents\Schemes\Apps\.Default, and the component's file it plays.
 */
typedef struct SetupSound
{
    const char *event;
    uint32_t file;
} SetupSound;

typedef struct SetupComponent
{
    const char *title;
    const SetupFile *files;
    uint32_t files_len;
    const SetupLink *links;
    uint32_t links_len;
    const SetupSound *sounds;
    uint32_t sounds_len;
} SetupComponent;

/* Whether a source has a file. */
typedef bool (*setup_has_t)(void *context, const SetupFile *file);

extern const SetupComponent setup_components[];
extern const uint32_t setup_components_len;

/**
 * @brief The components a source has every file of: bit n for component n
 */
uint32_t setup_components_found(setup_has_t has, void *context);

/**
 * @brief Where a file goes: its folder and its installed name, into @p out
 * @param drive The drive letter in place of the folder's C:, as a second
 *        disk's old installation has it
 */
bool setup_components_path(const SetupFile *file, char drive, char *out, uint32_t size);

#endif
