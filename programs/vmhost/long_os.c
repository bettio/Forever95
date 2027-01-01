/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What the long-name calls ask of the system, over KERNEL32 (ADR-314).
 * Times go to DOS as local times, as FAT keeps them; D1LFN's FILETIMEs
 * were those local times too.
 */
#include "long_os.h"

#include "dos_os.h"

#include "win32.h"

/* GetDiskFreeSpaceA's ceiling, Windows 95's: 65,526 clusters of 64 sectors of 512 bytes. */
#define CAP_SECTORS 64U
#define CAP_BYTES_PER_SECTOR 512U
#define CAP_CLUSTERS 65526U
#define FAT32_NAME "FAT32"
/* FORMAT's FAT32 clusters past 2 GB, as powers of two: 4 KB up to 8 GB, then 8, 16 and 32 KB. */
#define CLUSTER_SHIFT_SMALLEST 12U
#define CLUSTER_SHIFT_LARGEST 15U

/* A FILETIME's 100-nanosecond units in one hundredth of a second. */
#define UNITS_PER_HUNDREDTH 100000U

static uint16_t last_error(void)
{
    return dos_os_error(GetLastError());
}

static void copy_text(char *to, uint32_t size, const char *from)
{
    uint32_t at = 0;

    while (at + 1U < size && from[at] != '\0') {
        to[at] = from[at];
        at++;
    }
    to[at] = '\0';
}

static void found_of(const WIN32_FIND_DATAA *data, DosLongFound *found_out)
{
    const FILETIME *times[3] = {&data->ftCreationTime, &data->ftLastAccessTime,
                                &data->ftLastWriteTime};

    found_out->attributes = data->dwFileAttributes;
    for (uint32_t which = 0; which < 3U; which++) {
        FILETIME local = *times[which];
        WORD date = 0;
        WORD time = 0;

        (void) FileTimeToLocalFileTime(times[which], &local);
        (void) FileTimeToDosDateTime(&local, &date, &time);
        found_out->file_times[which][0] = local.dwLowDateTime;
        found_out->file_times[which][1] = local.dwHighDateTime;
        found_out->dos_times[which] = ((uint32_t) date << 16) | time;
    }
    found_out->size = data->nFileSizeLow;
    copy_text(found_out->name, sizeof(found_out->name), data->cFileName);
    copy_text(found_out->short_name, sizeof(found_out->short_name), data->cAlternateFileName);
}

static bool find_first(void *context, const char *pattern, DosLongFound *found_out,
                       uint32_t *search_out, uint16_t *error_out)
{
    WIN32_FIND_DATAA data;
    char whole[DOS_OS_WHOLE_SIZE];
    HANDLE handle = FindFirstFileA(dos_os_whole(pattern, whole), &data);

    (void) context;
    if (handle == INVALID_HANDLE_VALUE) {
        *error_out = last_error();
        return false;
    }
    found_of(&data, found_out);
    *search_out = (uint32_t) handle;

    return true;
}

static bool find_next(void *context, uint32_t search, DosLongFound *found_out, uint16_t *error_out)
{
    WIN32_FIND_DATAA data;

    (void) context;
    if (!FindNextFileA((HANDLE) search, &data)) {
        *error_out = last_error();
        return false;
    }
    found_of(&data, found_out);

    return true;
}

static void find_close(void *context, uint32_t search)
{
    (void) context;
    FindClose((HANDLE) search);
}

/* @p later's 100-nanosecond units past @p earlier, which is at most two seconds before it. */
static uint32_t units_past(const FILETIME *later, const FILETIME *earlier)
{
    return later->dwLowDateTime - earlier->dwLowDateTime;
}

/* A local FILETIME as 7143h's stamp; a time never set reads as zeros. */
static bool stamp_of(const FILETIME *time, DosStamp *stamp)
{
    FILETIME local;
    FILETIME whole;
    WORD date = 0;
    WORD part = 0;

    stamp->date = 0;
    stamp->time = 0;
    stamp->hundredths = 0;
    if (time->dwLowDateTime == 0 && time->dwHighDateTime == 0) {
        return true;
    }
    if (!FileTimeToLocalFileTime(time, &local) || !FileTimeToDosDateTime(&local, &date, &part) ||
        !DosDateTimeToFileTime(date, part, &whole)) {
        return false;
    }
    stamp->date = date;
    stamp->time = part;
    stamp->hundredths = (uint16_t) (units_past(&local, &whole) / UNITS_PER_HUNDREDTH);

    return true;
}

