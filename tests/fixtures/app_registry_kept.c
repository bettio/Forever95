/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The registry kept on C: (ADR-192), as init's shell, one boot each:
 *   /s  sets values under HKEY_LOCAL_MACHINE and HKEY_CURRENT_USER and
 *       deletes the defaults' txtfile class, asks RegFlushKey for a write,
 *       and waits until C:\WINDOWS\SYSTEM.REG and USER.REG say exactly that
 *       (5 s at most); then deletes SYSTEM.REG and sets a value again as it
 *       was, which changes no text: init writes nothing, so it stays gone;
 *   /l  finds what the disk's SYSTEM.REG and USER.REG said made: a key and
 *       its value under each root, and txtfile gone; and both files as the
 *       disk was made, written in 1996, as nothing has changed the registry
 *       since they were read, in this boot or one before it;
 *   /b  finds the defaults standing beside a SYSTEM.REG that was not
 *       REGEDIT4, kept aside as SYSTEM.BAD;
 *   /n  finds what a SYSTEM.NEW left without its SYSTEM.REG said made, and
 *       the .NEW put in the .REG's place;
 *   /d  as /l, from D:\FOREVER95, where a person's own D: keeps the registry
 *       (ADR-418).
 * Its exit code is 0 when all held, else the number of the check that did not.
 */

#include "app_support.h"

#define HKEY_CLASSES_ROOT ((void *) 0x80000000UL)
#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define HKEY_LOCAL_MACHINE ((void *) 0x80000002UL)
#define REG_SZ 1UL
#define REG_BINARY 3UL
#define REG_DWORD 4UL
#define GENERIC_READ 0x80000000UL
#define FILE_SHARE_READ 0x1UL
#define FILE_SHARE_WRITE 0x2UL
#define OPEN_EXISTING 3UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define ERROR_FILE_NOT_FOUND 2L

__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long);
__declspec(dllimport) void *__stdcall CreateFileA(const char *, unsigned long, unsigned long, void *,
                                                 unsigned long, unsigned long, void *);
__declspec(dllimport) int __stdcall ReadFile(void *, void *, unsigned long, unsigned long *, void *);
__declspec(dllimport) int __stdcall CloseHandle(void *);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *);
__declspec(dllimport) int __stdcall DeleteFileA(const char *);
__declspec(dllimport) int __stdcall GetFileTime(void *, void *, void *, void *);
__declspec(dllimport) int __stdcall FileTimeToDosDateTime(const void *, unsigned short *,
                                                          unsigned short *);
__declspec(dllimport) long __stdcall RegCreateKeyA(void *, const char *, void **);
__declspec(dllimport) long __stdcall RegOpenKeyA(void *, const char *, void **);
__declspec(dllimport) long __stdcall RegSetValueExA(void *, const char *, unsigned long,
                                                    unsigned long, const void *, unsigned long);
__declspec(dllimport) long __stdcall RegQueryValueExA(void *, const char *, unsigned long *,
                                                      unsigned long *, void *, unsigned long *);
__declspec(dllimport) long __stdcall RegDeleteKeyA(void *, const char *);
__declspec(dllimport) long __stdcall RegFlushKey(void *);
__declspec(dllimport) long __stdcall RegCloseKey(void *);

#define SYSTEM_TEXT                                                                                \
    "REGEDIT4\r\n\r\n"                                                                             \
    "[-HKEY_LOCAL_MACHINE\\SOFTWARE\\Classes\\txtfile]\r\n\r\n"                                    \
    "[HKEY_LOCAL_MACHINE\\SOFTWARE\\Kept]\r\n"                                                     \
    "\"s\"=\"say \\\"hi\\\"\"\r\n"                                                                 \
    "\"n\"=dword:00000007\r\n"                                                                     \
    "\"b\"=hex:01,02\r\n\r\n"
#define USER_TEXT                                                                                  \
    "REGEDIT4\r\n\r\n"                                                                             \
    "[HKEY_USERS\\.Default\\Kept]\r\n"                                                             \
    "\"v\"=dword:00000001\r\n\r\n"

static char seen[4096];

/* The command line's last character, which names the part this run plays. */
static char part(void)
{
    const char *line = GetCommandLineA();
    unsigned long length = app_strlen(line);

    return length > 0 ? line[length - 1] : '\0';
}

/* A file's bytes are exactly @p text. */
static int file_is(const char *path, const char *text)
{
    unsigned long got = 0;
    unsigned long length = app_strlen(text);
    void *file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    int read;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    read = ReadFile(file, seen, sizeof(seen), &got, 0);
    CloseHandle(file);

    return read && got == length && app_bytes_equal(seen, text, length);
}

static int exists(const char *path)
{
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}

/* A file was last written when the disk was made, in 1996: nothing has written it since. */
static int as_made(const char *path)
{
    unsigned long written[2] = {0, 0};
    unsigned short date = 0;
    unsigned short time = 0;
    void *file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    int got;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    got = GetFileTime(file, 0, 0, written);
    CloseHandle(file);

    return got && FileTimeToDosDateTime(written, &date, &time) && (date >> 9) == 1996 - 1980;
}

