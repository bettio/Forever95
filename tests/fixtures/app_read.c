/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling
 * of the API it calls.
 *
 * The M16 program: it copies standard input to standard output until the
 * input ends. It reads two bytes at a time, which is less than any input worth
 * testing, so the echo is only whole if every read resumed where the last one
 * stopped.
 *
 * Like the M8 program it is its own judge, and a failure leaves through a
 * distinct exit code. Exit code 0 is the verdict "everything I checked held";
 * whether the right bytes came back out is for the log to say.
 */

__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define STD_INPUT_HANDLE ((unsigned long) -10)
#define STD_OUTPUT_HANDLE ((unsigned long) -11)

#define EXIT_BAD_HANDLE 11
#define EXIT_READ_FAILED 12
#define EXIT_WRITE_FAILED 13
#define EXIT_STACK_UNBALANCED 14
#define EXIT_READ_OVERRUN 15
#define EXIT_END_NOT_KEPT 16

#define CHUNK 2
#define GUARD 0xA5

static unsigned long stack_pointer(void)
{
    unsigned long esp;

    __asm__ __volatile__("movl %%esp, %0" : "=r"(esp));

    return esp;
}

static void *std_handle(unsigned long selector)
{
    unsigned long before = stack_pointer();
    void *handle = GetStdHandle(selector);
    unsigned long after = stack_pointer();

    if (before != after) {
        ExitProcess(EXIT_STACK_UNBALANCED);
    }

    if (handle == 0 || handle == (void *) -1) {
        ExitProcess(EXIT_BAD_HANDLE);
    }

    return handle;
}

/*
 * The buffer is larger than the count passed, and the bytes past the count
 * are a guard: a read that ignored the count would overwrite them, and that
 * is visible here whatever the input was.
 */
static unsigned long read_chunk(void *in, unsigned char buffer[CHUNK + 2])
{
    unsigned long read = 0xFFFFFFFFUL;

    buffer[CHUNK] = GUARD;
    buffer[CHUNK + 1] = GUARD;

    unsigned long before = stack_pointer();
    int ok = ReadFile(in, buffer, CHUNK, &read, 0);
    unsigned long after = stack_pointer();

    if (before != after) {
        ExitProcess(EXIT_STACK_UNBALANCED);
    }

    if (!ok) {
        ExitProcess(EXIT_READ_FAILED);
    }

    if (read > CHUNK || buffer[CHUNK] != GUARD || buffer[CHUNK + 1] != GUARD) {
        ExitProcess(EXIT_READ_OVERRUN);
    }

    return read;
}

static void write_all(void *out, const unsigned char *bytes, unsigned long count)
{
    unsigned long written = 0;
    unsigned long before = stack_pointer();
    int ok = WriteFile(out, bytes, count, &written, 0);
    unsigned long after = stack_pointer();

    if (before != after) {
        ExitProcess(EXIT_STACK_UNBALANCED);
    }

    if (!ok || written != count) {
        ExitProcess(EXIT_WRITE_FAILED);
    }
}

void mainCRTStartup(void)
{
    void *in = std_handle(STD_INPUT_HANDLE);
    void *out = std_handle(STD_OUTPUT_HANDLE);
    unsigned char buffer[CHUNK + 2];
    unsigned long read;

    while ((read = read_chunk(in, buffer)) != 0) {
        write_all(out, buffer, read);
    }

    /* The end of the input is not a one-off: asking again says the same. */
    if (read_chunk(in, buffer) != 0) {
        ExitProcess(EXIT_END_NOT_KEPT);
    }

    ExitProcess(0);
}
