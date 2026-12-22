/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: init is a Windows program, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling
 * of the API it calls.
 */

/*
 * The registry kept on C: (ADR-192). At boot, before anything else runs,
 * init takes the registry as the defaults made it; then, when C: is mounted
 * and has a C:\WINDOWS, it reads SYSTEM.REG (HKEY_LOCAL_MACHINE) and
 * USER.REG (HKEY_USERS) there, REGEDIT4 text of what differs from the
 * defaults, and makes the registry so through ADVAPI32's own calls. A file
 * that is not REGEDIT4 is kept aside as .BAD and the defaults stand; one that
 * cannot be read, or not all made, leaves the registry kept for this boot
 * only, so nothing is written over it. Kept, a thread writes each file again
 * as the registry changes, two seconds after a change, at once for a
 * RegFlushKey, and a last time at the shut down: as X.NEW, then put in place
 * of X.REG, so a boot ended between finds one or the other.
 *
 * Setup's CD starts with no C:\WINDOWS, on a disk it may not have formatted
 * yet (ADR-603). When Setup has made one by the shut down, the registry as it
 * is then is written there once, beside no file of another registry.
 *
 * Where: C:\WINDOWS, or D:\FOREVER95 when D: holds that folder (ADR-418): a
 * person's own D: keeps the registry from one release's clean C: to the next,
 * so the programs installed on D: keep their keys. A program never sees where.
 */

#include "hive.h"
#include "init.h"

#define KEEP_QUIET_MS 2000UL
#define KEEP_RETRY_MS 1000UL
#define KEEP_FIRST_SIZE 0x10000UL
#define KEEP_ROOTS 2

static const char *const keep_names[KEEP_ROOTS] = {"SYSTEM", "USER"};
static char keep_folder[INIT_LINE_SIZE];
static char keep_files[KEEP_ROOTS][INIT_LINE_SIZE];
static char keep_new[KEEP_ROOTS][INIT_LINE_SIZE];
static char keep_bad[KEEP_ROOTS][INIT_LINE_SIZE];

static CRITICAL_SECTION keep_lock;
static BOOL keep_armed;
/* C:\WINDOWS was not there at the start: whether it is, the shut down looks again. */
static BOOL keep_no_folder;
static BOOL keep_ending;
static DWORD keep_saved;
/* The registry as the defaults made it, taken before anything changed it. */
static void *keep_defaults;
static DWORD keep_defaults_size;
static DWORD keep_defaults_length;
static void *keep_live;
static DWORD keep_live_size;
static char *keep_text;
static DWORD keep_text_size;
/* What each file was last written with, so an unchanged one is not written again. */
static BOOL keep_written[KEEP_ROOTS];
static DWORD keep_written_sum[KEEP_ROOTS];
static DWORD keep_written_length[KEEP_ROOTS];
static HiveScratch keep_scratch;

static void say(const char *first, const char *second, DWORD number, const char *third)
{
    char line[INIT_LINE_SIZE];
    DWORD length = 0;

    length = text_append(line, length, first);
    length = text_append(line, length, second);
    if (third != 0) {
        length = text_append_decimal(line, length, number);
        length = text_append(line, length, third);
    }
    init_log_write(line, length);
}

static void *allocate(DWORD size)
{
    return VirtualAlloc(0, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
}

/* The registry's records in @p buffer, made bigger when they do not fit. */
static BOOL snapshot(void **buffer, DWORD *size, DWORD *length_out, DWORD *generation_out)
{
    for (int tries = 0; tries < 4; tries++) {
        DWORD length;

        if (*buffer == 0) {
            *size = *size > KEEP_FIRST_SIZE ? *size : KEEP_FIRST_SIZE;
            *buffer = allocate(*size);
            if (*buffer == 0) {
                return FALSE;
            }
        }
        length = init_registry_snapshot(*buffer, *size, generation_out);
        if (length == 0) {
            return FALSE;
        }
        if (length <= *size) {
            *length_out = length;
            return TRUE;
        }
        VirtualFree(*buffer, 0, MEM_RELEASE);
        *buffer = 0;
        *size = length + KEEP_FIRST_SIZE;
    }

    return FALSE;
}

static DWORD checksum(const char *text, DWORD length)
{
    DWORD sum = 2166136261UL;

    for (DWORD index = 0; index < length; index++) {
        sum = (sum ^ (unsigned char) text[index]) * 16777619UL;
    }

    return sum;
}

/* A whole file read; the last error says why not. */
static BOOL read_file(const char *path, char **text_out, DWORD *length_out)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, 0);
    DWORD size;
    DWORD got = 0;
    char *text;
    BOOL read;

    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    size = GetFileSize(file, 0);
    text = allocate(size + 1);
    read = text != 0 && (size == 0 || ReadFile(file, text, size, &got, 0));
    CloseHandle(file);
    if (!read || got != size) {
        if (text != 0) {
            VirtualFree(text, 0, MEM_RELEASE);
        }
        return FALSE;
    }
    *text_out = text;
    *length_out = size;

    return TRUE;
}

