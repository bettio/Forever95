/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What the probe of VWIN32's writes does not reach (ADR-602), over the disk
 * tests/disks/mount.txt makes. A sector written past FatFs is what everyone
 * reads next: a file kept open, a directory just looked into, also while the
 * volume is still locked, the FAT the free clusters are counted in. A volume
 * with a file open is not mounted again when its lock goes, or the file would
 * be lost. What the INI calls still hold is on the disk once the volume is
 * locked, and a folder being watched refuses level 0, while a thread that only
 * asks the drive for a file does not, however often. And a program that ends
 * with the volume locked and its boot sector wiped, this one started again,
 * leaves a volume with no file system, whose parameters are still the old
 * ones, and which a lock and the sector put back make whole. It reports what
 * it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode,
                                                 void *lpSecurityAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) unsigned long __stdcall SetFilePointer(void *hFile, long lDistanceToMove,
                                                             long *lpDistanceToMoveHigh,
                                                             unsigned long dwMoveMethod);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall DeviceIoControl(void *hDevice, unsigned long dwIoControlCode,
                                                    void *lpInBuffer, unsigned long nInBufferSize,
                                                    void *lpOutBuffer, unsigned long nOutBufferSize,
                                                    unsigned long *lpBytesReturned,
                                                    void *lpOverlapped);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) int __stdcall WritePrivateProfileStringA(const char *lpAppName,
                                                               const char *lpKeyName,
                                                               const char *lpString,
                                                               const char *lpFileName);
__declspec(dllimport) void *__stdcall FindFirstChangeNotificationA(const char *lpPathName,
                                                                   int bWatchSubtree,
                                                                   unsigned long dwNotifyFilter);
__declspec(dllimport) int __stdcall FindCloseChangeNotification(void *hChangeHandle);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
                                                  void *lpParameter, unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define FILE_BEGIN 0UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define FILE_FLAG_DELETE_ON_CLOSE 0x04000000UL

#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_GEN_FAILURE 31UL

#define VWIN32_DIOC_DOS_IOCTL 1UL
#define VWIN32_DIOC_DOS_DRIVEINFO 6UL
#define CARRY_FLAG 1UL
#define FREE_SPACE 0x7303UL
#define FREE_SPACE_SIZE 44
#define ABSOLUTE 0x7305UL
#define ABSOLUTE_WRITE 0x6001UL
#define LOCK_VOLUME 0x084AUL
#define UNLOCK_VOLUME 0x086AUL
#define LOCK_LEVEL 0x0870UL
#define DEVICE_PARAMETERS 0x4860UL
#define FILE_NOTIFY_CHANGE_FILE_NAME 1UL
#define NO_LEVEL 0xFFFFUL
#define NO_ANSWER 0xFFFFFFFFUL

#define SECTOR 512UL
/* A write of two requests to the server, the last one short. */
#define LONG_WRITE 100UL
#define SHORT_READ 64UL
#define CHILD_ARGUMENT "child"
#define CHILD_STATUS 7UL
#define CHILD_MS 10000UL
#define INFINITE 0xFFFFFFFFUL

typedef struct
{
    unsigned long reg_EBX;
    unsigned long reg_EDX;
    unsigned long reg_ECX;
    unsigned long reg_EAX;
    unsigned long reg_EDI;
    unsigned long reg_ESI;
    unsigned long reg_Flags;
} DIOC_REGISTERS;

typedef struct __attribute__((packed))
{
    unsigned long dwStartSector;
    unsigned short wSectors;
    unsigned long dwBuffer;
} DISKIO;

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *vwin32 = INVALID_HANDLE_VALUE;
/* The volume's shape, from its boot sector, kept to be put back. */
static unsigned char boot[SECTOR];
static unsigned long total_sectors;
static unsigned long reserved_sectors;
static unsigned long fat_sectors;
static unsigned long data_sector;
static unsigned char some[SHORT_READ * SECTOR];
static unsigned char many[LONG_WRITE * SECTOR];
static unsigned char back[LONG_WRITE * SECTOR];
static unsigned char pattern[SECTOR];

/* A call of VWIN32's; the registers' EAX when it was refused is an error, NO_ANSWER for none. */
static unsigned long ask(unsigned long code, DIOC_REGISTERS *registers)
{
    unsigned long returned = 0;
    int done;

    registers->reg_Flags = CARRY_FLAG;
    CALL(done = DeviceIoControl(vwin32, code, registers, sizeof(*registers), registers,
                                sizeof(*registers), &returned, 0));
    if (!done || returned != sizeof(*registers)) {
        return NO_ANSWER;
    }

    return (registers->reg_Flags & CARRY_FLAG) != 0 ? registers->reg_EAX & 0xFFFFUL : 0;
}

