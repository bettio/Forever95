/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "file.h"
#include "file_path.h"
#include "libk.h"
#include "physmap.h"
#include "process.h"
#include "profile.h"
#include "scheduler.h"
#include "serial.h"
#include "thread.h"
#include "volume.h"
#include "wait_queue.h"

/*
 * The profile calls, WIN.INI's and the private files', as Windows 95 answers
 * them (ADR-191): an INI file's text read and changed byte for byte through
 * the pure profile.c, one file at a time in a cache (Q71INI cache), and the
 * answers Q18RES, Q53GAME and Q71INI measured: a missing key reads as the
 * default without its trailing spaces, a NULL default leaves the buffer
 * alone, a NULL key lists the section's keys (or gives the default when there
 * is no such section), a NULL section lists the sections, a value loses its
 * outer quotes, and a NULL value or key deletes.
 *
 * Where a file lives:
 *   - on a drive a server offers with no medium, nowhere: a read gives the
 *     default saying 5, a write is refused saying 21, and nothing is kept
 *     (Q77DRV ini, the empty CD-ROM drive), unless a file in memory stands
 *     in for it, below;
 *   - on a drive a server offers and has mounted, the file there. The write
 *     that finds none makes it, its bytes still zero. A write's text stays in
 *     the cache until the file is flushed (WritePrivateProfileStringA
 *     with three NULLs), another file is read or written, its drive is
 *     unmounted, or half a second has passed (k32_profile_catch_up); loading
 *     a file that is not there says 2, or 3 when its directory is not either
 *     (Q71INI names);
 *   - anywhere else, in memory, one text a name, kept for the boot as each
 *     write leaves it, and no call touches the last error: WIN.INI's text is
 *     there from the start, empty, and SYSTEM.INI's from the boot's module;
 *   - a file in memory stands in for one its mounted drive lacks: it is read,
 *     and the file is made from its text at the first write-back, or the text
 *     stays in memory when the drive cannot take it. So a boot without a
 *     file system, or with one holding no C:\WINDOWS, still has both.
 *
 * The cache's calls can wait for the server, so one lock keeps them apart;
 * a thread that ends holding it gives it back (k32_profile_abandon).
 */

/* What a file's text may grow to in the cache, past the cut it is read with (PROVISIONAL). */
#define PROFILE_TEXT_CAPACITY PROFILE_CUT
/* Half a second, in the scheduler's ticks of 10 ms. */
#define PROFILE_WRITE_BACK_TICKS 50U
/* The names, values and defaults a call copies in, and the lists it answers with. */
#define PROFILE_SCRATCH_SIZE 0x20000U
#define PROFILE_NAME_SIZE 1024U
/* The texts of the files kept in memory, and how many there may be (PROVISIONAL). */
#define PROFILE_ARENA_SIZE 0x20000U
#define PROFILE_MEMORY_FILES 16U
#define WIN_INI_PATH "C:\\WINDOWS\\WIN.INI"

typedef enum
{
    ProfileBackingMemory,
    ProfileBackingDisk,
    ProfileBackingStandIn,
    /*
     * A file on a served drive with no medium, which nothing stands in for:
     * read empty, and never kept.
     */
    ProfileBackingNoMedium
} profile_backing_t;

typedef struct ProfileMemoryFile
{
    bool used;
    char path[FILE_PATH_MAX];
    uint32_t start;
    uint32_t length;
} ProfileMemoryFile;

/* Scratch for one call: its section and key names, then whatever else it copies. */
typedef struct ProfileScratch
{
    char section[PROFILE_NAME_SIZE];
    char key[PROFILE_NAME_SIZE];
    uint8_t rest[PROFILE_SCRATCH_SIZE - 2 * PROFILE_NAME_SIZE];
} ProfileScratch;

static struct
{
    uint8_t *arena;
    uint32_t arena_used;
    ProfileMemoryFile files[PROFILE_MEMORY_FILES];
    ProfileScratch *scratch;
    /* The cache: the one file whose text the calls work on, by its full path in capitals. */
    bool cached;
    char path[FILE_PATH_MAX];
    ProfileText text;
    profile_backing_t backing;
    /* The drive's epoch the text was read in, for a file on one (volume_epoch). */
    uint32_t epoch;
    /* No file was there (2), or no directory either (3): the error its load said. */
    DWORD missing;
    /* Read from a file that was there, its first PROFILE_CUT bytes. */
    bool from_file;
    bool dirty;
    /* When the text was first changed since it was last written back (scheduler_ticks). */
    uint32_t dirty_since;
    /* The open the cache's load or write-back holds while it waits. */
    KernelFile open;
    /* Who holds the calls' lock, and who waits for it. */
    bool busy;
    WaitQueue waiters;
} profiles;

