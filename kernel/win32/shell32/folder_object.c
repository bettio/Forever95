/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* STYLE EXCEPTION: entry points keep the Windows spelling of the API they
 * implement, so the export table and the implementation read alike.
 */

/*
 * The shell's folders as objects a program reads (ADR-663): IShellFolder, and
 * the IEnumIDList a folder gives of what it holds, as Q113FOLD, Q113PARS and
 * Q113LIST measured them; what no probe asked is PROVISIONAL.
 *
 * An object is a block of the program's process heap, which its last Release
 * frees. Its first word is the address of its methods' table, in SHELL32's
 * image, and they enter the kernel here (0xF0D0, 0xF0D1). A folder is the item
 * list that names it from the desktop, and everything else is read from that.
 * The block is the program's memory: each call reads it anew and checks it.
 */

#include "shell32.h"

#include "codepage.h"
#include "file.h"
#include "handles.h"
#include "idlist.h"
#include "kernel32.h"
#include "libk.h"
#include "process.h"
#include "shell32_code.h"
#include "thread.h"

#define S_OK 0x00000000U
#define S_FALSE 0x00000001U
#define E_NOTIMPL 0x80004001U
#define E_NOINTERFACE 0x80004002U
#define E_FAIL 0x80004005U
#define E_OUTOFMEMORY 0x8007000EU
#define E_INVALIDARG 0x80070057U
/* A Win32 error as an HRESULT. */
#define HRESULT_WIN32 0x80070000U

/* Every interface here is {xxxxxxxx-0000-0000-C000-000000000046}, told by its first word. */
#define IID_UNKNOWN 0x00000000U
#define IID_SHELL_FOLDER 0x000214E6U
#define IID_ENUM_ID_LIST 0x000214F2U

/* EnumObjects' flags: what is listed. */
#define SHCONTF_FOLDERS 0x20U
#define SHCONTF_NONFOLDERS 0x40U
#define SHCONTF_INCLUDEHIDDEN 0x80U

/* GetDisplayNameOf's: as a name inside the folder, and one ParseDisplayName reads back. */
#define SHGDN_INFOLDER 0x0001U
#define SHGDN_FORPARSING 0x8000U

/* A STRRET's kinds: an offset into the item, or the text itself. */
#define STRRET_OFFSET 1U
#define STRRET_CSTR 2U

/* SHGetDataFromIDListA's format that is built: a WIN32_FIND_DATAA. */
#define SHGDFIL_FINDDATA 1

/* What GetAttributesOf answers of the desktop itself, and looks up only where asked. */
#define ATTRIBUTES_DESKTOP 0xF0000050U
#define SFGAO_VALIDATE 0x01000000U

#define CSIDL_DESKTOPDIRECTORY 0x10U

/* The longest list read from a program: a path's worth of items. */
#define LIST_MAX 1024U

/* The longest item, a file's with both its names, and a terminator. */
#define ITEM_MAX 320U
_Static_assert(ITEM_MAX >=
                   IDLIST_ITEM_HEADER + FS_NAME_SIZE + FS_ALIAS_SIZE + 2U + IDLIST_TERMINATOR_SIZE,
               "a search's longest names fit an item");

#define ARGUMENTS_MAX 7U
#define DRIVE_LETTERS 26U

/* What every object begins with. */
typedef struct
{
    uint32_t table;
    uint32_t references;
} ObjectHead;

typedef struct
{
    ObjectHead head;
    /* The size of the list that names it, whose bytes come next. */
    uint32_t list_size;
} FolderObject;

/* What a list gives next: the desktop's own items come before its files. */
typedef enum
{
    ListOwnItems,
    ListDrives,
    ListFiles
} list_stage_t;

typedef struct
{
    ObjectHead head;
    uint32_t flags;
    uint32_t stage;
    uint32_t next;
    /* The search through the folder, a handle of the program's, or WIN32_HANDLE_NONE. */
    uint32_t search;
    /* Whether the entry below is still to be looked at: the search's first, found with it. */
    uint32_t pending;
    /* Whether the desktop's own folder lies in this one, whose list leaves it out. */
    uint32_t holds_desktop;
    FsFindEntry entry;
} ListObject;

#define METHOD_NUMBER(name, arguments) Folder##name,
enum
{
    SHELL32_FOLDER_METHODS(METHOD_NUMBER) FolderMethodCount
};
#undef METHOD_NUMBER

#define METHOD_NUMBER(name, arguments) List##name,
enum
{
    SHELL32_LIST_METHODS(METHOD_NUMBER) ListMethodCount
};
#undef METHOD_NUMBER

_Static_assert(FolderMethodCount == SHELL32_CODE_FOLDER_METHOD_COUNT,
               "every folder's method has its stub");
_Static_assert(ListMethodCount == SHELL32_CODE_LIST_METHOD_COUNT,
               "every list's method has its stub");

static bool get(uint32_t address, void *out, uint32_t size)
{
    return process_copy_in(out, (const void *) (uintptr_t) address, size);
}

