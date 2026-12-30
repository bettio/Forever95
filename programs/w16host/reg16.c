/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The registry for 16-bit code, over ADVAPI32's, since both widths share one:
 * KERNEL's twelve calls, as Windows 95's KRNL386 has them, and SHELL's seven,
 * as Windows 3.1 had them. A 16-bit HKEY is a DWORD, the value ADVAPI32 hands
 * out; to SHELL's calls 1 is the root HKEY_CLASSES_ROOT, as in Windows 3.1.
 * Each answers an error in DX:AX, in its module's own numbers (gui.w16_shreg,
 * run.w16_cell). A string or buffer its segment does not hold answers
 * ERROR_INVALID_PARAMETER without the call, PROVISIONAL: no run has passed one.
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define SHELL_CLASSES_ROOT 1U
#define REG16_BAD_ARGUMENT 87U

/* ADVAPI32's errors that are told in other numbers, and KERNEL's for the two it renames. */
#define REG16_ACCESS_DENIED 5U
#define REG16_BAD_HANDLE 6U
#define REG16_NO_MEMORY 8U
#define REG16_NO_MORE_ITEMS 259U
#define REG16_BAD_DATABASE 1009U
#define REG16_BAD_KEY 1010U
#define REG16_CANNOT_OPEN 1011U
#define REG16_CANNOT_READ 1012U
#define REG16_CANNOT_WRITE 1013U
#define REG16_KEY_DELETED 1018U
/* ADVAPI32's for a number that is no key's, which 16-bit code is told as REG16_BAD_KEY. */
#define REG16_NO_KEY 1114U

/* Whose call it is, and in whose numbers it tells an error. */
typedef enum
{
    ByKernel,
    ByShell
} caller_t;

/* Windows 3.1's errors, SHELL's still. */
typedef enum
{
    ShellBadDatabase = 1,
    ShellBadKey,
    ShellCannotOpen,
    ShellCannotRead,
    ShellCannotWrite,
    ShellNoMemory,
    ShellBadArgument,
    ShellAccessDenied
} shell_error_t;

static HKEY key_at(W16Host *host, GuestRegs *regs, uint32_t at)
{
    return (HKEY) (uintptr_t) w16_arg32(host, regs, at);
}

/* The key a call of @p caller's names. */
static HKEY key_of(W16Host *host, GuestRegs *regs, uint32_t at, caller_t caller)
{
    HKEY key = key_at(host, regs, at);

    return caller == ByShell && (uint32_t) (uintptr_t) key == SHELL_CLASSES_ROOT ? HKEY_CLASSES_ROOT
                                                                                 : key;
}

/* SHELL's number for ADVAPI32's @p error; those no run met are by their names (PROVISIONAL). */
static uint32_t shell_error(uint32_t error)
{
    switch (error) {
    case ERROR_SUCCESS:
        return ERROR_SUCCESS;
    case ERROR_FILE_NOT_FOUND:
    case REG16_BAD_HANDLE:
    case REG16_BAD_KEY:
    case REG16_KEY_DELETED:
    case REG16_NO_KEY:
    case REG16_NO_MORE_ITEMS:
        return ShellBadKey;
    case ERROR_MORE_DATA:
    case REG16_NO_MEMORY:
        return ShellNoMemory;
    case REG16_ACCESS_DENIED:
        return ShellAccessDenied;
    case REG16_BAD_DATABASE:
        return ShellBadDatabase;
    case REG16_CANNOT_OPEN:
        return ShellCannotOpen;
    case REG16_CANNOT_READ:
        return ShellCannotRead;
    case REG16_CANNOT_WRITE:
        return ShellCannotWrite;
    default:
        return ShellBadArgument;
    }
}

/* The string a far pointer names, NULL for a null one; @p bad set when its segment lacks it. */
static const char *string_at(W16Host *host, uint32_t far, bool *bad)
{
    uint32_t length = 0;
    const char *text;

    if (far == 0) {
        return NULL;
    }
    text = cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length);
    if (text == NULL) {
        *bad = true;
    }

    return text;
}

/* @p size bytes a far pointer names, NULL for a null one; @p bad set when its segment lacks them.
 */
static void *bytes_at(W16Host *host, uint32_t far, uint32_t size, bool *bad)
{
    void *at;

    if (far == 0) {
        return NULL;
    }
    at = cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, size, true);
    if (at == NULL) {
        *bad = true;
    }

    return at;
}

/* The DWORD a far pointer names, read; 0 for a null one. */
static uint32_t count_at(const DWORD *count)
{
    return count != NULL ? *count : 0U;
}

static cpu_next_t answer(GuestRegs *regs, bool bad, LONG error)
{
    if (error == (LONG) REG16_NO_KEY) {
        error = (LONG) REG16_BAD_KEY;
    }
    w16_set_dx_ax(regs, bad ? REG16_BAD_ARGUMENT : (uint32_t) error);

    return CpuGoOn;
}

