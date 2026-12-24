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
 * SHELL32 #61 RunFileDlg, which Windows 95 exports by ordinal only: the Run
 * box TASKMAN's File > Run Application opens. Its frame, controls, styles and
 * places are as on Windows 95 (Q80RISK run, "80R:" below); what it says is
 * this system's own, as the about box's is.
 */

#include "shell32.h"

#include "gui_gateway.h"
#include "libk.h"
#include "process.h"
#include "registry.h"
#include "thread.h"
#include "user32_internal.h"
#include "user_access.h"

#define RUN_CAPTION "Run"
/* MessageBoxA's type for the box a command that cannot start brings up: OK, the stop sign. */
#define RUN_NOT_FOUND_TYPE 0x0010U
#define RUN_TEXT                                                                                   \
    "Type the name of a program, a folder or a document, and it will be opened for you."
#define RUN_LABEL "&Open:"
#define RUN_BROWSE "&Browse..."

#define ID_ICON 12297U
#define ID_TEXT 12289U
#define ID_LABEL 12305U
#define ID_COMMAND 12298U
#define ID_BROWSE 12288U

/* The template's styles; the combo box takes its own from them (80R:18, 0x50010A42). */
#define RUN_STYLE 0x80C821C4U
#define RUN_EX_STYLE 0x00010501U
#define SS_ICON 0x0003U
#define WS_GROUP 0x00020000U
#define WS_TABSTOP 0x00010000U
#define RUN_COMBO 0x00210842U

/*
 * The icon's control has a number for its text, which Windows 95 gives as 0xFF
 * and the number's bytes, 160 reading as two characters (80R:13); its picture
 * is set after.
 */
#define RUN_ICON_TITLE "\xFF\xA0"
/* IDI_APPLICATION when the caller gives none: the box's own is Windows 95's. */
#define RUN_ICON "#32512"

#define CBN_SELCHANGE 1U
#define CBN_EDITCHANGE 5U
#define CB_SETEDITSEL 0x0142U
#define CB_ADDSTRING 0x0143U

/*
 * The flags, as Windows documents them: no Browse..., no command put in the
 * edit, the directory taken from the program's path, no "Open:" label
 * (PROVISIONAL: TASKMAN passes none, and what Windows 95 does with each was
 * not measured; a hidden control's place is not given to the others).
 */
#define RFF_NOBROWSE 0x0001U
#define RFF_NODEFAULT 0x0002U
#define RFF_CALCDIRECTORY 0x0004U
#define RFF_NOLABEL 0x0008U

#define COMMAND_SIZE 260U
/* A command as long as a call into the program can carry back (PROVISIONAL: a longer one is not
 * run). */
#define RUN_COMMAND_MAX PROCESS_CALL_USER_PAYLOAD
#define SW_SHOWNORMAL 1U
#define SHELL_STARTED_ABOVE 32U

/*
 * The commands run before, as Windows 95's shell keeps them: values "a" to
 * "z", each the command and \1, and MRUList their letters, the last run
 * first. The box makes the key as it comes up (80:91 has none, 80R:8 has it
 * empty after TASKMAN's box had been up); the values' form was not measured
 * (PROVISIONAL).
 */
#define RUN_MRU "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\RunMRU"
#define MRU_LIST "MRUList"
#define MRU_LETTERS 26U
/* What RunMRU's every value ends in: the two characters "\1" (Q92RUN 92R:12-14). */
#define MRU_END "\\1"
#define MRU_END_SIZE 2U

typedef struct RunContext
{
    uint32_t flags;
    char directory[COMMAND_SIZE];
    /* The call the box runs in, for the box a command that cannot start brings up. */
    GuiCall *call;
    uint32_t owner;
    /* A command could not start since the box came up: a cancel then leaves error 2. */
    bool failed;
} RunContext;

/* MRUList's letters, at most 26; empty when the key has none. */
static void mru_order(Registry *registry, uint32_t key, char *order, uint32_t size)
{
    RegistryValueView value;

    order[0] = '\0';
    if (registry_query(registry, key, MRU_LIST, &value) == RegistryOk &&
        value.type == REGISTRY_TYPE_SZ && value.data_length > 0 && value.data_length <= size) {
        memcpy(order, value.data, value.data_length);
        order[value.data_length - 1] = '\0';
    }
}

