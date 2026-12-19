/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The small calls Windows 95's COMCTL32 and Q42SYS ask of KERNEL32, each with
 * the answers Q42SYS saw Windows 95 give: Interlocked's signs, an overlapping
 * RtlMoveMemory, DisableThreadLibraryCalls, the locale identifiers, the DBCS
 * calls, IsBadStringPtrA against a no-access page, and GetFileSize of objects
 * that are not files. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) long __stdcall InterlockedIncrement(long *lpAddend);
__declspec(dllimport) long __stdcall InterlockedDecrement(long *lpAddend);
__declspec(dllimport) long __stdcall InterlockedExchange(long *Target, long Value);
__declspec(dllimport) void __stdcall RtlZeroMemory(void *Destination, unsigned long Length);
__declspec(dllimport) void __stdcall RtlMoveMemory(void *Destination, const void *Source,
                                                   unsigned long Length);
__declspec(dllimport) int __stdcall DisableThreadLibraryCalls(void *hLibModule);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetThreadLocale(void);
__declspec(dllimport) unsigned long __stdcall GetSystemDefaultLCID(void);
__declspec(dllimport) unsigned long __stdcall GetUserDefaultLCID(void);
__declspec(dllimport) unsigned short __stdcall GetUserDefaultLangID(void);
__declspec(dllimport) unsigned short __stdcall GetSystemDefaultLangID(void);
__declspec(dllimport) int __stdcall IsDBCSLeadByte(unsigned char TestChar);
__declspec(dllimport) int __stdcall IsDBCSLeadByteEx(unsigned int CodePage, unsigned char TestChar);
__declspec(dllimport) int __stdcall IsBadStringPtrA(const char *lpsz, unsigned int ucchMax);
__declspec(dllimport) int __stdcall IsBadStringPtrW(const unsigned short *lpsz,
                                                    unsigned int ucchMax);
__declspec(dllimport) unsigned long __stdcall GetFileSize(void *hFile,
                                                          unsigned long *lpFileSizeHigh);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);
__declspec(dllimport) int __stdcall VirtualProtect(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flNewProtect,
                                                   unsigned long *lpflOldProtect);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define MEM_COMMIT 0x00001000UL
#define MEM_RESERVE 0x00002000UL
#define PAGE_NOACCESS 0x01UL
#define PAGE_READWRITE 0x04UL
#define PAGE_SIZE 4096UL
#define ERROR_INVALID_HANDLE 6UL
#define ERROR_GEN_FAILURE 31UL
#define ERROR_INVALID_PARAMETER 87UL
#define LOCALE_US_ENGLISH 0x0409UL
#define KEPT 0xF00DUL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* Q42SYS il: each start, whether it was incremented or decremented, the answer and the result. */
static const struct
{
    long from;
    int increment;
    long answer;
    long now;
} signs[] = {
    {0, 1, 1, 1},
    {0, 0, -1, -1},
    {5, 1, 1, 6},
    {5, 0, 1, 4},
    {-5, 1, -1, -4},
    {-5, 0, -1, -6},
    {1, 1, 1, 2},
    {1, 0, 0, 0},
    {-1, 1, 0, 0},
    {-1, 0, -1, -2},
    {0x7FFFFFFFL, 1, -1, (long) 0x80000000UL},
    {0x7FFFFFFFL, 0, 1, 0x7FFFFFFEL},
};

static int interlocked_right(void)
{
    unsigned long i;
    long value;
    long answer;

    for (i = 0; i < sizeof(signs) / sizeof(signs[0]); i++) {
        value = signs[i].from;
        if (signs[i].increment) {
            CALL(answer = InterlockedIncrement(&value));
        } else {
            CALL(answer = InterlockedDecrement(&value));
        }
        if (answer != signs[i].answer || value != signs[i].now) {
            return 0;
        }
    }

    value = 9;
    CALL(answer = InterlockedExchange(&value, 7));

    return answer == 9 && value == 7;
}

/* Q42SYS move: "abcdefghi" moved two to the right over itself, and two to the left. */
static int move_right(void)
{
    char text[10];
    unsigned long i;

    for (i = 0; i < 9; i++) {
        text[i] = (char) ('a' + i);
    }
    text[9] = '\0';
    CALL(RtlMoveMemory(text + 2, text, 5));
    if (!app_bytes_equal(text, "ababcdehi", 10)) {
        return 0;
    }

    CALL(RtlMoveMemory(text, text + 2, 5));

    return app_bytes_equal(text, "abcdedehi", 10);
}

/* RtlZeroMemory clears its range and nothing beside it; a length of 0 clears nothing. */
static int zero_right(void)
{
    char text[10];
    unsigned long i;

    for (i = 0; i < 9; i++) {
        text[i] = (char) ('a' + i);
    }
    text[9] = '\0';
    CALL(RtlZeroMemory(text + 2, 0));
    if (!app_bytes_equal(text, "abcdefghi", 10)) {
        return 0;
    }

    CALL(RtlZeroMemory(text + 2, 5));

    return app_bytes_equal(text, "ab\0\0\0\0\0hi", 10);
}

