/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "freedos_parts.h"

#include "dos/setup_ini.h"
#include "packages.h"

/* What Forever95 writes besides Setup. */
#define ROOM_SPARE_KB 10240UL

static const char *text(const SetupState *state)
{
    (void) state;

    return "Click the check boxes of the parts of FreeDOS you want. A gray check means that only "
           "some of a part's programs are installed. To choose them, click Details.";
}

static const char *box_text(DWORD group)
{
    (void) group;

    return "Click the check box of each program you want.";
}

static SetupPackageList *parts(SetupState *state)
{
    return &state->media.packages;
}

static BOOL group_at(const SetupState *state, DWORD index, SetupGroup *group)
{
    return setup_packages_group(state->media.freedos, state->media.freedos_length, index, group);
}

/* What the CD's list says, under the package's name or the group's. */
static void about(const SetupState *state, DWORD group, DWORD part, char *said)
{
    const SetupMedia *media = &state->media;
    const char *name = 0;
    SetupGroup its_group;

    if (part != SETUP_PACKAGE_NONE) {
        name = media->packages.packages[part].name;
    } else if (group_at(state, group, &its_group)) {
        name = its_group.key;
    }
    said[0] = '\0';
    if (name != 0) {
        setup_ini_get(media->freedos, media->freedos_length, "About", name, said, SETUP_ABOUT_SIZE);
    }
}

static SetupPackageSize group_size(const SetupState *state, DWORD group)
{
    return setup_packages_group_size(&state->media.packages, group);
}

DWORD setup_freedos_room(const SetupState *state)
{
    return setup_media_room(&state->media, state->sources, state->disk.cluster_bytes) +
           ROOM_SPARE_KB;
}

const SetupPartsKind setup_freedos_parts = {
    .text = text,
    .box_text = box_text,
    .sources = "FreeDOS's source code",
    .sorted = TRUE,
    .parts = parts,
    .group = group_at,
    .about = about,
    .group_size = group_size,
    .room = setup_freedos_room,
};