/* One remembered command, its \1 dropped; false when the letter holds none. */
static bool mru_entry(Registry *registry, uint32_t key, char letter, char *out, uint32_t size)
{
    RegistryValueView value;
    char name[2] = {letter, '\0'};

    if (registry_query(registry, key, name, &value) != RegistryOk ||
        value.type != REGISTRY_TYPE_SZ || value.data_length < 2 || value.data_length > size) {
        return false;
    }
    memcpy(out, value.data, value.data_length);
    out[value.data_length - 1] = '\0';

    uint32_t length = (uint32_t) strlen(out);

    if (length >= MRU_END_SIZE && memcmp(out + length - MRU_END_SIZE, MRU_END, MRU_END_SIZE) == 0) {
        out[length - MRU_END_SIZE] = '\0';
    }

    return true;
}

/* Whether @p letter is among MRUList's. */
static bool mru_has(const char *order, char letter)
{
    for (uint32_t index = 0; order[index] != '\0'; index++) {
        if (order[index] == letter) {
            return true;
        }
    }

    return false;
}

/*
 * The command run goes first: the letter that held it, or one never used, or
 * else the oldest, takes it.
 */
static void remember(const char *command)
{
    Registry *registry = registry_machine();
    uint32_t key;
    char order[MRU_LETTERS + 1];
    char kept[COMMAND_SIZE];
    char letter = 0;

    if (registry_open(registry, REGISTRY_CURRENT_USER, RUN_MRU, true, &key, NULL) != RegistryOk) {
        return;
    }
    mru_order(registry, key, order, sizeof(order));
    for (uint32_t index = 0; order[index] != '\0' && letter == 0; index++) {
        if (mru_entry(registry, key, order[index], kept, sizeof(kept)) &&
            libk_strcasecmp(kept, command) == 0) {
            letter = order[index];
        }
    }
    for (char free_letter = 'a'; letter == 0 && free_letter <= 'z'; free_letter++) {
        if (!mru_has(order, free_letter)) {
            letter = free_letter;
        }
    }
    if (letter == 0) {
        letter = order[strlen(order) - 1];
    }

    uint32_t length = (uint32_t) strlen(command);
    char value[COMMAND_SIZE + MRU_END_SIZE];
    char name[2] = {letter, '\0'};
    char reordered[MRU_LETTERS + 1];
    uint32_t count = 0;

    memcpy(value, command, length);
    memcpy(value + length, MRU_END, MRU_END_SIZE);
    value[length + MRU_END_SIZE] = '\0';
    (void) registry_set(registry, key, name, REGISTRY_TYPE_SZ, (const uint8_t *) value,
                        length + MRU_END_SIZE + 1);

    reordered[count++] = letter;
    for (uint32_t index = 0; order[index] != '\0' && count < MRU_LETTERS; index++) {
        if (order[index] != letter) {
            reordered[count++] = order[index];
        }
    }
    reordered[count] = '\0';
    (void) registry_set(registry, key, MRU_LIST, REGISTRY_TYPE_SZ, (const uint8_t *) reordered,
                        count + 1);
    registry_close(registry, key);
}

/* OK can run the command only while the command box holds one (80R:20, OK disabled). */
static void enable_ok(const GuiCall *call, uint32_t box)
{
    uint32_t length = 0;

    (void) user32_send(call, user32_dialog_item(box, ID_COMMAND), WM_GETTEXTLENGTH, 0, 0, &length);
    (void) user32_enable_window(call, user32_dialog_item(box, IDOK), length != 0);
}

/* The commands run before go in the list, and the last of them in the edit, selected. */
static void run_made(const GuiCall *call, uint32_t box, void *context)
{
    const RunContext *run = context;
    Registry *registry = registry_machine();
    uint32_t combo = user32_dialog_item(box, ID_COMMAND);
    uint32_t key;
    char order[MRU_LETTERS + 1];
    char command[COMMAND_SIZE];

    if (registry_open(registry, REGISTRY_CURRENT_USER, RUN_MRU, true, &key, NULL) == RegistryOk) {
        mru_order(registry, key, order, sizeof(order));
        for (uint32_t index = 0; order[index] != '\0'; index++) {
            if (mru_entry(registry, key, order[index], command, sizeof(command))) {
                (void) user32_send_with(call, combo, CB_ADDSTRING, 0, command,
                                        (uint32_t) strlen(command) + 1, NULL, NULL);
            }
        }
        if ((run->flags & RFF_NODEFAULT) == 0 && order[0] != '\0' &&
            mru_entry(registry, key, order[0], command, sizeof(command))) {
            (void) user32_send_with(call, combo, WM_SETTEXT, 0, command,
                                    (uint32_t) strlen(command) + 1, NULL, NULL);
            (void) user32_send(call, combo, CB_SETEDITSEL, 0, 0xFFFF0000U, NULL);
        }
        registry_close(registry, key);
    }
    if ((run->flags & RFF_NOBROWSE) != 0) {
        user32_show_or_hide(call, user32_dialog_item(box, ID_BROWSE), false);
    }
    if ((run->flags & RFF_NOLABEL) != 0) {
        user32_show_or_hide(call, user32_dialog_item(box, ID_LABEL), false);
    }
    enable_ok(call, box);
}

