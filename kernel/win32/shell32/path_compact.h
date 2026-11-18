/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PATH_COMPACT_H_
#define _PATH_COMPACT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/* How wide a text is drawn, in pixels. */
typedef int32_t (*PathMeasure)(const char *text, uint32_t length, void *context);

/**
 * @brief What PathSetDlgItemPath shows of a path in a width (Q80SHL path)
 *
 * The whole path when it fits. Otherwise as much of its folders as fits, cut
 * at any character, then "...\" and the file's name, never less than "...\"
 * and the name, however narrow. A name with no folder, or a path that ends
 * at a backslash, is cut at its end and followed by "...", down to nothing.
 *
 * @param[out] out Receives the text; @p out_size must hold the path and five more bytes
 */
void path_compact(const char *path, int32_t width, PathMeasure measure, void *context, char *out,
                  uint32_t out_size);

#ifdef __cplusplus
}
#endif

#endif /* _PATH_COMPACT_H_ */