static bool put(uint32_t address, const void *bytes, uint32_t size)
{
    return process_copy_out((void *) (uintptr_t) address, bytes, size);
}

static bool put_word(uint32_t address, uint32_t word)
{
    return put(address, &word, sizeof(word));
}

static uint32_t item_size(const uint8_t *item)
{
    return (uint32_t) item[0] | (uint32_t) item[1] << 8;
}

/* What is not built answers a failure, and the log names it once a process (ADR-251). */
static uint32_t not_built(uint32_t method, const char *name, uint32_t answer)
{
    ProcessShell *shell = process_shell(process_current());

    if ((shell->stubs_called & (1U << method)) == 0) {
        shell->stubs_called |= 1U << method;
        process_log_stub(name);
    }

    return answer;
}

/* An interface asked for: its first word, or false for one of another family. */
static bool read_iid(uint32_t address, uint32_t *id_out)
{
    static const uint8_t rest[12] = {0x00, 0x00, 0x00, 0x00, 0xC0, 0x00,
                                     0x00, 0x00, 0x00, 0x00, 0x00, 0x46};
    uint8_t iid[16];

    if (!get(address, iid, sizeof(iid)) || memcmp(iid + 4, rest, sizeof(rest)) != 0) {
        return false;
    }
    memcpy(id_out, iid, sizeof(*id_out));

    return true;
}

static bool read_head(uint32_t object, uint32_t table, ObjectHead *head)
{
    return get(object, head, sizeof(*head)) && head->table == shell32_code_address(table);
}

static uint32_t add_reference(uint32_t object, uint32_t table)
{
    ObjectHead head;

    if (!read_head(object, table, &head)) {
        return 0;
    }
    head.references++;
    (void) put(object, &head, sizeof(head));

    return head.references;
}

/* The desktop's folder stays, whatever its count; any other object goes with its last reference. */
static uint32_t release(uint32_t object, uint32_t table)
{
    ObjectHead head;
    ListObject list;

    if (!read_head(object, table, &head) || head.references == 0) {
        return 0;
    }
    head.references--;
    (void) put(object, &head, sizeof(head));
    if (head.references != 0 || object == process_shell(process_current())->desktop) {
        return head.references;
    }
    if (table == SHELL32_CODE_LIST_TABLE && get(object, &list, sizeof(list)) &&
        list.search != WIN32_HANDLE_NONE) {
        (void) k32_FindClose(list.search);
    }
    shell32_malloc_free(object);

    return 0;
}

/* An object is its IUnknown and its one interface; the place is NULL for any other. */
static uint32_t query(uint32_t object, uint32_t table, uint32_t interface, uint32_t riid,
                      uint32_t ppv)
{
    uint32_t asked;
    bool found = read_iid(riid, &asked) && (asked == IID_UNKNOWN || asked == interface);

    if (!put_word(ppv, found ? object : 0)) {
        return E_INVALIDARG;
    }
    if (!found) {
        return E_NOINTERFACE;
    }

    return add_reference(object, table) != 0 ? S_OK : E_INVALIDARG;
}

/* A block of the program's holding both parts, one after the other; 0 when none can be had. */
static uint32_t new_object(const void *head, uint32_t head_size, const void *rest,
                           uint32_t rest_size)
{
    uint32_t object = shell32_malloc_alloc(head_size + rest_size);

    if (object != 0 &&
        (!put(object, head, head_size) || !put(object + head_size, rest, rest_size))) {
        shell32_malloc_free(object);
        return 0;
    }

    return object;
}

static uint32_t new_folder(const uint8_t *list, uint32_t size)
{
    const FolderObject folder = {
        .head = {.table = shell32_code_address(SHELL32_CODE_FOLDER_TABLE), .references = 1},
        .list_size = size,
    };

    return new_object(&folder, sizeof(folder), list, size);
}

/* The list that names a folder, from the desktop; its size, 0 when it is no folder of ours. */
static uint32_t folder_list(uint32_t object, uint8_t list[LIST_MAX])
{
    FolderObject folder;

    if (!get(object, &folder, sizeof(folder)) ||
        folder.head.table != shell32_code_address(SHELL32_CODE_FOLDER_TABLE) ||
        folder.list_size > LIST_MAX || !get(object + sizeof(folder), list, folder.list_size) ||
        idlist_size(list, folder.list_size, NULL) != folder.list_size) {
        return 0;
    }

    return folder.list_size;
}

/*
 * What a folder is, IdListOther when it is none of ours, and, where @p path is
 * given, its path: the desktop's folder's for the desktop, empty for My
 * Computer. Kept out of line, so that its list is off the stack before a
 * search begins.
 */
__attribute__((noinline)) static idlist_place_t folder_place(uint32_t object, char *path)
{
    uint8_t list[LIST_MAX];
    uint32_t size = folder_list(object, list);

    if (path != NULL && (size == 0 || !shell32_path_of(list, size, path))) {
        path[0] = '\0';
    }

    return size != 0 ? idlist_place(list) : IdListOther;
}

/*
 * A list the program gives a folder's method, after the folder's own: what it
 * names, from the desktop. False when either cannot be read.
 */