static int thread_calls_right(void)
{
    int own;
    int null;
    unsigned long own_error;

    SetLastError(KEPT);
    CALL(own = DisableThreadLibraryCalls(GetModuleHandleA(0)));
    own_error = GetLastError();
    CALL(null = DisableThreadLibraryCalls(0));

    return own == 1 && own_error == KEPT && null == 0 && GetLastError() == ERROR_GEN_FAILURE;
}

static int locale_right(void)
{
    unsigned long thread;
    unsigned long system;
    unsigned short user_language;
    unsigned short system_language;

    CALL(thread = GetThreadLocale());
    CALL(system = GetSystemDefaultLCID());
    CALL(user_language = GetUserDefaultLangID());
    CALL(system_language = GetSystemDefaultLangID());

    return thread == LOCALE_US_ENGLISH && system == LOCALE_US_ENGLISH &&
           GetUserDefaultLCID() == LOCALE_US_ENGLISH && user_language == LOCALE_US_ENGLISH &&
           system_language == LOCALE_US_ENGLISH;
}

/* Q42SYS dbcs, lead1252 and lead932: no byte leads, and an unknown page sets the error. */
static int dbcs_right(void)
{
    unsigned int byte;
    int answer;
    unsigned long kept;

    for (byte = 0; byte < 256; byte++) {
        CALL(answer = IsDBCSLeadByte((unsigned char) byte));
        if (answer) {
            return 0;
        }
    }

    SetLastError(KEPT);
    CALL(answer = IsDBCSLeadByteEx(1252, 0x81));
    kept = GetLastError();
    if (answer || kept != KEPT) {
        return 0;
    }
    CALL(answer = IsDBCSLeadByteEx(0, 0x81));
    if (answer || GetLastError() != KEPT) {
        return 0;
    }
    CALL(answer = IsDBCSLeadByteEx(932, 0x81));

    return !answer && GetLastError() == ERROR_INVALID_PARAMETER;
}

/* Q42SYS bad: the string's terminator ends the range, and null with no length is good. */
static int string_pointer_right(void)
{
    char *pages = VirtualAlloc(0, 2 * PAGE_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    unsigned long old;
    char *tail;
    int good;
    int ending;
    int running;
    int limited;
    int null;
    int null_empty;

    if (pages == 0 || !VirtualProtect(pages + PAGE_SIZE, PAGE_SIZE, PAGE_NOACCESS, &old)) {
        return 0;
    }
    tail = pages + PAGE_SIZE - 3;
    tail[0] = 'a';
    tail[1] = 'b';
    tail[2] = '\0';

    CALL(good = IsBadStringPtrA("text", 100));
    CALL(ending = IsBadStringPtrA(tail, 8));
    tail[2] = 'c';
    CALL(running = IsBadStringPtrA(tail, 8));
    CALL(limited = IsBadStringPtrA(tail, 3));
    CALL(null = IsBadStringPtrA(0, 4));
    CALL(null_empty = IsBadStringPtrA(0, 0));

    return !good && !ending && running && !limited && null && !null_empty;
}

/*
 * To Windows 95's IsBadStringPtrW no string is bad, not even one at no address
 * or on no page, and the last error stays.
 */
static int string_pointer_w_right(void)
{
    static const unsigned short text[] = {'t', 'e', 'x', 't', 0};
    int good;
    int null;
    int nowhere;

    SetLastError(KEPT);
    CALL(good = IsBadStringPtrW(text, 100));
    CALL(null = IsBadStringPtrW(0, 4));
    CALL(nowhere = IsBadStringPtrW((const unsigned short *) 0x10, 8));

    return !good && !null && !nowhere && GetLastError() == KEPT;
}

static int file_size_right(void)
{
    unsigned long high = KEPT;
    unsigned long size;
    unsigned long bad_error;

    SetLastError(KEPT);
    CALL(size = GetFileSize((void *) 0x1234, &high));
    bad_error = GetLastError();
    if (size != 0xFFFFFFFFUL || bad_error != ERROR_INVALID_HANDLE || high != KEPT) {
        return 0;
    }

    SetLastError(KEPT);
    CALL(size = GetFileSize(GetStdHandle(STD_OUTPUT_HANDLE), 0));

    return size == 0xFFFFFFFFUL && GetLastError() == ERROR_INVALID_HANDLE;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (interlocked_right()) {
        checks |= APP_SYSMISC_INTERLOCKED;
    }
    if (move_right()) {
        checks |= APP_SYSMISC_MOVE;
    }
    if (thread_calls_right()) {
        checks |= APP_SYSMISC_THREAD_CALLS;
    }
    if (locale_right()) {
        checks |= APP_SYSMISC_LOCALE;
    }
    if (dbcs_right()) {
        checks |= APP_SYSMISC_DBCS;
    }
    if (string_pointer_right()) {
        checks |= APP_SYSMISC_STRING_POINTER;
    }
    if (string_pointer_w_right()) {
        checks |= APP_SYSMISC_STRING_POINTER_W;
    }
    if (file_size_right()) {
        checks |= APP_SYSMISC_FILE_SIZE;
    }
    if (zero_right()) {
        checks |= APP_SYSMISC_ZERO;
    }
    if (stack_balanced) {
        checks |= APP_SYSMISC_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
