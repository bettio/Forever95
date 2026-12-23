/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The BIOS's keyboard (ADR-309) held to D1KEY2's run in Windows 95's DOS box:
 * every byte its INT 9 read from port 60h, given to the BIOS in the order the
 * run logged them, and every key it read through INT 16h, in the order it read
 * them, with the function it read each set with. D1KEY logged a key's read
 * after the bytes it had seen since the last one, so a read may come before
 * the bytes of its own key: each waits until the buffer has a key for it.
 * Its samples of 12h, taken while the lock and shift keys were pressed, came
 * before their bytes were logged, and its twenty keys typed ahead overflowed
 * its log of bytes, so both are held as cases of their own.
 */
#include <string.h>

#include "bios.h"
#include "host_test.h"
#include "keyboard.h"
#include "segments.h"
#include "vmhost_fake.h"

enum
{
    KEY_STEP_BYTE,
    KEY_STEP_READ
};

typedef struct
{
    uint8_t kind;
    uint8_t function;
    uint16_t value;
} KeyStep;

/* D1KEY2's log, a step a line. */
/* clang-format off */
static const KeyStep d1key[] = {
    {KEY_STEP_READ, 0x00, 0x1E61},
    {KEY_STEP_BYTE, 0x00, 0x001E},
    {KEY_STEP_READ, 0x00, 0x2C7A},
    {KEY_STEP_BYTE, 0x00, 0x009E},
    {KEY_STEP_BYTE, 0x00, 0x002C},
    {KEY_STEP_READ, 0x00, 0x0231},
    {KEY_STEP_BYTE, 0x00, 0x00AC},
    {KEY_STEP_BYTE, 0x00, 0x0002},
    {KEY_STEP_READ, 0x00, 0x1E41},
    {KEY_STEP_BYTE, 0x00, 0x0082},
    {KEY_STEP_BYTE, 0x00, 0x002A},
    {KEY_STEP_BYTE, 0x00, 0x001E},
    {KEY_STEP_READ, 0x00, 0x0221},
    {KEY_STEP_BYTE, 0x00, 0x009E},
    {KEY_STEP_BYTE, 0x00, 0x00AA},
    {KEY_STEP_BYTE, 0x00, 0x002A},
    {KEY_STEP_BYTE, 0x00, 0x0002},
    {KEY_STEP_READ, 0x00, 0x1E01},
    {KEY_STEP_BYTE, 0x00, 0x0082},
    {KEY_STEP_BYTE, 0x00, 0x00AA},
    {KEY_STEP_BYTE, 0x00, 0x001D},
    {KEY_STEP_BYTE, 0x00, 0x001E},
    {KEY_STEP_READ, 0x00, 0x1E00},
    {KEY_STEP_BYTE, 0x00, 0x009E},
    {KEY_STEP_BYTE, 0x00, 0x009D},
    {KEY_STEP_BYTE, 0x00, 0x0038},
    {KEY_STEP_BYTE, 0x00, 0x001E},
    {KEY_STEP_READ, 0x00, 0x7800},
    {KEY_STEP_BYTE, 0x00, 0x009E},
    {KEY_STEP_BYTE, 0x00, 0x00B8},
    {KEY_STEP_BYTE, 0x00, 0x0038},
    {KEY_STEP_BYTE, 0x00, 0x0002},
    {KEY_STEP_READ, 0x00, 0x1C0D},
    {KEY_STEP_BYTE, 0x00, 0x0082},
    {KEY_STEP_BYTE, 0x00, 0x00B8},
    {KEY_STEP_BYTE, 0x00, 0x001C},
    {KEY_STEP_READ, 0x00, 0x011B},
    {KEY_STEP_BYTE, 0x00, 0x009C},
    {KEY_STEP_BYTE, 0x00, 0x0001},
    {KEY_STEP_READ, 0x00, 0x0E08},
    {KEY_STEP_BYTE, 0x00, 0x0081},
    {KEY_STEP_BYTE, 0x00, 0x000E},
    {KEY_STEP_READ, 0x00, 0x0F09},
    {KEY_STEP_BYTE, 0x00, 0x008E},
    {KEY_STEP_BYTE, 0x00, 0x000F},
    {KEY_STEP_READ, 0x00, 0x0F00},
    {KEY_STEP_BYTE, 0x00, 0x008F},
    {KEY_STEP_BYTE, 0x00, 0x002A},
    {KEY_STEP_BYTE, 0x00, 0x000F},
    {KEY_STEP_READ, 0x00, 0x1C0A},
    {KEY_STEP_BYTE, 0x00, 0x008F},
    {KEY_STEP_BYTE, 0x00, 0x00AA},
    {KEY_STEP_BYTE, 0x00, 0x001D},
    {KEY_STEP_BYTE, 0x00, 0x001C},
    {KEY_STEP_READ, 0x00, 0x0E7F},
    {KEY_STEP_BYTE, 0x00, 0x009C},
    {KEY_STEP_BYTE, 0x00, 0x009D},
    {KEY_STEP_BYTE, 0x00, 0x001D},
    {KEY_STEP_BYTE, 0x00, 0x000E},
    {KEY_STEP_READ, 0x00, 0x3920},
    {KEY_STEP_BYTE, 0x00, 0x008E},
    {KEY_STEP_BYTE, 0x00, 0x009D},
    {KEY_STEP_BYTE, 0x00, 0x0039},
    {KEY_STEP_READ, 0x00, 0x0C2D},
    {KEY_STEP_BYTE, 0x00, 0x00B9},
    {KEY_STEP_BYTE, 0x00, 0x000C},
    {KEY_STEP_READ, 0x00, 0x0C5F},
    {KEY_STEP_BYTE, 0x00, 0x008C},
    {KEY_STEP_BYTE, 0x00, 0x002A},
    {KEY_STEP_BYTE, 0x00, 0x000C},
    {KEY_STEP_BYTE, 0x00, 0x008C},
    {KEY_STEP_BYTE, 0x00, 0x00AA},
    {KEY_STEP_READ, 0x10, 0x3B00},
    {KEY_STEP_BYTE, 0x00, 0x003B},
    {KEY_STEP_READ, 0x10, 0x3C00},
    {KEY_STEP_BYTE, 0x00, 0x00BB},
    {KEY_STEP_BYTE, 0x00, 0x003C},
    {KEY_STEP_READ, 0x10, 0x3D00},
    {KEY_STEP_BYTE, 0x00, 0x00BC},
    {KEY_STEP_BYTE, 0x00, 0x003D},
    {KEY_STEP_READ, 0x10, 0x3E00},
    {KEY_STEP_BYTE, 0x00, 0x00BD},
    {KEY_STEP_BYTE, 0x00, 0x003E},
    {KEY_STEP_READ, 0x10, 0x3F00},
    {KEY_STEP_BYTE, 0x00, 0x00BE},
    {KEY_STEP_BYTE, 0x00, 0x003F},
    {KEY_STEP_READ, 0x10, 0x4000},
    {KEY_STEP_BYTE, 0x00, 0x00BF},
    {KEY_STEP_BYTE, 0x00, 0x0040},
    {KEY_STEP_READ, 0x10, 0x4100},
    {KEY_STEP_BYTE, 0x00, 0x00C0},
    {KEY_STEP_BYTE, 0x00, 0x0041},
    {KEY_STEP_READ, 0x10, 0x4200},
    {KEY_STEP_BYTE, 0x00, 0x00C1},
    {KEY_STEP_BYTE, 0x00, 0x0042},
    {KEY_STEP_READ, 0x10, 0x4300},
    {KEY_STEP_BYTE, 0x00, 0x00C2},
    {KEY_STEP_BYTE, 0x00, 0x0043},
    {KEY_STEP_READ, 0x10, 0x4400},
    {KEY_STEP_BYTE, 0x00, 0x00C3},
    {KEY_STEP_BYTE, 0x00, 0x0044},
    {KEY_STEP_READ, 0x10, 0x8500},
    {KEY_STEP_BYTE, 0x00, 0x00C4},
    {KEY_STEP_BYTE, 0x00, 0x0057},
    {KEY_STEP_READ, 0x10, 0x8600},
    {KEY_STEP_BYTE, 0x00, 0x00D7},
    {KEY_STEP_BYTE, 0x00, 0x0058},
    {KEY_STEP_READ, 0x10, 0x5400},
    {KEY_STEP_BYTE, 0x00, 0x00D8},
    {KEY_STEP_BYTE, 0x00, 0x002A},
    {KEY_STEP_BYTE, 0x00, 0x003B},
    {KEY_STEP_READ, 0x10, 0x5D00},
    {KEY_STEP_BYTE, 0x00, 0x00BB},
    {KEY_STEP_BYTE, 0x00, 0x00AA},
    {KEY_STEP_BYTE, 0x00, 0x002A},
    {KEY_STEP_BYTE, 0x00, 0x0044},
    {KEY_STEP_READ, 0x10, 0x8700},
    {KEY_STEP_BYTE, 0x00, 0x00C4},
    {KEY_STEP_BYTE, 0x00, 0x00AA},
    {KEY_STEP_BYTE, 0x00, 0x002A},
    {KEY_STEP_BYTE, 0x00, 0x0057},
    {KEY_STEP_READ, 0x10, 0x5E00},
    {KEY_STEP_BYTE, 0x00, 0x00D7},
    {KEY_STEP_BYTE, 0x00, 0x00AA},
    {KEY_STEP_BYTE, 0x00, 0x001D},
    {KEY_STEP_BYTE, 0x00, 0x003B},
    {KEY_STEP_READ, 0x10, 0x8A00},
    {KEY_STEP_BYTE, 0x00, 0x00BB},
    {KEY_STEP_BYTE, 0x00, 0x009D},
    {KEY_STEP_BYTE, 0x00, 0x001D},
    {KEY_STEP_BYTE, 0x00, 0x0058},
    {KEY_STEP_READ, 0x10, 0x6800},
    {KEY_STEP_BYTE, 0x00, 0x00D8},
    {KEY_STEP_BYTE, 0x00, 0x009D},
    {KEY_STEP_BYTE, 0x00, 0x0038},
    {KEY_STEP_BYTE, 0x00, 0x003B},
    {KEY_STEP_READ, 0x10, 0x8C00},
    {KEY_STEP_BYTE, 0x00, 0x00BB},
    {KEY_STEP_BYTE, 0x00, 0x00B8},
    {KEY_STEP_BYTE, 0x00, 0x0038},
    {KEY_STEP_BYTE, 0x00, 0x0058},
    {KEY_STEP_BYTE, 0x00, 0x00D8},
    {KEY_STEP_BYTE, 0x00, 0x00B8},
    {KEY_STEP_READ, 0x10, 0x52E0},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0052},
    {KEY_STEP_READ, 0x10, 0x53E0},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00D2},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0053},
    {KEY_STEP_READ, 0x10, 0x47E0},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00D3},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0047},
    {KEY_STEP_READ, 0x10, 0x4FE0},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00C7},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x004F},
    {KEY_STEP_READ, 0x10, 0x49E0},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00CF},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0049},
    {KEY_STEP_READ, 0x10, 0x51E0},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00C9},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0051},
    {KEY_STEP_READ, 0x10, 0x48E0},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00D1},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0048},
    {KEY_STEP_READ, 0x10, 0x50E0},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00C8},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0050},
    {KEY_STEP_READ, 0x10, 0x4BE0},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00D0},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x004B},
    {KEY_STEP_READ, 0x10, 0x4DE0},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00CB},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x004D},
    {KEY_STEP_READ, 0x10, 0x4700},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00CD},
    {KEY_STEP_BYTE, 0x00, 0x0047},
    {KEY_STEP_READ, 0x10, 0x4800},
    {KEY_STEP_BYTE, 0x00, 0x00C7},
    {KEY_STEP_BYTE, 0x00, 0x0048},
    {KEY_STEP_READ, 0x10, 0x4C00},
    {KEY_STEP_BYTE, 0x00, 0x00C8},
    {KEY_STEP_BYTE, 0x00, 0x004C},
    {KEY_STEP_READ, 0x10, 0x4F00},
    {KEY_STEP_BYTE, 0x00, 0x00CC},
    {KEY_STEP_BYTE, 0x00, 0x004F},
    {KEY_STEP_READ, 0x10, 0x5200},
    {KEY_STEP_BYTE, 0x00, 0x00CF},
    {KEY_STEP_BYTE, 0x00, 0x0052},
    {KEY_STEP_READ, 0x10, 0x5300},
    {KEY_STEP_BYTE, 0x00, 0x00D2},
    {KEY_STEP_BYTE, 0x00, 0x0053},
    {KEY_STEP_READ, 0x10, 0x4737},
    {KEY_STEP_BYTE, 0x00, 0x00D3},
    {KEY_STEP_BYTE, 0x00, 0x0045},
    {KEY_STEP_BYTE, 0x00, 0x00C5},
    {KEY_STEP_BYTE, 0x00, 0x0047},
    {KEY_STEP_READ, 0x10, 0x4C35},
    {KEY_STEP_BYTE, 0x00, 0x00C7},
    {KEY_STEP_BYTE, 0x00, 0x004C},
    {KEY_STEP_READ, 0x10, 0x4F31},
    {KEY_STEP_BYTE, 0x00, 0x00CC},
    {KEY_STEP_BYTE, 0x00, 0x004F},
    {KEY_STEP_READ, 0x10, 0x73E0},
    {KEY_STEP_BYTE, 0x00, 0x00CF},
    {KEY_STEP_BYTE, 0x00, 0x0045},
    {KEY_STEP_BYTE, 0x00, 0x00C5},
    {KEY_STEP_BYTE, 0x00, 0x001D},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x004B},
    {KEY_STEP_READ, 0x10, 0x74E0},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00CB},
    {KEY_STEP_BYTE, 0x00, 0x009D},
    {KEY_STEP_BYTE, 0x00, 0x001D},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x004D},
    {KEY_STEP_READ, 0x10, 0x77E0},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00CD},
    {KEY_STEP_BYTE, 0x00, 0x009D},
    {KEY_STEP_BYTE, 0x00, 0x001D},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0047},
    {KEY_STEP_READ, 0x10, 0xE02F},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00C7},
    {KEY_STEP_BYTE, 0x00, 0x009D},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0035},
    {KEY_STEP_READ, 0x10, 0x372A},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00B5},
    {KEY_STEP_BYTE, 0x00, 0x0037},
    {KEY_STEP_READ, 0x10, 0x4A2D},
    {KEY_STEP_BYTE, 0x00, 0x00B7},
    {KEY_STEP_BYTE, 0x00, 0x004A},
    {KEY_STEP_READ, 0x10, 0x4E2B},
    {KEY_STEP_BYTE, 0x00, 0x00CA},
    {KEY_STEP_BYTE, 0x00, 0x004E},
    {KEY_STEP_READ, 0x10, 0xE00D},
    {KEY_STEP_BYTE, 0x00, 0x00CE},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x001C},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x009C},
    {KEY_STEP_BYTE, 0x00, 0x0038},
    {KEY_STEP_BYTE, 0x00, 0x004D},
    {KEY_STEP_BYTE, 0x00, 0x00CD},
    {KEY_STEP_BYTE, 0x00, 0x004C},
    {KEY_STEP_BYTE, 0x00, 0x00CC},
    {KEY_STEP_BYTE, 0x00, 0x00B8},
    {KEY_STEP_READ, 0x00, 0x5200},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0052},
    {KEY_STEP_READ, 0x00, 0x5300},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00D2},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0053},
    {KEY_STEP_READ, 0x00, 0x4700},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00D3},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0047},
    {KEY_STEP_READ, 0x00, 0x4F00},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00C7},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x004F},
    {KEY_STEP_READ, 0x00, 0x4900},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00CF},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0049},
    {KEY_STEP_READ, 0x00, 0x5100},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00C9},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0051},
    {KEY_STEP_READ, 0x00, 0x4800},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00D1},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0048},
    {KEY_STEP_READ, 0x00, 0x5000},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00C8},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0050},
    {KEY_STEP_READ, 0x00, 0x4B00},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00D0},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x004B},
    {KEY_STEP_READ, 0x00, 0x4D00},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00CB},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x004D},
    {KEY_STEP_READ, 0x00, 0x4700},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00CD},
    {KEY_STEP_BYTE, 0x00, 0x0047},
    {KEY_STEP_READ, 0x00, 0x4800},
    {KEY_STEP_BYTE, 0x00, 0x00C7},
    {KEY_STEP_BYTE, 0x00, 0x0048},
    {KEY_STEP_READ, 0x00, 0x4C00},
    {KEY_STEP_BYTE, 0x00, 0x00C8},
    {KEY_STEP_BYTE, 0x00, 0x004C},
    {KEY_STEP_READ, 0x00, 0x4F00},
    {KEY_STEP_BYTE, 0x00, 0x00CC},
    {KEY_STEP_BYTE, 0x00, 0x004F},
    {KEY_STEP_READ, 0x00, 0x5200},
    {KEY_STEP_BYTE, 0x00, 0x00CF},
    {KEY_STEP_BYTE, 0x00, 0x0052},
    {KEY_STEP_READ, 0x00, 0x5300},
    {KEY_STEP_BYTE, 0x00, 0x00D2},
    {KEY_STEP_BYTE, 0x00, 0x0053},
    {KEY_STEP_READ, 0x00, 0x4737},
    {KEY_STEP_BYTE, 0x00, 0x00D3},
    {KEY_STEP_BYTE, 0x00, 0x0045},
    {KEY_STEP_BYTE, 0x00, 0x00C5},
    {KEY_STEP_BYTE, 0x00, 0x0047},
    {KEY_STEP_READ, 0x00, 0x4C35},
    {KEY_STEP_BYTE, 0x00, 0x00C7},
    {KEY_STEP_BYTE, 0x00, 0x004C},
    {KEY_STEP_READ, 0x00, 0x4F31},
    {KEY_STEP_BYTE, 0x00, 0x00CC},
    {KEY_STEP_BYTE, 0x00, 0x004F},
    {KEY_STEP_READ, 0x00, 0x7300},
    {KEY_STEP_BYTE, 0x00, 0x00CF},
    {KEY_STEP_BYTE, 0x00, 0x0045},
    {KEY_STEP_BYTE, 0x00, 0x00C5},
    {KEY_STEP_BYTE, 0x00, 0x001D},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x004B},
    {KEY_STEP_READ, 0x00, 0x7400},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00CB},
    {KEY_STEP_BYTE, 0x00, 0x009D},
    {KEY_STEP_BYTE, 0x00, 0x001D},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x004D},
    {KEY_STEP_READ, 0x00, 0x7700},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00CD},
    {KEY_STEP_BYTE, 0x00, 0x009D},
    {KEY_STEP_BYTE, 0x00, 0x001D},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0047},
    {KEY_STEP_READ, 0x00, 0x352F},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00C7},
    {KEY_STEP_BYTE, 0x00, 0x009D},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0035},
    {KEY_STEP_READ, 0x00, 0x372A},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00B5},
    {KEY_STEP_BYTE, 0x00, 0x0037},
    {KEY_STEP_READ, 0x00, 0x4A2D},
    {KEY_STEP_BYTE, 0x00, 0x00B7},
    {KEY_STEP_BYTE, 0x00, 0x004A},
    {KEY_STEP_READ, 0x00, 0x4E2B},
    {KEY_STEP_BYTE, 0x00, 0x00CA},
    {KEY_STEP_BYTE, 0x00, 0x004E},
    {KEY_STEP_READ, 0x00, 0x1C0D},
    {KEY_STEP_BYTE, 0x00, 0x00CE},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x001C},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x009C},
    {KEY_STEP_BYTE, 0x00, 0x0038},
    {KEY_STEP_BYTE, 0x00, 0x004D},
    {KEY_STEP_BYTE, 0x00, 0x00CD},
    {KEY_STEP_BYTE, 0x00, 0x004C},
    {KEY_STEP_BYTE, 0x00, 0x00CC},
    {KEY_STEP_BYTE, 0x00, 0x00B8},
    {KEY_STEP_BYTE, 0x00, 0x003A},
    {KEY_STEP_BYTE, 0x00, 0x00BA},
    {KEY_STEP_BYTE, 0x00, 0x003A},
    {KEY_STEP_BYTE, 0x00, 0x00BA},
    {KEY_STEP_BYTE, 0x00, 0x0045},
    {KEY_STEP_BYTE, 0x00, 0x00C5},
    {KEY_STEP_BYTE, 0x00, 0x0045},
    {KEY_STEP_BYTE, 0x00, 0x00C5},
    {KEY_STEP_BYTE, 0x00, 0x0046},
    {KEY_STEP_BYTE, 0x00, 0x00C6},
    {KEY_STEP_BYTE, 0x00, 0x0046},
    {KEY_STEP_BYTE, 0x00, 0x00C6},
    {KEY_STEP_READ, 0x10, 0x0300},
    {KEY_STEP_BYTE, 0x00, 0x001D},
    {KEY_STEP_BYTE, 0x00, 0x0003},
    {KEY_STEP_READ, 0x10, 0x2E03},
    {KEY_STEP_BYTE, 0x00, 0x0083},
    {KEY_STEP_BYTE, 0x00, 0x009D},
    {KEY_STEP_BYTE, 0x00, 0x001D},
    {KEY_STEP_BYTE, 0x00, 0x002E},
    {KEY_STEP_READ, 0x10, 0x0000},
    {KEY_STEP_BYTE, 0x00, 0x00AE},
    {KEY_STEP_BYTE, 0x00, 0x009D},
    {KEY_STEP_BYTE, 0x00, 0x001D},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0046},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00C6},
    {KEY_STEP_BYTE, 0x00, 0x009D},
    {KEY_STEP_BYTE, 0x00, 0x00E1},
    {KEY_STEP_BYTE, 0x00, 0x001D},
    {KEY_STEP_BYTE, 0x00, 0x0045},
    {KEY_STEP_BYTE, 0x00, 0x00E1},
    {KEY_STEP_BYTE, 0x00, 0x009D},
    {KEY_STEP_BYTE, 0x00, 0x00C5},
    {KEY_STEP_BYTE, 0x00, 0x002A},
    {KEY_STEP_BYTE, 0x00, 0x00AA},
    {KEY_STEP_BYTE, 0x00, 0x0036},
    {KEY_STEP_BYTE, 0x00, 0x00B6},
    {KEY_STEP_BYTE, 0x00, 0x001D},
    {KEY_STEP_BYTE, 0x00, 0x009D},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x001D},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x009D},
    {KEY_STEP_BYTE, 0x00, 0x0038},
    {KEY_STEP_BYTE, 0x00, 0x00B8},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x0038},
    {KEY_STEP_BYTE, 0x00, 0x00E0},
    {KEY_STEP_BYTE, 0x00, 0x00B8},
};
/* clang-format on */

