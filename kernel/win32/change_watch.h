/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _CHANGE_WATCH_H_
#define _CHANGE_WATCH_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * Which watches a change in a folder reaches (ADR-224), as run 11's Q98WAIT
 * measured them. Paths are full and long, in capitals, a root with its '\'
 * ("C:\") and any other folder without one.
 */

/* The FILE_NOTIFY_CHANGE_ bits FindFirstChangeNotificationA takes, and no others. */
#define CHANGE_WATCH_FILTERS 0x1FU

/**
 * @brief Whether a change reaches a watch
 *
 * A watch sees what changes in its own folder, and with its subtree in any
 * folder below it, of the kinds its filter names; and its own folder renamed
 * or removed, which is a change in the folder above (Q98WAIT renwatched).
 *
 * @param watched The folder watched
 * @param filter Its FILE_NOTIFY_CHANGE_ bits
 * @param subtree Whether it watches below its folder too
 * @param folder The folder the change is in
 * @param item What changed in it, or NULL
 * @param kinds The FILE_NOTIFY_CHANGE_ bits the change is
 */
bool change_watch_hits(const char *watched, uint32_t filter, bool subtree, const char *folder,
                       const char *item, uint32_t kinds);

/**
 * @brief The folder a full long path is in, as a watch names folders
 *
 * @param path A full path below a root
 * @param out As long as path
 * @return false for a root, which is in no folder
 */
bool change_watch_folder_of(const char *path, char *out);

#ifdef __cplusplus
}
#endif

#endif /* _CHANGE_WATCH_H_ */
