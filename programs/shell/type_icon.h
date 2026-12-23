/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * Which files SHGetFileInfoA shows by one picture, for what asks it about
 * many: the shell's folder windows and the Open box. Each call makes an icon,
 * and a document's is an icon of its program's, which is read whole.
 */

#ifndef TYPE_ICON_H
#define TYPE_ICON_H

#include "win32.h"

/* A name's extension with its dot, or its end for none. */
const char *type_icon_extension(const char *name);

/*
 * Whether the files of an extension all show one picture, their class's: the
 * rule SHELL32 picks a file's by (file_info.c).
 */
BOOL type_icon_shared(const char *extension);

#endif /* TYPE_ICON_H */
