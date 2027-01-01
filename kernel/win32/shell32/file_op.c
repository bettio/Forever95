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
#include "file_named.h"
#include "fs_protocol.h"
#include "global_memory.h"
#include "gui_gateway.h"
#include "icon.h"
#include "kernel32.h"
#include "libk.h"
#include "locale.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "recycle.h"
#include "registry.h"
#include "user32_internal.h"
#include "user_access.h"
#include "volume.h"

#define FO_MOVE 1U
#define FO_COPY 2U
#define FO_DELETE 3U
#define FO_RENAME 4U

#define FOF_MULTIDESTFILES 0x0001U
#define FOF_SILENT 0x0004U
#define FOF_RENAMEONCOLLISION 0x0008U
#define FOF_NOCONFIRMATION 0x0010U
#define FOF_WANTMAPPINGHANDLE 0x0020U
#define FOF_ALLOWUNDO 0x0040U
#define FOF_FILESONLY 0x0080U
#define FOF_NOCONFIRMMKDIR 0x0200U

#define FILE_ATTRIBUTE_READONLY 0x01U
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define FILE_ATTRIBUTE_SYSTEM 0x04U
#define STM_SETICON 0x0170U
#define FILE_ATTRIBUTE_ARCHIVE 0x20U

#define ERROR_DISK_FULL 112U

/*
 * SHFileOperationA's own answers (Q138OVER): a file copied or moved onto
 * itself; a rename of several; a copy that could not be made, or a No to the
 * folder it needs; a rename to a name that is there, for which Win32's headers
 * have no name. The bit is set in an error that is the target's.
 */
#define DE_SAMEFILE 113U
#define DE_MANYSRC1DEST 114U
#define DE_OPCANCELLED 117U
#define RENAMED_ONTO_ANOTHER 123U
#define ERRORONDEST 0x10000U

#define MB_ICONHAND 0x0010U
#define MB_YESNO 0x0004U
#define MB_ICONQUESTION 0x0020U

#define IDYES 6U
#define IDNO 7U
/* Yes to All's number in these boxes. */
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
    /* The program named more than these. */
    bool more;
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
    uint32_t renamed;
    /* FO_*, and whether FOF_SILENT leaves out the box that could own an error's. */
    uint32_t function;
    bool silent;
    /* The list ends here, and what the call answers: 0 too, where Windows 95 only tells. */
    bool ended;
    DWORD answer;
} OpState;

/* A name a collision changed: the path the file would have had, and the one it got. */
typedef struct
{
    char was[FILE_PATH_MAX];
    char now[FILE_PATH_MAX];
} OpRename;

