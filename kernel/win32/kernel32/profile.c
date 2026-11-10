/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "file_path.h"
#include "libk.h"
#include "process.h"
#include "profile.h"

/*
 * The profile calls, WIN.INI's and the private files', over profiles that
 * live for the boot (ADR-105, ADR-157). Windows 95's answers are Q18RES's
 * and Q53GAME's: a missing key reads as the default, its trailing spaces
 * off, a NULL default leaves the buffer alone, a NULL key lists the
 * section's keys (or gives the default when there is no such section), a
 * NULL section lists the sections, a value loses its outer quotes, and a
 * NULL value or key deletes. None of them touches the last error. A
 * section or key name too long to copy names nothing.
 */

/* How many private files a boot can hold at once (PROVISIONAL). */
#define PRIVATE_PROFILES 4U

typedef struct PrivateProfile
{
    bool used;
    char path[FILE_PATH_MAX];
    Profile profile;
} PrivateProfile;

static Profile profile;
static bool profile_ready;
static PrivateProfile private_profiles[PRIVATE_PROFILES];

/* The largest answer built at once; a larger buffer gets no more than this. */
static char answer[PROFILE_ENTRIES * PROFILE_NAME_SIZE];
static char fallback[PROFILE_VALUE_SIZE];
static char value_copy[PROFILE_VALUE_SIZE];
static char file_name[FILE_PATH_MAX];
static char file_path[FILE_PATH_MAX];

static Profile *private_profile(const char *path, bool create);

