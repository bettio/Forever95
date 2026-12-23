/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The registry through ADVAPI32, with no screen: Q42SYS's registry phase and
 * Q58REG's defaults, refusals and multiple values, each answered as Windows
 * 95 answered it. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef void *HKEY;

typedef struct
{
    const char *ve_valuename;
    unsigned long ve_valuelen;
    unsigned long ve_valueptr;
    unsigned long ve_type;
} VALENT;

__declspec(dllimport) long __stdcall RegCreateKeyExA(HKEY hKey, const char *lpSubKey,
                                                     unsigned long Reserved, const char *lpClass,
                                                     unsigned long dwOptions,
                                                     unsigned long samDesired,
                                                     void *lpSecurityAttributes, HKEY *phkResult,
                                                     unsigned long *lpdwDisposition);
__declspec(dllimport) long __stdcall RegCreateKeyA(HKEY hKey, const char *lpSubKey,
                                                   HKEY *phkResult);
__declspec(dllimport) long __stdcall RegOpenKeyA(HKEY hKey, const char *lpSubKey, HKEY *phkResult);
__declspec(dllimport) long __stdcall RegOpenKeyExA(HKEY hKey, const char *lpSubKey,
                                                   unsigned long ulOptions,
                                                   unsigned long samDesired, HKEY *phkResult);
__declspec(dllimport) long __stdcall RegCloseKey(HKEY hKey);
__declspec(dllimport) long __stdcall RegDeleteKeyA(HKEY hKey, const char *lpSubKey);
__declspec(dllimport) long __stdcall RegDeleteValueA(HKEY hKey, const char *lpValueName);
__declspec(dllimport) long __stdcall RegSetValueExA(HKEY hKey, const char *lpValueName,
                                                    unsigned long Reserved, unsigned long dwType,
                                                    const void *lpData, unsigned long cbData);
__declspec(dllimport) long __stdcall RegSetValueA(HKEY hKey, const char *lpSubKey,
                                                  unsigned long dwType, const char *lpData,
                                                  unsigned long cbData);
__declspec(dllimport) long __stdcall RegQueryValueExA(HKEY hKey, const char *lpValueName,
                                                      unsigned long *lpReserved,
                                                      unsigned long *lpType, void *lpData,
                                                      unsigned long *lpcbData);
__declspec(dllimport) long __stdcall RegQueryValueA(HKEY hKey, const char *lpSubKey,
                                                    char *lpValue, long *lpcbValue);
__declspec(dllimport) long __stdcall RegQueryInfoKeyA(
    HKEY hKey, char *lpClass, unsigned long *lpcClass, unsigned long *lpReserved,
    unsigned long *lpcSubKeys, unsigned long *lpcMaxSubKeyLen, unsigned long *lpcMaxClassLen,
    unsigned long *lpcValues, unsigned long *lpcMaxValueNameLen, unsigned long *lpcMaxValueLen,
    unsigned long *lpcbSecurityDescriptor, void *lpftLastWriteTime);
__declspec(dllimport) long __stdcall RegEnumKeyA(HKEY hKey, unsigned long dwIndex, char *lpName,
                                                 unsigned long cchName);
__declspec(dllimport) long __stdcall RegEnumValueA(HKEY hKey, unsigned long dwIndex,
                                                   char *lpValueName,
                                                   unsigned long *lpcValueName,
                                                   unsigned long *lpReserved,
                                                   unsigned long *lpType, void *lpData,
                                                   unsigned long *lpcbData);
__declspec(dllimport) long __stdcall RegFlushKey(HKEY hKey);
__declspec(dllimport) long __stdcall RegNotifyChangeKeyValue(HKEY hKey, int bWatchSubtree,
                                                             unsigned long dwNotifyFilter,
                                                             void *hEvent, int fAsynchronous);
__declspec(dllimport) long __stdcall RegQueryMultipleValuesA(HKEY hKey, VALENT *val_list,
                                                             unsigned long num_vals,
                                                             char *lpValueBuf,
                                                             unsigned long *ldwTotsize);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define HKEY_CLASSES_ROOT ((HKEY) 0x80000000UL)
