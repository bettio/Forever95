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
 * ShellExecuteExA, and ShellExecuteA, which goes through it (ADR-664). What a
 * request's flags say of its file, its list, its verb and its class is settled
 * here; shell32_execute starts or opens what comes of it. Q113EXEC and
 * Q113EXPL measured the rules; what they did not ask is PROVISIONAL.
 */

#include "shell32.h"

#include "file_path.h"
#include "format_message.h"
#include "gui_gateway.h"
#include "idlist.h"
#include "kernel32.h"
#include "libk.h"
#include "load_set.h"
#include "process.h"
#include "process_env.h"
#include "thread.h"
#include "user32.h"
#include "user32_internal.h"
#include "user_access.h"

/* fMask's flags that change anything here. */
#define SEE_MASK_CLASSNAME 0x00000001U
#define SEE_MASK_CLASSKEY 0x00000003U
#define SEE_MASK_IDLIST 0x00000004U
#define SEE_MASK_INVOKEIDLIST 0x0000000CU
#define SEE_MASK_NOCLOSEPROCESS 0x00000040U
#define SEE_MASK_FLAG_DDEWAIT 0x00000100U
#define SEE_MASK_DOENVSUBST 0x00000200U
#define SEE_MASK_FLAG_NO_UI 0x00000400U
/*
 * Not in the SDK: a file is started without asking its item's menu. It is how
 * ShellExecuteA starts one (PROVISIONAL).
 */
#define SEE_MASK_NO_MENU 0x00001000U

/* What a request of the wrong size answers. */
#define WRONG_SIZE 5U
/* What a verb an item's menu did answers. */
#define MENU_DID 42U
/* The answers up to this one are failures. */
#define INSTANCE_FAILED 32U

#define MB_ICONHAND 0x00000010U

#define LIST_MAX 1024U
#define MESSAGE_MAX 768U

/* SHELLEXECUTEINFOA, its pointers as addresses. */
typedef struct
{
    DWORD cbSize;
    DWORD fMask;
    DWORD hwnd;
    DWORD lpVerb;
    DWORD lpFile;
    DWORD lpParameters;
    DWORD lpDirectory;
    LONG nShow;
    DWORD hInstApp;
    DWORD lpIDList;
    DWORD lpClass;
    DWORD hkeyClass;
    DWORD dwHotKey;
    DWORD hIcon;
    DWORD hProcess;
} SHELLEXECUTEINFOA;

_Static_assert(sizeof(SHELLEXECUTEINFOA) == 0x3C, "the size a program's cbSize has");

/* One request's texts, in memory of its own: a look at a drive waits (ADR-200). */
typedef struct
{
    char verb[SHELL32_VERB_MAX];
    char class_name[SHELL32_CLASS_MAX];
    char file[FILE_PATH_MAX];
    char parameters[PROCESS_COMMAND_LINE_SIZE];
    char directory[FILE_PATH_MAX];
    char expanded[FILE_PATH_MAX];
    uint8_t list[LIST_MAX];
    char message[MESSAGE_MAX];
} RequestTexts;

/* A text the program gives, empty for NULL; false for one too long or that cannot be read. */
static bool take_text(char *out, size_t size, DWORD address)
{
    return address == 0 ||
           process_user_string(out, size, (const char *) (uintptr_t) address) == UserAccessOk;
}

/* A path with its environment names replaced, or as it was when the whole does not fit. */
static void substitute(char path[FILE_PATH_MAX], char room[FILE_PATH_MAX])
{
    if (kernel32_expand_environment(path, room, FILE_PATH_MAX) <= FILE_PATH_MAX) {
        memcpy(path, room, strlen(room) + 1);
    }
}

static bool names_file(const char *text)
{
    for (; *text != '\0'; text++) {
        if (text[0] == '%' && text[1] == '1') {
            return true;
        }
    }

    return false;
}

/* @p text after what @p out holds, @p file for each %1 in it; what does not fit is left out. */
static void put_text(char *out, size_t size, const char *text, const char *file)
{
    size_t length = strlen(out);

    while (*text != '\0') {
        const char *piece = text;
        size_t adding = 1;

        if (text[0] == '%' && text[1] == '1') {
            piece = file;
            adding = strlen(file);
            text++;
        }
        if (length + adding >= size) {
            break;
        }
        memcpy(out + length, piece, adding);
        length += adding;
        text++;
    }
    out[length] = '\0';
}

/*
 * What the box says of an error: words of its own for some, %1 the file, and
 * the system's for the others, after the file when they do not name it
 * (PROVISIONAL).
 */
