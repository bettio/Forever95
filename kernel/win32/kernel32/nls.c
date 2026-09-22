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

#include "codepage.h"
#include "process.h"
#include "thread.h"

UINT WINAPI k32_GetACP(void)
{
    return CODEPAGE_ANSI;
}

UINT WINAPI k32_GetOEMCP(void)
{
    return CODEPAGE_OEM;
}

/* CP_ACP and CP_OEMCP name whichever pages the two getters report. */
static UINT resolve_code_page(UINT code_page)
{
    switch (code_page) {
    case CP_ACP:
        return CODEPAGE_ANSI;

    case CP_OEMCP:
        return CODEPAGE_OEM;

    default:
        return code_page;
    }
}

BOOL WINAPI k32_GetCPInfo(UINT CodePage, CPINFO *lpCPInfo)
{
    UINT resolved = resolve_code_page(CodePage);

    /*
     * Validated before anything is written. A caller that asked about a code
     * page this profile does not have must find its own structure exactly as it
     * left it, because a half filled CPINFO describing nothing is worse than an
     * untouched one.
     */
    if (lpCPInfo == NULL || !codepage_is_supported(resolved)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return FALSE;
    }

    if (!process_user_writable(lpCPInfo, sizeof(*lpCPInfo))) {
        thread_set_last_error(ERROR_NOACCESS);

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

#define WC_ACCEPTED_FLAGS (WC_COMPOSITECHECK | WC_DISCARDNS | WC_SEPCHARS | WC_DEFAULTCHAR)

int WINAPI k32_WideCharToMultiByte(UINT CodePage, DWORD dwFlags, const WCHAR *lpWideCharStr,
                                   int cchWideChar, char *lpMultiByteStr, int cbMultiByte,
                                   const char *lpDefaultChar, BOOL *lpUsedDefaultChar)
{
    UINT code_page = resolve_code_page(CodePage);

    if (!codepage_is_supported(code_page)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }

    if ((dwFlags & ~WC_ACCEPTED_FLAGS) != 0) {
        thread_set_last_error(ERROR_INVALID_FLAGS);

        return 0;
    }

    if (lpWideCharStr == NULL || cchWideChar == 0 || cchWideChar < -1 || cbMultiByte < 0 ||
        (cbMultiByte > 0 && lpMultiByteStr == NULL)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }

    /* -1 means through the terminator, which is converted like any other unit. */
    uint32_t length = (uint32_t) cchWideChar;

    if (cchWideChar == -1) {
        length = 0;

        /* Each unit is checked before it is read: the program has not said how far to go. */
        do {
            if (!process_user_readable(&lpWideCharStr[length], sizeof(WCHAR))) {
                thread_set_last_error(ERROR_NOACCESS);

                return 0;
            }
        } while (lpWideCharStr[length++] != 0);
    }

    /*
     * Every unit becomes one byte, so the length is known before anything is
     * converted, and a result that does not fit is refused before a byte of the
     * caller's buffer is touched (ADR-041).
     */
    if (cbMultiByte != 0 && length > (uint32_t) cbMultiByte) {
        thread_set_last_error(ERROR_INSUFFICIENT_BUFFER);

        return 0;
    }

    /* The same holds for every pointer: all of them are checked before any is used. */
    if (!process_user_readable(lpWideCharStr, length * sizeof(WCHAR)) ||
        (cbMultiByte != 0 && !process_user_writable(lpMultiByteStr, length)) ||
        (lpDefaultChar != NULL && !process_user_readable(lpDefaultChar, 1)) ||
        (lpUsedDefaultChar != NULL &&
         !process_user_writable(lpUsedDefaultChar, sizeof(*lpUsedDefaultChar)))) {
        thread_set_last_error(ERROR_NOACCESS);

        return 0;
    }

    char default_char = lpDefaultChar != NULL ? *lpDefaultChar : '?';
    bool used_default = false;

    for (uint32_t index = 0; index < length; index++) {
        uint8_t byte;

        if (!codepage_from_unicode(code_page, lpWideCharStr[index], &byte)) {
            byte = (uint8_t) default_char;
            used_default = true;
        }

        if (cbMultiByte != 0) {
            lpMultiByteStr[index] = (char) byte;
        }
    }

    if (lpUsedDefaultChar != NULL) {
        *lpUsedDefaultChar = used_default ? TRUE : FALSE;
    }

    return (int) length;
}
