/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * Setup's own disk work (programs/setup/disk.c, ADR-603) on C:, a disk with
 * nothing on it, by the program INIT runs as Setup's CD has it run. Two boots
 * of one disk:
 *   1. the disk is judged empty, made one volume and judged again; then the
 *      folder and the registry value Setup would leave are made, for INIT to
 *      keep with a drive it could not mount when it started;
 *   2. the volume and the value are there; other boot code goes on the disk,
 *      what it replaces kept aside; and with a system's file on it the disk is
 *      one Setup leaves alone.
 * With /kept the folder gets a registry of its own in boot 1, as one a person
 * has on a disk that would not mount at first: boot 2 finds that one's value.
 * The boot code is made here, each sector of one byte. The exit code is the
 * boot's number when all of it held, else 10 more than the number of the
 * check that did not.
 */

#include "disk.h"

#define DISK_SECTORS 131040UL
#define ASIDE "C:\\F95OLD"
#define KEY "Software\\Setup disk"
#define USER_REG "C:\\WINDOWS\\USER.REG"
#define OWN_REGISTRY                                                                               \
    "REGEDIT4\r\n\r\n[HKEY_USERS\\.Default\\Software\\Setup disk]\r\n\"made\"=\"before\"\r\n"
#define FAILED 10U
#define FAT16_ACTIVE 0x80U
/* INT 21h's 7305h through VWIN32, to read; and two fields of a FAT16's boot sector. */
#define VWIN32_DIOC_DOS_DRIVEINFO 6UL
#define FILE_FLAG_DELETE_ON_CLOSE 0x04000000UL
#define ABSOLUTE 0x7305UL
#define DRIVE_C 3UL
#define CARRY_FLAG 1UL
#define BOOT_RESERVED 14U
#define BOOT_FAT_SECTORS 22U

__declspec(dllimport) BOOL WINAPI DeviceIoControl(HANDLE hDevice, DWORD dwIoControlCode,
                                                  void *lpInBuffer, DWORD nInBufferSize,
                                                  void *lpOutBuffer, DWORD nOutBufferSize,
                                                  DWORD *lpBytesReturned, void *lpOverlapped);

typedef struct __attribute__((packed)) DiskIo
{
    DWORD first;
    WORD count;
    BYTE *buffer;
} DiskIo;

static SetupDisk disk;
static BYTE boot[SETUP_BOOT_SIZE];
static DWORD steps;

void mainCRTStartup(void);

static void check(UINT number, BOOL held)
{
    if (!held) {
        ExitProcess(FAILED + number);
    }
}

static void count_step(void *context)
{
    (*(DWORD *) context)++;
}

/*
 * Three sectors, each its own byte but for the boot sign, and in the two a
 * volume starts by the jump that a FAT driver knows a boot sector by.
 */
static void make_boot(BYTE first)
{
    static const BYTE jump[3] = {0xEB, 0x3C, 0x90};

    for (DWORD at = 0; at < SETUP_BOOT_SIZE; at++) {
        DWORD sector = at / SETUP_MBR_SECTOR;
        DWORD place = at % SETUP_MBR_SECTOR;

        boot[at] = sector > 0 && place < sizeof(jump) ? jump[place] : (BYTE) (first + sector);
    }
    for (DWORD at = SETUP_MBR_SECTOR; at <= SETUP_BOOT_SIZE; at += SETUP_MBR_SECTOR) {
        boot[at - 2] = 0x55;
        boot[at - 1] = 0xAA;
    }
}

static BOOL kept_sector(const char *path, DWORD at, BYTE wanted)
{
    BYTE sector[SETUP_MBR_SECTOR + 1];
    DWORD got = 0;
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, 0);
    BOOL read = file != INVALID_HANDLE_VALUE && ReadFile(file, sector, sizeof(sector), &got, 0);

    CloseHandle(file);

    return read && got == SETUP_MBR_SECTOR && sector[at] == wanted;
}

static BOOL read_sector(DWORD first, BYTE *sector)
{
    DiskIo io = {first, 1, sector};
    /* EBX, EDX, ECX, EAX, EDI, ESI and the flags. */
    DWORD registers[7] = {(DWORD) &io, DRIVE_C, 0xFFFF, ABSOLUTE, 0, 0, 0};
    DWORD returned;
    HANDLE vwin32 = CreateFileA("\\\\.\\VWIN32", 0, 0, 0, 0, FILE_FLAG_DELETE_ON_CLOSE, 0);
    BOOL read = DeviceIoControl(vwin32, VWIN32_DIOC_DOS_DRIVEINFO, registers, sizeof(registers),
                                registers, sizeof(registers), &returned, 0) &&
                (registers[6] & CARRY_FLAG) == 0;

    CloseHandle(vwin32);

    return read;
}

/*
 * Both FATs begin as an empty FAT16's. Only before a file is made: the FAT
 * driver writes the sector it changes to both, and so would mend the second.
 */
