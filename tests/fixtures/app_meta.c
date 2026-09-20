/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The M9 program. The milestone asks for a PE that calls every metadata entry
 * point and validates the results internally, so the judging happens here and
 * the kernel only reports the verdict it is handed.
 *
 * Every check compares against a literal written out below, taken from the API
 * contract. None of them compares one entry point's answer with another's: two
 * APIs agreeing with each other says nothing about either being right.
 *
 * The STARTUPINFOA declaration here is deliberately a second, independent
 * statement of the layout. If it and the kernel's disagree by one byte the
 * startup_info check fails, which is the ABI test the milestone is really after.
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) char *__stdcall GetEnvironmentStrings(void);
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(unsigned long hModule,
                                                                 char *lpFilename,
                                                                 unsigned long nSize);
__declspec(dllimport) unsigned long __stdcall GetVersion(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) unsigned long __stdcall GetFileType(void *hFile);

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

__declspec(dllimport) void __stdcall GetStartupInfoA(STARTUPINFOA *lpStartupInfo);

#define STARTF_USESTDHANDLES 0x00000100

#define EXPECTED_PATH "C:\\APP.EXE"
#define EXPECTED_PATH_LENGTH 10
#define EXPECTED_VERSION 0xC0000004
#define ERROR_INVALID_HANDLE 6
#define ERROR_INVALID_PARAMETER 87
#define ERROR_INSUFFICIENT_BUFFER 122

/* The base the fixture is linked at, which the API accepts as a name for the
 * running executable. Written out rather than taken from anything at runtime. */
#define EXPECTED_IMAGE_BASE 0x400000

static unsigned long checks;

/* The stack pointer is compared around every call, and one imbalance anywhere
 * is enough to withhold the bit. */
static int stack_balanced = 1;

static unsigned long before_call;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int check_command_line(void)
{
    char *first;
    char *second;

    CALL(first = GetCommandLineA());
    CALL(second = GetCommandLineA());

    /* Process owned and stable means the same pointer, not merely equal text. */
    return first != 0 && second == first && app_text_equal(first, EXPECTED_PATH);
}

static int check_module_name(void)
{
    char buffer[64];
    unsigned long length;

    app_fill(buffer, 0xCC, sizeof(buffer));
    CALL(length = GetModuleFileNameA(0, buffer, sizeof(buffer)));

    if (length != EXPECTED_PATH_LENGTH || !app_text_equal(buffer, EXPECTED_PATH)) {
        return 0;
    }

    /* The image base names the same module as zero does. */
    app_fill(buffer, 0xCC, sizeof(buffer));
    CALL(length = GetModuleFileNameA(EXPECTED_IMAGE_BASE, buffer, sizeof(buffer)));

    return length == EXPECTED_PATH_LENGTH && app_text_equal(buffer, EXPECTED_PATH);
}

/*
 * Walks the block to its terminating empty entry under a cap, because a block
 * that is not terminated must fail rather than run off the end of the image.
 */
static int check_environment(void *out)
{
    char *block;
    unsigned long offset = 0;
    unsigned long entries = 0;

    CALL(block = GetEnvironmentStrings());

    if (block == 0) {
        return 0;
    }

    while (offset < 4096) {
        char *entry = block + offset;
        unsigned long length = app_strlen(entry);
        unsigned long index;
        int has_separator = 0;

        if (length == 0) {
            /* The empty entry ends the block; there has to have been content. */
            return entries != 0;
        }

        for (index = 0; index < length; index++) {
            unsigned char byte = (unsigned char) entry[index];

            if (byte < 0x20 || byte > 0x7E) {
                return 0;
            }

            if (entry[index] == '=' && index != 0) {
                has_separator = 1;
            }
        }

        if (!has_separator) {
            return 0;
        }

        if (!app_report(out, "ENV=", entry)) {
            return 0;
        }

        entries++;
        offset += length + 1;
    }

    return 0;
}

