/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Windows 95's components that Forever95 runs, the ones Setup takes from a
 * Windows source (ADR-456, ADR-606), in the groups its wizard offers them in:
 * each one's files, where Windows 95 puts them, its Start menu shortcut under
 * Windows 95's name and the sounds it sets. Setup offers a component only
 * when the source has all of its files but those it does without, and the
 * wizard's list of them is one of parts, as FreeDOS's packages are
 * (packages.h). Any of them works with the others left out, but for the one it
 * needs. The table holds only what this tree's tests hold running.
 */

#ifndef _COMPONENTS_H_
#define _COMPONENTS_H_

#include <stdbool.h>
#include <stdint.h>

#include "packages.h"

typedef struct SetupFile
{
    /* Its short name, as a cabinet keeps it. */
    const char *name;
    /* Where Windows 95 puts it. */
    const char *folder;
    /* Its name there, when that is not its short one. */
    const char *installed;
    /* Its size in Windows 95 OSR2, by which the wizard tells the room. */
    uint32_t bytes;
} SetupFile;

typedef struct SetupLink
{
    /* Below the Start menu's Programs; empty for a shortcut in it. */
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

typedef enum
{
    SetupAccessories,
    SetupGames,
    SetupSounds,
    SetupWallpapers,
    SetupDosCommands,
    SetupSystemTools
} setup_component_group_t;

typedef struct SetupComponentGroup
{
    /* Its picture's name. */
    const char *key;
    const char *name;
    /* 0 for the titles of what there is of it. */
    const char *about;
    /* What its box says above the list. */
    const char *choose;
} SetupComponentGroup;

typedef struct SetupComponent
{
    /* Its picture's name. */
    const char *key;
    const char *title;
    /* 0 for what its group says. */
    const char *about;
    setup_component_group_t group;
    const SetupFile *files;
    uint32_t files_len;
    /* The last of them, which it does without where the source has none. */
    uint32_t optional_len;
    const SetupLink *links;
    uint32_t links_len;
    const SetupSound *sounds;
    uint32_t sounds_len;
    /* The title of the one it does not work without, or 0. */
    const char *needs;
    /* A file of Setup's own that comes with it, where the PC has none, or 0. */
    const SetupFile *own;
} SetupComponent;

/* Whether a source has a file. */
typedef bool (*setup_has_t)(void *context, const SetupFile *file);

/* The place among the groups that stands for all of them. */
#define SETUP_EVERY_GROUP 0xFFFFFFFFU

extern const SetupComponentGroup setup_component_groups[];
extern const uint32_t setup_component_groups_len;

extern const SetupComponent setup_components[];
extern const uint32_t setup_components_len;

/**
 * @brief Whether the component does without its file at @p file
 */
bool setup_components_optional(const SetupComponent *component, uint32_t file);

/**
 * @brief Make @p parts, a list of setup_components_len, say what a source
 *        offers, each component at its own place; the choices in it stay
 * @param has Whether the source has a file; 0 for a source that cannot be read
 *        yet, which offers them all
 * @param in_place The source is the Windows the PC starts, its files where
 *        they belong: there Setup offers only those it makes a shortcut or
 *        sets a sound for, and they take no room
 */
void setup_components_offer(setup_has_t has, void *context, bool in_place, SetupPackageList *parts);

/**
 * @brief What the files of @p group's components take, those Setup takes or all
 *        when it takes none; of SETUP_EVERY_GROUP, those it takes. A file that
 *        several share counts once
 */
SetupPackageSize setup_components_size(const SetupPackageList *parts, uint32_t group);

/**
 * @brief The titles of what there is of @p group, as "Paint and WordPad.", into
 *        @p out, cut where that ends
 */
void setup_components_titles(const SetupPackageList *parts, uint32_t group, char *out,
                             uint32_t size);

/**
 * @brief Where a file goes: its folder and its installed name, into @p out
 * @param drive The drive letter in place of the folder's C:, as a second
 *        disk's old installation has it
 */
bool setup_components_path(const SetupFile *file, char drive, char *out, uint32_t size);

#endif