static char file_name[FILE_PATH_MAX];

static void lock(void)
{
    while (profiles.busy) {
        thread_wait_for_reply(&profiles.waiters);
    }
    profiles.busy = true;
    thread_current()->wait.profile_lock = true;
}

static void unlock(void)
{
    Thread *next = wait_queue_pop(&profiles.waiters);

    thread_current()->wait.profile_lock = false;
    profiles.busy = false;
    if (next != NULL) {
        scheduler_wake(next, 0);
    }
}

/*
 * A thread ending with the lock gives it back: whatever its load or
 * write-back had open is closed, and the cache, never left holding a text
 * half read, is still what it was or gone.
 */
void k32_profile_abandon(void)
{
    Thread *next = wait_queue_pop(&profiles.waiters);

    kernel32_file_forget(&profiles.open);
    profiles.busy = false;
    if (next != NULL) {
        scheduler_wake(next, 0);
    }
}

static ProfileMemoryFile *memory_file(const char *path)
{
    for (uint32_t index = 0; index < PROFILE_MEMORY_FILES; index++) {
        if (profiles.files[index].used && strcmp(profiles.files[index].path, path) == 0) {
            return &profiles.files[index];
        }
    }

    return NULL;
}

/* A memory file's text replaced: the others close up behind it, and it goes last. */
static bool memory_store(const char *path, const uint8_t *bytes, uint32_t length)
{
    ProfileMemoryFile *file = memory_file(path);

    if (file == NULL) {
        for (uint32_t index = 0; index < PROFILE_MEMORY_FILES && file == NULL; index++) {
            if (!profiles.files[index].used) {
                file = &profiles.files[index];
                file->used = true;
                memcpy(file->path, path, strlen(path) + 1);
                file->start = profiles.arena_used;
                file->length = 0;
            }
        }
        if (file == NULL) {
            return false;
        }
    }
    if (profiles.arena_used - file->length + length > PROFILE_ARENA_SIZE) {
        return false;
    }

    uint32_t end = file->start + file->length;

    if (end != profiles.arena_used) {
        memmove(profiles.arena + file->start, profiles.arena + end, profiles.arena_used - end);
    }
    for (uint32_t index = 0; index < PROFILE_MEMORY_FILES; index++) {
        if (profiles.files[index].used && profiles.files[index].start >= end) {
            profiles.files[index].start -= file->length;
        }
    }
    profiles.arena_used -= file->length;
    file->start = profiles.arena_used;
    file->length = length;
    if (length != 0) {
        memcpy(profiles.arena + file->start, bytes, length);
    }
    profiles.arena_used += length;

    return true;
}

static void upper(char *text)
{
    for (; *text != '\0'; text++) {
        if (*text >= 'a' && *text <= 'z') {
            *text = (char) (*text - 'a' + 'A');
        }
    }
}

/*
 * The full path a file name names, in capitals (Q71INI names): a bare name is
 * in the Windows directory, anything else is found from the current
 * directory, and NULL is WIN.INI. One that no file can have is 161, and one on
 * another computer 53 to a call that @p writes and 5 to the others (Q138ODD).
 */
static bool path_of(const char *name, bool writes, char *path)
{
    int32_t part;
    bool bare = true;

    if (name == NULL) {
        memcpy(path, WIN_INI_PATH, sizeof(WIN_INI_PATH));
        return true;
    }
    if (process_user_string(file_name, sizeof(file_name), name) != UserAccessOk) {
        return false;
    }
    for (const char *at = file_name; *at != '\0'; at++) {
        if (*at == '\\' || *at == '/' || *at == ':') {
            bare = false;
        }
    }

    file_path_error_t made = bare ? file_path_full("C:\\WINDOWS", file_name, path, &part)
                                  : process_path_full(file_name, path, &part);

    if (made == FilePathBad) {
        thread_set_last_error(ERROR_BAD_PATHNAME);
    }
    if (made == FilePathRemote || (made == FilePathOk && file_path_elsewhere(path))) {
        thread_set_last_error(writes ? ERROR_BAD_NETPATH : ERROR_ACCESS_DENIED);
        return false;
    }
    if (made != FilePathOk) {
        return false;
    }
    upper(path);

    return true;
}

static void log_line(const char *first, const char *second)
{
    serial_write("PROFILE: ");
    serial_write(first);
    serial_write(second);
    serial_putc('\n');
}