/* What a file asks for, made through ADVAPI32: the key it is at, open while it is. */
typedef struct
{
    HKEY key;
    BOOL open;
} KeepApply;

static const HKEY keep_roots[KEEP_ROOTS] = {HKEY_LOCAL_MACHINE, HKEY_USERS};

static bool apply_key(void *context, uint16_t root, const char *path, bool deleted)
{
    KeepApply *apply = context;

    if (apply->open) {
        RegCloseKey(apply->key);
        apply->open = FALSE;
    }
    if (deleted) {
        LONG answer = RegDeleteKeyA(keep_roots[root], path);

        return answer == 0 || answer == (LONG) ERROR_FILE_NOT_FOUND;
    }
    if (path[0] == '\0') {
        apply->key = keep_roots[root];
        return true;
    }
    if (RegCreateKeyA(keep_roots[root], path, &apply->key) != 0) {
        return false;
    }
    apply->open = TRUE;

    return true;
}

static bool apply_value(void *context, const char *name, uint32_t type, const uint8_t *data,
                        uint32_t length)
{
    KeepApply *apply = context;

    if (data == 0) {
        LONG answer = RegDeleteValueA(apply->key, name);

        return answer == 0 || answer == (LONG) ERROR_FILE_NOT_FOUND;
    }

    return RegSetValueExA(apply->key, name, 0, type, data, length) == 0;
}

/*
 * One file read and made so. FALSE when it could not be read, or not all
 * made: the registry is then not to be written over it.
 */
static BOOL load(int index)
{
    const char *from = keep_files[index];
    char *text;
    DWORD length;
    uint32_t line = 0;
    KeepApply apply = {0, FALSE};
    HiveSink sink = {&apply, apply_key, apply_value};
    BOOL from_new = FALSE;

    if (!read_file(from, &text, &length)) {
        if (GetLastError() != ERROR_FILE_NOT_FOUND) {
            return FALSE;
        }
        from = keep_new[index];
        if (!read_file(from, &text, &length)) {
            return GetLastError() == ERROR_FILE_NOT_FOUND;
        }
        from_new = TRUE;
    }
    if (hive_read(text, length, 0, &keep_scratch, &line) == HiveBadText) {
        VirtualFree(text, 0, MEM_RELEASE);
        say(from, " is not REGEDIT4 at line ", line, ", kept aside as .BAD");
        DeleteFileA(keep_bad[index]);
        MoveFileA(from, keep_bad[index]);
        return TRUE;
    }

    hive_result_t made = hive_read(text, length, &sink, &keep_scratch, &line);

    if (apply.open) {
        RegCloseKey(apply.key);
    }
    VirtualFree(text, 0, MEM_RELEASE);
    if (made != HiveOk) {
        say(from, " could not all be made, at line ", line, "");
        return FALSE;
    }
    if (from_new) {
        DeleteFileA(keep_files[index]);
        MoveFileA(from, keep_files[index]);
    }

    return TRUE;
}