/* The command's program, quoted or up to its first space, and what follows it. */
static void split(const char *command, char *file, char *parameters, uint32_t size)
{
    const char *at = command;
    uint32_t length = 0;

    while (*at == ' ') {
        at++;
    }
    if (*at == '"') {
        at++;
        while (*at != '\0' && *at != '"' && length + 1 < size) {
            file[length++] = *at++;
        }
        if (*at == '"') {
            at++;
        }
    } else {
        while (*at != '\0' && *at != ' ' && length + 1 < size) {
            file[length++] = *at++;
        }
    }
    file[length] = '\0';
    while (*at == ' ') {
        at++;
    }
    memcpy(parameters, at, strlen(at) + 1);
}

/*
 * A command named with a path starts in that path's folder, unless the caller
 * names a folder and leaves RFF_CALCDIRECTORY out; one with no path starts
 * where the caller says, if it says (PROVISIONAL).
 */
static void directory_of(const RunContext *run, const char *file, char *out)
{
    const char *last = NULL;

    memcpy(out, run->directory, sizeof(run->directory));
    if (run->directory[0] != '\0' && (run->flags & RFF_CALCDIRECTORY) == 0) {
        return;
    }
    for (const char *at = file; *at != '\0'; at++) {
        if (*at == '\\') {
            last = at;
        }
    }
    if (last != NULL) {
        uint32_t length = (uint32_t) (last - file);

        /* A folder at a drive's root keeps its backslash. */
        if (length == 2 && file[1] == ':') {
            length++;
        }
        memcpy(out, file, length);
        out[length] = '\0';
    }
}

/*
 * OK runs the command as ShellExecuteA would, keeps it, and ends the box; a
 * command that cannot start is told so and kept out of RunMRU, the box
 * staying (Q92RUN). Browse... asks GetOpenFileNameA, whose box answers FALSE
 * here (COMDLG32's decision), so nothing changes. A change in the command
 * box enables OK or not.
 */
static bool run_command(const GuiCall *call, uint32_t box, uint32_t id, uint32_t code,
                        void *context)
{
    const RunContext *run = context;

    if (id == ID_COMMAND && (code == CBN_EDITCHANGE || code == CBN_SELCHANGE)) {
        enable_ok(call, box);
        return true;
    }
    if (id == ID_BROWSE) {
        return true;
    }
    if (id != IDOK) {
        return false;
    }

    static char text[COMMAND_SIZE];
    static char file[COMMAND_SIZE];
    static char parameters[COMMAND_SIZE];
    static char directory[COMMAND_SIZE];
    uint32_t combo = user32_dialog_item(box, ID_COMMAND);
    uint32_t address = 0;
    uint32_t length = 0;

    /* Its length first, then the text in a buffer one longer, as the combo box asks its edit. */
    memset(text, 0, sizeof(text));
    if (!user32_send(call, combo, WM_GETTEXTLENGTH, 0, 0, &length) || length == 0 ||
        length >= RUN_COMMAND_MAX ||
        !user32_send_with(call, combo, WM_GETTEXT, length + 1, text, length + 1, &address, NULL) ||
        address == 0 || !process_copy_in(text, (const void *) (uintptr_t) address, length + 1)) {
        return true;
    }
    text[length] = '\0';
    split(text, file, parameters, sizeof(file));
    directory_of(run, file, directory);

    const ShellExecution how = {.verb = "open",
                                .file = file,
                                .parameters = parameters,
                                .directory = directory,
                                .show = SW_SHOWNORMAL};

    if (shell32_execute(&how).instance > SHELL_STARTED_ABOVE) {
        remember(text);
        user32_box_end(box, IDOK);
        return true;
    }

    /*
     * A command that cannot start (92R:19-70): the box hidden, a box owned by
     * its owner and captioned with the file says so, then the box again with
     * the command in it; nothing is remembered.
     */
    static char
        message[COMMAND_SIZE + sizeof(SHELL32_NOT_FOUND_BEFORE) + sizeof(SHELL32_NOT_FOUND_AFTER)];
    RunContext *running = context;
    uint32_t at = sizeof(SHELL32_NOT_FOUND_BEFORE) - 1U;
    uint32_t file_length = (uint32_t) strlen(file);

    memcpy(message, SHELL32_NOT_FOUND_BEFORE, at);
    memcpy(message + at, file, file_length);
    memcpy(message + at + file_length, SHELL32_NOT_FOUND_AFTER, sizeof(SHELL32_NOT_FOUND_AFTER));
    running->failed = true;
    user32_hide_window(call, box);
    (void) user32_message_box(running->call, running->owner, message, file, RUN_NOT_FOUND_TYPE);
    if (user32_window(box) != NULL) {
        user32_show_window(call, box);
    }

    return true;
}

