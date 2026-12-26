/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _ADVAPI32_REGISTRY_H_
#define _ADVAPI32_REGISTRY_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * ADVAPI32's exports, listed as the other system DLLs' are: append only,
 * each name's place being its syscall ID within ADVAPI32's namespace. Only
 * what a measured program calls is here: the registry calls Windows 95's
 * COMCTL32, Q42SYS and Q58REG make, two of them by GetProcAddress,
 * REGEDIT's RegConnectRegistryA, and the calls Windows 95 exports only as
 * failing stubs (ADVAPI32_W95_STUBS in advapi32.h): the security calls
 * Acrobat Reader 3.01's installer and uninstaller import, the service
 * manager's an InstallShield 5 engine imports, and the wide registry calls
 * of a DirectX setup DLL.
 */
#define ADVAPI32_EXPORTS(X)                                                                        \
    X(RegCloseKey, 4, 151)                                                                         \
    X(RegCreateKeyA, 12, 154)                                                                      \
    X(RegCreateKeyExA, 36, 155)                                                                    \
    X(RegDeleteKeyA, 8, 158)                                                                       \
    X(RegDeleteValueA, 8, 160)                                                                     \
    X(RegEnumKeyA, 16, 162)                                                                        \
    X(RegEnumKeyExA, 32, 163)                                                                      \
    X(RegEnumValueA, 32, 166)                                                                      \
    X(RegFlushKey, 4, 168)                                                                         \
    X(RegOpenKeyA, 12, 173)                                                                        \
    X(RegOpenKeyExA, 20, 174)                                                                      \
    X(RegQueryInfoKeyA, 48, 177)                                                                   \
    X(RegQueryValueA, 16, 181)                                                                     \
    X(RegQueryValueExA, 24, 182)                                                                   \
    X(RegSetValueA, 20, 193)                                                                       \
    X(RegSetValueExA, 24, 194)                                                                     \
    X(RegNotifyChangeKeyValue, 20, 172)                                                            \
    X(RegQueryMultipleValuesA, 20, 179)                                                            \
    X(RegConnectRegistryA, 12, 152)                                                                \
    X(AdjustTokenPrivileges, 24, 11)                                                               \
    X(AllocateAndInitializeSid, 44, 12)                                                            \
    X(EqualSid, 8, 65)                                                                             \
    X(FreeSid, 4, 67)                                                                              \
    X(GetTokenInformation, 20, 91)                                                                 \
    X(InitializeSecurityDescriptor, 8, 98)                                                         \
    X(LookupPrivilegeValueA, 12, 117)                                                              \
    X(OpenProcessToken, 12, 134)                                                                   \
    X(OpenThreadToken, 16, 139)                                                                    \
    X(SetSecurityDescriptorOwner, 12, 213)                                                         \
    X(OpenSCManagerA, 12, 135)                                                                     \
    X(CloseServiceHandle, 4, 23)                                                                   \
    X(RegSetValueExW, 24, 195)                                                                     \
    X(RegCreateKeyExW, 36, 156)                                                                    \
    X(RegQueryValueExW, 24, 183)                                                                   \
    X(DeregisterEventSource, 4, 57)                                                                \
    X(RegCreateKeyW, 12, 157)                                                                      \
    X(RegDeleteKeyW, 8, 159)                                                                       \
    X(RegDeleteValueW, 8, 161)                                                                     \
    X(RegEnumKeyW, 16, 165)                                                                        \
    X(RegEnumValueW, 32, 167)                                                                      \
    X(RegOpenKeyW, 12, 176)                                                                        \
    X(RegQueryValueW, 16, 184)                                                                     \
    X(RegSetValueW, 20, 196)                                                                       \
    X(RegisterEventSourceA, 8, 199)                                                                \
    X(ReportEventA, 36, 203)                                                                       \
    X(SetSecurityDescriptorDacl, 16, 211)

/*
 * Where ADVAPI32 sits: Windows 95's own place, 0xBFEC0000, which is inside
 * the system-DLL arena and clear of every other image.
 */
#define ADVAPI32_IMAGE_BASE 0xBFEC0000U

/*
 * Windows 95's ADVAPI32 numbers 224 functions from 1, and a program may
 * import any of them by its number (ADR-164): this one's export table has a
 * slot for each, empty where it has nothing to give.
 */
#define ADVAPI32_REGISTRY_ORDINAL_BASE 1U
#define ADVAPI32_REGISTRY_ORDINALS 224U

#define ADVAPI32_INDEX(name, arg_bytes, ordinal) Advapi32Index##name,

typedef enum
{
    ADVAPI32_EXPORTS(ADVAPI32_INDEX) Advapi32IndexCount
} advapi32_index_t;

uint32_t advapi32_registry_count(void);

const char *advapi32_registry_name(uint32_t index);

uint32_t advapi32_registry_arg_bytes(uint32_t index);

/**
 * @brief Windows 95's ordinal for the export at an index, or 0
 */
uint32_t advapi32_registry_ordinal(uint32_t index);

#ifdef __cplusplus
}
#endif

#endif /* _ADVAPI32_REGISTRY_H_ */