/*
 * One of a file's times read or written, as 7143h does it on the
 * directory entry: a read opens nothing, and a write puts the last access
 * back with it, since a close would date it today otherwise (ADR-205). A
 * read-only file's times are written too, as 7143h wrote D1LFN's after it
 * had made the file read-only: the attribute is lifted for the write and
 * put back.
 */
static bool path_time(void *context, const char *path, uint8_t which, bool set, DosStamp *stamp,
                      uint16_t *error_out)
{
    WIN32_FIND_DATAA data;
    char whole[DOS_OS_WHOLE_SIZE];
    const FILETIME *times[3] = {&data.ftCreationTime, &data.ftLastAccessTime,
                                &data.ftLastWriteTime};
    FILETIME local;
    FILETIME given;
    FILETIME accessed;
    bool lifted = false;
    bool ok;

    (void) context;
    path = dos_os_whole(path, whole);

    HANDLE search = FindFirstFileA(path, &data);

    if (search == INVALID_HANDLE_VALUE) {
        *error_out = last_error();
        return false;
    }
    FindClose(search);
    if (!set) {
        if (!stamp_of(times[which], stamp)) {
            *error_out = DOS_ERROR_ACCESS_DENIED;
            return false;
        }
        return true;
    }
    if ((data.dwFileAttributes & FILE_ATTRIBUTE_READONLY) != 0) {
        lifted = SetFileAttributesA(path, data.dwFileAttributes & ~FILE_ATTRIBUTE_READONLY) != 0;
    }

    HANDLE file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    uint32_t units = (uint32_t) stamp->hundredths * UNITS_PER_HUNDREDTH;

    ok = file != INVALID_HANDLE_VALUE && DosDateTimeToFileTime(stamp->date, stamp->time, &local);
    if (ok && units != 0) {
        uint32_t low = local.dwLowDateTime + units;

        local.dwHighDateTime += low < local.dwLowDateTime ? 1U : 0U;
        local.dwLowDateTime = low;
    }
    ok = ok && LocalFileTimeToFileTime(&local, &given);
    accessed = which == DOS_LONG_ACCESSED ? given : data.ftLastAccessTime;
    ok = ok && SetFileTime(file, which == DOS_LONG_CREATED ? &given : 0, &accessed,
                           which == DOS_LONG_WRITTEN ? &given : 0);
    if (!ok) {
        *error_out = last_error();
    }
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    if (lifted) {
        (void) SetFileAttributesA(path, data.dwFileAttributes);
    }

    return ok;
}

/* The drive's root of a full path: "C:\" from "C:\...". */
static void root_of(const char *full, char *root)
{
    root[0] = full[0];
    root[1] = ':';
    root[2] = '\\';
    root[3] = '\0';
}

static bool path_allocated(void *context, const char *path, uint32_t *bytes_out,
                           uint16_t *error_out)
{
    char full[MAX_PATH];
    char whole[DOS_OS_WHOLE_SIZE];
    char root[4];
    char *part = 0;
    WIN32_FIND_DATAA data;
    DWORD sectors = 0;
    DWORD bytes = 0;
    DWORD free_clusters = 0;
    DWORD clusters = 0;
    HANDLE handle;

    (void) context;
    if (GetFullPathNameA(dos_os_whole(path, whole), sizeof(full), full, &part) == 0) {
        *error_out = last_error();
        return false;
    }
    handle = FindFirstFileA(full, &data);
    if (handle == INVALID_HANDLE_VALUE) {
        *error_out = last_error();
        return false;
    }
    FindClose(handle);
    root_of(full, root);
    if (!GetDiskFreeSpaceA(root, &sectors, &bytes, &free_clusters, &clusters) ||
        sectors * bytes == 0) {
        *error_out = last_error();
        return false;
    }

    uint32_t cluster = sectors * bytes;

    *bytes_out = (data.nFileSizeLow + cluster - 1U) / cluster * cluster;

    return true;
}