static bool join(uint32_t object, uint32_t pidl, uint8_t list[LIST_MAX], uint32_t *given_out,
                 uint32_t *size_out)
{
    uint32_t size = folder_list(object, list);

    if (size == 0 || pidl == 0) {
        return false;
    }

    uint32_t at = size - IDLIST_TERMINATOR_SIZE;
    uint32_t added = shell32_read_list(pidl, list + at, LIST_MAX - at);

    *given_out = at;
    *size_out = at + added;

    return added != 0;
}

/* The shell's own item a list begins with, or NULL. */
static const Shell32OwnItem *own_item_of(const uint8_t *list)
{
    for (uint32_t index = 0;; index++) {
        const Shell32OwnItem *own = shell32_own_item(index);

        if (own == NULL || (item_size(list) == IDLIST_COMPUTER_SIZE &&
                            memcmp(own->item, list, IDLIST_COMPUTER_SIZE) == 0)) {
            return own;
        }
    }
}

/* ---- What a folder holds ---- */

/*
 * Whether the desktop's folder lies in the one at @p path, or, with a name, is
 * the one of that name in it.
 */
static bool desktop_lies_in(const char *path, const char *name)
{
    char desktop[FILE_PATH_MAX];
    size_t end;

    if (!shell32_special_path(CSIDL_DESKTOPDIRECTORY, desktop)) {
        return false;
    }
    end = strlen(desktop);
    while (end > 0 && desktop[end - 1] != '\\') {
        end--;
    }
    if (name != NULL) {
        return libk_strcasecmp(desktop + end, name) == 0;
    }
    if (end > 3) {
        end--;
    }
    desktop[end] = '\0';

    return libk_strcasecmp(desktop, path) == 0;
}

/*
 * EnumObjects: files and folders in their directory's order. A search that
 * finds nothing at all is an empty folder, and any other failure the answer
 * (PROVISIONAL). The desktop lists its own items even where its folder is not
 * on the drive, as in a machine started without Windows's folders, where
 * Windows 95's fails.
 */
static uint32_t folder_enum(uint32_t object, uint32_t flags, uint32_t ppenum)
{
    char pattern[FILE_PATH_MAX];
    idlist_place_t place = folder_place(object, pattern);
    size_t length = strlen(pattern);
    DWORD error = ERROR_SUCCESS;
    ListObject list = {
        .head = {.table = shell32_code_address(SHELL32_CODE_LIST_TABLE), .references = 1},
        .flags = flags,
        .stage = place == IdListDesktop    ? ListOwnItems
                 : place == IdListComputer ? ListDrives
                                           : ListFiles,
        .search = WIN32_HANDLE_NONE,
    };

    if (!put_word(ppenum, 0) || place == IdListOther) {
        return E_INVALIDARG;
    }
    if (place != IdListComputer) {
        list.holds_desktop = place != IdListDesktop && desktop_lies_in(pattern, NULL);
        if (length != 0 && pattern[length - 1] == '\\') {
            length--;
        }
        if (length + sizeof("\\*.*") > sizeof(pattern)) {
            error = ERROR_FILENAME_EXCED_RANGE;
        } else {
            memcpy(pattern + length, "\\*.*", sizeof("\\*.*"));
            error = kernel32_search_first(pattern, &list.entry, &list.search);
        }
        list.pending = error == ERROR_SUCCESS;
    }
    if (error != ERROR_SUCCESS && place != IdListDesktop) {
        thread_set_last_error(error);
        if (error != ERROR_FILE_NOT_FOUND && error != ERROR_NO_MORE_FILES) {
            return HRESULT_WIN32 | error;
        }
    }

    uint32_t made = new_object(&list, sizeof(list), NULL, 0);

    if (made == 0 || !put_word(ppenum, made)) {
        if (list.search != WIN32_HANDLE_NONE) {
            (void) k32_FindClose(list.search);
        }
        shell32_malloc_free(made);
        return made == 0 ? E_OUTOFMEMORY : E_INVALIDARG;
    }

    return S_OK;
}

/* The search's next entry, read into the list; at its end, its error is the last one. */
static bool next_entry(ListObject *list)
{
    if (list->pending != 0) {
        list->pending = 0;
        return true;
    }
    if (list->search == WIN32_HANDLE_NONE) {
        return false;
    }

    DWORD error = kernel32_search_next(list->search, &list->entry);

    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
    }

    return error == ERROR_SUCCESS;
}

/*
 * Hidden ones only where they are asked for, and only with them the desktop's
 * own folder in the one it lies in (PROVISIONAL): C:\WINDOWS lists no Desktop.
 */
