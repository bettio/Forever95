/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: the names here are NetBSD's kernel's, which looks for them.
 */

/*
 * What a build of NetBSD's kernel makes for itself, or finds in parts of it
 * that are left out here (ADR-697): its name and version, and the tables of
 * its devices and system calls, all empty, since nothing opens a device and
 * nothing makes a system call.
 */

#include <sys/conf.h>
#include <sys/param.h>
#include <sys/syscallvar.h>
#include <sys/systm.h>

const char ostype[] = "NetBSD";
const char osrelease[] = "11";
const char sccs[] = "";
const char version[] = "NetBSD 11, in Forever95";
const char buildinfo[] = "";
const char kernel_ident[] = "FOREVER95";
const char copyright[] = "";

struct devsw_conv devsw_conv0[1];
struct devsw_conv *devsw_conv = devsw_conv0;
int max_devsw_convs = 0;

struct sysent rump_sysent[1];
const uint32_t rump_sysent_nomodbits[1];

/* CARP, addresses that move from one machine to another, is a server's. */
int carpattach(int);
int carpattach(int count)
{
    (void) count;

    return 0;
}
