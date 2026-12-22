/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "disk.h"

#include "fat_volume.h"

/* Forever95's own call for the disk beneath the partitions (kernel/win32/user_startup.h). */
#define SYSCALL_DISK 0xF0B0UL
#define DISK_CALL_INFORMATION 0UL
#define DISK_CALL_READ 1UL
#define DISK_CALL_WRITE 2UL

#define VWIN32_DIOC_DOS_IOCTL 1UL
#define VWIN32_DIOC_DOS_DRIVEINFO 6UL
#define CARRY_FLAG 1UL
/* INT 21h's 7305h, a write by its low bit; and 440Dh's functions, the FAT32 category's. */
#define ABSOLUTE 0x7305UL
#define ABSOLUTE_READ 0UL
#define ABSOLUTE_WRITE 1UL
#define GENERIC_IOCTL 0x440DUL
#define LOCK_VOLUME 0x484AUL
#define UNLOCK_VOLUME 0x486AUL
#define DEVICE_PARAMETERS 0x4860UL
/* Level 0's second lock, for formatting. */
#define FORMATTING 4UL
#define NOTHING 0UL

#define DRIVE_C 3UL
#define SECTOR SETUP_VOLUME_SECTOR
#define CLEARED_AT_ONCE 64U
#define FAT16_CLUSTERS_LEAST 4085UL
/* What a new volume's clusters may be, at most: Windows 95's tables, up to 8 GB and past it. */
#define CLUSTER_USUAL 8192UL
#define CLUSTER_MOST 32768UL
#define SECTORS_8_GB 16777216UL
/* In a FAT32 boot sector: how many sectors come before the FATs, and which one is its copy. */
#define BOOT_RESERVED 14U
#define BOOT_BACKUP 50U

#define FILE_FLAG_DELETE_ON_CLOSE 0x04000000UL
#define VWIN32_NAME "\\\\.\\VWIN32"
#define ROOT "C:\\"

__declspec(dllimport) BOOL WINAPI DeviceIoControl(HANDLE hDevice, DWORD dwIoControlCode,
                                                  void *lpInBuffer, DWORD nInBufferSize,
                                                  void *lpOutBuffer, DWORD nOutBufferSize,
                                                  DWORD *lpBytesReturned, void *lpOverlapped);

/* DIOC_REGISTERS, as VWIN32.H has it. */
typedef struct DiocRegisters
{
    DWORD ebx;
    DWORD edx;
    DWORD ecx;
    DWORD eax;
    DWORD edi;
    DWORD esi;
    DWORD flags;
} DiocRegisters;

typedef struct __attribute__((packed)) DiskIo
{
    DWORD first;
    WORD count;
    const void *buffer;
} DiskIo;

/* What the disk's call answers, word by word. */
typedef struct DiskInformation
{
    DWORD sectors;
    DWORD partition_first;
    DWORD partition_sectors;
    DWORD partition_type;
    DWORD mounted;
    DWORD number;
    DWORD heads;
    DWORD track_sectors;
} DiskInformation;

/* The files a system starts from, in its volume's root folder, but for the last. */
static const char *const system_files[] = {
    "C:\\IO.SYS",     "C:\\MSDOS.SYS", "C:\\KERNEL.SYS", "C:\\IBMBIO.COM",
    "C:\\DRBIOS.SYS", "C:\\NTLDR",     "C:\\BOOTMGR",    "C:\\WINDOWS\\WIN.COM",
};

static HANDLE vwin32 = INVALID_HANDLE_VALUE;
static BYTE cleared[CLEARED_AT_ONCE * SECTOR];

static DWORD disk_call(DWORD operation, DWORD first, DWORD count, void *buffer)
{
    const DWORD request[5] = {operation, 'C', first, count, (DWORD) buffer};
    DWORD answer = SYSCALL_DISK;

    __asm__ __volatile__("int $0x30" : "+a"(answer) : "c"(request) : "edx", "memory");

    return answer;
}

static BOOL dos_call(DWORD code, DiocRegisters *registers)
{
    DWORD returned;

    if (vwin32 == INVALID_HANDLE_VALUE) {
        vwin32 = CreateFileA(VWIN32_NAME, 0, 0, 0, 0, FILE_FLAG_DELETE_ON_CLOSE, 0);
    }

    return DeviceIoControl(vwin32, code, registers, sizeof(*registers), registers,
                           sizeof(*registers), &returned, 0) &&
           (registers->flags & CARRY_FLAG) == 0;
}

