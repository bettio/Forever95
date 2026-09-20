/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 *
 * The code page profile is a compatibility choice, not a claim about what
 * Windows 95 would have reported on any particular machine: 1252 and 437 are
 * what the historical C runtime expects to find, and both are single byte, which
 * is the property the rest of its startup depends on.
 */

#include "kernel32.h"

#include "thread.h"

#define CODE_PAGE_ANSI 1252
#define CODE_PAGE_OEM 437

UINT WINAPI k32_GetACP(void)
{
    return CODE_PAGE_ANSI;
}

UINT WINAPI k32_GetOEMCP(void)
{
    return CODE_PAGE_OEM;
}

BOOL WINAPI k32_GetCPInfo(UINT CodePage, CPINFO *lpCPInfo)
{
    UINT resolved = CodePage;

    if (CodePage == CP_ACP) {
        resolved = CODE_PAGE_ANSI;
    } else if (CodePage == CP_OEMCP) {
        resolved = CODE_PAGE_OEM;
    }

    /*
     * Validated before anything is written. A caller that asked about a code
     * page this profile does not have must find its own structure exactly as it
     * left it, because a half filled CPINFO describing nothing is worse than an
     * untouched one.
     */
    if (lpCPInfo == NULL || (resolved != CODE_PAGE_ANSI && resolved != CODE_PAGE_OEM)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return FALSE;
    }

    lpCPInfo->MaxCharSize = 1;
    lpCPInfo->DefaultChar[0] = '?';
    lpCPInfo->DefaultChar[1] = 0;

    /* No lead bytes: a single byte code page has no multi-byte sequences, and
     * the runtime reads the whole array. */
    for (size_t index = 0; index < sizeof(lpCPInfo->LeadByte); index++) {
        lpCPInfo->LeadByte[index] = 0;
    }

    return TRUE;
}
