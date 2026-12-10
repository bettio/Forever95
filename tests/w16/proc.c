/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * MakeProcInstance: a thunk that gives a procedure of the program's its
 * data segment in AX, "mov ax, DGROUP; jmp far procedure"; a freed thunk
 * made again; CallWindowProc to the program's own procedure, which gets its
 * data segment in AX too; and a library's procedure, which loads its own,
 * answered as it is.
 */
#include "kit.h"

const char w16_name[] = "W16PROC";

/* procax.asm's: AX as its caller left it. */
WORD FAR PASCAL W16AxOf(void);
/* procax.asm's, shaped as a window procedure. */
LRESULT FAR PASCAL W16AxWp(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

typedef WORD(FAR PASCAL *WordCall)(void);

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    FARPROC thunk;
    FARPROC again;
    FARPROC proc;
    BYTE FAR *code;
    HINSTANCE h;

    thunk = MakeProcInstance((FARPROC) W16AxOf, instance);
    code = (BYTE FAR *) thunk;
    w16_line("thunk");
    w16_dec("differs", thunk != (FARPROC) W16AxOf);
    w16_hex("mov", code[0], 2);
    w16_dec("dgroup_ok", *(WORD FAR *) (code + 1) == w16_ds());
    w16_hex("jmp", code[3], 2);
    w16_dec("target_ok", *(DWORD FAR *) (code + 4) == (DWORD) (FARPROC) W16AxOf);
    w16_flush();
    w16_line("called");
    w16_dec("ax_is_dgroup", ((WordCall) thunk)() == w16_ds());
    w16_flush();
    FreeProcInstance(thunk);
    again = MakeProcInstance((FARPROC) W16AxOf, instance);
    w16_line("again");
    w16_dec("same", again == thunk);
    w16_flush();
    FreeProcInstance(again);

    w16_line("callwindowproc");
    w16_dec("ax_is_dgroup",
            (WORD) CallWindowProc((FARPROC) W16AxWp, NULL, WM_NULL, 0, 0L) == w16_ds());
    w16_flush();

    h = LoadLibrary("W16LIB.DLL");
    proc = GetProcAddress(h, "W16Instance");
    w16_line("library");
    w16_dec("same", proc != NULL && MakeProcInstance(proc, h) == proc);
    w16_flush();
    FreeLibrary(h);
    return 16;
}
