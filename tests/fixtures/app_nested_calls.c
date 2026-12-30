/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling
 * of the API it calls.
 */

/*
 * Calls that the kernel makes into a program, with no window system: each of
 * EnumDateFormatsA's asks for them once more, as deep as such calls go, and the
 * text that each was given has to be the same when all below it are over. The
 * x87's control word goes through them all as the program set it, in a thread
 * whose very first call is such a one too. Then so many calls one after another
 * that whatever one left behind would show. A bit of the exit code each.
 */

#define NESTED_AS_DEEP 0x01U
#define NESTED_TEXT_KEPT 0x02U
#define NESTED_LEVELS_LEFT 0x04U
#define NESTED_MANY 0x08U
#define NESTED_CONTROL_KEPT 0x10U
#define NESTED_FIRST_CALL 0x20U

/* THREAD_USER_CALL_DEPTH. */
#define DEEPEST 24
#define ROUNDS 3000
#define TEXT_SIZE 64
/* To 24 bits, and up: no thread starts so. */
#define CONTROL_WORD 0x087FU

#define INFINITE 0xFFFFFFFFUL
#define LOCALE_ENGLISH 0x0409UL
#define DATE_SHORTDATE 1UL

typedef int(__stdcall *FormatProc)(char *format);

__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall EnumDateFormatsA(FormatProc lpDateFmtEnumProc,
                                                     unsigned long Locale, unsigned long dwFlags);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

static int depth;
static int deepest;
static int changed;
static int control_lost;
static unsigned int calls;

static unsigned short control_word(void)
{
    unsigned short control;

    __asm__ __volatile__("fnstcw %0" : "=m"(control));

    return control;
}

static void copy_text(char *to, const char *from)
{
    int at = 0;

    while (at < TEXT_SIZE - 1 && from[at] != '\0') {
        to[at] = from[at];
        at++;
    }
    to[at] = '\0';
}

static int is_same(const char *left, const char *right)
{
    while (*left != '\0' && *left == *right) {
        left++;
        right++;
    }

    return *left == *right;
}

/* One format is enough at every depth: the answer ends the enumeration. */
static int __stdcall deeper(char *format)
{
    char before[TEXT_SIZE];

    copy_text(before, format);
    depth++;
    if (depth > deepest) {
        deepest = depth;
    }
    if (depth < DEEPEST) {
        EnumDateFormatsA(deeper, LOCALE_ENGLISH, DATE_SHORTDATE);
    }
    depth--;
    if (before[0] == '\0' || !is_same(before, format)) {
        changed = 1;
    }
    if (control_word() != CONTROL_WORD) {
        control_lost = 1;
    }

    return 0;
}

static int __stdcall count(char *format)
{
    (void) format;
    calls++;

    return 1;
}

static int is_control_kept(void)
{
    unsigned short control = CONTROL_WORD;

    control_lost = 0;
    __asm__ __volatile__("fldcw %0" : : "m"(control));
    EnumDateFormatsA(deeper, LOCALE_ENGLISH, DATE_SHORTDATE);

    return !control_lost && control_word() == CONTROL_WORD;
}

static unsigned long __stdcall call_first(void *is_kept)
{
    *(int *) is_kept = is_control_kept();

    return 0;
}

void mainCRTStartup(void)
{
    unsigned int bits = 0;
    unsigned int formats;
    int is_kept = 0;
    void *thread = CreateThread(0, 0, call_first, &is_kept, 0, 0);

    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    if (is_kept) {
        bits |= NESTED_FIRST_CALL;
    }
    if (is_control_kept()) {
        bits |= NESTED_CONTROL_KEPT;
    }
    if (deepest == DEEPEST) {
        bits |= NESTED_AS_DEEP;
    }
    if (!changed) {
        bits |= NESTED_TEXT_KEPT;
    }
    if (depth == 0) {
        bits |= NESTED_LEVELS_LEFT;
    }

    EnumDateFormatsA(count, LOCALE_ENGLISH, DATE_SHORTDATE);
    formats = calls;
    for (int round = 1; round < ROUNDS; round++) {
        EnumDateFormatsA(count, LOCALE_ENGLISH, DATE_SHORTDATE);
    }
    if (formats > 1 && calls == formats * ROUNDS) {
        bits |= NESTED_MANY;
    }
    ExitProcess(bits);
}
