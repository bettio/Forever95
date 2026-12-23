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
 * An INI file's text as the profile calls read and change it, byte for byte
 * as Windows 95 did (ADR-191; Q71INI, Q53GAME and Q18RES):
 *
 *   - only LF ends a line, and a CR right before it, or at the text's very
 *     end, is no part of the line (Q78PROF cut: "last=1\r" with its LF past
 *     the cut reads "1"), so a file of CR-only line ends is a single line;
 *   - a line whose first byte past its blanks (spaces and tabs) is '[' starts
 *     a section, named by what lies between it and the first ']' as it is,
 *     blanks and all; without a ']' it starts a section nothing can name, and
 *     whatever follows a ']' is passed over;
 *   - any other line with a '=' holds a key: the bytes before the first '=',
 *     without their outer blanks; a line starting with ';' is left out of
 *     the lists but its key can still be read;
 *   - only the first section of a name counts, and in it the first key of a
 *     name; names are compared without regard to ASCII case, the caller's
 *     without its outer blanks;
 *   - a line loaded loses its leading blanks, and a line that is no header
 *     the blanks around its first '=' (Q78PROF: "  y = 2 " is "y=2 ");
 *     its trailing blanks and its end stay;
 *   - a value is the rest of its line up to any NUL, without its trailing
 *     blanks, so one the calls wrote keeps its leading blanks until the
 *     text is loaded again, however many were written (Q53GAME spaced,
 *     Q18RES m, Q78PROF marks: all 70).
 */

/*
 * How much of a file the calls read, and how long a write may make the text
 * (Q78PROF cut: "last=1" ending at byte 65,501 read whole, at 65,502 read
 * "last="; w_first: a file of 66,000 bytes written back 65,501 long).
 */
#define PROFILE_CUT 65501U

typedef struct ProfileText
{
    uint8_t *bytes;
    uint32_t length;
    uint32_t capacity;
} ProfileText;

/* A run of the text's bytes. */
typedef struct ProfileSpan
{
    uint32_t start;
    uint32_t length;
} ProfileSpan;

/**
 * @brief Take @p bytes as the text of a file just loaded, @p length of them
 *        used, and make its lines as Windows 95 keeps a file it loads
 *
 * PROVISIONAL: whether Windows 95 changes the lines at the load or at the
 * write-back, which no trace tells apart.
 */
void profile_text_init(ProfileText *text, uint8_t *bytes, uint32_t capacity, uint32_t length);

/**
 * @brief A key's value as GetPrivateProfileStringA reads it, its quotes still on
 *
 * @return false when the section or the key is not there
 */
bool profile_text_value(const ProfileText *text, const char *section, const char *key,
                        ProfileSpan *value_out);

/**
 * @brief Whether a section of that name is there
 */
bool profile_text_has_section(const ProfileText *text, const char *section);

/**
 * @brief A section's keys as GetPrivateProfileStringA lists them: each with a
 *        NUL, then one more NUL
 *
 * A list too long for @p size is cut three bytes short of it, mid-key if need
 * be, and ends in two NULs; nothing is written when @p size is 0. A section
 * that is not there lists as an empty one: the caller gives the default.
 * @p extent_out says how many bytes of @p out were written.
 *
 * @return How many bytes precede the last NUL, @p size less 2 for a cut list
 */
uint32_t profile_text_keys(const ProfileText *text, const char *section, uint8_t *out,
                           uint32_t size, uint32_t *extent_out);

/**
 * @brief The sections' names, as profile_text_keys lists keys but counting
 *        the last NUL too (Q53GAME sections 12, Q71INI R7 5)
 *
 * A list that fits ends in one NUL, need + 1 bytes in all (Q78PROF names: the
 * byte after it untouched). A section named "" is listed as an empty name
 * (Q78PROF S2, S3). A header with no ']' lists nothing and answers 0 (Q71INI
 * R1, whose "[open" is the only one any trace holds, PROVISIONAL).
 */
uint32_t profile_text_sections(const ProfileText *text, uint8_t *out, uint32_t size,
                               uint32_t *extent_out);