/* The memory file at the cache's path, or none, as the cache's text. */
static void load_memory(profile_backing_t backing)
{
    const ProfileMemoryFile *file = memory_file(profiles.path);
    uint32_t length = file != NULL ? file->length : 0;

    if (file != NULL) {
        memcpy(profiles.text.bytes, profiles.arena + file->start, length);
    }
    profile_text_init(&profiles.text, profiles.text.bytes, PROFILE_TEXT_CAPACITY, length);
    profiles.backing = backing;
    profiles.missing = file != NULL ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
    profiles.from_file = false;
    profiles.dirty = false;
}

/*
 * The cache's text written to its file: made from it, or written over it.
 * One read from a file that has gone since is made again, and that says 2
 * (Q71INI rewritten); one that never had a file makes it, saying nothing
 * (Q71INI names: the flush of a file a write made). A stand-in the drive
 * cannot take stays in memory, where its text is already.
 *
 * @return The error a flush is to leave, or ERROR_SUCCESS for none
 */
static DWORD write_back(void)
{
    bool existed;
    DWORD error;

    if (!profiles.cached || !profiles.dirty || profiles.backing == ProfileBackingMemory) {
        return ERROR_SUCCESS;
    }
    if (volume_epoch((uint8_t) profiles.path[0]) != profiles.epoch) {
        log_line(profiles.path, ": its changes are lost, its drive went away");
        profiles.cached = false;
        return ERROR_SUCCESS;
    }
    /* Nothing half written may be read as the file: the cache is let go while it waits. */
    profiles.cached = false;
    error = kernel32_file_store(profiles.path, profiles.text.bytes, profiles.text.length, &existed,
                                &profiles.open);
    profiles.cached = true;
    if (error != ERROR_SUCCESS) {
        if (profiles.backing == ProfileBackingStandIn) {
            profiles.dirty = false;
            return ERROR_SUCCESS;
        }
        return error;
    }
    profiles.dirty = false;
    profiles.backing = ProfileBackingDisk;
    profiles.missing = ERROR_SUCCESS;
    if (profiles.from_file && !existed) {
        return ERROR_FILE_NOT_FOUND;
    }
    profiles.from_file = true;

    return ERROR_SUCCESS;
}

/*
 * Q78PROF tpoll: Windows 95 wrote a changed cache back on its own, with no
 * call between, within half a second (503 and 506 ms); a child's change was
 * in the file a second after its exit, and was not written at the exit
 * itself (k_after_exit: there in one run, not in the other). A program sees
 * a file only through a request of its drive, so the write-back waits for
 * the first request of the cache's drive once PROFILE_WRITE_BACK_TICKS have
 * passed since the cache changed (PROVISIONAL: since its first change or its
 * last). It never waits for the lock, and never runs for a thread holding a
 * slot, so the lock is still taken before any slot; the write-back's own
 * requests find the lock taken and pass.
 */
void k32_profile_catch_up(uint32_t letter)
{
    if (profiles.busy || !profiles.cached || !profiles.dirty ||
        (profiles.path[0] | 0x20U) != (letter | 0x20U) ||
        scheduler_ticks() - profiles.dirty_since < PROFILE_WRITE_BACK_TICKS ||
        thread_current()->wait.volume_slot != NULL) {
        return;
    }
    lock();
    (void) write_back();
    unlock();
}

/*
 * The cache made to hold the file at @p path, unless it does already: the
 * file it held written back first if it changed (PROVISIONAL: B4), and the
 * text read from the drive when one serves it, else from memory.
 *
 * @return The error the call is to leave: 2 or 3 for a file that is not
 *         there, ERROR_SUCCESS for none
 */
