/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "advapi32.h"

#include "libk.h"
#include "process.h"
#include "registry.h"
#include "thread.h"
#include "user_access.h"

/*
 * ADVAPI32's registry calls: what a program hands in is copied into the
 * registry's scratch room, answered by the machine's registry, and copied back
 * out (ADR-065). Every answer is the registry's code, as Q42SYS and Q58REG saw
 * Windows 95 give it, with the last error left alone but for a handle that is
 * no key's, which leaves 1157 (Q42SYS close_bad). A pointer the program cannot
 * use is answered with ERROR_NOACCESS (PROVISIONAL: on Windows 95 it is a
 * fault in the program).
 */

#define ERROR_MORE_DATA 234
#define ERROR_DLL_NOT_FOUND 1157

/* Every call's answer: one that changed the registry lets init's keeper know (ADR-192). */
static LONG answer(registry_result_t result)
{
    if (result == RegistryBadHandle) {
        thread_set_last_error(ERROR_DLL_NOT_FOUND);
    }
    registry_keep_changed();

    return (LONG) result;
}

/* A string the program handed in, or NULL for NULL; false when it could not be had. */
static user_access_result_t copy_text(const char *user, char *buffer, size_t size,
                                      const char **text_out)
{
    *text_out = NULL;

    if (user == NULL) {
        return UserAccessOk;
    }

    *text_out = buffer;

    return process_user_string(buffer, size, user);
}

static bool put_dword(DWORD *user, DWORD value)
{
    return user == NULL || process_copy_out(user, &value, sizeof(value));
}

static bool get_dword(const DWORD *user, DWORD *value_out)
{
    return user != NULL && process_copy_in(value_out, user, sizeof(*value_out));
}

/*
 * RegOpenKey(Ex)A and RegCreateKey(Ex)A. A name too long to be one is one
 * no key has: 2 to an open, 1010 to a create, as Q58REG kname saw. Windows
 * 95 wrote "made" as the disposition of a create that failed there, so a
 * create that resolved its key and failed says so too (PROVISIONAL beyond
 * that case).
 */
static LONG open_key(DWORD hKey, const char *lpSubKey, DWORD *phkResult, bool create,
                     DWORD *disposition)
{
    RegistryScratch *scratch = registry_scratch();
    const char *path;
    uint32_t handle = 0;
    uint16_t key;
    bool created = false;
    registry_result_t result;

    switch (copy_text(lpSubKey, scratch->path, sizeof(scratch->path), &path)) {
    case UserAccessOk:
        result = phkResult != NULL
                     ? registry_open(registry_machine(), hKey, path, create, &handle, &created)
                     : RegistryInvalidParameter;
        break;
    case UserAccessTooLong:
        result = create ? RegistryBadKey : RegistryNotFound;
        break;
    case UserAccessFault:
    default:
        return ERROR_NOACCESS;
    }

    if (disposition != NULL && registry_key_of(registry_machine(), hKey, &key) == RegistryOk) {
        DWORD said =
            result == RegistryOk && !created ? REG_OPENED_EXISTING_KEY : REG_CREATED_NEW_KEY;

        if (!put_dword(disposition, said)) {
            if (result == RegistryOk) {
                registry_close(registry_machine(), handle);
            }
            return ERROR_NOACCESS;
        }
    }

    if (result == RegistryOk && !put_dword(phkResult, handle)) {
        registry_close(registry_machine(), handle);
        return ERROR_NOACCESS;
    }

    return answer(result);
}

LONG WINAPI adv32_RegOpenKeyA(DWORD hKey, const char *lpSubKey, DWORD *phkResult)
{
    return open_key(hKey, lpSubKey, phkResult, false, NULL);
}

/* Access is not checked: Windows 95 let a KEY_READ handle write (Q58REG write_rd). */
LONG WINAPI adv32_RegOpenKeyExA(DWORD hKey, const char *lpSubKey, DWORD ulOptions, DWORD samDesired,
                                DWORD *phkResult)
{
    (void) ulOptions;
    (void) samDesired;

    return open_key(hKey, lpSubKey, phkResult, false, NULL);
}

