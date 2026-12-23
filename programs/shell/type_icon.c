/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "type_icon.h"

#define DEFAULT_ICON_KEY "\\DefaultIcon"

const char *type_icon_extension(const char *name)
{
    const char *dot = name + lstrlenA(name);

    for (const char *at = name; *at != '\0'; at++) {
        if (*at == '.') {
            dot = at;
        }
    }

    return dot;
}

/*
 * A class whose DefaultIcon is "%1" shows each file's own, as a program's
 * does, a shortcut what it leads to or names, and a .COM what runs it.
 */
BOOL type_icon_shared(const char *extension)
{
    char key[MAX_PATH];
    char picture[MAX_PATH];
    LONG size = MAX_PATH - (LONG) sizeof(DEFAULT_ICON_KEY);

    if (lstrcmpiA(extension, ".lnk") == 0 || lstrcmpiA(extension, ".pif") == 0 ||
        lstrcmpiA(extension, ".com") == 0) {
        return FALSE;
    }
    if (extension[0] == '\0' || RegQueryValueA(HKEY_CLASSES_ROOT, extension, key, &size) != 0 ||
        key[0] == '\0') {
        return TRUE;
    }
    lstrcatA(key, DEFAULT_ICON_KEY);
    size = sizeof(picture);
    if (RegQueryValueA(HKEY_CLASSES_ROOT, key, picture, &size) != 0) {
        return TRUE;
    }
    for (const char *at = picture; *at != '\0'; at++) {
        if (at[0] == '%' && at[1] == '1') {
            return FALSE;
        }
    }

    return TRUE;
}