static DWORD load(const char *path)
{
    uint32_t length;
    uint32_t size;
    DWORD error;

    if (profiles.cached && profiles.backing != ProfileBackingMemory &&
        volume_epoch((uint8_t) profiles.path[0]) != profiles.epoch) {
        if (profiles.dirty) {
            log_line(profiles.path, ": its changes are lost, its drive went away");
        }
        profiles.cached = false;
    }
    /*
     * Kept in memory, a drive being there without a volume: it may have one
     * since, as the disk Setup has just formatted has, so the file is asked
     * for there again. Every write to such a text is in memory already.
     */
    if (profiles.cached && profiles.backing == ProfileBackingMemory &&
        volume_exists((uint8_t) profiles.path[0])) {
        profiles.cached = false;
    }
    if (profiles.cached && strcmp(profiles.path, path) == 0) {
        return ERROR_SUCCESS;
    }
    (void) write_back();
    profiles.cached = false;
    memcpy(profiles.path, path, strlen(path) + 1);
    profiles.epoch = volume_epoch((uint8_t) path[0]);
    error =
        kernel32_file_load(path, profiles.text.bytes, PROFILE_CUT, &length, &size, &profiles.open);
    if (error == ERROR_SUCCESS) {
        profile_text_init(&profiles.text, profiles.text.bytes, PROFILE_TEXT_CAPACITY, length);
        profiles.backing = ProfileBackingDisk;
        profiles.missing = ERROR_SUCCESS;
        profiles.from_file = true;
        profiles.dirty = false;
        profiles.cached = true;
        return ERROR_SUCCESS;
    }
    if (error == ERROR_NOT_READY && volume_exists((uint8_t) path[0]) && memory_file(path) == NULL) {
        profile_text_init(&profiles.text, profiles.text.bytes, PROFILE_TEXT_CAPACITY, 0);
        profiles.backing = ProfileBackingNoMedium;
        profiles.missing = ERROR_SUCCESS;
        profiles.from_file = false;
        profiles.dirty = false;
        profiles.cached = true;
        return ERROR_SUCCESS;
    }
    if ((error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) &&
        memory_file(path) == NULL) {
        profile_text_init(&profiles.text, profiles.text.bytes, PROFILE_TEXT_CAPACITY, 0);
        profiles.backing = ProfileBackingDisk;
        profiles.missing = error;
        profiles.from_file = false;
        profiles.dirty = false;
        profiles.cached = true;
        return error;
    }
    load_memory(error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND
                    ? ProfileBackingStandIn
                    : ProfileBackingMemory);
    profiles.cached = true;

    return ERROR_SUCCESS;
}

/* A call's error, left only when it says something. */
static void say(DWORD error)
{
    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
    }
}

/*
 * Whether a write may change the cache's text: not on a drive whose
 * directory is not there (Q71INI nodir), nor on a drive with no medium,
 * which says so (Q77DRV ini_set: 21). A file read cut takes writes the text
 * has room for, and loses its end at the write-back (Q78PROF w_first).
 */
static bool writable(void)
{
    if (profiles.backing == ProfileBackingNoMedium) {
        thread_set_last_error(ERROR_NOT_READY);
        return false;
    }

    return !(profiles.backing == ProfileBackingDisk && profiles.missing == ERROR_PATH_NOT_FOUND);
}

/*
 * A file that a write starts is there at once, as long as its text is by
 * then, with every byte still zero until the text is written back (Q113INI
 * written). So a program can delete what it has just written. When the
 * drive cannot take it, the write-back tells.
 */
static void make_file(void)
{
    uint8_t *zeros = profiles.scratch->rest;
    uint32_t length = profiles.text.length;
    bool existed;

    memset(zeros, 0, length);
    profiles.cached = false;

    DWORD error = kernel32_file_store(profiles.path, zeros, length, &existed, &profiles.open);

    profiles.cached = true;
    if (error == ERROR_SUCCESS) {
        profiles.missing = ERROR_SUCCESS;
        profiles.from_file = true;
    }
}

/*
 * What a write changed kept: in memory at once, or in the cache until it is
 * written back. Any write leaves the cache to be written back, even one
 * that changed nothing (Q71INI delete_new: the file is there after the
 * flush). When it cannot be kept, the file is as it was. A change the text
 * had no room for changed nothing, so a cache's earlier writes still wait
 * for their write-back (Q78PROF w_last: refused, the file kept whole).
 */
static void changed(void)
{
    if (!profiles.dirty) {
        profiles.dirty = true;
        profiles.dirty_since = scheduler_ticks();
    }
    if (profiles.backing == ProfileBackingDisk && profiles.missing == ERROR_FILE_NOT_FOUND) {
        make_file();
    }
}

static bool keep(bool done)
{
    if (profiles.backing == ProfileBackingDisk) {
        if (done) {
            changed();
        }
        return done;
    }
    if (done && memory_store(profiles.path, profiles.text.bytes, profiles.text.length)) {
        if (profiles.backing == ProfileBackingStandIn) {
            changed();
        }
        return true;
    }
    if (profiles.backing == ProfileBackingMemory || profiles.backing == ProfileBackingStandIn) {
        load_memory(profiles.backing);
    } else {
        profiles.cached = false;
    }

    return false;
}

static bool copy_name(char *out, const char *pointer)
{
    return pointer != NULL && process_user_string(out, PROFILE_NAME_SIZE, pointer) == UserAccessOk;
}

static DWORD copy_out(char *destination, const void *source, uint32_t count, DWORD answer)
{
    return process_copy_out(destination, source, count) ? answer : 0;
}

