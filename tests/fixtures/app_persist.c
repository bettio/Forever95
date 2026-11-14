/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What a program changes outlives the boot (ADR-192, ADR-194), as init's
 * shell, booted twice on one IDE disk. The first boot, finding no
 * HKEY_LOCAL_MACHINE\SOFTWARE\Persist, makes it with a value of every kind
 * REGEDIT4 writes differently, a subkey and a value under HKEY_CURRENT_USER;
 * deletes the defaults' txtfile class and the default value of .txt; writes
 * WIN.INI and flushes it, and writes C:\PERSIST.INI without a flush; and
 * exits 10, leaving init to save the registry and C:\PERSIST.INI as the
 * machine shuts down. The second boot finds all of it, and exits 0, else 20
 * and the number of the check that did not hold.
 */

#include "app_support.h"

#define HKEY_CLASSES_ROOT ((void *) 0x80000000UL)
#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define HKEY_LOCAL_MACHINE ((void *) 0x80000002UL)
#define REG_NONE 0UL
#define REG_SZ 1UL
#define REG_EXPAND_SZ 2UL
#define REG_BINARY 3UL
#define REG_DWORD 4UL
#define REG_MULTI_SZ 7UL
#define ERROR_FILE_NOT_FOUND 2L
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL

__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *);
__declspec(dllimport) unsigned long __stdcall GetProfileStringA(const char *, const char *,
                                                                const char *, char *,
                                                                unsigned long);
__declspec(dllimport) int __stdcall WriteProfileStringA(const char *, const char *, const char *);
__declspec(dllimport) unsigned long __stdcall GetPrivateProfileStringA(const char *, const char *,
                                                                       const char *, char *,
                                                                       unsigned long,
                                                                       const char *);
__declspec(dllimport) int __stdcall WritePrivateProfileStringA(const char *, const char *,
                                                               const char *, const char *);
__declspec(dllimport) long __stdcall RegCreateKeyA(void *, const char *, void **);
__declspec(dllimport) long __stdcall RegOpenKeyA(void *, const char *, void **);
__declspec(dllimport) long __stdcall RegSetValueExA(void *, const char *, unsigned long,
                                                    unsigned long, const void *, unsigned long);
__declspec(dllimport) long __stdcall RegQueryValueExA(void *, const char *, unsigned long *,
                                                      unsigned long *, void *, unsigned long *);
__declspec(dllimport) long __stdcall RegDeleteKeyA(void *, const char *);
__declspec(dllimport) long __stdcall RegDeleteValueA(void *, const char *);
__declspec(dllimport) long __stdcall RegCloseKey(void *);

/* Each value the first boot sets under SOFTWARE\Persist, and the second reads back. */
typedef struct
{
    const char *name;
    unsigned long type;
    const char *data;
    unsigned long length;
} Value;

static const Value values[] = {
    {"", REG_SZ, "the default", 12},
    {"text", REG_SZ, "say \"hi\" to C:\\", 16},
    {"empty", REG_SZ, "", 1},
    {"lines", REG_SZ, "one\r\ntwo", 9},
    {"path", REG_EXPAND_SZ, "%windir%\\x", 11},
    {"list", REG_MULTI_SZ, "one\0two\0", 9},
    {"bytes", REG_BINARY, "\0\377\r\n", 4},
    {"number", REG_DWORD, "\x78\x56\x34\x12", 4},
    {"short", REG_DWORD, "\x01\x02", 2},
    {"nothing", REG_NONE, "", 0},
};

#define VALUE_COUNT (sizeof(values) / sizeof(values[0]))

static unsigned char seen[256];
static unsigned char other[256];

