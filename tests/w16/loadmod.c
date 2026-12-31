/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A program started by LoadModule, with the tail and the way to show it that
 * its block gives, and by WinExec with a blank too many; a dialog's list
 * filled from a directory; and where VER says that a setup is to put a file.
 */
#include "kit.h"

#include <ver.h>

const char w16_name[] = "W16LOADM";

typedef struct
{
    WORD environment;
    LPSTR tail;
    UINT FAR *show;
    UINT FAR *reserved;
} Block;

static HWND list;
static HWND place;

/* The program that is started: what it was given, and then it ends. */
static int second(const BYTE FAR *tail)
{
    char text[40];
    int at;

    for (at = 0; at < tail[0] && at < 38; at++) {
        text[at] = (char) tail[at + 1];
    }
    text[at] = '\0';
    w16_line("second");
    w16_dec("length", tail[0]);
    w16_text("tail", text);
    w16_dec("show", w16_init[3]);
    w16_flush();

    return 0;
}

static void wait_for(HINSTANCE started)
{
    while ((UINT) started >= 32 && GetModuleUsage(started) != 0) {
        Yield();
    }
}

static void modules(LPCSTR own)
{
    char line[160];
    char command[] = "\x06 s one";
    UINT show[2] = {2, SW_SHOWMINNOACTIVE};
    Block block = {0};
    HINSTANCE started;
    UINT bad;

    block.tail = command;
    block.show = show;
    started = LoadModule(own, &block);
    w16_line("started");
    w16_dec("instance", (UINT) started >= 32);
    w16_dec("usage", GetModuleUsage(started) <= 1);
    w16_flush();
    wait_for(started);
    lstrcpy(line, own);
    lstrcat(line, "  s two");
    wait_for((HINSTANCE) WinExec(line, SW_SHOWNA));
    bad = (UINT) LoadModule("C:\\NOWHERE.EXE", &block);
    w16_line("missing");
    w16_dec("file", bad);
    bad = (UINT) LoadModule("C:\\NODIR\\X.EXE", &block);
    w16_dec("directory", bad);
    w16_flush();
}

static void made(const char *path)
{
    _lclose(_lcreat(path, 0));
}

static void listed(const char *tag, HWND hwnd, const char *asked, UINT kind)
{
    char path[80];
    char key[8];
    char text[80];
    int answer;
    int count;
    int at;

    lstrcpy(path, asked);
    answer = DlgDirList(hwnd, path, 5, 6, kind);
    w16_line(tag);
    w16_dec("answer", answer);
    w16_text("path", path);
    GetWindowText(place, text, sizeof(text));
    w16_text("place", text);
    count = (int) SendMessage(list, LB_GETCOUNT, 0, 0L);
    w16_dec("count", count);
    for (at = 0; at < count && at < 4; at++) {
        SendMessage(list, LB_GETTEXT, at, (LPARAM) (LPSTR) text);
        wsprintf(key, "%d", at);
        w16_text(key, text);
    }
    w16_flush();
}

static void directory(HINSTANCE instance)
{
    HWND hwnd = CreateWindow("STATIC", "", WS_POPUP, 0, 0, 100, 100, NULL, NULL, instance, NULL);

    list = CreateWindow("LISTBOX", "", WS_CHILD | LBS_SORT, 0, 0, 60, 60, hwnd, (HMENU) 5, instance,
                        NULL);
    place = CreateWindow("STATIC", "none", WS_CHILD, 0, 60, 300, 20, hwnd, (HMENU) 6, instance,
                         NULL);
    made("C:\\W16LIST\\TWO.TXT");
    made("C:\\W16LIST\\ONE.TXT");
    made("C:\\W16LIST\\THREE.DOC");
    listed("all", hwnd, "C:\\W16LIST\\*.*", 0);
    listed("text", hwnd, "*.TXT", 0);
    listed("nowhere", hwnd, "C:\\NODIR\\*.*", 0);
    listed("folders", hwnd, "C:\\W16LIST\\*.*", 0x8010);
    DestroyWindow(hwnd);
}

static void where(const char *tag, UINT flags, LPCSTR file, LPCSTR windows, LPCSTR program)
{
    char now[80] = "?";
    char to[80] = "?";
    UINT now_length = sizeof(now);
    UINT to_length = sizeof(to);
    UINT answer = VerFindFile(flags, file, windows, program, now, &now_length, to, &to_length);

    w16_line(tag);
    w16_hex("answer", answer, 4);
    w16_text("now", now);
    w16_dec("length", now_length);
    w16_text("to", to);
    w16_dec("length", to_length);
    w16_flush();
}

int w16_main(void)
{
    const BYTE FAR *tail = (const BYTE FAR *) MAKELP(GetCurrentPDB(), 0x80);
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    OFSTRUCT file;
    static W16Regs call;
    char own[140];

    if (tail[0] > 2 && tail[2] == 's') {
        return second(tail);
    }
    GetModuleFileName(instance, own, sizeof(own));
    modules(own);
    call.ax = 0x3900;
    call.dx = (WORD) (void NEAR *) "C:\\W16LIST";
    call.ds = w16_ds();
    w16_dos(&call, W16_DOS3CALL);
    directory(instance);
    where("shared", VFFF_ISSHAREDFILE, "W16NONE.DLL", NULL, "C:\\W16LIST");
    where("own", 0, "W16NONE.DLL", NULL, "C:\\W16LIST");
    where("there", 0, "ONE.TXT", NULL, "C:\\W16LIST");
    where("windows", VFFF_ISSHAREDFILE, "ONE.TXT", "C:\\WINDOWS", "C:\\W16LIST");
    OpenFile("C:\\W16LIST\\ONE.TXT", &file, OF_DELETE);
    OpenFile("C:\\W16LIST\\TWO.TXT", &file, OF_DELETE);
    OpenFile("C:\\W16LIST\\THREE.DOC", &file, OF_DELETE);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
