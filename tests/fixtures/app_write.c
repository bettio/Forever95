/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling
 * of the API it calls.
 *
 * The M8 program: it asks for the standard output handle, writes through it and
 * exits. It writes its line in two calls and its tail in a third, because a
 * line assembled from several writes is still one line and a line never
 * finished is still output.
 *
 * It is also its own judge. Every call it makes is checked, and a failure
 * leaves through a distinct exit code rather than being described in words,
 * because the words would travel on the same channel as the output under test.
 * Exit code 0 is the verdict "everything I checked held".
 */

__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define STD_OUTPUT_HANDLE ((unsigned long) -11)

#define EXIT_BAD_HANDLE 11
#define EXIT_WRITE_FAILED 12
#define EXIT_STACK_UNBALANCED 13

static const char hello[] = "HELLO-WIN32";
static const char newline[] = "\r\n";
static const char tail[] = "TAIL-NO-NEWLINE";

/*
 * Reading the stack pointer either side of a call is how the program sees the
 * callee's argument cleanup. A Win32 entry point that removed the wrong number
 * of bytes leaves this program's own stack displaced by the difference, and
 * nothing else it can observe would say so.
 */
static unsigned long stack_pointer(void)
{
    unsigned long esp;

    __asm__ __volatile__("movl %%esp, %0" : "=r"(esp));

    return esp;
}

static int write_all(void *out, const char *bytes, unsigned long count)
{
    unsigned long written = 0;
    unsigned long before = stack_pointer();
    int ok = WriteFile(out, bytes, count, &written, 0);
    unsigned long after = stack_pointer();

    if (before != after) {
        ExitProcess(EXIT_STACK_UNBALANCED);
    }

    return ok != 0 && written == count;
}

void mainCRTStartup(void)
{
    unsigned long before = stack_pointer();
    void *out = GetStdHandle(STD_OUTPUT_HANDLE);
    unsigned long after = stack_pointer();

    if (before != after) {
        ExitProcess(EXIT_STACK_UNBALANCED);
    }

    /* A handle of 0, 1 or 2 would be a handle the C runtime could confuse with
     * a file descriptor, and this program is the only party that sees it. */
    if (out == 0 || out == (void *) 1 || out == (void *) 2 || out == (void *) -1) {
        ExitProcess(EXIT_BAD_HANDLE);
    }

    if (!write_all(out, hello, sizeof(hello) - 1) ||
        !write_all(out, newline, sizeof(newline) - 1) ||
        !write_all(out, tail, sizeof(tail) - 1)) {
        ExitProcess(EXIT_WRITE_FAILED);
    }

    ExitProcess(0);
}
