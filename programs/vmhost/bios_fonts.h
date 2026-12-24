/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The letters in the video ROM that a DOS program finds under DOSHOST.
 */

#ifndef _VMHOST_BIOS_FONTS_H_
#define _VMHOST_BIOS_FONTS_H_

#include <stdbool.h>

#include "cpu.h"

/** @brief Lay the tables of 8, 14 and 16 lines where video_glyphs.h has them; false without memory there */
bool bios_fonts_lay(Vm *vm);

#endif /* _VMHOST_BIOS_FONTS_H_ */
