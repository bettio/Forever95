/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* STYLE EXCEPTION: entry points keep the Windows spelling of the API they
 * implement, so the export table and the implementation read alike.
 */

#include "shell32.h"

#include "file.h"
#include "fs_protocol.h"
#include "gui_gateway.h"
#include "icon.h"
#include "kernel32.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "recycle.h"
#include "registry.h"
#include "user32_internal.h"
#include "user_access.h"

#define FO_MOVE 1U
#define FO_COPY 2U
#define FO_DELETE 3U
#define FO_RENAME 4U

#define FOF_MULTIDESTFILES 0x0001U
#define FOF_NOCONFIRMATION 0x0010U
#define FOF_ALLOWUNDO 0x0040U
#define FOF_FILESONLY 0x0080U

#define FILE_ATTRIBUTE_READONLY 0x01U
#define FILE_ATTRIBUTE_ARCHIVE 0x20U

#define ERROR_DISK_FULL 112U

#define IDYES 6U
#define IDNO 7U
/* Yes to All, the templates' 12807. */
#define ID_YES_TO_ALL 12807U

/* SHFILEOPSTRUCTA, packed into 30 bytes as Windows 95's SHELL32 reads it (R9:1206-1208). */
typedef struct __attribute__((packed))
{
    DWORD hwnd;
    DWORD wFunc;
    DWORD pFrom;
    DWORD pTo;
    WORD fFlags;
    DWORD fAnyOperationsAborted;
    DWORD hNameMappings;
    DWORD lpszProgressTitle;
} SHFILEOPSTRUCTA;

_Static_assert(sizeof(SHFILEOPSTRUCTA) == 30, "SHFILEOPSTRUCTA is 30 bytes");

/* The names a call takes, each a full path: enough for a folder's worth chosen at once. */
#define OP_NAMES_MAX 64U
#define OP_LIST_BYTES 4096U
/* Entries of one folder recycled at once, and how deep a folder's folders go. */
#define OP_FOLDER_ENTRIES 128U
#define OP_DEPTH_MAX 8U
/* INFO's room: as many records as a bin is let hold here (PROVISIONAL). */
#define OP_INFO_RECORDS 256U
#define OP_INFO_CAPACITY (RECYCLE_HEADER_SIZE + OP_INFO_RECORDS * RECYCLE_RECORD_SIZE)

#define BIN_KEY "SOFTWARE\\Classes\\CLSID\\{645FF040-5081-101B-9F08-00AA002F954E}\\DefaultIcon"
/* Its Full value's index in SHELL32 (`shell32.dll,32`). */
#define BIN_FULL_INDEX 32U

typedef struct
{
    char list[OP_LIST_BYTES];
    uint32_t count;
    const char *names[OP_NAMES_MAX];
    char full[OP_NAMES_MAX][FILE_PATH_MAX];
} OpNames;

/* What a run of deletes remembers: Yes to All given for programs, for read-only files, for any. */
typedef struct
{
    DWORD owner;
    bool all_programs;
    bool all_read_only;
    bool cancelled;
    bool aborted;
} OpState;

/* The operation's working memory, too large for a kernel stack, in frames taken at boot. */
typedef struct
{
    OpNames from;
    OpNames to;
    uint8_t info[OP_INFO_CAPACITY];
    Kernel32ListEntry entries[OP_DEPTH_MAX][OP_FOLDER_ENTRIES];
} OpWork;

static OpWork *work_area;
static bool work_busy;

#define work (*work_area)

bool shell32_file_op_boot(PhysAllocator *allocator)
{
    PhysRange range;

    if (phys_allocate_aligned_range(allocator, sizeof(OpWork), PHYS_FRAME_SIZE, &range) != PhysOk) {
        return false;
    }
    work_area = phys_to_virt(range.base);

    return true;
}

/* A double-NUL list of names from the program, each made full. */
static bool read_names(DWORD pointer, OpNames *names)
{
    int32_t part;

    names->count = 0;
    if (pointer == 0) {
        return true;
    }
    memset(names->list, 0, sizeof(names->list));
    for (uint32_t at = 0; at + 1 < sizeof(names->list); at++) {
        if (!process_copy_in(names->list + at, (const void *) (uintptr_t) (pointer + at), 1)) {
            return false;
        }
        if (names->list[at] == '\0' && (at == 0 || names->list[at - 1] == '\0')) {
            break;
        }
    }
    for (const char *name = names->list; *name != '\0' && names->count < OP_NAMES_MAX;
         name += strlen(name) + 1) {
        if (process_path_full(name, names->full[names->count], &part) != FilePathOk) {
            return false;
        }
        names->names[names->count] = name;
        names->count++;
    }

    return true;
}