static BOOL write_file(int index, const char *text, DWORD length)
{
    HANDLE file =
        CreateFileA(keep_new[index], GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    DWORD written = 0;
    BOOL wrote;

    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    wrote = WriteFile(file, text, length, &written, 0) && written == length;
    CloseHandle(file);
    if (!wrote) {
        return FALSE;
    }
    DeleteFileA(keep_files[index]);

    return MoveFileA(keep_new[index], keep_files[index]);
}

/*
 * Each file written with what differs from the defaults now, unless it says
 * that already; nothing at all when the registry has not changed since the
 * files last said all of it, as after the load.
 */
static BOOL save(void)
{
    DWORD generation = 0;
    DWORD length = 0;
    HiveRecords defaults = {keep_defaults, keep_defaults_length};

    (void) init_registry_snapshot(0, 0, &generation);
    if (generation == keep_saved) {
        return TRUE;
    }
    if (!snapshot(&keep_live, &keep_live_size, &length, &generation)) {
        return FALSE;
    }

    HiveRecords live = {keep_live, length};

    for (int index = 0; index < KEEP_ROOTS; index++) {
        HiveText out = {keep_text, keep_text_size, 0};

        hive_difference(&defaults, &live, (uint16_t) index, &out);
        if (out.length > keep_text_size) {
            if (keep_text != 0) {
                VirtualFree(keep_text, 0, MEM_RELEASE);
            }
            keep_text_size = out.length + KEEP_FIRST_SIZE;
            keep_text = allocate(keep_text_size);
            if (keep_text == 0) {
                keep_text_size = 0;
                return FALSE;
            }
            out.bytes = keep_text;
            out.capacity = keep_text_size;
            out.length = 0;
            hive_difference(&defaults, &live, (uint16_t) index, &out);
        }

        DWORD sum = checksum(keep_text, out.length);

        if (keep_written[index] && keep_written_sum[index] == sum &&
            keep_written_length[index] == out.length) {
            continue;
        }
        if (!write_file(index, keep_text, out.length)) {
            return FALSE;
        }
        keep_written[index] = TRUE;
        keep_written_sum[index] = sum;
        keep_written_length[index] = out.length;
    }
    keep_saved = generation;

    return TRUE;
}

/*
 * The thread that keeps the files: two seconds after a change, at once when
 * RegFlushKey asked, again a second after a write that failed; it ends with
 * the machine.
 */
static DWORD WINAPI keeper(void *unused)
{
    (void) unused;
    for (;;) {
        DWORD answer = init_registry_wait(keep_saved);
        BOOL saved;

        if (answer == 0) {
            return 0;
        }
        if ((answer & INIT_REGISTRY_FLUSH_ASKED) == 0) {
            Sleep(KEEP_QUIET_MS);
        }
        EnterCriticalSection(&keep_lock);
        saved = keep_ending || save();
        LeaveCriticalSection(&keep_lock);
        if (keep_ending) {
            return 0;
        }
        if (!saved) {
            Sleep(KEEP_RETRY_MS);
        }
    }
}

static BOOL folder_there(char letter, const char *path)
{
    DWORD attributes = GetFileAttributesA(path);

    return drive_mounted(letter) && attributes != INVALID_FILE_ATTRIBUTES &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

static void name_files(const char *folder)
{
    static const char *const kinds[] = {".REG", ".NEW", ".BAD"};

    (void) text_append(keep_folder, 0, folder);
    for (int index = 0; index < KEEP_ROOTS; index++) {
        char *const outs[] = {keep_files[index], keep_new[index], keep_bad[index]};

        for (int kind = 0; kind < 3; kind++) {
            DWORD length = text_append(outs[kind], 0, folder);

            length = text_append(outs[kind], length, "\\");
            length = text_append(outs[kind], length, keep_names[index]);
            (void) text_append(outs[kind], length, kinds[kind]);
        }
    }
}

void keep_start(void)
{
    DWORD generation = 0;
    DWORD id;
    BOOL there;

    InitializeCriticalSection(&keep_lock);
    there = folder_there('D', "D:\\FOREVER95");
    name_files(there ? "D:\\FOREVER95" : "C:\\WINDOWS");
    if (!there) {
        there = folder_there('C', keep_folder);
    }
    if (!snapshot(&keep_defaults, &keep_defaults_size, &keep_defaults_length, &generation)) {
        init_log_write_text("the registry is kept for this boot only");
        return;
    }
    keep_saved = generation;
    keep_no_folder = !there;
    if (!there || !load(0) || !load(1)) {
        init_log_write_text("the registry is kept for this boot only");
        return;
    }
    (void) init_registry_snapshot(0, 0, &generation);
    keep_saved = generation;
    keep_armed = TRUE;
    CreateThread(0, 0, keeper, 0, 0, &id);
    say("the registry is kept in ", keep_folder, 0, 0);
}

/* Whether a registry was kept in the folder before: its files are never written over. */
static BOOL files_there(void)
{
    for (int index = 0; index < KEEP_ROOTS; index++) {
        if (GetFileAttributesA(keep_files[index]) != INVALID_FILE_ATTRIBUTES ||
            GetFileAttributesA(keep_new[index]) != INVALID_FILE_ATTRIBUTES) {
            return TRUE;
        }
    }

    return FALSE;
}

void keep_shut_down(void)
{
    if (keep_no_folder && folder_there('C', keep_folder) && !files_there()) {
        keep_armed = TRUE;
        say("the registry is kept in ", keep_folder, 0, 0);
    }
    if (!keep_armed) {
        return;
    }
    EnterCriticalSection(&keep_lock);
    keep_ending = TRUE;
    if (!save()) {
        init_log_write_text("the registry could not be written a last time");
    }
}
