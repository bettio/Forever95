/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KERNEL's temporary files. The names are 16-bit Windows' own: a tilde before
 * the prefix, which Win32's GetTempFileName leaves out, and with
 * TF_FORCEDRIVE only a drive before them. The folder is GetTempPath's. What
 * each call answers is as Windows 95 answered it (gui.w16_temp).
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define TEMP_PATH_SIZE 260U
/* The longest name past its folder: a tilde, a prefix, four digits, the extension, the NUL. */
#define TEMP_NAME_SIZE 13U
#define PREFIX_LENGTH 3U
#define TF_FORCEDRIVE 0x80U
/* The most numbers tried for a file that has to be new: all but 0. */
#define NUMBERS 0xFFFFU

/* GetTempDrive(chDriveLetter): the temporary folder's drive in AL, a colon in AH. */
cpu_next_t k16_GetTempDrive(W16Host *host, GuestRegs *regs)
{
    char folder[TEMP_PATH_SIZE] = "C:\\";

    (void) host;
    (void) GetTempPathA(sizeof(folder), folder);
    w16_set_ax(regs, (uint16_t) ((uint8_t) folder[0] | (uint32_t) ':' << 8));

    return CpuGoOn;
}

/* The name @p number makes, written at @p out: ~, the prefix, four digits and .TMP. */
static void write_name(char *out, const char *prefix, uint32_t number)
{
    static const char digits[] = "0123456789ABCDEF";
    static const char extension[] = ".TMP";
    uint32_t length = 0;

    out[length++] = '~';
    for (uint32_t at = 0; at < PREFIX_LENGTH && prefix[at] != '\0'; at++) {
        out[length++] = prefix[at];
    }
    for (uint32_t shift = 16; shift != 0; shift -= 4U) {
        out[length++] = digits[(number >> (shift - 4U)) & 0xFU];
    }
    for (uint32_t at = 0; at < sizeof(extension); at++) {
        out[length++] = extension[at];
    }
}

/*
 * GetTempFileName(bDriveLetter, lpPrefix, uUnique, lpTempFileName): the name
 * of @p uUnique, or with 0 a new file's, made; the number in it.
 */
cpu_next_t k16_GetTempFileName(W16Host *host, GuestRegs *regs)
{
    uint32_t out_far = w16_arg32(host, regs, 0);
    uint32_t number = w16_arg16(host, regs, 4);
    uint32_t prefix_far = w16_arg32(host, regs, 6);
    uint32_t drive = w16_arg16(host, regs, 10) & 0xFFU;
    char path[TEMP_PATH_SIZE + TEMP_NAME_SIZE];
    uint32_t length = 0;
    const char *prefix = prefix_far != 0 ? cpu_string_at(host->vm, (uint16_t) (prefix_far >> 16),
                                                         prefix_far & DOS_OFFSET_MASK, &length)
                                         : "";
    bool made = number != 0;

    w16_set_ax(regs, 0);
    if (prefix == NULL) {
        return CpuGoOn;
    }
    if ((drive & TF_FORCEDRIVE) != 0) {
        path[0] = (char) (drive & ~TF_FORCEDRIVE);
        path[1] = ':';
        length = 2;
    } else {
        length = GetTempPathA(TEMP_PATH_SIZE, path);
        if (length == 0 || length >= TEMP_PATH_SIZE) {
            return CpuGoOn;
        }
    }
    if (number == 0) {
        number = GetTickCount() & 0xFFFFU;
    }
    for (uint32_t tries = 0; tries < NUMBERS; tries++) {
        HANDLE file;

        number = number != 0 ? number : 1U;
        write_name(path + length, prefix, number);
        if (made) {
            break;
        }
        file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        made = file != INVALID_HANDLE_VALUE;
        if (made) {
            (void) CloseHandle(file);
            break;
        }
        if (GetLastError() != ERROR_FILE_EXISTS) {
            return CpuGoOn;
        }
        number = (number + 1U) & 0xFFFFU;
    }
    if (made && cpu_write(host->vm, (uint16_t) (out_far >> 16), out_far & DOS_OFFSET_MASK, path,
                          (uint32_t) lstrlenA(path) + 1U)) {
        w16_set_ax(regs, (uint16_t) number);
    }

    return CpuGoOn;
}