LONG WINAPI adv32_RegCreateKeyA(DWORD hKey, const char *lpSubKey, DWORD *phkResult)
{
    return open_key(hKey, lpSubKey, phkResult, true, NULL);
}

/* A class is never kept: Windows 95 answered every key's as empty (Q58REG qclass). */
LONG WINAPI adv32_RegCreateKeyExA(DWORD hKey, const char *lpSubKey, DWORD Reserved,
                                  const char *lpClass, DWORD dwOptions, DWORD samDesired,
                                  const void *lpSecurityAttributes, DWORD *phkResult,
                                  DWORD *lpdwDisposition)
{
    (void) Reserved;
    (void) lpClass;
    (void) dwOptions;
    (void) samDesired;
    (void) lpSecurityAttributes;

    return open_key(hKey, lpSubKey, phkResult, true, lpdwDisposition);
}

LONG WINAPI adv32_RegCloseKey(DWORD hKey)
{
    return answer(registry_close(registry_machine(), hKey));
}

LONG WINAPI adv32_RegDeleteKeyA(DWORD hKey, const char *lpSubKey)
{
    RegistryScratch *scratch = registry_scratch();
    const char *path;

    switch (copy_text(lpSubKey, scratch->path, sizeof(scratch->path), &path)) {
    case UserAccessOk:
        return answer(registry_delete_key(registry_machine(), hKey, path));
    case UserAccessTooLong:
        return RegistryNotFound;
    case UserAccessFault:
    default:
        return ERROR_NOACCESS;
    }
}

/* A name too long to be a value's is one no value has. */
static bool copy_value_name(const char *user, const char **name_out, LONG *refusal_out)
{
    RegistryScratch *scratch = registry_scratch();

    switch (copy_text(user, scratch->name, sizeof(scratch->name), name_out)) {
    case UserAccessOk:
        return true;
    case UserAccessTooLong:
        *refusal_out = RegistryNotFound;
        return false;
    case UserAccessFault:
    default:
        *refusal_out = ERROR_NOACCESS;
        return false;
    }
}

LONG WINAPI adv32_RegDeleteValueA(DWORD hKey, const char *lpValueName)
{
    const char *name;
    LONG refusal;

    if (!copy_value_name(lpValueName, &name, &refusal)) {
        return refusal;
    }

    return answer(registry_delete_value(registry_machine(), hKey, name));
}

/*
 * A string is copied up to its terminator whatever length the program gave
 * (Q42SYS nonul, Q58REG z0), other data for the length given. Too much data,
 * or a name too long to be a value's, is refused with 87 (Q58REG data, vname).
 */
LONG WINAPI adv32_RegSetValueExA(DWORD hKey, const char *lpValueName, DWORD Reserved, DWORD dwType,
                                 const BYTE *lpData, DWORD cbData)
{
    RegistryScratch *scratch = registry_scratch();
    const char *name;

    (void) Reserved;

    switch (copy_text(lpValueName, scratch->name, sizeof(scratch->name), &name)) {
    case UserAccessOk:
        break;
    case UserAccessTooLong:
        return RegistryInvalidParameter;
    case UserAccessFault:
    default:
        return ERROR_NOACCESS;
    }

    if (dwType == REG_SZ) {
        const char *text;

        if (lpData == NULL) {
            scratch->data[0] = 0;
        } else {
            switch (copy_text((const char *) lpData, (char *) scratch->data, sizeof(scratch->data),
                              &text)) {
            case UserAccessOk:
                break;
            case UserAccessTooLong:
                return RegistryInvalidParameter;
            case UserAccessFault:
            default:
                return ERROR_NOACCESS;
            }
        }
    } else if (cbData > REGISTRY_DATA_MAX) {
        return RegistryInvalidParameter;
    } else if (cbData != 0 && !process_copy_in(scratch->data, lpData, cbData)) {
        return ERROR_NOACCESS;
    }

    return answer(registry_set(registry_machine(), hKey, name, dwType, scratch->data, cbData));
}

