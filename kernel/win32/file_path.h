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
    FilePathTooLong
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

#ifdef __cplusplus
}
#endif

#endif /* _FILE_PATH_H_ */
