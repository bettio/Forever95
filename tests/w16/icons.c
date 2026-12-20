/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A 16-bit module read as a file, never run: its two icon groups, the named
 * SUN (demo.icon) and 7 (res.icon), are what gui.w16_extract_icon asks a
 * shell's calls for (ADR-515). Run, it answers 16.
 */
#include "kit.h"

const char w16_name[] = "W16ICONS";

int w16_main(void)
{
    return 16;
}
