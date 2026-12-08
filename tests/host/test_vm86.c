/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What raised a virtual-8086 general protection fault (ADR-270): each kind
 * the monitor hands its host, and each it emulates to keep the interrupt
 * flag virtual, with its length past its prefixes and its operand size; and
 * the bytes that end too soon.
 */

#include "host_test.h"

#include "decode.h"

static Vm86Instruction decoded(const uint8_t *bytes, uint32_t available, bool *complete)
{
    Vm86Instruction instruction;

    *complete = vm86_decode(bytes, available, &instruction);

    return instruction;
}

void test_vm86(void)
{
    static const uint8_t int21[] = {0xCD, 0x21};
    static const uint8_t int3[] = {0xCC};
    static const uint8_t into[] = {0xCE};
    static const uint8_t hlt[] = {0xF4};
    static const uint8_t out_imm[] = {0xE6, 0x80};
    static const uint8_t in_dx[] = {0xEC};
    static const uint8_t rep_outsw[] = {0xF3, 0x66, 0x6F};
    static const uint8_t prefixed_int[] = {0x2E, 0x66, 0xCD, 0x30};
    static const uint8_t mov[] = {0x8B, 0x07};
    static const uint8_t prefixes[VM86_INSTRUCTION_MAX] = {
        0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66};
    bool complete;
    Vm86Instruction got;

    got = decoded(int21, sizeof(int21), &complete);
    host_expect("INT 21h",
                complete && got.op == Vm86OpInterrupt && got.vector == 0x21 && got.length == 2);
    got = decoded(int3, sizeof(int3), &complete);
    host_expect("INT 3",
                complete && got.op == Vm86OpInterrupt && got.vector == 3 && got.length == 1);
    got = decoded(into, sizeof(into), &complete);
    host_expect("INTO", complete && got.op == Vm86OpInterrupt && got.vector == 4);
    got = decoded(hlt, sizeof(hlt), &complete);
    host_expect("HLT", complete && got.op == Vm86OpHalt && got.length == 1);
    got = decoded(out_imm, sizeof(out_imm), &complete);
    host_expect("OUT 80h", complete && got.op == Vm86OpPort && got.port == 0x80 &&
                               !got.port_in_dx && got.length == 2);
    got = decoded(in_dx, sizeof(in_dx), &complete);
    host_expect("IN DX", complete && got.op == Vm86OpPort && got.port_in_dx && got.length == 1);
    got = decoded(rep_outsw, sizeof(rep_outsw), &complete);
    host_expect("REP OUTSD", complete && got.op == Vm86OpPort && got.port_in_dx && got.length == 3);
    got = decoded(prefixed_int, sizeof(prefixed_int), &complete);
    host_expect("INT 30h prefixed",
                complete && got.op == Vm86OpInterrupt && got.vector == 0x30 && got.length == 4);
    static const uint8_t cli[] = {0xFA};
    static const uint8_t sti[] = {0xFB};
    static const uint8_t pushfd[] = {0x66, 0x9C};
    static const uint8_t popf[] = {0x9D};
    static const uint8_t iretd[] = {0x2E, 0x66, 0xCF};

    got = decoded(cli, sizeof(cli), &complete);
    host_expect("CLI", complete && got.op == Vm86OpCli && got.length == 1);
    got = decoded(sti, sizeof(sti), &complete);
    host_expect("STI", complete && got.op == Vm86OpSti && got.length == 1);
    got = decoded(pushfd, sizeof(pushfd), &complete);
    host_expect("PUSHFD", complete && got.op == Vm86OpPushf && got.operand32 && got.length == 2);
    got = decoded(popf, sizeof(popf), &complete);
    host_expect("POPF", complete && got.op == Vm86OpPopf && !got.operand32 && got.length == 1);
    got = decoded(iretd, sizeof(iretd), &complete);
    host_expect("IRETD prefixed",
                complete && got.op == Vm86OpIret && got.operand32 && got.length == 3);
    got = decoded(mov, sizeof(mov), &complete);
    host_expect("anything else", complete && got.op == Vm86OpOther);
    got = decoded(int21, 1, &complete);
    host_expect("INT without its vector", !complete);
    got = decoded(prefixed_int, 2, &complete);
    host_expect("prefixes only", !complete);
    got = decoded(prefixes, sizeof(prefixes), &complete);
    host_expect("fifteen prefixes", !complete);
}