/* INT 21h's 440Dh on C:, @p edx what the function takes there. */
static BOOL volume_call(DWORD function, DWORD edx)
{
    DiocRegisters registers = {DRIVE_C, edx, function, GENERIC_IOCTL, 0, 0, 0};

    return dos_call(VWIN32_DIOC_DOS_IOCTL, &registers);
}

static BOOL volume_sectors(DWORD way, DWORD first, DWORD count, const void *buffer)
{
    const DiskIo io = {first, (WORD) count, buffer};
    DiocRegisters registers = {(DWORD) &io, DRIVE_C, 0xFFFF, ABSOLUTE, 0, way, 0};

    return dos_call(VWIN32_DIOC_DOS_DRIVEINFO, &registers);
}

static BOOL write_volume(DWORD first, const void *sector)
{
    return volume_sectors(ABSOLUTE_WRITE, first, 1, sector);
}

static void look_at_volume(SetupDisk *disk, SetupTargetFacts *facts)
{
    DWORD cluster_sectors;
    DWORD sector_bytes;
    DWORD free_clusters;
    DWORD clusters;

    if (!GetDiskFreeSpaceA(ROOT, &cluster_sectors, &sector_bytes, &free_clusters, &clusters)) {
        facts->mounted = false;
        return;
    }
    facts->fat12 = clusters < FAT16_CLUSTERS_LEAST;
    disk->cluster_bytes = cluster_sectors * sector_bytes;
    disk->free_kb = free_clusters * (disk->cluster_bytes / 512) / 2;
    for (DWORD i = 0; i < sizeof(system_files) / sizeof(system_files[0]); i++) {
        if (GetFileAttributesA(system_files[i]) != INVALID_FILE_ATTRIBUTES) {
            disk->system = system_files[i];
            facts->system = true;
            return;
        }
    }
}

void setup_disk_look(SetupDisk *disk)
{
    DiskInformation information;
    SetupTargetFacts facts = {0, disk->record, false, 0, false, false};

    disk->system = 0;
    disk->fat32 = FALSE;
    for (DWORD i = 0; i < SETUP_MBR_SECTOR; i++) {
        disk->record[i] = 0;
    }
    if (disk_call(DISK_CALL_INFORMATION, 0, 0, &information) == 0) {
        facts.sectors = information.sectors;
        facts.mounted = information.mounted != 0;
        facts.volume_first = information.partition_first;
        disk->heads = information.heads;
        disk->track_sectors = information.track_sectors;
        /* The first sector is a volume's own on a disk with no partition, and no use here. */
        if (disk_call(DISK_CALL_READ, 0, 1, disk->record) != 0 &&
            (!facts.mounted || facts.volume_first != 0)) {
            facts.sectors = 0;
        }
    }
    disk->sectors = facts.sectors;
    if (facts.mounted) {
        look_at_volume(disk, &facts);
    }
    disk->target = setup_target_judge(&facts);
    if (disk->target == SetupTargetEmpty) {
        disk->free_kb = (disk->sectors - SETUP_MBR_FIRST) / 2;
        disk->cluster_bytes = disk->sectors <= SECTORS_8_GB ? CLUSTER_USUAL : CLUSTER_MOST;
    }
}

/* A volume's serial number, of the moment it is made at, as DOS's FORMAT takes it. */
static DWORD serial_now(void)
{
    SYSTEMTIME now;

    GetLocalTime(&now);

    return (DWORD) (WORD) ((now.wMonth << 8 | now.wDay) + (now.wSecond << 8) +
                           now.wMilliseconds / 10)
               << 16 |
           (WORD) ((now.wHour << 8 | now.wMinute) + now.wYear);
}

