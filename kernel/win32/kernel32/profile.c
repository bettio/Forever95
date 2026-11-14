/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "file_path.h"
#include "libk.h"
#include "physmap.h"
#include "process.h"
#include "profile.h"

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
 * Files live in memory, one text a name, kept for the boot as they are
 * written: WIN.INI from the start, empty, and SYSTEM.INI from the boot's
 * module. None of their calls touches the last error.
 */

/* What a file's text may grow to in the cache, past the cut it is read with (PROVISIONAL). */
#define PROFILE_TEXT_CAPACITY 0x20000U
/* The names, values and defaults a call copies in, and the lists it answers with. */
#define PROFILE_SCRATCH_SIZE 0x20000U
#define PROFILE_NAME_SIZE 1024U
/* The texts of the files kept in memory, and how many there may be (PROVISIONAL). */
#define PROFILE_ARENA_SIZE 0x20000U
#define PROFILE_MEMORY_FILES 16U
#define WIN_INI_PATH "C:\\WINDOWS\\WIN.INI"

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
} profiles;

static char file_name[FILE_PATH_MAX];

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
 * directory, and NULL is WIN.INI.
 */
static bool path_of(const char *name, char *path)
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
    if (file_path_full(bare ? "C:\\WINDOWS" : process_current_directory(), file_name, path,
                       &part) != FilePathOk) {
        return false;
    }
    upper(path);

    return true;
}

/* The cache made to hold the file at @p path, unless it does already. */
static void load(const char *path)
{
    if (profiles.cached && strcmp(profiles.path, path) == 0) {
        return;
    }

    const ProfileMemoryFile *file = memory_file(path);
    uint32_t length = file != NULL ? file->length : 0;

    if (file != NULL) {
        memcpy(profiles.text.bytes, profiles.arena + file->start, length);
    }
    profile_text_init(&profiles.text, profiles.text.bytes, PROFILE_TEXT_CAPACITY, length);
    memcpy(profiles.path, path, strlen(path) + 1);
    profiles.cached = true;
}

/* What a write changed kept; when it cannot be, the file as it was. */
static bool keep(bool changed)
{
    if (changed && memory_store(profiles.path, profiles.text.bytes, profiles.text.length)) {
        return true;
    }
    profiles.cached = false;
    load(profiles.path);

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
        !copy_name(profiles.scratch->key, lpKeyName) || !path_of(lpFileName, path)) {
        return (UINT) nDefault;
    }
    load(path);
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
    if (!path_of(lpFileName, path)) {
        return copy_default(lpDefault, lpReturnedString, size);
    }
    load(path);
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

static BOOL write_string(const char *lpAppName, const char *lpKeyName, const char *lpString,
                         const char *lpFileName)
{
    char path[FILE_PATH_MAX];
    char *value = (char *) profiles.scratch->rest;

    /* The flush: WritePrivateProfileStringA(NULL, NULL, NULL, file) answers FALSE (Q71INI). */
    if (lpAppName == NULL && lpKeyName == NULL && lpString == NULL) {
        if (path_of(lpFileName, path) && profiles.cached && strcmp(profiles.path, path) == 0) {
            profiles.cached = false;
        }
        return FALSE;
    }
    if (!copy_name(profiles.scratch->section, lpAppName) || !path_of(lpFileName, path)) {
        return FALSE;
    }
    load(path);
    if (lpKeyName == NULL) {
        if (!profile_text_has_section(&profiles.text, profiles.scratch->section)) {
            return TRUE;
        }
        profile_text_delete_section(&profiles.text, profiles.scratch->section);
        return keep(true) ? TRUE : FALSE;
    }
    if (!copy_name(profiles.scratch->key, lpKeyName)) {
        return FALSE;
    }
    if (lpString == NULL) {
        uint32_t before = profiles.text.length;

        profile_text_delete_key(&profiles.text, profiles.scratch->section, profiles.scratch->key);
        /* Deleting what is not there changes nothing and is TRUE (Q53GAME del_none). */
        return profiles.text.length == before || keep(true) ? TRUE : FALSE;
    }
    if (process_user_string(value, sizeof(profiles.scratch->rest), lpString) != UserAccessOk) {
        return FALSE;
    }

    return keep(profile_text_set(&profiles.text, profiles.scratch->section, profiles.scratch->key,
                                 value))
               ? TRUE
               : FALSE;
}

UINT WINAPI k32_GetProfileIntA(const char *lpAppName, const char *lpKeyName, LONG nDefault)
{
    return get_int(lpAppName, lpKeyName, nDefault, NULL);
}

DWORD WINAPI k32_GetProfileStringA(const char *lpAppName, const char *lpKeyName,
                                   const char *lpDefault, char *lpReturnedString, DWORD nSize)
{
    return get_string(lpAppName, lpKeyName, lpDefault, lpReturnedString, nSize, NULL);
}

BOOL WINAPI k32_WriteProfileStringA(const char *lpAppName, const char *lpKeyName,
                                    const char *lpString)
{
    return write_string(lpAppName, lpKeyName, lpString, NULL);
}

UINT WINAPI k32_GetPrivateProfileIntA(const char *lpAppName, const char *lpKeyName, LONG nDefault,
                                      const char *lpFileName)
{
    return get_int(lpAppName, lpKeyName, nDefault, lpFileName);
}

DWORD WINAPI k32_GetPrivateProfileStringA(const char *lpAppName, const char *lpKeyName,
                                          const char *lpDefault, char *lpReturnedString,
                                          DWORD nSize, const char *lpFileName)
{
    return get_string(lpAppName, lpKeyName, lpDefault, lpReturnedString, nSize, lpFileName);
}

BOOL WINAPI k32_WritePrivateProfileStringA(const char *lpAppName, const char *lpKeyName,
                                           const char *lpString, const char *lpFileName)
{
    return write_string(lpAppName, lpKeyName, lpString, lpFileName);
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
    profile_text_init(&profiles.text, cache, PROFILE_TEXT_CAPACITY, 0);
    if (!memory_store(WIN_INI_PATH, NULL, 0)) {
        return false;
    }

    return system_ini == NULL ||
           memory_store(K32_SYSTEM_INI_PATH, system_ini, size < PROFILE_CUT ? size : PROFILE_CUT);
}