/*
 * The Windows 3.1 call: a string as a subkey's default value, the subkey
 * made if it is not there. Only REG_SZ is taken, and its length is the
 * string's whatever was given (Q58REG sv_binary, sv_dword, sv_sz0, sv_sz1).
 */
LONG WINAPI adv32_RegSetValueA(DWORD hKey, const char *lpSubKey, DWORD dwType, const char *lpData,
                               DWORD cbData)
{
    RegistryScratch *scratch = registry_scratch();
    const char *path;
    const char *text;
    uint32_t target = hKey;
    bool created;

    (void) cbData;

    if (dwType != REG_SZ) {
        return RegistryInvalidParameter;
    }

    if (copy_text(lpSubKey, scratch->path, sizeof(scratch->path), &path) != UserAccessOk) {
        return RegistryBadKey;
    }

    if (lpData == NULL) {
        scratch->data[0] = 0;
    } else if (copy_text(lpData, (char *) scratch->data, sizeof(scratch->data), &text) !=
               UserAccessOk) {
        return RegistryInvalidParameter;
    }

    if (path != NULL && path[0] != '\0') {
        registry_result_t opened =
            registry_open(registry_machine(), hKey, path, true, &target, &created);

        if (opened != RegistryOk) {
            return answer(opened);
        }
    }

    registry_result_t result =
        registry_set(registry_machine(), target, "", REG_SZ, scratch->data, 0);

    if (target != hKey) {
        registry_close(registry_machine(), target);
    }

    return answer(result);
}

/* Whatever a value is, copied out to a buffer and its size as the query calls answer it. */
static LONG copy_value_out(const RegistryValueView *view, BYTE *lpData, DWORD *lpcbData)
{
    DWORD capacity;

    if (lpData == NULL) {
        return put_dword(lpcbData, view->data_length) ? ERROR_SUCCESS : ERROR_NOACCESS;
    }

    if (!get_dword(lpcbData, &capacity)) {
        return lpcbData == NULL ? RegistryInvalidParameter : ERROR_NOACCESS;
    }

    if (capacity < view->data_length) {
        return put_dword(lpcbData, view->data_length) ? ERROR_MORE_DATA : ERROR_NOACCESS;
    }

    if ((view->data_length != 0 && !process_copy_out(lpData, view->data, view->data_length)) ||
        !put_dword(lpcbData, view->data_length)) {
        return ERROR_NOACCESS;
    }

    return ERROR_SUCCESS;
}

/*
 * A value not there has its type answered as 0 and its size left alone
 * (Q42SYS missing); one there has its type and size written, and its data
 * only when the buffer holds it all (Q42SYS sz with 3 bytes: 234, size 6).
 */
LONG WINAPI adv32_RegQueryValueExA(DWORD hKey, const char *lpValueName, DWORD *lpReserved,
                                   DWORD *lpType, BYTE *lpData, DWORD *lpcbData)
{
    RegistryValueView view;
    const char *name;
    LONG refusal;
    registry_result_t result;

    (void) lpReserved;

    if (copy_value_name(lpValueName, &name, &refusal)) {
        result = registry_query(registry_machine(), hKey, name, &view);
    } else if (refusal == RegistryNotFound) {
        result = RegistryNotFound;
    } else {
        return refusal;
    }

    if (result == RegistryNotFound) {
        return put_dword(lpType, 0) ? RegistryNotFound : ERROR_NOACCESS;
    }

    if (result != RegistryOk) {
        return answer(result);
    }

    if (!put_dword(lpType, view.type)) {
        return ERROR_NOACCESS;
    }

    return copy_value_out(&view, lpData, lpcbData);
}

/* The Windows 3.1 call: a subkey's default value, an empty string when it has none (Q58REG qv_def).
 */