static unsigned long move_sectors(unsigned long first, unsigned long count, void *buffer,
                                  unsigned long mode)
{
    DISKIO io = {first, (unsigned short) count, (unsigned long) buffer};
    DIOC_REGISTERS registers = {(unsigned long) &io, 3, 0xFFFF, ABSOLUTE, 0, mode, 0};

    return ask(VWIN32_DIOC_DOS_DRIVEINFO, &registers);
}

static int read_sectors(unsigned long first, unsigned long count, void *buffer)
{
    return move_sectors(first, count, buffer, 0) == 0;
}

static int write_sectors(unsigned long first, unsigned long count, void *buffer)
{
    return move_sectors(first, count, buffer, ABSOLUTE_WRITE) == 0;
}

/* What 60h answers in. */
static unsigned char parameters[128];

/* 440Dh on C:, with a lock's level. */
static unsigned long volume_call(unsigned long function, unsigned long level, unsigned long *eax)
{
    DIOC_REGISTERS registers = {3 | (level << 8), 0, function, 0x440D, 0, 0, 0};

    if (function == DEVICE_PARAMETERS) {
        registers.reg_EDX = (unsigned long) parameters;
    }


    unsigned long error = ask(VWIN32_DIOC_DOS_IOCTL, &registers);

    if (eax != 0) {
        *eax = registers.reg_EAX;
    }

    return error;
}

static int locked(unsigned long level)
{
    return volume_call(LOCK_VOLUME, level, 0) == 0;
}

static int unlocked(void)
{
    return volume_call(UNLOCK_VOLUME, 0, 0) == 0;
}

static unsigned long u16_at(const unsigned char *at)
{
    return at[0] | ((unsigned long) at[1] << 8);
}

static unsigned long u32_at(const unsigned char *at)
{
    return u16_at(at) | (u16_at(at + 2) << 16);
}

/* C: is FAT32, as the reference machine's is. */
static int read_boot(void)
{
    if (!read_sectors(0, 1, boot) || u16_at(boot + 22) != 0) {
        return 0;
    }
    total_sectors = u32_at(boot + 32);
    reserved_sectors = u16_at(boot + 14);
    fat_sectors = u32_at(boot + 36);
    data_sector = reserved_sectors + boot[16] * fat_sectors;

    return 1;
}

/* The sector of a stretch of the volume that holds these bytes at some 32-byte step; 0 for none. */
static unsigned long find_bytes(unsigned long first, const void *bytes, unsigned long count,
                                unsigned long *offset)
{
    if (!read_sectors(first, SHORT_READ, some)) {
        return 0;
    }
    for (unsigned long at = 0; at < sizeof(some); at += 32) {
        if (app_bytes_equal(some + at, bytes, count)) {
            *offset = at % SECTOR;
            return first + at / SECTOR;
        }
    }

    return 0;
}

static void *open_file(const char *name, unsigned long access, unsigned long disposition)
{
    void *file;

    CALL(file = CreateFileA(name, access, 0, 0, disposition, FILE_ATTRIBUTE_NORMAL, 0));

    return file;
}

static int first_byte(void *file)
{
    unsigned char byte = 0;
    unsigned long moved = 0;
    int done;

    CALL(SetFilePointer(file, 0, 0, FILE_BEGIN));
    CALL(done = ReadFile(file, &byte, 1, &moved, 0));

    return done && moved == 1 ? byte : -1;
}

/*
 * The file's sector turned over under a level 1 lock: the open file, whose
 * sector FatFs had just read, gives the new byte, and still does once the
 * lock has gone.
 */
static int check_open_file(void)
{
    unsigned long moved = 0;
    unsigned long offset = 0;
    unsigned long sector;
    int written;
    int right;
    void *file;

    for (unsigned long i = 0; i < sizeof(pattern); i++) {
        pattern[i] = (unsigned char) (i * 5 + 11);
    }
    file = open_file("C:\\RAW.BIN", GENERIC_READ | GENERIC_WRITE, CREATE_ALWAYS);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(written = WriteFile(file, pattern, sizeof(pattern), &moved, 0));
    sector = find_bytes(data_sector, pattern, sizeof(pattern), &offset);
    right = written && sector != 0 && offset == 0 && first_byte(file) == pattern[0];
    pattern[0] ^= 0xFF;
    right = right && locked(1) && write_sectors(sector, 1, pattern) &&
            first_byte(file) == pattern[0] && unlocked() && first_byte(file) == pattern[0];
    CALL(CloseHandle(file));

    return right;
}

