/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 */

/*
 * The icons of another program's file, as a shell shows them (ADR-189). A
 * program is still a boot module, not a file on C: (ADR-168), so the name is
 * found as CreateProcessA finds a program: bare, or in the root of C:. Its
 * icon groups are read from its bytes as they are, without loading it: a PE
 * image's resource directory, or a 16-bit Windows module's resource table
 * (ADR-515). An icon file, or a cursor file, is one icon, its pictures the
 * sizes it comes in (ADR-635).
 */

#include "shell32.h"

#include "gui_gateway.h"
#include "kernel32.h"
#include "libk.h"
#include "load_set.h"
#include "ne_resource.h"
#include "process.h"
#include "resource.h"
#include "user32_internal.h"
#include "user_access.h"

/* SM_CXICON and SM_CXSMICON: the sizes ExtractIconExA makes its two kinds at. */
#define LARGE_ICON 32U
#define SMALL_ICON 16U
#define PATH_MAX_BYTES 260U
/* What ExtractIconA answers for a file that is there but not an image (PROVISIONAL, B4). */
#define NOT_AN_IMAGE 1U

typedef struct
{
    PeHeaders headers;
    PeResourceFile file;
    NeResourceFile ne_file;
    PeResourceSource source;
    /* An icon file's bytes, NULL for a program's file. */
    const uint8_t *icon_file;
    uint32_t icon_file_size;
} ExtractImage;

/* The headers are too large for the kernel's stack, and every call runs under the gateway. */
static ExtractImage image;

typedef enum
{
    ExtractFound,
    ExtractNoFile,
    ExtractNotImage
} extract_open_t;

/*
 * What a call reads before it enters the gateway, where nothing may wait: a
 * file a drive holds is read whole first (ADR-200).
 */

static void read_named(ExtractRead *read)
{
    read->set = NULL;
    read->bytes = NULL;
    read->size = 0;
    if (read->named) {
        read->bytes = k32_program_file(read->name, &read->set, &read->size);
    }
}

static void read_first(const char *name_pointer, ExtractRead *read)
{
    read->named = name_pointer != NULL &&
                  process_user_string(read->name, sizeof(read->name), name_pointer) == UserAccessOk;
    read_named(read);
}

static void read_done(ExtractRead *read)
{
    if (read->set != NULL) {
        load_set_end(read->set);
    }
}

bool shell32_extract_bytes(const ExtractRead *read, const uint8_t **bytes_out, uint32_t *size_out)
{
    *bytes_out = read->bytes;
    *size_out = read->size;
    if (read->bytes == NULL && read->named) {
        const BootObject *program = k32_program_named(read->name);

        if (program != NULL) {
            *bytes_out = boot_object_data(program);
            *size_out = program->bytes.size;
        }
    }

    return *bytes_out != NULL;
}

/* The file a drive held, read before the gateway, or else a boot module of that name. */
static extract_open_t open_image(const ExtractRead *read)
{
    const uint8_t *bytes;
    uint32_t size;

    if (!shell32_extract_bytes(read, &bytes, &size)) {
        return ExtractNoFile;
    }

    /* Told by its bytes, whatever its name (PROVISIONAL: unmeasured, B8). */
    image.icon_file = user32_is_icon_file(bytes, size) ? bytes : NULL;
    image.icon_file_size = size;
    if (image.icon_file != NULL) {
        return ExtractFound;
    }

    if (pe_validate(bytes, size, PeImageWindowsExecutable, &image.headers) != PeOk &&
        pe_validate(bytes, size, PeImageExecutable, &image.headers) != PeOk &&
        pe_validate(bytes, size, PeImageLibrary, &image.headers) != PeOk) {
        /*
         * A 16-bit module's groups are counted and taken as a PE's are, so
         * one with none counts 0 and gives no icon (PROVISIONAL: Windows
         * 95's answers for an NE file without icons are unmeasured, B8).
         */
        image.ne_file = (NeResourceFile) {bytes, size};
        return ne_resource_file_source(&image.ne_file, &image.source) ? ExtractFound
                                                                      : ExtractNotImage;
    }

    image.file = (PeResourceFile) {bytes, size, &image.headers};
    image.source = pe_resource_file_source(&image.file);

    return ExtractFound;
}

/*
 * Which group an index names: from 0, the groups in the directory's order;
 * below -1, the group whose number is minus the index. An icon file is the
 * one at 0, with no number.
 */