static unsigned long saves(void)
{
    static const unsigned char binary[2] = {1, 2};
    unsigned long seven = 7;
    unsigned long one = 1;
    void *kept = 0;
    void *mine = 0;

    if (RegCreateKeyA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Kept", &kept) != 0 ||
        RegSetValueExA(kept, "s", 0, REG_SZ, "say \"hi\"", 9) != 0 ||
        RegSetValueExA(kept, "n", 0, REG_DWORD, &seven, 4) != 0 ||
        RegSetValueExA(kept, "b", 0, REG_BINARY, binary, 2) != 0) {
        return 1;
    }
    if (RegCreateKeyA(HKEY_CURRENT_USER, "Kept", &mine) != 0 ||
        RegSetValueExA(mine, "v", 0, REG_DWORD, &one, 4) != 0) {
        return 2;
    }
    if (RegDeleteKeyA(HKEY_CLASSES_ROOT, "txtfile") != 0 || RegFlushKey(kept) != 0) {
        return 3;
    }
    RegCloseKey(mine);
    for (int tries = 0;; tries++) {
        if (file_is("C:\\WINDOWS\\SYSTEM.REG", SYSTEM_TEXT) &&
            file_is("C:\\WINDOWS\\USER.REG", USER_TEXT)) {
            break;
        }
        if (tries == 50) {
            return 4;
        }
        Sleep(100);
    }
    if (exists("C:\\WINDOWS\\SYSTEM.NEW")) {
        return 5;
    }
    if (!DeleteFileA("C:\\WINDOWS\\SYSTEM.REG") ||
        RegSetValueExA(kept, "n", 0, REG_DWORD, &seven, 4) != 0 || RegFlushKey(kept) != 0) {
        return 6;
    }
    RegCloseKey(kept);
    /* Longer than the keeper's quiet time, should it wake before the flush. */
    Sleep(3000);

    return exists("C:\\WINDOWS\\SYSTEM.REG") ? 7 : 0;
}

/* A value read back is @p expected, @p length bytes. */
static int value_is(void *root, const char *path, const char *name, const void *expected,
                    unsigned long length)
{
    void *key = 0;
    unsigned long type = 0;
    unsigned long size = sizeof(seen);
    long answer;

    if (RegOpenKeyA(root, path, &key) != 0) {
        return 0;
    }
    answer = RegQueryValueExA(key, name, 0, &type, seen, &size);
    RegCloseKey(key);

    return answer == 0 && size == length && app_bytes_equal(seen, expected, length);
}

static int gone(void *root, const char *path)
{
    void *key = 0;

    return RegOpenKeyA(root, path, &key) == ERROR_FILE_NOT_FOUND;
}

static unsigned long loads(const char *system_reg, const char *user_reg)
{
    static const unsigned char answer[4] = {42, 0, 0, 0};

    if (!value_is(HKEY_LOCAL_MACHINE, "SOFTWARE\\Loaded", "v", "from the disk", 14)) {
        return 1;
    }
    if (!value_is(HKEY_CURRENT_USER, "Loaded", "n", answer, 4)) {
        return 2;
    }
    if (!gone(HKEY_CLASSES_ROOT, "txtfile")) {
        return 3;
    }

    return as_made(system_reg) && as_made(user_reg) ? 0 : 4;
}

static unsigned long recovers(void)
{
    if (!value_is(HKEY_LOCAL_MACHINE, "SOFTWARE\\Loaded", "v", "from the disk", 14)) {
        return 1;
    }
    if (!gone(HKEY_CLASSES_ROOT, "txtfile")) {
        return 2;
    }

    return exists("C:\\WINDOWS\\SYSTEM.REG") && !exists("C:\\WINDOWS\\SYSTEM.NEW") ? 0 : 3;
}

static unsigned long refuses(void)
{
    if (!value_is(HKEY_CLASSES_ROOT, "txtfile", "", "Text Document", 14)) {
        return 1;
    }
    if (!exists("C:\\WINDOWS\\SYSTEM.BAD") || exists("C:\\WINDOWS\\SYSTEM.REG")) {
        return 2;
    }

    return gone(HKEY_LOCAL_MACHINE, "SOFTWARE\\Broken") ? 0 : 3;
}

void mainCRTStartup(void)
{
    switch (part()) {
    case 's':
        ExitProcess(saves());
    case 'l':
        ExitProcess(loads("C:\\WINDOWS\\SYSTEM.REG", "C:\\WINDOWS\\USER.REG"));
    case 'd':
        ExitProcess(loads("D:\\FOREVER95\\SYSTEM.REG", "D:\\FOREVER95\\USER.REG"));
    case 'b':
        ExitProcess(refuses());
    case 'n':
        ExitProcess(recovers());
    default:
        ExitProcess(9);
    }
}
