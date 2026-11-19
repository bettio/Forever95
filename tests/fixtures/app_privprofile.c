/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The private profile program: Q53GAME's profile steps in a file of its own,
 * held to Windows 95's answers. Defaults before anything is written, values
 * written and read back with their spaces and quotes, buffers too short,
 * key and section lists whole and cut, numbers, and deletions; then a second
 * file kept apart from the first, and WIN.INI named as a private file; and
 * GetWindowsDirectoryA, where those files are, and GetSystemDirectoryA, as
 * Q70FIO had them answer; then a section's entries and the sections' names
 * listed into bytes they must leave alone past their end, as Q78PROF saw
 * them. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall GetPrivateProfileStringA(
    const char *lpAppName, const char *lpKeyName, const char *lpDefault, char *lpReturnedString,
    unsigned long nSize, const char *lpFileName);
__declspec(dllimport) unsigned int __stdcall GetPrivateProfileIntA(const char *lpAppName,
                                                                   const char *lpKeyName,
                                                                   int nDefault,
                                                                   const char *lpFileName);
__declspec(dllimport) int __stdcall WritePrivateProfileStringA(const char *lpAppName,
                                                               const char *lpKeyName,
                                                               const char *lpString,
                                                               const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetProfileStringA(const char *lpAppName,
                                                                const char *lpKeyName,
                                                                const char *lpDefault,
                                                                char *lpReturnedString,
                                                                unsigned long nSize);
__declspec(dllimport) unsigned long __stdcall GetPrivateProfileSectionA(const char *lpAppName,
                                                                        char *lpReturnedString,
                                                                        unsigned long nSize,
                                                                        const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetPrivateProfileSectionNamesA(
    char *lpszReturnBuffer, unsigned long nSize, const char *lpFileName);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned int __stdcall GetSystemDirectoryA(char *lpBuffer,
                                                                unsigned int uSize);
__declspec(dllimport) unsigned int __stdcall GetWindowsDirectoryA(char *lpBuffer,
                                                                  unsigned int uSize);

#define INI "Q53GAME.INI"
#define SECTIONS_INI "Q78SEC.INI"

static unsigned long before_call;
static int stack_balanced = 1;
static char text[140];

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int same(const char *a, const char *b, unsigned long count)
{
    unsigned long i;

    for (i = 0; i < count; i++) {
        if (a[i] != b[i]) {
            return 0;
        }
    }

    return 1;
}

static void clear(void)
{
    unsigned long i;

    for (i = 0; i < sizeof(text); i++) {
        text[i] = 0;
    }
}

static int read_is(const char *section, const char *key, const char *fallback,
                   unsigned long size, unsigned long answer, const char *bytes,
                   unsigned long count)
{
    unsigned long got;

    clear();
    CALL(got = GetPrivateProfileStringA(section, key, fallback, text, size, INI));

    return got == answer && same(text, bytes, count);
}

static int write_ok(const char *section, const char *key, const char *value)
{
    int answer;

    CALL(answer = WritePrivateProfileStringA(section, key, value, INI));

    return answer != 0;
}

static int sections_write(const char *section, const char *key, const char *value)
{
    int answer;

    CALL(answer = WritePrivateProfileStringA(section, key, value, SECTIONS_INI));

    return answer != 0;
}

/* A section's entries listed into 'x's: the answer, and the bytes up to the first left alone. */
static int section_is(const char *section, unsigned long size, unsigned long answer,
                      const char *bytes, unsigned long count)
{
    unsigned long got;

    app_fill(text, 'x', sizeof(text));
    CALL(got = GetPrivateProfileSectionA(section, text, size, SECTIONS_INI));

    return got == answer && same(text, bytes, count);
}

static int names_are(unsigned long size, unsigned long answer, const char *bytes,
                     unsigned long count)
{
    unsigned long got;

    app_fill(text, 'x', sizeof(text));
    CALL(got = GetPrivateProfileSectionNamesA(text, size, SECTIONS_INI));

    return got == answer && same(text, bytes, count);
}

static int int_is(const char *key, int fallback, unsigned int expected)
{
    unsigned int got;

    CALL(got = GetPrivateProfileIntA("game", key, fallback, INI));

    return got == expected;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    int right;

    /* Q53GAME none, none_sp, nosection, nosect_keys: a file nobody wrote. */
    right = read_is("game", "name", "dflt", 64, 4, "dflt", 5) &&
            read_is("game", "name", "dflt  ", 64, 4, "dflt", 5) &&
            read_is("nosuch", 0, "dflt", 64, 4, "dflt", 5);
    if (right) {
        checks |= APP_PRIVPROFILE_DEFAULTS;
    }

    right = write_ok("game", "name", "Cards") && write_ok("game", "spaced", "  two words  ") &&
            write_ok("game", "quoted", "\"in quotes\"") && write_ok("game", "single", "'single'") &&
            write_ok("game", "num", "123") && write_ok("game", "neg", "-7") &&
            write_ok("game", "hex", "0x10") && write_ok("game", "tail", "42abc") &&
            write_ok("game", "big", "4294967295") && write_ok("game", "blank", "") &&
            write_ok("other", "k", "v") && write_ok("game", "x", 0);
    right = right && read_is("game", "name", "dflt", 64, 5, "Cards", 6) &&
            read_is("GAME", "NAME", "dflt", 64, 5, "Cards", 6) &&
            read_is("game", "spaced", "dflt", 64, 11, "  two words", 12) &&
            read_is("game", "quoted", "dflt", 64, 9, "in quotes", 10) &&
            read_is("game", "single", "dflt", 64, 6, "single", 7) &&
            read_is("game", "blank", "dflt", 64, 0, "", 1) &&
            read_is("game", "name", "dflt", 4, 3, "Car", 4) &&
            read_is("game", "nope", "default", 4, 3, "def", 4);
    if (right) {
        checks |= APP_PRIVPROFILE_STRINGS;
    }

    right = read_is("game", 0, "dflt", 128, 53,
                    "name\0spaced\0quoted\0single\0num\0neg\0hex\0tail\0big\0blank\0", 54) &&
            read_is("game", 0, "dflt", 12, 10, "name\0spac\0\0", 11) &&
            read_is(0, 0, "dflt", 128, 12, "game\0other\0\0", 13) &&
            read_is(0, 0, "dflt", 8, 6, "game\0\0", 7);
    if (right) {
        checks |= APP_PRIVPROFILE_LISTS;
    }

    right = int_is("num", 5, 123) && int_is("neg", 5, 0xFFFFFFF9U) && int_is("hex", 5, 16) &&
            int_is("tail", 5, 42) && int_is("big", 5, 0xFFFFFFFFU) && int_is("blank", 5, 5) &&
            int_is("name", 5, 0) && int_is("nope", 5, 5) && int_is("nope", -3, 0xFFFFFFFDU);
    if (right) {
        checks |= APP_PRIVPROFILE_NUMBERS;
    }

    /* Q53GAME del_key, del_sect, del_none; another file and WIN.INI kept apart. */
    right = write_ok("game", "name", 0) && read_is("game", "name", "gone", 64, 4, "gone", 5) &&
            write_ok("other", 0, 0) && read_is(0, 0, "dflt", 128, 6, "game\0\0", 7) &&
            write_ok("nosuch", 0, 0);
    {
        unsigned long got;
        int answer;

        CALL(answer = WritePrivateProfileStringA("game", "name", "Other", "SECOND.INI"));
        right = right && answer;
        clear();
        CALL(got = GetPrivateProfileStringA("game", "name", "dflt", text, 64, "second.ini"));
        right = right && got == 5 && same(text, "Other", 6);
        CALL(answer = WritePrivateProfileStringA("q53", "win", "yes", "WIN.INI"));
        clear();
        CALL(got = GetProfileStringA("q53", "win", "no", text, 64));
        right = right && answer && got == 3 && same(text, "yes", 4);
    }
    if (right) {
        checks |= APP_PRIVPROFILE_FILES;
    }

    /* Q70FIO: a buffer of ten bytes or fewer gets nothing and the size it needs, 11. */
    {
        unsigned int got;

        app_fill(text, 'x', sizeof(text));
        CALL(got = GetWindowsDirectoryA(text, 10));
        right = got == 11 && app_all_bytes_are(text, 'x', sizeof(text));
        CALL(got = GetWindowsDirectoryA(text, 11));
        right = right && got == 10 && same(text, "C:\\WINDOWS", 11);
    }
    if (right) {
        checks |= APP_PRIVPROFILE_WINDOWS;
    }

    /* Q70FIO: C:\WINDOWS\SYSTEM; a buffer of seventeen bytes or fewer gets the 18 it needs. */
    {
        unsigned int got;

        app_fill(text, 'x', sizeof(text));
        CALL(got = GetSystemDirectoryA(text, 17));
        right = got == 18 && app_all_bytes_are(text, 'x', sizeof(text));
        CALL(got = GetSystemDirectoryA(text, 18));
        right = right && got == 17 && same(text, "C:\\WINDOWS\\SYSTEM", 18);
    }
    if (right) {
        checks |= APP_PRIVPROFILE_SYSTEM;
    }

    /*
     * Q78PROF sec, names: a list with two bytes to spare is whole with one
     * NUL; any other is cut two short, a cut entry ended by a NUL; 0x8000
     * bytes get one NUL; and nothing past a list's end is written.
     */
    right = sections_write("sec", "a", "1") && sections_write("sec", "b", "22") &&
            sections_write("sec", "c", "333") && sections_write("z", "q", "1") &&
            section_is("sec", 1, 0, "\0x", 2) && section_is("sec", 2, 0, "\0x", 2) &&
            section_is("sec", 8, 6, "a=1\0b=\0\0x", 9) &&
            section_is("sec", 16, 14, "a=1\0b=22\0c=333\0\0x", 17) &&
            section_is("sec", 17, 15, "a=1\0b=22\0c=333\0\0x", 17) &&
            section_is("sec", 32768, 0, "\0x", 2) && section_is("none", 64, 0, "\0\0x", 3) &&
            names_are(64, 7, "sec\0z\0\0x", 8);
    if (right) {
        checks |= APP_PRIVPROFILE_SECTION;
    }

    if (stack_balanced) {
        checks |= APP_PRIVPROFILE_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