static bool is_listed(const ListObject *list)
{
    const FsFindEntry *entry = &list->entry;
    bool folder = (entry->attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;

    if (strcmp(entry->name, ".") == 0 || strcmp(entry->name, "..") == 0 ||
        (list->flags & (folder ? SHCONTF_FOLDERS : SHCONTF_NONFOLDERS)) == 0) {
        return false;
    }
    if ((list->flags & SHCONTF_INCLUDEHIDDEN) != 0) {
        return true;
    }

    return (entry->attributes & FILE_ATTRIBUTE_HIDDEN) == 0 &&
           !(folder && list->holds_desktop != 0 && desktop_lies_in(NULL, entry->name));
}

/* The next item, with no terminator; its size, 0 at the end. */
static uint32_t next_item(ListObject *list, uint8_t *out, uint32_t capacity)
{
    if (list->stage == ListOwnItems) {
        const Shell32OwnItem *own = shell32_own_item(list->next);

        if (own != NULL && (list->flags & SHCONTF_FOLDERS) != 0) {
            list->next++;
            memcpy(out, own->item, IDLIST_COMPUTER_SIZE);
            return IDLIST_COMPUTER_SIZE;
        }
        list->stage = ListFiles;
    }
    if (list->stage == ListDrives) {
        /* The drives come whatever the flags say (Q113FOLD, files). */
        DWORD drives = k32_GetLogicalDrives();

        while (list->next < DRIVE_LETTERS) {
            uint32_t letter = list->next++;

            if ((drives & (1U << letter)) != 0) {
                shell32_drive_item((char) ('A' + letter), out);
                return IDLIST_DRIVE_SIZE;
            }
        }
        /* Past the last drive the last error is 0 (Q113FOLD, name). */
        thread_set_last_error(ERROR_SUCCESS);
        return 0;
    }
    while (next_entry(list)) {
        if (is_listed(list)) {
            return shell32_entry_item(&list->entry, out, capacity);
        }
    }

    return 0;
}

/*
 * Next gives one item, whatever number is asked for, none included, and at
 * the end S_FALSE with NULL and a count of 0; the count may be left out.
 */
static uint32_t list_next(uint32_t object, uint32_t rgelt, uint32_t fetched)
{
    ListObject list;
    uint8_t item[ITEM_MAX];
    uint32_t given = 0;

    if (!get(object, &list, sizeof(list)) ||
        list.head.table != shell32_code_address(SHELL32_CODE_LIST_TABLE)) {
        return E_INVALIDARG;
    }

    uint32_t size = next_item(&list, item, sizeof(item) - IDLIST_TERMINATOR_SIZE);

    /* Another of the program's threads can have changed its count while the search waited. */
    (void) put(object + sizeof(list.head), &list.flags, sizeof(list) - sizeof(list.head));
    if (size != 0) {
        item[size] = 0;
        item[size + 1] = 0;
        given = shell32_give_list(item, size + IDLIST_TERMINATOR_SIZE);
    }
    if (!put_word(rgelt, given) || (fetched != 0 && !put_word(fetched, given != 0 ? 1 : 0))) {
        shell32_malloc_free(given);
        return E_INVALIDARG;
    }
    if (size == 0) {
        return S_FALSE;
    }

    return given != 0 ? S_OK : E_OUTOFMEMORY;
}

/* ---- What a folder says of its items ---- */

/* A path's last name. */
static const char *last_name(const char *path)
{
    const char *name = path;

    for (; *path != '\0'; path++) {
        if (*path == '\\') {
            name = path + 1;
        }
    }

    return name;
}

/*
 * What a file or a folder has beside @p attributes, ATTRIBUTES_FILE or
 * ATTRIBUTES_FOLDER: looked up only where it is asked for (PROVISIONAL).
 */
static uint32_t entry_attributes(const char *path, uint32_t attributes, uint32_t asked)
{
    if (attributes == ATTRIBUTES_FOLDER) {
        bool holds = (asked & SFGAO_HASSUBFOLDER) != 0 && shell32_holds_folders(path);

        return attributes | (holds ? SFGAO_HASSUBFOLDER : 0);
    }

    bool link = (asked & SFGAO_LINK) != 0 && shell32_is_link(last_name(path));

    return attributes | (link ? SFGAO_LINK : 0);
}

/*
 * What one list names: its attributes, and for a file or a folder its path,
 * empty for anything else. Kept out of line, as folder_place.
 */
__attribute__((noinline)) static bool
item_target(uint32_t object, uint32_t pidl, char path[FILE_PATH_MAX], uint32_t *attributes_out)
{
    uint8_t list[LIST_MAX];
    uint32_t at;
    uint32_t size;

    path[0] = '\0';
    if (!join(object, pidl, list, &at, &size)) {
        return false;
    }
    if (at == 0) {
        const Shell32OwnItem *own = own_item_of(list);

        if (own != NULL || item_size(list) == 0) {
            *attributes_out = own != NULL ? own->attributes : ATTRIBUTES_DESKTOP;
            return true;
        }
    }
    switch (idlist_place(list)) {
    case IdListDrive:
        *attributes_out = ATTRIBUTES_DRIVE;
        return true;
    case IdListFolder:
        *attributes_out = ATTRIBUTES_FOLDER;
        break;
    case IdListFile:
        *attributes_out = ATTRIBUTES_FILE;
        break;
    default:
        return false;
    }

    return shell32_path_of(list, size, path);
}

/* The attributes of what one list names; S_OK, or why there are none. */
static uint32_t item_attributes(uint32_t object, uint32_t pidl, uint32_t asked,
                                uint32_t *attributes_out)
{
    char path[FILE_PATH_MAX];

    if (!item_target(object, pidl, path, attributes_out)) {
        return E_INVALIDARG;
    }
    if (path[0] == '\0') {
        return S_OK;
    }
    if ((asked & SFGAO_VALIDATE) != 0) {
        FsFindEntry found;
        DWORD error = kernel32_entry_of(path, &found);

        if (error != ERROR_SUCCESS) {
            thread_set_last_error(error);
            return E_FAIL;
        }
    }
    *attributes_out = entry_attributes(path, *attributes_out, asked);

    return S_OK;
}

/*
 * GetAttributesOf: what the items have in common, of what was asked. A folder
 * of files answers for one item alone, with bits nobody asked for (Q113PARS,
 * windows_ask), and for any other number what a file has (PROVISIONAL).
 */
static uint32_t folder_attributes(uint32_t object, uint32_t count, uint32_t apidl, uint32_t in_out)
{
    uint32_t asked;
    uint32_t common = 0xFFFFFFFFU;

    if (!get(in_out, &asked, sizeof(asked))) {
        return E_INVALIDARG;
    }

    idlist_place_t place = folder_place(object, NULL);
    bool files = place == IdListDrive || place == IdListFolder;

    if (place == IdListOther) {
        return E_INVALIDARG;
    }
    if (files && count != 1) {
        return put_word(in_out, ATTRIBUTES_FILE) ? S_OK : E_INVALIDARG;
    }
    if (count == 0) {
        common = place == IdListDesktop ? ATTRIBUTES_DESKTOP : ATTRIBUTES_DRIVE;
    }
    for (uint32_t i = 0; i < count; i++) {
        uint32_t pidl;
        uint32_t attributes;

        if (!get(apidl + i * sizeof(pidl), &pidl, sizeof(pidl))) {
            return E_INVALIDARG;
        }

        uint32_t answer = item_attributes(object, pidl, asked, &attributes);

        if (answer != S_OK) {
            return answer;
        }
        common &= attributes;
    }

    return put_word(in_out, files ? common : common & asked) ? S_OK : E_INVALIDARG;
}

static uint32_t put_text(uint32_t strret, const char *text)
{
    return put_word(strret, STRRET_CSTR) &&
                   put(strret + sizeof(uint32_t), text, (uint32_t) strlen(text) + 1)
               ? S_OK
               : E_INVALIDARG;
}

static uint32_t put_offset(uint32_t strret, uint32_t offset)
{
    return put_word(strret, STRRET_OFFSET) && put_word(strret + sizeof(uint32_t), offset)
               ? S_OK
               : E_INVALIDARG;
}

/*
 * A file's or a folder's name, which lies in its item unless the extension is
 * one the shell leaves out; for parsing, with its extension: inside the folder
 * the names a longer list goes through, else the whole path (PROVISIONAL).
 */
static uint32_t entry_name(const uint8_t *list, uint32_t at, uint32_t size, uint32_t flags,
                           uint32_t strret)
{
    const uint8_t *given = list + at;
    char text[FILE_PATH_MAX];
    IdListEntry entry;

    if (!idlist_read_entry(given, &entry)) {
        return E_INVALIDARG;
    }
    if ((flags & SHGDN_FORPARSING) == 0) {
        size_t length = strlen(entry.name);

        if (entry.folder || length >= sizeof(text) || !shell32_extension_hidden(entry.name)) {
            return put_offset(strret, IDLIST_ITEM_HEADER);
        }
        while (entry.name[length] != '.') {
            length--;
        }
        memcpy(text, entry.name, length);
        text[length] = '\0';
        return put_text(strret, text);
    }
    if ((flags & SHGDN_INFOLDER) == 0) {
        return shell32_path_of(list, size, text) ? put_text(strret, text) : E_INVALIDARG;
    }
    if (item_size(given + item_size(given)) == 0) {
        return put_offset(strret, IDLIST_ITEM_HEADER);
    }

    /* As if they lay in a drive's root, whose three letters are then left out. */
    return idlist_path(given, size - at, "C:\\", text, sizeof(text)) ? put_text(strret, text + 3)
                                                                     : E_INVALIDARG;
}

/*
 * GetDisplayNameOf: the desktop's and My Computer's names are text, whatever
 * is asked (Q113FOLD, name); a drive's is its name, or its root for parsing;
 * what lies deeper than a drive is named by its whole path (PROVISIONAL).
 */
static uint32_t folder_name(uint32_t object, uint32_t pidl, uint32_t flags, uint32_t strret)
{
    uint8_t list[LIST_MAX];
    char text[FILE_PATH_MAX];
    uint32_t at;
    uint32_t size;

    if (!join(object, pidl, list, &at, &size)) {
        return E_INVALIDARG;
    }

    const uint8_t *given = list + at;
    const Shell32OwnItem *own = at == 0 ? own_item_of(list) : NULL;

    if (at == 0 && item_size(list) == 0) {
        return put_text(strret, "Desktop");
    }
    if (own != NULL && item_size(list + item_size(list)) == 0) {
        return put_text(strret, own->name);
    }
    if (idlist_on_desktop(given)) {
        return item_size(given) != 0 ? entry_name(list, at, size, flags, strret) : E_INVALIDARG;
    }
    if (!shell32_path_of(list, size, text)) {
        return E_INVALIDARG;
    }
    if (idlist_place(list) == IdListDrive && (flags & SHGDN_FORPARSING) == 0) {
        (void) shell32_drive_name(text[0], text, sizeof(text));
    }

    return put_text(strret, text);
}

/* Two items' types, by the names the shell gives them. */
static int32_t compare_types(const uint8_t *first, const uint8_t *second)
{
    char types[2][80];
    IdListEntry entries[2];

    if (!idlist_read_entry(first, &entries[0]) || !idlist_read_entry(second, &entries[1]) ||
        entries[0].folder != entries[1].folder) {
        return 0;
    }
    for (uint32_t i = 0; i < 2; i++) {
        shell32_type_name(entries[i].name, entries[i].folder, types[i], sizeof(types[i]));
    }

    return libk_strcasecmp(types[0], types[1]);
}

/* CompareIDs: the order in the answer's low word, -1, 0 or 1. */
static uint32_t folder_compare(uint32_t object, uint32_t by, uint32_t first, uint32_t second)
{
    /* Both lists, one after the other: items of one folder, a path's worth together. */
    uint8_t lists[LIST_MAX];
    idlist_place_t place = folder_place(object, NULL);
    uint32_t size = shell32_read_list(first, lists, sizeof(lists));
    const uint8_t *other = lists + size;

    if (place == IdListOther || size == 0 ||
        shell32_read_list(second, lists + size, sizeof(lists) - size) == 0) {
        return E_INVALIDARG;
    }
    if (place != IdListDesktop && place != IdListComputer &&
        (item_size(lists) == 0 || item_size(other) == 0 || !idlist_on_desktop(lists) ||
         !idlist_on_desktop(other))) {
        return E_INVALIDARG;
    }

    int32_t order = by == IDLIST_BY_TYPE ? compare_types(lists, other) : 0;

    if (order == 0) {
        order = idlist_compare(lists, other, by);
    }

    return order < 0 ? 0xFFFFU : order > 0 ? 1U : 0U;
}

/* ---- Names into lists, lists into folders ---- */

/* A name in UTF-16 as the ANSI code page has it, '?' for what it has not. */
static bool read_wide(uint32_t address, char out[FILE_PATH_MAX])
{
    for (uint32_t i = 0; address != 0 && i < FILE_PATH_MAX; i++) {
        uint16_t unit;
        uint8_t byte = '?';

        if (!get(address + i * sizeof(unit), &unit, sizeof(unit))) {
            return false;
        }
        if (unit == 0) {
            out[i] = '\0';
            return true;
        }
        (void) codepage_from_unicode(CODEPAGE_ANSI, unit, &byte);
        out[i] = (char) byte;
    }

    return false;
}

static bool names_drive(const char *text)
{
    char letter = (char) (text[0] & ~0x20);

    return letter >= 'A' && letter <= 'Z' && text[1] == ':';
}

/*
 * The list a name makes in a folder, given to the program. On the desktop an
 * empty name is My Computer, a drive's letter goes to My Computer, which wants
 * its root at least, and any other name is in the desktop's folder; a folder's
 * are inside it, each found by a search, so that a pattern names its first
 * match (Q113PARS). How much was read is told only for the first two, and is 0.
 * A name that goes on past a file fails as binding to the file does
 * (PROVISIONAL).
 *
 * The path comes back with the last item's when that is a file or a folder,
 * else empty. Kept out of line, as folder_place.
 */
__attribute__((noinline)) static uint32_t parse_name(uint32_t object, uint32_t wide, uint32_t eaten,
                                                     uint32_t asked, char path[FILE_PATH_MAX],
                                                     uint32_t *attributes_out, uint32_t *given_out)
{
    char text[FILE_PATH_MAX];
    uint8_t list[LIST_MAX];
    const char *names = text;
    uint32_t begin = 0;
    uint32_t end = 0;
    idlist_place_t place = folder_place(object, path);

    if (place == IdListOther || !read_wide(wide, text)) {
        return E_INVALIDARG;
    }

    bool on_desktop = place == IdListDesktop;
    bool is_computer = on_desktop && text[0] == '\0';
    bool in_computer = place == IdListComputer || (on_desktop && names_drive(text));

    if (on_desktop && (is_computer || in_computer) && eaten != 0 && !put_word(eaten, 0)) {
        return E_INVALIDARG;
    }
    if (is_computer || in_computer) {
        const Shell32OwnItem *computer = shell32_own_item(0);

        memcpy(list, computer->item, IDLIST_COMPUTER_SIZE);
        end = IDLIST_COMPUTER_SIZE;
        *attributes_out = computer->attributes & asked;
    }
    if (in_computer) {
        if (!names_drive(text) || text[2] != '\\') {
            return E_INVALIDARG;
        }
        begin = on_desktop ? 0 : end;
        memcpy(path, text, 3);
        path[0] = (char) (path[0] & ~0x20);
        path[3] = '\0';
        names = text + 3;
        shell32_drive_item(path[0], list + end);
        end += IDLIST_DRIVE_SIZE;
        *attributes_out = ATTRIBUTES_DRIVE;
    }
    if (end == 0 || names[0] != '\0') {
        DWORD error =
            shell32_add_names(path, names, list, sizeof(list) - IDLIST_TERMINATOR_SIZE, &end);

        if (error == ERROR_DIRECTORY) {
            return E_NOINTERFACE;
        }
        if (error != ERROR_SUCCESS) {
            thread_set_last_error(error);
            return E_FAIL;
        }
        list[end] = 0;
        list[end + 1] = 0;
        *attributes_out = idlist_place(list) == IdListFolder ? ATTRIBUTES_FOLDER : ATTRIBUTES_FILE;
    } else {
        path[0] = '\0';
        list[end] = 0;
        list[end + 1] = 0;
    }
    *given_out = shell32_give_list(list + begin, end + IDLIST_TERMINATOR_SIZE - begin);

    return *given_out != 0 ? S_OK : E_OUTOFMEMORY;
}

/*
 * ParseDisplayName. The attributes, where their place is given, are the last
 * item's: those of a file or a folder when any are asked for, those of a drive
 * always, both with bits nobody asked for (Q113PARS, windows_ask; the rest
 * PROVISIONAL).
 */
static uint32_t folder_parse(uint32_t object, const uint32_t arguments[ARGUMENTS_MAX])
{
    uint32_t ppidl = arguments[5];
    uint32_t in_out = arguments[6];
    char path[FILE_PATH_MAX];
    uint32_t asked = 0;
    uint32_t attributes = 0;
    uint32_t given = 0;

    if (!put_word(ppidl, 0) || (in_out != 0 && !get(in_out, &asked, sizeof(asked)))) {
        return E_INVALIDARG;
    }

    uint32_t answer =
        parse_name(object, arguments[3], arguments[4], asked, path, &attributes, &given);

    if (answer != S_OK) {
        return answer;
    }
    if (path[0] != '\0') {
        attributes = asked != 0 ? entry_attributes(path, attributes, asked) : 0;
    }
    if (!put_word(ppidl, given) || (in_out != 0 && !put_word(in_out, attributes))) {
        shell32_malloc_free(given);
        return E_INVALIDARG;
    }

    return S_OK;
}

/*
 * BindToObject: the folder a list names, over as many levels as it has; a
 * file is no folder, nor has one any other interface (Q113LIST, bind). Not
 * built: the Recycle Bin's own.
 */
static uint32_t folder_bind(uint32_t object, uint32_t pidl, uint32_t riid, uint32_t ppv)
{
    uint8_t list[LIST_MAX];
    uint32_t at;
    uint32_t size;
    uint32_t asked;

    if (!put_word(ppv, 0) || !join(object, pidl, list, &at, &size) || item_size(list + at) == 0) {
        return E_INVALIDARG;
    }
    switch (idlist_place(list)) {
    case IdListComputer:
    case IdListDrive:
    case IdListFolder:
        break;
    case IdListFile:
        return E_NOINTERFACE;
    default:
        return at == 0 && own_item_of(list) != NULL
                   ? not_built(FolderBindToObject, "IShellFolder::BindToObject", E_FAIL)
                   : E_INVALIDARG;
    }
    if (!read_iid(riid, &asked) || (asked != IID_UNKNOWN && asked != IID_SHELL_FOLDER)) {
        return E_NOINTERFACE;
    }

    uint32_t folder = new_folder(list, size);

    if (folder == 0) {
        return E_OUTOFMEMORY;
    }

    return put_word(ppv, folder) ? S_OK : E_INVALIDARG;
}

/* ---- The methods ---- */

uint32_t shell32_folder_serve(uint32_t method, uint32_t arguments)
{
#define ARGUMENT_COUNT(name, count) count,
    static const uint8_t counts[] = {SHELL32_FOLDER_METHODS(ARGUMENT_COUNT)};
#undef ARGUMENT_COUNT
    uint32_t given[ARGUMENTS_MAX] = {0};

    if (method >= FolderMethodCount ||
        !get(arguments, given, counts[method] * (uint32_t) sizeof(given[0]))) {
        return E_INVALIDARG;
    }

    switch (method) {
    case FolderQueryInterface:
        /* Windows 95's My Computer has an IPersistFolder too (Q113FOLD), not built. */
        return query(given[0], SHELL32_CODE_FOLDER_TABLE, IID_SHELL_FOLDER, given[1], given[2]);
    case FolderAddRef:
        return add_reference(given[0], SHELL32_CODE_FOLDER_TABLE);
    case FolderRelease:
        return release(given[0], SHELL32_CODE_FOLDER_TABLE);
    case FolderParseDisplayName:
        return folder_parse(given[0], given);
    case FolderEnumObjects:
        return folder_enum(given[0], given[2], given[3]);
    case FolderBindToObject:
        return folder_bind(given[0], given[1], given[3], given[4]);
    case FolderBindToStorage:
        (void) put_word(given[4], 0);
        return E_NOTIMPL;
    case FolderCompareIDs:
        return folder_compare(given[0], given[1], given[2], given[3]);
    case FolderCreateViewObject:
        (void) put_word(given[3], 0);
        return not_built(method, "IShellFolder::CreateViewObject", E_NOINTERFACE);
    case FolderGetAttributesOf:
        return folder_attributes(given[0], given[1], given[2], given[3]);
    case FolderGetUIObjectOf:
        (void) put_word(given[6], 0);
        return not_built(method, "IShellFolder::GetUIObjectOf", E_INVALIDARG);
    case FolderGetDisplayNameOf:
        return folder_name(given[0], given[1], given[2], given[3]);
    case FolderSetNameOf:
    default:
        return not_built(method, "IShellFolder::SetNameOf", E_NOTIMPL);
    }
}

uint32_t shell32_folder_list_serve(uint32_t method, uint32_t arguments)
{
#define ARGUMENT_COUNT(name, count) count,
    static const uint8_t counts[] = {SHELL32_LIST_METHODS(ARGUMENT_COUNT)};
#undef ARGUMENT_COUNT
    uint32_t given[ARGUMENTS_MAX] = {0};

    if (method >= ListMethodCount ||
        !get(arguments, given, counts[method] * (uint32_t) sizeof(given[0]))) {
        return E_INVALIDARG;
    }

    switch (method) {
    case ListQueryInterface:
        return query(given[0], SHELL32_CODE_LIST_TABLE, IID_ENUM_ID_LIST, given[1], given[2]);
    case ListAddRef:
        return add_reference(given[0], SHELL32_CODE_LIST_TABLE);
    case ListRelease:
        return release(given[0], SHELL32_CODE_LIST_TABLE);
    case ListNext:
        return list_next(given[0], given[2], given[3]);
    case ListClone:
        /* Windows 95's lists go forward only, and there is one of each (Q113LIST, step). */
        return E_FAIL;
    case ListSkip:
    case ListReset:
    default:
        return E_NOTIMPL;
    }
}

/*
 * #216: the desktop's folder, one object while the process runs, a reference
 * more each time (Q113FOLD, desk and ref).
 */
DWORD WINAPI sh32_SHGetDesktopFolder(DWORD *ppshf)
{
    static const uint8_t nothing[IDLIST_TERMINATOR_SIZE] = {0, 0};
    ProcessShell *shell = process_shell(process_current());

    if (shell->desktop == 0) {
        shell->desktop = new_folder(nothing, sizeof(nothing));
    }
    if (!process_copy_out(ppshf, &shell->desktop, sizeof(shell->desktop))) {
        return E_INVALIDARG;
    }
    if (shell->desktop == 0) {
        return E_OUTOFMEMORY;
    }

    return add_reference(shell->desktop, SHELL32_CODE_FOLDER_TABLE) != 0 ? S_OK : E_FAIL;
}

/*
 * #215: what a file's or a folder's item says of it, the last write alone of
 * its times (Q113LIST, data). Only a folder of files takes it, not the desktop,
 * whose items may be the shell's own, and only for an item a search made
 * (PROVISIONAL). Windows 95 has one more format, a network resource's, for
 * which no item is here.
 */
DWORD WINAPI sh32_SHGetDataFromIDListA(DWORD psf, DWORD pidl, int nFormat, void *pv, int cb)
{
    uint8_t list[LIST_MAX];
    WIN32_FIND_DATAA data;
    IdListEntry entry;
    idlist_place_t place = folder_place(psf, NULL);

    if (nFormat != SHGDFIL_FINDDATA || cb < (int) sizeof(data) ||
        (place != IdListDrive && place != IdListFolder) || pidl == 0 ||
        shell32_read_list(pidl, list, sizeof(list)) == 0 || !idlist_read_entry(list, &entry) ||
        (!entry.folder && entry.date == 0 && entry.size == 0)) {
        return E_INVALIDARG;
    }

    size_t name_size = strlen(entry.name) + 1;
    size_t alias_size = strlen(entry.alias) + 1;

    if (name_size > sizeof(data.cFileName) || alias_size > sizeof(data.cAlternateFileName)) {
        return E_INVALIDARG;
    }
    memset(&data, 0, sizeof(data));
    data.dwFileAttributes = entry.attributes;
    data.ftLastWriteTime = kernel32_filetime_of(entry.date, entry.time, 0);
    data.nFileSizeLow = entry.size;
    memcpy(data.cFileName, entry.name, name_size);
    memcpy(data.cAlternateFileName, entry.alias, alias_size);

    return process_copy_out(pv, &data, sizeof(data)) ? S_OK : E_INVALIDARG;
}
