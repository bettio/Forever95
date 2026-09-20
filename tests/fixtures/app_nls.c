/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The M10 program. Like the metadata one it judges its own results and reports
 * them as the status it terminates with, and declares CPINFO for itself so that
 * the layout is stated twice and has to agree.
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned int MaxCharSize;
    unsigned char DefaultChar[2];
    unsigned char LeadByte[12];
} CPINFO;

__declspec(dllimport) unsigned int __stdcall GetACP(void);
__declspec(dllimport) unsigned int __stdcall GetOEMCP(void);
__declspec(dllimport) int __stdcall GetCPInfo(unsigned int CodePage, CPINFO *lpCPInfo);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);

#define CP_ACP 0
#define CP_OEMCP 1
#define CODE_PAGE_ANSI 1252
#define CODE_PAGE_OEM 437
#define ERROR_INVALID_PARAMETER 87

/* A code page no profile of this kernel claims to have. */
#define CODE_PAGE_UNSUPPORTED 932

static unsigned long checks;

static int stack_balanced = 1;

static unsigned long before_call;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* What the contract says a single byte code page looks like. */
static int is_single_byte_profile(const CPINFO *info)
{
    return info->MaxCharSize == 1 && info->DefaultChar[0] == '?' && info->DefaultChar[1] == 0 &&
           app_all_bytes_are(info->LeadByte, 0, sizeof(info->LeadByte));
}

static int check_code_page(unsigned int code_page, CPINFO *out)
{
    int ok;

    app_fill(out, 0xCC, sizeof(*out));
    CALL(ok = GetCPInfo(code_page, out));

    return ok != 0 && is_single_byte_profile(out);
}

/*
 * CP_ACP and CP_OEMCP have to be accepted and to answer with the single byte
 * profile, which is what catches a kernel that does not normalize them at all
 * and so reports them as code pages it has never heard of.
 *
 * It cannot catch CP_OEMCP being normalized to 1252 instead of 437, and nothing
 * on this side of the boundary can: the contract gives both code pages the same
 * MaxCharSize, the same default character and no lead bytes, so the two answers
 * are identical byte for byte and a program has no way to tell which one it was
 * given. Asserted here is what is observable, and deliberately no more.
 */
static int check_normalization(const CPINFO *ansi, const CPINFO *oem)
{
    CPINFO normalized;

    if (!check_code_page(CP_ACP, &normalized) ||
        !app_bytes_equal(&normalized, ansi, sizeof(normalized))) {
        return 0;
    }

    return check_code_page(CP_OEMCP, &normalized) &&
           app_bytes_equal(&normalized, oem, sizeof(normalized));
}

static int check_unsupported(void)
{
    CPINFO info;
    int ok;
    unsigned long error;

    app_fill(&info, 0xCC, sizeof(info));
    CALL(ok = GetCPInfo(CODE_PAGE_UNSUPPORTED, &info));
    CALL(error = GetLastError());

    /* Untouched, not half filled: every byte has to be the one put there here. */
    return ok == 0 && error == ERROR_INVALID_PARAMETER &&
           app_all_bytes_are(&info, 0xCC, sizeof(info));
}

static int check_null(void)
{
    int ok;
    unsigned long error;

    CALL(ok = GetCPInfo(CODE_PAGE_ANSI, 0));
    CALL(error = GetLastError());

    return ok == 0 && error == ERROR_INVALID_PARAMETER;
}

/* A call that works leaves an error already recorded exactly as it found it. */
static int check_last_error_preserved(void)
{
    CPINFO info;
    int ok;
    unsigned long error;

    CALL(GetCPInfo(CODE_PAGE_UNSUPPORTED, 0));
    CALL(error = GetLastError());

    if (error != ERROR_INVALID_PARAMETER) {
        return 0;
    }

    CALL(ok = GetCPInfo(CODE_PAGE_ANSI, &info));
    CALL(error = GetLastError());

    return ok != 0 && error == ERROR_INVALID_PARAMETER;
}

static void report_code_page(void *out, const char *label, const CPINFO *info)
{
    char text[11];
    char default_char[9];

    app_dec(info->MaxCharSize, text);
    app_hex8(info->DefaultChar[0], default_char);

    app_write_text(out, label);
    app_write_text(out, "MAX=");
    app_write_text(out, text);
    app_write_text(out, " DEF=");
    /* The last two digits are the byte; the marker stays fixed width elsewhere. */
    app_write_text(out, default_char + 6);
    app_write(out, "\n", 1);
}

void mainCRTStartup(void)
{
    void *out;
    CPINFO ansi;
    CPINFO oem;
    unsigned int acp;
    unsigned int oemcp;
    char text[11];

    CALL(out = GetStdHandle(STD_OUTPUT_HANDLE));

    CALL(acp = GetACP());
    CALL(oemcp = GetOEMCP());

    if (acp == CODE_PAGE_ANSI) {
        checks |= APP_NLS_ACP;
    }

    if (oemcp == CODE_PAGE_OEM) {
        checks |= APP_NLS_OEMCP;
    }

    if (check_code_page(CODE_PAGE_ANSI, &ansi)) {
        checks |= APP_NLS_CPINFO_ACP;
    }

    if (check_code_page(CODE_PAGE_OEM, &oem)) {
        checks |= APP_NLS_CPINFO_OEM;
    }

    if (check_normalization(&ansi, &oem)) {
        checks |= APP_NLS_CPINFO_NORMALIZED;
    }

    if (check_unsupported()) {
        checks |= APP_NLS_CPINFO_UNSUPPORTED;
    }

    if (check_null()) {
        checks |= APP_NLS_CPINFO_NULL;
    }

    if (check_last_error_preserved()) {
        checks |= APP_NLS_LAST_ERROR;
    }

    app_dec(acp, text);
    app_report(out, "ACP=", text);

    app_dec(oemcp, text);
    app_report(out, "OEMCP=", text);

    report_code_page(out, "CPINFO-ACP=", &ansi);
    report_code_page(out, "CPINFO-OEM=", &oem);

    if (stack_balanced) {
        checks |= APP_NLS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
