/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1996 Alexandre Julliard (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 */

#include "user32.h"

#include "codepage.h"
#include "file_path.h"
#include "frames.h"
#include "gui_gateway.h"
#include "gui_listbox.h"
#include "kernel32.h"
#include "libk.h"
#include "paging.h"
#include "physmap.h"
#include "process.h"
#include "thread.h"
#include "user32_internal.h"
#include "user_access.h"

#define LB_RESETCONTENT 0x0184U
#define LB_DIR 0x018DU

#define DDL_READONLY 0x0001U
#define DDL_HIDDEN 0x0002U
#define DDL_SYSTEM 0x0004U
#define DDL_DIRECTORY 0x0010U
#define DDL_ARCHIVE 0x0020U
#define DDL_POSTMSGS 0x2000U
#define DDL_DRIVES 0x4000U
#define DDL_EXCLUSIVE 0x8000U

/* The file attributes a DDL_ mask can ask for. */
#define DDL_FILE_BITS (DDL_READONLY | DDL_HIDDEN | DDL_SYSTEM | DDL_ARCHIVE)

#define ATTRIBUTE_HIDDEN 0x02U
#define ATTRIBUTE_SYSTEM 0x04U

/* A drive's item, "[-c-]", and a folder's, its name in brackets. */
#define LISTED_SIZE (FS_ALIAS_SIZE + 2U)

/*
 * What one LB_DIR lists, read from the drive into a frame of its own before
 * the gateway: nothing may wait for a drive's server under it, and the list
 * box's owner may run before the last item is in.
 */
typedef struct DirListing
{
    uint32_t count;
    DWORD error;
    Kernel32ListEntry entries[];
} DirListing;

#define DIR_LISTING_ENTRIES ((VM_PAGE_SIZE - sizeof(DirListing)) / sizeof(Kernel32ListEntry))

/* No pattern, or one the program cannot give, finds nothing: drives alone may be listed. */
static void read_listing(uint32_t pattern_address, DirListing *listing)
{
    char pattern[FILE_PATH_MAX];
    char full[FILE_PATH_MAX];
    int32_t part;

    listing->count = 0;
    listing->error = ERROR_SUCCESS;
    if (pattern_address == 0 ||
        process_user_string(pattern, sizeof(pattern), (const char *) (uintptr_t) pattern_address) !=
            UserAccessOk ||
        pattern[0] == '\0') {
        return;
    }
    if (process_path_full(pattern, full, &part) != FilePathOk) {
        listing->error = ERROR_PATH_NOT_FOUND;
        return;
    }
    listing->error =
        kernel32_list_entries(full, listing->entries, DIR_LISTING_ENTRIES, &listing->count);
}

static void lower_into(char *out, const char *text)
{
    for (; *text != '\0'; text++, out++) {
        *out = (char) codepage_lower_1252((uint8_t) *text);
    }
    *out = '\0';
}

/*
 * Q93WRAR: a hidden or system file is listed only when its attribute is asked
 * for, a read-only or archived one always; DDL_EXCLUSIVE lists only the files
 * that have one of the attributes asked for (exhid, exro). PROVISIONAL:
 * DDL_EXCLUSIVE with no attribute at all, which lists no file here.
 */
static bool file_listed(uint32_t attributes, uint32_t asked)
{
    if ((asked & DDL_EXCLUSIVE) != 0) {
        return (attributes & asked & DDL_FILE_BITS) != 0;
    }
    if ((attributes & ATTRIBUTE_HIDDEN) != 0 && (asked & DDL_HIDDEN) == 0) {
        return false;
    }

    return (attributes & ATTRIBUTE_SYSTEM) == 0 || (asked & DDL_SYSTEM) != 0;
}

/*
 * The files first, then the folders, each in the order the search found them
 * (Q93WRAR plain), placed in a sorted box (dirs); then the drives at the end.
 * The answer is the highest index a file or folder took, or the last drive's,
 * LB_ERR when nothing was added (dirm: lbdrv 6, lbexdir 2, lbnone -1).
 *
 * From Wine's LISTBOX_Directory (user32/listbox.c), changed November 2026.
 */
static int32_t add_listing(const GuiCall *call, uint32_t hwnd, uint32_t asked,
                           const DirListing *listing)
{
    char listed[LISTED_SIZE];
    int32_t highest = GUI_LB_ERR;

    /* PROVISIONAL: a folder that is not there lists nothing, not even the drives. */
    if (listing->error != ERROR_SUCCESS) {
        return GUI_LB_ERR;
    }
    for (uint32_t pass = 0; pass < 2; pass++) {
        for (uint32_t index = 0; index < listing->count; index++) {
            const Kernel32ListEntry *entry = &listing->entries[index];
            bool folder = (entry->attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;

            if (folder != (pass == 1)) {
                continue;
            }
            if (folder) {
                if ((asked & DDL_DIRECTORY) == 0 || strcmp(entry->name, ".") == 0) {
                    continue;
                }
                listed[0] = '[';
                lower_into(listed + 1, entry->name);
                memcpy(listed + strlen(listed), "]", 2);
            } else {
                if (!file_listed(entry->attributes, asked)) {
                    continue;
                }
                lower_into(listed, entry->name);
            }

            int32_t at = user32_listbox_add_listed(call, hwnd, listed, true);

            if (at < 0) {
                return at;
            }
            highest = at <= highest ? highest + 1 : at;
        }
    }
    if ((asked & DDL_DRIVES) != 0) {
        DWORD drives = k32_GetLogicalDrives();

        for (uint32_t letter = 0; letter < 26; letter++) {
            char drive[] = {'[', '-', (char) ('a' + letter), '-', ']', '\0'};

            if ((drives & (1U << letter)) == 0) {
                continue;
            }

            int32_t at = user32_listbox_add_listed(call, hwnd, drive, false);

            if (at < 0) {
                return at;
            }
            highest = at;
        }
    }

    return highest;
}

uint32_t user32_list_directory(const uint32_t arguments[4])
{
    uint32_t frame = 0;

    if (frame_alloc(paging_kernel_space()->allocator, &frame) != PhysOk) {
        return (uint32_t) GUI_LB_ERRSPACE;
    }

    DirListing *listing = phys_to_virt(frame);

    read_listing(arguments[3], listing);

    GuiCall call;
    int32_t answer = GUI_LB_ERR;

    gui_gateway_enter(&call, gui_op_for_procedure(LB_DIR, false, GuiOpClassProcedure));

    const GuiWindow *window = user32_window(arguments[0]);

    if (window != NULL && window->owner_tid == call.context.tid) {
        answer = add_listing(&call, arguments[0], arguments[2], listing);
    }

    gui_gateway_leave(&call);
    frame_free(paging_kernel_space()->allocator, frame);

    return (uint32_t) answer;
}

/* Whether a spec asks for a pattern rather than names a folder. */
static bool has_wildcard(const char *spec)
{
    for (; *spec != '\0'; spec++) {
        if (*spec == '*' || *spec == '?') {
            return true;
        }
    }

    return false;
}

/*
 * The spec's folder, made the current one, and its pattern left alone in
 * @p spec: a bare folder's pattern is *.* (Q93WRAR path, bare). The folder
 * keeps its root's separator, and a drive alone is the drive's current folder.
 */
static DWORD take_folder(char spec[FILE_PATH_MAX])
{
    char folder[FILE_PATH_MAX];
    int32_t split = -1;

    if (!has_wildcard(spec) && kernel32_is_folder(spec)) {
        DWORD error = kernel32_change_directory(spec);

        if (error == ERROR_SUCCESS) {
            memcpy(spec, "*.*", sizeof("*.*"));
        }
        return error;
    }
    for (int32_t at = 0; spec[at] != '\0'; at++) {
        if (spec[at] == '\\' || spec[at] == '/' || spec[at] == ':') {
            split = at;
        }
    }
    if (split < 0) {
        return ERROR_SUCCESS;
    }

    uint32_t kept = (uint32_t) split;

    if (spec[split] == ':' || (split == 2 && spec[1] == ':') || split == 0) {
        kept++;
    }
    memcpy(folder, spec, kept);
    folder[kept] = '\0';

    DWORD error = kernel32_change_directory(folder);

    if (error == ERROR_SUCCESS) {
        memmove(spec, spec + split + 1, strlen(spec + split + 1) + 1);
    }

    return error;
}

/*
 * Windows 95's 16-bit DlgDirList (Q93WRAR): the spec's folder becomes the
 * current one and the spec keeps its pattern; the list is emptied and LB_DIR
 * fills it from the spec, and the static shows the current folder in lower
 * case. A folder that is not there is FALSE with its error, the spec, the list
 * and the static untouched (nodir); a list or static the dialog lacks is
 * passed over (noid, nolist). With DDL_POSTMSGS the two messages are posted,
 * and Windows 95's list then showed nothing (post): LB_DIR goes without the
 * pattern (PROVISIONAL).
 */
int WINAPI u32_DlgDirListA(DWORD hDlg, char *lpPathSpec, int nIDListBox, int nIDStaticPath,
                           UINT uFileType)
{
    char spec[FILE_PATH_MAX];
    char shown[FILE_PATH_MAX];

    if (lpPathSpec != NULL) {
        if (process_user_string(spec, sizeof(spec), lpPathSpec) != UserAccessOk) {
            thread_set_last_error(ERROR_INVALID_PARAMETER);
            return FALSE;
        }

        DWORD error = take_folder(spec);

        if (error != ERROR_SUCCESS) {
            thread_set_last_error(error);
            return FALSE;
        }
        if (!process_copy_out(lpPathSpec, spec, (uint32_t) strlen(spec) + 1)) {
            thread_set_last_error(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
    }
    lower_into(shown, process_current_directory());

    GuiCall call;

    gui_gateway_enter(&call, GuiOpDialogItem);

    uint32_t list = nIDListBox != 0 ? user32_dialog_item(hDlg, (uint32_t) nIDListBox & 0xFFFFU) : 0;
    uint32_t path =
        nIDStaticPath != 0 ? user32_dialog_item(hDlg, (uint32_t) nIDStaticPath & 0xFFFFU) : 0;
    uint32_t asked = uFileType & ~DDL_POSTMSGS;

    if (list != 0 && (uFileType & DDL_POSTMSGS) != 0) {
        MSG reset = {list, LB_RESETCONTENT, 0, 0, 0, {0, 0}};
        MSG fill = {list, LB_DIR, asked, 0, 0, {0, 0}};

        (void) user32_post(&call, &reset);
        (void) user32_post(&call, &fill);
    } else if (list != 0) {
        (void) user32_send(&call, list, LB_RESETCONTENT, 0, 0, NULL);
        (void) user32_send(&call, list, LB_DIR, asked, (uint32_t) (uintptr_t) lpPathSpec, NULL);
    }
    if (path != 0 && user32_window(path) != NULL) {
        (void) user32_send_with(&call, path, WM_SETTEXT, 0, shown, (uint32_t) strlen(shown) + 1,
                                NULL, NULL);
    }

    gui_gateway_leave(&call);

    return TRUE;
}