#define STEPS (sizeof(d1key) / sizeof(d1key[0]))

static VmhostFake fake;
static Vm vm;

static void start(void)
{
    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("the BIOS laid", bios_start(&vm));
}

static uint8_t data8(uint16_t at)
{
    return fake.memory[0x400U + at];
}

static uint16_t call(uint16_t ax, keyboard_call_t *answer_out, bool *zero_out)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.eax = ax;
    *answer_out = keyboard_call(&vm, &regs);
    *zero_out = (regs.eflags & CPU_FLAG_ZERO) != 0;

    return (uint16_t) regs.eax;
}

static void test_d1key(void)
{
    uint16_t expected[STEPS];
    uint8_t functions[STEPS];
    uint32_t waiting = 0;
    uint32_t matched = 0;
    keyboard_call_t answer;
    bool zero;

    start();
    for (uint32_t at = 0; at < STEPS; at++) {
        const KeyStep *step = &d1key[at];

        if (step->kind == KEY_STEP_BYTE) {
            (void) keyboard_byte(&vm, (uint8_t) step->value);
        } else {
            expected[waiting] = step->value;
            functions[waiting] = step->function;
            waiting++;
        }
        while (matched < waiting) {
            uint16_t got = call((uint16_t) (functions[matched] << 8), &answer, &zero);

            if (answer == KeyboardWait) {
                break;
            }
            host_expect_u32("a key as Windows 95's box gave it", got, expected[matched]);
            matched++;
        }
    }
    host_expect_u32("every key D1 read came", matched, waiting);
    host_expect("and nothing else", call(0x0100, &answer, &zero) == 0x0100 && zero);
}

