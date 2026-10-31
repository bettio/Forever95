/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 */

#include "comdlg32.h"

#include "file_title.h"
#include "libk.h"
#include "process.h"

/* MAX_PATH and its NUL. */
#define TITLE_PATH_SIZE 261U

/*
 * There is no file system to choose a file from (ADR-110), so Open and Save
 * As are cancelled before they appear, and so is Page Setup, there being no
 * printer. A cancel leaves CommDlgExtendedError at 0, which matters:
 * Notepad asks Page Setup again for as long as it answers a printer error
 * (ADR-111).
 */
BOOL WINAPI cd32_GetOpenFileNameA(void *lpofn)
{
    (void) lpofn;

    return FALSE;
}

BOOL WINAPI cd32_GetSaveFileNameA(void *lpofn)
{
    (void) lpofn;

    return FALSE;
}

BOOL WINAPI cd32_PageSetupDlgA(void *lppsd)
{
    (void) lppsd;

    return FALSE;
}

/* No Find box yet (PROVISIONAL, until NP6): nothing is made, and nothing is wrong. */
DWORD WINAPI cd32_FindTextA(void *lpfr)
{
    (void) lpfr;

    return 0;
}

DWORD WINAPI cd32_CommDlgExtendedError(void)
{
    return 0;
}

/*
 * The title is copied when the buffer holds it and its NUL; otherwise nothing
 * is written and the answer is the size it needs, as Windows 95 answered for
 * a buffer of 4 and for none (Q25NLS). A path longer than MAX_PATH, or one
 * the program cannot read, is refused as invalid (PROVISIONAL).
 */
LONG WINAPI cd32_GetFileTitleA(const char *lpszFile, char *lpszTitle, DWORD cbBuf)
{
    char path[TITLE_PATH_SIZE];
    uint32_t size = cbBuf & 0xFFFFU;

    if (lpszFile == NULL || process_user_string(path, sizeof(path), lpszFile) != UserAccessOk) {
        return FILE_TITLE_INVALID_CHARACTER;
    }

    int32_t start = file_title_start(path, (uint32_t) strlen(path));

    if (start < 0) {
        return start;
    }

    const char *title = &path[start];
    uint32_t needed = (uint32_t) strlen(title) + 1;

    if (lpszTitle == NULL || size < needed) {
        return (LONG) needed;
    }
    if (!process_copy_out(lpszTitle, title, needed)) {
        return FILE_TITLE_INVALID_CHARACTER;
    }

    return 0;
}