LONG WINAPI adv32_RegQueryValueA(DWORD hKey, const char *lpSubKey, char *lpValue, LONG *lpcbValue)
{
    RegistryScratch *scratch = registry_scratch();
    RegistryValueView view;
    const char *path;
    uint32_t target = hKey;
    bool created;
    registry_result_t result;

    switch (copy_text(lpSubKey, scratch->path, sizeof(scratch->path), &path)) {
    case UserAccessOk:
        break;
    case UserAccessTooLong:
        return RegistryNotFound;
    case UserAccessFault:
    default:
        return ERROR_NOACCESS;
    }

    if (path != NULL && path[0] != '\0') {
        result = registry_open(registry_machine(), hKey, path, false, &target, &created);
        if (result != RegistryOk) {
            return answer(result);
        }
    }

    result = registry_query(registry_machine(), target, "", &view);

    LONG copied = result == RegistryOk
                      ? copy_value_out(&view, (BYTE *) lpValue, (DWORD *) lpcbValue)
                      : answer(result);

    if (target != hKey) {
        registry_close(registry_machine(), target);
    }

    return copied;
}

/* Too small a buffer gets nothing at all (Q58REG ek_short2, ek_short1). */
LONG WINAPI adv32_RegEnumKeyA(DWORD hKey, DWORD dwIndex, char *lpName, DWORD cchName)
{
    const char *name;
    uint32_t length;
    registry_result_t result = registry_enum_key(registry_machine(), hKey, dwIndex, &name, &length);

    if (result != RegistryOk) {
        return answer(result);
    }

    if (cchName < length + 1U) {
        return ERROR_MORE_DATA;
    }

    return process_copy_out(lpName, name, length + 1U) ? ERROR_SUCCESS : ERROR_NOACCESS;
}

/*
 * Windows 95 writes the class's length as 0 and the time as 0 before
 * anything else, even past the last subkey (Q58REG ekxc). A name too long
 * for the buffer is copied as far as it goes, with no terminator, and 234
 * answered (Q58REG ekx with 2, 1 and 0 characters).
 */
LONG WINAPI adv32_RegEnumKeyExA(DWORD hKey, DWORD dwIndex, char *lpName, DWORD *lpcName,
                                DWORD *lpReserved, char *lpClass, DWORD *lpcClass,
                                FILETIME *lpftLastWriteTime)
{
    FILETIME never = {0, 0};
    const char *name;
    uint32_t length;
    DWORD capacity;

    (void) lpReserved;
    (void) lpClass;

    if (!put_dword(lpcClass, 0) || (lpftLastWriteTime != NULL &&
                                    !process_copy_out(lpftLastWriteTime, &never, sizeof(never)))) {
        return ERROR_NOACCESS;
    }

    registry_result_t result = registry_enum_key(registry_machine(), hKey, dwIndex, &name, &length);

    if (result != RegistryOk) {
        return answer(result);
    }

    if (!get_dword(lpcName, &capacity)) {
        return lpcName == NULL ? RegistryInvalidParameter : ERROR_NOACCESS;
    }

    if (capacity < length + 1U) {
        uint32_t part = capacity < length ? capacity : length;

        return part == 0 || process_copy_out(lpName, name, part) ? ERROR_MORE_DATA : ERROR_NOACCESS;
    }

    if (!process_copy_out(lpName, name, length + 1U) || !put_dword(lpcName, length)) {
        return ERROR_NOACCESS;
    }

    return ERROR_SUCCESS;
}

/*
 * Past the last value nothing at all is written (Q42SYS enumvalue 5). A name
 * buffer too small gets nothing and 234 (PROVISIONAL); the data as the query
 * calls give it.
 */