static Profile *win_ini(void)
{
    if (!profile_ready) {
        profile_init(&profile);
        profile_ready = true;
    }

    return &profile;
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
 * The profile a file name names. A bare name is in the Windows directory, as
 * Windows 95 looks for it; WIN.INI there is WIN.INI itself. A new name takes
 * a free store only when it is to be written (@p create), so reading a file
 * nobody wrote gives defaults; a NULL name is WIN.INI.
 */
static Profile *profile_named(const char *name, bool create)
{
    int32_t part;
    bool bare = true;

    if (name == NULL) {
        return win_ini();
    }
    if (process_user_string(file_name, sizeof(file_name), name) != UserAccessOk) {
        return NULL;
    }
    for (const char *at = file_name; *at != '\0'; at++) {
        if (*at == '\\' || *at == '/' || *at == ':') {
            bare = false;
        }
    }
    if (file_path_full(bare ? "C:\\WINDOWS" : "C:\\", file_name, file_path, &part) != FilePathOk) {
        return NULL;
    }
    upper(file_path);
    if (strcmp(file_path, "C:\\WINDOWS\\WIN.INI") == 0) {
        return win_ini();
    }

    return private_profile(file_path, create);
}

/* The store of a private file, by its full path in capitals. */
static Profile *private_profile(const char *path, bool create)
{
    PrivateProfile *free_slot = NULL;

    for (uint32_t i = 0; i < PRIVATE_PROFILES; i++) {
        if (private_profiles[i].used && strcmp(private_profiles[i].path, path) == 0) {
            return &private_profiles[i].profile;
        }
        if (!private_profiles[i].used && free_slot == NULL) {
            free_slot = &private_profiles[i];
        }
    }
    if (!create || free_slot == NULL) {
        return NULL;
    }
    free_slot->used = true;
    memcpy(free_slot->path, path, strlen(path) + 1);
    profile_init(&free_slot->profile);

    return &free_slot->profile;
}

static bool copy_name(char *out, const char *pointer)
{
    return pointer != NULL && process_user_string(out, PROFILE_NAME_SIZE, pointer) == UserAccessOk;
}

static UINT get_int(const Profile *store, const char *lpAppName, const char *lpKeyName,
                    LONG nDefault)
{
    char section[PROFILE_NAME_SIZE];
    char key[PROFILE_NAME_SIZE];

    if (store == NULL || !copy_name(section, lpAppName) || !copy_name(key, lpKeyName)) {
        return (UINT) nDefault;
    }

    const char *value = profile_get(store, section, key);

    /* Q53GAME blank: a value with nothing in it is no number, and gives the default. */
    if (value == NULL || value[0] == '\0') {
        return (UINT) nDefault;
    }
    memcpy(value_copy, value, strlen(value) + 1);
    profile_unquote(value_copy, (uint32_t) strlen(value_copy));

    return (UINT) profile_int(value_copy);
}

static DWORD copy_default(const char *lpDefault, char *lpReturnedString, uint32_t size)
{
    uint32_t length;

    if (lpDefault == NULL ||
        process_user_string(fallback, sizeof(fallback), lpDefault) != UserAccessOk) {
        return 0;
    }
    length = (uint32_t) strlen(fallback);
    while (length > 0 && fallback[length - 1] == ' ') {
        length--;
    }
    fallback[length] = '\0';
    length = profile_copy(fallback, answer, size);

    return process_copy_out(lpReturnedString, answer, length + 1) ? length : 0;
}

static DWORD get_string(const Profile *store, const char *lpAppName, const char *lpKeyName,
                        const char *lpDefault, char *lpReturnedString, DWORD nSize)
{
    char section[PROFILE_NAME_SIZE];
    char key[PROFILE_NAME_SIZE];
    uint32_t size = nSize < sizeof(answer) ? nSize : sizeof(answer);
    uint32_t length;

    if (size == 0) {
        return 0;
    }
    if (store == NULL) {
        return copy_default(lpDefault, lpReturnedString, size);
    }

    if (lpAppName == NULL) {
        length = profile_sections(store, answer, size);
        return process_copy_out(lpReturnedString, answer, length + 1) ? length : 0;
    }
    if (!copy_name(section, lpAppName)) {
        return 0;
    }
    if (lpKeyName == NULL) {
        if (!profile_has_section(store, section)) {
            return copy_default(lpDefault, lpReturnedString, size);
        }
        length = profile_keys(store, section, answer, size);
        return process_copy_out(lpReturnedString, answer, length + 1) ? length : 0;
    }

    const char *value = copy_name(key, lpKeyName) ? profile_get(store, section, key) : NULL;

    if (value == NULL) {
        return copy_default(lpDefault, lpReturnedString, size);
    }
    memcpy(value_copy, value, strlen(value) + 1);
    profile_unquote(value_copy, (uint32_t) strlen(value_copy));
    length = profile_copy(value_copy, answer, size);

    return process_copy_out(lpReturnedString, answer, length + 1) ? length : 0;
}

static BOOL write_string(Profile *store, const char *lpAppName, const char *lpKeyName,
                         const char *lpString)
{
    char section[PROFILE_NAME_SIZE];
    char key[PROFILE_NAME_SIZE];
    char value[PROFILE_VALUE_SIZE];

    if (store == NULL || !copy_name(section, lpAppName)) {
        return FALSE;
    }

    if (lpKeyName == NULL) {
        profile_delete_section(store, section);
        return TRUE;
    }

    if (!copy_name(key, lpKeyName)) {
        return FALSE;
    }

    if (lpString == NULL) {
        profile_delete_key(store, section, key);
        return TRUE;
    }

    if (process_user_string(value, sizeof(value), lpString) != UserAccessOk) {
        return FALSE;
    }

    return profile_set(store, section, key, value) ? TRUE : FALSE;
}

UINT WINAPI k32_GetProfileIntA(const char *lpAppName, const char *lpKeyName, LONG nDefault)
{
    return get_int(win_ini(), lpAppName, lpKeyName, nDefault);
}

DWORD WINAPI k32_GetProfileStringA(const char *lpAppName, const char *lpKeyName,
                                   const char *lpDefault, char *lpReturnedString, DWORD nSize)
{
    return get_string(win_ini(), lpAppName, lpKeyName, lpDefault, lpReturnedString, nSize);
}

BOOL WINAPI k32_WriteProfileStringA(const char *lpAppName, const char *lpKeyName,
                                    const char *lpString)
{
    return write_string(win_ini(), lpAppName, lpKeyName, lpString);
}

UINT WINAPI k32_GetPrivateProfileIntA(const char *lpAppName, const char *lpKeyName, LONG nDefault,
                                      const char *lpFileName)
{
    return get_int(profile_named(lpFileName, false), lpAppName, lpKeyName, nDefault);
}

DWORD WINAPI k32_GetPrivateProfileStringA(const char *lpAppName, const char *lpKeyName,
                                          const char *lpDefault, char *lpReturnedString,
                                          DWORD nSize, const char *lpFileName)
{
    return get_string(profile_named(lpFileName, false), lpAppName, lpKeyName, lpDefault,
                      lpReturnedString, nSize);
}

/* Deleting from a file nobody wrote changes nothing and is TRUE (Q53GAME del_none). */
BOOL WINAPI k32_WritePrivateProfileStringA(const char *lpAppName, const char *lpKeyName,
                                           const char *lpString, const char *lpFileName)
{
    Profile *store = profile_named(lpFileName, lpString != NULL);

    if (store == NULL && lpString == NULL && lpAppName != NULL) {
        return TRUE;
    }

    return write_string(store, lpAppName, lpKeyName, lpString);
}

/*
 * Windows 95 read its SYSTEM.INI from C:\WINDOWS. Until there are files, the
 * boot carries it as a module, and its keys fill that file's store before any
 * program runs, so a program reads them as it would there (ADR-174).
 */
void k32_profile_boot(const uint8_t *bytes, uint32_t size)
{
    Profile *store = private_profile(K32_SYSTEM_INI_PATH, true);

    if (store != NULL) {
        (void) profile_parse(store, bytes, size);
    }
}
