/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The video ROM's letters: ours, the console window's, in the three sizes a
 * VGA's BIOS has (tools/console_font.py). Programs look for them there by INT
 * 10h 1130h, and draw them on their own.
 */
#include "bios_fonts.h"

#include <stdbool.h>
#include <stdint.h>

#include "bios_glyphs.h"
#include "video_glyphs.h"

bool bios_fonts_lay(Vm *vm)
{
    static const uint8_t none[] = {0};

    return cpu_write(vm, GLYPHS_ROM_SEGMENT, GLYPHS_ROM_8, bios_glyphs_8x8,
                     sizeof(bios_glyphs_8x8)) &&
           cpu_write(vm, GLYPHS_ROM_SEGMENT, GLYPHS_ROM_14, bios_glyphs_8x14,
                     sizeof(bios_glyphs_8x14)) &&
           cpu_write(vm, GLYPHS_ROM_SEGMENT, GLYPHS_ROM_16, bios_glyphs_8x16,
                     sizeof(bios_glyphs_8x16)) &&
           cpu_write(vm, GLYPHS_ROM_SEGMENT, GLYPHS_ROM_NINE, none, sizeof(none));
}
