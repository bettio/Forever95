/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * How a loaded library is found again: by its file's name, or by its module's
 * before an extension; a file without its extension is not found at all.
 * W16LONGN.DLL's module is W16LIBRARY.VBX, longer than a file's name can be;
 * W16OTHER.DLL's and W16COPY.DLL's are both W16REAL.
 */
#include "kit.h"

const char w16_name[] = "W16NAMES";

static HINSTANCE first;
static char path[80];

static const char *file_part(const char *name)
{
    const char *base = name;

    for (; *name != 0; name++) {
        if (*name == '\\' || *name == ':') {
            base = name + 1;
        }
    }

    return base;
}

static void load(const char *name)
{
    HINSTANCE instance = LoadLibrary(name);

    w16_line("load");
    w16_text(file_part(name) == name ? "name" : "path", file_part(name));
    w16_dec("loaded", (WORD) instance >= 32 ? 1 : -(int) instance);
    if ((WORD) instance >= 32) {
        if (first == NULL) {
            first = instance;
        }
        w16_dec("same", instance == first);
        w16_dec("used", GetModuleUsage(instance));
    }
    w16_flush();
}

static void handle(const char *name)
{
    w16_line("handle");
    w16_text("name", name);
    w16_dec("found", GetModuleHandle(name) != NULL);
    w16_flush();
}

static void library(const char *file, const char *stem, const char *module, const char *other)
{
    int times;

    first = NULL;
    handle(module);
    load(file);
    load(file);
    GetModuleFileName(first, path, sizeof(path));
    load(path);
    load(stem);
    load(module);
    load(other);
    handle(module);
    handle(other);
    handle(stem);
    handle(file);
    for (times = 0; times < 9 && GetModuleHandle(module) != NULL; times++) {
        FreeLibrary(first);
    }
    w16_line("freed");
    w16_dec("times", times);
    w16_flush();
}

int w16_main(void)
{
    library("W16LONGN.DLL", "W16LONGN", "W16LIBRARY.VBX", "W16LIBRARY");
    library("W16OTHER.DLL", "W16OTHER", "W16REAL", "W16REAL.DLL");

    /* Two files of one module's name are two libraries. */
    first = NULL;
    load("W16OTHER.DLL");
    load("W16COPY.DLL");
    load("W16COPY.DLL");
    FreeLibrary(first);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