/* The default, without its trailing spaces, as much of it as fits. */
static DWORD copy_default(const char *lpDefault, char *lpReturnedString, uint32_t size)
{
    char *fallback = (char *) profiles.scratch->rest;
    uint32_t length;

    if (lpDefault == NULL ||
        process_user_string(fallback, sizeof(profiles.scratch->rest), lpDefault) != UserAccessOk) {
        return 0;
    }
    length = (uint32_t) strlen(fallback);
    while (length > 0 && fallback[length - 1] == ' ') {
        length--;
    }
    if (length > size - 1) {
        length = size - 1;
    }
    fallback[length] = '\0';

    return copy_out(lpReturnedString, fallback, length + 1, length);
}

static UINT get_int(const char *lpAppName, const char *lpKeyName, LONG nDefault,
                    const char *lpFileName)
{
    char path[FILE_PATH_MAX];
    ProfileSpan value;

    if (!copy_name(profiles.scratch->section, lpAppName) ||
        !copy_name(profiles.scratch->key, lpKeyName) || !path_of(lpFileName, false, path)) {
        return (UINT) nDefault;
    }
    say(load(path));
    /* Q53GAME blank, Q71INI e: a value with nothing in it is no number, and gives the default. */
    if (!profile_text_value(&profiles.text, profiles.scratch->section, profiles.scratch->key,
                            &value) ||
        value.length == 0) {
        return (UINT) nDefault;
    }
    value = profile_unquote(&profiles.text, value);

    return (UINT) profile_int(profiles.text.bytes + value.start, value.length);
}

static DWORD get_string(const char *lpAppName, const char *lpKeyName, const char *lpDefault,
                        char *lpReturnedString, DWORD nSize, const char *lpFileName)
{
    char path[FILE_PATH_MAX];
    uint8_t *answer = profiles.scratch->rest;
    uint32_t size = nSize < sizeof(profiles.scratch->rest) ? nSize : sizeof(profiles.scratch->rest);
    uint32_t extent;
    uint32_t length;
    ProfileSpan value;

    if (size == 0) {
        return 0;
    }
    if (!path_of(lpFileName, false, path)) {
        return copy_default(lpDefault, lpReturnedString, size);
    }
    say(load(path));
    if (profiles.backing == ProfileBackingNoMedium) {
        thread_set_last_error(ERROR_ACCESS_DENIED);
    }
    if (lpAppName == NULL) {
        length = profile_text_sections(&profiles.text, answer, size, &extent);
        return copy_out(lpReturnedString, answer, extent, length);
    }
    if (!copy_name(profiles.scratch->section, lpAppName)) {
        return 0;
    }
    if (lpKeyName == NULL) {
        if (!profile_text_has_section(&profiles.text, profiles.scratch->section)) {
            return copy_default(lpDefault, lpReturnedString, size);
        }
        length =
            profile_text_keys(&profiles.text, profiles.scratch->section, answer, size, &extent);
        return copy_out(lpReturnedString, answer, extent, length);
    }
    if (!copy_name(profiles.scratch->key, lpKeyName) ||
        !profile_text_value(&profiles.text, profiles.scratch->section, profiles.scratch->key,
                            &value)) {
        return copy_default(lpDefault, lpReturnedString, size);
    }
    value = profile_unquote(&profiles.text, value);
    length = profile_copy(profiles.text.bytes + value.start, value.length, answer, size);

    return copy_out(lpReturnedString, answer, length + 1, length);
}

/*
 * The flush: the cache's text written back if it is this file's, and let go,
 * so the next call reads the file again (Q71INI after_flush). It answers
 * FALSE, saying only what the write-back found (Q71INI rewritten: 2).
 */
static BOOL flush(const char *lpFileName)
{
    char path[FILE_PATH_MAX];

    if (path_of(lpFileName, true, path) && profiles.cached && strcmp(profiles.path, path) == 0) {
        say(write_back());
        profiles.cached = false;
    }

    return FALSE;
}

/* The value a write gives its key: a text, or a structure's bytes, kept as digits. */
typedef struct ProfileValue
{
    const void *bytes;
    bool structure;
    uint32_t size;
} ProfileValue;

/* The value as a text in the scratch, a structure's bytes read into the end of the room. */
static bool take_value(const ProfileValue *from, char *out, uint32_t room)
{
    if (!from->structure) {
        return process_user_string(out, room, from->bytes) == UserAccessOk;
    }

    uint8_t *bytes = (uint8_t *) out + room - from->size;

    if (PROFILE_STRUCT_TEXT_SIZE(from->size) > room ||
        !process_copy_in(bytes, from->bytes, from->size)) {
        return false;
    }
    profile_struct_text(bytes, from->size, out);

    return true;
}