/* The operation's working memory, too large for a kernel stack, in frames taken at boot. */
typedef struct
{
    OpNames from;
    OpNames to;
    OpRename renames[OP_NAMES_MAX];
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

/*
 * The names of a double-NUL list of the program's, @p most of them, each made
 * full, as far as there is room for whole ones. What lies behind them is not read:
 * a program may have left out the list's end. The name that the room cuts is left
 * out: what there is of it may be the name of the folder that it lies in.
 *
 * @return ERROR_INVALID_PARAMETER for a list that cannot be read; 5 for one with
 *         a name longer than a path, of which nothing is done (Q138BEHIND)
 */
static DWORD read_names(DWORD pointer, uint32_t most, OpNames *names)
{
    const char *name = names->list;
    uint32_t length = 0;
    uint32_t begun = 0;
    uint32_t whole = 0;
    bool ended = false;
    int32_t part;

    names->count = 0;
    names->more = false;
    if (pointer == 0) {
        return ERROR_SUCCESS;
    }
    memset(names->list, 0, sizeof(names->list));
    while (!ended && length + 1 < sizeof(names->list)) {
        if (!process_copy_in(names->list + length, (const void *) (uintptr_t) (pointer + length),
                             1)) {
            return ERROR_INVALID_PARAMETER;
        }
        if (names->list[length] == '\0') {
            ended = length == begun || ++whole == most;
            begun = length + 1;
        } else if (length - begun + 1 >= FILE_PATH_MAX) {
            return ERROR_ACCESS_DENIED;
        }
        length++;
    }
    while (!ended && length != begun) {
        length--;
        names->list[length] = '\0';
    }
    for (; *name != '\0' && names->count < OP_NAMES_MAX; name += strlen(name) + 1) {
        file_path_error_t made = process_path_full(name, names->full[names->count], &part);

        /* What is no path, or another computer's, is not found when its turn comes. */
        if (made == FilePathBad || made == FilePathRemote) {
            names->full[names->count][0] = '\0';
        } else if (made != FilePathOk) {
            return made == FilePathTooLong ? ERROR_ACCESS_DENIED : ERROR_INVALID_PARAMETER;
        }
        names->names[names->count] = name;
        names->count++;
    }
    names->more = !ended || *name != '\0';

    return ERROR_SUCCESS;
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

/* A size as the replace box shows it: its bytes, grouped by thousands (PROVISIONAL past 999). */
static void append_grouped(char *out, size_t size, uint32_t value)
{
    char digits[16];
    uint32_t count = 0;

    do {
        if (count % 4 == 3) {
            digits[count++] = ',';
        }
        digits[count++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    while (count != 0 && strlen(out) + 1 < size) {
        char one[2] = {digits[--count], '\0'};

        append_text(out, size, one);
    }
}

/*
 * The confirmation boxes' words: %1 a name or a count, %2 the name in the
 * replace box, %3 the question a special file's or a folder's headline ends
 * with, each %s the next value. Mine in the committed build; a build made with
 * Windows 95's assets says what Windows 95's boxes say (FOREVER95_WIN95_ABOUT,
 * tools/shell32_about.py).
 */
#ifdef FOREVER95_WIN95_ABOUT
#include "shell32_about.inc"
#else
#define CONFIRM_RECYCLE_ONE "Move '%1' to the Recycle Bin?"
#define CONFIRM_DELETE_ONE "Delete '%1'?"
#define CONFIRM_READ_ONLY "'%1' is a read-only file. %3"
#define CONFIRM_SYSTEM "'%1' is a system file. Without it, Windows or a program may not work. %3"
#define CONFIRM_PROGRAM                                                                            \
    "'%1' is a program. Without it, it cannot be run, and some documents may not open. %3"
#define CONFIRM_DELETE_IT "Delete it all the same?"
#define CONFIRM_RECYCLE_IT "Move it to the Recycle Bin all the same?"
#define CONFIRM_FOLDER "Remove the folder '%1' and %3"
#define CONFIRM_FOLDER_DELETE "everything in it?"
#define CONFIRM_FOLDER_RECYCLE "move everything in it to the Recycle Bin?"
#define CONFIRM_RECYCLE_MANY "Move these %1 items to the Recycle Bin?"
#define CONFIRM_DELETE_MANY "Delete these %1 items?"
#define REPLACE_FILE "This folder already holds a file called '%2'."
#define REPLACE_READ_ONLY "This folder already holds a read-only file called '%2'."
#define REPLACE_SYSTEM "This folder already holds a system file called '%2'."
#define REPLACE_THERE "Replace the file that is there now"
#define REPLACE_WITH "with this one?"
#define REPLACE_BYTES "%s bytes"
#define REPLACE_DESCRIBED "%s\nlast changed %s, %s"
#define CANNOT_COPY "'%2' was not copied: %1"
#define CANNOT_MOVE "'%2' was not moved: %1"
#define CANNOT_RENAME "'%2' was not renamed: %1"
#define CANNOT_DELETE "'%2' was not deleted: %1"
#define CANNOT_REPLACE "'%2' was not made: %1"
#define SAME_FILE "its source and its target are one file."
#define SAME_FOLDER "it is in that folder already."
#define IN_ITSELF "a folder does not go into itself."
#define RENAME_ONE "one at a time can be."
#define NAME_TAKEN "that name is taken."
#define FILE_IN_WAY "a file has that name."
#define BAD_NAME "nothing can have that name."
#define REASON_MISSING "it is not there."
#define REASON_DENIED "it may be in use, or the disk may be full or protected."
#define REASON_IN_USE "a program is using it."
#define REASON_DISK_FULL "there is no room left on the disk."
#define REASON_FAILED "the disk could not do it."
#define MAKE_FOLDER "There is no folder %1.\n\nMake it?"
#endif

/*
 * The name a copy takes when its own is in use, as Windows 95 names one: in
 * every build, since a program reads the names it is given.
 */
#define COPY_OF "Copy of "
#define COPY_NUMBERED_BEFORE "Copy ("
#define COPY_NUMBERED_AFTER ") of "

/* @p form with its places filled from @p values: %1 to %3 by number, each %s the next in turn. */
static void fill(char *out, size_t size, const char *form, const char *const values[3])
{
    uint32_t next = 0;

    out[0] = '\0';
    for (const char *at = form; *at != '\0'; at++) {
        char one[2] = {*at, '\0'};
        const char *value = one;

        if (at[0] == '%' && at[1] >= '1' && at[1] <= '3') {
            value = values[at[1] - '1'];
            at++;
        } else if (at[0] == '%' && at[1] == 's') {
            value = next < 3 ? values[next++] : NULL;
            at++;
        }
        append_text(out, size, value != NULL ? value : "");
    }
}

/* A file's size, then its write time's long date and time, on a line below (SB4 B15). */
static void describe_file(const FsFindEntry *entry, char *out, size_t size)
{
    LocaleTime when = {
        .year = (uint16_t) (1980U + (entry->written_date >> 9)),
        .month = (uint16_t) ((entry->written_date >> 5) & 0x0FU),
        .day = (uint16_t) (entry->written_date & 0x1FU),
        .hour = (uint16_t) (entry->written_time >> 11),
        .minute = (uint16_t) ((entry->written_time >> 5) & 0x3FU),
        .second = (uint16_t) ((entry->written_time & 0x1FU) * 2U),
    };
    char date[64] = "";
    char time[32] = "";
    char grouped[16] = "";
    char bytes[32];
    uint32_t length = 0;

    (void) locale_format_date(&when, DATE_LONGDATE, NULL, date, sizeof(date), &length);
    (void) locale_format_time(&when, 0, NULL, time, sizeof(time), &length);
    append_grouped(grouped, sizeof(grouped), entry->size);
    fill(bytes, sizeof(bytes), REPLACE_BYTES, (const char *const[3]) {grouped, NULL, NULL});
    fill(out, size, REPLACE_DESCRIBED, (const char *const[3]) {bytes, date, time});
}

/* The two files' icons, which a box's own icon cannot carry. */
static void replace_made(const GuiCall *call, uint32_t box, void *context)
{
    uint32_t icon = *(const uint32_t *) context;

    (void) user32_send(call, user32_dialog_item(box, 12300U), STM_SETICON, icon, 0, NULL);
    (void) user32_send(call, user32_dialog_item(box, 12301U), STM_SETICON, icon, 0, NULL);
}

static const User32BoxHandler replace_handler = {replace_made, NULL, NULL, NULL};

/*
 * The replace box as Windows 95 shows it for one file (SB4:111-154; run 11's
 * SHOTSB4 B15): the headline for what the file @p there is, a system or a
 * read-only file's own; that file's icon, size and time, then those of the one
 * @p coming; Yes in No's place and No in Cancel's, Yes to All and Cancel
 * hidden; centred on the work area. Both files show a document's icon
 * (PROVISIONAL: Windows 95 shows each its type's).
 */
static uint32_t confirm_replace(const OpState *state, const char *there, const char *coming)
{
    FsFindEntry old_entry;
    FsFindEntry new_entry;
    char name[FILE_PATH_MAX];
    char headlines[3][FILE_PATH_MAX + 64];
    char old_text[128];
    char new_text[128];
    static const char *const starts[3] = {REPLACE_FILE, REPLACE_READ_ONLY, REPLACE_SYSTEM};

    memset(&old_entry, 0, sizeof(old_entry));
    memset(&new_entry, 0, sizeof(new_entry));
    (void) kernel32_entry_of(there, &old_entry);
    (void) kernel32_entry_of(coming, &new_entry);
    shown_name(there, name, sizeof(name));
    for (uint32_t kind = 0; kind < 3; kind++) {
        fill(headlines[kind], sizeof(headlines[kind]), starts[kind],
             (const char *const[3]) {NULL, name, NULL});
    }

    uint32_t shown = (old_entry.attributes & FILE_ATTRIBUTE_SYSTEM) != 0     ? 2U
                     : (old_entry.attributes & FILE_ATTRIBUTE_READONLY) != 0 ? 1U
                                                                             : 0U;

    describe_file(&old_entry, old_text, sizeof(old_text));
    describe_file(&new_entry, new_text, sizeof(new_text));

    /* clang-format off: one control a line, in the box's order. */
    const User32BoxItem items[] = {
        {"BUTTON", IDYES, 161, 120, 53, 14, 0x00010001U, "&Yes", 0},
        {"BUTTON", ID_YES_TO_ALL, 104, 120, 53, 14, 0x00010000U, "Yes to &All", 0},
        {"BUTTON", IDNO, 219, 120, 53, 14, 0x00010000U, "&No", 0},
        {"BUTTON", IDCANCEL, 219, 120, 53, 14, 0x00010000U, "Cancel", 0},
        {"STATIC", 0xFFFFU, 10, 10, 18, 20, 0x0003U, "", 0},
        {"STATIC", 12291U, 41, 10, 222, 22, 0x00020080U, headlines[0], 0},
        {"STATIC", 12292U, 41, 10, 222, 22, 0x00020080U, headlines[1], 0},
        {"STATIC", 12293U, 41, 10, 222, 22, 0x00020080U, headlines[2], 0},
        {"STATIC", 0xFFFFU, 41, 35, 180, 10, 0x00020080U, REPLACE_THERE, 0},
        {"STATIC", 12302U, 79, 51, 194, 18, 0x00020080U, old_text, 0},
        {"STATIC", 12300U, 51, 49, 18, 20, 0x0003U, "", 0},
        {"STATIC", 0xFFFFU, 41, 75, 180, 10, 0x00020080U, REPLACE_WITH, 0},
        {"STATIC", 12303U, 79, 91, 194, 18, 0x00020080U, new_text, 0},
        {"STATIC", 12301U, 51, 89, 18, 20, 0x0003U, "", 0},
    };
    /* clang-format on */

    GuiCall gateway;
    const GuiCall *call = &gateway;

    gui_gateway_enter(&gateway, GuiOpMessageBox);

    uint32_t document = user32_icon_from_system_picture(call, GfxIconDocument, 32);
    /* Yes to All and Cancel stay hidden, and the headlines but the one that applies. */
    uint32_t hidden = 1U << 1 | 1U << 3;

    for (uint32_t line = 0; line < 3; line++) {
        hidden |= line != shown ? 1U << (5 + line) : 0U;
    }

    User32Box layout = {
        .caption = "Confirm File Replace",
        .cx = 280,
        .cy = 141,
        .centred = true,
        .style = 0x90C80AC4U,
        .items = items,
        .count = (uint32_t) (sizeof(items) / sizeof(items[0])),
        .hidden = hidden,
        .icon_item = 4,
        .icon = document,
        .default_id = IDYES,
        .focus_id = IDYES,
        .handler = &replace_handler,
        .context = &document,
    };
    DWORD owner = user32_window(state->owner) != NULL ? state->owner : 0;
    uint32_t answer = user32_system_box(call, owner, &layout);

    gui_gateway_leave(&gateway);

    return answer;
}

typedef enum
{
    BoxFile,
    BoxFolder,
    BoxMany,
    BoxProgram,
    BoxReadOnly
} op_box_t;

/*
 * The headlines a file's box has, one shown: a file sent to the Recycle Bin, a
 * read-only file, a system file, a program, a file deleted (SHOTSB5 B16, B17;
 * 99K:198-219, the Open box's Delete: 12291 is the Recycle Bin's).
 */
#define SPECIAL_RECYCLE 12291U
#define SPECIAL_READ_ONLY 12292U
#define SPECIAL_SYSTEM 12293U
#define SPECIAL_PROGRAM 12294U
#define SPECIAL_DELETE 12295U
#define SPECIAL_ICON 12304U
/* Its buttons go this far below the headline shown, and the box ends this far below them. */
#define SPECIAL_BUTTONS_BELOW 12
#define SPECIAL_BOTTOM_BELOW 11

/*
 * Once made: its buttons under the headline shown and the box ended under
 * them, in pixels, its top where DS_CENTER put it for the height it was made
 * with (SHOTSB5: B16's program headline 85 high, buttons at 113, the box 172;
 * B17's read-only one 65, 93, 152).
 */
static void special_made(const GuiCall *call, uint32_t box, void *context)
{
    static const uint32_t buttons[4] = {IDYES, ID_YES_TO_ALL, IDNO, IDCANCEL};
    const GuiWindow *frame = user32_window(box);
    const GuiWindow *line = user32_window(user32_dialog_item(box, *(const uint32_t *) context));
    int32_t height = 0;

    if (frame == NULL || line == NULL) {
        return;
    }

    int32_t top = line->window.bottom - frame->client.top + SPECIAL_BUTTONS_BELOW;

    for (uint32_t index = 0; index < 4; index++) {
        uint32_t button = user32_dialog_item(box, buttons[index]);
        const GuiWindow *window = user32_window(button);

        if (window == NULL) {
            continue;
        }
        height = window->window.bottom - window->window.top;
        (void) user32_set_window_pos(call, button, 0, window->window.left - frame->client.left, top,
                                     0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    frame = user32_window(box);
    if (frame != NULL) {
        int32_t outer = (frame->client.top - frame->window.top) + top + height +
                        SPECIAL_BOTTOM_BELOW + (frame->window.bottom - frame->client.bottom);

        (void) user32_set_window_pos(call, box, 0, 0, 0, frame->window.right - frame->window.left,
                                     outer, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

static const User32BoxHandler special_handler = {special_made, NULL, NULL, NULL};

/*
 * The delete boxes as Windows 95 lays them out: centred on the screen, Yes the
 * default, the buttons shown taking the last places, in the words above.
 */
static uint32_t confirm(const OpState *state, op_box_t kind, bool recycle, const char *name,
                        uint32_t count)
{
    char text[400] = "";
    const char *caption = "Confirm File Delete";
    int16_t cy = 85;
    uint32_t picture = GfxIconDocument;
    bool four = kind == BoxProgram || kind == BoxReadOnly;
    bool one_file = four || kind == BoxFile;

    char number[12] = "";
    const char *const question = recycle ? CONFIRM_RECYCLE_IT : CONFIRM_DELETE_IT;

    append_number(number, sizeof(number), count);
    switch (kind) {
    case BoxFolder:
        caption = "Confirm Folder Delete";
        picture = GfxIconFolder;
        fill(text, sizeof(text), CONFIRM_FOLDER,
             (const char *const[3]) {name, NULL,
                                     recycle ? CONFIRM_FOLDER_RECYCLE : CONFIRM_FOLDER_DELETE});
        break;
    case BoxMany:
        caption = "Confirm Multiple File Delete";
        cy = 65;
        fill(text, sizeof(text), recycle ? CONFIRM_RECYCLE_MANY : CONFIRM_DELETE_MANY,
             (const char *const[3]) {number, NULL, NULL});
        break;
    case BoxProgram:
        fill(text, sizeof(text), CONFIRM_PROGRAM, (const char *const[3]) {name, NULL, question});
        break;
    case BoxReadOnly:
        fill(text, sizeof(text), CONFIRM_READ_ONLY, (const char *const[3]) {name, NULL, question});
        break;
    case BoxFile:
    default:
        fill(text, sizeof(text), recycle ? CONFIRM_RECYCLE_ONE : CONFIRM_DELETE_ONE,
             (const char *const[3]) {name, NULL, NULL});
        break;
    }

    int16_t buttons_y = kind == BoxMany ? 43 : 64;
    int16_t width = 275;
    User32BoxItem items[10];
    uint32_t count_items = 0;
    uint32_t hidden = 0;
    uint32_t icon_item = 0;
    uint32_t headline = kind == BoxProgram    ? SPECIAL_PROGRAM
                        : kind == BoxReadOnly ? SPECIAL_READ_ONLY
                        : recycle             ? SPECIAL_RECYCLE
                                              : SPECIAL_DELETE;

    if (one_file) {
        /*
         * A file's box: the buttons first, the icon, then five headlines of
         * which only the file's own shows, filled (SHOTSB5 B16, B17); the
         * others keep their words, their places unfilled. A plain file's box
         * shows Yes and No only, in the last two places, Yes to All and Cancel
         * hidden where they stand (99K:198-219).
         */
        items[count_items++] = (User32BoxItem) {
            "BUTTON", IDYES, four ? 41 : 157, buttons_y, 53, 14, 0x00010001U, "&Yes", 0};
        items[count_items++] = (User32BoxItem) {"BUTTON",    ID_YES_TO_ALL, 99, buttons_y, 53, 14,
                                                0x00010000U, "Yes to &All", 0};
        items[count_items++] = (User32BoxItem) {
            "BUTTON", IDNO, four ? 157 : 215, buttons_y, 53, 14, 0x00010000U, "&No", 0};
        items[count_items++] =
            (User32BoxItem) {"BUTTON", IDCANCEL, 215, buttons_y, 53, 14, 0x00010000U, "Cancel", 0};
        if (!four) {
            hidden |= (1U << 1) | (1U << 3);
        }
        icon_item = count_items;
        items[count_items++] =
            (User32BoxItem) {"STATIC", SPECIAL_ICON, 10, 10, 18, 20, 0x0003U, "", 0};
        /* One control a statement, in the box's order. */
        /* clang-format off */
        items[count_items++] = (User32BoxItem) {"STATIC", SPECIAL_RECYCLE, 41, 10, 220, 28,
                                                0x00020080U,
                                                headline == SPECIAL_RECYCLE ? text
                                                                            : CONFIRM_RECYCLE_ONE, 0};
        items[count_items++] = (User32BoxItem) {"STATIC", SPECIAL_READ_ONLY, 41, 10, 220, 40,
                                                0x00020080U,
                                                headline == SPECIAL_READ_ONLY ? text
                                                                              : CONFIRM_READ_ONLY, 0};
        items[count_items++] = (User32BoxItem) {"STATIC", SPECIAL_SYSTEM, 41, 10, 220, 52,
                                                0x00020080U, CONFIRM_SYSTEM, 0};
        items[count_items++] = (User32BoxItem) {"STATIC", SPECIAL_PROGRAM, 41, 10, 220, 52,
                                                0x00020080U,
                                                headline == SPECIAL_PROGRAM ? text
                                                                            : CONFIRM_PROGRAM, 0};
        items[count_items++] = (User32BoxItem) {"STATIC", SPECIAL_DELETE, 41, 10, 220, 28,
                                                0x00020080U,
                                                headline == SPECIAL_DELETE ? text
                                                                           : CONFIRM_DELETE_ONE, 0};
        /* clang-format on */
        for (uint32_t index = icon_item + 1; index < count_items; index++) {
            hidden |= items[index].id != headline ? 1U << index : 0U;
        }
    } else {
        items[count_items++] = (User32BoxItem) {"STATIC", 0xFFFFU, 10, 10, 18, 20, 0x0003U, "", 0};
        items[count_items++] = (User32BoxItem) {
            "STATIC", 12291U, 41, kind == BoxMany ? 14 : 10, 220, kind == BoxMany ? 24 : 40,
            0x0080U,  text,   0};
        int16_t yes_x = kind == BoxMany ? 147 : 157;
        int16_t no_x = kind == BoxMany ? 210 : 215;
        int16_t button = kind == BoxMany ? 58 : 53;

        items[count_items++] =
            (User32BoxItem) {"BUTTON", IDYES, yes_x, buttons_y, button, 14, 0x00010001U, "&Yes", 0};
        items[count_items++] =
            (User32BoxItem) {"BUTTON", IDNO, no_x, buttons_y, button, 14, 0x00010000U, "&No", 0};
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
        .hidden = hidden,
        .icon_item = icon_item,
        .icon = user32_icon_from_system_picture(call, picture, 32),
        .default_id = IDYES,
        .focus_id = IDYES,
        .handler = one_file ? &special_handler : NULL,
        .context = &headline,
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
/* How much of it is on the disk, whose clusters it has. */
static uint32_t info_stored;
static bool info_was_empty;
/* The bin turned full during the call: the shell is told once the call is done with it. */
static bool bin_turned_full;

static bool info_path_of(char letter, char *out)
{
    char bin[16] = "X:\\RECYCLED";

    bin[0] = letter;

    return join(out, bin, "INFO");
}

static DWORD info_store(uint32_t size)
{
    char path[FILE_PATH_MAX];
    bool existed = false;
    KernelFile file;
    DWORD error = info_path_of(info_letter, path)
                      ? kernel32_file_store(path, work.info, size, &existed, &file)
                      : ERROR_FILENAME_EXCED_RANGE;

    if (error == ERROR_SUCCESS) {
        kernel32_file_forget(&file);
        (void) kernel32_named(FS_OP_SET_ATTRIBUTES, path, NULL, RECYCLE_FILE_ATTRIBUTES);
        info_stored = size;
    }

    return error;
}

static void make_folders_of(const char *full);
static bool bin_file_of(const RecycleRecord *record, char out[FILE_PATH_MAX]);

/*
 * The files of this call that the list could not take go back to where they were,
 * into folders made again where theirs have gone: the bin would have them and not
 * know it. Where there is no list at all, no other file goes after that.
 */
static void take_back(void)
{
    RecycleRecord record;
    char file[FILE_PATH_MAX];

    for (uint32_t position = recycle_count(info_stored);
         recycle_record(work.info, info_size, position, &record); position++) {
        if (bin_file_of(&record, file)) {
            make_folders_of(record.path);
            (void) kernel32_named(FS_OP_MOVE, file, record.path, 0);
        }
    }
    info_size = recycle_whole(info_stored);
}

static DWORD info_flush(void)
{
    DWORD error;

    if (info_letter == '\0') {
        return ERROR_SUCCESS;
    }
    error = info_size != 0 ? info_store(info_size) : ERROR_SUCCESS;
    if (error != ERROR_SUCCESS) {
        take_back();
    }
    /*
     * Full only once a record is in it: a delete that failed into an empty bin
     * (an open file) leaves it empty (PROVISIONAL: Windows 95 not asked).
     */
    RecycleHeader header;

    if (info_was_empty && recycle_header_read(work.info, info_size, &header) && header.count != 0) {
        bin_icon(true);
        bin_turned_full = true;
    }
    info_letter = '\0';

    return error;
}

/*
 * A list that is there and cannot be read now, or not as a whole, is not written
 * anew: the bin would know nothing of what it has.
 */
static DWORD info_take(char letter)
{
    char path[FILE_PATH_MAX];
    uint32_t length = 0;
    KernelFile file;
    RecycleHeader header;

    if (info_letter == letter) {
        return ERROR_SUCCESS;
    }

    DWORD error = info_flush();

    if (error != ERROR_SUCCESS) {
        return error;
    }
    info_size = 0;
    error = info_path_of(letter, path)
                ? kernel32_file_load(path, work.info, sizeof(work.info), &info_size, &length, &file)
                : ERROR_FILE_NOT_FOUND;
    if (error != ERROR_SUCCESS && error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND) {
        return error;
    }
    if (length > sizeof(work.info)) {
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    info_stored = length;
    info_size = recycle_whole(info_size);
    if (!recycle_header_read(work.info, info_size, &header)) {
        recycle_header_init(work.info);
        info_size = RECYCLE_HEADER_SIZE;
        header.count = 0;
    }
    info_was_empty = header.count == 0;
    info_letter = letter;

    return ERROR_SUCCESS;
}

/* The numbers that files there have already, which no record names, after a list was lost. */
static void pass_taken_over(const char *full, const char *bin)
{
    char target[FILE_PATH_MAX];
    char name[16];
    uint32_t attributes;
    RecycleHeader header;

    while (recycle_header_read(work.info, info_size, &header)) {
        recycle_file_name(full[0], header.next, last_name(full), name);
        if (!join(target, bin, name) ||
            kernel32_served_attributes(target, &attributes) != ERROR_SUCCESS) {
            return;
        }
        recycle_pass_over(work.info);
    }
}

/*
 * One file into its drive's bin: renamed into RECYCLED as D<drive><n>,
 * recorded at INFO's end, its read-only bit lost and its other bits kept
 * (SHOTSB5: ReadOnly.txt's copy 0x00, Tool.exe's 0x20). The bin's icon turns
 * full when the first file comes into an empty bin.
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

    DWORD error = info_take(full[0]);

    if (error != ERROR_SUCCESS) {
        return error;
    }
    (void) kernel32_file_load(full, NULL, 0, &length, &file_size, &file);

    FILETIME now = kernel32_now_filetime();

    memset(&record, 0, sizeof(record));
    memcpy(record.path, full, strlen(full) + 1);
    record.drive = (uint32_t) ((full[0] | 0x20) - 'a');
    record.time_low = now.dwLowDateTime;
    record.time_high = now.dwHighDateTime;
    record.size = recycle_rounded_size(file_size, kernel32_cluster_bytes((uint8_t) full[0]));

    pass_taken_over(full, bin);

    /* The record is counted as it is added: a file that does not move takes it back. */
    uint8_t header[RECYCLE_HEADER_SIZE];

    memcpy(header, work.info, sizeof(header));

    uint32_t grown = recycle_add(work.info, info_size, sizeof(work.info), &record);

    if (grown == 0) {
        return ERROR_DISK_FULL;
    }
    /*
     * INFO lands after the files there (85:152-157). But once it is there, a record
     * that takes a cluster more is noted before its file goes. What the disk says of
     * its room is not asked: one in memory that is used up tells of plenty.
     */
    if (info_stored != 0 &&
        recycle_takes_more(info_stored, grown, kernel32_disk_cluster(full[0]))) {
        error = info_store(grown);
        if (error != ERROR_SUCCESS) {
            memcpy(work.info, header, sizeof(header));
            return error;
        }
    }
    recycle_file_name(full[0], record.index, last_name(full), name);
    error = ERROR_FILENAME_EXCED_RANGE;
    if (join(target, bin, name)) {
        uint32_t attributes = 0;
        bool unlocked = kernel32_served_attributes(full, &attributes) == ERROR_SUCCESS &&
                        (attributes & FILE_ATTRIBUTE_READONLY) != 0;

        if (unlocked) {
            (void) kernel32_named(FS_OP_SET_ATTRIBUTES, full, NULL,
                                  attributes & ~FILE_ATTRIBUTE_READONLY);
        }
        error = kernel32_named(FS_OP_MOVE, full, target, 0);
        if (error != ERROR_SUCCESS && unlocked) {
            (void) kernel32_named(FS_OP_SET_ATTRIBUTES, full, NULL, attributes);
        }
    }
    if (error == ERROR_SUCCESS) {
        info_size = grown;
    } else {
        memcpy(work.info, header, sizeof(header));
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
 * A bin that had no list gets it before the first folder goes whose files it has:
 * they have to find it when there is no room for a list and they come back.
 */
static DWORD info_begin(void)
{
    if (info_letter == '\0' || info_stored != 0 || recycle_count(info_size) == 0) {
        return ERROR_SUCCESS;
    }

    DWORD error = info_store(info_size);

    if (error != ERROR_SUCCESS) {
        take_back();
    }

    return error;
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
        error = info_begin();
        if (error == ERROR_SUCCESS) {
            error = kernel32_named(FS_OP_REMOVE_DIRECTORY, full, NULL, 0);
        }
    }

    return error;
}

/* What an operation is called in its boxes. */
typedef struct
{
    const char *title;
    const char *error_title;
    const char *cannot;
} OpWords;

static const OpWords op_words[] = {
    [FO_MOVE] = {"Move", "Error Moving File", CANNOT_MOVE},
    [FO_COPY] = {"Copy", "Error Copying File", CANNOT_COPY},
    [FO_DELETE] = {"Delete", "Error Deleting File", CANNOT_DELETE},
    [FO_RENAME] = {"Rename", "Error Renaming File", CANNOT_RENAME},
};

static const char *reason_of(DWORD error)
{
    switch (error) {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
        return REASON_MISSING;
    case ERROR_ACCESS_DENIED:
        return REASON_DENIED;
    case ERROR_SHARING_VIOLATION:
        return REASON_IN_USE;
    case ERROR_DISK_FULL:
        return REASON_DISK_FULL;
    case ERROR_ALREADY_EXISTS:
        return NAME_TAKEN;
    case ERROR_BAD_PATHNAME:
        return BAD_NAME;
    default:
        return REASON_FAILED;
    }
}

/* A name as an error's box tells it: as the other boxes do, but with a '\' it ends in. */
static void told_name(const char *given, char *out, size_t size)
{
    size_t length = strlen(given);
    size_t start = length;

    if (length == 0 || given[length - 1] != '\\') {
        shown_name(given, out, size);
        return;
    }
    while (start != 0 && given[start - 1] == '\\') {
        start--;
    }
    while (start != 0 && given[start - 1] != '\\') {
        start--;
    }
    out[0] = '\0';
    append_text(out, size, given + start);
}

/*
 * The list ends here, and the box says why: one OK and a stop sign, owned by
 * the caller's window. Without one it belongs to the box that says how far a
 * call is, so that a call with FOF_SILENT and no window shows none (Q100BINC
 * missq, Q138NAME and Q138OVER).
 */
static void end_with(OpState *state, DWORD answer, const char *form, const char *given,
                     const char *reason)
{
    DWORD owner = user32_window(state->owner) != NULL ? state->owner : 0;
    char name[FILE_PATH_MAX];
    char text[FILE_PATH_MAX + 256];
    GuiCall gateway;

    state->ended = true;
    state->answer = answer;
    if (state->silent && owner == 0) {
        return;
    }
    told_name(given, name, sizeof(name));
    fill(text, sizeof(text), form, (const char *const[3]) {reason, name, NULL});
    gui_gateway_enter(&gateway, GuiOpMessageBox);
    (void) user32_message_box(&gateway, owner, text, op_words[state->function].error_title,
                              MB_ICONHAND);
    gui_gateway_leave(&gateway);
}

/*
 * What a name of the list names, by the one way to write it that everything
 * after this goes by; false when it is nothing to work on, and the list has
 * ended with it: where nothing is there, Windows 95 tells and answers 0. A root
 * is refused, where Windows 95 begins to delete what is in it (Q138NAME wipe).
 */
static bool take_named(OpState *state, const char *given, const char *full,
                       char plain[FILE_PATH_MAX], uint32_t *attributes)
{
    const char *cannot = op_words[state->function].cannot;
    DWORD error;

    switch (file_named(given, full, plain)) {
    case FileNamedEntry:
        error = kernel32_served_attributes(plain, attributes);
        if (error == ERROR_SUCCESS) {
            return true;
        }
        break;
    case FileNamedNothing:
        error = ERROR_FILE_NOT_FOUND;
        break;
    case FileNamedHere:
        error = ERROR_BAD_PATHNAME;
        break;
    case FileNamedPattern:
        end_with(state, ERROR_INVALID_NAME, cannot, given, BAD_NAME);
        return false;
    case FileNamedRoot:
    case FileNamedAbove:
    default:
        error = ERROR_ACCESS_DENIED;
        break;
    }
    end_with(state,
             error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? ERROR_SUCCESS : error,
             cannot, given, reason_of(error));

    return false;
}

/* The first name is looked for before anything is asked (Q138NAME). */
static DWORD op_delete(OpState *state, const OpNames *from, uint32_t flags)
{
    bool recycle = (flags & FOF_ALLOWUNDO) != 0;
    bool confirming = (flags & FOF_NOCONFIRMATION) == 0;
    char plain[FILE_PATH_MAX];
    uint32_t attributes = 0;

    if (from->count == 0) {
        return ERROR_SUCCESS;
    }
    if (!take_named(state, from->names[0], from->full[0], plain, &attributes)) {
        return state->answer;
    }
    if (confirming) {
        char name[FILE_PATH_MAX];
        op_box_t kind = from->count != 1                               ? BoxMany
                        : (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0 ? BoxFolder
                                                                       : BoxFile;

        shown_name(plain, name, sizeof(name));
        if (confirm(state, kind, recycle, name, from->count) != IDYES) {
            state->aborted = true;
            return ERROR_SUCCESS;
        }
    }
    for (uint32_t i = 0; i < from->count && !state->cancelled && !state->ended; i++) {
        if (!take_named(state, from->names[i], from->full[i], plain, &attributes)) {
            break;
        }

        DWORD error = delete_tree(state, plain, recycle, confirming, 0);

        if (error != ERROR_SUCCESS && state->answer == ERROR_SUCCESS) {
            state->answer = error;
        }
    }

    return state->answer;
}

/* Whether two plain paths are one file's or one folder's, which has one short form alone. */
static bool same_file(const char *one, const char *other)
{
    char long_form[FILE_PATH_MAX];
    char one_short[FILE_PATH_MAX];
    char other_short[FILE_PATH_MAX];

    return kernel32_path_forms(one, long_form, one_short) == ERROR_SUCCESS &&
           kernel32_path_forms(other, long_form, other_short) == ERROR_SUCCESS &&
           strcmp(one_short, other_short) == 0;
}

/*
 * The name that @p source takes in the folder of @p target, which is in use:
 * "Copy of" its own, then "Copy (2) of" it and on, the first that is free
 * (Q100BINC, Q138OVER renamed; past the first PROVISIONAL).
 */
static bool collision_name(const char *source, const char *target, char *out)
{
    const char *name = last_name(source);
    size_t folder_length = (size_t) (last_name(target) - target);

    for (uint32_t number = 1; number < 100U; number++) {
        char prefix[16] = "";
        uint32_t attributes;

        if (number == 1) {
            append_text(prefix, sizeof(prefix), COPY_OF);
        } else {
            append_text(prefix, sizeof(prefix), COPY_NUMBERED_BEFORE);
            append_number(prefix, sizeof(prefix), number);
            append_text(prefix, sizeof(prefix), COPY_NUMBERED_AFTER);
        }
        if (folder_length + strlen(prefix) + strlen(name) + 1 > FILE_PATH_MAX) {
            return false;
        }
        memcpy(out, target, folder_length);
        memcpy(out + folder_length, prefix, strlen(prefix));
        memcpy(out + folder_length + strlen(prefix), name, strlen(name) + 1);
        if (kernel32_served_attributes(out, &attributes) != ERROR_SUCCESS) {
            return true;
        }
    }

    return false;
}

/* Every folder of @p full's path that is gone made again, with no box (SB4:102-104). */
static void make_folders_of(const char *full)
{
    char prefix[FILE_PATH_MAX];
    uint32_t attributes = 0;

    for (size_t at = 3; full[at] != '\0'; at++) {
        if (full[at] != '\\') {
            continue;
        }
        memcpy(prefix, full, at);
        prefix[at] = '\0';
        if (kernel32_served_attributes(prefix, &attributes) != ERROR_SUCCESS) {
            (void) kernel32_named(FS_OP_MAKE_DIRECTORY, prefix, NULL, 0);
        }
    }
}

/*
 * What came to nothing because of the target: a copy answers that it was
 * cancelled, whatever the reason; a move and a rename say that it is the
 * target's error (Q138OVER).
 */
static void end_at_target(OpState *state, DWORD error, const char *named)
{
    end_with(state, state->function == FO_COPY ? DE_OPCANCELLED : ERRORONDEST | error,
             CANNOT_REPLACE, named, reason_of(error));
}

/* The folder a target lies in is there, or is made once the user has said Yes to it. */
static bool has_folder(OpState *state, const char *target, uint32_t flags)
{
    char folder[FILE_PATH_MAX];
    char text[FILE_PATH_MAX + 128];
    size_t length = (size_t) (last_name(target) - target);
    uint32_t attributes = 0;
    GuiCall gateway;

    /* A root keeps its '\'. */
    length -= length > 3 ? 1U : 0U;
    memcpy(folder, target, length);
    folder[length] = '\0';
    if (kernel32_served_attributes(folder, &attributes) == ERROR_SUCCESS) {
        if ((attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            end_at_target(state, ERROR_ALREADY_EXISTS, target);
        }
        return !state->ended;
    }
    if ((flags & FOF_NOCONFIRMMKDIR) == 0) {
        fill(text, sizeof(text), MAKE_FOLDER, (const char *const[3]) {folder, NULL, NULL});
        gui_gateway_enter(&gateway, GuiOpMessageBox);

        DWORD owner = user32_window(state->owner) != NULL ? state->owner : 0;
        uint32_t answer = user32_message_box(&gateway, owner, text, op_words[state->function].title,
                                             MB_YESNO | MB_ICONQUESTION);

        gui_gateway_leave(&gateway);
        if (answer != IDYES) {
            state->ended = true;
            state->answer = DE_OPCANCELLED;
            return false;
        }
    }
    make_folders_of(target);

    return true;
}

/*
 * Where a name goes: to the one that is @p its_own; otherwise into that one,
 * when it is there as a folder or is to hold several. false when that cannot
 * be, and the list has ended.
 */
static bool find_target(OpState *state, const char *source, const char *given, const char *full,
                        bool its_own, bool several, char target[FILE_PATH_MAX])
{
    char holds[FILE_PATH_MAX];
    size_t length = strlen(full);
    uint32_t attributes = 0;

    if (length < 3 || !file_path_plain(full, target)) {
        if (state->function == FO_COPY) {
            end_with(state, DE_OPCANCELLED, CANNOT_REPLACE, given, BAD_NAME);
        } else {
            end_with(state, ERROR_BAD_PATHNAME, op_words[state->function].cannot, source, BAD_NAME);
        }
        return false;
    }

    bool there = kernel32_served_attributes(target, &attributes) == ERROR_SUCCESS;
    bool folder = there && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    bool separator = length > 3 && full[length - 1] == '\\';

    /* Two '\' after the drive name nothing there either, but for the file itself. */
    if (length > 3 && full[3] == '\\' && !same_file(source, target)) {
        end_at_target(state, ERROR_FILE_NOT_FOUND, given);
        return false;
    }
    if (several && there && !folder) {
        end_at_target(state, ERROR_ALREADY_EXISTS, source);
        return false;
    }
    if (separator && (!folder || state->function == FO_RENAME)) {
        end_at_target(state, ERROR_ALREADY_EXISTS, given);
        return false;
    }
    if (its_own || (!several && (!folder || state->function == FO_RENAME))) {
        return true;
    }
    memcpy(holds, target, strlen(target) + 1);
    if (!join(target, holds, last_name(source))) {
        end_at_target(state, ERROR_FILENAME_EXCED_RANGE, given);
        return false;
    }

    return true;
}

/*
 * A folder that would come into itself, or to where it is: nothing is done, the
 * box says which, and the call answers 0 (Q138OVER). A rename leaves it to the
 * disk, which refuses it.
 */
static bool comes_to_itself(OpState *state, const char *source, const char *target)
{
    const char *cannot = op_words[state->function].cannot;
    char way[FILE_PATH_MAX];
    size_t last = (size_t) (last_name(target) - target);

    if (same_file(source, target)) {
        end_with(state, ERROR_SUCCESS, cannot, source, SAME_FOLDER);
        return true;
    }
    for (size_t at = 3; at < last; at++) {
        if (target[at] != '\\') {
            continue;
        }
        memcpy(way, target, at);
        way[at] = '\0';
        if (same_file(source, way)) {
            end_with(state, ERROR_SUCCESS, cannot, source,
                     at + 1 == last ? SAME_FOLDER : IN_ITSELF);
            return true;
        }
    }

    return false;
}

/* A name of its own for what comes to one that is taken, kept for FOF_WANTMAPPINGHANDLE. */
static bool take_new_name(OpState *state, const char *source, char target[FILE_PATH_MAX])
{
    OpRename *renamed = &work.renames[state->renamed];

    if (!collision_name(source, target, renamed->now)) {
        end_at_target(state, ERROR_FILENAME_EXCED_RANGE, target);
        return false;
    }
    memcpy(renamed->was, target, strlen(target) + 1);
    memcpy(target, renamed->now, strlen(renamed->now) + 1);
    state->renamed++;

    return true;
}

/* The source of a move, once its copy is on the other drive; a read-only one goes too (Q77DRV). */
static DWORD delete_moved(const char *from)
{
    uint32_t attributes = 0;
    bool unlocked = kernel32_served_attributes(from, &attributes) == ERROR_SUCCESS &&
                    (attributes & FILE_ATTRIBUTE_READONLY) != 0 &&
                    kernel32_named(FS_OP_SET_ATTRIBUTES, from, NULL,
                                   attributes & ~FILE_ATTRIBUTE_READONLY) == ERROR_SUCCESS;
    DWORD error = kernel32_named(FS_OP_DELETE, from, NULL, 0);

    if (error != ERROR_SUCCESS && unlocked) {
        (void) kernel32_named(FS_OP_SET_ATTRIBUTES, from, NULL, attributes);
    }

    return error;
}

/*
 * One file, or a folder that moves, to its new name. A file that is there goes
 * only as this one takes its place, and only where that was agreed to: whatever
 * fails leaves both, but for a copy that has no room beside it and fails midway.
 * Windows 95 deletes it first and loses it when the move then fails (Q138OVER
 * held). @p of_target says whose error it is: a copy's is the source's when that
 * is in use, a move's the target's.
 */
static DWORD transfer_one(const char *from, const char *to, uint32_t function, bool replaces,
                          bool *of_target)
{
    uint32_t how = replaces ? FS_COPY_REPLACES_ANY : FS_COPY_REFUSES;
    bool moves = function != FO_COPY;
    bool across = (from[0] | 0x20) != (to[0] | 0x20);
    DWORD error = across  ? kernel32_file_copy_across(from, to, how)
                  : moves ? kernel32_named(FS_OP_MOVE, from, to, replaces ? FS_MOVE_REPLACES : 0U)
                          : kernel32_named(FS_OP_COPY, from, to, how);
    bool in_use = error == ERROR_SHARING_VIOLATION;

    *of_target = moves && !across ? in_use : !in_use;
    if (across && moves && error == ERROR_SUCCESS) {
        *of_target = false;
        error = delete_moved(from);
    }

    /* A move has one answer for both, "denied". */
    return moves && in_use ? ERROR_ACCESS_DENIED : error;
}

/*
 * What has the target's name already, asked about where that is called for
 * (1014, SB4:111); the one that comes takes another name with
 * FOF_RENAMEONCOLLISION. false when this one does not go there.
 */
static bool settle_target(OpState *state, const char *source, bool folder, uint32_t flags,
                          char target[FILE_PATH_MAX], bool *replaces)
{
    uint32_t there = 0;

    if (kernel32_served_attributes(target, &there) != ERROR_SUCCESS) {
        return has_folder(state, target, flags);
    }
    if ((flags & FOF_RENAMEONCOLLISION) != 0) {
        return take_new_name(state, source, target);
    }
    if (state->function == FO_RENAME) {
        end_with(state, RENAMED_ONTO_ANOTHER, CANNOT_RENAME, source, NAME_TAKEN);
    } else if (folder) {
        end_with(state, ERROR_ALREADY_EXISTS, CANNOT_REPLACE, target, FILE_IN_WAY);
    } else if ((there & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        end_at_target(state, ERROR_FILE_NOT_FOUND, target);
    } else if ((flags & FOF_NOCONFIRMATION) == 0 &&
               confirm_replace(state, target, source) != IDYES) {
        state->aborted = true;
    } else {
        *replaces = true;
    }

    return *replaces;
}

/* A folder is not copied, nor moved to another drive, yet: nothing is made for it either. */
static void refuse_folder(OpState *state, const char *source, const char *target)
{
    uint32_t there = 0;

    if (kernel32_served_attributes(target, &there) == ERROR_SUCCESS) {
        end_with(state, ERROR_ALREADY_EXISTS, CANNOT_REPLACE, target, FILE_IN_WAY);
        return;
    }
    end_with(state, state->function == FO_COPY ? DE_OPCANCELLED : ERROR_ACCESS_DENIED,
             op_words[state->function].cannot, source, REASON_FAILED);
}

static void transfer_named(OpState *state, const char *source, uint32_t attributes,
                           char target[FILE_PATH_MAX], uint32_t flags)
{
    const char *cannot = op_words[state->function].cannot;
    bool folder = (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    bool renames = state->function == FO_RENAME;
    bool replaces = false;
    bool of_target = false;
    DWORD error;

    if (folder && !renames && comes_to_itself(state, source, target)) {
        return;
    }
    if (folder && (state->function == FO_COPY || (source[0] | 0x20) != (target[0] | 0x20))) {
        refuse_folder(state, source, target);
        return;
    }

    bool itself = same_file(source, target);

    if (itself && (flags & FOF_RENAMEONCOLLISION) == 0 &&
        (!renames || strcmp(source, target) == 0)) {
        end_with(state, DE_SAMEFILE, cannot, source, SAME_FILE);
        return;
    }
    if (itself && renames) {
        /* Its name in other letters; with FOF_RENAMEONCOLLISION the one it has will do. */
        if ((flags & FOF_RENAMEONCOLLISION) != 0) {
            return;
        }
    } else if (!settle_target(state, source, folder, flags, target, &replaces)) {
        return;
    }

    error = transfer_one(source, target, state->function, replaces, &of_target);
    if (error == ERROR_SUCCESS) {
        return;
    }
    if (of_target && !renames) {
        end_at_target(state, error, target);
    } else {
        end_with(state, state->function == FO_COPY ? DE_OPCANCELLED : error, cannot, source,
                 reason_of(error));
    }
}

/*
 * A move, a copy or a rename, by Windows 95's answers to some 75 of each
 * (Q138OVER, shell.replace): a name after the other until one cannot be done.
 * A file that is there is asked about (1014, SB4:111) unless the call says not
 * to, or, with FOF_RENAMEONCOLLISION, the one that comes takes another name.
 */
static DWORD op_transfer(OpState *state, const OpNames *from, const OpNames *to, uint32_t flags)
{
    bool each = (flags & FOF_MULTIDESTFILES) != 0 && to->count >= from->count;
    char source[FILE_PATH_MAX];
    char target[FILE_PATH_MAX];
    uint32_t attributes = 0;

    if (to->count == 0) {
        return ERROR_INVALID_PARAMETER;
    }
    if (state->function == FO_RENAME && from->count > 1) {
        end_with(state, DE_MANYSRC1DEST, CANNOT_RENAME, from->names[0], RENAME_ONE);
        return state->answer;
    }
    for (uint32_t i = 0; i < from->count && !state->cancelled && !state->ended; i++) {
        uint32_t to_which = each ? i : 0;

        if (take_named(state, from->names[i], from->full[i], source, &attributes) &&
            find_target(state, source, to->names[to_which], to->full[to_which], each,
                        !each && from->count > 1, target)) {
            transfer_named(state, source, attributes, target, flags);
        }
    }

    return state->answer;
}

/*
 * FOF_WANTMAPPINGHANDLE's answer, laid out as Windows 95's SHELL32 gives it
 * (Q100BINC `coll`): a count and where the entries start, then each
 * SHNAMEMAPPING (the old path, the new one, their lengths), then the paths,
 * in one fixed Global block of the caller's that SHFreeNameMappings frees.
 * No name changed, no handle (PROVISIONAL).
 */
static DWORD mappings_made(const OpState *state)
{
    GlobalMemory *global = process_global_memory();
    uint32_t size = 8U + 16U * state->renamed;
    uint32_t handle = 0;

    for (uint32_t index = 0; index < state->renamed; index++) {
        size += (uint32_t) (strlen(work.renames[index].was) + strlen(work.renames[index].now) + 2);
    }
    if (state->renamed == 0 || global == NULL ||
        global_alloc(global, GLOBAL_FLAG_ZEROINIT, size, &handle) != GlobalOk) {
        return 0;
    }

    uint32_t head[2] = {state->renamed, handle + 8U};
    uint32_t text = handle + 8U + 16U * state->renamed;
    bool copied = process_copy_out((void *) (uintptr_t) handle, head, sizeof(head));

    for (uint32_t index = 0; copied && index < state->renamed; index++) {
        const OpRename *renamed = &work.renames[index];
        uint32_t was_length = (uint32_t) strlen(renamed->was);
        uint32_t now_length = (uint32_t) strlen(renamed->now);
        uint32_t entry[4] = {text, text + was_length + 1U, was_length, now_length};

        copied = process_copy_out((void *) (uintptr_t) (handle + 8U + 16U * index), entry,
                                  sizeof(entry)) &&
                 process_copy_out((void *) (uintptr_t) text, renamed->was, was_length + 1U) &&
                 process_copy_out((void *) (uintptr_t) (text + was_length + 1U), renamed->now,
                                  now_length + 1U);
        text += was_length + now_length + 2U;
    }
    if (!copied) {
        (void) global_free(global, handle);
        return 0;
    }

    return handle;
}

/* What FOF_WANTMAPPINGHANDLE gave, given back; 0 is nothing. */
void WINAPI sh32_SHFreeNameMappings(DWORD hNameMappings)
{
    GlobalMemory *global = process_global_memory();

    if (hNameMappings != 0 && global != NULL) {
        (void) global_free(global, hNameMappings);
    }
}

/*
 * Windows 95 answers 0 with the last error 0 whatever the boxes said, and
 * writes fAnyOperationsAborted (R9:1206-1208; R11 section 4). There is no
 * progress window: none showed for 1, 2 or 12 files (98S3:297-328). Not
 * built (PROVISIONAL): copying a folder; a pattern for the files; the box of
 * a file that could not be deleted; undo.
 */
DWORD WINAPI sh32_SHFileOperationA(void *lpFileOp)
{
    SHFILEOPSTRUCTA op;
    OpState state = {0};
    DWORD error;

    if (lpFileOp == NULL || !process_copy_in(&op, lpFileOp, sizeof(op))) {
        return ERROR_INVALID_PARAMETER;
    }
    if (op.wFunc < FO_MOVE || op.wFunc > FO_RENAME || work_busy) {
        return ERROR_INVALID_PARAMETER;
    }
    work_busy = true;
    error = read_names(op.pFrom, UINT32_MAX, &work.from);
    if (error == ERROR_SUCCESS && op.wFunc != FO_DELETE) {
        error = read_names(op.pTo, (op.fFlags & FOF_MULTIDESTFILES) != 0 ? work.from.count : 1U,
                           &work.to);
    }
    if (error != ERROR_SUCCESS) {
        work_busy = false;
        return error;
    }
    /*
     * STAND-IN until a call has memory of its own: Windows 95 has room for any
     * list (shell.long_list). A copy or a move of a part would leave names
     * without their targets, so none of it is done; a delete takes the names
     * there is room for, and does not say that it is done.
     */
    if (op.wFunc != FO_DELETE && (work.from.more || work.to.more)) {
        work_busy = false;
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    state.owner = op.hwnd;
    state.function = op.wFunc;
    state.silent = (op.fFlags & FOF_SILENT) != 0;
    error = op.wFunc == FO_DELETE ? op_delete(&state, &work.from, op.fFlags)
                                  : op_transfer(&state, &work.from, &work.to, op.fFlags);
    if (error == ERROR_SUCCESS && work.from.more && !state.ended && !state.aborted) {
        error = ERROR_NOT_ENOUGH_MEMORY;
    }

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
    op.hNameMappings = (op.fFlags & FOF_WANTMAPPINGHANDLE) != 0 ? mappings_made(&state) : 0;
    (void) process_copy_out(lpFileOp, &op, sizeof(op));
    if (error == ERROR_SUCCESS) {
        thread_set_last_error(ERROR_SUCCESS);
    }

    return error;
}

/*
 * The Recycle Bin's own verbs, which Explorer reaches through SHELL32's bin
 * folder and its context menus and our shell through private calls (ADR-229):
 * what the bin holds, putting files back, deleting them for good, and
 * emptying it. They share SHFileOperationA's working memory and its one call
 * at a time; a call while another runs is answered ERROR_BUSY (PROVISIONAL).
 */

#define ERROR_BUSY 170U
#define ERROR_CANCELLED 1223U
#define BIN_EMPTY_INDEX 31U
#define BIN_PICKS_MAX 64U
#define DRIVE_LETTERS 26U

/* One file of the bin by its drive (A: 0) and its n in D<drive><n>. */
typedef struct
{
    uint32_t drive;
    uint32_t index;
} BinPick;

/* What the shell asks: the owner of the boxes, and the files. */
typedef struct
{
    uint32_t owner;
    uint32_t count;
    BinPick picks[BIN_PICKS_MAX];
} BinRequest;

/* What the shell is told of each file: its record, and its own size, not INFO's count. */
typedef struct
{
    char path[RECYCLE_PATH_SIZE];
    uint32_t drive;
    uint32_t index;
    uint32_t time_low;
    uint32_t time_high;
    uint32_t size;
} BinItem;

_Static_assert(sizeof(BinItem) == RECYCLE_RECORD_SIZE, "an item is as long as a record");

static char letter_of(uint32_t drive)
{
    return (char) ('A' + drive);
}

/* The file a record names in its drive's RECYCLED. */
static bool bin_file_of(const RecycleRecord *record, char out[FILE_PATH_MAX])
{
    char bin[16] = "X:\\RECYCLED";
    char name[16];

    bin[0] = letter_of(record->drive);
    recycle_file_name(bin[0], record->index, last_name(record->path), name);

    return join(out, bin, name);
}

/* The one loaded last has more than there is room for. */
static bool bin_longer;

/* A drive's INFO into work.info, its size; 0 when it has none this layout knows. */
static uint32_t bin_load(char letter)
{
    char path[FILE_PATH_MAX];
    uint32_t size = 0;
    uint32_t length = 0;
    KernelFile file;
    RecycleHeader header;

    if (!volume_exists((uint8_t) letter) || !info_path_of(letter, path) ||
        kernel32_file_load(path, work.info, sizeof(work.info), &size, &length, &file) !=
            ERROR_SUCCESS) {
        return 0;
    }

    bin_longer = length > size;
    size = recycle_whole(size);

    return recycle_header_read(work.info, size, &header) ? size : 0;
}

static DWORD bin_store(char letter, uint32_t size)
{
    char path[FILE_PATH_MAX];
    bool existed = false;
    KernelFile file;
    DWORD error;

    if (!info_path_of(letter, path)) {
        return ERROR_FILENAME_EXCED_RANGE;
    }
    /* What was not loaded would be gone from it. */
    if (bin_longer) {
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    error = kernel32_file_store(path, work.info, size, &existed, &file);
    if (error == ERROR_SUCCESS) {
        kernel32_file_forget(&file);
        (void) kernel32_named(FS_OP_SET_ATTRIBUTES, path, NULL, RECYCLE_FILE_ATTRIBUTES);
    }

    return error;
}

/* Files in every drive's bin. */
static uint32_t bin_total(void)
{
    uint32_t total = 0;

    for (uint32_t drive = 0; drive < DRIVE_LETTERS; drive++) {
        RecycleHeader header;
        uint32_t size = bin_load(letter_of(drive));

        if (size != 0 && recycle_header_read(work.info, size, &header)) {
            total += header.count;
        }
    }

    return total;
}

/*
 * A bin left with nothing in it takes its empty picture again (R11:2563-2568):
 * true when it did, for the shell to be told once the call is done with the
 * bin, so that it may ask what the bin holds then.
 */
static bool bin_left_empty(void)
{
    if (bin_total() != 0) {
        return false;
    }
    bin_icon(false);

    return true;
}

static void bin_done(bool emptied)
{
    work_busy = false;
    if (emptied) {
        shell32_tell_bin_icon(BIN_EMPTY_INDEX);
    }
}

/* The record of a pick, found in its drive's INFO, which stays in work.info. */
static bool bin_find(const BinPick *pick, uint32_t *size_out, uint32_t *position_out,
                     RecycleRecord *record)
{
    RecycleHeader header;
    uint32_t size = pick->drive < DRIVE_LETTERS ? bin_load(letter_of(pick->drive)) : 0;

    if (size == 0 || !recycle_header_read(work.info, size, &header)) {
        return false;
    }
    for (uint32_t position = 0; position < header.count; position++) {
        if (recycle_record(work.info, size, position, record) && record->index == pick->index) {
            *size_out = size;
            *position_out = position;
            return true;
        }
    }

    return false;
}

/* The pick's record out of its INFO, the rest closing up. */
static DWORD bin_forget(const BinPick *pick, uint32_t size, uint32_t position)
{
    return bin_store(letter_of(pick->drive), recycle_remove(work.info, size, position));
}

static bool read_request(DWORD pointer, BinRequest *request)
{
    if (!process_copy_in(request, (const void *) (uintptr_t) pointer, 2 * sizeof(uint32_t)) ||
        request->count > BIN_PICKS_MAX) {
        return false;
    }

    return process_copy_in(request->picks, (const void *) (uintptr_t) (pointer + 8),
                           request->count * sizeof(BinPick));
}

DWORD shell32_bin_list(DWORD buffer, DWORD capacity)
{
    uint32_t count = 0;

    if (work_busy) {
        return 0;
    }
    work_busy = true;
    for (uint32_t drive = 0; drive < DRIVE_LETTERS; drive++) {
        RecycleHeader header;
        uint32_t size = bin_load(letter_of(drive));

        if (size == 0 || !recycle_header_read(work.info, size, &header)) {
            continue;
        }
        for (uint32_t position = 0; position < header.count; position++) {
            RecycleRecord record;
            BinItem item;
            FsFindEntry entry;
            char file[FILE_PATH_MAX];

            if (!recycle_record(work.info, size, position, &record)) {
                continue;
            }
            memset(&item, 0, sizeof(item));
            memcpy(item.path, record.path, sizeof(item.path));
            item.drive = record.drive;
            item.index = record.index;
            item.time_low = record.time_low;
            item.time_high = record.time_high;
            if (bin_file_of(&record, file) && kernel32_entry_of(file, &entry) == ERROR_SUCCESS) {
                item.size = entry.size;
            }
            if ((count + 1) * sizeof(item) <= capacity &&
                !process_copy_out((void *) (uintptr_t) (buffer + count * sizeof(item)), &item,
                                  sizeof(item))) {
                break;
            }
            count++;
        }
    }
    work_busy = false;

    return count;
}

/*
 * Restore: each file back under its own name, a folder that is gone made
 * again, and its record taken out. A name that is taken asks 1014, owned by
 * the window given (SB4:111-154); No leaves that file in the bin. The
 * read-only bit stays lost (SB5:299).
 */
DWORD shell32_bin_restore(DWORD pointer)
{
    BinRequest request;
    OpState state = {0};
    DWORD error = ERROR_SUCCESS;

    if (!read_request(pointer, &request)) {
        return ERROR_INVALID_PARAMETER;
    }
    if (work_busy) {
        return ERROR_BUSY;
    }
    work_busy = true;
    state.owner = request.owner;
    for (uint32_t i = 0; i < request.count && error == ERROR_SUCCESS; i++) {
        RecycleRecord record;
        uint32_t size = 0;
        uint32_t position = 0;
        uint32_t attributes = 0;
        char file[FILE_PATH_MAX];

        if (!bin_find(&request.picks[i], &size, &position, &record) ||
            !bin_file_of(&record, file)) {
            continue;
        }
        make_folders_of(record.path);

        bool there = kernel32_served_attributes(record.path, &attributes) == ERROR_SUCCESS;

        if (there) {
            if (confirm_replace(&state, record.path, file) != IDYES) {
                continue;
            }
            /* The box may have let another call in: the record is looked for again. */
            if (!bin_find(&request.picks[i], &size, &position, &record)) {
                continue;
            }
        }
        /* What is there goes only as this one takes its place. */
        error = kernel32_named(FS_OP_MOVE, file, record.path, there ? FS_MOVE_REPLACES : 0U);
        if (error == ERROR_SUCCESS) {
            error = bin_forget(&request.picks[i], size, position);
        }
    }
    bin_done(bin_left_empty());

    return error;
}

/* The box the bin's own deletes ask: one file by its name, several by their count. */
static bool bin_confirmed(OpState *state, const BinRequest *request)
{
    char name[FILE_PATH_MAX] = "";
    RecycleRecord record;
    uint32_t size = 0;
    uint32_t position = 0;

    if (request->count == 1 && bin_find(&request->picks[0], &size, &position, &record)) {
        shown_name(record.path, name, sizeof(name));
    }

    return confirm(state, request->count == 1 ? BoxFile : BoxMany, false, name, request->count) ==
           IDYES;
}

/* Delete in the bin: the files go for good, after one box, and their records with them. */
DWORD shell32_bin_delete(DWORD pointer)
{
    BinRequest request;
    OpState state = {0};
    DWORD error = ERROR_SUCCESS;

    if (!read_request(pointer, &request) || request.count == 0) {
        return ERROR_INVALID_PARAMETER;
    }
    if (work_busy) {
        return ERROR_BUSY;
    }
    work_busy = true;
    state.owner = request.owner;
    if (!bin_confirmed(&state, &request)) {
        work_busy = false;
        return ERROR_CANCELLED;
    }
    for (uint32_t i = 0; i < request.count && error == ERROR_SUCCESS; i++) {
        RecycleRecord record;
        uint32_t size = 0;
        uint32_t position = 0;
        char file[FILE_PATH_MAX];

        if (!bin_find(&request.picks[i], &size, &position, &record) ||
            !bin_file_of(&record, file)) {
            continue;
        }
        (void) kernel32_named(FS_OP_SET_ATTRIBUTES, file, NULL, FILE_ATTRIBUTE_ARCHIVE);
        error = kernel32_named(FS_OP_DELETE, file, NULL, 0);
        if (error == ERROR_SUCCESS) {
            error = bin_forget(&request.picks[i], size, position);
        }
    }
    bin_done(bin_left_empty());

    return error;
}

/*
 * Empty: after one box (1013, 12295's "delete these %1 items", for several;
 * 1011 for one), INFO and every file of every drive's bin go, the folder and
 * desktop.ini staying; numbering starts again at 0 (98S3:376-391; SW22:39-50).
 */
DWORD shell32_bin_empty(DWORD owner)
{
    OpState state = {.owner = owner};
    BinRequest only = {owner, 1, {{0, 0}}};
    uint32_t total;

    if (work_busy) {
        return ERROR_BUSY;
    }
    work_busy = true;
    total = bin_total();
    if (total == 0) {
        work_busy = false;
        return ERROR_SUCCESS;
    }
    if (total == 1) {
        for (uint32_t drive = 0; drive < DRIVE_LETTERS; drive++) {
            RecycleRecord record;
            uint32_t size = bin_load(letter_of(drive));

            if (size != 0 && recycle_record(work.info, size, 0, &record)) {
                only.picks[0].drive = record.drive;
                only.picks[0].index = record.index;
                break;
            }
        }
    } else {
        only.count = total;
    }
    if (!bin_confirmed(&state, &only)) {
        work_busy = false;
        return ERROR_CANCELLED;
    }
    for (uint32_t drive = 0; drive < DRIVE_LETTERS; drive++) {
        char pattern[16] = "X:\\RECYCLED\\*.*";
        char bin[16] = "X:\\RECYCLED";
        char file[FILE_PATH_MAX];
        uint32_t count = 0;

        if (!volume_exists((uint8_t) letter_of(drive))) {
            continue;
        }
        pattern[0] = letter_of(drive);
        bin[0] = letter_of(drive);
        if (kernel32_list_entries(pattern, work.entries[0], OP_FOLDER_ENTRIES, &count) !=
            ERROR_SUCCESS) {
            continue;
        }
        for (uint32_t i = 0; i < count; i++) {
            const char *name = work.entries[0][i].name;

            if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0 ||
                libk_strcasecmp(name, "desktop.ini") == 0 || !join(file, bin, name)) {
                continue;
            }
            (void) kernel32_named(FS_OP_SET_ATTRIBUTES, file, NULL, FILE_ATTRIBUTE_ARCHIVE);
            (void) kernel32_named(FS_OP_DELETE, file, NULL, 0);
        }
    }
    bin_icon(false);
    bin_done(true);

    return ERROR_SUCCESS;
}
