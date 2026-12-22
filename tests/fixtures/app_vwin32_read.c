/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What Q111VW32 does not reach of VWIN32's reads (ADR-601), over the disk
 * tests/disks/mount.txt makes: a file written and kept open is in the
 * volume's sectors, though FatFs still held its last; a read longer than one
 * request to the server is the same sectors, in order; and a read whose last
 * sector alone is past the volume's end moves none. It reports what it found
 * in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode,
                                                 void *lpSecurityAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall DeviceIoControl(void *hDevice, unsigned long dwIoControlCode,
                                                    void *lpInBuffer, unsigned long nInBufferSize,
                                                    void *lpOutBuffer, unsigned long nOutBufferSize,
                                                    unsigned long *lpBytesReturned,
                                                    void *lpOverlapped);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define FILE_FLAG_DELETE_ON_CLOSE 0x04000000UL

#define VWIN32_DIOC_DOS_DRIVEINFO 6UL
#define CARRY_FLAG 1UL
#define ABSOLUTE_READ 0x7305UL
#define SECTOR_NOT_FOUND 0x0408UL

#define SECTOR 512UL
/* A read of four requests to the server, the last one short. */
#define LONG_READ 200UL
#define SHORT_READ 64UL
#define UNTOUCHED 0xA5U
/* The first file of a new volume lies in its first 16 MiB, its FATs before it. */
#define SEARCHED 32768UL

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
static unsigned long total_sectors;
static unsigned char all[LONG_READ * SECTOR];
static unsigned char some[SHORT_READ * SECTOR];
static unsigned char pattern[2 * SECTOR];

/* 7305h on C:; the DOS error, 0 for none, and one no call answers when the call itself failed. */
static unsigned long read_sectors(unsigned long first, unsigned long count, void *buffer)
{
    DISKIO io = {first, (unsigned short) count, (unsigned long) buffer};
    DIOC_REGISTERS registers = {(unsigned long) &io, 3, 0xFFFF, ABSOLUTE_READ, 0, 0, CARRY_FLAG};
    unsigned long returned = 0;
    int done;

    CALL(done = DeviceIoControl(vwin32, VWIN32_DIOC_DOS_DRIVEINFO, &registers, sizeof(registers),
                                &registers, sizeof(registers), &returned, 0));
    if (!done || returned != sizeof(registers)) {
        return 0xFFFFFFFFUL;
    }

    return (registers.reg_Flags & CARRY_FLAG) != 0 ? registers.reg_EAX & 0xFFFFUL : 0;
}

static void fill(unsigned char *at, unsigned long size, unsigned char value)
{
    for (unsigned long i = 0; i < size; i++) {
        at[i] = value;
    }
}

static int is_filled(const unsigned char *at, unsigned long size, unsigned char value)
{
    for (unsigned long i = 0; i < size; i++) {
        if (at[i] != value) {
            return 0;
        }
    }

    return 1;
}

static unsigned long u16_at(const unsigned char *at)
{
    return at[0] | ((unsigned long) at[1] << 8);
}

static int check_boot(void)
{
    if (read_sectors(0, 1, some) != 0 || u16_at(some + 510) != 0xAA55UL ||
        u16_at(some + 11) != SECTOR) {
        return 0;
    }
    total_sectors = u16_at(some + 19);
    if (total_sectors == 0) {
        total_sectors = u16_at(some + 32) | (u16_at(some + 34) << 16);
    }

    return total_sectors > SEARCHED;
}

/* The file's second sector, which FatFs keeps in the file's own buffer until it is written. */
static int check_open_file(void)
{
    unsigned long moved = 0;
    unsigned long found = 0;
    void *file;
    int written;

    for (unsigned long i = 0; i < sizeof(pattern); i++) {
        pattern[i] = (unsigned char) (i * 7 + i / SECTOR + 3);
    }
    CALL(file = CreateFileA("C:\\RAW.BIN", GENERIC_READ | GENERIC_WRITE, 0, 0, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, 0));
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    /* A write that starts inside a sector leaves the sector in the buffer. */
    CALL(written = WriteFile(file, pattern, 1, &moved, 0));
    CALL(written = written && WriteFile(file, pattern + 1, sizeof(pattern) - 1 - 16, &moved, 0));
    for (unsigned long first = 0; first < SEARCHED && found == 0; first += SHORT_READ) {
        if (read_sectors(first, SHORT_READ, some) != 0) {
            break;
        }
        for (unsigned long i = 0; i < SHORT_READ; i++) {
            if (app_bytes_equal(some + i * SECTOR, pattern + SECTOR, SECTOR - 16)) {
                found = first + i;
            }
        }
    }
    CALL(CloseHandle(file));

    return written && found != 0;
}

static int check_long(void)
{
    int right = read_sectors(0, LONG_READ, all) == 0;

    for (unsigned long first = 0; first < LONG_READ; first += SHORT_READ) {
        unsigned long left = LONG_READ - first;
        unsigned long count = left < SHORT_READ ? left : SHORT_READ;

        right = right && read_sectors(first, count, some) == 0 &&
                app_bytes_equal(all + first * SECTOR, some, count * SECTOR);
    }

    return right;
}

static int check_end(void)
{
    fill(all, sizeof(all), UNTOUCHED);
    if (read_sectors(total_sectors - LONG_READ + 1, LONG_READ, all) != SECTOR_NOT_FOUND ||
        !is_filled(all, sizeof(all), UNTOUCHED)) {
        return 0;
    }

    return read_sectors(total_sectors - LONG_READ, LONG_READ, all) == 0 &&
           !is_filled(all + sizeof(all) - SECTOR, SECTOR, UNTOUCHED);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    CALL(vwin32 = CreateFileA("\\\\.\\vwin32", 0, 0, 0, 0, FILE_FLAG_DELETE_ON_CLOSE, 0));
    if (vwin32 != INVALID_HANDLE_VALUE && check_boot()) {
        checks |= APP_VWIN32_READ_BOOT;
        if (check_open_file()) {
            checks |= APP_VWIN32_READ_OPEN_FILE;
        }
        if (check_long()) {
            checks |= APP_VWIN32_READ_LONG;
        }
        if (check_end()) {
            checks |= APP_VWIN32_READ_END;
        }
    }
    CALL(CloseHandle(vwin32));
    if (stack_balanced) {
        checks |= APP_VWIN32_READ_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
