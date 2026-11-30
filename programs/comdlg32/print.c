/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * PrintDlgA and PageSetupDlgA on a machine with no printer, as Windows 95
 * answers them there (86B:215-307, 99B:4-95; Q99P1, Q99P6): FALSE and
 * PDERR_NODEFAULTPRN, the structure untouched. A PrintDlgA asking only for
 * the default printer's handles shows nothing and leaves the last error;
 * every other call says there is no printer in a box captioned with the
 * owner's title, unless PD_NOWARNING or PSD_NOWARNING silences it, and
 * leaves the last error 0. Notepad then carries on (SE3:271-297).
 */

#include "comdlg32.h"

#define PRINTDLG_SIZE 66
#define PAGESETUPDLG_SIZE 84

/* Where each structure keeps its Flags, after the size, the owner and the handles. */
#define PRINTDLG_FLAGS 20
#define PAGESETUPDLG_FLAGS 16

#define PD_RETURNDEFAULT 0x00000400UL
/* PD_NOWARNING and PSD_NOWARNING are one bit. */
#define NO_WARNING 0x00000080UL

#define TITLE_SIZE 128
#define TEXT_SIZE 512

typedef struct
{
    DWORD lStructSize;
    HWND hwndOwner;
} PrintHead;

static DWORD flags_at(const void *structure, DWORD offset)
{
    return *(const DWORD *) ((const BYTE *) structure + offset);
}

/*
 * The box's caption is the owner's title; with no owner it is empty
 * (PROVISIONAL: every measured call had one).
 */
static BOOL no_printer(HWND owner, DWORD flags)
{
    char title[TITLE_SIZE];
    char text[TEXT_SIZE];

    if ((flags & NO_WARNING) == 0) {
        title[0] = '\0';
        text[0] = '\0';
        if (owner != 0) {
            GetWindowTextA(owner, title, sizeof(title));
        }
        LoadStringA(comdlg32_instance, COMDLG32_STRING_NO_PRINTER, text, sizeof(text));
        MessageBoxA(owner, text, title, MB_OK | MB_ICONEXCLAMATION);
    }
    SetLastError(0);
    comdlg32_error = PDERR_NODEFAULTPRN;

    return FALSE;
}

/*
 * A structure of another size is refused as the file boxes refuse theirs,
 * CDERR_STRUCTSIZE and the last error untouched (PROVISIONAL: not measured
 * for these two).
 */
static BOOL sized(const PrintHead *head, DWORD size)
{
    if (head == NULL || head->lStructSize != size) {
        comdlg32_error = CDERR_STRUCTSIZE;
        return FALSE;
    }

    return TRUE;
}

BOOL WINAPI PrintDlgA(void *lppd)
{
    const PrintHead *head = (const PrintHead *) lppd;

    if (!sized(head, PRINTDLG_SIZE)) {
        return FALSE;
    }
    if ((flags_at(lppd, PRINTDLG_FLAGS) & PD_RETURNDEFAULT) != 0) {
        comdlg32_error = PDERR_NODEFAULTPRN;
        return FALSE;
    }

    return no_printer(head->hwndOwner, flags_at(lppd, PRINTDLG_FLAGS));
}

/* PSD_RETURNDEFAULT and PSD_DISABLEPRINTER do not silence the box (99B:56-95). */
BOOL WINAPI PageSetupDlgA(void *lppsd)
{
    const PrintHead *head = (const PrintHead *) lppsd;

    if (!sized(head, PAGESETUPDLG_SIZE)) {
        return FALSE;
    }

    return no_printer(head->hwndOwner, flags_at(lppsd, PAGESETUPDLG_FLAGS));
}
