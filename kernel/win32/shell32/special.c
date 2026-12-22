/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* STYLE EXCEPTION: entry points keep the Windows spelling of the API they
 * implement, so the export table and the implementation read alike.
 */

/*
 * The shell's special folders and their item ID lists, as run 9's Q85SHL2
 * measured SHGetSpecialFolderLocation and SHGetPathFromIDListA (85:575-761):
 * a folder of the file system is My Computer, the drive and an item for each
 * name on its path; the desktop is the empty list; the bin, the network and
 * My Computer are items of their own.
 */

#include "shell32.h"

#include "file.h"
#include "heap.h"
#include "idlist.h"
#include "kernel32.h"
#include "libk.h"
#include "process.h"
#include "registry.h"
#include "thread.h"
#include "volume.h"

#define S_OK 0x00000000U
#define E_INVALIDARG 0x80070057U
#define E_OUTOFMEMORY 0x8007000EU

#define CSIDL_DESKTOP 0x00U
#define CSIDL_PROGRAMS 0x02U
#define CSIDL_CONTROLS 0x03U
#define CSIDL_PRINTERS 0x04U
#define CSIDL_PERSONAL 0x05U
#define CSIDL_FAVORITES 0x06U
#define CSIDL_STARTUP 0x07U
#define CSIDL_RECENT 0x08U
#define CSIDL_SENDTO 0x09U
#define CSIDL_BITBUCKET 0x0AU
#define CSIDL_STARTMENU 0x0BU
#define CSIDL_DESKTOPDIRECTORY 0x10U
#define CSIDL_DRIVES 0x11U
#define CSIDL_NETWORK 0x12U
#define CSIDL_NETHOOD 0x13U
#define CSIDL_FONTS 0x14U
#define CSIDL_TEMPLATES 0x15U

#define SHELL_FOLDERS_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Shell Folders"

/* The longest list read from a program: a path's worth of items. */
#define LIST_MAX 1024U
/* The names a path may have, each a search of its own. */
#define PATH_NAMES_MAX 32U

typedef struct
{
    uint32_t csidl;
    /* Shell Folders' value for it, and its place under the Windows folder when there is none. */
    const char *value;
    const char *under_windows;
} SpecialFolder;

/* clang-format off: one folder a row. */
static const SpecialFolder special_folders[] = {
    {CSIDL_DESKTOP, "Desktop", "DESKTOP"},
    {CSIDL_PROGRAMS, "Programs", "Start Menu\\Programs"},
    {CSIDL_FAVORITES, "Favorites", "Favorites"},
    {CSIDL_STARTUP, "Startup", "Start Menu\\Programs\\StartUp"},
    {CSIDL_RECENT, "Recent", "Recent"},
    {CSIDL_SENDTO, "SendTo", "SendTo"},
    {CSIDL_STARTMENU, "Start Menu", "Start Menu"},
    {CSIDL_DESKTOPDIRECTORY, "Desktop", "DESKTOP"},
    {CSIDL_NETHOOD, "NetHood", "NetHood"},
    {CSIDL_FONTS, "Fonts", "FONTS"},
    {CSIDL_TEMPLATES, "Templates", "ShellNew"},
};
/* clang-format on */

/* The items that are not folders of the file system, by their CLSIDs. */
static const uint8_t my_computer_item[20] = {0x14, 0x00, 0x1F, 0x00, 0xE0, 0x4F, 0xD0,
                                             0x20, 0xEA, 0x3A, 0x69, 0x10, 0xA2, 0xD8,
                                             0x08, 0x00, 0x2B, 0x30, 0x30, 0x9D};
static const uint8_t bin_item[20] = {0x14, 0x00, 0x1F, 0x00, 0x40, 0xF0, 0x5F, 0x64, 0x81, 0x50,
                                     0x1B, 0x10, 0x9F, 0x08, 0x00, 0xAA, 0x00, 0x2F, 0x95, 0x4E};
static const uint8_t network_item[20] = {0x14, 0x00, 0x1F, 0x00, 0x60, 0x2C, 0x8D,
                                         0x20, 0xEA, 0x3A, 0x69, 0x10, 0xA2, 0xD7,
                                         0x08, 0x00, 0x2B, 0x30, 0x30, 0x9D};
/*
 * Control Panel's and Printers' items under My Computer: Q85SHL2 measured
 * their lists' 42 bytes, not their bytes, so the kind 0x2E is PROVISIONAL.
 */