/* The file's name changed in its directory's sector, which FatFs's window holds. */
static int check_directory(void)
{
    unsigned long offset = 0;
    unsigned long sector;
    unsigned long before;
    unsigned long after;
    unsigned long old;

    CALL(before = GetFileAttributesA("C:\\RAW.BIN"));
    sector = find_bytes(data_sector, "RAW     BIN", 11, &offset);
    if (before == INVALID_FILE_ATTRIBUTES || sector == 0 || !read_sectors(sector, 1, pattern)) {
        return 0;
    }
    pattern[offset] = 'N';
    pattern[offset + 1] = 'E';
    if (!locked(1) || !write_sectors(sector, 1, pattern) || !unlocked()) {
        return 0;
    }
    CALL(after = GetFileAttributesA("C:\\NEW.BIN"));
    SetLastError(0);
    CALL(old = GetFileAttributesA("C:\\RAW.BIN"));

    if (after != before || old != INVALID_FILE_ATTRIBUTES ||
        GetLastError() != ERROR_FILE_NOT_FOUND) {
        return 0;
    }

    /* The same with the lock still held, so that nothing is mounted again before the look. */
    if (!locked(1)) {
        return 0;
    }
    CALL(old = GetFileAttributesA("C:\\NEW.BIN"));
    pattern[offset] = 'T';
    pattern[offset + 1] = 'W';
    pattern[offset + 2] = 'O';
    if (!write_sectors(sector, 1, pattern)) {
        return 0;
    }
    CALL(after = GetFileAttributesA("C:\\TWO.BIN"));

    return unlocked() && old == before && after == before;
}

/* 7303h's count, which has no cap; GetDiskFreeSpaceA's hides what a 4 GB volume loses. */
static unsigned long free_clusters(void)
{
    unsigned char block[FREE_SPACE_SIZE];
    DIOC_REGISTERS registers = {0, (unsigned long) "C:\\", sizeof(block), FREE_SPACE,
                                (unsigned long) block, 0, 0};

    return ask(VWIN32_DIOC_DOS_DRIVEINFO, &registers) == 0 ? u32_at(block + 12) : NO_ANSWER;
}

/* Free clusters taken in the FAT and given back: the next count finds each change. */
static int check_free_space(void)
{
    unsigned long sector = reserved_sectors + fat_sectors / 2;
    unsigned long before = free_clusters();
    unsigned long taken;

    if (!read_sectors(sector, 1, pattern) || !locked(1)) {
        return 0;
    }
    for (unsigned long i = 0; i < sizeof(some); i++) {
        some[i] = (unsigned char) (i % 4 == 3 ? 0x0F : 0xFF);
    }
    if (!write_sectors(sector, SHORT_READ, some)) {
        return 0;
    }
    taken = free_clusters();
    for (unsigned long i = 0; i < sizeof(some); i++) {
        some[i] = 0;
    }

    return write_sectors(sector, SHORT_READ, some) && unlocked() && pattern[0] == 0 &&
           before - taken == sizeof(some) / 4 && free_clusters() == before;
}

/* A hundred sectors at the volume's end, written at once and read back. */
static int check_long(void)
{
    unsigned long first = total_sectors - LONG_WRITE;

    for (unsigned long i = 0; i < sizeof(many); i++) {
        many[i] = (unsigned char) (i * 3 + i / SECTOR);
    }

    return locked(1) && write_sectors(first, LONG_WRITE, many) && unlocked() &&
           read_sectors(first, LONG_WRITE, back) && app_bytes_equal(back, many, sizeof(many));
}

/* A value just written, which the INI calls keep half a second, in the sectors under a lock. */
static int check_ini(void)
{
    unsigned long offset = 0;
    int written;
    int right;

    CALL(written = WritePrivateProfileStringA("LOCKED", "KEPT", "ONDISK", "C:\\RAW.INI"));
    right = written && locked(0) && find_bytes(data_sector, "[LOCKED]\r\nKEPT=ONDISK", 21, &offset);

    return right && unlocked();
}

