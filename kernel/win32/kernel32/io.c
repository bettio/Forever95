/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016). Each one validates what it was given and hands the
 * work to a house-style function; nothing below this file knows the log format
 * or the UART.
 */

#include "kernel32.h"

#include "char_device.h"
#include "handle_table.h"
#include "handles.h"
#include "process.h"
#include "thread.h"

DWORD WINAPI k32_GetStdHandle(DWORD nStdHandle)
{
    DWORD handle;

    if (!handle_table_std_handle(process_handles(), nStdHandle, &handle)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return INVALID_HANDLE_VALUE;
    }

    return handle;
}

BOOL WINAPI k32_SetStdHandle(DWORD nStdHandle, DWORD hHandle)
{
    /*
     * Win32 answers a bad selector here with ERROR_INVALID_HANDLE, where
     * GetStdHandle says ERROR_INVALID_PARAMETER for the same mistake. The value
     * itself is never judged (ADR-039).
     */
    if (!handle_table_set_std_handle(process_handles(), nStdHandle, hHandle)) {
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return FALSE;
    }

    return TRUE;
}

BOOL WINAPI k32_CloseHandle(DWORD hObject)
{
    if (!handle_table_close(process_handles(), process_address_space(), hObject)) {
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return FALSE;
    }

    return TRUE;
}

DWORD WINAPI k32_GetFileType(DWORD hFile)
{
    const Win32HandleEntry *entry = handle_table_find(process_handles(), hFile);

    if (entry == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return FILE_TYPE_UNKNOWN;
    }

    /*
     * Both object types the initial profile has are character devices, and
     * kernel32-api-contract.md section 16 answers for all three standard
     * handles alike. A file or a pipe would answer differently, which is why
     * this reads the type rather than assuming it.
     */
    switch (entry->type) {
    case Win32HandleCharInput:
    case Win32HandleCharOutput:
        return FILE_TYPE_CHAR;

    default:
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return FILE_TYPE_UNKNOWN;
    }
}

BOOL WINAPI k32_WriteFile(DWORD hFile, const void *lpBuffer, DWORD nNumberOfBytesToWrite,
                          DWORD *lpNumberOfBytesWritten, void *lpOverlapped)
{
    /*
     * Overlapped I/O is refused before anything else happens, because a caller
     * asking for it is asking for a completion this profile will never deliver
     * and must not be given a synchronous write instead.
     */
    if (lpOverlapped != NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return FALSE;
    }

    if (lpNumberOfBytesWritten == NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return FALSE;
    }

    /* A null buffer with bytes to write is a plain mistake, and says so. */
    if (lpBuffer == NULL && nNumberOfBytesToWrite != 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return FALSE;
    }

    /*
     * Any other pointer the program could not use itself is refused before
     * a byte is written, rather than letting the kernel read or write where
     * the program has no access (ADR-057).
     */
    if (!process_user_writable(lpNumberOfBytesWritten, sizeof(*lpNumberOfBytesWritten)) ||
        !process_user_readable(lpBuffer, nNumberOfBytesToWrite)) {
        thread_set_last_error(ERROR_NOACCESS);

        return FALSE;
    }

    const Win32HandleEntry *entry = handle_table_find_device(process_handles(), hFile);

    if (entry == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return FALSE;
    }

    uint32_t written = 0;

    /*
     * The stdin handle is valid and pointed the wrong way, which the contract
     * leaves unclassified and real Win32 calls access denied (ADR-015). Letting
     * the device make that distinction keeps the direction a property of the
     * object rather than of this list of checks.
     */
    if (char_device_write((CharDevice *) entry->object, (const uint8_t *) lpBuffer,
                          nNumberOfBytesToWrite, &written) != CharDeviceOk) {
        thread_set_last_error(ERROR_ACCESS_DENIED);

        return FALSE;
    }

    *lpNumberOfBytesWritten = written;

    return TRUE;
}

BOOL WINAPI k32_ReadFile(DWORD hFile, void *lpBuffer, DWORD nNumberOfBytesToRead,
                         DWORD *lpNumberOfBytesRead, void *lpOverlapped)
{
    /* The same order as WriteFile, for the same reasons (ADR-015, ADR-034). */
    if (lpOverlapped != NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return FALSE;
    }

    if (lpNumberOfBytesRead == NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return FALSE;
    }

    if (!process_user_writable(lpNumberOfBytesRead, sizeof(*lpNumberOfBytesRead))) {
        thread_set_last_error(ERROR_NOACCESS);

        return FALSE;
    }

    /*
     * Cleared before anything else can fail, as Win32 does, so a caller that
     * ignores the result and trusts the count reads nothing rather than
     * whatever its variable held.
     */
    *lpNumberOfBytesRead = 0;

    if (lpBuffer == NULL && nNumberOfBytesToRead != 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return FALSE;
    }

    if (!process_user_writable(lpBuffer, nNumberOfBytesToRead)) {
        thread_set_last_error(ERROR_NOACCESS);

        return FALSE;
    }

    const Win32HandleEntry *entry = handle_table_find_device(process_handles(), hFile);

    if (entry == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return FALSE;
    }

    uint32_t read = 0;

    /* An output handle is refused by its device, as stdin refuses a write. */
    if (char_device_read((CharDevice *) entry->object, (uint8_t *) lpBuffer, nNumberOfBytesToRead,
                         &read) != CharDeviceOk) {
        thread_set_last_error(ERROR_ACCESS_DENIED);

        return FALSE;
    }

    /*
     * The end of the input is a success with a count of zero, which is how a
     * program reading redirected input learns it has all of it (ADR-034).
     */
    *lpNumberOfBytesRead = read;

    return TRUE;
}

BOOL WINAPI k32_FlushFileBuffers(DWORD hFile)
{
    const Win32HandleEntry *entry = handle_table_find_device(process_handles(), hFile);

    if (entry == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return FALSE;
    }

    /* stdin has nothing written to it to flush, and says so as it does to a
     * write (ADR-015, ADR-040). */
    if (char_device_commit((const CharDevice *) entry->object) != CharDeviceOk) {
        thread_set_last_error(ERROR_ACCESS_DENIED);

        return FALSE;
    }

    return TRUE;
}

DWORD WINAPI k32_SetFilePointer(DWORD hFile, LONG lDistanceToMove, LONG *lpDistanceToMoveHigh,
                                DWORD dwMoveMethod)
{
    (void) lDistanceToMove;
    (void) lpDistanceToMoveHigh;
    (void) dwMoveMethod;

    const Win32HandleEntry *entry = handle_table_find_device(process_handles(), hFile);

    if (entry == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return INVALID_SET_FILE_POINTER;
    }

    /*
     * Every object this profile has is a character device, and a stream of
     * characters has no position to move, in either direction (ADR-040). A file
     * object is what would first answer differently here.
     */
    thread_set_last_error(ERROR_INVALID_FUNCTION);

    return INVALID_SET_FILE_POINTER;
}
