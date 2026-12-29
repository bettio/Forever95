/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Windows 95's fault table for 16-bit programs, shown by hand: the hand
 * image's C:\WIN16\FAULTS.EXE (ADR-294, ADR-295, ADR-297, ADR-959), a button
 * per case, each run in this task from its dialog. Where the program goes on, a
 * box says what it found after the fault, and a line says the same for the
 * demo's test; where the table ends the task, the fatal box comes first. On a
 * PC each of its writes through a segment that forbids it asks first; QEMU's
 * own processor lets those just past a limit and through CS land.
 */
#include "kit.h"

const char w16_name[] = "FAULTS";

UINT WINAPI AllocSelector(UINT sel);
UINT WINAPI SetSelectorLimit(UINT sel, DWORD limit);

/* limits.asm's and fdcs.asm's. */
WORD gmem_limit(WORD selector);
void fd_cs_write(WORD value);
WORD fd_cs_read(void);

WORD fd_divide(WORD dividend, WORD divisor);
#pragma aux fd_divide = "xor dx, dx" "div bx" parm[ax][bx] value[ax] modify[dx];
void fd_invalid(void);
#pragma aux fd_invalid = 0x0F 0x0B;
void fd_null_write(void);
#pragma aux fd_null_write = "push es" "xor ax, ax" "mov es, ax" "mov byte ptr es:[0], 55h" \
    "pop es" modify[ax];
void fd_bad_load(void);
#pragma aux fd_bad_load = "push es" "mov ax, 0FFF7h" "mov es, ax" "pop es" modify[ax];
void fd_halt(void);
#pragma aux fd_halt = "hlt";

#define CASE_DIVIDE 101
#define CASE_BAD_LOAD 102
#define CASE_INVALID 103
#define CASE_NULL_WRITE 104
#define CASE_HALT 105
#define CASE_PAST_LIMIT 106
#define CASE_FAR_PAST 107
#define CASE_CS_WRITE 108
#define CASE_IN_USE 109

static char host_path[] = "C:\\WINDOWS\\SYSTEM\\W16HOST.EXE";
static char text[128];

/* What a case the program went on from found: a line for the test, a box for the person. */
static void went_on(HWND hdlg, int which, LPCSTR what, WORD value)
{
    w16_line("went_on");
    w16_dec("case", which);
    w16_hex("value", value, 4);
    w16_flush();
    wsprintf(text, "The program went on. %s: %04X.", what, value);
    MessageBox(hdlg, text, "Faults", MB_OK | MB_ICONINFORMATION);
}

/* The byte just past DGROUP's limit, read through a selector of a larger limit. */
static BYTE past_limit(void)
{
    WORD dsel = w16_ds();
    WORD lim = gmem_limit(dsel);
    WORD big = AllocSelector(dsel);
    BYTE value = 0;

    if (big != 0) {
        SetSelectorLimit(big, (DWORD) lim + 0x200);
        value = *(BYTE FAR *) MAKELP(big, lim + 1);
        FreeSelector(big);
    }
    return value;
}

static void run_case(HWND hdlg, int which)
{
    OFSTRUCT o;
    WORD dsel = w16_ds();

    switch (which) {
    case CASE_DIVIDE:
        went_on(hdlg, which, "5 divided by 0 left the quotient", fd_divide(5, 0));
        break;
    case CASE_BAD_LOAD:
        fd_bad_load();
        went_on(hdlg, which, "ES was not loaded; the selector", 0xFFF7);
        break;
    case CASE_INVALID:
        fd_invalid();
        went_on(hdlg, which, "The invalid instruction was passed", 0x0F0B);
        break;
    case CASE_NULL_WRITE:
        fd_null_write();
        went_on(hdlg, which, "The write through a null ES was skipped; its byte", 0x55);
        break;
    case CASE_HALT:
        fd_halt();
        went_on(hdlg, which, "HLT was passed", 0xF4);
        break;
    case CASE_PAST_LIMIT:
        *(BYTE FAR *) MAKELP(dsel, gmem_limit(dsel) + 1) = 0x55;
        went_on(hdlg, which, "The byte just past the limit now reads", past_limit());
        break;
    case CASE_FAR_PAST:
        *(WORD FAR *) MAKELP(dsel, 0xFFF0) = 0x1234;
        went_on(hdlg, which, "The write far past the limit was passed; its word", 0x1234);
        break;
    case CASE_CS_WRITE:
        fd_cs_write(0x1234);
        went_on(hdlg, which, "The word written through CS reads back", fd_cs_read());
        break;
    case CASE_IN_USE:
        if (OpenFile(host_path, &o, OF_READWRITE) == HFILE_ERROR) {
            went_on(hdlg, which, "OpenFile failed; its error", o.nErrCode);
        } else {
            went_on(hdlg, which, "OpenFile opened the file; its error", o.nErrCode);
        }
        break;
    default:
        break;
    }
}

BOOL FAR PASCAL __export FaultsProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
{
    (void) lp;
    if (msg == WM_INITDIALOG) {
        return TRUE;
    }
    if (msg == WM_COMMAND && wp == IDCANCEL) {
        EndDialog(hdlg, 0);
        return TRUE;
    }
    if (msg == WM_COMMAND && wp >= CASE_DIVIDE && wp <= CASE_IN_USE) {
        run_case(hdlg, (int) wp);
        return TRUE;
    }
    return FALSE;
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];

    DialogBox(instance, "FAULTS", NULL, (DLGPROC) FaultsProc);

    return 28;
}
