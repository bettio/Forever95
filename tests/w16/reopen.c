/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * OpenFile with OF_REOPEN: the file that the OFSTRUCT names, whatever name is
 * given; with OF_VERIFY, while its date is the one kept there; and a file that
 * is gone, or was never there.
 */
#include "kit.h"

const char w16_name[] = "W16REOPN";

static OFSTRUCT kept;

/* One open by the structure: what it answers, what the file holds, what is in the structure. */
static void again(const char *tag, LPCSTR name, UINT style, const OFSTRUCT FAR *from)
{
    OFSTRUCT of = *from;
    char text[8];
    HFILE file = OpenFile(name, &of, style);

    text[0] = 0;
    w16_line(tag);
    w16_dec("open", file != HFILE_ERROR);
    if (file != HFILE_ERROR && (style & (OF_EXIST | OF_DELETE)) == 0) {
        text[_lread(file, text, 3)] = 0;
        _lclose(file);
    }
    w16_text("text", text);
    w16_dec("bytes", of.cBytes - kept.cBytes);
    w16_dec("error", of.nErrCode);
    w16_dec("path", lstrcmpi((LPCSTR) of.szPathName, (LPCSTR) kept.szPathName) == 0);
    w16_dec("date", *(DWORD FAR *) of.reserved == *(DWORD FAR *) kept.reserved);
    w16_flush();
}

int w16_main(void)
{
    char path[144];
    OFSTRUCT other;
    HFILE file;

    GetTempFileName(0, "W16", 0, path);
    file = OpenFile(path, &kept, OF_CREATE | OF_WRITE);
    _lwrite(file, "one", 3);
    _lclose(file);
    file = OpenFile(path, &kept, OF_READ);
    _lclose(file);
    again("null", NULL, OF_REOPEN | OF_READ, &kept);
    again("empty", "", OF_REOPEN | OF_READ, &kept);
    again("other", "NOSUCH.W16", OF_REOPEN | OF_READ, &kept);
    again("exist", NULL, OF_REOPEN | OF_EXIST, &kept);
    again("verify", NULL, OF_REOPEN | OF_VERIFY, &kept);
    other = kept;
    other.reserved[0] ^= 1;
    again("another_date", NULL, OF_REOPEN | OF_VERIFY, &other);
    again("no_verify", NULL, OF_REOPEN | OF_READ, &other);
    other = kept;
    other.cBytes = 0;
    other.nErrCode = 5;
    again("no_length", NULL, OF_REOPEN | OF_READ, &other);
    again("delete", NULL, OF_REOPEN | OF_DELETE, &kept);
    again("gone", NULL, OF_REOPEN | OF_READ, &kept);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 31;
}
