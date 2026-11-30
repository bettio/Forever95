/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* STYLE EXCEPTION: entry points keep the Windows spelling of the API they
 * implement, so the export table and the implementation read alike.
 */

/*
 * #206 SHAddToRecentDocs, as run 9's Q85SHL2 (85:18-135) and run 11's
 * Q98SHL4 measured it: a document whose class has an open command gets a
 * shortcut in the Recent folder, named after the document as Explorer shows
 * it, and a value in HKCU's RecentDocs: a letter from a to o whose data is
 * the document's name, then an item naming the shortcut. MRUList orders the
 * letters, the latest first. A document already there, matched by its name
 * alone, gets its shortcut written again and no new value; past fifteen the
 * oldest letter is taken, and its shortcut deleted.
 */

#include "shell32.h"

#include "execution_context.h"
#include "file.h"
#include "idlist.h"
#include "kernel32.h"
#include "libk.h"
#include "link_write.h"
#include "process.h"
#include "registry.h"
#include "thread.h"

#define SHARD_PIDL 0x1U
#define SHARD_PATH 0x2U

#define REGISTRY_TYPE_BINARY 3U
#define CSIDL_RECENT 0x08U

#define RECENT_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\RecentDocs"

/* The letters, a to o. */
#define RECENT_CAP 15U
#define RECENT_DATA_MAX (FILE_PATH_MAX + FILE_PATH_MAX + IDLIST_ITEM_HEADER + 4U)
#define LINK_MAX 1024U
#define LIST_MAX 1024U

/*
 * The order a process's own adds left: a document added again goes first in
 * it, which Windows 95 writes to MRUList only with the next new value. Q85SHL2
 * added Q85DOC.TXT again and read "cba", then after a new one "dbca" (85:31-47).
 */
typedef struct
{
    uint32_t pid;
    /* The letters moved, the latest first; NUL-terminated. */
    char moved[RECENT_CAP + 1];
} RecentOrder;

#define RECENT_ORDERS 16U

static RecentOrder orders[RECENT_ORDERS];

static char capital(char c)
{
    return c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
}

static bool same_text(const char *a, const char *b)
{
    while (*a != '\0' && capital(*a) == capital(*b)) {
        a++;
        b++;
    }

    return capital(*a) == capital(*b);
}

static const char *last_name(const char *full)
{
    const char *last = full + strlen(full);

    while (last != full && last[-1] != '\\') {
        last--;
    }

    return last;
}

static RecentOrder *order_of(uint32_t pid, bool make)
{
    RecentOrder *free_order = NULL;

    for (uint32_t i = 0; i < RECENT_ORDERS; i++) {
        if (orders[i].pid == pid) {
            return &orders[i];
        }
        if (free_order == NULL &&
            (orders[i].pid == 0 || process_find_running(orders[i].pid) == NULL)) {
            free_order = &orders[i];
        }
    }
    if (make && free_order != NULL) {
        free_order->pid = pid;
        free_order->moved[0] = '\0';
    }

    return make ? free_order : NULL;
}

static bool has_letter(const char *text, char letter)
{
    for (; *text != '\0'; text++) {
        if (*text == letter) {
            return true;
        }
    }

    return false;
}

/* @p letter taken out of @p text, if there. */
static void drop_letter(char *text, char letter)
{
    char *out = text;

    for (const char *in = text; *in != '\0'; in++) {
        if (*in != letter) {
            *out++ = *in;
        }
    }
    *out = '\0';
}

/* @p letter put first in @p text, which holds at most RECENT_CAP letters. */
static void put_first(char *text, char letter)
{
    size_t length;

    drop_letter(text, letter);
    length = strlen(text);
    if (length >= RECENT_CAP) {
        length = RECENT_CAP - 1;
    }
    memmove(text + 1, text, length);
    text[0] = letter;
    text[length + 1] = '\0';
}

/* The class of a document's extension has an open command: HKCR\.ext, then its shell\open\command.
 */