static const char *last_name(const char *full)
{
    const char *last = full + strlen(full);

    while (last != full && last[-1] != '\\') {
        last--;
    }

    return last;
}

/* A name as the boxes show it: the last one, its extension cut ("Q85doc", SB:75-194). */
static void shown_name(const char *full, char *out, size_t size)
{
    const char *name = last_name(full);
    size_t length = strlen(name);
    const char *dot = NULL;

    for (const char *at = name; *at != '\0'; at++) {
        if (*at == '.') {
            dot = at;
        }
    }
    if (dot != NULL && dot != name) {
        length = (size_t) (dot - name);
    }
    if (length >= size) {
        length = size - 1;
    }
    memcpy(out, name, length);
    out[length] = '\0';
}

static bool join(char *out, const char *folder, const char *name)
{
    size_t folder_length = strlen(folder);
    bool slash = folder_length != 0 && folder[folder_length - 1] == '\\';

    if (folder_length + 1 + strlen(name) + 1 > FILE_PATH_MAX) {
        return false;
    }
    memcpy(out, folder, folder_length);
    if (!slash) {
        out[folder_length++] = '\\';
    }
    memcpy(out + folder_length, name, strlen(name) + 1);

    return true;
}

static void append_text(char *out, size_t size, const char *text)
{
    size_t length = strlen(out);

    while (*text != '\0' && length + 1 < size) {
        out[length++] = *text++;
    }
    out[length] = '\0';
}