static BOOL write_value(const char *lpAppName, const char *lpKeyName, const ProfileValue *from,
                        const char *lpFileName)
{
    char path[FILE_PATH_MAX];
    char *value = (char *) profiles.scratch->rest;

    if (lpAppName == NULL && lpKeyName == NULL && from->bytes == NULL) {
        return flush(lpFileName);
    }
    if (!copy_name(profiles.scratch->section, lpAppName) || !path_of(lpFileName, true, path)) {
        return FALSE;
    }
    say(load(path));
    if (!writable()) {
        return FALSE;
    }
    if (lpKeyName == NULL) {
        profile_text_delete_section(&profiles.text, profiles.scratch->section);
        return keep(true) ? TRUE : FALSE;
    }
    if (!copy_name(profiles.scratch->key, lpKeyName)) {
        return FALSE;
    }
    if (from->bytes == NULL) {
        profile_text_delete_key(&profiles.text, profiles.scratch->section, profiles.scratch->key);
        return keep(true) ? TRUE : FALSE;
    }
    if (!take_value(from, value, sizeof(profiles.scratch->rest))) {
        return FALSE;
    }

    return keep(profile_text_set(&profiles.text, profiles.scratch->section, profiles.scratch->key,
                                 value))
               ? TRUE
               : FALSE;
}

static BOOL write_string(const char *lpAppName, const char *lpKeyName, const char *lpString,
                         const char *lpFileName)
{
    ProfileValue value = {.bytes = lpString};

    return write_value(lpAppName, lpKeyName, &value, lpFileName);
}

bool k32_win_ini_write(const char *section, const char *key, const char *value)
{
    char path[FILE_PATH_MAX];
    char *rest = (char *) profiles.scratch->rest;
    bool kept = false;

    if (strlen(section) >= PROFILE_NAME_SIZE || strlen(key) >= PROFILE_NAME_SIZE ||
        strlen(value) >= sizeof(profiles.scratch->rest) || !path_of(NULL, true, path)) {
        return false;
    }

    lock();
    memcpy(profiles.scratch->section, section, strlen(section) + 1U);
    memcpy(profiles.scratch->key, key, strlen(key) + 1U);
    memcpy(rest, value, strlen(value) + 1U);
    (void) load(path);
    if (writable()) {
        kept = keep(profile_text_set(&profiles.text, profiles.scratch->section,
                                     profiles.scratch->key, rest));
    }
    unlock();

    return kept;
}

bool k32_win_ini_read(const char *section, const char *key, char *out, uint32_t size)
{
    char path[FILE_PATH_MAX];
    ProfileSpan value;
    bool found = false;

    if (size == 0 || strlen(section) >= PROFILE_NAME_SIZE || strlen(key) >= PROFILE_NAME_SIZE ||
        !path_of(NULL, false, path)) {
        return false;
    }

    lock();
    memcpy(profiles.scratch->section, section, strlen(section) + 1U);
    memcpy(profiles.scratch->key, key, strlen(key) + 1U);
    (void) load(path);
    if (profile_text_value(&profiles.text, profiles.scratch->section, profiles.scratch->key,
                           &value)) {
        value = profile_unquote(&profiles.text, value);
        (void) profile_copy(profiles.text.bytes + value.start, value.length, (uint8_t *) out, size);
        found = true;
    }
    unlock();

    return found;
}

UINT WINAPI k32_GetProfileIntA(const char *lpAppName, const char *lpKeyName, LONG nDefault)
{
    lock();

    UINT answer = get_int(lpAppName, lpKeyName, nDefault, NULL);

    unlock();

    return answer;
}

DWORD WINAPI k32_GetProfileStringA(const char *lpAppName, const char *lpKeyName,
                                   const char *lpDefault, char *lpReturnedString, DWORD nSize)
{
    lock();

    DWORD answer = get_string(lpAppName, lpKeyName, lpDefault, lpReturnedString, nSize, NULL);

    unlock();

    return answer;
}

BOOL WINAPI k32_WriteProfileStringA(const char *lpAppName, const char *lpKeyName,
                                    const char *lpString)
{
    lock();

    BOOL answer = write_string(lpAppName, lpKeyName, lpString, NULL);

    unlock();

    return answer;
}

UINT WINAPI k32_GetPrivateProfileIntA(const char *lpAppName, const char *lpKeyName, LONG nDefault,
                                      const char *lpFileName)
{
    lock();

    UINT answer = get_int(lpAppName, lpKeyName, nDefault, lpFileName);

    unlock();

    return answer;
}

