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
#include "freedos_parts.h"

#define DRIVE_C "C:\\"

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

/* The room on a C: that Setup's own CD did not look at (disk.c): the PC started from it. */
static void look_at_room(SetupDisk *disk)
{
    DWORD cluster_sectors;
    DWORD sector_bytes;
    DWORD free_clusters;
    DWORD clusters;

    if (GetDiskFreeSpaceA(DRIVE_C, &cluster_sectors, &sector_bytes, &free_clusters, &clusters)) {
        disk->cluster_bytes = cluster_sectors * sector_bytes;
        disk->free_kb = free_clusters * (disk->cluster_bytes / 512) / 2;
    }
}

/* The drive an installed Windows is on that is the source. */
static char windows_drive(const SetupState *state)
{
    return state->source == SetupSourceSecondDisk ? 'D' : 'C';
}

BOOL setup_windows_has(const SetupState *state, const SetupFile *file)
{
    char drive = windows_drive(state);

    return state->source == SetupSourceCabinets ? in_cabinets(0, file) : on_drive(&drive, file);
}

BOOL setup_windows_look(SetupState *state)
{
    char drive = windows_drive(state);

    if (!state->cd_start) {
        look_at_room(&state->disk);
    }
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

static SetupPackageList *parts(SetupState *state)
{
    return &state->windows;
}

static BOOL group_at(const SetupState *state, DWORD index, SetupGroup *group)
{
    (void) state;
    if (index >= setup_component_groups_len) {
        return FALSE;
    }
    lstrcpyA(group->key, setup_component_groups[index].key);
    lstrcpyA(group->name, setup_component_groups[index].name);

    return TRUE;
}

static const char *page_text(const SetupState *state)
{
    if (state->source == SetupSourceWindows) {
        return "Drive C: has all of these already. Click the check boxes of what you want on "
               "Forever95's Start menu, and of the sounds it plays. For single ones, click "
               "Details.";
    }

    return "Click the check boxes of what you want to take from Windows 95. A gray check means "
           "that only some of it is taken. To choose single ones, click Details.";
}

static const char *box_text(DWORD group)
{
    return setup_component_groups[group].choose;
}

/* A wallpaper has nothing said of it but what its group has. */
static void about(const SetupState *state, DWORD group, DWORD part, char *said)
{
    const char *text = part != SETUP_PACKAGE_NONE ? setup_components[part].about : 0;

    if (text == 0) {
        text = setup_component_groups[group].about;
    }
    if (text != 0) {
        lstrcpyA(said, text);
    } else {
        setup_components_titles(&state->windows, group, said, SETUP_ABOUT_SIZE);
    }
}

static SetupPackageSize group_size(const SetupState *state, DWORD group)
{
    return setup_components_size(&state->windows, group);
}

/* With FreeDOS and Forever95 when Setup's CD puts them on the disk too. */
static DWORD room(const SetupState *state)
{
    DWORD windows = setup_packages_room(setup_components_size(&state->windows, SETUP_EVERY_GROUP),
                                        state->disk.cluster_bytes);

    return state->cd_start ? setup_freedos_room(state) + windows : windows;
}

const SetupPartsKind setup_windows_parts = {
    .text = page_text,
    .box_text = box_text,
    .own_pictures = TRUE,
    .parts = parts,
    .group = group_at,
    .about = about,
    .group_size = group_size,
    .room = room,
};
