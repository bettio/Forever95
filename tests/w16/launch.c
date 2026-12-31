/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SHELL's calls that open a program or a document: a program with its words,
 * what it cannot open and why, and the program that belongs to a file. And
 * the files dropped on a window, out of a block in Windows 3.1's layout and
 * in Win32's, which SHELL tells apart.
 */
#include "kit.h"

#include <shellapi.h>

const char w16_name[] = "W16LAUNC";

static UINT opened(LPCSTR what, LPCSTR file, LPCSTR words, LPCSTR directory)
{
    return (UINT) ShellExecute(NULL, what, file, words, directory, SW_SHOWMINNOACTIVE);
}

static UINT belongs(LPCSTR file, char *found)
{
    found[0] = '\0';

    return (UINT) FindExecutable(file, NULL, found);
}

/* The second copy: the words it was given, and a window that says that it was there. */
static int second(const BYTE FAR *tail)
{
    char text[40];
    int at;

    for (at = 0; at < tail[0] && at < 38; at++) {
        text[at] = (char) tail[at + 1];
    }
    text[at] = '\0';
    w16_line("second");
    w16_text("words", text);
    w16_dec("show", w16_init[3]);
    w16_flush();
    GlobalAddAtom("W16LaunchDone");

    return 0;
}

static void opens(LPCSTR own)
{
    static const char other[] = "C:\\W16DOC.W1X";
    char found[140];
    OFSTRUCT file;
    DWORD until;
    UINT answer;

    answer = opened("open", own, "two words", "C:\\");
    until = GetTickCount() + 20000;
    while (GlobalFindAtom("W16LaunchDone") == 0 && GetTickCount() < until) {
        Yield();
    }
    GlobalDeleteAtom(GlobalFindAtom("W16LaunchDone"));
    w16_line("program");
    w16_dec("opened", answer > 32);
    w16_flush();
    _lclose(_lcreat(other, 0));
    w16_line("refused");
    w16_dec("no_file", opened(NULL, "C:\\W16NONE.W1X", NULL, NULL));
    w16_dec("no_folder", opened(NULL, "C:\\NODIR\\A.W1X", NULL, NULL));
    w16_dec("nobodys", opened(NULL, other, NULL, NULL));
    w16_dec("print", opened("print", other, NULL, NULL));
    w16_flush();
    w16_line("belongs");
    answer = belongs(own, found);
    w16_dec("own", answer > 32);
    w16_dec("same", lstrcmpi(found, own) == 0);
    w16_dec("nobodys", belongs(other, found));
    w16_text("found", found);
    w16_dec("no_file", belongs("C:\\W16NONE.W1X", found));
    w16_text("found", found);
    w16_flush();
    OpenFile(other, &file, OF_DELETE);
}

static void put(BYTE FAR *FAR *at, LPCSTR text)
{
    lstrcpy((LPSTR) *at, text);
    *at += lstrlen(text) + 1;
}

/* Two files dropped at 12, -3: @p frame outside the client area; the head in words, or in longs. */
static HDROP block_of(BOOL longs, BOOL frame)
{
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT | GMEM_SHARE, 100);
    WORD FAR *words = (WORD FAR *) GlobalLock(block);
    DWORD FAR *head = (DWORD FAR *) words;
    BYTE FAR *at = (BYTE FAR *) words + (longs ? 20 : 8);

    if (longs) {
        head[0] = 20;
        head[1] = 12;
        head[2] = (DWORD) -3L;
        head[3] = frame;
    } else {
        words[0] = 8;
        words[1] = 12;
        words[2] = (WORD) -3;
        words[3] = frame;
    }
    put(&at, "C:\\ONE.TXT");
    put(&at, "D:\\SOME\\TWO.DOC");
    GlobalUnlock(block);

    return (HDROP) block;
}

static void dropped(const char *tag, HDROP drop)
{
    char name[40];
    POINT at = {77, 77};
    int index;

    w16_line(tag);
    w16_dec("count", DragQueryFile(drop, 0xFFFF, NULL, 0));
    for (index = 0; index < 3; index++) {
        lstrcpy(name, "-");
        w16_dec("n", DragQueryFile(drop, index, name, sizeof(name)));
        w16_text("name", name);
    }
    w16_dec("room", DragQueryFile(drop, 1, NULL, 0));
    w16_dec("cut", DragQueryFile(drop, 0, name, 5));
    w16_text("name", name);
    w16_flush();
    w16_line("where");
    w16_dec("inside", DragQueryPoint(drop, &at));
    w16_dec("x", at.x);
    w16_dec("y", at.y);
    DragFinish(drop);
    w16_dec("size", GlobalSize((HGLOBAL) drop));
    w16_flush();
}

int w16_main(void)
{
    const BYTE FAR *tail = (const BYTE FAR *) MAKELP(GetCurrentPDB(), 0x80);
    char own[140];

    if (tail[0] != 0) {
        return second(tail);
    }
    GetModuleFileName((HINSTANCE) w16_init[5], own, sizeof(own));
    opens(own);
    dropped("words", block_of(FALSE, FALSE));
    dropped("longs", block_of(TRUE, TRUE));
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