/* The flags 12h gives, and the lights, as D1KEY sampled them (K4L, K5). */
static void test_flags(void)
{
    /* A press a line. */
    /* clang-format off */
    static const struct
    {
        uint8_t bytes[2];
        uint16_t ax;
        uint8_t lights;
    } presses[] = {
        {{0x3A, 0x00}, 0x4040, 0x04}, /* Caps Lock pressed: on, held, lit */
        {{0xBA, 0x00}, 0x0040, 0x04}, /* let go */
        {{0x3A, 0x00}, 0x4000, 0x00}, /* pressed again: off, held */
        {{0xBA, 0x00}, 0x0000, 0x00},
        {{0x45, 0xC5}, 0x0020, 0x02}, /* Num Lock */
        {{0x45, 0xC5}, 0x0000, 0x00},
        {{0x46, 0xC6}, 0x0010, 0x01}, /* Scroll Lock */
        {{0x46, 0x00}, 0x1000, 0x00},
        {{0xC6, 0x00}, 0x0000, 0x00},
        {{0x2A, 0x00}, 0x0002, 0x00}, /* left Shift */
        {{0xAA, 0x00}, 0x0000, 0x00},
        {{0x36, 0x00}, 0x0001, 0x00}, /* right Shift */
        {{0xB6, 0x00}, 0x0000, 0x00},
        {{0x1D, 0x00}, 0x0104, 0x00}, /* left Ctrl */
        {{0x9D, 0x00}, 0x0000, 0x00},
        {{0xE0, 0x1D}, 0x0404, 0x00}, /* right Ctrl */
        {{0xE0, 0x9D}, 0x0000, 0x00},
        {{0x38, 0x00}, 0x0208, 0x00}, /* left Alt */
        {{0xB8, 0x00}, 0x0000, 0x00},
        {{0xE0, 0x38}, 0x0808, 0x00}, /* right Alt */
        {{0xE0, 0xB8}, 0x0000, 0x00},
    };
    /* clang-format on */
    keyboard_call_t answer;
    bool zero;

    start();
    for (uint32_t i = 0; i < sizeof(presses) / sizeof(presses[0]); i++) {
        (void) keyboard_byte(&vm, presses[i].bytes[0]);
        if (presses[i].bytes[1] != 0) {
            (void) keyboard_byte(&vm, presses[i].bytes[1]);
        }
        host_expect_u32("12h as D1 sampled it", call(0x1200, &answer, &zero), presses[i].ax);
        host_expect_u32("the lights", data8(0x97), presses[i].lights);
        host_expect_u32("40:96 at rest but for the right side", data8(0x96) & 0xF3, 0x10);
    }
}

