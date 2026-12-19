/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The lstr program: lengths, copies, joins and comparisons, including a
 * string that crosses a page into memory nobody mapped, and NULL or
 * unmapped arguments, which answer as for no string and never fault. The
 * comparisons follow the word sort, case folded or not, and the limited copy
 * stops where it is told. It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) int __stdcall lstrlenA(const char *lpString);
__declspec(dllimport) int __stdcall lstrlenW(const unsigned short *lpString);
__declspec(dllimport) char *__stdcall lstrcpyA(char *lpString1, const char *lpString2);
__declspec(dllimport) char *__stdcall lstrcatA(char *lpString1, const char *lpString2);
__declspec(dllimport) int __stdcall lstrcmpA(const char *lpString1, const char *lpString2);
__declspec(dllimport) int __stdcall lstrcmpiA(const char *lpString1, const char *lpString2);
__declspec(dllimport) char *__stdcall lstrcpynA(char *lpString1, const char *lpString2,
                                                int iMaxLength);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

/* A code no entry point sets, so an error that was set shows. */
#define UNTOUCHED_ERROR 0x20005A5AUL

/* Nothing is mapped in the first 4 MiB of a program's view, nor above 3 GiB. */
#define BAD_STRING ((char *) 0x00001000)
#define KERNEL_STRING ((char *) 0xC0000000)

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* Longer than the kernel's copy chunk, so a copy takes more than one. */
static const char long_text[] = "0123456789abcdef0123456789ABCDEF0123456789abcdef0123456789ABCDEF"
                                "0123456789abcdef0123456789ABCDEF0123456789abcdef0123456789ABCDEF";

static char buffer[256];
static const unsigned short wide_hello[] = {'h', 'e', 'l', 'l', 'o', 0};
static unsigned short wide_long[200];
static unsigned char odd_bytes[16];

static int check_length(void)
{
    int length[5];

    CALL(length[0] = lstrlenA("hello"));
    CALL(length[1] = lstrlenA(""));
    CALL(length[2] = lstrlenA(long_text));
    CALL(length[3] = lstrlenA(0));
    CALL(length[4] = lstrlenA(BAD_STRING));

    return length[0] == 5 && length[1] == 0 && length[2] == (int) sizeof(long_text) - 1 &&
           length[3] == 0 && length[4] == 0;
}

static int check_copy(void)
{
    char *result[4];

    app_fill(buffer, 'X', sizeof(buffer));
    CALL(result[0] = lstrcpyA(buffer, long_text));
    int whole = result[0] == buffer && app_bytes_equal(buffer, long_text, sizeof(long_text)) &&
                buffer[sizeof(long_text)] == 'X';

    CALL(result[1] = lstrcpyA(buffer, "ab"));
    int shorter = result[1] == buffer && app_bytes_equal(buffer, "ab", 3) && buffer[3] == '3';

    CALL(result[2] = lstrcpyA(0, "ab"));
    CALL(result[3] = lstrcpyA(buffer, BAD_STRING));

    return whole && shorter && result[2] == 0 && result[3] == 0 && app_text_equal(buffer, "ab");
}

static int check_join(void)
{
    char *result[3];

    CALL(lstrcpyA(buffer, "Forever"));
    CALL(result[0] = lstrcatA(buffer, "95"));
    int joined = result[0] == buffer && app_bytes_equal(buffer, "Forever95", 10);

    CALL(result[1] = lstrcatA(buffer, ""));
    CALL(result[2] = lstrcatA(KERNEL_STRING, "x"));

    return joined && result[1] == buffer && app_bytes_equal(buffer, "Forever95", 10) &&
           result[2] == 0;
}

static int check_compare(void)
{
    int answer[7];

    CALL(answer[0] = lstrcmpA("abc", "abc"));
    CALL(answer[1] = lstrcmpA("abc", "abd"));
    CALL(answer[2] = lstrcmpA("abd", "abc"));
    CALL(answer[3] = lstrcmpA("ab", "abc"));
    CALL(answer[4] = lstrcmpA(0, ""));
    CALL(answer[5] = lstrcmpA(0, "a"));
    CALL(answer[6] = lstrcmpA("a", BAD_STRING));

    return answer[0] == 0 && answer[1] < 0 && answer[2] > 0 && answer[3] < 0 && answer[4] == 0 &&
           answer[5] < 0 && answer[6] > 0;
}

