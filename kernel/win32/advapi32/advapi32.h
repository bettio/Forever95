/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _ADVAPI32_H_
#define _ADVAPI32_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "abi.h"
#include "advapi32_registry.h"

/* The value types the registry treats apart: a string keeps its terminator. */
#define REG_SZ 1U

/* RegCreateKeyExA's dispositions. */
#define REG_CREATED_NEW_KEY 1U
#define REG_OPENED_EXISTING_KEY 2U

/* One entry of RegQueryMultipleValuesA's list, as the Windows headers lay it out. */
typedef struct
{
    DWORD ve_valuename;
    DWORD ve_valuelen;
    DWORD ve_valueptr;
    DWORD ve_type;
} VALENTA;

_Static_assert(sizeof(VALENTA) == 16, "VALENTA is 16 bytes");

LONG WINAPI adv32_RegCloseKey(DWORD hKey);

LONG WINAPI adv32_RegCreateKeyA(DWORD hKey, const char *lpSubKey, DWORD *phkResult);

LONG WINAPI adv32_RegCreateKeyExA(DWORD hKey, const char *lpSubKey, DWORD Reserved,
                                  const char *lpClass, DWORD dwOptions, DWORD samDesired,
                                  const void *lpSecurityAttributes, DWORD *phkResult,
                                  DWORD *lpdwDisposition);

LONG WINAPI adv32_RegDeleteKeyA(DWORD hKey, const char *lpSubKey);

LONG WINAPI adv32_RegDeleteValueA(DWORD hKey, const char *lpValueName);

LONG WINAPI adv32_RegEnumKeyA(DWORD hKey, DWORD dwIndex, char *lpName, DWORD cchName);

LONG WINAPI adv32_RegEnumKeyExA(DWORD hKey, DWORD dwIndex, char *lpName, DWORD *lpcName,
                                DWORD *lpReserved, char *lpClass, DWORD *lpcClass,
                                FILETIME *lpftLastWriteTime);

LONG WINAPI adv32_RegEnumValueA(DWORD hKey, DWORD dwIndex, char *lpValueName, DWORD *lpcValueName,
                                DWORD *lpReserved, DWORD *lpType, BYTE *lpData, DWORD *lpcbData);

LONG WINAPI adv32_RegFlushKey(DWORD hKey);

LONG WINAPI adv32_RegOpenKeyA(DWORD hKey, const char *lpSubKey, DWORD *phkResult);

LONG WINAPI adv32_RegOpenKeyExA(DWORD hKey, const char *lpSubKey, DWORD ulOptions, DWORD samDesired,
                                DWORD *phkResult);

LONG WINAPI adv32_RegQueryInfoKeyA(DWORD hKey, char *lpClass, DWORD *lpcClass, DWORD *lpReserved,
                                   DWORD *lpcSubKeys, DWORD *lpcMaxSubKeyLen, DWORD *lpcMaxClassLen,
                                   DWORD *lpcValues, DWORD *lpcMaxValueNameLen,
                                   DWORD *lpcMaxValueLen, DWORD *lpcbSecurityDescriptor,
                                   FILETIME *lpftLastWriteTime);

LONG WINAPI adv32_RegQueryValueA(DWORD hKey, const char *lpSubKey, char *lpValue, LONG *lpcbValue);

LONG WINAPI adv32_RegQueryValueExA(DWORD hKey, const char *lpValueName, DWORD *lpReserved,
                                   DWORD *lpType, BYTE *lpData, DWORD *lpcbData);

LONG WINAPI adv32_RegSetValueA(DWORD hKey, const char *lpSubKey, DWORD dwType, const char *lpData,
                               DWORD cbData);

LONG WINAPI adv32_RegSetValueExA(DWORD hKey, const char *lpValueName, DWORD Reserved, DWORD dwType,
                                 const BYTE *lpData, DWORD cbData);

LONG WINAPI adv32_RegNotifyChangeKeyValue(DWORD hKey, BOOL bWatchSubtree, DWORD dwNotifyFilter,
                                          DWORD hEvent, BOOL fAsynchronous);

