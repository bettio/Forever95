/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The handle of the code a function lies in, blocks of memory wired and let
 * go again, and what a program copies of an instance's data: its own, and of
 * what is no instance.
 */
#include "kit.h"

const char w16_name[] = "W16WIRED";

static char data[16];

LRESULT FAR PASCAL __export W16WiredProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    return DefWindowProc(hwnd, msg, wp, lp);
}

static void code(void)
{
    FARPROC own = (FARPROC) W16WiredProc;
    FARPROC made = MakeProcInstance(own, (HINSTANCE) w16_init[5]);
    DWORD handle = (DWORD) (void FAR *) MAKELP(0, GetCodeHandle(own));
    DWORD block = GlobalHandle(HIWORD(own));

    w16_line("code");
    w16_dec("handle", LOWORD(handle) == LOWORD(block));
    w16_dec("locked", GlobalLock((HGLOBAL) LOWORD(handle)) != NULL);
    GlobalUnlock((HGLOBAL) LOWORD(handle));
    w16_dec("instance", GetCodeHandle(made) == GetCodeHandle(own));
    w16_dec("export", GetCodeHandle((FARPROC) code) ==
                          GetCodeHandle(own));
    w16_flush();
    FreeProcInstance(made);
}

static void wires(void)
{
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, 100);
    HGLOBAL loose = GlobalAlloc(GMEM_MOVEABLE | GMEM_DISCARDABLE, 100);
    LPSTR at = (LPSTR) GlobalWire(block);

    w16_line("wired");
    w16_dec("there", at != NULL);
    w16_dec("same", at == (LPSTR) GlobalLock(block));
    GlobalUnlock(block);
    w16_hex("flags", GlobalFlags(block), 4);
    w16_dec("again", GlobalWire(block) == at);
    w16_dec("off", GlobalUnWire(block));
    w16_hex("flags", GlobalFlags(block), 4);
    w16_dec("off2", GlobalUnWire(block));
    w16_hex("flags", GlobalFlags(block), 4);
    w16_dec("off3", GlobalUnWire(block));
    w16_flush();
    w16_line("loose");
    w16_dec("there", GlobalWire(loose) != NULL);
    w16_hex("flags", GlobalFlags(loose), 4);
    w16_dec("off", GlobalUnWire(loose));
    w16_hex("flags", GlobalFlags(loose), 4);
    w16_dec("off2", GlobalUnWire(loose));
    w16_flush();
    w16_line("no_block");
    w16_dec("wire", GlobalWire(NULL) != NULL);
    w16_dec("unwire", GlobalUnWire(NULL));
    w16_flush();
    GlobalFree(block);
    GlobalFree(loose);
}

static void instances(void)
{
    HINSTANCE own = (HINSTANCE) w16_init[5];

    lstrcpy(data, "own data");
    w16_line("data");
    w16_dec("own", GetInstanceData(own, (BYTE *) data, sizeof(data)));
    w16_text("text", data);
    w16_dec("nought", GetInstanceData(own, (BYTE *) data, 0));
    w16_dec("none", GetInstanceData(NULL, (BYTE *) data, sizeof(data)));
    w16_text("text", data);
    w16_flush();
}

int w16_main(void)
{
    code();
    wires();
    instances();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
