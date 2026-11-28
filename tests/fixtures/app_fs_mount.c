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
 * 95 OSR2 answers it for a 4 GiB volume, capped by GetDiskFreeSpaceA and not
 * by GetDiskFreeSpaceExA, and the roots they refuse; the
 * drives there and their types, and the volume's information, as Q56DIR's
 * dtype and vol lines answered them. It reports what it found in its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) int __stdcall GetDiskFreeSpaceA(const char *lpRootPathName,
                                                      unsigned long *lpSectorsPerCluster,
                                                      unsigned long *lpBytesPerSector,
                                                      unsigned long *lpNumberOfFreeClusters,
                                                      unsigned long *lpTotalNumberOfClusters);
__declspec(dllimport) int __stdcall GetDiskFreeSpaceExA(const char *lpDirectoryName,
                                                        unsigned long *lpFreeBytesAvailableToCaller,
                                                        unsigned long *lpTotalNumberOfBytes,
                                                        unsigned long *lpTotalNumberOfFreeBytes);
__declspec(dllimport) unsigned long __stdcall GetLogicalDrives(void);
__declspec(dllimport) unsigned int __stdcall GetDriveTypeA(const char *lpRootPathName);
__declspec(dllimport) int __stdcall GetVolumeInformationA(
    const char *lpRootPathName, char *lpVolumeNameBuffer, unsigned long nVolumeNameSize,
    unsigned long *lpVolumeSerialNumber, unsigned long *lpMaximumComponentLength,
    unsigned long *lpFileSystemFlags, char *lpFileSystemNameBuffer,
    unsigned long nFileSystemNameSize);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define FILE_ATTRIBUTE_DIRECTORY 0x10UL
#define FILE_ATTRIBUTE_ARCHIVE 0x20UL
#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_PATH_NOT_FOUND 3UL
#define ERROR_INVALID_NAME 123UL
#define ERROR_INVALID_DATA 13UL
#define ERROR_INVALID_DRIVE 15UL
#define ERROR_BUFFER_OVERFLOW 111UL
#define ERROR_BAD_PATHNAME 161UL
#define DRIVE_NO_ROOT_DIR 1U
#define DRIVE_FIXED 3U

/* The serial tools/disk_image.py gives every disk it makes. */
#define DISK_SERIAL 0x19951108UL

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

/* Q56DIR free z: a drive nobody serves is no drive, nothing written. */
static int free_space_no_drive(const char *root)
{
    unsigned long answers[4] = {UNTOUCHED, UNTOUCHED, UNTOUCHED, UNTOUCHED};
    int done;

    SetLastError(0);
    CALL(done = GetDiskFreeSpaceA(root, &answers[0], &answers[1], &answers[2], &answers[3]));

    int refused = !done && GetLastError() == ERROR_INVALID_DRIVE;

    SetLastError(0);

    return refused && answers[0] == UNTOUCHED && answers[3] == UNTOUCHED;
}

static int check_free_space(void)
{
    return free_space_is_capped("C:\\") && free_space_is_capped("c:\\") &&
           free_space_is_capped(0) && free_space_refused("C:") &&
           free_space_refused("C:\\W95T\\") && free_space_no_drive("Z:\\");
}

/* What GetDiskFreeSpaceA caps a volume at: 64 sectors of 512 bytes, 65526 clusters. */
#define CAPPED_BYTES 2147155968UL

/*
 * GetDiskFreeSpaceExA, which OSR2 added: the 4 GiB volume in bytes, past the
 * cap, in whole 4 KiB clusters, less of it free than in all (the disk holds
 * files), and what the caller may use all that is free (SHOTSW6 freeex); a
 * folder of the drive names it as its root does.
 */
static int free_space_uncapped(const char *name)
{
    unsigned long available[2] = {UNTOUCHED, UNTOUCHED};
    unsigned long total[2] = {UNTOUCHED, UNTOUCHED};
    unsigned long left[2] = {UNTOUCHED, UNTOUCHED};
    int done;

    CALL(done = GetDiskFreeSpaceExA(name, available, total, left));

    return done && available[0] == left[0] && available[1] == left[1] &&
           (total[1] != 0 || total[0] > CAPPED_BYTES) && (total[0] & 4095UL) == 0 &&
           (left[1] < total[1] || (left[1] == total[1] && left[0] < total[0]));
}

/* A name that is no drive's, or a drive nobody serves: FALSE, the error, nothing written. */
static int free_space_ex_refused(const char *name, unsigned long error)
{
    unsigned long total[2] = {UNTOUCHED, UNTOUCHED};
    int done;

    SetLastError(0);
    CALL(done = GetDiskFreeSpaceExA(name, 0, total, 0));

    int refused = !done && GetLastError() == error;

    SetLastError(0);

    return refused && total[0] == UNTOUCHED && total[1] == UNTOUCHED;
}

