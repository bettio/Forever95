/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FILE_TITLE_H_
#define _FILE_TITLE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/*
 * GetFileTitleA's reading of a path. Its failures are the common dialogs'
 * own parse codes, which are the numbers Windows 95 answered (Q25NLS): -1 for
 * a name that is a directory, -10 for an empty one, -12 for a wildcard. Pure,
 * so the host tests it.
 */

#define FILE_TITLE_DIRECTORY (-1)
#define FILE_TITLE_INVALID_CHARACTER (-5)
#define FILE_TITLE_EMPTY (-10)
#define FILE_TITLE_WILDCARD_IN_DIRECTORY (-11)
#define FILE_TITLE_WILDCARD (-12)

/**
 * @brief Where a path's title starts: after its last \, / or drive colon
 *
 * @return The title's offset, or a negative parse code
 */
int32_t file_title_start(const char *path, uint32_t length);

#ifdef __cplusplus
}
#endif

#endif /* _FILE_TITLE_H_ */
