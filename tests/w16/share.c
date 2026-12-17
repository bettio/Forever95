/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * OpenFile and INT 21h's 41h on the running host's own EXE, which the system
 * holds as Windows 95 holds a running 32-bit program's (W3's Q103RUNF, its
 * R32.EXE): OF_EXIST, OF_READ and OF_READ with OF_SHARE_DENY_WRITE open it;
 * OF_READWRITE asks in the system-modal System Error box, where the runner
 * types Retry, which asks again, then Cancel, which answers -1 with
 * nErrCode 2; OF_WRITE with OF_SHARE_EXCLUSIVE, an installer's deleter's
 * poll, answers -1 with 32 and no box (W1); OF_DELETE answers -1 with 5 and
 * no box, and 41h the carry with 5. Handles are ours, so an open is shown as
 * 1.
 */
#include "kit.h"

const char w16_name[] = "W16SHARE";

static char host_path[] = "C:\\WINDOWS\\SYSTEM\\W16HOST.EXE";

/* OpenFile on the host's EXE: 1 when it opened, closed again but by OF_EXIST and OF_DELETE, else -1. */
static int open_mode(UINT mode, int *error)
{
    OFSTRUCT o;
    HFILE h;
    unsigned at;

    for (at = 0; at < sizeof(o); at++) {
        ((BYTE *) &o)[at] = 0;
    }
    h = OpenFile(host_path, &o, mode);
    *error = o.nErrCode;
    if (h == HFILE_ERROR) {
        return -1;
    }
    if ((mode & (OF_EXIST | OF_DELETE)) == 0) {
        _lclose(h);
    }
    return 1;
}

int w16_main(void)
{
    W16Regs r;
    int exist_error;
    int read_error;
    int write_error;
    int deny_error;
    int exclusive_error;
    int delete_error;
    int exist = open_mode(OF_EXIST, &exist_error);
    int read = open_mode(OF_READ, &read_error);
    int write;
    int deny;
    int exclusive;
    int deleted;
    unsigned at;

    write = open_mode(OF_READWRITE, &write_error);
    deny = open_mode(OF_READ | OF_SHARE_DENY_WRITE, &deny_error);
    exclusive = open_mode(OF_WRITE | OF_SHARE_EXCLUSIVE, &exclusive_error);
    deleted = open_mode(OF_DELETE, &delete_error);
    for (at = 0; at < sizeof(r); at++) {
        ((BYTE *) &r)[at] = 0;
    }
    r.ax = 0x4100;
    r.ds = w16_ds();
    r.dx = (WORD) host_path;
    w16_dos(&r, W16_INT21);
    w16_line("held");
    w16_dec("exist", exist);
    w16_dec("read", read);
    w16_dec("readwrite", write);
    w16_dec("rw_err", write_error);
    w16_dec("denywrite", deny);
    w16_dec("exclusive", exclusive);
    w16_dec("ex_err", exclusive_error);
    w16_dec("delete", deleted);
    w16_dec("del_err", delete_error);
    w16_hex("ax41", r.ax, 4);
    w16_dec("cf41", r.flags & 1);
    w16_flush();

    return 25;
}
