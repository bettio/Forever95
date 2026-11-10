/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PROFILE_H_
#define _PROFILE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * WIN.INI, as GetProfileIntA, GetProfileStringA and WriteProfileStringA see
 * it (ADR-105). There is no file: the profile starts empty at boot, every
 * process shares it as they share WIN.INI, and what a program writes is
 * there for the rest of the boot. Section and key names are compared
 * without regard to ASCII case, and a value is kept without its trailing
 * spaces but with its leading ones (Q18RES).
 */
#define PROFILE_ENTRIES 64U
#define PROFILE_NAME_SIZE 64U
#define PROFILE_VALUE_SIZE 256U

typedef struct ProfileEntry
{
    bool used;
    char section[PROFILE_NAME_SIZE];
    char key[PROFILE_NAME_SIZE];
    char value[PROFILE_VALUE_SIZE];
} ProfileEntry;

typedef struct Profile
{
    ProfileEntry entries[PROFILE_ENTRIES];
} Profile;

void profile_init(Profile *profile);

/**
 * @brief A key's value, or NULL when the section has no such key
 */
const char *profile_get(const Profile *profile, const char *section, const char *key);

/**
 * @brief Set a key's value, adding the key if it is new
 *
 * @return false when the profile is full or a name or the value does not fit
 */
bool profile_set(Profile *profile, const char *section, const char *key, const char *value);

void profile_delete_key(Profile *profile, const char *section, const char *key);

void profile_delete_section(Profile *profile, const char *section);

/**
 * @brief A section's keys, each followed by a NUL, then one more NUL
 *
 * A list too long for @p size is cut three bytes short of it, mid-key if need
 * be, and ends in two NULs; a section with no keys is a lone NUL. Nothing is
 * written when @p size is 0.
 *
 * @return How many bytes precede the last NUL, @p size less 2 for a cut list
 */
uint32_t profile_keys(const Profile *profile, const char *section, char *out, uint32_t size);

/**
 * @brief Whether a section has any key
 */
bool profile_has_section(const Profile *profile, const char *section);

/**
 * @brief The profile's sections, as profile_keys lists keys
 */
uint32_t profile_sections(const Profile *profile, char *out, uint32_t size);

/**
 * @brief Copy as much of @p text as fits with a NUL
 *
 * @return How many characters were copied, the NUL left out
 */
uint32_t profile_copy(const char *text, char *out, uint32_t size);

/**
 * @brief A value read as GetProfileIntA reads it: its leading digits, after
 *        any spaces and a minus sign, hexadecimal after "0x", in 32 bits that
 *        wrap, or 0 when there are none (Q53GAME: "0x10" is 16, "4294967295"
 *        is -1, "42abc" 42)
 */
int32_t profile_int(const char *text);

/**
 * @brief Take a value's matching outer quotes off, double or single, as Windows
 *        95 reads them (Q53GAME quoted and single)
 *
 * @return The new length
 */
uint32_t profile_unquote(char *text, uint32_t length);

/**
 * @brief Add an INI file's keys to a profile
 *
 * Lines end at CR or LF. A line is read without its outer spaces and tabs; an
 * empty one, or one starting with ';', says nothing. "[name]" starts a section,
 * and "key=value" adds a key to the section above it, the key without its
 * outer blanks and the value without its leading ones. A key before any
 * section, a line with no '=', a key already there (the first one stays), and
 * a name or value that does not fit are passed over. All of it is Wine's
 * reading, not measured on Windows 95 (PROVISIONAL: B2).
 *
 * @return How many keys were added
 */
uint32_t profile_parse(Profile *profile, const uint8_t *bytes, uint32_t length);

#ifdef __cplusplus
}
#endif

#endif /* _PROFILE_H_ */