static unsigned long first_boot(void)
{
    static const unsigned char one[4] = {1, 0, 0, 0};
    void *kept = 0;
    void *deeper = 0;
    void *mine = 0;
    void *txt = 0;
    unsigned long i;

    if (RegCreateKeyA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Persist", &kept) != 0) {
        return 1;
    }
    for (i = 0; i < VALUE_COUNT; i++) {
        if (RegSetValueExA(kept, values[i].name, 0, values[i].type, values[i].data,
                           values[i].length) != 0) {
            return 2;
        }
    }
    if (RegCreateKeyA(kept, "Deeper\\Still", &deeper) != 0 ||
        RegSetValueExA(deeper, "n", 0, REG_DWORD, one, 4) != 0) {
        return 3;
    }
    if (RegCreateKeyA(HKEY_CURRENT_USER, "Persist", &mine) != 0 ||
        RegSetValueExA(mine, "user", 0, REG_DWORD, one, 4) != 0) {
        return 4;
    }
    if (RegDeleteKeyA(HKEY_CLASSES_ROOT, "txtfile") != 0 ||
        RegOpenKeyA(HKEY_CLASSES_ROOT, ".txt", &txt) != 0 || RegDeleteValueA(txt, "") != 0) {
        return 5;
    }
    RegCloseKey(txt);
    RegCloseKey(mine);
    RegCloseKey(deeper);
    RegCloseKey(kept);
    if (!WriteProfileStringA("Persist", "win", "kept")) {
        return 6;
    }
    /* The flush, which answers FALSE whatever it did. */
    WriteProfileStringA(0, 0, 0);
    if (!WritePrivateProfileStringA("section", "key", "not flushed", "C:\\PERSIST.INI")) {
        return 7;
    }

    return 10;
}

/* A value read back is @p value's type and bytes. */
static int value_is(void *key, const Value *value)
{
    unsigned long type = 0xFFFFFFFFUL;
    unsigned long size = sizeof(seen);

    return RegQueryValueExA(key, value->name, 0, &type, seen, &size) == 0 &&
           type == value->type && size == value->length &&
           app_bytes_equal(seen, value->data, value->length);
}

/* Two keys answer alike for their default values: the answer, the type and the data. */
static int same_default(void *one, void *two)
{
    unsigned long one_type = 0xFFFFFFFFUL;
    unsigned long two_type = 0xFFFFFFFFUL;
    unsigned long one_size = sizeof(seen);
    unsigned long two_size = sizeof(other);
    long one_answer = RegQueryValueExA(one, "", 0, &one_type, seen, &one_size);
    long two_answer = RegQueryValueExA(two, "", 0, &two_type, other, &two_size);

    return one_answer == two_answer && one_type == two_type && one_size == two_size &&
           (one_answer != 0 || app_bytes_equal(seen, other, one_size));
}

static int gone(void *root, const char *path)
{
    void *key = 0;

    return RegOpenKeyA(root, path, &key) == ERROR_FILE_NOT_FOUND;
}

static unsigned long second_boot(void *kept)
{
    static const Value deeper_value = {"n", REG_DWORD, "\x01\0\0\0", 4};
    static const Value user_value = {"user", REG_DWORD, "\x01\0\0\0", 4};
    char text[32];
    void *key = 0;
    void *never = 0;
    unsigned long i;

    for (i = 0; i < VALUE_COUNT; i++) {
        if (!value_is(kept, &values[i])) {
            return 21;
        }
    }
    if (RegOpenKeyA(kept, "Deeper\\Still", &key) != 0 || !value_is(key, &deeper_value)) {
        return 22;
    }
    RegCloseKey(key);
    if (RegOpenKeyA(HKEY_CURRENT_USER, "Persist", &key) != 0 || !value_is(key, &user_value)) {
        return 23;
    }
    RegCloseKey(key);
    if (!gone(HKEY_CLASSES_ROOT, "txtfile")) {
        return 24;
    }
    /* .txt stays, its default value answering as that of a key that never had one. */
    if (RegOpenKeyA(HKEY_CLASSES_ROOT, ".txt", &key) != 0 ||
        RegOpenKeyA(kept, "Deeper", &never) != 0 || !same_default(key, never)) {
        return 25;
    }
    RegCloseKey(never);
    RegCloseKey(key);
    if (GetProfileStringA("Persist", "win", "lost", text, sizeof(text)) != 4 ||
        !app_text_equal(text, "kept")) {
        return 26;
    }
    if (GetPrivateProfileStringA("section", "key", "lost", text, sizeof(text),
                                 "C:\\PERSIST.INI") != 11 ||
        !app_text_equal(text, "not flushed")) {
        return 27;
    }
    if (GetFileAttributesA("C:\\WINDOWS\\SYSTEM.REG") == INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesA("C:\\WINDOWS\\USER.REG") == INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesA("C:\\WINDOWS\\SYSTEM.NEW") != INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesA("C:\\WINDOWS\\USER.NEW") != INVALID_FILE_ATTRIBUTES) {
        return 28;
    }

    return 0;
}

void mainCRTStartup(void)
{
    void *kept = 0;

    if (RegOpenKeyA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Persist", &kept) == 0) {
        ExitProcess(second_boot(kept));
    }
    ExitProcess(first_boot());
}