static bool has_open_command(const char *name)
{
    const char *dot = NULL;
    Registry *registry = registry_machine();
    uint32_t key;
    RegistryValueView value;
    char path[FILE_PATH_MAX];
    bool found = false;

    for (const char *at = name; *at != '\0'; at++) {
        if (*at == '.') {
            dot = at;
        }
    }
    if (dot == NULL || dot[1] == '\0' || strlen(dot) >= 64) {
        return false;
    }
    if (registry_open(registry, REGISTRY_CLASSES_ROOT, dot, false, &key, NULL) != RegistryOk) {
        return false;
    }
    if (registry_query(registry, key, NULL, &value) == RegistryOk &&
        value.type == REGISTRY_TYPE_SZ && value.data_length > 1 &&
        value.data_length + sizeof("\\shell\\open\\command") <= sizeof(path)) {
        memcpy(path, value.data, value.data_length);
        path[value.data_length - 1] = '\0';
        memcpy(path + strlen(path), "\\shell\\open\\command", sizeof("\\shell\\open\\command"));
        found = true;
    }
    registry_close(registry, key);
    if (!found) {
        return false;
    }
    if (registry_open(registry, REGISTRY_CLASSES_ROOT, path, false, &key, NULL) != RegistryOk) {
        return false;
    }
    registry_close(registry, key);

    return true;
}

/* @p folder, a backslash, and @p name, into FILE_PATH_MAX bytes. */
static bool join(char *out, const char *folder, const char *name)
{
    size_t folder_length = strlen(folder);
    size_t name_length = strlen(name);

    if (folder_length + 1 + name_length + 1 > FILE_PATH_MAX) {
        return false;
    }
    memcpy(out, folder, folder_length);
    out[folder_length] = '\\';
    memcpy(out + folder_length + 1, name, name_length + 1);

    return true;
}

/*
 * A short name as Explorer shows it with its extension hidden: the capital
 * rule decided on the name without it, the extension kept as it is for
 * link_name_of to drop (86:347: "NEW.txt", a Save As's, is "New.lnk").
 */
static void shown_base(const char *name, char *out, size_t size)
{
    size_t length = strlen(name);
    size_t base = length;

    for (size_t at = length; at > 0; at--) {
        if (name[at - 1] == '.') {
            base = at - 1;
            break;
        }
    }
    if (base == 0 || base >= size) {
        idlist_shown_name(name, out, size);
        return;
    }

    char part[FILE_PATH_MAX];

    memcpy(part, name, base);
    part[base] = '\0';
    idlist_shown_name(part, out, size);

    size_t shown = strlen(out);

    if (shown + (length - base) + 1 <= size) {
        memcpy(out + shown, name + base, length - base + 1);
    }
}

/* The shortcut's name: the document's name as Explorer shows it, ".lnk" for its extension. */
static void link_name_of(const char *shown, char *out, size_t size)
{
    size_t length = strlen(shown);

    for (size_t at = length; at > 0; at--) {
        if (shown[at - 1] == '.') {
            length = at - 1;
            break;
        }
    }
    if (length + sizeof(".lnk") > size) {
        length = size - sizeof(".lnk");
    }
    memcpy(out, shown, length);
    memcpy(out + length, ".lnk", sizeof(".lnk"));
}

static void put_filetime(uint32_t out[2], FILETIME time)
{
    out[0] = time.dwLowDateTime;
    out[1] = time.dwHighDateTime;
}

/*
 * The shortcut to @p full at @p link_path. A document that is not there gets
 * one too, its last item made from its name and its header's attributes, times
 * and size 0 (Q85SHL2's Nosuch.lnk, 85:52: Windows 95 wrote values without a
 * meaning there, PROVISIONAL).
 */
static void write_link(const char *full, const FsFindEntry *entry, bool found,
                       const char *link_folder, const char *link_path)
{
    uint8_t list[LIST_MAX];
    uint8_t bytes[LINK_MAX];
    char folder[FILE_PATH_MAX];
    const char *name = last_name(full);
    size_t folder_length = (size_t) (name - full);
    DWORD error = ERROR_SUCCESS;
    uint32_t list_size;

    /* The working directory: the document's folder, its root keeping the backslash. */
    if (folder_length > 3) {
        folder_length--;
    }
    memcpy(folder, full, folder_length);
    folder[folder_length] = '\0';
    if (found) {
        list_size = shell32_path_list(full, IdListNamesShown, list, sizeof(list), &error);
    } else {
        list_size =
            shell32_path_list_with(folder, name, IdListNamesShown, list, sizeof(list), &error);
    }
    if (list_size == 0) {
        return;
    }

    LinkSpec spec;

    memset(&spec, 0, sizeof(spec));
    spec.target = full;
    spec.id_list = list;
    spec.id_list_size = list_size;
    spec.link_folder = link_folder;
    spec.working_directory = folder;
    spec.show = 1;
    spec.serial = kernel32_volume_serial((uint8_t) full[0]);
    if (found) {
        spec.attributes = entry->attributes;
        spec.size = entry->size;
        put_filetime(spec.created, kernel32_filetime_of(entry->created_date, entry->created_time,
                                                        entry->created_hundredths));
        put_filetime(spec.accessed, kernel32_filetime_of(entry->accessed_date, 0, 0));
        put_filetime(spec.written,
                     kernel32_filetime_of(entry->written_date, entry->written_time, 0));
    }

    uint32_t size = link_write(&spec, bytes, sizeof(bytes));
    bool existed;
    KernelFile file;

    if (size != 0 &&
        kernel32_file_store(link_path, bytes, size, &existed, &file) == ERROR_SUCCESS) {
        kernel32_file_forget(&file);
    }
}