DWORD WINAPI k32_GetPrivateProfileStringA(const char *lpAppName, const char *lpKeyName,
                                          const char *lpDefault, char *lpReturnedString,
                                          DWORD nSize, const char *lpFileName)
{
    lock();

    DWORD answer = get_string(lpAppName, lpKeyName, lpDefault, lpReturnedString, nSize, lpFileName);

    unlock();

    return answer;
}

BOOL WINAPI k32_WritePrivateProfileStringA(const char *lpAppName, const char *lpKeyName,
                                           const char *lpString, const char *lpFileName)
{
    lock();

    BOOL answer = write_string(lpAppName, lpKeyName, lpString, lpFileName);

    unlock();

    return answer;
}

static bool readable_or_null(const char *text)
{
    return text == NULL || process_user_string_readable(text, PROFILE_SCRATCH_SIZE);
}

/*
 * What is checked before the file is looked for, saying 87: that the texts can
 * be read and the size fits 16 bits (PROVISIONAL). The file is WIN.INI for an
 * empty name too.
 */
static bool struct_arguments(const char *section, const char *key, UINT size, const char **file)
{
    char first = '\0';

    if (size > 0xFFFFU || !readable_or_null(section) || !readable_or_null(key) ||
        !readable_or_null(*file)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return false;
    }
    if (*file != NULL && process_copy_in(&first, *file, 1) && first == '\0') {
        *file = NULL;
    }

    return true;
}

BOOL WINAPI k32_WritePrivateProfileStructA(const char *lpszSection, const char *lpszKey,
                                           const void *lpStruct, UINT uSizeStruct,
                                           const char *szFile)
{
    ProfileValue value = {.bytes = lpStruct, .structure = true, .size = uSizeStruct};

    if (!struct_arguments(lpszSection, lpszKey, uSizeStruct, &szFile)) {
        return FALSE;
    }

    lock();

    BOOL answer = write_value(lpszSection, lpszKey, &value, szFile);

    unlock();

    return answer;
}

/* The key's value as a structure of just this size; a wrong sum leaves the bytes all the same. */
static BOOL get_struct(const char *lpszSection, const char *lpszKey, void *lpStruct, UINT size,
                       const char *szFile)
{
    char path[FILE_PATH_MAX];
    uint8_t *bytes = profiles.scratch->rest;
    ProfileSpan value;

    if (!copy_name(profiles.scratch->section, lpszSection) ||
        !copy_name(profiles.scratch->key, lpszKey) || !path_of(szFile, false, path)) {
        return FALSE;
    }
    say(load(path));
    if (!profile_text_value(&profiles.text, profiles.scratch->section, profiles.scratch->key,
                            &value)) {
        return FALSE;
    }
    value = profile_unquote(&profiles.text, value);
    if (value.length != 2U * (size + 1U)) {
        return FALSE;
    }

    bool summed = profile_struct_bytes(profiles.text.bytes + value.start, size, bytes);

    return process_copy_out(lpStruct, bytes, size) && summed ? TRUE : FALSE;
}

BOOL WINAPI k32_GetPrivateProfileStructA(const char *lpszSection, const char *lpszKey,
                                         void *lpStruct, UINT uSizeStruct, const char *szFile)
{
    if (!struct_arguments(lpszSection, lpszKey, uSizeStruct, &szFile)) {
        return FALSE;
    }
    if (lpStruct != NULL && !process_user_writable(lpStruct, 1)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return FALSE;
    }

    lock();

    BOOL answer = get_struct(lpszSection, lpszKey, lpStruct, uSizeStruct, szFile);

    unlock();

    return answer;
}

/*
 * GetPrivateProfileSectionA: the section's keys with their values. A size of
 * 0x8000 or more gets one NUL and 0, the error kept (Q78PROF sec 32768, 65535;
 * Q71INI's 65,000).
 */
static DWORD get_section(const char *lpAppName, char *lpReturnedString, DWORD nSize,
                         const char *lpFileName)
{
    char path[FILE_PATH_MAX];
    uint8_t *answer = profiles.scratch->rest;
    uint32_t extent;
    uint32_t length;

    if (nSize >= 0x8000U) {
        return copy_out(lpReturnedString, "", 1, 0);
    }
    if (nSize == 0 || !copy_name(profiles.scratch->section, lpAppName) ||
        !path_of(lpFileName, false, path)) {
        return 0;
    }
    say(load(path));
    /* PROVISIONAL: as GetPrivateProfileStringA on a drive with no medium. */
    if (profiles.backing == ProfileBackingNoMedium) {
        thread_set_last_error(ERROR_ACCESS_DENIED);
    }
    length =
        profile_text_section(&profiles.text, profiles.scratch->section, answer, nSize, &extent);

    return copy_out(lpReturnedString, answer, extent, length);
}

