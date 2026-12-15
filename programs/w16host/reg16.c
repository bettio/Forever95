/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KERNEL's registry calls, the twelve Windows 95's KRNL386 exports: ADVAPI32's
 * own, since 16-bit and 32-bit code share one registry. A 16-bit HKEY is a
 * DWORD, the value ADVAPI32 hands out; only Windows 3.1's HKEY_CLASSES_ROOT,
 * 1, is taken for the root it names. Each answers ADVAPI32's error code in
 * DX:AX. A string or buffer its segment does not hold answers
 * ERROR_INVALID_PARAMETER without the call, PROVISIONAL: no run has passed one.
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define HKEY16_CLASSES_ROOT 1U
#define REG16_BAD_ARGUMENT 87U

static HKEY key_at(W16Host *host, GuestRegs *regs, uint32_t at)
{
    uint32_t key = w16_arg32(host, regs, at);

    return key == HKEY16_CLASSES_ROOT ? HKEY_CLASSES_ROOT : (HKEY) (uintptr_t) key;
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
    w16_set_dx_ax(regs, bad ? REG16_BAD_ARGUMENT : (uint32_t) error);

    return CpuGoOn;
}

/* RegOpenKey and RegCreateKey (hKey, lpSubKey, phkResult): the key opened, or made. */
static cpu_next_t open_key(W16Host *host, GuestRegs *regs, bool create)
{
    bool bad = false;
    const char *name = string_at(host, w16_arg32(host, regs, 4), &bad);
    HKEY *out = bytes_at(host, w16_arg32(host, regs, 0), sizeof(HKEY), &bad);
    HKEY key = key_at(host, regs, 8);

    if (bad) {
        return answer(regs, true, 0);
    }

    return answer(regs, false,
                  create ? RegCreateKeyA(key, name, out) : RegOpenKeyA(key, name, out));
}

cpu_next_t k16_RegEnumKey(W16Host *host, GuestRegs *regs)
{
    bool bad = false;
    uint32_t room = w16_arg32(host, regs, 0);
    char *name = bytes_at(host, w16_arg32(host, regs, 4), room, &bad);

    return answer(regs, bad,
                  bad ? 0
                      : RegEnumKeyA(key_at(host, regs, 12), w16_arg32(host, regs, 8), name, room));
}

cpu_next_t k16_RegOpenKey(W16Host *host, GuestRegs *regs)
{
    return open_key(host, regs, false);
}

cpu_next_t k16_RegCreateKey(W16Host *host, GuestRegs *regs)
{
    return open_key(host, regs, true);
}

cpu_next_t k16_RegDeleteKey(W16Host *host, GuestRegs *regs)
{
    bool bad = false;
    const char *name = string_at(host, w16_arg32(host, regs, 0), &bad);

    return answer(regs, bad, bad ? 0 : RegDeleteKeyA(key_at(host, regs, 4), name));
}

cpu_next_t k16_RegCloseKey(W16Host *host, GuestRegs *regs)
{
    return answer(regs, false, RegCloseKey(key_at(host, regs, 0)));
}

/* RegSetValue(hKey, lpSubKey, dwType, lpData, cbData): a key's default string. */
cpu_next_t k16_RegSetValue(W16Host *host, GuestRegs *regs)
{
    bool bad = false;
    const char *name = string_at(host, w16_arg32(host, regs, 12), &bad);
    const char *data = string_at(host, w16_arg32(host, regs, 4), &bad);

    return answer(regs, bad,
                  bad ? 0
                      : RegSetValueA(key_at(host, regs, 16), name, w16_arg32(host, regs, 8), data,
                                     w16_arg32(host, regs, 0)));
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

/* RegQueryValue(hKey, lpSubKey, lpValue, lpcbValue): a key's default string. */
cpu_next_t k16_RegQueryValue(W16Host *host, GuestRegs *regs)
{
    bool bad = false;
    const char *name = string_at(host, w16_arg32(host, regs, 8), &bad);
    LONG *size = bytes_at(host, w16_arg32(host, regs, 0), sizeof(LONG), &bad);
    char *value =
        bytes_at(host, w16_arg32(host, regs, 4), size != NULL ? (uint32_t) *size : 0U, &bad);

    return answer(regs, bad, bad ? 0 : RegQueryValueA(key_at(host, regs, 12), name, value, size));
}

/* RegQueryValueEx(hKey, lpValueName, lpReserved, lpType, lpData, lpcbData). */
cpu_next_t k16_RegQueryValueEx(W16Host *host, GuestRegs *regs)
{
    bool bad = false;
    const char *name = string_at(host, w16_arg32(host, regs, 16), &bad);
    DWORD *reserved = bytes_at(host, w16_arg32(host, regs, 12), sizeof(DWORD), &bad);
    DWORD *type = bytes_at(host, w16_arg32(host, regs, 8), sizeof(DWORD), &bad);
    DWORD *size = bytes_at(host, w16_arg32(host, regs, 0), sizeof(DWORD), &bad);
    BYTE *data = bytes_at(host, w16_arg32(host, regs, 4), count_at(size), &bad);

    return answer(regs, bad,
                  bad ? 0
                      : RegQueryValueExA(key_at(host, regs, 20), name, reserved, type, data, size));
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