static int check_free_space_ex(void)
{
    return free_space_uncapped("C:\\") && free_space_uncapped(0) &&
           free_space_uncapped("C:\\W95T") && free_space_ex_refused("C:", ERROR_INVALID_NAME) &&
           free_space_ex_refused("Z:\\", ERROR_INVALID_DRIVE);
}

/* A drive type and the last error after it, the error put back to 0 for the next call. */
static int drive_type_is(const char *root, unsigned int type, unsigned long error)
{
    unsigned int got;

    SetLastError(KEPT);
    CALL(got = GetDriveTypeA(root));

    int right = got == type && GetLastError() == error;

    SetLastError(0);

    return right;
}

/* Q56DIR drivesm and dtype: only C:; a root of it fixed with error 2, any other name no root. */
static int check_drive_types(void)
{
    unsigned long drives;

    CALL(drives = GetLogicalDrives());

    return drives == 0x4UL && drive_type_is("A:\\", DRIVE_NO_ROOT_DIR, KEPT) &&
           drive_type_is("C:\\", DRIVE_FIXED, ERROR_FILE_NOT_FOUND) &&
           drive_type_is("c:\\", DRIVE_FIXED, ERROR_FILE_NOT_FOUND) &&
           drive_type_is("Z:\\", DRIVE_NO_ROOT_DIR, KEPT) &&
           drive_type_is("C:", DRIVE_NO_ROOT_DIR, KEPT) &&
           drive_type_is(0, DRIVE_FIXED, ERROR_FILE_NOT_FOUND) &&
           drive_type_is("C:\\W95T\\", DRIVE_NO_ROOT_DIR, KEPT) &&
           drive_type_is("C:\\W95T", DRIVE_NO_ROOT_DIR, KEPT) &&
           drive_type_is("\\", DRIVE_FIXED, ERROR_FILE_NOT_FOUND) &&
           drive_type_is("", DRIVE_NO_ROOT_DIR, ERROR_BAD_PATHNAME);
}

/*
 * One GetVolumeInformationA, as Q56DIR's q56_volume asked it: what it
 * answered, the error it left, and what it wrote where.
 */
static int volume_is(const char *root, unsigned long name_size, unsigned long fs_size,
                     int done_expected, unsigned long error, int rest_written, const char *fs)
{
    char name[32];
    char system[16];
    unsigned long serial = UNTOUCHED;
    unsigned long longest = UNTOUCHED;
    unsigned long flags = UNTOUCHED;
    int done;

    app_fill(name, 0, sizeof(name));
    app_fill(system, 0, sizeof(system));
    SetLastError(KEPT);
    CALL(done = GetVolumeInformationA(root, name_size != 0 ? name : 0, name_size, &serial,
                                      &longest, &flags, fs_size != 0 ? system : 0, fs_size));

    int right = done == done_expected && GetLastError() == error && name[0] == '\0' &&
                app_text_equal(system, fs);

    SetLastError(0);
    if (rest_written) {
        return right && serial == DISK_SERIAL && longest == 255 && flags == 0x4006UL;
    }

    return right && serial == UNTOUCHED && longest == UNTOUCHED && flags == UNTOUCHED;
}

/* Q56DIR vol and volm: C:'s information, and the buffers and roots refused. */
static int check_volume(void)
{
    return volume_is("C:\\", 32, 16, 1, ERROR_FILE_NOT_FOUND, 1, "FAT32") &&
           volume_is(0, 32, 16, 1, ERROR_FILE_NOT_FOUND, 1, "FAT32") &&
           volume_is("C:\\", 0, 0, 1, KEPT, 1, "") &&
           volume_is("C:\\", 1, 16, 1, ERROR_FILE_NOT_FOUND, 1, "FAT32") &&
           volume_is("C:\\", 32, 2, 0, ERROR_BUFFER_OVERFLOW, 1, "") &&
           volume_is("C:\\", 32, 4, 0, ERROR_BUFFER_OVERFLOW, 1, "") &&
           volume_is("C:\\W95T\\", 32, 16, 0, ERROR_BAD_PATHNAME, 0, "") &&
           volume_is("C:", 32, 16, 0, ERROR_BAD_PATHNAME, 0, "") &&
           volume_is("Z:\\", 32, 16, 0, ERROR_INVALID_DATA, 0, "");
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
    if (check_free_space_ex()) {
        checks |= APP_FS_MOUNT_FREE_SPACE_EX;
    }
    if (check_drive_types()) {
        checks |= APP_FS_MOUNT_DRIVE_TYPES;
    }
    if (check_volume()) {
        checks |= APP_FS_MOUNT_VOLUME;
    }
    if (stack_balanced) {
        checks |= APP_FS_MOUNT_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