static void put_message(char *out, size_t size, DWORD error, const char *file)
{
    static const struct
    {
        DWORD error;
        const char *text;
    } own_words[] = {
        {ERROR_FILE_NOT_FOUND, SHELL32_NOT_FOUND_BEFORE "%1" SHELL32_NOT_FOUND_AFTER},
        {ERROR_PATH_NOT_FOUND, "%1\nThere is no such folder.\n\nCheck how it is spelt."},
        {ERROR_ACCESS_DENIED, "This file, folder or device may not be opened."},
        {ERROR_NOT_ENOUGH_MEMORY,
         "Too little memory is left for this program. Close another one, then start it again."},
        {ERROR_BAD_FORMAT, "This is no program that can run here: its format is not a known one."},
        {ERROR_SHARING_VIOLATION, "This file is in use by another program."},
        {ERROR_NO_ASSOCIATION, "No program is set up to do this with files of this kind."},
    };
    const char *text = format_message_system(error);

    out[0] = '\0';
    for (uint32_t index = 0; index < sizeof(own_words) / sizeof(own_words[0]); index++) {
        if (own_words[index].error == error) {
            put_text(out, size, own_words[index].text, file);
            return;
        }
    }
    if (text == NULL || !names_file(text)) {
        put_text(out, size, "%1\n\n", file);
    }
    if (text != NULL) {
        put_text(out, size, text, file);
    }
}

/*
 * The box a failure shows unless the request says none: over the request's
 * window, which comes to the front first, with the file as it was given for
 * its title (PROVISIONAL). A library that is not there has had the loader's.
 */
static void tell_failure(RequestTexts *texts, const SHELLEXECUTEINFOA *info, DWORD error)
{
    GuiCall call;

    if ((info->fMask & SEE_MASK_FLAG_NO_UI) != 0 || error == ERROR_DLL_NOT_FOUND) {
        return;
    }
    if (info->lpFile != 0 && !take_text(texts->file, sizeof(texts->file), info->lpFile)) {
        texts->file[0] = '\0';
    }
    put_message(texts->message, sizeof(texts->message), error, texts->file);
    if (info->hwnd != 0) {
        (void) u32_SetForegroundWindow(info->hwnd);
    }
    gui_gateway_enter(&call, GuiOpMessageBox);
    (void) user32_message_box(&call, info->hwnd, texts->message, texts->file, MB_ICONHAND);
    gui_gateway_leave(&call);
}

/*
 * A list in a file's place. An item's menu does the verb on what it names;
 * without the menu the class for folders opens it, whatever it is: a folder
 * opens, and a program's list answers the same with nothing started
 * (Q113EXPL program, folder). My Computer and the Recycle Bin are the
 * shell's to show.
 */
static ShellExecuted execute_list(RequestTexts *texts, DWORD pidl, bool menu, ShellExecution *how)
{
    uint32_t size = shell32_read_list(pidl, texts->list, sizeof(texts->list));
    const Shell32OwnItem *own = NULL;

    if (size == IDLIST_COMPUTER_SIZE + IDLIST_TERMINATOR_SIZE) {
        for (uint32_t index = 0; (own = shell32_own_item(index)) != NULL; index++) {
            if (memcmp(own->item, texts->list, IDLIST_COMPUTER_SIZE) == 0) {
                return shell32_open_place(own->place, how);
            }
        }
    }
    if (size == 0 || !shell32_path_of(texts->list, size, texts->file)) {
        return shell32_failed(ERROR_FILE_NOT_FOUND);
    }
    if (!menu && idlist_place(texts->list) == IdListFile) {
        return shell32_folder_opened();
    }

    return shell32_execute(how);
}

/*
 * One request. Its item's menu does the verb when the request says so, or
 * when it names no verb and asks for nothing the menu could not give: a
 * process handle or a wait. The menu's own first verb is the class's, and it
 * hands out no handle. Otherwise the class's command does it, "open" for no
 * verb, while an empty verb is one no class has (Q113EXEC empty_verb).
 */