LONG WINAPI adv32_RegEnumValueA(DWORD hKey, DWORD dwIndex, char *lpValueName, DWORD *lpcValueName,
                                DWORD *lpReserved, DWORD *lpType, BYTE *lpData, DWORD *lpcbData)
{
    RegistryValueView view;
    DWORD capacity;

    (void) lpReserved;

    registry_result_t result = registry_enum_value(registry_machine(), hKey, dwIndex, &view);

    if (result != RegistryOk) {
        return answer(result);
    }

    if (!get_dword(lpcValueName, &capacity)) {
        return lpcValueName == NULL ? RegistryInvalidParameter : ERROR_NOACCESS;
    }

    if (capacity < view.name_length + 1U) {
        return ERROR_MORE_DATA;
    }

    if (!process_copy_out(lpValueName, view.name, view.name_length + 1U) ||
        !put_dword(lpcValueName, view.name_length) || !put_dword(lpType, view.type)) {
        return ERROR_NOACCESS;
    }

    if (lpData == NULL && lpcbData == NULL) {
        return ERROR_SUCCESS;
    }

    return copy_value_out(&view, lpData, lpcbData);
}

/*
 * Counts and longest lengths, every one written that was asked for. A class
 * is never kept, so its length is 0 and its buffer left alone (Q58REG
 * qclass); the security descriptor's size and the time are 0 (PROVISIONAL).
 */
LONG WINAPI adv32_RegQueryInfoKeyA(DWORD hKey, char *lpClass, DWORD *lpcClass, DWORD *lpReserved,
                                   DWORD *lpcSubKeys, DWORD *lpcMaxSubKeyLen, DWORD *lpcMaxClassLen,
                                   DWORD *lpcValues, DWORD *lpcMaxValueNameLen,
                                   DWORD *lpcMaxValueLen, DWORD *lpcbSecurityDescriptor,
                                   FILETIME *lpftLastWriteTime)
{
    FILETIME never = {0, 0};
    RegistryInfo info;

    (void) lpClass;
    (void) lpReserved;

    registry_result_t result = registry_info(registry_machine(), hKey, &info);

    if (result != RegistryOk) {
        return answer(result);
    }

    if (!put_dword(lpcClass, 0) || !put_dword(lpcSubKeys, info.subkeys) ||
        !put_dword(lpcMaxSubKeyLen, info.longest_subkey) || !put_dword(lpcMaxClassLen, 0) ||
        !put_dword(lpcValues, info.values) ||
        !put_dword(lpcMaxValueNameLen, info.longest_value_name) ||
        !put_dword(lpcMaxValueLen, info.longest_data) || !put_dword(lpcbSecurityDescriptor, 0) ||
        (lpftLastWriteTime != NULL &&
         !process_copy_out(lpftLastWriteTime, &never, sizeof(never)))) {
        return ERROR_NOACCESS;
    }

    return ERROR_SUCCESS;
}

/*
 * This machine's registry, for no machine named, is the predefined key
 * itself; any machine named, this one's own included, fails at once as on a
 * machine with no network: 1114, the last error 1157 (85R:99-120). A key
 * that is no root is 6 and no place for the result 87 (PROVISIONAL: which of
 * the two comes first).
 */
LONG WINAPI adv32_RegConnectRegistryA(const char *lpMachineName, DWORD hKey, DWORD *phkResult)
{
    char first = '\0';

    if (lpMachineName != NULL && !process_copy_in(&first, lpMachineName, 1)) {
        return ERROR_INVALID_PARAMETER;
    }
    if (first != '\0') {
        thread_set_last_error(ERROR_DLL_NOT_FOUND);
        return ERROR_DLL_INIT_FAILED;
    }
    if (phkResult == NULL) {
        return ERROR_INVALID_PARAMETER;
    }
    if (hKey < REGISTRY_CLASSES_ROOT || hKey > REGISTRY_DYN_DATA) {
        return ERROR_INVALID_HANDLE;
    }
    if (!process_copy_out(phkResult, &hKey, sizeof(hKey))) {
        return ERROR_INVALID_PARAMETER;
    }

    return ERROR_SUCCESS;
}

/*
 * A live key flushes: init's keeper is asked to write the registry now, and
 * the call does not wait for it (ADR-192, PROVISIONAL: B4).
 */