static int check_startup_info(void)
{
    STARTUPINFOA info;
    void *input;
    void *output;
    void *error;

    CALL(input = GetStdHandle(STD_INPUT_HANDLE));
    CALL(output = GetStdHandle(STD_OUTPUT_HANDLE));
    CALL(error = GetStdHandle(STD_ERROR_HANDLE));

    /* Filled with a byte the kernel never writes, so "everything else is zero"
     * is a statement about what the call did rather than about this stack. */
    app_fill(&info, 0xCC, sizeof(info));
    CALL(GetStartupInfoA(&info));

    return info.cb == sizeof(info) && info.dwFlags == STARTF_USESTDHANDLES &&
           info.hStdInput == input && info.hStdOutput == output && info.hStdError == error &&
           info.lpReserved == 0 && info.lpDesktop == 0 && info.lpTitle == 0 &&
           info.lpReserved2 == 0 && info.wShowWindow == 0 && info.cbReserved2 == 0 &&
           info.dwX == 0 && info.dwY == 0 && info.dwXSize == 0 && info.dwYSize == 0 &&
           info.dwXCountChars == 0 && info.dwYCountChars == 0 && info.dwFillAttribute == 0;
}

static int check_last_error(void)
{
    void *bogus;
    unsigned long error;
    unsigned long version;

    /* An invalid selector is documented to set this one, so it is the way to put
     * a known value in the field without a setter to do it with. */
    CALL(bogus = GetStdHandle(0));
    CALL(error = GetLastError());

    if (bogus != (void *) -1 || error != ERROR_INVALID_PARAMETER) {
        return 0;
    }

    /* A call that succeeds must leave it alone. */
    CALL(version = GetVersion());
    CALL(error = GetLastError());

    if (version != EXPECTED_VERSION || error != ERROR_INVALID_PARAMETER) {
        return 0;
    }

    CALL(GetFileType((void *) 2));
    CALL(error = GetLastError());

    return error == ERROR_INVALID_HANDLE;
}

static int check_module_truncated(void)
{
    char buffer[8];
    unsigned long length;
    unsigned long error;

    app_fill(buffer, 0xCC, sizeof(buffer));
    CALL(length = GetModuleFileNameA(0, buffer, 4));
    CALL(error = GetLastError());

    /* Four bytes hold three characters and the NUL, and nothing may be written
     * past what was offered. */
    return length == 0 && error == ERROR_INSUFFICIENT_BUFFER && app_text_equal(buffer, "C:\\") &&
           app_all_bytes_are(buffer + 4, 0xCC, sizeof(buffer) - 4);
}

static int check_module_invalid(void)
{
    char buffer[64];
    unsigned long length;
    unsigned long error;

    CALL(length = GetModuleFileNameA(0x12345678, buffer, sizeof(buffer)));
    CALL(error = GetLastError());

    if (length != 0 || error != ERROR_INVALID_HANDLE) {
        return 0;
    }

    CALL(length = GetModuleFileNameA(0, 0, sizeof(buffer)));
    CALL(error = GetLastError());

    if (length != 0 || error != ERROR_INVALID_PARAMETER) {
        return 0;
    }

    CALL(length = GetModuleFileNameA(0, buffer, 0));
    CALL(error = GetLastError());

    return length == 0 && error == ERROR_INVALID_PARAMETER;
}

void mainCRTStartup(void)
{
    void *out;
    char version_text[9];
    char module_path[64];

    CALL(out = GetStdHandle(STD_OUTPUT_HANDLE));

    if (check_command_line()) {
        checks |= APP_META_COMMAND_LINE;
    }

    if (check_module_name()) {
        checks |= APP_META_MODULE_NAME;
    }

    if (check_environment(out)) {
        checks |= APP_META_ENVIRONMENT;
    }

    if (check_startup_info()) {
        checks |= APP_META_STARTUP_INFO;
    }

    if (GetVersion() == EXPECTED_VERSION) {
        checks |= APP_META_GETVERSION;
    }

    if (check_last_error()) {
        checks |= APP_META_LAST_ERROR;
    }

    if (check_module_truncated()) {
        checks |= APP_META_MODULE_TRUNCATED;
    }

    if (check_module_invalid()) {
        checks |= APP_META_MODULE_INVALID;
    }

    /*
     * The evidence lines, so that the harness can see the values themselves and
     * not only this program's opinion of them.
     */
    app_report(out, "CMDLINE=", GetCommandLineA());

    GetModuleFileNameA(0, module_path, sizeof(module_path));
    app_report(out, "MODULE=", module_path);

    app_hex8(GetVersion(), version_text);
    app_report(out, "VERSION=", version_text);

    if (stack_balanced) {
        checks |= APP_META_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