/* The word sort Windows 95 compared with (Q25NLS), not the bytes' order. */
static int check_word_sort(void)
{
    int answer[6];

    CALL(answer[0] = lstrcmpA("a", "B"));
    CALL(answer[1] = lstrcmpiA("abc", "ABC"));
    CALL(answer[2] = lstrcmpA("abc", "ABC"));
    CALL(answer[3] = lstrcmpiA("co-op", "coop"));
    CALL(answer[4] = lstrcmpiA("\xE9", "f"));
    CALL(answer[5] = lstrcmpiA(0, "a"));

    return answer[0] < 0 && answer[1] == 0 && answer[2] < 0 && answer[3] > 0 && answer[4] < 0 &&
           answer[5] < 0;
}

static int check_copy_limited(void)
{
    char *result[5];

    app_fill(buffer, 'X', sizeof(buffer));
    CALL(result[0] = lstrcpynA(buffer, "abcdef", 0));
    int none = result[0] == buffer && buffer[0] == 'X';

    CALL(result[1] = lstrcpynA(buffer, "abcdef", 3));
    int three = result[1] == buffer && app_bytes_equal(buffer, "ab", 3) && buffer[3] == 'X';

    CALL(result[2] = lstrcpynA(buffer, long_text, 100));
    int long_copy = result[2] == buffer && app_bytes_equal(buffer, long_text, 99) &&
                    buffer[99] == '\0' && buffer[100] == 'X';

    CALL(result[3] = lstrcpynA(buffer, BAD_STRING, 10));
    CALL(result[4] = lstrcpynA(0, "ab", 10));

    return none && three && long_copy && result[3] == 0 && result[4] == 0;
}

/* The wide one counts characters, from any address, and a bad pointer answers 0. */
static int check_wide_length(void)
{
    int length[7];
    unsigned short *odd = (unsigned short *) (odd_bytes + 1);

    for (int index = 0; index < 199; index++) {
        wide_long[index] = (unsigned short) ('A' + index % 26);
    }
    wide_long[199] = 0;
    odd_bytes[1] = 'x';
    odd_bytes[3] = 'y';

    CALL(length[0] = lstrlenW(wide_hello));
    CALL(length[1] = lstrlenW(wide_hello + 5));
    CALL(length[2] = lstrlenW(wide_long));
    CALL(length[3] = lstrlenW(0));
    CALL(length[4] = lstrlenW((const unsigned short *) BAD_STRING));
    CALL(length[5] = lstrlenW((const unsigned short *) KERNEL_STRING));
    CALL(length[6] = lstrlenW(odd));

    return length[0] == 5 && length[1] == 0 && length[2] == 199 && length[3] == 0 &&
           length[4] == 0 && length[5] == 0 && length[6] == 2;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long error;

    SetLastError(UNTOUCHED_ERROR);

    if (check_length()) {
        checks |= APP_LSTR_LENGTH;
    }
    if (check_copy()) {
        checks |= APP_LSTR_COPY;
    }
    if (check_join()) {
        checks |= APP_LSTR_JOIN;
    }
    if (check_compare()) {
        checks |= APP_LSTR_COMPARE;
    }
    if (check_word_sort()) {
        checks |= APP_LSTR_WORD_SORT;
    }
    if (check_copy_limited()) {
        checks |= APP_LSTR_COPY_LIMITED;
    }
    if (check_wide_length()) {
        checks |= APP_LSTR_WIDE_LENGTH;
    }

    CALL(error = GetLastError());
    if (error == UNTOUCHED_ERROR) {
        checks |= APP_LSTR_LAST_ERROR;
    }
    if (stack_balanced) {
        checks |= APP_LSTR_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
