/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * An empty disk made into a drive, the whole way an installer goes (ADR-602):
 * D: is a disk with nothing on it. Its size is asked, its first sector read,
 * and no partition record written before the drive is locked at level 0. Then
 * the record, and a sector of the new partition refused to the call that
 * writes records; the partition's parameters as 440Dh gives them, from which
 * a FAT32 volume is made, sector by sector, under the formatting lock; and
 * once that is gone, a drive that keeps a file, its parameters those of its
 * boot sector when it was locked. Before that the disk is one FAT32 volume
 * with no record, whose sectors are then all the volume's; and at the end
 * another record makes another partition, whose parameters are its own. It
 * reports what it found in its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall DeviceIoControl(void *hDevice, unsigned long dwIoControlCode,
                                                    void *lpInBuffer, unsigned long nInBufferSize,
                                                    void *lpOutBuffer, unsigned long nOutBufferSize,
                                                    unsigned long *lpBytesReturned,
                                                    void *lpOverlapped);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) int __stdcall GetVolumeInformationA(
    const char *lpRootPathName, char *lpVolumeNameBuffer, unsigned long nVolumeNameSize,
    unsigned long *lpVolumeSerialNumber, unsigned long *lpMaximumComponentLength,
    unsigned long *lpFileSystemFlags, char *lpFileSystemNameBuffer,
    unsigned long nFileSystemNameSize);
__declspec(dllimport) unsigned long __stdcall GetPrivateProfileStringA(
    const char *lpAppName, const char *lpKeyName, const char *lpDefault, char *lpReturnedString,
    unsigned long nSize, const char *lpFileName);