/* The end of a call on a key: a key that is not there cannot be opened, says KERNEL. */
static cpu_next_t answer_key(GuestRegs *regs, bool bad, LONG error, caller_t caller)
{
    if (caller == ByShell) {
        w16_set_dx_ax(regs, bad ? ShellBadArgument : shell_error((uint32_t) error));
        return CpuGoOn;
    }

    return answer(regs, bad, error == ERROR_FILE_NOT_FOUND ? (LONG) REG16_CANNOT_OPEN : error);
}

/* RegOpenKey and RegCreateKey (hKey, lpSubKey, phkResult): the key opened, or made. */
static cpu_next_t open_key(W16Host *host, GuestRegs *regs, bool create, caller_t caller)
{
    bool bad = false;
    const char *name = string_at(host, w16_arg32(host, regs, 4), &bad);
    HKEY *out = bytes_at(host, w16_arg32(host, regs, 0), sizeof(HKEY), &bad);
    HKEY key = key_of(host, regs, 8, caller);
    LONG error = 0;

    if (!bad) {
        error = create ? RegCreateKeyA(key, name, out) : RegOpenKeyA(key, name, out);
    }

    return answer_key(regs, bad, error, caller);
}

/* RegEnumKey(hKey, iSubkey, lpszName, cchName). */
static cpu_next_t enum_key(W16Host *host, GuestRegs *regs, caller_t caller)
{
    bool bad = false;
    uint32_t room = w16_arg32(host, regs, 0);
    char *name = bytes_at(host, w16_arg32(host, regs, 4), room, &bad);

    return answer_key(
        regs, bad,
        bad ? 0 : RegEnumKeyA(key_of(host, regs, 12, caller), w16_arg32(host, regs, 8), name, room),
        caller);
}

/* RegDeleteKey(hKey, lpSubKey). */
static cpu_next_t delete_key(W16Host *host, GuestRegs *regs, caller_t caller)
{
    bool bad = false;
    const char *name = string_at(host, w16_arg32(host, regs, 0), &bad);

    return answer_key(regs, bad, bad ? 0 : RegDeleteKeyA(key_of(host, regs, 4, caller), name),
                      caller);
}

/* RegSetValue(hKey, lpSubKey, dwType, lpData, cbData): a key's default string. */
static cpu_next_t set_value(W16Host *host, GuestRegs *regs, caller_t caller)
{
    bool bad = false;
    const char *name = string_at(host, w16_arg32(host, regs, 12), &bad);
    const char *data = string_at(host, w16_arg32(host, regs, 4), &bad);

    return answer_key(regs, bad,
                      bad ? 0
                          : RegSetValueA(key_of(host, regs, 16, caller), name,
                                         w16_arg32(host, regs, 8), data, w16_arg32(host, regs, 0)),
                      caller);
}

/* A default string that @p room bytes do not hold, cut to them, as SHELL gives it. */
static LONG cut_value(HKEY key, const char *name, char *value, uint32_t room)
{
    LONG whole = 0;
    LONG error = RegQueryValueA(key, name, NULL, &whole);
    char *text = error == ERROR_SUCCESS ? HeapAlloc(GetProcessHeap(), 0, (DWORD) whole) : NULL;

    if (text != NULL) {
        error = RegQueryValueA(key, name, text, &whole);
        for (uint32_t at = 0; error == ERROR_SUCCESS && at < room; at++) {
            value[at] = at + 1U < room ? text[at] : '\0';
        }
        (void) HeapFree(GetProcessHeap(), 0, text);
    }

    return error;
}

/* RegQueryValue(hKey, lpSubKey, lpValue, lpcbValue): a key's default string. */
static cpu_next_t query_value(W16Host *host, GuestRegs *regs, caller_t caller)
{
    bool bad = false;
    const char *name = string_at(host, w16_arg32(host, regs, 8), &bad);
    LONG *size = bytes_at(host, w16_arg32(host, regs, 0), sizeof(LONG), &bad);
    uint32_t room = size != NULL ? (uint32_t) *size : 0U;
    char *value = bytes_at(host, w16_arg32(host, regs, 4), room, &bad);
    HKEY key = key_of(host, regs, 12, caller);
    LONG error = bad ? 0 : RegQueryValueA(key, name, value, size);

    if (caller == ByShell && error == ERROR_MORE_DATA && value != NULL && room != 0) {
        error = cut_value(key, name, value, room);
        *size = (LONG) room;
    }

    return answer_key(regs, bad, error, caller);
}

static cpu_next_t close_key(W16Host *host, GuestRegs *regs, caller_t caller)
{
    return answer_key(regs, false, RegCloseKey(key_of(host, regs, 0, caller)), caller);
}

cpu_next_t k16_RegEnumKey(W16Host *host, GuestRegs *regs)
{
    return enum_key(host, regs, ByKernel);
}

cpu_next_t k16_RegOpenKey(W16Host *host, GuestRegs *regs)
{
    return open_key(host, regs, false, ByKernel);
}

cpu_next_t k16_RegCreateKey(W16Host *host, GuestRegs *regs)
{
    return open_key(host, regs, true, ByKernel);
}

