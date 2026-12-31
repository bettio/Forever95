/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOS's calls with long names, INT 21h 71xxh, from a Windows program: what
 * the drive can do, a folder and a file with long names made, found, named
 * both ways, moved and deleted again.
 */
#include "kit.h"

const char w16_name[] = "W16LFN";

/* WIN32_FIND_DATA, as 714Eh fills it. */
typedef struct
{
    DWORD attributes;
    DWORD times[6];
    DWORD size_high;
    DWORD size;
    DWORD reserved[2];
    char name[260];
    char short_name[14];
} Found;

static Found found;
static char text[261];
static char shorter[80];

static BOOL call(W16Regs *r, WORD ax, WORD bx, WORD cx, LPCSTR ds_dx, WORD si, LPVOID es_di)
{
    r->ax = ax;
    r->bx = bx;
    r->cx = cx;
    r->dx = LOWORD((DWORD) ds_dx);
    r->ds = w16_ds();
    r->si = si;
    r->es = es_di != NULL ? HIWORD((DWORD) es_di) : w16_ds();
    r->di = LOWORD((DWORD) es_di);
    w16_dos(r, W16_DOS3CALL);

    return (r->flags & 1) == 0;
}

/* A call's line: whether it was done, and its error where it was not. */
static void show(const char *tag, W16Regs *r)
{
    w16_line(tag);
    w16_dec("done", (r->flags & 1) == 0);
    w16_hex("ax", (r->flags & 1) != 0 ? r->ax : 0, 4);
}

static void one(const char *tag, W16Regs *r)
{
    show(tag, r);
    w16_flush();
}

/* 7160h: @p path's name in the form that @p form asks for. */
static void name(const char *tag, WORD form, const char *path)
{
    W16Regs r;

    text[0] = '\0';
    r.ax = 0x7160;
    r.bx = r.dx = 0;
    r.cx = form;
    r.ds = r.es = w16_ds();
    r.si = (WORD) path;
    r.di = (WORD) text;
    w16_dos(&r, W16_DOS3CALL);
    show(tag, &r);
    w16_text("name", text);
    w16_flush();
}

static void find(const char *tag, const char *pattern)
{
    W16Regs r;
    WORD search;

    found.name[0] = found.short_name[0] = '\0';
    (void) call(&r, 0x714E, 0, 0x0016, pattern, 1, &found);
    search = r.ax;
    show(tag, &r);
    w16_text("name", found.name);
    w16_text("short", found.short_name);
    w16_hex("attributes", found.attributes, 2);
    w16_dec("size", found.size);
    if ((r.flags & 1) == 0) {
        (void) call(&r, 0x714F, search, 0, (LPCSTR) "", 1, &found);
        w16_hex("next", r.ax, 4);
        (void) call(&r, 0x71A1, search, 0, (LPCSTR) "", 0, NULL);
        w16_dec("closed", (r.flags & 1) == 0);
    }
    w16_flush();
}

int w16_main(void)
{
    static const char folder[] = "C:\\A long folder's name";
    static const char file[] = "C:\\A long folder's name\\Some file with a long name.text";
    static const char moved[] = "C:\\A long folder's name\\Moved.text";
    static DWORD space[16];
    W16Regs r;
    WORD handle;

    text[0] = '\0';
    (void) call(&r, 0x71A0, 0, sizeof(text), "C:\\", 0, text);
    show("drive", &r);
    w16_dec("name", r.cx);
    w16_dec("path", r.dx);
    w16_dec("long", (r.bx & 0x4000) != 0);
    w16_flush();

    (void) call(&r, 0x7139, 0, 0, folder, 0, NULL);
    one("made", &r);
    (void) call(&r, 0x7139, 0, 0, folder, 0, NULL);
    one("again", &r);
    /* 716Ch: made anew, for writing; the name in SI, what to do in DX. */
    r.ax = 0x716C;
    r.bx = 0x2001;
    r.cx = 0;
    r.dx = 0x0012;
    r.si = (WORD) file;
    r.di = 0;
    r.ds = r.es = w16_ds();
    w16_dos(&r, W16_DOS3CALL);
    handle = r.ax;
    show("file", &r);
    w16_dec("did", r.cx);
    w16_flush();
    (void) _lwrite(handle, "twelve bytes", 12);
    (void) _lclose(handle);

    find("found", "C:\\A long folder's name\\*.TEXT");
    find("none", "C:\\A long folder's name\\*.other");
    name("short", 1, file);
    lstrcpy(shorter, text);
    name("long", 2, shorter);
    (void) call(&r, 0x7156, 0, 0, file, 0, (LPVOID) moved);
    one("moved", &r);
    (void) call(&r, 0x7143, 0, 0, moved, 0, NULL);
    show("attributes", &r);
    w16_hex("are", r.cx, 2);
    w16_flush();
    (void) call(&r, 0x713A, 0, 0, folder, 0, NULL);
    one("full", &r);
    (void) call(&r, 0x7141, 0, 0, moved, 0, NULL);
    one("deleted", &r);
    (void) call(&r, 0x713A, 0, 0, folder, 0, NULL);
    one("gone", &r);
    (void) call(&r, 0x71FF, 0, 0, folder, 0, NULL);
    one("other", &r);
    /* What only Windows 95's own DOS has: a FAT32 drive's space, and a volume's serial number. */
    r.ax = 0x7303;
    r.bx = 0;
    r.cx = sizeof(space);
    r.dx = (WORD) "C:\\";
    r.si = 0;
    r.di = (WORD) space;
    r.ds = r.es = w16_ds();
    space[2] = 0;
    w16_dos(&r, W16_DOS3CALL);
    show("space", &r);
    w16_dec("sectors", space[2] != 0);
    w16_flush();
    r.ax = 0x440D;
    r.bx = 3;
    r.cx = 0x0866;
    r.dx = (WORD) space;
    space[1] = 0;
    w16_dos(&r, W16_DOS3CALL);
    show("serial", &r);
    w16_dec("there", space[1] != 0);
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 7;
}
