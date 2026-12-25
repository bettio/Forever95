/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * COMDLG32.DLL, our own, in ring 3 as Windows 95's is (ADR-209), at Windows
 * 95's base and with its ordinals. Every call is answered here; none enters
 * the kernel (ADR-237).
 */

#include "comdlg32.h"

#include "file_title.h"
#include "views.h"

HINSTANCE comdlg32_instance;
DWORD comdlg32_error;

/*
 * Whether the program expects Windows 4.0 or later, as its EXE's subsystem
 * version says.
 */
static BOOL program_is_new(void)
{
    const BYTE *image = (const BYTE *) GetModuleHandleA(NULL);
    LONG header = *(const LONG *) (image + 0x3C);

    return *(const WORD *) (image + header + 0x48) >= 4;
}

/*
 * GetFileTitleA (86F:10-29, Q25NLS): a 4.0 program gets the name
 * SHGetFileInfoA shows for the path, copied when the buffer is longer than it,
 * the answer 0, or else the size it needs; an older program, or a path with no
 * name to show, the 3.x parse, whose title is copied when the buffer holds it
 * and its NUL. A path that cannot be read is refused as invalid, where Windows
 * 95 ends the program (Q100CRSK, xC).
 */
short WINAPI GetFileTitleA(const char *lpszFile, char *lpszTitle, WORD cbBuf)
{
    SHFILEINFOA info;
    int length;
    int32_t start;

    if (lpszFile == NULL) {
        return FILE_TITLE_INVALID_CHARACTER;
    }
    if (program_is_new()) {
        info.szDisplayName[0] = '\0';
        if (SHGetFileInfoA(lpszFile, FILE_ATTRIBUTE_NORMAL, &info, sizeof(info),
                           SHGFI_USEFILEATTRIBUTES | SHGFI_DISPLAYNAME) != 0 &&
            info.szDisplayName[0] != '\0') {
            length = lstrlenA(info.szDisplayName);
            if (lpszTitle == NULL || (int) cbBuf <= length) {
                return (short) (length + 1);
            }
            lstrcpyA(lpszTitle, info.szDisplayName);
            return 0;
        }
    }

    start = file_title_start(lpszFile, (uint32_t) lstrlenA(lpszFile));
    if (start < 0) {
        return (short) start;
    }
    length = lstrlenA(lpszFile + start);
    if (lpszTitle == NULL || (int) cbBuf < length + 1) {
        return (short) (length + 1);
    }
    lstrcpyA(lpszTitle, lpszFile + start);

    return 0;
}

/*
 * The old-style box for what asks for it, without OFN_EXPLORER and with a
 * hook, a template or multi-select; the Explorer-style box for every other
 * call (86:409, 484; 99O3:438-450).
 */
BOOL WINAPI GetOpenFileNameA(OPENFILENAMEA *lpofn)
{
    if (open_box_wanted(lpofn)) {
        return open_box_run(lpofn);
    }

    return explorer_box_run(lpofn, FALSE);
}

/* An old-style Save As is not built: such a call answers FALSE with no error (PROVISIONAL). */
BOOL WINAPI GetSaveFileNameA(OPENFILENAMEA *lpofn)
{
    if (open_box_wanted(lpofn)) {
        comdlg32_error = 0;
        return FALSE;
    }

    return explorer_box_run(lpofn, TRUE);
}

DWORD WINAPI CommDlgExtendedError(void)
{
    return comdlg32_error;
}

/*
 * The Unicode forms are Windows 95's stubs: each answers 0 and leaves the
 * structure and the last error alone, and CommDlgExtendedError then answers
 * CDERR_INITIALIZATION, whatever structure it was given (99W:14-40).
 */
static DWORD wide_refused(void)
{
    comdlg32_error = CDERR_INITIALIZATION;

    return 0;
}

BOOL WINAPI ChooseColorW(void *lpcc)
{
    (void) lpcc;

    return (BOOL) wide_refused();
}

BOOL WINAPI ChooseFontW(void *lpcf)
{
    (void) lpcf;

    return (BOOL) wide_refused();
}

HWND WINAPI FindTextW(void *lpfr)
{
    (void) lpfr;

    return (HWND) wide_refused();
}

short WINAPI GetFileTitleW(const WORD *lpszFile, WORD *lpszTitle, WORD cbBuf)
{
    (void) lpszFile;
    (void) lpszTitle;
    (void) cbBuf;

    return (short) wide_refused();
}

BOOL WINAPI GetOpenFileNameW(void *lpofn)
{
    (void) lpofn;

    return (BOOL) wide_refused();
}

BOOL WINAPI GetSaveFileNameW(void *lpofn)
{
    (void) lpofn;

    return (BOOL) wide_refused();
}

BOOL WINAPI PageSetupDlgW(void *lppsd)
{
    (void) lppsd;

    return (BOOL) wide_refused();
}

BOOL WINAPI PrintDlgW(void *lppd)
{
    (void) lppd;

    return (BOOL) wide_refused();
}

HWND WINAPI ReplaceTextW(void *lpfr)
{
    (void) lpfr;

    return (HWND) wide_refused();
}

int __stdcall DllMain(void *instance, unsigned long reason, void *reserved)
{
    (void) reserved;

    if (reason == 1) {
        comdlg32_instance = (HINSTANCE) instance;
        open_box_start();
        find_start();
        explorer_box_start();
        views_register(comdlg32_instance);
    }

    return 1;
}
