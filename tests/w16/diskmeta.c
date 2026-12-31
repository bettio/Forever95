/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A metafile taken from a file that is there already, and one from a file
 * that is none, which only its playing shows; the bits of one given to GDI
 * for good; and bitmaps made from a structure, whose rows may be longer than
 * they need be.
 */
#include "kit.h"

const char w16_name[] = "W16DISKM";

static const char path[] = "C:\\W16DISKM.WMF";
static const char other[] = "C:\\W16DISKM.TXT";

static void played(const char *tag, HMETAFILE picture)
{
    HDC screen = GetDC(NULL);
    HDC hdc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 40, 40);
    HBITMAP was = SelectObject(hdc, bitmap);

    PatBlt(hdc, 0, 0, 40, 40, WHITENESS);
    w16_line(tag);
    w16_dec("play", PlayMetaFile(hdc, picture));
    w16_hex("inside", GetPixel(hdc, 10, 6), 6);
    w16_hex("outside", GetPixel(hdc, 30, 20), 6);
    w16_flush();
    SelectObject(hdc, was);
    DeleteObject(bitmap);
    DeleteDC(hdc);
    ReleaseDC(NULL, screen);
}

static HMETAFILE recorded(LPCSTR name)
{
    HDC drawing = CreateMetaFile(name);

    PatBlt(drawing, 2, 2, 18, 10, BLACKNESS);

    return CloseMetaFile(drawing);
}

static void files(void)
{
    METAHEADER FAR *head;
    HMETAFILE picture;
    OFSTRUCT of;
    HFILE file;

    DeleteMetaFile(recorded(path));
    picture = GetMetaFile(path);
    head = (METAHEADER FAR *) GlobalLock(picture);
    w16_line("taken");
    w16_dec("made", picture != NULL);
    w16_dec("block", GlobalSize(picture));
    w16_dec("type", head->mtType);
    w16_dec("header", head->mtHeaderSize);
    w16_dec("words", head->mtSize);
    w16_flush();
    GlobalUnlock(picture);
    played("played", picture);
    w16_line("gone");
    w16_dec("deleted", DeleteMetaFile(picture));
    w16_dec("kept", OpenFile(path, &of, OF_EXIST) != HFILE_ERROR);
    w16_flush();
    file = _lcreat(other, 0);
    _lwrite(file, "no metafile, but long enough to be one", 38);
    _lclose(file);
    picture = GetMetaFile(other);
    w16_line("text");
    w16_dec("made", picture != NULL);
    w16_flush();
    played("no_play", picture);
    w16_line("text_gone");
    w16_dec("deleted", DeleteMetaFile(picture));
    w16_flush();
    OpenFile(path, &of, OF_DELETE);
    OpenFile(other, &of, OF_DELETE);
}

static void bits(void)
{
    HMETAFILE picture = recorded(NULL);
    HGLOBAL block = GetMetaFileBits(picture);
    HMETAFILE again = SetMetaFileBitsBetter(block);

    w16_line("bits");
    w16_dec("same", again == (HMETAFILE) block);
    w16_dec("none", SetMetaFileBitsBetter(NULL) != NULL);
    w16_flush();
    played("again", again);
    DeleteMetaFile(again);
}

/* The bits of a bitmap of one bit a pixel, eight wide, by GetPixel. */
static BYTE row_of(HDC hdc, int y)
{
    BYTE row = 0;
    int x;

    for (x = 0; x < 8; x++) {
        row = (BYTE) (row << 1 | (GetPixel(hdc, x, y) != 0L));
    }

    return row;
}

static void bitmaps(void)
{
    static const BYTE wide[] = {0xA5, 0, 0xFF, 0xFF, 0x3C, 0, 0xFF, 0xFF, 0x81, 0, 0xFF, 0xFF};
    BITMAP shape = {0};
    BITMAP is;
    HDC hdc = CreateCompatibleDC(NULL);
    HBITMAP made;
    HBITMAP was;

    shape.bmWidth = 8;
    shape.bmHeight = 3;
    shape.bmWidthBytes = 4;
    shape.bmPlanes = 1;
    shape.bmBitsPixel = 1;
    shape.bmBits = (LPSTR) wide;
    made = CreateBitmapIndirect(&shape);
    was = SelectObject(hdc, made);
    GetObject(made, sizeof(is), &is);
    w16_line("wide");
    w16_dec("made", made != NULL);
    w16_dec("width", is.bmWidth);
    w16_hex("first", row_of(hdc, 0), 2);
    w16_hex("second", row_of(hdc, 1), 2);
    w16_hex("third", row_of(hdc, 2), 2);
    w16_flush();
    SelectObject(hdc, was);
    DeleteObject(made);
    shape.bmBits = NULL;
    shape.bmWidthBytes = 2;
    made = CreateBitmapIndirect(&shape);
    w16_line("empty");
    w16_dec("made", made != NULL);
    w16_dec("selects", (was = SelectObject(hdc, made)) != NULL);
    w16_flush();
    SelectObject(hdc, was);
    DeleteObject(made);
    DeleteDC(hdc);
}

int w16_main(void)
{
    files();
    bits();
    bitmaps();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
