/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The volume program (ADR-178): GetFileAttributesA on a C: a toy file
 * system's server offers (components/tests/toyfs.c), which only that server
 * can answer. With no argument, the names it knows and one it does not,
 * under several spellings, a drive nobody offered, and a directory made, the
 * one request of these that is dated. With "/dies", the name that ends the
 * server mid-request, which fails as not ready, and a name after it. With
 * "/full", ten threads asking names the server holds until its ring of eight
 * is full, so two have to wait for a slot; every one is answered. It reports
 * what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName,
                                                     void *lpSecurityAttributes);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter,
                                                   unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define FILE_ATTRIBUTE_DIRECTORY 0x10UL
#define FILE_ATTRIBUTE_ARCHIVE 0x20UL
#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_PATH_NOT_FOUND 3UL
#define ERROR_NOT_READY 21UL
#define INFINITE 0xFFFFFFFFUL
#define WAIT_OBJECT_0 0UL

#define HOLDERS 10

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* What each holder asked for, and what it was told. */
static const char *const held_names[HOLDERS] = {
    "C:\\HELD0.TXT", "C:\\HELD1.TXT", "C:\\HELD2.TXT", "C:\\HELD3.TXT", "C:\\HELD4.TXT",
    "C:\\HELD5.TXT", "C:\\HELD6.TXT", "C:\\HELD7.TXT", "C:\\HELD8.TXT", "C:\\HELD9.TXT",
};
static unsigned long held_answers[HOLDERS];

/* The answer and the error, the error put back to 0 for the next call. */
static int answered(const char *name, unsigned long attributes, unsigned long error)
{
    unsigned long got;
    unsigned long got_error;

    SetLastError(0);
    CALL(got = GetFileAttributesA(name));
    got_error = GetLastError();
    SetLastError(0);

    return got == attributes && got_error == error;
}

/* "/x" in the command line, or 0. */
static char role(void)
{
    const char *line = GetCommandLineA();

    for (; *line != '\0'; line++) {
        if (line[0] == '/' && line[1] != '\0') {
            return line[1];
        }
    }

    return 0;
}

static int check_known(void)
{
    return answered("C:\\ALIVE.TXT", FILE_ATTRIBUTE_ARCHIVE, 0) &&
           answered("C:\\", FILE_ATTRIBUTE_DIRECTORY, 0) &&
           answered("C:\\GONE.TXT", INVALID_FILE_ATTRIBUTES, ERROR_FILE_NOT_FOUND);
}

/* The name reaches the server resolved, whatever the spelling: the drive, '/' and a relative name. */
static int check_spellings(void)
{
    return answered("c:/ALIVE.TXT", FILE_ATTRIBUTE_ARCHIVE, 0) &&
           answered("ALIVE.TXT", FILE_ATTRIBUTE_ARCHIVE, 0) &&
           answered("C:\\SUB\\..\\ALIVE.TXT", FILE_ATTRIBUTE_ARCHIVE, 0) &&
           answered("C:ALIVE.TXT", FILE_ATTRIBUTE_ARCHIVE, 0);
}

/* A drive nobody offered answers as before there were servers: a path not found. */
static int check_other_drive(void)
{
    return answered("D:\\ALIVE.TXT", INVALID_FILE_ATTRIBUTES, ERROR_PATH_NOT_FOUND);
}

/* The server says the moment this request came with, and that those before it had none. */
static int check_made(void)
{
    int made;

    SetLastError(0);
    CALL(made = CreateDirectoryA("C:\\MADE", 0));

    return made && GetLastError() == 0;
}

/* The server ends holding the request: it fails, not ready, and the next call comes back too. */
static int check_dies(void)
{
    unsigned long after;

    if (!answered("C:\\ALIVE.TXT", FILE_ATTRIBUTE_ARCHIVE, 0) ||
        !answered("C:\\DIE", INVALID_FILE_ATTRIBUTES, ERROR_NOT_READY)) {
        return 0;
    }
    CALL(after = GetFileAttributesA("C:\\ALIVE.TXT"));
    SetLastError(0);

    return after == INVALID_FILE_ATTRIBUTES;
}

static unsigned long __stdcall holder(void *parameter)
{
    unsigned long index = (unsigned long) parameter;

    held_answers[index] = GetFileAttributesA(held_names[index]);

    return 0;
}

/* Ten threads at once, two more than the ring has slots: every one answered, as a file. */
static int check_full(void)
{
    void *threads[HOLDERS];
    unsigned long id;
    int right = 1;
    int index;

    for (index = 0; index < HOLDERS; index++) {
        held_answers[index] = 0;
        CALL(threads[index] = CreateThread(0, 0, holder, (void *) (unsigned long) index, 0, &id));
        right = right && threads[index] != 0;
    }
    for (index = 0; index < HOLDERS; index++) {
        unsigned long waited = 1;

        if (threads[index] != 0) {
            CALL(waited = WaitForSingleObject(threads[index], INFINITE));
            CALL(CloseHandle(threads[index]));
        }
        right = right && waited == WAIT_OBJECT_0 && held_answers[index] == FILE_ATTRIBUTE_ARCHIVE;
    }

    return right && answered("C:\\ALIVE.TXT", FILE_ATTRIBUTE_ARCHIVE, 0);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    switch (role()) {
    case 'd':
        if (check_dies()) {
            checks |= APP_VOLUME_DIES;
        }
        break;
    case 'f':
        if (check_full()) {
            checks |= APP_VOLUME_FULL;
        }
        break;
    default:
        if (check_known()) {
            checks |= APP_VOLUME_KNOWN;
        }
        if (check_spellings()) {
            checks |= APP_VOLUME_SPELLINGS;
        }
        if (check_other_drive()) {
            checks |= APP_VOLUME_OTHER_DRIVE;
        }
        if (check_made()) {
            checks |= APP_VOLUME_MADE;
        }
        break;
    }
    if (stack_balanced) {
        checks |= APP_VOLUME_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