static int check_watched(void)
{
    void *watch;
    int refused;

    CALL(watch = FindFirstChangeNotificationA("C:\\", 0, FILE_NOTIFY_CHANGE_FILE_NAME));
    if (watch == INVALID_HANDLE_VALUE) {
        return 0;
    }
    refused = !locked(0) && locked(1) && unlocked();
    CALL(FindCloseChangeNotification(watch));

    return refused && locked(0) && unlocked();
}

/* The child: C: locked for good, and its boot sector wiped. */
static int wipe(void)
{
    for (unsigned long i = 0; i < SECTOR; i++) {
        some[i] = 0;
    }

    return locked(0) && write_sectors(0, 1, some);
}

static int root_error(void)
{
    unsigned long attributes;

    SetLastError(0);
    CALL(attributes = GetFileAttributesA("C:\\"));

    return attributes == INVALID_FILE_ATTRIBUTES ? (int) GetLastError() : 0;
}

static int check_ended(void)
{
    static char command[] = "APP.EXE " CHILD_ARGUMENT;
    STARTUPINFOA startup;
    PROCESS_INFORMATION child;
    unsigned long status = 0;
    unsigned long level = 0;
    int started;

    for (unsigned long i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    CALL(started = CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &child));
    if (!started) {
        return 0;
    }
    CALL(WaitForSingleObject(child.hProcess, CHILD_MS));
    CALL(GetExitCodeProcess(child.hProcess, &status));
    CALL(CloseHandle(child.hThread));
    CALL(CloseHandle(child.hProcess));

    return status == CHILD_STATUS && volume_call(LOCK_LEVEL, 0, &level) == 0 &&
           level == NO_LEVEL && root_error() == ERROR_GEN_FAILURE &&
           volume_call(DEVICE_PARAMETERS, 0, 0) == 0 &&
           u32_at(parameters + 28) == total_sectors && u32_at(parameters + 32) == fat_sectors &&
           parameters[9] == boot[13] && u16_at(parameters + 22) == u16_at(boot + 26) && locked(0) &&
           write_sectors(0, 1, boot) && unlocked() && root_error() == 0;
}

static int is_child(void)
{
    const char *line = GetCommandLineA();
    unsigned long length = app_strlen(line);
    unsigned long argument = sizeof(CHILD_ARGUMENT) - 1;

    return length > argument && app_bytes_equal(line + length - argument, CHILD_ARGUMENT, argument);
}

static volatile int asking;
static volatile unsigned long asked;

static unsigned long __stdcall ask_without_pause(void *unused)
{
    (void) unused;
    while (asking) {
        GetFileAttributesA("C:\\NOSUCH.TXT");
        asked++;
    }

    return 0;
}

/* Level 0 asks for no file open, and a request under way is none, whatever it may come to. */
static int check_beside(void)
{
    void *thread;
    unsigned long before;
    int right = 1;

    asking = 1;
    CALL(thread = CreateThread(0, 0, ask_without_pause, 0, 0, 0));
    if (thread == 0) {
        return 0;
    }
    while (asked < 3) {
        CALL(GetFileAttributesA("C:\\"));
    }
    before = asked;
    for (int i = 0; i < 40; i++) {
        right = right && locked(0) && unlocked();
    }
    right = right && asked > before;
    asking = 0;
    CALL(WaitForSingleObject(thread, INFINITE));
    CALL(CloseHandle(thread));

    return right;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    CALL(vwin32 = CreateFileA("\\\\.\\VWIN32", 0, 0, 0, 0, FILE_FLAG_DELETE_ON_CLOSE, 0));
    if (is_child()) {
        ExitProcess(wipe() ? CHILD_STATUS : 1);
    }
    if (vwin32 != INVALID_HANDLE_VALUE && read_boot()) {
        if (check_open_file()) {
            checks |= APP_VWIN32_WRITE_OPEN_FILE;
        }
        if (check_directory()) {
            checks |= APP_VWIN32_WRITE_DIRECTORY;
        }
        if (check_free_space()) {
            checks |= APP_VWIN32_WRITE_FREE_SPACE;
        }
        if (check_long()) {
            checks |= APP_VWIN32_WRITE_LONG;
        }
        if (check_ini()) {
            checks |= APP_VWIN32_WRITE_INI;
        }
        if (check_watched()) {
            checks |= APP_VWIN32_WRITE_WATCHED;
        }
        if (check_beside()) {
            checks |= APP_VWIN32_WRITE_BESIDE;
        }
        if (check_ended()) {
            checks |= APP_VWIN32_WRITE_ENDED;
        }
    }
    CALL(CloseHandle(vwin32));
    if (stack_balanced) {
        checks |= APP_VWIN32_WRITE_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
