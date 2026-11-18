/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 */

/*
 * GetComputerNameA, which REGEDIT titles its root with. The name is where
 * Windows 95 keeps it, in the registry; the defaults give this system's
 * own.
 */

#include "kernel32.h"

#include "libk.h"
#include "process.h"
#include "registry.h"
#include "thread.h"
#include "user_access.h"

#define ERROR_BUFFER_OVERFLOW 111U

#define COMPUTER_NAME_KEY "System\\CurrentControlSet\\control\\ComputerName\\ComputerName"
#define COMPUTER_NAME_VALUE "ComputerName"
/* MAX_COMPUTERNAME_LENGTH, and its NUL. */
#define COMPUTER_NAME_SIZE 16U

/* The name kept, cut to MAX_COMPUTERNAME_LENGTH; empty when there is none (PROVISIONAL). */
static uint32_t computer_name(char *out)
{
    Registry *registry = registry_machine();
    RegistryValueView value;
    uint32_t key;
    uint32_t length = 0;

    out[0] = '\0';
    if (registry_open(registry, REGISTRY_LOCAL_MACHINE, COMPUTER_NAME_KEY, false, &key, NULL) !=
        RegistryOk) {
        return 0;
    }
    if (registry_query(registry, key, COMPUTER_NAME_VALUE, &value) == RegistryOk &&
        value.type == REGISTRY_TYPE_SZ) {
        while (length < value.data_length && length + 1U < COMPUTER_NAME_SIZE &&
               value.data[length] != '\0') {
            out[length] = (char) value.data[length];
            length++;
        }
        out[length] = '\0';
    }
    registry_close(registry, key);

    return length;
}

/*
 * A buffer with room for the name and its NUL gets both, *nSize the name's
 * length, and the answer TRUE with the last error left alone; a smaller one
 * is not written to, *nSize is left as it was, and the answer is FALSE with
 * ERROR_BUFFER_OVERFLOW (Q80SHL gcn, 80:489-491). A size that cannot be read
 * answers FALSE with ERROR_NOACCESS (PROVISIONAL).
 */
BOOL WINAPI k32_GetComputerNameA(char *lpBuffer, DWORD *nSize)
{
    char name[COMPUTER_NAME_SIZE];
    uint32_t length = computer_name(name);
    DWORD size;

    if (!process_copy_in(&size, nSize, sizeof(size))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }
    if (size < length + 1U) {
        thread_set_last_error(ERROR_BUFFER_OVERFLOW);
        return FALSE;
    }
    size = length;
    if (!process_copy_out(lpBuffer, name, length + 1U) ||
        !process_copy_out(nSize, &size, sizeof(size))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}
