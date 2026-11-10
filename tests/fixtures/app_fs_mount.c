/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The mount program (ADR-178): C: served by the FAT server from the disk
 * tests/disks/mount.txt makes, a directory W95T with REV.TXT in it. The
 * attributes of what is there, under any case; what is not there, a name or
 * a directory, and a file taken for a directory; the free space as Windows
 * 95 OSR2 answers it for a 4 GiB volume, and the roots it refuses. It
 * reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) int __stdcall GetDiskFreeSpaceA(const char *lpRootPathName,
                                                      unsigned long *lpSectorsPerCluster,
                                                      unsigned long *lpBytesPerSector,
                                                      unsigned long *lpNumberOfFreeClusters,
                                                      unsigned long *lpTotalNumberOfClusters);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define FILE_ATTRIBUTE_DIRECTORY 0x10UL
#define FILE_ATTRIBUTE_ARCHIVE 0x20UL
#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_PATH_NOT_FOUND 3UL
#define ERROR_INVALID_NAME 123UL

/* What a call left in a block it should not have touched. */
#define UNTOUCHED 0xEEEEUL
/* A last error no call here sets, to see it kept. */
#define KEPT 0x1234UL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* The answer and the error, the error put back to 0 for the next call. */
static int attributes_are(const char *name, unsigned long attributes, unsigned long error)
{
    unsigned long got;
    unsigned long got_error;

    SetLastError(0);
    CALL(got = GetFileAttributesA(name));
    got_error = GetLastError();
    SetLastError(0);

    return got == attributes && got_error == error;
}

static int check_present(void)
{
    return attributes_are("C:\\", FILE_ATTRIBUTE_DIRECTORY, 0) &&
           attributes_are("C:\\W95T", FILE_ATTRIBUTE_DIRECTORY, 0) &&
           attributes_are("C:\\W95T\\REV.TXT", FILE_ATTRIBUTE_ARCHIVE, 0) &&
           attributes_are("c:\\w95t\\rev.txt", FILE_ATTRIBUTE_ARCHIVE, 0);
}

static int check_missing(void)
{
    return attributes_are("C:\\NOPE.TXT", INVALID_FILE_ATTRIBUTES, ERROR_FILE_NOT_FOUND) &&
           attributes_are("C:\\W95T\\NOPE.TXT", INVALID_FILE_ATTRIBUTES, ERROR_FILE_NOT_FOUND) &&
           attributes_are("C:\\NOPE\\X.TXT", INVALID_FILE_ATTRIBUTES, ERROR_PATH_NOT_FOUND) &&
           attributes_are("C:\\W95T\\REV.TXT\\X", INVALID_FILE_ATTRIBUTES, ERROR_PATH_NOT_FOUND);
}

/* Q56DIR free and freem: TRUE, the error kept, 64 sectors of 512 bytes, 65526 clusters all free. */
static int free_space_is_capped(const char *root)
{
    unsigned long answers[4] = {UNTOUCHED, UNTOUCHED, UNTOUCHED, UNTOUCHED};
    int done;

    SetLastError(KEPT);
    CALL(done = GetDiskFreeSpaceA(root, &answers[0], &answers[1], &answers[2], &answers[3]));

    int kept = GetLastError() == KEPT;

    SetLastError(0);

    return done && kept && answers[0] == 64 && answers[1] == 512 && answers[2] == 65526 &&
           answers[3] == 65526;
}

/* Q56DIR c_noslash and c_dir: FALSE, error 123, nothing written. */
static int free_space_refused(const char *root)
{
    unsigned long answers[4] = {UNTOUCHED, UNTOUCHED, UNTOUCHED, UNTOUCHED};
    int done;

    SetLastError(0);
    CALL(done = GetDiskFreeSpaceA(root, &answers[0], &answers[1], &answers[2], &answers[3]));

    int refused = !done && GetLastError() == ERROR_INVALID_NAME;

    SetLastError(0);

    return refused && answers[0] == UNTOUCHED && answers[1] == UNTOUCHED &&
           answers[2] == UNTOUCHED && answers[3] == UNTOUCHED;
}

static int check_free_space(void)
{
    return free_space_is_capped("C:\\") && free_space_is_capped("c:\\") &&
           free_space_is_capped(0) && free_space_refused("C:") &&
           free_space_refused("C:\\W95T\\");
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (check_present()) {
        checks |= APP_FS_MOUNT_PRESENT;
    }
    if (check_missing()) {
        checks |= APP_FS_MOUNT_MISSING;
    }
    if (check_free_space()) {
        checks |= APP_FS_MOUNT_FREE_SPACE;
    }
    if (stack_balanced) {
        checks |= APP_FS_MOUNT_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
