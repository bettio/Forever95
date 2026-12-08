/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "decode.h"

#include <stdbool.h>
#include <stdint.h>

static bool is_prefix(uint8_t byte)
{
    switch (byte) {
    case 0x26: /* ES: */
    case 0x2E: /* CS: */
    case 0x36: /* SS: */
    case 0x3E: /* DS: */
    case 0x64: /* FS: */
    case 0x65: /* GS: */
    case 0x66: /* operand size */
    case 0x67: /* address size */
    case 0xF0: /* LOCK */
    case 0xF2: /* REPNE */
    case 0xF3: /* REP */
        return true;
    default:
        return false;
    }
}

bool vm86_decode(const uint8_t *bytes, uint32_t available, Vm86Instruction *out)
{
    uint32_t at = 0;

    out->op = Vm86OpOther;
    out->vector = 0;
    out->port = 0;
    out->port_in_dx = false;
    out->operand32 = false;

    while (at < available && at < VM86_INSTRUCTION_MAX && is_prefix(bytes[at])) {
        out->operand32 = out->operand32 || bytes[at] == 0x66;
        at++;
    }
    if (at >= available || at >= VM86_INSTRUCTION_MAX) {
        return false;
    }

    uint8_t opcode = bytes[at++];
    bool immediate =
        opcode == 0xCD || opcode == 0xE4 || opcode == 0xE5 || opcode == 0xE6 || opcode == 0xE7;

    if (immediate && at >= available) {
        return false;
    }

    switch (opcode) {
    case 0xCD:
        out->op = Vm86OpInterrupt;
        out->vector = bytes[at++];
        break;
    case 0xCC:
        out->op = Vm86OpInterrupt;
        out->vector = 3;
        break;
    case 0xCE:
        out->op = Vm86OpInterrupt;
        out->vector = 4;
        break;
    case 0xF4:
        out->op = Vm86OpHalt;
        break;
    case 0xFA:
        out->op = Vm86OpCli;
        break;
    case 0xFB:
        out->op = Vm86OpSti;
        break;
    case 0x9C:
        out->op = Vm86OpPushf;
        break;
    case 0x9D:
        out->op = Vm86OpPopf;
        break;
    case 0xCF:
        out->op = Vm86OpIret;
        break;
    case 0xE4:
    case 0xE5:
    case 0xE6:
    case 0xE7:
        out->op = Vm86OpPort;
        out->port = bytes[at++];
        break;
    case 0xEC:
    case 0xED:
    case 0xEE:
    case 0xEF:
    case 0x6C:
    case 0x6D:
    case 0x6E:
    case 0x6F:
        out->op = Vm86OpPort;
        out->port_in_dx = true;
        break;
    default:
        break;
    }
    out->length = at;

    return true;
}