static const User32BoxHandler run_handler = {run_made, run_command, NULL, NULL};

/*
 * The box at the owner's client's corner, or the screen's with no owner: its
 * icon, what it is for, the command box, OK (disabled while the box is empty),
 * Cancel and Browse..., the focus in the command box's edit (80R:10-27, 54).
 * The title is the one asked for, "Run" when none is (80R:32). Cancelled, it
 * answers 0 and sets the last error to 0 (80R:31, 53, 75); a command run
 * answers 1 (PROVISIONAL).
 */
DWORD WINAPI sh32_RunFileDlg(DWORD hwndOwner, DWORD hIcon, const char *lpszDir,
                             const char *lpszTitle, const char *lpszDesc, DWORD uFlags)
{
    static RunContext run;
    static char title[COMMAND_SIZE];
    static char text[COMMAND_SIZE];
    GuiCall call;
    DWORD answer;

    memcpy(title, RUN_CAPTION, sizeof(RUN_CAPTION));
    memcpy(text, RUN_TEXT, sizeof(RUN_TEXT));
    run.flags = uFlags;
    run.directory[0] = '\0';
    if (lpszTitle != NULL && process_user_string(title, sizeof(title), lpszTitle) != UserAccessOk) {
        memcpy(title, RUN_CAPTION, sizeof(RUN_CAPTION));
    }
    if (lpszDesc != NULL && process_user_string(text, sizeof(text), lpszDesc) != UserAccessOk) {
        memcpy(text, RUN_TEXT, sizeof(RUN_TEXT));
    }
    if (lpszDir != NULL &&
        process_user_string(run.directory, sizeof(run.directory), lpszDir) != UserAccessOk) {
        run.directory[0] = '\0';
    }

    gui_gateway_enter(&call, GuiOpMessageBox);

    /* The box, in dialog units of MS Sans Serif 8. */
    const User32BoxItem items[] = {
        {"STATIC", ID_ICON, 7, 11, 18, 20, SS_ICON, RUN_ICON_TITLE, 0},
        {"STATIC", ID_TEXT, 36, 11, 182, 18, WS_GROUP, text, 0},
        {"STATIC", ID_LABEL, 7, 39, 24, 10, WS_GROUP, RUN_LABEL, 0},
        {"COMBOBOX", ID_COMMAND, 36, 37, 183, 100, RUN_COMBO, "", 0},
        {"BUTTON", IDOK, 62, 63, 50, 14, WS_TABSTOP | BS_DEFPUSHBUTTON, "OK", 0},
        {"BUTTON", IDCANCEL, 116, 63, 50, 14, WS_TABSTOP, "Cancel", 0},
        {"BUTTON", ID_BROWSE, 170, 63, 50, 14, WS_TABSTOP, RUN_BROWSE, 0},
    };
    User32Box layout = {
        .caption = title,
        .x = 0,
        .y = 0,
        .cx = 227,
        .cy = 85,
        .style = RUN_STYLE,
        .ex_style = RUN_EX_STYLE,
        .items = items,
        .count = (uint32_t) (sizeof(items) / sizeof(items[0])),
        .icon_item = 0,
        .icon = hIcon != 0 ? hIcon : user32_static_icon(&call, 0, RUN_ICON),
        .default_id = IDOK,
        .focus_id = ID_COMMAND,
        .handler = &run_handler,
        .context = &run,
    };

    run.call = &call;
    run.owner = hwndOwner;
    run.failed = false;
    answer = user32_system_box(&call, hwndOwner, &layout);

    gui_gateway_leave(&call);

    /* It answers 0 either way; a cancel after a command that could not start leaves error 2. */
    thread_set_last_error(answer != IDOK && run.failed ? ERROR_FILE_NOT_FOUND : 0);

    return 0;
}
