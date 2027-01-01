/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FILE_PATH_H_
#define _FILE_PATH_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * GetFullPathNameA's path arithmetic, as Q56DIR saw Windows 95 do it: names
 * are joined to the current directory, '/' becomes '\', "." and ".." are
 * resolved and never climb above the root, trailing dots leave each name,
 * and nothing is asked of a disk, so a name that does not exist resolves
 * like one that does. A doubled '\' stays doubled. Pure, so the host tests
 * it against Q56DIR's trace.
 */

#define FILE_PATH_MAX 260U

typedef enum
{
    FilePathOk,
    FilePathEmpty,
    FilePathTooLong,
    /*
     * A control character in it, or '<', '>' or '|': no call of Windows 95's
     * takes such a name, whatever it does with one (Q138ODD). A file system
     * that ends the name there would do it to another file. And two '\' at its
     * start with one name after them.
     */
    FilePathBad,
    /*
     * On another computer: two '\' at its start, then that one's name and a
     * share's. It comes out as it is.
     */
    FilePathRemote
} file_path_error_t;

/**
 * @brief The full path of a name
 *
 * @param current The current directory, "C:\..." without a trailing '\'
 *        unless it is a root
 * @param out FILE_PATH_MAX bytes
 * @param part_out Receives the offset of the last name, or -1 when the path
 *        ends in '\'
 */
file_path_error_t file_path_full(const char *current, const char *name, char *out,
                                 int32_t *part_out);

/**
 * @brief The full path of a name, into a buffer of size bytes: as
 *        file_path_full, for a result that may pass FILE_PATH_MAX
 *        (GetFullPathNameA's, Q69NAME gfl)
 */
file_path_error_t file_path_full_sized(const char *current, const char *name, char *out,
                                       uint32_t size, int32_t *part_out);

/**
 * @brief The full path of a name, into a buffer of size bytes, a name
 *        relative to another drive than the current directory's taken from
 *        the directory the process started in when that is on the drive,
 *        and from its root otherwise
 *
 * Q72FLOP cwd: from D:\SUB, C:X was C:\W95T\X, the probe having started in
 * C:\W95T; back on C:, D:X was D:\X, though D:\SUB had been current. Q77DRV
 * percwd: a child's start directory is its parent's current one, and no
 * directory is kept for each drive machine-wide: the parent never saw its
 * child's. file_path_full and file_path_full_sized take another drive's root.
 *
 * @param started The directory the process started in, as current is
 *        written, or NULL
 */
file_path_error_t file_path_full_from(const char *current, const char *started, const char *name,
                                      char *out, uint32_t size, int32_t *part_out);

/**
 * @brief Whether a full path has two '\' right after its drive, and a name after them
 *
 * GetFullPathNameA makes such a path, and every other call looks for it on
 * another computer (Q138ODD). "X:\\" alone is the root.
 */
bool file_path_elsewhere(const char *full);

/**
 * @brief Whether a file's or a folder's name can have a character in it
 */
bool file_path_letter(char letter);

/**
 * @brief A full path as a file system reads it: one '\' between two names, and
 *        each name without the blanks and dots at its end
 *
 * Two ways to write one path are the same then, but for its letters' case and
 * its short names.
 *
 * @param full A path as file_path_full makes it
 * @param out FILE_PATH_MAX bytes; "X:\" for a root
 * @return false when one of its names is none: blanks and dots alone, or with a
 *         character that no name has, such as a pattern's
 */
bool file_path_plain(const char *full, char *out);

/**
 * @brief The program a command line names, as CreateProcessA and WinExec read it
 *
 * Blanks before the name are skipped. A name in quotes runs to the closing
 * quote, or to the end without one; any other name runs to the first blank.
 * A last name without a '.' gets ".EXE" (PROVISIONAL: Win32's documented rule,
 * not measured on Windows 95).
 *
 * @param out FILE_PATH_MAX bytes
 * @return FilePathOk, FilePathEmpty when no name is there, or FilePathTooLong
 */
file_path_error_t file_path_program(const char *command_line, char *out);

/**
 * @brief The name a full path gives in the root of drive C:
 *
 * @param full A path as file_path_full makes it
 * @return The name after "C:\", or NULL for the root itself, another drive,
 *         or a name below a directory
 */
const char *file_path_root_name(const char *full);

#ifdef __cplusplus
}
#endif

#endif /* _FILE_PATH_H_ */