/* The new volume's first sectors, the boot sector last: until then there is no volume. */
static BOOL write_new_volume(const BYTE *parameters, const SetupVolume *volume, const BYTE *boot,
                             setup_disk_tell_t tell, void *context)
{
    BYTE sector[SECTOR];
    DWORD told = 0;

    for (DWORD first = 0; first < volume->cleared; first += CLEARED_AT_ONCE) {
        DWORD count = volume->cleared - first;

        for (; told < SETUP_DISK_STEPS && told * volume->cleared <= first * SETUP_DISK_STEPS;
             told++) {
            tell(context);
        }
        if (!volume_sectors(ABSOLUTE_WRITE, first,
                            count < CLEARED_AT_ONCE ? count : CLEARED_AT_ONCE, cleared)) {
            return FALSE;
        }
    }
    for (; told < SETUP_DISK_STEPS; told++) {
        tell(context);
    }
    setup_volume_fat(volume, sector);
    if (!write_volume(volume->reserved, sector) ||
        !write_volume(volume->reserved + volume->fat_sectors, sector)) {
        return FALSE;
    }
    if (volume->fat32) {
        setup_volume_info(volume, sector);
        if (!write_volume(SETUP_VOLUME_INFO, sector) ||
            !write_volume(SETUP_VOLUME_BACKUP + SETUP_VOLUME_INFO, sector)) {
            return FALSE;
        }
    }
    setup_volume_boot(parameters,
                      boot + (volume->fat32 ? SETUP_BOOT_FAT32 : SETUP_BOOT_FAT16) * SECTOR,
                      serial_now(), sector);

    return (!volume->fat32 || write_volume(SETUP_VOLUME_BACKUP, sector)) && write_volume(0, sector);
}

BOOL setup_disk_make(SetupDisk *disk, const BYTE *boot, setup_disk_tell_t tell, void *context)
{
    const SetupMbrGeometry geometry = {disk->heads, disk->track_sectors};
    BYTE parameters[SETUP_VOLUME_PARAMETERS] = {0};
    SetupVolume volume;
    BOOL made = FALSE;

    if (!setup_mbr_make(disk->record, boot + SETUP_BOOT_RECORD * SECTOR,
                        serial_now() ^ GetTickCount(), disk->sectors,
                        setup_target_type(disk->sectors), geometry) ||
        !volume_call(LOCK_VOLUME, NOTHING)) {
        return FALSE;
    }
    if (disk_call(DISK_CALL_WRITE, 0, 1, disk->record) == 0 &&
        volume_call(DEVICE_PARAMETERS, (DWORD) parameters) &&
        setup_volume_read(parameters, &volume) && volume_call(LOCK_VOLUME, FORMATTING)) {
        made = write_new_volume(parameters, &volume, boot, tell, context);
        disk->fat32 = volume.fat32;
        made = volume_call(UNLOCK_VOLUME, NOTHING) && made;
    }
    /* The last lock gone, the drive has the volume just made. */
    made = volume_call(UNLOCK_VOLUME, NOTHING) && made;

    return made && GetFileAttributesA(ROOT) != INVALID_FILE_ATTRIBUTES;
}

static BOOL keep_sector(const char *folder, const char *name, const BYTE *sector)
{
    char path[MAX_PATH];
    HANDLE file;
    DWORD written = 0;
    BOOL kept;

    if (lstrlenA(folder) + lstrlenA(name) >= MAX_PATH) {
        return FALSE;
    }
    lstrcpyA(path, folder);
    lstrcatA(path, name);
    if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) {
        /* The first one kept is the machine's own. */
        return TRUE;
    }
    file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, 0);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    kept = WriteFile(file, sector, SECTOR, &written, 0) && written == SECTOR;

    return CloseHandle(file) && kept;
}

BOOL setup_disk_start(SetupDisk *disk, const BYTE *boot, const char *aside)
{
    BYTE old[SECTOR];
    BYTE sector[SECTOR];
    DWORD reserved;
    DWORD backup;
    BOOL written;

    if (!volume_sectors(ABSOLUTE_READ, 0, 1, old) ||
        !keep_sector(aside, "\\MBR.BIN", disk->record) ||
        !keep_sector(aside, "\\BOOTSECT.BIN", old)) {
        return FALSE;
    }
    disk->fat32 = setup_volume_boot_over(old, boot + SETUP_BOOT_FAT32 * SECTOR, true, sector);
    if (!disk->fat32 &&
        !setup_volume_boot_over(old, boot + SETUP_BOOT_FAT16 * SECTOR, false, sector)) {
        return FALSE;
    }
    reserved = old[BOOT_RESERVED] | (DWORD) old[BOOT_RESERVED + 1] << 8;
    backup = disk->fat32 ? old[BOOT_BACKUP] | (DWORD) old[BOOT_BACKUP + 1] << 8 : 0;
    setup_mbr_start(disk->record, boot + SETUP_BOOT_RECORD * SECTOR);
    if (!volume_call(LOCK_VOLUME, NOTHING)) {
        return FALSE;
    }
    written = (backup == 0 || backup >= reserved || write_volume(backup, sector)) &&
              write_volume(0, sector) && disk_call(DISK_CALL_WRITE, 0, 1, disk->record) == 0;

    return volume_call(UNLOCK_VOLUME, NOTHING) && written;
}