LONG WINAPI adv32_RegQueryMultipleValuesA(DWORD hKey, VALENTA *val_list, DWORD num_vals,
                                          char *lpValueBuf, DWORD *ldwTotsize);

LONG WINAPI adv32_RegConnectRegistryA(const char *lpMachineName, DWORD hKey, DWORD *phkResult);

/*
 * The calls Windows 95 exports only as failing stubs: each sets
 * ERROR_CALL_NOT_IMPLEMENTED, does nothing and removes its arguments. Each
 * entry is the name, how many DWORDs its arguments take and its answer, so
 * InitializeSecurityDescriptor and SetSecurityDescriptorOwner say they worked
 * while writing nothing, and a program that calls one sees what it would see
 * there. The registry's wide calls answer 0 too, which means ERROR_SUCCESS
 * from a registry call while the last error says that it was not made: that is
 * what Windows 95 does.
 */
#define ADVAPI32_W95_STUBS(X)                                                                      \
    X(AdjustTokenPrivileges, 6, 0)                                                                 \
    X(AllocateAndInitializeSid, 11, 0)                                                             \
    X(EqualSid, 2, 0)                                                                              \
    X(FreeSid, 1, 0)                                                                               \
    X(GetTokenInformation, 5, 0)                                                                   \
    X(InitializeSecurityDescriptor, 2, 1)                                                          \
    X(LookupPrivilegeValueA, 3, 0)                                                                 \
    X(OpenProcessToken, 3, 0)                                                                      \
    X(OpenThreadToken, 4, 0)                                                                       \
    X(SetSecurityDescriptorOwner, 3, 1)                                                            \
    X(OpenSCManagerA, 3, 0)                                                                        \
    X(CloseServiceHandle, 1, 0)                                                                    \
    X(RegSetValueExW, 6, 0)                                                                        \
    X(RegCreateKeyExW, 9, 0)                                                                       \
    X(RegQueryValueExW, 6, 0)                                                                      \
    X(DeregisterEventSource, 1, 0)                                                                 \
    X(RegCreateKeyW, 3, 0)                                                                         \
    X(RegDeleteKeyW, 2, 0)                                                                         \
    X(RegDeleteValueW, 2, 0)                                                                       \
    X(RegEnumKeyW, 4, 0)                                                                           \
    X(RegEnumValueW, 8, 0)                                                                         \
    X(RegOpenKeyW, 3, 0)                                                                           \
    X(RegQueryValueW, 4, 0)                                                                        \
    X(RegSetValueW, 5, 0)                                                                          \
    X(RegisterEventSourceA, 2, 0)                                                                  \
    X(ReportEventA, 9, 0)                                                                          \
    X(SetSecurityDescriptorDacl, 4, 1)

#define ADV32_W95_STUB_PARAMS_1 DWORD
#define ADV32_W95_STUB_PARAMS_2 DWORD, DWORD
#define ADV32_W95_STUB_PARAMS_3 DWORD, DWORD, DWORD
#define ADV32_W95_STUB_PARAMS_4 DWORD, DWORD, DWORD, DWORD
#define ADV32_W95_STUB_PARAMS_5 DWORD, DWORD, DWORD, DWORD, DWORD
#define ADV32_W95_STUB_PARAMS_6 DWORD, DWORD, DWORD, DWORD, DWORD, DWORD
#define ADV32_W95_STUB_PARAMS_8 ADV32_W95_STUB_PARAMS_6, DWORD, DWORD
#define ADV32_W95_STUB_PARAMS_9 ADV32_W95_STUB_PARAMS_6, DWORD, DWORD, DWORD
#define ADV32_W95_STUB_PARAMS_11 ADV32_W95_STUB_PARAMS_6, DWORD, DWORD, DWORD, DWORD, DWORD

#define ADVAPI32_DECLARE_W95_STUB(name, dwords, answer)                                            \
    DWORD WINAPI adv32_##name(ADV32_W95_STUB_PARAMS_##dwords);

ADVAPI32_W95_STUBS(ADVAPI32_DECLARE_W95_STUB)

#ifdef __cplusplus
}
#endif

#endif /* _ADVAPI32_H_ */