/*
 * WritePrivateProfileSectionA: the section's lines replaced by the strings
 * given, NUL after each and one more at the end (profile_text_set_section);
 * NULL deletes the section (Q78PROF ws_null).
 */
static BOOL write_section(const char *lpAppName, const char *lpString, const char *lpFileName)
{
    char path[FILE_PATH_MAX];
    uint8_t *lines = profiles.scratch->rest;
    uint32_t length = 0;

    if (lpString == NULL) {
        return write_string(lpAppName, NULL, NULL, lpFileName);
    }
    if (!copy_name(profiles.scratch->section, lpAppName) || !path_of(lpFileName, true, path)) {
        return FALSE;
    }
    for (;;) {
        uint32_t room = sizeof(profiles.scratch->rest) - length;

        if (room < 2 ||
            process_user_string((char *) lines + length, room, lpString + length) != UserAccessOk) {
            return FALSE;
        }

        uint32_t entry = (uint32_t) strlen((const char *) lines + length);

        length += entry + 1;
        if (entry == 0) {
            break;
        }
    }
    say(load(path));
    if (!writable()) {
        return FALSE;
    }

    return keep(profile_text_set_section(&profiles.text, profiles.scratch->section, lines, length))
               ? TRUE
               : FALSE;
}

DWORD WINAPI k32_GetPrivateProfileSectionA(const char *lpAppName, char *lpReturnedString,
                                           DWORD nSize, const char *lpFileName)
{
    lock();

    DWORD answer = get_section(lpAppName, lpReturnedString, nSize, lpFileName);

    unlock();

    return answer;
}

/* The sections' names, as GetPrivateProfileStringA lists them (Q71INI names lines). */
DWORD WINAPI k32_GetPrivateProfileSectionNamesA(char *lpszReturnBuffer, DWORD nSize,
                                                const char *lpFileName)
{
    lock();

    DWORD answer = get_string(NULL, NULL, NULL, lpszReturnBuffer, nSize, lpFileName);

    unlock();

    return answer;
}

BOOL WINAPI k32_WritePrivateProfileSectionA(const char *lpAppName, const char *lpString,
                                            const char *lpFileName)
{
    lock();

    BOOL answer = write_section(lpAppName, lpString, lpFileName);

    unlock();

    return answer;
}

DWORD WINAPI k32_GetProfileSectionA(const char *lpAppName, char *lpReturnedString, DWORD nSize)
{
    lock();

    DWORD answer = get_section(lpAppName, lpReturnedString, nSize, NULL);

    unlock();

    return answer;
}

BOOL WINAPI k32_WriteProfileSectionA(const char *lpAppName, const char *lpString)
{
    lock();

    BOOL answer = write_section(lpAppName, lpString, NULL);

    unlock();

    return answer;
}

/*
 * Before a drive is unmounted, the cache's text written back if its file is
 * there, and let go: on init's thread, which the unmount waits on anyway.
 */
void k32_profile_drive_closing(uint32_t letter)
{
    lock();
    if (profiles.cached && profiles.backing != ProfileBackingMemory &&
        (profiles.path[0] == (char) letter || profiles.path[0] == (char) (letter - 'a' + 'A'))) {
        (void) write_back();
        profiles.cached = false;
    }
    unlock();
}

static bool take(PhysAllocator *allocator, uint32_t size, void **out)
{
    PhysRange range;

    if (phys_allocate_aligned_range(allocator, size, PHYS_FRAME_SIZE, &range) != PhysOk) {
        return false;
    }
    *out = phys_to_virt(range.base);

    return true;
}

/*
 * Windows 95 read its SYSTEM.INI from C:\WINDOWS. The boot carries it as a
 * module, and its text is that file's in memory before any program runs
 * (ADR-174); WIN.INI's starts empty.
 */
bool k32_profiles_boot(PhysAllocator *allocator, const uint8_t *system_ini, uint32_t size)
{
    void *cache;

    if (!take(allocator, PROFILE_TEXT_CAPACITY, &cache) ||
        !take(allocator, sizeof(ProfileScratch), (void **) &profiles.scratch) ||
        !take(allocator, PROFILE_ARENA_SIZE, (void **) &profiles.arena)) {
        return false;
    }
    wait_queue_init(&profiles.waiters);
    profile_text_init(&profiles.text, cache, PROFILE_TEXT_CAPACITY, 0);
    if (!memory_store(WIN_INI_PATH, NULL, 0)) {
        return false;
    }

    return system_ini == NULL ||
           memory_store(K32_SYSTEM_INI_PATH, system_ini, size < PROFILE_CUT ? size : PROFILE_CUT);
}
