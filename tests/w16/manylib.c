/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Many libraries at once, copies of one under other names, each a library of
 * its own: all of them load, each registers the same class for itself, and
 * the places of those that go are taken again.
 */

#include "kit.h"

const char w16_name[] = "W16MANY";

#define COPIES 24
#define PIECE 512

typedef ATOM(FAR PASCAL *Registering)(LPCSTR name, UINT style);

static char paths[COPIES][80];
static HINSTANCE loaded[COPIES];
static char piece[PIECE];

/* The library beside the program, copied to a temporary file. */
static void copied(char *path)
{
    char from[80];
    OFSTRUCT of;
    HFILE in;
    HFILE out;
    int count;

    GetModuleFileName((HINSTANCE) w16_init[5], from, sizeof(from));
    for (count = lstrlen(from); from[count - 1] != '\\'; count--) {
    }
    lstrcpy(from + count, "W16CLSL.DLL");
    GetTempFileName(0, "W16", 0, path);
    in = OpenFile(from, &of, OF_READ);
    out = OpenFile(path, &of, OF_CREATE | OF_WRITE);
    while ((count = _lread(in, piece, PIECE)) > 0) {
        _lwrite(out, piece, count);
    }
    _lclose(in);
    _lclose(out);
}

static void all(const char *tag)
{
    int index;
    int got = 0;
    int registered = 0;
    int distinct = 0;
    int used = 0;

    for (index = 0; index < COPIES; index++) {
        loaded[index] = LoadLibrary(paths[index]);
        if (loaded[index] >= HINSTANCE_ERROR) {
            Registering proc = (Registering) GetProcAddress(loaded[index], "W16LIBREGISTER");

            got++;
            registered += proc != NULL && proc("W16Many", 0) != 0;
            distinct += index == 0 || loaded[index] != loaded[index - 1];
        }
    }
    for (index = 0; index < COPIES; index++) {
        if (loaded[index] >= HINSTANCE_ERROR) {
            FreeLibrary(loaded[index]);
            used += GetModuleUsage(loaded[index]);
        }
    }
    w16_line(tag);
    w16_dec("got", got);
    w16_dec("registered", registered);
    w16_dec("distinct", distinct);
    w16_dec("used", used);
    w16_flush();
}

int w16_main(void)
{
    OFSTRUCT of;
    int index;

    for (index = 0; index < COPIES; index++) {
        copied(paths[index]);
    }
    all("first");
    all("again");
    for (index = 0; index < COPIES; index++) {
        OpenFile(paths[index], &of, OF_DELETE);
    }
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 31;
}
