/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A section written into a file of blank lines only goes first, the blank
 * lines kept after it, as Windows 95 wrote Acrobat Reader 3.01's
 * ACROREAD.INI (W1: a CR LF made 152 bytes by its [OEM] section's three
 * keys); a file with any other line still gets its new section after a
 * blank line. It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall CreateFileA(const char *name, unsigned long access,
                                                  unsigned long share, void *security,
                                                  unsigned long disposition,
                                                  unsigned long attributes, void *template_file);
__declspec(dllimport) int __stdcall ReadFile(void *file, void *buffer, unsigned long size,
                                             unsigned long *read, void *overlapped);
__declspec(dllimport) int __stdcall WriteFile(void *file, const void *buffer, unsigned long size,
                                              unsigned long *written, void *overlapped);
__declspec(dllimport) int __stdcall CloseHandle(void *handle);
__declspec(dllimport) int __stdcall WritePrivateProfileStringA(const char *lpAppName,
                                                               const char *lpKeyName,
                                                               const char *lpString,
                                                               const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetPrivateProfileStringA(
    const char *lpAppName, const char *lpKeyName, const char *lpDefault, char *lpReturnedString,
    unsigned long nSize, const char *lpFileName);

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE_VALUE ((void *) -1)

static char bytes[256];

static int made(const char *name, const char *text)
{
    void *file = CreateFileA(name, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    unsigned long written = 0;
    unsigned long length = app_strlen(text);
    int right;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    right = length == 0 || (WriteFile(file, text, length, &written, 0) && written == length);
    CloseHandle(file);

    return right;
}

/* The file's bytes, flushed first, against @p expected exactly. */
static int file_is(const char *name, const char *expected)
{
    unsigned long length = app_strlen(expected);
    unsigned long read = 0;
    void *file;

    WritePrivateProfileStringA(0, 0, 0, name);
    file = CreateFileA(name, GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    app_fill(bytes, 0, sizeof(bytes));
    ReadFile(file, bytes, sizeof(bytes), &read, 0);
    CloseHandle(file);

    return read == length && app_bytes_equal(bytes, expected, length);
}

static int three_keys(const char *name)
{
    return WritePrivateProfileStringA("OEM", "First", "one", name) &&
           WritePrivateProfileStringA("OEM", "Second", "two", name) &&
           WritePrivateProfileStringA("OEM", "Third", "three", name);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    char value[16];

    if (made("C:\\BLANK.INI", "\r\n") && three_keys("C:\\BLANK.INI") &&
        file_is("C:\\BLANK.INI",
                "[OEM]\r\nFirst=one\r\nSecond=two\r\nThird=three\r\n\r\n")) {
        checks |= APP_PROFILE_BLANK_FIRST;
    }
    if (GetPrivateProfileStringA("OEM", "Second", "", value, sizeof(value), "C:\\BLANK.INI") == 3 &&
        app_text_equal(value, "two")) {
        checks |= APP_PROFILE_BLANK_READ;
    }
    if (made("C:\\LINE.INI", "; note\r\n") && three_keys("C:\\LINE.INI") &&
        file_is("C:\\LINE.INI",
                "; note\r\n\r\n[OEM]\r\nFirst=one\r\nSecond=two\r\nThird=three\r\n")) {
        checks |= APP_PROFILE_BLANK_OTHER;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