static ShellExecuted execute_request(RequestTexts *texts, SHELLEXECUTEINFOA *info)
{
    uint32_t mask = info->fMask;
    uint32_t class_kind = mask & SEE_MASK_CLASSKEY;
    ShellExecution how = {.file = texts->file,
                          .parameters = texts->parameters,
                          .directory = texts->directory,
                          .show = (uint32_t) info->nShow};

    if (!take_text(texts->file, sizeof(texts->file), info->lpFile) ||
        !take_text(texts->parameters, sizeof(texts->parameters), info->lpParameters) ||
        !take_text(texts->directory, sizeof(texts->directory), info->lpDirectory)) {
        return shell32_failed(ERROR_FILE_NOT_FOUND);
    }
    if (!take_text(texts->verb, sizeof(texts->verb), info->lpVerb) ||
        (class_kind == SEE_MASK_CLASSNAME &&
         !take_text(texts->class_name, sizeof(texts->class_name), info->lpClass))) {
        return shell32_failed(ERROR_NO_ASSOCIATION);
    }
    if ((mask & SEE_MASK_DOENVSUBST) != 0) {
        substitute(texts->file, texts->expanded);
        substitute(texts->directory, texts->expanded);
    }

    bool has_file = texts->file[0] != '\0';
    bool asks_menu = (mask & SEE_MASK_INVOKEIDLIST) == SEE_MASK_INVOKEIDLIST;
    bool by_list =
        info->lpIDList != 0 && (asks_menu || (!has_file && (mask & SEE_MASK_IDLIST) != 0));

    if (!asks_menu && class_kind == SEE_MASK_CLASSNAME && info->lpClass != 0) {
        how.class_name = texts->class_name;
    } else if (!asks_menu && class_kind == SEE_MASK_CLASSKEY) {
        how.class_key = info->hkeyClass;
    }

    bool plain = texts->verb[0] == '\0' && how.class_name == NULL && how.class_key == 0 &&
                 (mask & (SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_DDEWAIT | SEE_MASK_NO_MENU)) == 0;
    bool menu = by_list ? asks_menu : has_file && (asks_menu || plain);

    if (menu) {
        how.verb = texts->verb[0] != '\0' ? texts->verb : NULL;
    } else {
        how.verb = info->lpVerb != 0 ? texts->verb : "open";
        how.process = (mask & SEE_MASK_NOCLOSEPROCESS) != 0 ? &info->hProcess : NULL;
    }

    ShellExecuted executed =
        by_list ? execute_list(texts, info->lpIDList, menu, &how) : shell32_execute(&how);

    if (menu && executed.instance > INSTANCE_FAILED) {
        executed.instance = MENU_DID;
    }
    /* Every item's menu has it on Windows 95 (STAND-IN until the shell has its Properties). */
    if (menu && executed.error == ERROR_NO_ASSOCIATION &&
        libk_strcasecmp(texts->verb, "properties") == 0) {
        process_log_stub("SHELL32!ShellExecuteExA(properties)");
    }

    return executed;
}

static ShellExecuted execute_info(SHELLEXECUTEINFOA *info)
{
    LoadSet *set;
    void *room = NULL;

    if (load_set_begin(&set, sizeof(RequestTexts), &room) != ERROR_SUCCESS) {
        return shell32_failed(ERROR_NOT_ENOUGH_MEMORY);
    }

    ShellExecuted executed = execute_request(room, info);

    if (executed.instance <= INSTANCE_FAILED) {
        tell_failure(room, info, executed.error);
    }
    load_set_end(set);

    return executed;
}

/*
 * The answer says whether it worked; hInstApp says how, as ShellExecuteA does,
 * and hProcess is the program's handle when the request asked for one, else
 * NULL. The last error is the failure's, 0 after a program. A request of
 * another size is refused with nothing else read or written (Q113EXEC
 * size_38), and a list its item's menu took keeps its hProcess (PROVISIONAL).
 */
BOOL WINAPI sh32_ShellExecuteExA(void *lpExecInfo)
{
    SHELLEXECUTEINFOA *program = lpExecInfo;
    SHELLEXECUTEINFOA info;
    DWORD instance = WRONG_SIZE;

    if (!process_copy_in(&info.cbSize, &program->cbSize, sizeof(info.cbSize)) ||
        (info.cbSize == sizeof(info) && !process_copy_in(&info, program, sizeof(info)))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }
    if (info.cbSize != sizeof(info)) {
        (void) process_copy_out(&program->hInstApp, &instance, sizeof(instance));
        thread_set_last_error(ERROR_ACCESS_DENIED);
        return FALSE;
    }

    bool keeps_process =
        (info.fMask & SEE_MASK_INVOKEIDLIST) == SEE_MASK_INVOKEIDLIST && info.lpIDList != 0;

    info.hProcess = 0;

    ShellExecuted executed = execute_info(&info);

    (void) process_copy_out(&program->hInstApp, &executed.instance, sizeof(executed.instance));
    if (!keeps_process) {
        (void) process_copy_out(&program->hProcess, &info.hProcess, sizeof(info.hProcess));
    }
    thread_set_last_error(executed.error);

    return executed.instance > INSTANCE_FAILED;
}

/*
 * The same request with no box and no item's menu (PROVISIONAL): the answer is
 * hInstApp, and the last error says the same, 0 after a program (Q79SHEX).
 */
DWORD WINAPI sh32_ShellExecuteA(DWORD hwnd, const char *lpOperation, const char *lpFile,
                                const char *lpParameters, const char *lpDirectory, LONG nShowCmd)
{
    SHELLEXECUTEINFOA info = {
        .cbSize = sizeof(info),
        .fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NO_MENU,
        .hwnd = hwnd,
        .lpVerb = (DWORD) (uintptr_t) lpOperation,
        .lpFile = (DWORD) (uintptr_t) lpFile,
        .lpParameters = (DWORD) (uintptr_t) lpParameters,
        .lpDirectory = (DWORD) (uintptr_t) lpDirectory,
        .nShow = nShowCmd,
    };
    ShellExecuted executed = execute_info(&info);

    thread_set_last_error(executed.error);

    return executed.instance;
}