static bool group_named(int32_t index, PeResourceName *name_out)
{
    PeResourceName groups = pe_resource_id(PE_RESOURCE_GROUP_ICON);

    if (image.icon_file != NULL) {
        *name_out = pe_resource_id(0);
        return index == 0;
    }
    if (index < -1) {
        *name_out = pe_resource_id((uint16_t) -index);
        return true;
    }

    return index >= 0 &&
           pe_resource_nth(&image.source, &groups, (uint32_t) index, name_out) == PeResourceFound;
}

static uint32_t group_count(void)
{
    PeResourceName groups = pe_resource_id(PE_RESOURCE_GROUP_ICON);

    return image.icon_file != NULL ? 1U : pe_resource_count(&image.source, &groups);
}

/* The picture of a group group_named found, at a size. */
static uint32_t group_icon(const GuiCall *call, const PeResourceName *group, uint32_t size)
{
    if (image.icon_file != NULL) {
        return user32_icon_from_icon_file(call, image.icon_file, image.icon_file_size, size);
    }

    return user32_icon_from_file(call, &image.source, group, size);
}

/*
 * The icon at an index, at SM_CXICON's size; an index of -1 asks how many
 * there are. A file that is not there, or has no such icon, gives NULL
 * (PROVISIONAL: never measured, B4).
 */
DWORD WINAPI sh32_ExtractIconA(DWORD hInst, const char *lpszExeFileName, UINT nIconIndex)
{
    GuiCall call;
    DWORD answer = 0;
    PeResourceName group;
    ExtractRead read;

    (void) hInst;

    read_first(lpszExeFileName, &read);
    gui_gateway_enter(&call, GuiOpLoadResource);

    extract_open_t opened = open_image(&read);

    if (opened == ExtractNotImage) {
        answer = NOT_AN_IMAGE;
    } else if (opened == ExtractFound && (int32_t) nIconIndex == -1) {
        answer = group_count();
    } else if (opened == ExtractFound && group_named((int32_t) nIconIndex, &group)) {
        answer = group_icon(&call, &group, LARGE_ICON);
    }

    gui_gateway_leave(&call);
    read_done(&read);

    return answer;
}

/* One icon of each size asked for, written out where its array asks. */
static bool extract_one(const GuiCall *call, const PeResourceName *group, DWORD *large,
                        DWORD *small, uint32_t index)
{
    bool made = false;

    if (large != NULL) {
        DWORD icon = group_icon(call, group, LARGE_ICON);

        made = made || icon != 0;
        (void) process_copy_out(large + index, &icon, sizeof(icon));
    }
    if (small != NULL) {
        DWORD icon = group_icon(call, group, SMALL_ICON);

        made = made || icon != 0;
        (void) process_copy_out(small + index, &icon, sizeof(icon));
    }

    return made;
}

/*
 * Up to @p nIcons icons from an index on, large ones at SM_CXICON's size and
 * small ones at SM_CXSMICON's, into whichever arrays are given; the answer
 * is how many were made, or with -1 and no arrays how many the file has
 * (PROVISIONAL: never measured, B4).
 */
UINT WINAPI sh32_ExtractIconExA(const char *lpszFile, LONG nIconIndex, DWORD *phiconLarge,
                                DWORD *phiconSmall, UINT nIcons)
{
    GuiCall call;
    UINT made = 0;
    ExtractRead read;

    read_first(lpszFile, &read);
    gui_gateway_enter(&call, GuiOpLoadResource);

    if (open_image(&read) == ExtractFound) {
        if (nIconIndex == -1 && phiconLarge == NULL && phiconSmall == NULL) {
            made = group_count();
        } else {
            for (UINT index = 0; index < nIcons; index++) {
                PeResourceName group;
                int32_t at = nIconIndex < -1 ? nIconIndex : nIconIndex + (int32_t) index;

                if (!group_named(at, &group) ||
                    !extract_one(&call, &group, phiconLarge, phiconSmall, index)) {
                    break;
                }
                made++;
                if (nIconIndex < -1) {
                    break;
                }
            }
        }
    }

    gui_gateway_leave(&call);
    read_done(&read);

    return made;
}

void shell32_extract_read(const char *name, ExtractRead *read)
{
    size_t length = strlen(name);

    read->named = length < sizeof(read->name);
    if (read->named) {
        memcpy(read->name, name, length + 1);
    }
    read_named(read);
}

void shell32_extract_done(ExtractRead *read)
{
    read_done(read);
}

uint32_t shell32_extract_icon(const GuiCall *call, const ExtractRead *read, int32_t index,
                              uint32_t size)
{
    PeResourceName group;

    if (open_image(read) != ExtractFound || !group_named(index, &group)) {
        return 0;
    }

    return group_icon(call, &group, size);
}