#define HKEY_CURRENT_USER ((HKEY) 0x80000001UL)
#define HKEY_LOCAL_MACHINE ((HKEY) 0x80000002UL)
#define HKEY_USERS ((HKEY) 0x80000003UL)
#define REG_SZ 1UL
#define REG_BINARY 3UL
#define REG_DWORD 4UL
#define REG_DWORD_BIG_ENDIAN 5UL
#define REG_MULTI_SZ 7UL
#define KEY_ALL_ACCESS 0xF003FUL
#define KEY_READ 0x20019UL
#define KEY_NAME "Software\\W95T\\C1REG"
#define KEPT 0xF00DUL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static HKEY key;

/* Q42SYS create, create2, create_sub, open_missing, openex, close, close_again. */
static int keys_right(void)
{
    HKEY again = 0;
    HKEY sub = 0;
    HKEY deeper = 0;
    HKEY opened = 0;
    unsigned long disposition = 0;
    unsigned long second = 0;
    long made;
    long remade;
    int right;

    CALL(made = RegCreateKeyExA(HKEY_CURRENT_USER, KEY_NAME, 0, "", 0, KEY_ALL_ACCESS, 0, &key,
                                &disposition));
    CALL(remade = RegCreateKeyExA(HKEY_CURRENT_USER, KEY_NAME, 0, "", 0, KEY_ALL_ACCESS, 0,
                                  &again, &second));
    right = made == 0 && disposition == 1 && remade == 0 && second == 2 && again == key &&
            RegCloseKey(again) == 0;
    right = right && RegCreateKeyA(key, "sub", &sub) == 0 &&
            RegCreateKeyA(sub, "deeper", &deeper) == 0 && RegCloseKey(deeper) == 0 &&
            RegCloseKey(sub) == 0;
    right = right && RegOpenKeyA(HKEY_CURRENT_USER, KEY_NAME "\\nope", &opened) == 2;
    return right;
}

/* Q42SYS set_* and query: strings keep their terminator, sizes and 234, a missing value's type. */
static int values_right(void)
{
    static const unsigned char binary[5] = {1, 2, 3, 4, 5};
    unsigned long dword = 0x12345678UL;
    unsigned char buffer[16];
    unsigned long type;
    unsigned long size;
    long queried;
    long old_size = sizeof(buffer);
    int right;

    right = RegSetValueExA(key, "sz", 0, REG_SZ, "hello", 6) == 0 &&
            RegSetValueExA(key, "dw", 0, REG_DWORD, &dword, 4) == 0 &&
            RegSetValueExA(key, "bin", 0, REG_BINARY, binary, 5) == 0 &&
            RegSetValueExA(key, "", 0, REG_SZ, "default", 8) == 0 &&
            RegSetValueExA(key, "nonul", 0, REG_SZ, "abc", 3) == 0 &&
            RegSetValueA(key, "sub", REG_SZ, "subdefault", 10) == 0;

    size = 0;
    CALL(queried = RegQueryValueExA(key, "sz", 0, &type, 0, &size));
    right = right && queried == 0 && type == REG_SZ && size == 6;
    size = 3;
    CALL(queried = RegQueryValueExA(key, "sz", 0, &type, buffer, &size));
    right = right && queried == 234 && size == 6;
    size = sizeof(buffer);
    right = right && RegQueryValueExA(key, "nonul", 0, &type, buffer, &size) == 0 && size == 4 &&
            app_bytes_equal(buffer, "abc", 4);
    type = 0xFFFF;
    size = 16;
    CALL(queried = RegQueryValueExA(key, "missing", 0, &type, buffer, &size));
    right = right && queried == 2 && type == 0 && size == 16;
    CALL(queried = RegQueryValueA(key, "sub", (char *) buffer, &old_size));
    right = right && queried == 0 && old_size == 11 && app_bytes_equal(buffer, "subdefault", 11);
    right = right && RegSetValueA(key, "sub", REG_BINARY, "x", 1) == 87;

    return right;
}

