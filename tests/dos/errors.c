/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ERRORS: what 59h tells after a call that failed, as COMMAND.COM asks it
 * before it picks a message: a missing file, a missing directory, a handle
 * that names nothing, more memory than there is, an access mode DOS does not
 * know, a read-only file deleted; and after a call that succeeded since.
 */
#include "kit.h"

const char dos_name[] = "ERRORS";

static void tell(const char *tag, const DosRegs *failed)
{
    DosRegs regs;

    dos_regs(&regs, 0x5900);
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_hex("call", failed->ax, 4);
    dos_dec("call_cf", (failed->flags & DOS_CARRY) != 0);
    dos_flush();
    dos_show(tag, &regs);
}

static void open_path(DosRegs *regs, WORD ax, const char *path)
{
    dos_regs(regs, ax);
    regs->dx = (WORD) path;
    dos_int(0x21, regs);
}

int dos_main(void)
{
    static const char missing[] = "C:\\DOS\\NOSUCH.TXT";
    static const char no_dir[] = "C:\\NODIR\\X.TXT";
    static const char made[] = "C:\\DOS\\ERRRO.TXT";
    DosRegs regs;

    open_path(&regs, 0x3D00, missing);
    tell("missing", &regs);
    open_path(&regs, 0x3D00, no_dir);
    tell("no_dir", &regs);

    dos_regs(&regs, 0x3E00);
    regs.bx = 0x63;
    dos_int(0x21, &regs);
    tell("bad_handle", &regs);

    dos_regs(&regs, 0x4800);
    regs.bx = 0xFFFF;
    dos_int(0x21, &regs);
    tell("no_memory", &regs);

    open_path(&regs, 0x3D03, missing);
    tell("bad_access", &regs);

    /* A read-only file, which delete refuses; then made writable again, and deleted. */
    dos_regs(&regs, 0x3C00);
    regs.cx = 0x0001;
    regs.dx = (WORD) made;
    dos_int(0x21, &regs);
    if ((regs.flags & DOS_CARRY) == 0) {
        WORD handle = regs.ax;

        dos_regs(&regs, 0x3E00);
        regs.bx = handle;
        dos_int(0x21, &regs);
    }
    open_path(&regs, 0x4100, made);
    tell("read_only", &regs);

    /* A call that succeeds leaves what 59h tells. */
    dos_regs(&regs, 0x3000);
    dos_int(0x21, &regs);
    tell("after_success", &regs);

    dos_regs(&regs, 0x4301);
    regs.cx = 0;
    regs.dx = (WORD) made;
    dos_int(0x21, &regs);
    open_path(&regs, 0x4100, made);
    dos_line("cleaned");
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_flush();
    dos_end(0);

    return 0;
}