/* The shortcut a RecentDocs value names: the item after the document's name. */
static bool value_link_name(const RegistryValueView *value, char *out, size_t size)
{
    uint32_t at = 0;

    while (at < value->data_length && value->data[at] != 0) {
        at++;
    }
    at++;

    return at < value->data_length &&
           idlist_item_name(value->data + at, value->data_length - at, out, size);
}

/* A value's document name matches @p document, without regard to case. */
static bool value_is(const RegistryValueView *value, const char *document)
{
    size_t length = strlen(document);

    return value->type == REGISTRY_TYPE_BINARY && value->data_length > length &&
           value->data[length] == 0 && same_text((const char *) value->data, document);
}

static void add_path(const char *given)
{
    char full[FILE_PATH_MAX];
    char recent[FILE_PATH_MAX];
    char shown[FILE_PATH_MAX];
    char link_name[FILE_PATH_MAX];
    char link_path[FILE_PATH_MAX];
    char mru[RECENT_CAP + 2];
    uint8_t data[RECENT_DATA_MAX];
    FsFindEntry entry;
    uint32_t attributes;
    int32_t part;

    if (process_path_full(given, full, &part) != FilePathOk || part < 0) {
        return;
    }

    const char *document = last_name(full);

    if (!has_open_command(document) || !shell32_special_path(CSIDL_RECENT, recent) ||
        kernel32_served_attributes(recent, &attributes) != ERROR_SUCCESS ||
        (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        return;
    }

    bool found = kernel32_entry_of(full, &entry) == ERROR_SUCCESS;

    entry.name[sizeof(entry.name) - 1] = '\0';
    if (found && entry.alias[0] != '\0') {
        memcpy(shown, entry.name, strlen(entry.name) + 1);
    } else {
        shown_base(found ? entry.name : document, shown, sizeof(shown));
    }
    link_name_of(shown, link_name, sizeof(link_name));

    Registry *registry = registry_machine();
    uint32_t key;
    RegistryValueView value;
    char letter = 0;

    if (registry_open(registry, REGISTRY_CURRENT_USER, RECENT_KEY, true, &key, NULL) !=
        RegistryOk) {
        return;
    }
    mru[0] = '\0';
    if (registry_query(registry, key, "MRUList", &value) == RegistryOk &&
        value.type == REGISTRY_TYPE_SZ) {
        size_t length = 0;

        while (length < value.data_length && length < RECENT_CAP && value.data[length] != 0) {
            mru[length] = (char) value.data[length];
            length++;
        }
        mru[length] = '\0';
    }

    /* The document already there: its shortcut written again, its letter first in this order. */
    for (const char *at = mru; *at != '\0'; at++) {
        char name[2] = {*at, '\0'};

        if (registry_query(registry, key, name, &value) == RegistryOk &&
            value_is(&value, document)) {
            letter = *at;
            (void) value_link_name(&value, link_name, sizeof(link_name));
            break;
        }
    }
    if (letter != 0) {
        RecentOrder *order = order_of(process_id(process_current()), true);

        if (order != NULL) {
            put_first(order->moved, letter);
        }
        registry_close(registry, key);
        if (join(link_path, recent, link_name)) {
            write_link(full, &entry, found, recent, link_path);
        }
        thread_set_last_error(ERROR_SUCCESS);
        return;
    }

    /* A new value: the first letter free, or the oldest once all fifteen are taken. */
    if (strlen(mru) < RECENT_CAP) {
        for (char c = 'a'; c < (char) ('a' + RECENT_CAP); c++) {
            if (!has_letter(mru, c)) {
                letter = c;
                break;
            }
        }
    } else {
        char name[2] = {mru[RECENT_CAP - 1], '\0'};
        char old_link[FILE_PATH_MAX];
        char old_path[FILE_PATH_MAX];

        letter = name[0];
        if (registry_query(registry, key, name, &value) == RegistryOk &&
            value_link_name(&value, old_link, sizeof(old_link)) &&
            !same_text(old_link, link_name) && join(old_path, recent, old_link)) {
            (void) kernel32_named(FS_OP_DELETE, old_path, NULL, 0);
        }
    }

    size_t document_size = strlen(document) + 1;
    uint32_t item_size = idlist_name_item(link_name, data + document_size,
                                          (uint32_t) (sizeof(data) - document_size - 2));

    if (item_size == 0) {
        registry_close(registry, key);
        return;
    }
    memcpy(data, document, document_size);
    data[document_size + item_size] = 0;
    data[document_size + item_size + 1] = 0;

    /* This process's moves come first, then the rest as MRUList had them. */
    RecentOrder *order = order_of(process_id(process_current()), false);
    char written[RECENT_CAP + 2];

    memcpy(written, mru, strlen(mru) + 1);
    if (order != NULL) {
        for (size_t i = strlen(order->moved); i > 0; i--) {
            if (has_letter(written, order->moved[i - 1])) {
                put_first(written, order->moved[i - 1]);
            }
        }
        order->moved[0] = '\0';
    }
    put_first(written, letter);

    char name[2] = {letter, '\0'};

    (void) registry_set(registry, key, name, REGISTRY_TYPE_BINARY, data,
                        (uint32_t) (document_size + item_size + 2));
    (void) registry_set(registry, key, "MRUList", REGISTRY_TYPE_SZ, (const uint8_t *) written,
                        (uint32_t) strlen(written) + 1);
    registry_close(registry, key);

    if (join(link_path, recent, link_name)) {
        write_link(full, &entry, found, recent, link_path);
    }
    thread_set_last_error(ERROR_SUCCESS);
}

/*
 * No document: every file in the Recent folder deleted, the search's
 * ERROR_NO_MORE_FILES left behind, and HKLM's RecentDocs deleted; HKCU's
 * values stay (85:111-135, 98R clear).
 */
static void clear_recent(void)
{
    Kernel32ListEntry entries[64];
    char recent[FILE_PATH_MAX];
    char pattern[FILE_PATH_MAX];
    char path[FILE_PATH_MAX];
    uint32_t count = 0;

    if (shell32_special_path(CSIDL_RECENT, recent) && join(pattern, recent, "*.*") &&
        kernel32_list_entries(pattern, entries, sizeof(entries) / sizeof(entries[0]), &count) ==
            ERROR_SUCCESS) {
        for (uint32_t i = 0; i < count; i++) {
            if ((entries[i].attributes & FILE_ATTRIBUTE_DIRECTORY) == 0 &&
                join(path, recent, entries[i].name)) {
                (void) kernel32_named(FS_OP_DELETE, path, NULL, 0);
            }
        }
    }

    Registry *registry = registry_machine();

    (void) registry_delete_key(registry, REGISTRY_LOCAL_MACHINE, RECENT_KEY);

    RecentOrder *order = order_of(process_id(process_current()), false);

    if (order != NULL) {
        order->moved[0] = '\0';
    }
    thread_set_last_error(ERROR_NO_MORE_FILES);
}

void WINAPI sh32_SHAddToRecentDocs(UINT uFlags, DWORD pv)
{
    char path[FILE_PATH_MAX];

    if (pv == 0) {
        clear_recent();
        return;
    }
    if (uFlags == SHARD_PATH) {
        if (process_user_string(path, sizeof(path), (const char *) (uintptr_t) pv) ==
            UserAccessOk) {
            add_path(path);
        }
    } else if (uFlags == SHARD_PIDL) {
        uint8_t list[LIST_MAX];
        uint32_t size = shell32_read_list(pv, list, sizeof(list));

        if (size != 0 && idlist_path(list, size, path, sizeof(path))) {
            add_path(path);
        }
    }
}