/* Twenty keys typed ahead: the buffer keeps the first fifteen, full (D1KEY's ahead). */
static void test_ahead(void)
{
    static const uint8_t letters[] = {0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24,
                                      0x25, 0x26, 0x32, 0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14};
    keyboard_call_t answer;
    bool zero;

    start();
    for (uint32_t i = 0; i < sizeof(letters); i++) {
        (void) keyboard_byte(&vm, letters[i]);
        (void) keyboard_byte(&vm, (uint8_t) (letters[i] | 0x80));
    }
    host_expect("full", !keyboard_room(&vm));
    for (uint32_t i = 0; i < 15; i++) {
        host_expect_u32("the keys typed first", call(0x1000, &answer, &zero) >> 8, letters[i]);
    }
    host_expect("the last five dropped", call(0x1100, &answer, &zero) == 0x1100 && zero);
}

/* Ctrl+Break: the buffer emptied but for 0000, 40:71 marked, INT 1Bh asked for. */
static void test_break(void)
{
    keyboard_call_t answer;
    bool zero;

    start();
    (void) keyboard_byte(&vm, 0x1E);
    (void) keyboard_byte(&vm, 0x1D);
    (void) keyboard_byte(&vm, 0xE0);
    host_expect("Ctrl+Break asks for INT 1Bh", keyboard_byte(&vm, 0x46));
    (void) keyboard_byte(&vm, 0xE0);
    host_expect("its release asks for nothing", !keyboard_byte(&vm, 0xC6));
    host_expect_u32("40:71 marked", data8(0x71), 0x80);
    host_expect_u32("the buffer holds 0000 only", call(0x1000, &answer, &zero), 0x0000);
    host_expect("then nothing", call(0x1000, &answer, &zero) == 0x1000 && answer == KeyboardWait);
}