cpu_next_t k16_RegDeleteKey(W16Host *host, GuestRegs *regs)
{
    return delete_key(host, regs, ByKernel);
}

cpu_next_t k16_RegCloseKey(W16Host *host, GuestRegs *regs)
{
    return close_key(host, regs, ByKernel);
}

cpu_next_t k16_RegSetValue(W16Host *host, GuestRegs *regs)
{
    return set_value(host, regs, ByKernel);
}

cpu_next_t k16_RegQueryValue(W16Host *host, GuestRegs *regs)
{
    return query_value(host, regs, ByKernel);
}

cpu_next_t sh16_RegEnumKey(W16Host *host, GuestRegs *regs)
{
    return enum_key(host, regs, ByShell);
}

cpu_next_t sh16_RegOpenKey(W16Host *host, GuestRegs *regs)
{
    return open_key(host, regs, false, ByShell);
}

cpu_next_t sh16_RegCreateKey(W16Host *host, GuestRegs *regs)
{
    return open_key(host, regs, true, ByShell);
}

cpu_next_t sh16_RegDeleteKey(W16Host *host, GuestRegs *regs)
{
    return delete_key(host, regs, ByShell);
}

cpu_next_t sh16_RegCloseKey(W16Host *host, GuestRegs *regs)
{
    return close_key(host, regs, ByShell);
}

cpu_next_t sh16_RegSetValue(W16Host *host, GuestRegs *regs)
{
    return set_value(host, regs, ByShell);
}

cpu_next_t sh16_RegQueryValue(W16Host *host, GuestRegs *regs)
{
    return query_value(host, regs, ByShell);
}

cpu_next_t k16_RegDeleteValue(W16Host *host, GuestRegs *regs)
{
    bool bad = false;
    const char *name = string_at(host, w16_arg32(host, regs, 0), &bad);

    return answer(regs, bad, bad ? 0 : RegDeleteValueA(key_at(host, regs, 4), name));
}

/*
 * RegEnumValue(hKey, iValue, lpValueName, lpcbValueName, lpReserved, lpType,
 * lpData, lpcbData).
 */
cpu_next_t k16_RegEnumValue(W16Host *host, GuestRegs *regs)
{
    bool bad = false;
    DWORD *name_size = bytes_at(host, w16_arg32(host, regs, 16), sizeof(DWORD), &bad);
    DWORD *data_size = bytes_at(host, w16_arg32(host, regs, 0), sizeof(DWORD), &bad);
    char *name = bytes_at(host, w16_arg32(host, regs, 20), count_at(name_size), &bad);
    DWORD *reserved = bytes_at(host, w16_arg32(host, regs, 12), sizeof(DWORD), &bad);
    DWORD *type = bytes_at(host, w16_arg32(host, regs, 8), sizeof(DWORD), &bad);
    BYTE *data = bytes_at(host, w16_arg32(host, regs, 4), count_at(data_size), &bad);

    return answer(regs, bad,
                  bad ? 0
                      : RegEnumValueA(key_at(host, regs, 28), w16_arg32(host, regs, 24), name,
                                      name_size, reserved, type, data, data_size));
}

/* RegQueryValueEx(hKey, lpValueName, lpReserved, lpType, lpData, lpcbData): one that is not there
 * cannot be read, says KERNEL. */
cpu_next_t k16_RegQueryValueEx(W16Host *host, GuestRegs *regs)
{
    bool bad = false;
    const char *name = string_at(host, w16_arg32(host, regs, 16), &bad);
    DWORD *reserved = bytes_at(host, w16_arg32(host, regs, 12), sizeof(DWORD), &bad);
    DWORD *type = bytes_at(host, w16_arg32(host, regs, 8), sizeof(DWORD), &bad);
    DWORD *size = bytes_at(host, w16_arg32(host, regs, 0), sizeof(DWORD), &bad);
    BYTE *data = bytes_at(host, w16_arg32(host, regs, 4), count_at(size), &bad);
    LONG error =
        bad ? 0 : RegQueryValueExA(key_at(host, regs, 20), name, reserved, type, data, size);

    return answer(regs, bad, error == ERROR_FILE_NOT_FOUND ? (LONG) REG16_CANNOT_READ : error);
}

/* RegSetValueEx(hKey, lpValueName, Reserved, dwType, lpData, cbData). */
cpu_next_t k16_RegSetValueEx(W16Host *host, GuestRegs *regs)
{
    bool bad = false;
    uint32_t size = w16_arg32(host, regs, 0);
    const char *name = string_at(host, w16_arg32(host, regs, 16), &bad);
    const BYTE *data = bytes_at(host, w16_arg32(host, regs, 4), size, &bad);

    return answer(regs, bad,
                  bad ? 0
                      : RegSetValueExA(key_at(host, regs, 20), name, w16_arg32(host, regs, 12),
                                       w16_arg32(host, regs, 8), data, size));
}

cpu_next_t k16_RegFlushKey(W16Host *host, GuestRegs *regs)
{
    return answer(regs, false, RegFlushKey(key_at(host, regs, 0)));
}
