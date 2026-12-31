/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A RIFF file read with MMSYSTEM's mmio calls: chunks entered, left and
 * looked for, places sought, and what is said of a file or a chunk that is not
 * there.
 */
#include "kit.h"

#include <mmsystem.h>

const char w16_name[] = "W16RIFF";

static void chunk(const char *tag, UINT result, const MMCKINFO *info)
{
    w16_line(tag);
    w16_dec("result", result);
    w16_hex("id", info->ckid, 8);
    w16_dec("size", info->cksize);
    w16_hex("type", info->fccType, 8);
    w16_dec("data", info->dwDataOffset);
    w16_hex("flags", info->dwFlags, 8);
    w16_flush();
}

/* A RIFF file of two chunks, the first of an odd length. */
static void make(const char *path)
{
    static const BYTE whole[] = "RIFF\062\0\0\0TESTdata\021\0\0\0seventeen letters\0more\004\0\0\0fourtail\0";
    HFILE file = _lcreat(path, 0);

    _lwrite(file, whole, sizeof(whole) - 1);
    _lclose(file);
}

/* One that says where it ends, and a chunk after that. */
static void make_ended(const char *path)
{
    static const BYTE whole[] = "RIFF\020\0\0\0TESTdata\004\0\0\0fourlast\002\0\0\0ab";
    HFILE file = _lcreat(path, 0);

    _lwrite(file, whole, sizeof(whole) - 1);
    _lclose(file);
}

/* The chunk "last" looked for from the RIFF chunk's first one on. */
static UINT last_in(HMMIO file, const MMCKINFO *parent)
{
    static MMCKINFO last;

    last.ckid = mmioFOURCC('l', 'a', 's', 't');
    mmioSeek(file, 12, SEEK_SET);

    return mmioDescend(file, &last, parent, MMIO_FINDCHUNK);
}

int w16_main(void)
{
    static char path[144];
    static char text[40];
    static MMCKINFO riff, data, other;
    HMMIO file;

    GetTempFileName(0, "RIF", 0, path);
    make(path);
    file = mmioOpen(path, NULL, MMIO_READ | MMIO_ALLOCBUF);
    w16_line("open");
    w16_dec("open", file != NULL);
    w16_flush();
    riff.fccType = mmioFOURCC('T', 'E', 'S', 'T');
    chunk("riff", mmioDescend(file, &riff, NULL, MMIO_FINDRIFF), &riff);
    chunk("first", mmioDescend(file, &data, &riff, 0), &data);
    w16_line("read");
    w16_dec("got", mmioRead(file, text, 9));
    text[9] = '\0';
    w16_text("text", text);
    w16_dec("at", mmioSeek(file, 0, SEEK_CUR));
    w16_flush();
    chunk("leave", mmioAscend(file, &data, 0), &data);
    w16_line("place");
    w16_dec("at", mmioSeek(file, 0, SEEK_CUR));
    w16_flush();
    other.ckid = mmioFOURCC('m', 'o', 'r', 'e');
    chunk("more", mmioDescend(file, &other, &riff, MMIO_FINDCHUNK), &other);
    w16_line("four");
    w16_dec("got", mmioRead(file, text, 4));
    text[4] = '\0';
    w16_text("text", text);
    w16_flush();
    chunk("leavemore", mmioAscend(file, &other, 0), &other);
    other.ckid = mmioFOURCC('n', 'o', 'n', 'e');
    w16_line("nobody");
    w16_dec("result", mmioDescend(file, &other, &riff, MMIO_FINDCHUNK));
    w16_flush();
    w16_line("seek");
    w16_dec("to", mmioSeek(file, 20, SEEK_SET));
    w16_dec("got", mmioRead(file, text, 5));
    text[5] = '\0';
    w16_text("text", text);
    w16_dec("end", mmioSeek(file, 0, SEEK_END));
    w16_dec("past", mmioRead(file, text, 5));
    w16_flush();
    w16_line("gone");
    w16_dec("close", mmioClose(file, 0));
    w16_dec("missing", mmioOpen("C:\\NOBODY.WAV", NULL, MMIO_READ) != NULL);
    w16_flush();

    make_ended(path);
    file = mmioOpen(path, NULL, MMIO_READ | MMIO_ALLOCBUF);
    mmioDescend(file, &riff, NULL, MMIO_FINDRIFF);
    w16_line("outside");
    w16_dec("parent", last_in(file, &riff));
    w16_dec("alone", last_in(file, NULL));
    w16_flush();
    mmioClose(file, 0);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