static BOOL both_fats(void)
{
    static const BYTE start[5] = {0xF8, 0xFF, 0xFF, 0xFF, 0x00};
    BYTE sector[SETUP_MBR_SECTOR];
    DWORD reserved;
    DWORD fat_sectors;

    if (!read_sector(0, sector)) {
        return FALSE;
    }
    reserved = sector[BOOT_RESERVED];
    fat_sectors = sector[BOOT_FAT_SECTORS] | (DWORD) sector[BOOT_FAT_SECTORS + 1] << 8;
    for (DWORD fat = 0; fat < 2; fat++) {
        if (!read_sector(reserved + fat * fat_sectors, sector)) {
            return FALSE;
        }
        for (DWORD at = 0; at < sizeof(start); at++) {
            if (sector[at] != start[at]) {
                return FALSE;
            }
        }
    }

    return TRUE;
}

static BOOL value_kept(const char *wanted)
{
    char value[16];
    DWORD size = sizeof(value);
    DWORD type;
    HKEY key;

    return RegOpenKeyA(HKEY_CURRENT_USER, KEY, &key) == ERROR_SUCCESS &&
           RegQueryValueExA(key, "made", 0, &type, (BYTE *) value, &size) == ERROR_SUCCESS &&
           lstrcmpiA(value, wanted) == 0;
}

static BOOL write_own_registry(void)
{
    DWORD written = 0;
    HANDLE file = CreateFileA(USER_REG, GENERIC_WRITE, 0, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, 0);

    return file != INVALID_HANDLE_VALUE &&
           WriteFile(file, OWN_REGISTRY, sizeof(OWN_REGISTRY) - 1, &written, 0) &&
           written == sizeof(OWN_REGISTRY) - 1 && CloseHandle(file);
}

/* Whether the command line ends in /kept. */
static BOOL own_registry(void)
{
    const char *line = GetCommandLineA();
    int length = lstrlenA(line);

    return length > 5 && lstrcmpiA(line + length - 5, "/kept") == 0;
}

static void first_boot(void)
{
    HKEY key;

    check(1, disk.sectors == DISK_SECTORS && disk.heads == 16 && disk.track_sectors == 63 &&
                 disk.free_kb == (DISK_SECTORS - SETUP_MBR_FIRST) / 2);
    make_boot(0x10);
    check(2, setup_disk_make(&disk, boot, count_step, &steps));
    check(3, steps == SETUP_DISK_STEPS && !disk.fat32 && both_fats());
    setup_disk_look(&disk);
    check(4, disk.target == SetupTargetVolume && disk.system == 0);
    /* 64 MB in clusters of 2 KB, all but the tables' room free. */
    check(5, disk.cluster_bytes == 2048 && disk.free_kb > 64000 && disk.free_kb < 64512);
    check(6, disk.record[0] == 0x10 && disk.record[446] == FAT16_ACTIVE &&
                 disk.record[450] == SETUP_MBR_FAT16_LBA);
    check(7, CreateDirectoryA("C:\\WINDOWS", 0) &&
                 RegCreateKeyA(HKEY_CURRENT_USER, KEY, &key) == ERROR_SUCCESS &&
                 RegSetValueExA(key, "made", 0, REG_SZ, (const BYTE *) "by Setup", 9) ==
                     ERROR_SUCCESS);
    check(8, !own_registry() || write_own_registry());
    ExitProcess(1);
}

static void second_boot(void)
{
    check(1,
          disk.target == SetupTargetVolume && value_kept(own_registry() ? "before" : "by Setup"));
    make_boot(0x20);
    check(2, CreateDirectoryA(ASIDE, 0) && setup_disk_start(&disk, boot, ASIDE));
    /* The record and the volume's sector as the first boot left them. */
    check(3, kept_sector(ASIDE "\\MBR.BIN", 0, 0x10) &&
                 kept_sector(ASIDE "\\BOOTSECT.BIN", 100, 0x11));
    setup_disk_look(&disk);
    check(4, disk.target == SetupTargetVolume && disk.record[0] == 0x20 &&
                 disk.record[450] == SETUP_MBR_FAT16_LBA);
    /* Again: the machine's own sectors are the ones kept first. */
    check(5, setup_disk_start(&disk, boot, ASIDE) && kept_sector(ASIDE "\\MBR.BIN", 0, 0x10) &&
                 kept_sector(ASIDE "\\BOOTSECT.BIN", 100, 0x11));
    check(6, CreateDirectoryA("C:\\NTLDR", 0));
    setup_disk_look(&disk);
    check(7, disk.target == SetupTargetSystem && lstrcmpiA(disk.system, "C:\\NTLDR") == 0);
    ExitProcess(2);
}

void mainCRTStartup(void)
{
    setup_disk_look(&disk);
    if (disk.target == SetupTargetEmpty) {
        first_boot();
    }
    second_boot();
}