static const uint8_t controls_item[20] = {0x14, 0x00, 0x2E, 0x00, 0x20, 0x20, 0xEC,
                                          0x21, 0xEA, 0x3A, 0x69, 0x10, 0xA2, 0xDD,
                                          0x08, 0x00, 0x2B, 0x30, 0x30, 0x9D};
static const uint8_t printers_item[20] = {0x14, 0x00, 0x2E, 0x00, 0x80, 0xA2, 0x27,
                                          0x22, 0xEA, 0x3A, 0x69, 0x10, 0xA2, 0xDE,
                                          0x08, 0x00, 0x2B, 0x30, 0x30, 0x9D};

static const SpecialFolder *special_folder(uint32_t csidl)
{
    for (uint32_t i = 0; i < sizeof(special_folders) / sizeof(special_folders[0]); i++) {
        if (special_folders[i].csidl == csidl) {
            return &special_folders[i];
        }
    }

    return NULL;
}

bool shell32_special_path(uint32_t csidl, char path[FILE_PATH_MAX])
{
    const SpecialFolder *folder = special_folder(csidl);

    if (folder == NULL) {
        return false;
    }

    Registry *registry = registry_machine();
    uint32_t key;
    RegistryValueView value;
    bool found = false;

    if (registry_open(registry, REGISTRY_CURRENT_USER, SHELL_FOLDERS_KEY, false, &key, NULL) ==
        RegistryOk) {
        if (registry_query(registry, key, folder->value, &value) == RegistryOk &&
            value.type == REGISTRY_TYPE_SZ && value.data_length >= 4 &&
            value.data_length <= FILE_PATH_MAX && value.data[value.data_length - 1] == '\0') {
            memcpy(path, value.data, value.data_length);
            found = true;
        }
        registry_close(registry, key);
    }
    if (!found) {
        size_t windows = strlen(K32_WINDOWS_DIRECTORY);
        size_t under = strlen(folder->under_windows);

        memcpy(path, K32_WINDOWS_DIRECTORY, windows);
        path[windows] = '\\';
        memcpy(path + windows + 1, folder->under_windows, under + 1);
    }

    return true;
}

void shell32_drive_item(char letter, uint8_t out[IDLIST_DRIVE_SIZE])
{
    char label[33];
    char shown[40];
    DWORD error = kernel32_served_label(letter, label, sizeof(label));
    uint32_t type = DRIVE_FIXED;

    if (error != ERROR_SUCCESS) {
        label[0] = '\0';
        thread_set_last_error(error);
    }
    if (volume_is_cd_rom((uint8_t) letter)) {
        type = DRIVE_CDROM;
    } else if (error == ERROR_INVALID_DATA) {
        type = DRIVE_NO_ROOT_DIR;
    }
    shell32_drive_shown(label, letter, shown, sizeof(shown));
    idlist_drive_item(letter, type, shown, out);
}

