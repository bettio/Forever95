/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What needs a drive: the handles a task may have, names for temporary files
 * and one made, a metafile kept in a file, and a resource read from the
 * program's own file where AccessResource left it (temp.rc).
 */
#include "kit.h"

const char w16_name[] = "W16TEMP";

static char text[128];

/* The headers give its low byte alone. */
WORD FAR PASCAL TempDrive(char letter);
#pragma aux TempDrive "GETTEMPDRIVE"

static void names(void)
{
    OFSTRUCT of;

    w16_line("handles");
    w16_dec("h40", SetHandleCount(40));
    w16_dec("h10", SetHandleCount(10));
    w16_dec("h300", SetHandleCount(300));
    w16_flush();

    w16_line("drive");
    w16_hex("zero", TempDrive(0), 4);
    w16_hex("c", TempDrive('C'), 4);
    w16_hex("small", TempDrive('c'), 4);
    w16_hex("z", TempDrive('Z'), 4);
    w16_flush();

    w16_line("named");
    w16_hex("answer", GetTempFileName(0, "abcd", 0x12A, text), 4);
    w16_text("path", text);
    w16_dec("there", OpenFile(text, &of, OF_EXIST) != HFILE_ERROR);
    w16_flush();
    w16_line("named_drive");
    w16_hex("answer", GetTempFileName('C' | TF_FORCEDRIVE, "x", 0xBEEF, text), 4);
    w16_text("path", text);
    w16_flush();
    w16_line("named_none");
    w16_hex("answer", GetTempFileName('C', "", 7, text), 4);
    w16_text("path", text);
    w16_flush();
}

static void made(void)
{
    OFSTRUCT of;
    int number = GetTempFileName(0, "abc", 0, text);

    w16_line("made");
    w16_dec("answer", number != 0);
    w16_dec("length", lstrlen(text));
    w16_dec("there", OpenFile(text, &of, OF_EXIST) != HFILE_ERROR);
    w16_dec("gone", OpenFile(text, &of, OF_DELETE) != HFILE_ERROR);
    text[lstrlen(text) - 8] = 0;
    w16_text("path", text);
    w16_flush();
}

static void metafile(void)
{
    HDC screen = GetDC(NULL);
    HDC hdc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 40, 40);
    HBITMAP was = SelectObject(hdc, bitmap);
    HDC drawing = CreateMetaFile("C:\\W16TEMP.WMF");
    METAHEADER FAR *head;
    HMETAFILE picture;
    OFSTRUCT of;
    HFILE file;

    PatBlt(hdc, 0, 0, 40, 40, WHITENESS);
    PatBlt(drawing, 2, 2, 18, 10, BLACKNESS);
    picture = CloseMetaFile(drawing);
    file = OpenFile("C:\\W16TEMP.WMF", &of, OF_READ);
    head = (METAHEADER FAR *) GlobalLock(picture);
    w16_line("metafile");
    w16_dec("made", picture != NULL);
    w16_dec("there", file != HFILE_ERROR);
    w16_dec("bytes", _llseek(file, 0, 2));
    w16_dec("block", GlobalSize(picture));
    w16_dec("type", head->mtType);
    w16_dec("words", head->mtSize);
    _lclose(file);
    GlobalUnlock(picture);
    w16_dec("play", PlayMetaFile(hdc, picture));
    w16_hex("inside", GetPixel(hdc, 10, 6), 6);
    w16_hex("outside", GetPixel(hdc, 30, 20), 6);
    w16_dec("deleted", DeleteMetaFile(picture));
    w16_dec("kept", OpenFile("C:\\W16TEMP.WMF", &of, OF_EXIST) != HFILE_ERROR);
    w16_flush();
    OpenFile("C:\\W16TEMP.WMF", &of, OF_DELETE);
    SelectObject(hdc, was);
    DeleteObject(bitmap);
    DeleteDC(hdc);
    ReleaseDC(NULL, screen);
}

static void resource(HINSTANCE instance)
{
    HRSRC found = FindResource(instance, MAKEINTRESOURCE(5), RT_RCDATA);
    int file = AccessResource(instance, found);

    w16_line("resource");
    w16_dec("found", found != NULL);
    w16_dec("opened", file != -1);
    w16_dec("size", SizeofResource(instance, found) >= 10);
    text[10] = 0;
    w16_dec("read", _lread(file, text, 10));
    w16_text("text", text);
    w16_dec("closed", _lclose(file) == 0);
    w16_dec("none", AccessResource(instance, NULL));
    w16_flush();
}

int w16_main(void)
{
    names();
    made();
    metafile();
    resource((HINSTANCE) w16_init[5]);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 28;
}