static void append_number(char *out, size_t size, uint32_t value)
{
    char digits[12];
    uint32_t count = 0;

    do {
        digits[count++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    while (count != 0 && strlen(out) + 1 < size) {
        char one[2] = {digits[--count], '\0'};

        append_text(out, size, one);
    }
}

typedef enum
{
    BoxFile,
    BoxFolder,
    BoxMany,
    BoxProgram,
    BoxReadOnly,
    BoxReplace
} op_box_t;

/*
 * The confirmation boxes as Windows 95 lays them out: centred on the screen,
 * Yes the default, the buttons shown taking the last places. The words are
 * mine in the committed build (PROVISIONAL: Windows 95's for the assets build,
 * as the about box's).
 */
static uint32_t confirm(const OpState *state, op_box_t kind, bool recycle, const char *name,
                        uint32_t count)
{
    char text[400] = "";
    const char *caption = "Confirm File Delete";
    int16_t cy = 85;
    uint32_t picture = GfxIconDocument;
    bool four = kind == BoxProgram || kind == BoxReadOnly;

    switch (kind) {
    case BoxFolder:
        caption = "Confirm Folder Delete";
        picture = GfxIconFolder;
        append_text(text, sizeof(text), recycle ? "Move the folder '" : "Delete the folder '");
        append_text(text, sizeof(text), name);
        append_text(text, sizeof(text),
                    recycle ? "' and everything in it to the Recycle Bin?"
                            : "' and everything in it?");
        break;
    case BoxMany:
        caption = "Confirm Multiple File Delete";
        cy = 65;
        append_text(text, sizeof(text), recycle ? "Move these " : "Delete these ");
        append_number(text, sizeof(text), count);
        append_text(text, sizeof(text), recycle ? " items to the Recycle Bin?" : " items?");
        break;
    case BoxProgram:
        append_text(text, sizeof(text), "'");
        append_text(text, sizeof(text), name);
        append_text(text, sizeof(text),
                    "' is a program. Without it, it cannot be run, and some documents may not "
                    "open. Move it to the Recycle Bin all the same?");
        break;
    case BoxReadOnly:
        append_text(text, sizeof(text), "'");
        append_text(text, sizeof(text), name);
        append_text(text, sizeof(text),
                    "' is a read-only file. Move it to the Recycle Bin all the same?");
        break;
    case BoxReplace:
        caption = "Confirm File Replace";
        cy = 141;
        append_text(text, sizeof(text), "This folder already holds a file called '");
        append_text(text, sizeof(text), name);
        append_text(text, sizeof(text), "'. Replace it with this one?");
        break;
    case BoxFile:
    default:
        append_text(text, sizeof(text), recycle ? "Move '" : "Delete '");
        append_text(text, sizeof(text), name);
        append_text(text, sizeof(text), recycle ? "' to the Recycle Bin?" : "'?");
        break;
    }

    int16_t buttons_y = kind == BoxMany ? 43 : (kind == BoxReplace ? 120 : 64);
    int16_t width = kind == BoxReplace ? 280 : 275;
    User32BoxItem items[6];
    uint32_t count_items = 0;

    items[count_items++] = (User32BoxItem) {"STATIC", 0xFFFFU, 10, 10, 18, 20, 0x0003U, ""};
    items[count_items++] = (User32BoxItem) {
        "STATIC", 12291U, 41, kind == BoxMany ? 14 : 10, 220, kind == BoxMany ? 24 : 40,
        0x0080U,  text};
    if (four) {
        items[count_items++] =
            (User32BoxItem) {"BUTTON", IDYES, 41, buttons_y, 53, 14, 0x00010001U, "&Yes"};
        items[count_items++] = (User32BoxItem) {"BUTTON",    ID_YES_TO_ALL, 99, buttons_y, 53, 14,
                                                0x00010000U, "Yes to &All"};
        items[count_items++] =
            (User32BoxItem) {"BUTTON", IDNO, 157, buttons_y, 53, 14, 0x00010000U, "&No"};
        items[count_items++] =
            (User32BoxItem) {"BUTTON", IDCANCEL, 215, buttons_y, 53, 14, 0x00010000U, "Cancel"};
    } else {
        int16_t yes_x = kind == BoxMany ? 147 : (kind == BoxReplace ? 161 : 157);
        int16_t no_x = kind == BoxMany ? 210 : (kind == BoxReplace ? 219 : 215);
        int16_t button = kind == BoxMany ? 58 : 53;

        items[count_items++] =
            (User32BoxItem) {"BUTTON", IDYES, yes_x, buttons_y, button, 14, 0x00010001U, "&Yes"};
        items[count_items++] =
            (User32BoxItem) {"BUTTON", IDNO, no_x, buttons_y, button, 14, 0x00010000U, "&No"};
    }

    GuiCall gateway;
    const GuiCall *call = &gateway;

    gui_gateway_enter(&gateway, GuiOpMessageBox);

    User32Box layout = {
        .caption = caption,
        .cx = width,
        .cy = cy,
        .centred = true,
        .style = 0x90C80AC4U,
        .items = items,
        .count = count_items,
        .icon_item = 0,
        .icon = user32_icon_from_system_picture(call, picture, 32),
        .default_id = IDYES,
        .focus_id = IDYES,
    };

    DWORD owner = user32_window(state->owner) != NULL ? state->owner : 0;
    uint32_t answer = user32_system_box(call, owner, &layout);

    gui_gateway_leave(&gateway);

    return answer;
}

/* The bin's icon, its DefaultIcon's (default) value set from its Full or Empty one (R11:2551-2568).
 */
static void bin_icon(bool full)
{
    Registry *registry = registry_machine();
    uint32_t key;
    RegistryValueView value;
    char text[FILE_PATH_MAX];

    if (registry_open(registry, REGISTRY_LOCAL_MACHINE, BIN_KEY, false, &key, NULL) != RegistryOk) {
        return;
    }
    if (registry_query(registry, key, full ? "Full" : "Empty", &value) == RegistryOk &&
        value.type == REGISTRY_TYPE_SZ && value.data_length <= sizeof(text)) {
        memcpy(text, value.data, value.data_length);
        (void) registry_set(registry, key, NULL, REGISTRY_TYPE_SZ, (const uint8_t *) text,
                            value.data_length);
    }
    registry_close(registry, key);
}

/* X:\RECYCLED with its desktop.ini, made as Windows 95 makes them (R11:2612-2619). */
static void bin_folder(const char *bin)
{
    char ini[FILE_PATH_MAX];
    uint32_t attributes = 0;
    bool existed = false;
    KernelFile file;

    if (kernel32_served_attributes(bin, &attributes) != ERROR_SUCCESS) {
        (void) kernel32_named(FS_OP_MAKE_DIRECTORY, bin, NULL, 0);
        (void) kernel32_named(FS_OP_SET_ATTRIBUTES, bin, NULL, RECYCLE_FOLDER_ATTRIBUTES);
    }
    if (join(ini, bin, "desktop.ini") &&
        kernel32_served_attributes(ini, &attributes) != ERROR_SUCCESS) {
        if (kernel32_file_store(ini, (const uint8_t *) recycle_desktop_ini,
                                RECYCLE_DESKTOP_INI_SIZE, &existed, &file) == ERROR_SUCCESS) {
            kernel32_file_forget(&file);
        }
        (void) kernel32_named(FS_OP_SET_ATTRIBUTES, ini, NULL, RECYCLE_FILE_ATTRIBUTES);
    }
}

/*
 * The INFO a call adds to, one drive's at a time: read at its first file,
 * written once when the call is done with that drive, after the files, as
 * Windows 95's lands after them in RECYCLED (85:152-157), and before the
 * call returns (R11:2602-2611).
 */
static char info_letter;
static uint32_t info_size;
static bool info_was_empty;
/* The bin turned full during the call: the shell is told once the call is done with it. */
static bool bin_turned_full;

static bool info_path_of(char letter, char *out)
{
    char bin[16] = "X:\\RECYCLED";

    bin[0] = letter;

    return join(out, bin, "INFO");
}

static DWORD info_flush(void)
{
    char path[FILE_PATH_MAX];
    bool existed = false;
    KernelFile file;
    DWORD error = ERROR_SUCCESS;

    if (info_letter == '\0' || !info_path_of(info_letter, path)) {
        info_letter = '\0';
        return ERROR_SUCCESS;
    }
    error = kernel32_file_store(path, work.info, info_size, &existed, &file);
    if (error == ERROR_SUCCESS) {
        kernel32_file_forget(&file);
        (void) kernel32_named(FS_OP_SET_ATTRIBUTES, path, NULL, RECYCLE_FILE_ATTRIBUTES);
    }
    if (info_was_empty) {
        bin_icon(true);
        bin_turned_full = true;
    }
    info_letter = '\0';

    return error;
}

static void info_take(char letter)
{
    char path[FILE_PATH_MAX];
    uint32_t length = 0;
    KernelFile file;
    RecycleHeader header;

    if (info_letter == letter) {
        return;
    }
    (void) info_flush();
    info_size = 0;
    if (info_path_of(letter, path)) {
        (void) kernel32_file_load(path, work.info, sizeof(work.info), &info_size, &length, &file);
    }
    if (!recycle_header_read(work.info, info_size, &header)) {
        recycle_header_init(work.info);
        info_size = RECYCLE_HEADER_SIZE;
        header.count = 0;
    }
    info_was_empty = header.count == 0;
    info_letter = letter;
}

/*
 * One file into its drive's bin: renamed into RECYCLED as D<drive><n>,
 * recorded at INFO's end, its read-only bit lost (SHOTSB5). The bin's icon
 * turns full when the first file comes into an empty bin.
 */
static DWORD recycle_one(const char *full)
{
    char bin[16] = "X:\\RECYCLED";
    char target[FILE_PATH_MAX];
    char name[16];
    uint32_t length = 0;
    uint32_t file_size = 0;
    KernelFile file;
    RecycleRecord record;

    bin[0] = full[0];
    bin_folder(bin);
    info_take(full[0]);
    (void) kernel32_file_load(full, NULL, 0, &length, &file_size, &file);

    FILETIME now = kernel32_now_filetime();

    memset(&record, 0, sizeof(record));
    memcpy(record.path, full, strlen(full) + 1);
    record.drive = (uint32_t) ((full[0] | 0x20) - 'a');
    record.time_low = now.dwLowDateTime;
    record.time_high = now.dwHighDateTime;
    record.size = recycle_rounded_size(file_size, kernel32_cluster_bytes((uint8_t) full[0]));

    uint32_t grown = recycle_add(work.info, info_size, sizeof(work.info), &record);

    if (grown == 0) {
        return ERROR_DISK_FULL;
    }
    recycle_file_name(full[0], record.index, last_name(full), name);
    if (!join(target, bin, name)) {
        return ERROR_FILENAME_EXCED_RANGE;
    }
    (void) kernel32_named(FS_OP_SET_ATTRIBUTES, full, NULL, FILE_ATTRIBUTE_ARCHIVE);

    DWORD error = kernel32_named(FS_OP_MOVE, full, target, 0);

    if (error == ERROR_SUCCESS) {
        info_size = grown;
    }

    return error;
}

static bool is_program(const char *full)
{
    const char *name = last_name(full);
    size_t length = strlen(name);

    return length > 4 && name[length - 4] == '.' && (name[length - 3] | 0x20) == 'e' &&
           (name[length - 2] | 0x20) == 'x' && (name[length - 1] | 0x20) == 'e';
}

/*
 * A program or a read-only file asks once more, Yes to All answering for
 * its own kind alone (SB5:13-127); Cancel stops the whole call.
 */
static bool special_allowed(OpState *state, const char *full, uint32_t attributes)
{
    bool program = is_program(full);
    bool read_only = (attributes & FILE_ATTRIBUTE_READONLY) != 0;
    char name[FILE_PATH_MAX];

    if ((!program || state->all_programs) && (!read_only || state->all_read_only)) {
        return true;
    }
    shown_name(full, name, sizeof(name));

    uint32_t answer = confirm(state, program ? BoxProgram : BoxReadOnly, true, name, 1);

    if (answer == ID_YES_TO_ALL) {
        if (program) {
            state->all_programs = true;
        } else {
            state->all_read_only = true;
        }
    }
    if (answer == IDCANCEL) {
        state->cancelled = true;
    }
    if (answer != IDYES && answer != ID_YES_TO_ALL) {
        state->aborted = true;
        return false;
    }

    return true;
}

/*
 * A folder goes file by file, into the bin or for good, then its folders,
 * then itself; an empty folder is simply removed (R9:1215-1217).
 */
static DWORD delete_tree(OpState *state, const char *full, bool recycle, bool confirm_special,
                         uint32_t depth)
{
    uint32_t attributes = 0;
    DWORD error = kernel32_served_attributes(full, &attributes);

    if (error != ERROR_SUCCESS) {
        return error;
    }
    if ((attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        if (recycle && confirm_special && !special_allowed(state, full, attributes)) {
            return ERROR_SUCCESS;
        }
        if (recycle) {
            return recycle_one(full);
        }
        if ((attributes & FILE_ATTRIBUTE_READONLY) != 0) {
            (void) kernel32_named(FS_OP_SET_ATTRIBUTES, full, NULL, FILE_ATTRIBUTE_ARCHIVE);
        }
        return kernel32_named(FS_OP_DELETE, full, NULL, 0);
    }
    if (depth >= OP_DEPTH_MAX) {
        return ERROR_FILENAME_EXCED_RANGE;
    }

    char pattern[FILE_PATH_MAX];
    char child[FILE_PATH_MAX];
    uint32_t count = 0;

    if (!join(pattern, full, "*.*")) {
        return ERROR_FILENAME_EXCED_RANGE;
    }
    error = kernel32_list_entries(pattern, work.entries[depth], OP_FOLDER_ENTRIES, &count);
    for (uint32_t i = 0; i < count && error == ERROR_SUCCESS && !state->cancelled; i++) {
        const char *name = work.entries[depth][i].name;

        if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0 || !join(child, full, name)) {
            continue;
        }
        error = delete_tree(state, child, recycle, confirm_special, depth + 1);
    }
    if (error == ERROR_SUCCESS && !state->cancelled && !state->aborted) {
        error = kernel32_named(FS_OP_REMOVE_DIRECTORY, full, NULL, 0);
    }

    return error;
}

static DWORD op_delete(OpState *state, const OpNames *from, uint32_t flags)
{
    bool recycle = (flags & FOF_ALLOWUNDO) != 0;
    bool confirming = (flags & FOF_NOCONFIRMATION) == 0;
    uint32_t attributes = 0;

    if (from->count == 0) {
        return ERROR_SUCCESS;
    }
    if (confirming) {
        char name[FILE_PATH_MAX];
        op_box_t kind = BoxMany;

        if (from->count == 1) {
            bool folder = kernel32_served_attributes(from->full[0], &attributes) == ERROR_SUCCESS &&
                          (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;

            kind = folder ? BoxFolder : BoxFile;
        }
        shown_name(from->full[0], name, sizeof(name));
        if (confirm(state, kind, recycle, name, from->count) != IDYES) {
            state->aborted = true;
            return ERROR_SUCCESS;
        }
    }

    DWORD error = ERROR_SUCCESS;

    for (uint32_t i = 0; i < from->count && !state->cancelled; i++) {
        DWORD one = delete_tree(state, from->full[i], recycle, confirming, 0);

        if (one != ERROR_SUCCESS && error == ERROR_SUCCESS) {
            error = one;
        }
    }

    return error;
}

/*
 * A move, a copy or a rename: each name to the one given in its place, or
 * into the folder named first; one on another drive is copied, then deleted
 * for a move. A file there already asks 1014 (SB4:111) unless told not to.
 */
static DWORD op_transfer(OpState *state, const OpNames *from, const OpNames *to, uint32_t function,
                         uint32_t flags)
{
    DWORD error = ERROR_SUCCESS;

    if (to->count == 0) {
        return ERROR_INVALID_PARAMETER;
    }
    for (uint32_t i = 0; i < from->count && !state->cancelled; i++) {
        char target[FILE_PATH_MAX];
        uint32_t attributes = 0;
        bool into = false;

        if ((flags & FOF_MULTIDESTFILES) != 0 && i < to->count) {
            memcpy(target, to->full[i], strlen(to->full[i]) + 1);
        } else {
            into = function != FO_RENAME &&
                   kernel32_served_attributes(to->full[0], &attributes) == ERROR_SUCCESS &&
                   (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (into) {
                if (!join(target, to->full[0], last_name(from->full[i]))) {
                    return ERROR_FILENAME_EXCED_RANGE;
                }
            } else {
                memcpy(target, to->full[0], strlen(to->full[0]) + 1);
            }
        }
        if (kernel32_served_attributes(target, &attributes) == ERROR_SUCCESS &&
            (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0 && function != FO_RENAME) {
            char name[FILE_PATH_MAX];

            shown_name(target, name, sizeof(name));
            if ((flags & FOF_NOCONFIRMATION) == 0 &&
                confirm(state, BoxReplace, false, last_name(target), 1) != IDYES) {
                state->aborted = true;
                continue;
            }
            (void) kernel32_named(FS_OP_SET_ATTRIBUTES, target, NULL, FILE_ATTRIBUTE_ARCHIVE);
            (void) kernel32_named(FS_OP_DELETE, target, NULL, 0);
        }

        bool across = (from->full[i][0] | 0x20) != (target[0] | 0x20);
        DWORD one;

        if (function == FO_COPY) {
            one = across ? kernel32_file_copy_across(from->full[i], target, false)
                         : kernel32_named(FS_OP_COPY, from->full[i], target, 0);
        } else if (across) {
            one = kernel32_file_copy_across(from->full[i], target, false);
            if (one == ERROR_SUCCESS) {
                one = kernel32_named(FS_OP_DELETE, from->full[i], NULL, 0);
            }
        } else {
            one = kernel32_named(FS_OP_MOVE, from->full[i], target, 0);
        }
        if (one != ERROR_SUCCESS && error == ERROR_SUCCESS) {
            error = one;
        }
    }

    return error;
}

/*
 * Windows 95 answers 0 with the last error 0 whatever the boxes said, and
 * writes fAnyOperationsAborted (R9:1206-1208; R11 section 4). There is no
 * progress window: none showed for 1, 2 or 12 files (98S3:297-328). Not
 * built (PROVISIONAL): FOF_RENAMEONCOLLISION and the name mappings; copying
 * a folder; an error's box (FOF_NOERRORUI's opposite); undo.
 */
DWORD WINAPI sh32_SHFileOperationA(void *lpFileOp)
{
    SHFILEOPSTRUCTA op;
    OpState state = {0, false, false, false, false};
    DWORD error;

    if (lpFileOp == NULL || !process_copy_in(&op, lpFileOp, sizeof(op))) {
        return ERROR_INVALID_PARAMETER;
    }
    if (op.wFunc < FO_MOVE || op.wFunc > FO_RENAME || work_busy) {
        return ERROR_INVALID_PARAMETER;
    }
    work_busy = true;
    if (!read_names(op.pFrom, &work.from) ||
        (op.wFunc != FO_DELETE && !read_names(op.pTo, &work.to))) {
        work_busy = false;
        return ERROR_INVALID_PARAMETER;
    }
    state.owner = op.hwnd;
    error = op.wFunc == FO_DELETE ? op_delete(&state, &work.from, op.fFlags)
                                  : op_transfer(&state, &work.from, &work.to, op.wFunc, op.fFlags);

    DWORD flushed = info_flush();

    if (error == ERROR_SUCCESS) {
        error = flushed;
    }
    work_busy = false;
    if (bin_turned_full) {
        bin_turned_full = false;
        shell32_tell_bin_icon(BIN_FULL_INDEX);
    }

    op.fAnyOperationsAborted = state.aborted ? TRUE : FALSE;
    op.hNameMappings = 0;
    (void) process_copy_out(lpFileOp, &op, sizeof(op));
    if (error == ERROR_SUCCESS) {
        thread_set_last_error(ERROR_SUCCESS);
    }

    return error;
}