uint32_t shell32_path_list(const char *full, uint8_t *out, uint32_t capacity, DWORD *error_out)
{
    /* Each name's long form and alias, kept apart from the next search's entry. */
    char long_names[FILE_PATH_MAX + PATH_NAMES_MAX];
    char aliases[PATH_NAMES_MAX][FS_ALIAS_SIZE];
    IdListEntry items[PATH_NAMES_MAX];
    char prefix[FILE_PATH_MAX];
    FsFindEntry entry;
    uint32_t count = 0;
    size_t used = 0;
    uint8_t drive[IDLIST_DRIVE_SIZE];
    size_t at = 3;
    size_t length = strlen(full);

    *error_out = ERROR_SUCCESS;
    if (length < 3 || length >= FILE_PATH_MAX || full[1] != ':' || full[2] != '\\') {
        *error_out = ERROR_PATH_NOT_FOUND;
        return 0;
    }
    while (at < length) {
        while (full[at] != '\0' && full[at] != '\\') {
            at++;
        }
        memcpy(prefix, full, at);
        prefix[at] = '\0';

        DWORD error = kernel32_entry_of(prefix, &entry);

        if (error != ERROR_SUCCESS) {
            *error_out = error;
            return 0;
        }
        entry.name[sizeof(entry.name) - 1] = '\0';

        size_t name_size = strlen(entry.name) + 1;

        if (count == PATH_NAMES_MAX || used + name_size > sizeof(long_names)) {
            *error_out = ERROR_FILENAME_EXCED_RANGE;
            return 0;
        }
        memcpy(long_names + used, entry.name, name_size);
        memcpy(aliases[count], entry.alias, sizeof(aliases[count]));
        aliases[count][FS_ALIAS_SIZE - 1] = '\0';
        items[count].name = long_names + used;
        items[count].alias = aliases[count];
        items[count].size = entry.size;
        items[count].date = entry.written_date;
        items[count].time = entry.written_time;
        items[count].attributes = entry.attributes;
        items[count].folder = (entry.attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        used += name_size;
        count++;
        if (full[at] == '\\') {
            at++;
        }
    }

    shell32_drive_item(full[0], drive);

    return idlist_build(drive, items, count, out, capacity);
}

uint32_t shell32_path_list_with(const char *folder, const char *name, uint8_t *out,
                                uint32_t capacity, DWORD *error_out)
{
    uint32_t size = shell32_path_list(folder, out, capacity, error_out);
    IdListEntry missing = {name, "", 0, 0, 0, 0, false};
    uint8_t item[IDLIST_COMPUTER_SIZE + IDLIST_DRIVE_SIZE + IDLIST_ITEM_HEADER + FILE_PATH_MAX + 4];

    if (size == 0) {
        return 0;
    }

    /*
     * The item alone, as a list of one under the drive, moved in over the
     * terminator: the drive's own item is the one the folder's list begins with.
     */
    uint32_t one = idlist_build(out + IDLIST_COMPUTER_SIZE, &missing, 1, item, sizeof(item));
    uint32_t item_size = one - IDLIST_COMPUTER_SIZE - IDLIST_DRIVE_SIZE - IDLIST_TERMINATOR_SIZE;

    if (one == 0 || size + item_size > capacity) {
        return 0;
    }
    memcpy(out + size - IDLIST_TERMINATOR_SIZE, item + IDLIST_COMPUTER_SIZE + IDLIST_DRIVE_SIZE,
           item_size);
    out[size - IDLIST_TERMINATOR_SIZE + item_size] = 0;
    out[size - IDLIST_TERMINATOR_SIZE + item_size + 1] = 0;

    return size + item_size;
}

DWORD shell32_give_list(const uint8_t *list, uint32_t size)
{
    Heap *heap = process_heap_named(process_heap_handle());
    uint32_t address = 0;

    if (heap == NULL || heap_alloc(heap, size, 0, &address) != HeapOk) {
        return 0;
    }
    if (!process_copy_out((void *) (uintptr_t) address, list, size)) {
        (void) heap_free(heap, address);
        return 0;
    }

    return address;
}

DWORD shell32_special_list(uint32_t csidl, uint8_t *out, uint32_t capacity, uint32_t *size_out)
{
    char path[FILE_PATH_MAX];
    const uint8_t *item = NULL;
    bool under_computer = false;

    *size_out = 0;
    switch (csidl) {
    case CSIDL_DESKTOP:
        out[0] = 0;
        out[1] = 0;
        *size_out = IDLIST_TERMINATOR_SIZE;
        return S_OK;
    case CSIDL_DRIVES:
        break;
    case CSIDL_BITBUCKET:
        item = bin_item;
        break;
    case CSIDL_NETWORK:
        item = network_item;
        break;
    case CSIDL_CONTROLS:
        item = controls_item;
        under_computer = true;
        break;
    case CSIDL_PRINTERS:
        item = printers_item;
        under_computer = true;
        break;
    case CSIDL_PERSONAL:
        /* With no My Documents, Windows 95 answers so and leaves the last error (85:626). */
        return E_OUTOFMEMORY;
    default:
        if (!shell32_special_path(csidl, path)) {
            return E_INVALIDARG;
        }

        DWORD error;

        *size_out = shell32_path_list(path, out, capacity, &error);
        if (*size_out == 0) {
            /* A folder that is not there: Favorites and NetHood, ERROR_FILE_NOT_FOUND (85:627). */
            thread_set_last_error(ERROR_FILE_NOT_FOUND);
            return E_OUTOFMEMORY;
        }
        return S_OK;
    }

    uint32_t at = 0;

    if (item == NULL || under_computer) {
        memcpy(out, my_computer_item, sizeof(my_computer_item));
        at = sizeof(my_computer_item);
    }
    if (item != NULL) {
        memcpy(out + at, item, 20);
        at += 20;
    }
    out[at] = 0;
    out[at + 1] = 0;
    *size_out = at + IDLIST_TERMINATOR_SIZE;

    return S_OK;
}

/*
 * #223: the list a CSIDL names, in a block of the shell's allocator (the
 * process heap here, which SHFree frees). A CSIDL Windows 95 does not know
 * answers E_INVALIDARG; one whose folder is not there E_OUTOFMEMORY; either
 * way *ppidl is NULL, and the last error is left but for the missing folder's
 * ERROR_FILE_NOT_FOUND (85:575-761).
 */
DWORD WINAPI sh32_SHGetSpecialFolderLocation(DWORD hwndOwner, DWORD nFolder, DWORD *ppidl)
{
    uint8_t list[LIST_MAX];
    uint32_t size = 0;
    DWORD none = 0;

    (void) hwndOwner;

    DWORD answer = shell32_special_list(nFolder, list, sizeof(list), &size);
    DWORD given = 0;

    if (answer == S_OK) {
        given = shell32_give_list(list, size);
        if (given == 0) {
            answer = E_OUTOFMEMORY;
        }
    }
    if (!process_copy_out(ppidl, answer == S_OK ? &given : &none, sizeof(DWORD))) {
        return E_INVALIDARG;
    }

    return answer;
}

/*
 * #157: the list of a file or a folder that is there, as
 * SHGetSpecialFolderLocation names one, in a block SHFree frees; NULL for a
 * path that is not. The Open box answers CDM_GETFOLDERIDLIST with it (86:99:
 * 86 bytes for C:\W95T\Q86, which SHGetPathFromIDListA reads back).
 */
DWORD WINAPI sh32_ILCreateFromPath(const char *pszPath)
{
    char given[FILE_PATH_MAX];
    char full[FILE_PATH_MAX];
    uint8_t list[LIST_MAX];
    DWORD error;
    int32_t part;

    if (process_user_string(given, sizeof(given), pszPath) != UserAccessOk ||
        process_path_full(given, full, &part) != FilePathOk) {
        return 0;
    }

    size_t length = strlen(full);

    /* "C:\W95T\" names its folder: the list ends at its last name. */
    if (length > 3 && full[length - 1] == '\\') {
        full[length - 1] = '\0';
    }

    uint32_t size = shell32_path_list(full, list, sizeof(list), &error);

    return size != 0 ? shell32_give_list(list, size) : 0;
}

uint32_t shell32_read_list(DWORD pidl, uint8_t *out, uint32_t capacity)
{
    uint32_t at = 0;

    for (;;) {
        uint8_t size_bytes[2];

        if (at + 2 > capacity ||
            !process_copy_in(size_bytes, (const void *) (uintptr_t) (pidl + at), 2)) {
            return 0;
        }

        uint32_t size = (uint32_t) size_bytes[0] | ((uint32_t) size_bytes[1] << 8);

        if (size == 0) {
            out[at] = 0;
            out[at + 1] = 0;
            return at + IDLIST_TERMINATOR_SIZE;
        }
        if (size < 3 || at + size + 2 > capacity ||
            !process_copy_in(out + at, (const void *) (uintptr_t) (pidl + at), size)) {
            return 0;
        }
        at += size;
    }
}

bool shell32_list_path(DWORD pidl, char path[FILE_PATH_MAX])
{
    uint8_t list[LIST_MAX];
    uint32_t size = pidl != 0 ? shell32_read_list(pidl, list, sizeof(list)) : 0;

    if (size == IDLIST_TERMINATOR_SIZE) {
        return shell32_special_path(CSIDL_DESKTOPDIRECTORY, path);
    }

    return size != 0 && idlist_path(list, size, path, FILE_PATH_MAX);
}

/*
 * #222: the file-system path a list names; the desktop's empty list names the
 * desktop's folder. A list of anything else answers FALSE with an empty path
 * (85:602, 614: Control Panel and Printers).
 */
BOOL WINAPI sh32_SHGetPathFromIDListA(DWORD pidl, char *pszPath)
{
    char path[FILE_PATH_MAX];
    bool found = shell32_list_path(pidl, path);

    if (!found) {
        path[0] = '\0';
    }
    if (!process_copy_out(pszPath, path, (uint32_t) strlen(path) + 1)) {
        return FALSE;
    }

    return found ? TRUE : FALSE;
}