LONG WINAPI adv32_RegFlushKey(DWORD hKey)
{
    uint16_t key;
    registry_result_t result = registry_key_of(registry_machine(), hKey, &key);

    if (result == RegistryOk) {
        registry_keep_flush();
    }

    return answer(result);
}

/* Windows 95's own ADVAPI32 has this as a failing stub: 120, and 120 as the last error. */
LONG WINAPI adv32_RegNotifyChangeKeyValue(DWORD hKey, BOOL bWatchSubtree, DWORD dwNotifyFilter,
                                          DWORD hEvent, BOOL fAsynchronous)
{
    (void) hKey;
    (void) bWatchSubtree;
    (void) dwNotifyFilter;
    (void) hEvent;
    (void) fAsynchronous;

    thread_set_last_error(ERROR_CALL_NOT_IMPLEMENTED);

    return ERROR_CALL_NOT_IMPLEMENTED;
}

/* One entry's value, by the name the entry points at. */
static LONG entry_value(DWORD hKey, const VALENTA *entry, RegistryValueView *view)
{
    const char *name;
    LONG refusal;

    if (!copy_value_name((const char *) (uintptr_t) entry->ve_valuename, &name, &refusal)) {
        return refusal;
    }

    return answer(registry_query(registry_machine(), hKey, name, view));
}

/*
 * Each entry's length and type are written as its value is found; a value
 * not there stops the call with 2 and the total left alone. The total is
 * written when the buffer is too small (234) and when all fit, which is the
 * only time any data is copied and the entries pointed into the buffer
 * (Q58REG multi, rounds 0 to 2).
 */
LONG WINAPI adv32_RegQueryMultipleValuesA(DWORD hKey, VALENTA *val_list, DWORD num_vals,
                                          char *lpValueBuf, DWORD *ldwTotsize)
{
    RegistryValueView view;
    VALENTA entry;
    uint32_t total = 0;
    DWORD capacity;
    uint16_t key;
    registry_result_t resolved = registry_key_of(registry_machine(), hKey, &key);

    if (resolved != RegistryOk) {
        return answer(resolved);
    }

    for (DWORD index = 0; index < num_vals; index++) {
        if (!process_copy_in(&entry, &val_list[index], sizeof(entry))) {
            return ERROR_NOACCESS;
        }

        LONG found = entry_value(hKey, &entry, &view);

        if (found != ERROR_SUCCESS) {
            return found;
        }

        entry.ve_valuelen = view.data_length;
        entry.ve_type = view.type;
        if (!process_copy_out(&val_list[index].ve_valuelen, &entry.ve_valuelen, 4) ||
            !process_copy_out(&val_list[index].ve_type, &entry.ve_type, 4)) {
            return ERROR_NOACCESS;
        }

        total += view.data_length;
    }

    if (!get_dword(ldwTotsize, &capacity)) {
        return ldwTotsize == NULL ? RegistryInvalidParameter : ERROR_NOACCESS;
    }

    if (lpValueBuf == NULL || capacity < total) {
        return put_dword(ldwTotsize, total) ? ERROR_MORE_DATA : ERROR_NOACCESS;
    }

    uint32_t offset = 0;

    for (DWORD index = 0; index < num_vals; index++) {
        if (!process_copy_in(&entry, &val_list[index], sizeof(entry)) ||
            entry_value(hKey, &entry, &view) != ERROR_SUCCESS ||
            (view.data_length != 0 &&
             !process_copy_out(lpValueBuf + offset, view.data, view.data_length))) {
            return ERROR_NOACCESS;
        }

        DWORD pointer = (DWORD) (uintptr_t) (lpValueBuf + offset);

        if (!process_copy_out(&val_list[index].ve_valueptr, &pointer, 4)) {
            return ERROR_NOACCESS;
        }

        offset += view.data_length;
    }

    return put_dword(ldwTotsize, total) ? ERROR_SUCCESS : ERROR_NOACCESS;
}