/* Each part of @p full after its root in its long form, as a search finds it. */
static bool long_form(const char *full, char *out, uint32_t size, uint16_t *error_out)
{
    char prefix[MAX_PATH];
    uint32_t at = 3;
    uint32_t length = 3;

    if (size < 4U) {
        *error_out = DOS_ERROR_PATH_NOT_FOUND;
        return false;
    }
    for (uint32_t i = 0; i < 3U; i++) {
        out[i] = full[i];
        prefix[i] = full[i];
    }
    while (full[at] != '\0') {
        uint32_t end = at;
        WIN32_FIND_DATAA data;
        HANDLE handle;

        while (full[end] != '\0' && full[end] != '\\') {
            end++;
        }
        if (end >= sizeof(prefix)) {
            *error_out = DOS_ERROR_PATH_NOT_FOUND;
            return false;
        }
        for (uint32_t i = at; i < end; i++) {
            prefix[i] = full[i];
        }
        prefix[end] = '\0';
        handle = FindFirstFileA(prefix, &data);
        if (handle == INVALID_HANDLE_VALUE) {
            *error_out = last_error();
            return false;
        }
        FindClose(handle);
        for (uint32_t i = 0; data.cFileName[i] != '\0'; i++) {
            if (length + 2U >= size) {
                *error_out = DOS_ERROR_PATH_NOT_FOUND;
                return false;
            }
            out[length++] = data.cFileName[i];
        }
        if (full[end] == '\\') {
            out[length++] = '\\';
            prefix[end] = '\\';
            end++;
        }
        at = end;
    }
    out[length] = '\0';

    return true;
}

/*
 * 7160h's forms. The full path keeps the last part as given and puts its
 * folders in capitals (D1LFN: C:\D1\DATA\LONG DIRECTORY NAME\A Long File
 * Name.txt), one '\\' between two names and no blank at its end (Q138ODD).
 */
static bool path_name(void *context, const char *path, dos_name_form_t form, char *out,
                      uint32_t size, uint16_t *error_out)
{
    char full[MAX_PATH];
    char whole[DOS_OS_WHOLE_SIZE];
    char *part = 0;
    uint32_t length = 3;
    uint32_t last = 0;

    (void) context;
    if (GetFullPathNameA(dos_os_whole(path, whole), sizeof(full), full, &part) == 0) {
        *error_out = last_error();
        return false;
    }
    switch (form) {
    case DosNameShort:
        if (GetShortPathNameA(full, out, size) == 0) {
            *error_out = last_error();
            return false;
        }
        return true;
    case DosNameLong:
        return long_form(full, out, size, error_out);
    default:
        break;
    }
    for (uint32_t at = 3; full[at] != '\0'; at++) {
        if (full[at] != '\\' || full[length - 1U] != '\\') {
            full[length++] = full[at];
        }
    }
    while (length > 3U && full[length - 1U] == ' ') {
        length--;
    }
    full[length] = '\0';
    for (uint32_t at = 0; full[at] != '\0'; at++) {
        if (full[at] == '\\') {
            last = at;
        }
    }
    for (uint32_t at = 0; at < last; at++) {
        if (full[at] >= 'a' && full[at] <= 'z') {
            full[at] = (char) (full[at] - 'a' + 'A');
        }
    }
    copy_text(out, size, full);

    return true;
}

static bool volume_name(void *context, const char *root, char *out, uint32_t size,
                        uint16_t *error_out)
{
    (void) context;
    if (!GetVolumeInformationA(root, 0, 0, 0, 0, 0, out, size)) {
        *error_out = DOS_ERROR_INVALID_DRIVE;
        return false;
    }

    return true;
}

static bool time_to_dos(void *context, const uint32_t file_time[2], uint16_t *date_out,
                        uint16_t *time_out, uint8_t *hundredths_out)
{
    FILETIME given = {file_time[0], file_time[1]};
    SYSTEMTIME split;
    WORD date = 0;
    WORD time = 0;

    (void) context;
    if (!FileTimeToDosDateTime(&given, &date, &time) || !FileTimeToSystemTime(&given, &split)) {
        return false;
    }
    *date_out = date;
    *time_out = time;
    *hundredths_out = (uint8_t) ((split.wSecond % 2U) * 100U + split.wMilliseconds / 10U);

    return true;
}

static bool time_from_dos(void *context, uint16_t date, uint16_t time, uint8_t hundredths,
                          uint32_t file_time_out[2])
{
    FILETIME made;
    uint32_t extra = hundredths * 100000UL;

    (void) context;
    if (!DosDateTimeToFileTime(date, time, &made)) {
        return false;
    }
    file_time_out[0] = made.dwLowDateTime + extra;
    file_time_out[1] = made.dwHighDateTime + (file_time_out[0] < extra ? 1U : 0U);

    return true;
}

bool long_os_volume_info(void *context, uint8_t drive, DosVolume *volume_out, uint16_t *error_out)
{
    char root[4] = {(char) ('A' + drive), ':', '\\', '\0'};
    DWORD serial = 0;

    (void) context;
    volume_out->label[0] = '\0';
    volume_out->file_system[0] = '\0';
    if (drive >= 26U ||
        !GetVolumeInformationA(root, volume_out->label, sizeof(volume_out->label), &serial, 0, 0,
                               volume_out->file_system, sizeof(volume_out->file_system))) {
        *error_out = DOS_ERROR_INVALID_DRIVE;
        return false;
    }
    volume_out->serial = serial;

    return true;
}