/**
 * @brief A section's lines but its blank ones, as they stand, as
 *        GetPrivateProfileSectionA gives them (Q78PROF sec_b: "plain",
 *        "  y = 2 " and ";c=3" as written)
 *
 * Q78PROF sec: a list with two bytes to spare is whole, its entries and one
 * NUL, answering their length; any other is cut to @p size less 2 bytes, a
 * cut entry ended by a NUL where the last byte kept is not one, then the
 * list's NUL, answering @p size less 2 (Q53GAME short). A section with no
 * entries, or none of that name, writes two NULs and answers 0.
 */
uint32_t profile_text_section(const ProfileText *text, const char *section, uint8_t *out,
                              uint32_t size, uint32_t *extent_out);

/**
 * @brief Set a key's value as WritePrivateProfileStringA does
 *
 * The key's line is written again as its key and the value, or a new line
 * goes after the section's last line that is not blank, or a new section is
 * added at the end. Both names and the value end at their first control
 * character and lose their trailing spaces (Q71INI odd: " key " is written
 * " key", "\tv\t" as nothing).
 *
 * @return false when the text has no room for it
 */
bool profile_text_set(ProfileText *text, const char *section, const char *key, const char *value);

/**
 * @brief Remove a key's line, if the section has one
 */
void profile_text_delete_key(ProfileText *text, const char *section, const char *key);

/**
 * @brief Remove a section's header and its lines but its comments (Q71INI del_section)
 */
void profile_text_delete_section(ProfileText *text, const char *section);

/**
 * @brief WritePrivateProfileSectionA: a section's lines replaced by @p lines,
 *        NUL-separated entries ending in an empty one
 *
 * Q78PROF secwrite: a section there loses every line up to the next header,
 * its comments and blank lines too, and gets the entries, each with its
 * CR LF, then a blank line when a header follows (ws_replace, ws_odd,
 * ws_empty). A new one goes at the end after "\r\n\r\n", each entry after a
 * CR LF of its own, so its last line has no end (ws_new). An entry is kept
 * up to its first control character. PROVISIONAL: a section with no header
 * after it, a header with no line end, and a new section in an empty text.
 *
 * @return false when the text has no room for them
 */
bool profile_text_set_section(ProfileText *text, const char *section, const uint8_t *lines,
                              uint32_t length);

/**
 * @brief Copy as much of @p bytes as fits in @p size with a NUL
 *
 * @return How many bytes were copied, the NUL left out
 */
uint32_t profile_copy(const uint8_t *bytes, uint32_t length, uint8_t *out, uint32_t size);

/**
 * @brief A value read as GetProfileIntA reads it: its leading digits, after
 *        any spaces and a minus sign, hexadecimal after "0x", in 32 bits that
 *        wrap, or 0 when there are none (Q53GAME: "0x10" is 16, "4294967295"
 *        is -1, "42abc" 42)
 */
int32_t profile_int(const uint8_t *bytes, uint32_t length);

/** @brief The room profile_struct_text needs for a structure of @p length bytes */
#define PROFILE_STRUCT_TEXT_SIZE(length) (2U * (length) + 3U)

/**
 * @brief A structure as WritePrivateProfileStructA keeps it (Q113INI): two
 *        hexadecimal digits a byte, and two more for the bytes' sum
 *
 * @param[in] bytes the structure, which may be the last bytes of @p out's room
 * @param[out] out PROFILE_STRUCT_TEXT_SIZE(@p length) bytes, the NUL included
 */
void profile_struct_text(const uint8_t *bytes, uint32_t length, char *out);

/**
 * @brief The structure such a text holds
 *
 * Any character reads as some digit: "G2" is 02 (PROVISIONAL).
 *
 * @param[in] text 2 * (@p length + 1) characters
 * @param[out] out @p length bytes, written whatever the sum
 *
 * @return whether the text ends in the bytes' sum
 */
bool profile_struct_bytes(const uint8_t *text, uint32_t length, uint8_t *out);

/**
 * @brief The span without a value's matching outer quotes, double or single,
 *        as Windows 95 reads them (Q53GAME quoted and single, Q71INI q1-q5)
 */
ProfileSpan profile_unquote(const ProfileText *text, ProfileSpan value);

#ifdef __cplusplus
}
#endif

#endif /* _PROFILE_H_ */