/* Q42SYS info, enumkey and enumvalue. */
static int listing_right(void)
{
    unsigned long subkeys = 0;
    unsigned long longest_subkey = 0;
    unsigned long values = 0;
    unsigned long longest_name = 0;
    unsigned long longest_data = 0;
    char name[40];
    unsigned long name_size = sizeof(name);
    unsigned long type = 0xFFFF;
    unsigned char data[64];
    unsigned long data_size = sizeof(data);
    int right;

    right = RegQueryInfoKeyA(key, 0, 0, 0, &subkeys, &longest_subkey, 0, &values, &longest_name,
                             &longest_data, 0, 0) == 0 &&
            subkeys == 1 && longest_subkey == 4 && values == 5 && longest_name == 5 &&
            longest_data == 8;
    right = right && RegEnumKeyA(key, 0, name, sizeof(name)) == 0 &&
            app_bytes_equal(name, "sub", 4) && RegEnumKeyA(key, 1, name, sizeof(name)) == 259;
    right = right && RegEnumValueA(key, 3, name, &name_size, 0, &type, data, &data_size) == 0 &&
            name_size == 0 && type == REG_SZ && data_size == 8;

    name_size = sizeof(name);
    type = 0xFFFF;
    data_size = sizeof(data);
    right = right && RegEnumValueA(key, 5, name, &name_size, 0, &type, data, &data_size) == 259 &&
            name_size == sizeof(name) && type == 0xFFFF && data_size == sizeof(data);

    return right;
}

/* Q42SYS close_bad, query_bad and the closes after openex; Q58REG close_null, notify. */
static int refusals_right(void)
{
    HKEY opened = 0;
    long bad;
    unsigned long bad_error;
    int right;

    SetLastError(KEPT);
    CALL(bad = RegCloseKey((HKEY) 0x00012345UL));
    bad_error = GetLastError();
    right = bad == 1114 && bad_error == 1157;
    right = right && RegCloseKey(0) == 1010 && RegFlushKey(0) == 1010 &&
            RegFlushKey(HKEY_CURRENT_USER) == 0;

    SetLastError(KEPT);
    right = right && RegNotifyChangeKeyValue(key, 1, 1, 0, 1) == 120 && GetLastError() == 120;

    /* One more open of the key, two closes: the second takes the first open's count too. */
    right = right && RegOpenKeyExA(HKEY_CURRENT_USER, KEY_NAME, 0, KEY_READ, &opened) == 0 &&
            opened == key && RegCloseKey(opened) == 0 && RegCloseKey(opened) == 0;
    right = right && RegDeleteValueA(key, "sz") == 1010 && RegCloseKey(key) == 1010;

    return right;
}

/* Q42SYS desktop, smooth, sounds; Q58REG txt, hku_q58 and the roots opened with no subkey. */
/* A folder that Windows 95 names under CurrentVersion, with its NUL. */
static int folder_right(HKEY version, const char *name, const char *folder, unsigned long bytes)
{
    char text[40];
    unsigned long size = sizeof(text);
    unsigned long type = 0;

    return RegQueryValueExA(version, name, 0, &type, (unsigned char *) text, &size) == 0 &&
           type == REG_SZ && size == bytes && app_bytes_equal(text, folder, bytes);
}

/* The folders installers ask for, as a fresh Windows 95 names them. */
static int folders_right(void)
{
    HKEY version = 0;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\Microsoft\\Windows\\CurrentVersion", 0,
                      KEY_READ, &version) != 0) {
        return 0;
    }

    int right = folder_right(version, "ProgramFilesDir", "C:\\Program Files", 17) &&
                folder_right(version, "CommonFilesDir", "C:\\Program Files\\Common Files", 30) &&
                folder_right(version, "MediaPath", "C:\\WINDOWS\\media", 17) &&
                folder_right(version, "SystemRoot", "C:\\WINDOWS", 11);

    return RegCloseKey(version) == 0 && right;
}