static void test_reads(void)
{
    keyboard_call_t answer;
    bool zero;

    start();
    host_expect("00h with no key waits",
                call(0x0000, &answer, &zero) == 0x0000 && answer == KeyboardWait);
    host_expect("01h with no key: ZF", call(0x0100, &answer, &zero) == 0x0100 && zero);
    host_expect_u32("05h stores a key", call(0x0500, &answer, &zero) & 0xFF, 0);
    host_expect("01h sees it without taking it", call(0x0100, &answer, &zero) == 0x0000 && !zero);
    host_expect_u32("00h takes it", call(0x0000, &answer, &zero), 0x0000);
    host_expect("not INT 16h's",
                call(0x7700, &answer, &zero) == 0x7700 && answer == KeyboardNotOurs);

    /* Alt with the keypad's 6 and 5 makes nothing, held or let go (D1KEY). */
    (void) keyboard_byte(&vm, 0x38);
    (void) keyboard_byte(&vm, 0x4D);
    (void) keyboard_byte(&vm, 0xCD);
    (void) keyboard_byte(&vm, 0x4C);
    (void) keyboard_byte(&vm, 0xCC);
    (void) keyboard_byte(&vm, 0xB8);
    host_expect("Alt and the keypad make no key", call(0x0100, &answer, &zero) == 0x0100 && zero);

    /* Pause's bytes make no key and leave the flags. */
    static const uint8_t pause[] = {0xE1, 0x1D, 0x45, 0xE1, 0x9D, 0xC5};

    for (uint32_t i = 0; i < sizeof(pause); i++) {
        (void) keyboard_byte(&vm, pause[i]);
    }
    host_expect("Pause makes no key", call(0x0100, &answer, &zero) == 0x0100 && zero);
    host_expect_u32("nor Ctrl or Num Lock", data8(0x17), 0x00);
}

/* A DPMI client in protected mode: its keys go to the BIOS's own buffer all the same. */
static void test_client(void)
{
    static CpuSegments segments;
    uint16_t code = 0;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("the BIOS laid", bios_start(&vm));
    memset(&segments, 0, sizeof(segments));
    cpu_segments_start(&vm, &segments);
    vm.low = true;
    (void) keyboard_byte(&vm, 0x1E);
    host_expect_u32("the buffer's tail in the data area", fake.memory[0x41C], 0x20);
    host_expect("taken", keyboard_take(&vm, &code) && code == 0x1E61);
}

void test_vmhost_keyboard(void)
{
    test_d1key();
    test_flags();
    test_ahead();
    test_break();
    test_reads();
    test_client();
}