/* FORMAT's FAT32 cluster as a power of two, for a volume whose bytes' high word is @p high. */
static uint32_t format_shift(DWORD high)
{
    uint32_t shift = CLUSTER_SHIFT_SMALLEST;

    /* 8 GB is 2^33 bytes, a high word of 2; each doubling of the volume past it, of the cluster. */
    for (DWORD limit = 2; high >= limit && shift < CLUSTER_SHIFT_LARGEST; limit <<= 1) {
        shift++;
    }

    return shift;
}

static DWORD in_clusters(const ULARGE_INTEGER *bytes, uint32_t shift)
{
    return (bytes->HighPart << (32U - shift)) | (bytes->LowPart >> shift);
}

/*
 * A drive's space as the volume has it, as Windows 95's 7303h gave DIR on
 * D2's 4 GB FAT32 C: 4,096 bytes a cluster and its free bytes past 2 GB
 * (T12): GetDiskFreeSpaceA's where that is the volume's; where that call
 * gave its 2 GB ceiling, GetDiskFreeSpaceExA's bytes, in the cluster FORMAT
 * gives a FAT32 volume of the size (PROVISIONAL: no Win32 call names the
 * volume's own; our disks are made so).
 */
bool long_os_exact_space(void *context, uint8_t drive, DosSpace *space_out)
{
    char root[4] = {(char) ('A' + drive), ':', '\\', '\0'};
    char file_system[8];
    DWORD sectors = 0;
    DWORD bytes = 0;
    DWORD free_clusters = 0;
    DWORD clusters = 0;
    ULARGE_INTEGER available;
    ULARGE_INTEGER total;
    ULARGE_INTEGER free_bytes;

    (void) context;
    if (drive >= 26U || !GetDiskFreeSpaceA(root, &sectors, &bytes, &free_clusters, &clusters)) {
        return false;
    }
    space_out->sectors_per_cluster = sectors;
    space_out->bytes_per_sector = bytes;
    space_out->free_clusters = free_clusters;
    space_out->total_clusters = clusters;
    if (sectors != CAP_SECTORS || bytes != CAP_BYTES_PER_SECTOR || clusters != CAP_CLUSTERS ||
        !GetVolumeInformationA(root, 0, 0, 0, 0, 0, file_system, sizeof(file_system)) ||
        lstrcmpA(file_system, FAT32_NAME) != 0 ||
        !GetDiskFreeSpaceExA(root, &available, &total, &free_bytes)) {
        return true;
    }

    uint32_t shift = format_shift(total.HighPart);

    space_out->sectors_per_cluster = (1U << shift) / CAP_BYTES_PER_SECTOR;
    space_out->bytes_per_sector = CAP_BYTES_PER_SECTOR;
    space_out->total_clusters = in_clusters(&total, shift);
    space_out->free_clusters = in_clusters(&free_bytes, shift);

    return true;
}

static bool file_information(void *context, uint32_t file, uint32_t *information_out,
                             uint16_t *error_out)
{
    BY_HANDLE_FILE_INFORMATION of;
    const FILETIME *times[3] = {&of.ftCreationTime, &of.ftLastAccessTime, &of.ftLastWriteTime};
    uint32_t at = 0;

    (void) context;
    if (!GetFileInformationByHandle((HANDLE) file, &of)) {
        *error_out = last_error();
        return false;
    }
    information_out[at++] = of.dwFileAttributes;
    for (uint32_t which = 0; which < 3U; which++) {
        FILETIME local = *times[which];

        (void) FileTimeToLocalFileTime(times[which], &local);
        information_out[at++] = local.dwLowDateTime;
        information_out[at++] = local.dwHighDateTime;
    }
    information_out[at++] = of.dwVolumeSerialNumber;
    information_out[at++] = of.nFileSizeHigh;
    information_out[at++] = of.nFileSizeLow;
    information_out[at++] = of.nNumberOfLinks;
    information_out[at++] = of.nFileIndexHigh;
    information_out[at] = of.nFileIndexLow;

    return true;
}

const DosLongOs long_os = {
    .find_first = find_first,
    .find_next = find_next,
    .find_close = find_close,
    .path_time = path_time,
    .path_allocated = path_allocated,
    .path_name = path_name,
    .volume_name = volume_name,
    .time_to_dos = time_to_dos,
    .time_from_dos = time_from_dos,
    .file_information = file_information,
};
