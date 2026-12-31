/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KEYBOARD's tables: a key's scan code and character, its name, and what it
 * types with other keys held.
 */
#include "kit.h"

const char w16_name[] = "W16KNAM";

static void mapped(const char *tag, UINT kind, const BYTE *codes, int count)
{
    char text[90];
    int i, used = 0;

    for (i = 0; i < count; i++) {
        used += wsprintf(text + used, "%x:%x ", codes[i], MapVirtualKey(codes[i], kind));
    }
    w16_line(tag);
    w16_text("map", text);
    w16_flush();
}

static void named(const char *tag, LONG key, int size)
{
    char text[24];
    int length;

    lstrcpy(text, "untouched");
    length = GetKeyNameText(key, text, size);
    w16_line(tag);
    w16_dec("length", length);
    w16_text("name", text);
    w16_flush();
}

static void typed(const char *tag, UINT key, int held, BYTE lock)
{
    static BYTE keys[256];
    DWORD typed_as = 0xEEEEEEEEUL;
    int count;

    if (held != 0) {
        keys[held] = 0x80;
    }
    keys[VK_CAPITAL] = lock;
    count = ToAscii(key, MapVirtualKey(key, 0), keys, &typed_as, 0);
    keys[held] = 0;
    w16_line(tag);
    w16_dec("count", count);
    w16_hex("as", typed_as, 8);
    w16_flush();
}

int w16_main(void)
{
    static const BYTE keys[] = {'A', 'Z', '1', VK_RETURN, VK_SPACE, VK_ESCAPE, VK_F1, VK_LEFT, VK_SHIFT, 0xBC, 0xFF};
    static const BYTE scans[] = {0x01, 0x02, 0x1E, 0x1C, 0x3B, 0x4B, 0x2A, 0x36, 0x7F};

    mapped("scan", 0, keys, sizeof(keys));
    mapped("key", 1, scans, sizeof(scans));
    mapped("char", 2, keys, sizeof(keys));
    named("enter", 0x001C0001L, 24);
    named("keypad", 0x011C0001L, 24);
    named("escape", 0x00010001L, 24);
    named("f1", 0x003B0001L, 24);
    named("shift", 0x002A0001L, 24);
    named("rshift", 0x00360001L, 24);
    named("either", 0x02360001L, 24);
    named("rctrl", 0x011D0001L, 24);
    named("a", 0x001E0001L, 24);
    named("cut", 0x001C0001L, 3);
    named("nokey", 0x00700001L, 24);
    typed("a", 'A', 0, 0);
    typed("shift", 'A', VK_SHIFT, 0);
    typed("caps", 'A', 0, 1);
    typed("ctrl", 'A', VK_CONTROL, 0);
    typed("one", '1', VK_SHIFT, 0);
    typed("arrow", VK_LEFT, 0, 0);
    typed("enter", VK_RETURN, 0, 0);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
