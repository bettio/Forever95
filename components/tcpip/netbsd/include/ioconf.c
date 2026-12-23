/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What config(1) writes for a NetBSD kernel: its tree of devices (ADR-697).
 * This one has the root alone, under which nothing is ever found. The kernel's
 * rump_autoconf.c includes it, and looks for these names.
 */

#include <sys/device.h>

extern struct cfattach mainbus_ca;

static struct cfdriver mainbus_cd = {.cd_name = "mainbus"};
static struct cfdriver *const cfdriver_ioconf_mainbus[] = {&mainbus_cd, NULL};

static struct cfattach *const mainbus_cfattachinit[] = {&mainbus_ca, NULL};
static const struct cfattachinit cfattach_ioconf_mainbus[] = {
    {"mainbus", mainbus_cfattachinit},
    {NULL, NULL},
};

static struct cfdata cfdata_ioconf_mainbus[] = {
    {"mainbus", "mainbus", 0, FSTATE_STAR, NULL, 0, NULL},
    {NULL, NULL, 0, FSTATE_NOTFOUND, NULL, 0, NULL},
};
