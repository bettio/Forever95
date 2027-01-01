/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FILE_NAMED_H_
#define _FILE_NAMED_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "file_path.h"

/*
 * What a name in one of SHFileOperationA's lists names, before anything is
 * done with it, so that a name that reads like another's never costs that one
 * its files. Windows 95 was asked about a hundred ways to write one
 * (shell.delete_names, shell.replace). Where it takes more than a name says,
 * this takes nothing: "C:SUB\..", written in C:\FO, deletes C:\OTHER there too.
 */
typedef enum
{
    /* The file or the folder of that name, if there is one. */
    FileNamedEntry,
    /*
     * Nothing, whatever is on the disk: a drive with nothing after it, a '\'
     * at the end or two after the drive, a root in any other way than its own,
     * or a character in it that no name has.
     */
    FileNamedNothing,
    /* A drive's root, by its own name. */
    FileNamedRoot,
    /* The folder the program is in, or one that holds it, by dots alone. */
    FileNamedHere,
    FileNamedAbove,
    /* Whatever a pattern matches, which is not looked for (PROVISIONAL). */
    FileNamedPattern
} file_named_t;

/**
 * @brief What a name names
 *
 * @param given As the program wrote it
 * @param full The path file_path_full makes of it, "" when it makes none
 * @param plain For an entry, the one way to write its path that
 *        file_path_plain gives
 */
file_named_t file_named(const char *given, const char *full, char plain[FILE_PATH_MAX]);

#ifdef __cplusplus
}
#endif

#endif /* _FILE_NAMED_H_ */