static int defaults_right(void)
{
    HKEY desktop = 0;
    HKEY user = 0;
    HKEY users = 0;
    HKEY sounds = 0;
    unsigned long type = 0xFFFF;
    unsigned long size = 0;
    char text[16];
    long text_size = sizeof(text);
    int right;

    right = RegOpenKeyExA(HKEY_CURRENT_USER, "Control Panel\\Desktop", 0, KEY_READ, &desktop) == 0 &&
            RegQueryValueExA(desktop, "SmoothScroll", 0, &type, 0, &size) == 2 && type == 0 &&
            RegCloseKey(desktop) == 0;
    right = right &&
            RegOpenKeyA(HKEY_CURRENT_USER, "AppEvents\\Schemes\\Apps\\.Default", &sounds) == 0 &&
            RegCloseKey(sounds) == 0;
    right = right && RegQueryValueA(HKEY_CLASSES_ROOT, ".txt", text, &text_size) == 0 &&
            text_size == 8 && app_bytes_equal(text, "txtfile", 8);
    right = right && RegOpenKeyA(HKEY_CURRENT_USER, 0, &user) == 0 &&
            RegOpenKeyA(HKEY_USERS, ".Default", &users) == 0 && users == user &&
            (unsigned long) user >= 0x80000100UL && RegCloseKey(user) == 0 &&
            RegCloseKey(users) == 0;

    return right && folders_right();
}

/* Q58REG multi, rounds 0 to 2. */
static int multiple_right(void)
{
    static const unsigned char big_endian[4] = {0x12, 0x34, 0x56, 0x78};
    static const unsigned char multi[6] = {'a', 0, 'b', 'c', 0, 0};
    HKEY values = 0;
    VALENT list[2];
    char buffer[64];
    unsigned long total;
    long answer;
    int right;

    right = RegCreateKeyA(HKEY_CURRENT_USER, KEY_NAME "\\m", &values) == 0 &&
            RegSetValueExA(values, "be", 0, REG_DWORD_BIG_ENDIAN, big_endian, 4) == 0 &&
            RegSetValueExA(values, "multi", 0, REG_MULTI_SZ, multi, 6) == 0;

    list[0].ve_valuename = "be";
    list[1].ve_valuename = "multi";
    list[0].ve_valueptr = 0x1111;
    list[1].ve_valueptr = 0x1111;
    total = 4;
    CALL(answer = RegQueryMultipleValuesA(values, list, 2, buffer, &total));
    right = right && answer == 234 && total == 10 && list[0].ve_valuelen == 4 &&
            list[0].ve_type == REG_DWORD_BIG_ENDIAN && list[1].ve_valuelen == 6 &&
            list[0].ve_valueptr == 0x1111;

    total = sizeof(buffer);
    CALL(answer = RegQueryMultipleValuesA(values, list, 2, buffer, &total));
    right = right && answer == 0 && total == 10 && list[0].ve_valueptr == (unsigned long) buffer &&
            list[1].ve_valueptr == (unsigned long) (buffer + 4) &&
            app_bytes_equal(buffer, big_endian, 4) && app_bytes_equal(buffer + 4, multi, 6);

    list[1].ve_valuename = "missing";
    list[1].ve_valuelen = 0x1111;
    total = sizeof(buffer);
    CALL(answer = RegQueryMultipleValuesA(values, list, 2, buffer, &total));
    right = right && answer == 2 && total == sizeof(buffer) && list[1].ve_valuelen == 0x1111;

    return right && RegCloseKey(values) == 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (keys_right()) {
        checks |= APP_REGISTRY_KEYS;
    }
    if (values_right()) {
        checks |= APP_REGISTRY_VALUES;
    }
    if (listing_right()) {
        checks |= APP_REGISTRY_LISTING;
    }
    if (refusals_right()) {
        checks |= APP_REGISTRY_REFUSALS;
    }
    if (defaults_right()) {
        checks |= APP_REGISTRY_DEFAULTS;
    }
    if (multiple_right()) {
        checks |= APP_REGISTRY_MULTIPLE;
    }
    if (RegDeleteKeyA(HKEY_CURRENT_USER, KEY_NAME) == 0 &&
        RegOpenKeyA(HKEY_CURRENT_USER, KEY_NAME, &key) == 2) {
        checks |= APP_REGISTRY_DELETED;
    }
    if (stack_balanced) {
        checks |= APP_REGISTRY_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