__declspec(dllimport) int __stdcall WritePrivateProfileStringA(const char *lpAppName,
                                                               const char *lpKeyName,
                                                               const char *lpString,
                                                               const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_NEW 1UL
#define OPEN_EXISTING 3UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define FILE_FLAG_DELETE_ON_CLOSE 0x04000000UL

#define ERROR_ACCESS_DENIED 5UL
#define ERROR_INVALID_DRIVE 15UL
#define ERROR_WRITE_PROTECT 19UL
#define ERROR_SECTOR_NOT_FOUND 27UL
#define ERROR_GEN_FAILURE 31UL

/* The disk's own call (kernel/win32/user_startup.h). */
#define SYSCALL_DISK 0xF0B0UL
#define DISK_CALL_INFORMATION 0UL
#define DISK_CALL_READ 1UL
#define DISK_CALL_WRITE 2UL

#define VWIN32_DIOC_DOS_IOCTL 1UL
#define VWIN32_DIOC_DOS_DRIVEINFO 6UL
#define CARRY_FLAG 1UL
#define ABSOLUTE 0x7305UL
#define ABSOLUTE_WRITE 0x6001UL
#define LOCK_VOLUME 0x484AUL
#define UNLOCK_VOLUME 0x486AUL
#define DEVICE_PARAMETERS 0x4860UL
#define FORMATTING 4UL
#define NO_ANSWER 0xFFFFFFFFUL

#define DRIVE_D 4UL
#define SECTOR 512UL
/* tests/disks' blank disk: 130 cylinders of 16 heads and 63 sectors. */
#define DISK_SECTORS 131040UL
#define PARTITION_FIRST 2048UL
#define PARTITION_SECTORS (DISK_SECTORS - PARTITION_FIRST - 1008UL)
#define TYPE_FAT32_LBA 0x0CU
#define ZEROED 64UL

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

typedef struct
{
    unsigned long sectors;
    unsigned long partition_first;
    unsigned long partition_sectors;
    unsigned long partition_type;
    unsigned long mounted;
    unsigned long number;
    unsigned long heads;
    unsigned long track_sectors;
} DiskInformation;

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *vwin32 = INVALID_HANDLE_VALUE;
static unsigned char sector[SECTOR];
static unsigned char zeros[ZEROED * SECTOR];
static unsigned char parameters[128];

static unsigned long disk_call(unsigned long operation, unsigned long letter, unsigned long first,
                               unsigned long count, void *buffer)
{
    unsigned long words[5] = {operation, letter, first, count, (unsigned long) buffer};
    unsigned long id = SYSCALL_DISK;
    unsigned long unused = 0;

    __asm__ __volatile__("int $0x30"
                         : "+a"(id), "+d"(unused)
                         : "c"(words)
                         : "memory");

    return id;
}

/* A call of VWIN32's: 0, the DOS error it was refused with, or NO_ANSWER. */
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

/* 440Dh on D:. */
static int volume_call(unsigned long function, unsigned long level, unsigned long edx)
{
    DIOC_REGISTERS registers = {DRIVE_D | (level << 8), edx, function, 0x440D, 0, 0, 0};

    return ask(VWIN32_DIOC_DOS_IOCTL, &registers) == 0;
}

/* The volume's sectors written, by its own numbers. */
static int write_volume(unsigned long first, unsigned long count, void *buffer)
{
    DISKIO io = {first, (unsigned short) count, (unsigned long) buffer};
    DIOC_REGISTERS registers = {(unsigned long) &io, DRIVE_D, 0xFFFF, ABSOLUTE, 0, ABSOLUTE_WRITE,
                                0};

    return ask(VWIN32_DIOC_DOS_DRIVEINFO, &registers) == 0;
}

static void put_u32(unsigned char *at, unsigned long value)
{
    for (int i = 0; i < 4; i++) {
        at[i] = (unsigned char) (value >> (8 * i));
    }
}

static unsigned long u16_at(const unsigned char *at)
{
    return at[0] | ((unsigned long) at[1] << 8);
}

static unsigned long u32_at(const unsigned char *at)
{
    return u16_at(at) | (u16_at(at + 2) << 16);
}

static void clear(void *at, unsigned long size)
{
    for (unsigned long i = 0; i < size; i++) {
        ((unsigned char *) at)[i] = 0;
    }
}

static int is_information(const DiskInformation *information, unsigned long first,
                          unsigned long sectors, unsigned long type, unsigned long mounted)
{
    return information->sectors == DISK_SECTORS && information->partition_first == first &&
           information->partition_sectors == sectors && information->partition_type == type &&
           information->mounted == mounted && information->number == 0x81 &&
           information->heads == 16 && information->track_sectors == 63;
}

/* The disk as it came: its size, no partition, no volume, nothing in its first sector. */
static int check_blank(void)
{
    DiskInformation information;
    unsigned long attributes;
    int right = disk_call(DISK_CALL_INFORMATION, 'D', 0, 0, &information) == 0 &&
                is_information(&information, 0, 0, 0, 0) &&
                disk_call(DISK_CALL_INFORMATION, 'Q', 0, 0, &information) == ERROR_INVALID_DRIVE &&
                disk_call(DISK_CALL_READ, 'D', 0, 1, sector) == 0;

    for (unsigned long i = 0; i < SECTOR; i++) {
        right = right && sector[i] == 0;
    }
    SetLastError(0);
    CALL(attributes = GetFileAttributesA("D:\\"));

    return right && attributes == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_GEN_FAILURE &&
           disk_call(DISK_CALL_READ, 'D', DISK_SECTORS - 1, 1, sector) == 0 &&
           disk_call(DISK_CALL_READ, 'D', DISK_SECTORS - 1, 2, sector) == ERROR_SECTOR_NOT_FOUND;
}

/* One active FAT32 partition. */
static void make_record(unsigned long first, unsigned long sectors)
{
    unsigned char *entry = sector + 446;

    clear(sector, sizeof(sector));
    entry[0] = 0x80;
    entry[4] = TYPE_FAT32_LBA;
    put_u32(entry + 8, first);
    put_u32(entry + 12, sectors);
    sector[510] = 0x55;
    sector[511] = 0xAA;
}

/* Sectors written by the volume's numbers, or by the disk's while it has no partition. */
static int write_at(int by_disk, unsigned long first, unsigned long count, void *buffer)
{
    return by_disk ? disk_call(DISK_CALL_WRITE, 'D', first, count, buffer) == 0
                   : write_volume(first, count, buffer);
}

/* A FAT32 volume with an empty root, of the shape in the parameters' BPB; its boot sector last. */
static int make_volume(int by_disk)
{
    static const char tail[] = "\x80\x00\x29\x25\x08\x95\x19"
                               "BLANK      FAT32   ";
    unsigned long reserved = u16_at(parameters + 10);
    unsigned long size = u32_at(parameters + 32);
    int right = 1;

    for (unsigned long first = reserved; first < reserved + 2 * size + ZEROED; first += ZEROED) {
        right = right && write_at(by_disk, first, ZEROED, zeros);
    }
    clear(sector, sizeof(sector));
    put_u32(sector, 0x0FFFFFF8UL);
    put_u32(sector + 4, 0x0FFFFFFFUL);
    put_u32(sector + 8, 0x0FFFFFFFUL);
    right = right && write_at(by_disk, reserved, 1, sector) &&
            write_at(by_disk, reserved + size, 1, sector);
    clear(sector, sizeof(sector));
    sector[0] = 0xEB;
    sector[1] = 0x58;
    sector[2] = 0x90;
    for (int i = 0; i < 53; i++) {
        sector[11 + i] = parameters[7 + i];
    }
    for (int i = 0; i < 26; i++) {
        sector[64 + i] = (unsigned char) tail[i];
    }
    sector[510] = 0x55;
    sector[511] = 0xAA;

    return right && write_at(by_disk, 6, 1, sector) && write_at(by_disk, 0, 1, sector);
}

static int is_fat32(void)
{
    char system[16];
    int known;

    CALL(known = GetVolumeInformationA("D:\\", 0, 0, 0, 0, 0, system, sizeof(system)));

    return known && app_bytes_equal(system, "FAT32", 6);
}

static int read_volume(unsigned long first, void *buffer)
{
    DISKIO io = {first, 1, (unsigned long) buffer};
    DIOC_REGISTERS registers = {(unsigned long) &io, DRIVE_D, 0xFFFF, ABSOLUTE, 0, 0, 0};

    return ask(VWIN32_DIOC_DOS_DRIVEINFO, &registers) == 0;
}

/* No lock, and one that is not level 0's, write no record. */
static int check_unlocked(void)
{
    DiskInformation information;

    make_record(PARTITION_FIRST, PARTITION_SECTORS);
    if (disk_call(DISK_CALL_WRITE, 'D', 0, 1, sector) != ERROR_WRITE_PROTECT ||
        !volume_call(LOCK_VOLUME, 1, 0) ||
        disk_call(DISK_CALL_WRITE, 'D', 0, 1, sector) != ERROR_WRITE_PROTECT ||
        !volume_call(UNLOCK_VOLUME, 0, 0)) {
        return 0;
    }

    return disk_call(DISK_CALL_INFORMATION, 'D', 0, 0, &information) == 0 &&
           is_information(&information, 0, 0, 0, 0);
}

/*
 * The disk made one volume from its first sector, which is the volume's then
 * and not the disk's call's; and wiped again through VWIN32, which leaves no
 * volume and the disk as it came.
 */
static int check_whole(void)
{
    static const unsigned char shape[] = {0, 2, 1, 32, 0, 2, 0, 0, 0, 0, 0xF8, 0, 0, 63, 0, 16, 0};
    DiskInformation information;
    int right;

    clear(parameters, sizeof(parameters));
    for (unsigned long i = 0; i < sizeof(shape); i++) {
        parameters[7 + i] = shape[i];
    }
    put_u32(parameters + 28, DISK_SECTORS);
    put_u32(parameters + 32, 1016);
    put_u32(parameters + 40, 2);
    parameters[44] = 1;
    parameters[46] = 6;
    right = volume_call(LOCK_VOLUME, 0, 0) && make_volume(1) && volume_call(UNLOCK_VOLUME, 0, 0) &&
            is_fat32() && disk_call(DISK_CALL_INFORMATION, 'D', 0, 0, &information) == 0 &&
            is_information(&information, 0, DISK_SECTORS, 0, 1) &&
            disk_call(DISK_CALL_READ, 'D', 0, 1, sector) == ERROR_ACCESS_DENIED &&
            read_volume(0, sector) && sector[82] == 'F';

    return right && volume_call(LOCK_VOLUME, 0, 0) && volume_call(LOCK_VOLUME, 0, FORMATTING) &&
           write_volume(0, 1, zeros) && volume_call(UNLOCK_VOLUME, 0, 0) &&
           volume_call(UNLOCK_VOLUME, 0, 0) && !is_fat32() &&
           disk_call(DISK_CALL_INFORMATION, 'D', 0, 0, &information) == 0 &&
           is_information(&information, 0, 0, 0, 0);
}

/* Level 0 writes it, and from then on what is in the partition is not this call's. */
static int check_record(void)
{
    DiskInformation information;

    make_record(PARTITION_FIRST, PARTITION_SECTORS);

    return volume_call(LOCK_VOLUME, 0, 0) &&
           disk_call(DISK_CALL_WRITE, 'D', 0, 1, sector) == 0 &&
           disk_call(DISK_CALL_INFORMATION, 'D', 0, 0, &information) == 0 &&
           is_information(&information, PARTITION_FIRST, PARTITION_SECTORS, TYPE_FAT32_LBA, 0) &&
           disk_call(DISK_CALL_WRITE, 'D', PARTITION_FIRST, 1, sector) == ERROR_ACCESS_DENIED &&
           disk_call(DISK_CALL_READ, 'D', PARTITION_FIRST - 1, 2, sector) == ERROR_ACCESS_DENIED &&
           disk_call(DISK_CALL_READ, 'D', PARTITION_FIRST - 1, 1, sector) == 0;
}

/* The new partition's parameters: DOS's for a volume of its size that nobody has made yet. */
static int check_parameters(void)
{
    clear(parameters, sizeof(parameters));
    if (!volume_call(DEVICE_PARAMETERS, 0, (unsigned long) parameters)) {
        return 0;
    }

    return u16_at(parameters + 7) == SECTOR && parameters[9] == 1 && u16_at(parameters + 10) == 32 &&
           parameters[12] == 2 && u16_at(parameters + 20) == 63 && u16_at(parameters + 22) == 16 &&
           u32_at(parameters + 24) == PARTITION_FIRST &&
           u32_at(parameters + 28) == PARTITION_SECTORS && u32_at(parameters + 32) == 992 &&
           u32_at(parameters + 40) == 2 && u16_at(parameters + 44) == 1 &&
           u16_at(parameters + 46) == 6;
}

/* A FAT32 volume from those parameters and no more, a drive once the formatting lock is gone. */
static int check_formatted(void)
{
    return volume_call(LOCK_VOLUME, 0, FORMATTING) && make_volume(0) &&
           volume_call(UNLOCK_VOLUME, 0, 0) && is_fat32() && volume_call(UNLOCK_VOLUME, 0, 0) &&
           is_fat32();
}

/*
 * The parameters stay those the boot sector had when the volume was locked,
 * whatever the program makes of the sector after: here 62 sectors a track,
 * which no new volume would have.
 */
static int check_kept_shape(void)
{
    static unsigned char boot[SECTOR];
    int right;

    if (!volume_call(LOCK_VOLUME, 0, 0) || !read_volume(0, boot)) {
        return 0;
    }
    boot[24] = 62;
    right = write_volume(0, 1, boot) && volume_call(UNLOCK_VOLUME, 0, 0) &&
            volume_call(LOCK_VOLUME, 0, 0) && write_volume(0, 1, zeros);
    clear(parameters, sizeof(parameters));
    right = right && volume_call(DEVICE_PARAMETERS, 0, (unsigned long) parameters) &&
            u16_at(parameters + 20) == 62;
    boot[24] = 63;

    return right && write_volume(0, 1, boot) && volume_call(UNLOCK_VOLUME, 0, 0) && is_fat32();
}

static int check_file(void)
{
    static const char text[] = "the disk was empty";
    DiskInformation information;
    char back[sizeof(text)];
    unsigned long moved = 0;
    int done;
    void *file;

    CALL(file = CreateFileA("D:\\HELLO.TXT", GENERIC_WRITE, 0, 0, CREATE_NEW,
                            FILE_ATTRIBUTE_NORMAL, 0));
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(done = WriteFile(file, text, sizeof(text), &moved, 0));
    CALL(CloseHandle(file));
    CALL(file = CreateFileA("D:\\HELLO.TXT", GENERIC_READ, 0, 0, OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL, 0));
    if (!done || file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    clear(back, sizeof(back));
    CALL(done = ReadFile(file, back, sizeof(back), &moved, 0));
    CALL(CloseHandle(file));

    return done && moved == sizeof(text) && app_bytes_equal(back, text, sizeof(text)) &&
           disk_call(DISK_CALL_INFORMATION, 'D', 0, 0, &information) == 0 &&
           is_information(&information, PARTITION_FIRST, PARTITION_SECTORS, TYPE_FAT32_LBA, 1);
}

static int kept_is(const char *value, unsigned long length)
{
    char kept[16];

    clear(kept, sizeof(kept));
    CALL(GetPrivateProfileStringA("kept", "key", "", kept, sizeof(kept), "D:\\KEPT.INI"));

    return app_bytes_equal(kept, value, length + 1);
}

/* While the drive has no volume, an INI file on it is kept in memory. */
static int check_ini_in_memory(void)
{
    int written;

    CALL(written = WritePrivateProfileStringA("kept", "key", "early", "D:\\KEPT.INI"));

    return written && kept_is("early", 5);
}

/* Once it has one, the same file goes there, though nothing else was asked of INI files between. */
static int check_ini_on_disk(void)
{
    int written;
    unsigned long attributes;

    CALL(written = WritePrivateProfileStringA("kept", "key", "late", "D:\\KEPT.INI"));
    CALL(WritePrivateProfileStringA(0, 0, 0, "D:\\KEPT.INI"));
    CALL(attributes = GetFileAttributesA("D:\\KEPT.INI"));

    return written && attributes != INVALID_FILE_ATTRIBUTES && kept_is("late", 4);
}

/* Another record: the partition it makes has parameters of its own, not the last volume's. */
static int check_again(void)
{
    unsigned long first = 2 * PARTITION_FIRST;
    unsigned long sectors = DISK_SECTORS - first;

    make_record(first, sectors);

    return volume_call(LOCK_VOLUME, 0, 0) && disk_call(DISK_CALL_WRITE, 'D', 0, 1, sector) == 0 &&
           volume_call(DEVICE_PARAMETERS, 0, (unsigned long) parameters) &&
           u32_at(parameters + 24) == first && u32_at(parameters + 28) == sectors &&
           volume_call(UNLOCK_VOLUME, 0, 0) && !is_fat32();
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    CALL(vwin32 = CreateFileA("\\\\.\\VWIN32", 0, 0, 0, 0, FILE_FLAG_DELETE_ON_CLOSE, 0));
    if (check_blank()) {
        checks |= APP_VWIN32_DISK_BLANK;
    }
    if (check_ini_in_memory()) {
        checks |= APP_VWIN32_DISK_INI_IN_MEMORY;
    }
    if (check_unlocked()) {
        checks |= APP_VWIN32_DISK_UNLOCKED;
    }
    if (check_whole()) {
        checks |= APP_VWIN32_DISK_WHOLE;
    }
    if (check_record()) {
        checks |= APP_VWIN32_DISK_RECORD;
    }
    if (check_parameters()) {
        checks |= APP_VWIN32_DISK_PARAMETERS;
    }
    if (check_formatted()) {
        checks |= APP_VWIN32_DISK_FORMATTED;
    }
    if (check_ini_on_disk()) {
        checks |= APP_VWIN32_DISK_INI_ON_DISK;
    }
    if (check_file()) {
        checks |= APP_VWIN32_DISK_FILE;
    }
    if (check_kept_shape()) {
        checks |= APP_VWIN32_DISK_KEPT_SHAPE;
    }
    if (check_again()) {
        checks |= APP_VWIN32_DISK_AGAIN;
    }
    CALL(CloseHandle(vwin32));
    if (stack_balanced) {
        checks |= APP_VWIN32_DISK_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
