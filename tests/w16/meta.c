/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Metafiles for 16-bit code: one drawn, closed and read as the block of
 * memory its handle names, played, copied, its records walked and played one
 * by one, given up as bits and taken back.
 */
#include "kit.h"

const char w16_name[] = "W16META";

static int records;

int FAR PASCAL __export W16MetaRecord(HDC hdc, HANDLETABLE FAR *table, METARECORD FAR *record,
                                      int objects, LPARAM data)
{
    w16_line("record");
    w16_hex("function", record->rdFunction, 4);
    w16_dec("words", record->rdSize);
    w16_hex("first", record->rdSize > 3 ? record->rdParm[0] : 0, 4);
    w16_dec("objects", objects);
    w16_dec("filled", (table->objectHandle[0] != NULL) + (table->objectHandle[1] != NULL) * 2);
    w16_hex("data", (DWORD) data, 8);
    w16_flush();
    PlayMetaFileRecord(hdc, table, record, objects);
    records++;

    return records != LOWORD(data);
}

static HMETAFILE drawn(void)
{
    HDC hdc = CreateMetaFile(NULL);
    HBRUSH red = CreateSolidBrush(RGB(255, 0, 0));
    HBRUSH blue = CreateSolidBrush(RGB(0, 0, 255));
    HMETAFILE metafile;

    SetWindowOrg(hdc, 0, 0);
    SelectObject(hdc, red);
    PatBlt(hdc, 2, 2, 18, 10, PATCOPY);
    SelectObject(hdc, blue);
    PatBlt(hdc, 0, 15, 30, 1, PATCOPY);
    TextOut(hdc, 40, 0, "Hi!", 3);
    metafile = CloseMetaFile(hdc);
    DeleteObject(red);
    DeleteObject(blue);

    return metafile;
}

static void header(const char *tag, HGLOBAL block)
{
    METAHEADER FAR *head = (METAHEADER FAR *) GlobalLock(block);

    w16_line(tag);
    w16_dec("block", GlobalSize(block));
    w16_dec("lock", head != NULL);
    if (head != NULL) {
        w16_dec("type", head->mtType);
        w16_dec("header", head->mtHeaderSize);
        w16_hex("version", head->mtVersion, 4);
        w16_dec("words", head->mtSize);
        w16_dec("objects", head->mtNoObjects);
        w16_dec("most", head->mtMaxRecord);
    }
    GlobalUnlock(block);
    w16_flush();
}

static void pixels(const char *tag, HDC hdc)
{
    w16_line(tag);
    w16_hex("inside", GetPixel(hdc, 10, 6), 6);
    w16_hex("edge", GetPixel(hdc, 2, 2), 6);
    w16_hex("line", GetPixel(hdc, 25, 15), 6);
    w16_hex("outside", GetPixel(hdc, 30, 20), 6);
    w16_flush();
    PatBlt(hdc, 0, 0, 100, 40, WHITENESS);
}

int w16_main(void)
{
    HDC screen = GetDC(NULL);
    HDC hdc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 100, 40);
    HBITMAP was = SelectObject(hdc, bitmap);
    HMETAFILE metafile = drawn();
    HMETAFILE copy;
    HGLOBAL bits;
    int answer;

    PatBlt(hdc, 0, 0, 100, 40, WHITENESS);
    header("made", metafile);
    w16_line("play");
    w16_dec("answer", PlayMetaFile(hdc, metafile));
    w16_flush();
    pixels("played", hdc);

    copy = CopyMetaFile(metafile, NULL);
    w16_line("copy");
    w16_dec("made", copy != NULL);
    w16_dec("other", copy != metafile);
    w16_flush();
    header("copied", copy);

    answer = EnumMetaFile(hdc, metafile, W16MetaRecord, 0x00050000L);
    w16_line("walk");
    w16_dec("answer", answer);
    w16_dec("records", records);
    w16_flush();
    pixels("walked", hdc);
    records = 0;
    answer = EnumMetaFile(hdc, metafile, W16MetaRecord, 2L);
    w16_line("stop");
    w16_dec("answer", answer);
    w16_dec("records", records);
    w16_flush();
    PatBlt(hdc, 0, 0, 100, 40, WHITENESS);

    bits = GetMetaFileBits(metafile);
    w16_line("bits");
    w16_dec("same", bits == metafile);
    w16_dec("size", GlobalSize(bits));
    metafile = SetMetaFileBits(bits);
    w16_dec("back", metafile == bits);
    w16_dec("play", PlayMetaFile(hdc, metafile));
    w16_flush();
    pixels("again", hdc);

    w16_line("gone");
    w16_dec("deleted", DeleteMetaFile(metafile));
    w16_dec("size", GlobalSize(metafile));
    w16_dec("copy", DeleteMetaFile(copy));
    w16_dec("twice", DeleteMetaFile(copy));
    w16_dec("play", PlayMetaFile(hdc, copy));
    w16_flush();

    SelectObject(hdc, was);
    DeleteObject(bitmap);
    DeleteDC(hdc);
    ReleaseDC(NULL, screen);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
