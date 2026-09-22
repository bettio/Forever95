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

    CPINFO info;

    info.MaxCharSize = 1;
    info.DefaultChar[0] = '?';
    info.DefaultChar[1] = 0;

    /* No lead bytes: a single byte code page has no multi-byte sequences, and
     * the runtime reads the whole array. */
    for (size_t index = 0; index < sizeof(info.LeadByte); index++) {
        info.LeadByte[index] = 0;
    }

    if (!process_copy_out(lpCPInfo, &info, sizeof(info))) {
        thread_set_last_error(ERROR_NOACCESS);

        return FALSE;
    }

    return TRUE;
}

/* Program memory is copied through the kernel stack this many units at a time (ADR-065). */
#define NLS_CHUNK_UNITS 64U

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

        /* One unit at a time: the program has not said how far to go. */
        WCHAR unit;

        do {
            if (!process_copy_in(&unit, &lpWideCharStr[length], sizeof(unit))) {
                thread_set_last_error(ERROR_NOACCESS);

                return 0;
            }

            length++;
        } while (unit != 0);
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

    char default_char = '?';

    if (lpDefaultChar != NULL && !process_copy_in(&default_char, lpDefaultChar, 1)) {
        thread_set_last_error(ERROR_NOACCESS);

        return 0;
    }

    bool used_default = false;
    WCHAR units[NLS_CHUNK_UNITS];
    char bytes[NLS_CHUNK_UNITS];

    for (uint32_t done = 0; done < length;) {
        uint32_t count = length - done < NLS_CHUNK_UNITS ? length - done : NLS_CHUNK_UNITS;

        if (!process_copy_in(units, &lpWideCharStr[done], count * sizeof(WCHAR))) {
            thread_set_last_error(ERROR_NOACCESS);

            return 0;
        }

        for (uint32_t index = 0; index < count; index++) {
            uint8_t byte;

            if (!codepage_from_unicode(code_page, units[index], &byte)) {
                byte = (uint8_t) default_char;
                used_default = true;
            }

            bytes[index] = (char) byte;
        }

        if (cbMultiByte != 0 && !process_copy_out(&lpMultiByteStr[done], bytes, count)) {
            thread_set_last_error(ERROR_NOACCESS);

            return 0;
        }

        done += count;
    }

    BOOL used = used_default ? TRUE : FALSE;

    if (lpUsedDefaultChar != NULL && !process_copy_out(lpUsedDefaultChar, &used, sizeof(used))) {
        thread_set_last_error(ERROR_NOACCESS);

        return 0;
    }

    return (int) length;
}
