/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KERNEL's selector calls: a copy of a block's selector sharing its bytes,
 * aliases of the program's code (F3h data with the code's limit, W2) and of
 * a data block, bases and limits read and changed, PrestoChangoSelector,
 * FreeSelector once and twice.
 */
#include "kit.h"

const char w16_name[] = "W16SEL";

/* KERNEL.170, which Watcom's header leaves out. */
UINT WINAPI AllocCStoDSAlias(UINT wSelector);

WORD sel_rights(WORD selector);
WORD sel_limit(WORD selector);
WORD sel_code(void);

static BYTE FAR *at(WORD selector, WORD offset)
{
    return (BYTE FAR *) MAKELP(selector, offset);
}

int w16_main(void)
{
    HGLOBAL g = GlobalAlloc(GMEM_FIXED, 256);
    WORD block = SELECTOROF(GlobalLock(g));
    WORD code = sel_code();
    WORD copy;
    WORD data;
    WORD text;
    WORD other;
    WORD first;

    *at(block, 0) = 0x11;
    *at(block, 16) = 0x22;
    copy = AllocSelector(block);
    *at(copy, 1) = 0x33;
    w16_line("alloc");
    w16_dec("copy_ok", copy != 0 && copy != block);
    w16_dec("same_base", GetSelectorBase(copy) == GetSelectorBase(block));
    w16_dec("same_limit", GetSelectorLimit(copy) == GetSelectorLimit(block));
    w16_dec("shared_write", *at(block, 1) == 0x33);
    w16_flush();

    data = AllocCStoDSAlias(code);
    w16_line("csalias");
    w16_dec("ok", data != 0);
    w16_hex("rights", sel_rights(data), 2);
    w16_dec("limit_is_code", sel_limit(data) == sel_limit(code));
    w16_dec("reads_code", *at(data, 0) == *at(code, 0) && *at(data, 1) == *at(code, 1));
    w16_flush();

    text = AllocDStoCSAlias(block);
    w16_line("dsalias");
    w16_dec("ok", text != 0);
    w16_hex("rights", sel_rights(text), 2);
    w16_flush();

    w16_line("setbase");
    w16_dec("ok", SetSelectorBase(copy, GetSelectorBase(block) + 16) == copy);
    w16_dec("reads_shifted", *at(copy, 0) == 0x22);
    w16_flush();
    w16_line("setlimit");
    w16_dec("answer", SetSelectorLimit(copy, 15));
    w16_hex("lsl", sel_limit(copy), 4);
    w16_flush();

    other = AllocSelector(0);
    w16_line("presto");
    w16_dec("ok", PrestoChangoSelector(block, other) == other);
    w16_hex("rights", sel_rights(other), 2);
    w16_dec("reads_block", *at(other, 0) == 0x11);
    w16_flush();

    first = FreeSelector(copy);
    w16_line("free");
    w16_dec("first", first);
    w16_dec("again_fails", FreeSelector(copy) == copy);
    w16_dec("block_not_ours", FreeSelector(block) == block);
    w16_flush();
    FreeSelector(data);
    FreeSelector(text);
    FreeSelector(other);
    GlobalUnlock(g);
    GlobalFree(g);
    return 29;
}
