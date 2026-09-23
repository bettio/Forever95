/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "libk.h"
#include "process.h"
#include "profile.h"

/*
 * The WIN.INI calls, over a profile that lives for the boot (ADR-105).
 * Windows 95's answers are Q18RES's: a missing key reads as the default, a
 * NULL default leaves the buffer alone, a NULL key lists the section's keys,
 * and a NULL value or key deletes. None of them touches the last error.
 * A section or key name too long to copy names nothing.
 */

static Profile profile;
static bool profile_ready;

/* The largest answer built at once; a larger buffer gets no more than this. */
static char answer[PROFILE_ENTRIES * PROFILE_NAME_SIZE];
static char fallback[PROFILE_VALUE_SIZE];

static Profile *the_profile(void)
{
    if (!profile_ready) {
        profile_init(&profile);
        profile_ready = true;
    }

    return &profile;
}

static bool copy_name(char *out, const char *pointer)
{
    return pointer != NULL && process_user_string(out, PROFILE_NAME_SIZE, pointer) == UserAccessOk;
}

UINT WINAPI k32_GetProfileIntA(const char *lpAppName, const char *lpKeyName, LONG nDefault)
{
    char section[PROFILE_NAME_SIZE];
    char key[PROFILE_NAME_SIZE];

    if (!copy_name(section, lpAppName) || !copy_name(key, lpKeyName)) {
        return (UINT) nDefault;
    }

    const char *value = profile_get(the_profile(), section, key);

    return value != NULL ? (UINT) profile_int(value) : (UINT) nDefault;
}

DWORD WINAPI k32_GetProfileStringA(const char *lpAppName, const char *lpKeyName,
                                   const char *lpDefault, char *lpReturnedString, DWORD nSize)
{
    char section[PROFILE_NAME_SIZE];
    char key[PROFILE_NAME_SIZE];
    uint32_t size = nSize < sizeof(answer) ? nSize : sizeof(answer);
    uint32_t length;

    if (!copy_name(section, lpAppName) || size == 0) {
        return 0;
    }

    if (lpKeyName == NULL) {
        length = profile_keys(the_profile(), section, answer, size);
        return process_copy_out(lpReturnedString, answer, length + 1) ? length : 0;
    }

    const char *value = copy_name(key, lpKeyName) ? profile_get(the_profile(), section, key) : NULL;

    if (value == NULL) {
        if (lpDefault == NULL ||
            process_user_string(fallback, sizeof(fallback), lpDefault) != UserAccessOk) {
            return 0;
        }
        value = fallback;
    }

    length = profile_copy(value, answer, size);

    return process_copy_out(lpReturnedString, answer, length + 1) ? length : 0;
}

BOOL WINAPI k32_WriteProfileStringA(const char *lpAppName, const char *lpKeyName,
                                    const char *lpString)
{
    char section[PROFILE_NAME_SIZE];
    char key[PROFILE_NAME_SIZE];
    char value[PROFILE_VALUE_SIZE];

    if (!copy_name(section, lpAppName)) {
        return FALSE;
    }

    if (lpKeyName == NULL) {
        profile_delete_section(the_profile(), section);
        return TRUE;
    }

    if (!copy_name(key, lpKeyName)) {
        return FALSE;
    }

    if (lpString == NULL) {
        profile_delete_key(the_profile(), section, key);
        return TRUE;
    }

    if (process_user_string(value, sizeof(value), lpString) != UserAccessOk) {
        return FALSE;
    }

    return profile_set(the_profile(), section, key, value) ? TRUE : FALSE;
}
