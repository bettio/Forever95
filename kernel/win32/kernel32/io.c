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

#include "file.h"

#include "change.h"

#include "char_device.h"
#include "console.h"
#include "device_names.h"
#include "handle_table.h"
#include "handles.h"
#include "libk.h"
#include "network_call.h"
#include "overlapped.h"
#include "process.h"
#include "thread.h"

/*
 * Program memory is only ever copied, never followed (ADR-065), so a transfer
 * goes through the kernel stack a chunk at a time. The size only bounds that
 * stack use; the device sees the same bytes in the same order either way.
 */
#define IO_CHUNK_SIZE 256U

static uint32_t chunk_size(uint32_t remaining)
{
    return remaining < IO_CHUNK_SIZE ? remaining : IO_CHUNK_SIZE;
}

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

/*
 * Closing a file mapping sets the last error to 0 (Q42SYS close_map), and
 * closing an event or a change watch does (run 11's Q98WAIT; a mutex and a
 * semaphore likewise, PROVISIONAL); a pseudo-handle leaves it alone
 * (Q53GAME). Every other kind leaving it alone is PROVISIONAL.
 */
BOOL WINAPI k32_CloseHandle(DWORD hObject)
{
    if (hObject == K32_PSEUDO_PROCESS || hObject == K32_PSEUDO_THREAD) {
        return TRUE;
    }

    const Win32HandleEntry *entry = handle_table_find(process_handles(), hObject);
    bool mapping = entry != NULL && entry->type == Win32HandleMapping;
    bool file = entry != NULL && entry->type == Win32HandleFile;
    bool socket = entry != NULL && entry->type == Win32HandleSocket;
    bool sync =
        entry != NULL && (entry->type == Win32HandleEvent || entry->type == Win32HandleMutex ||
                          entry->type == Win32HandleSemaphore || entry->type == Win32HandleChange);

    /* A write's change is told at the close of its handle (Q98WAIT mx close, tclose). */
    if (file) {
        kernel32_change_closed(entry->object);
    }

    /* A search is FindClose's to end (PROVISIONAL: Windows 95 unmeasured). */
    if (entry != NULL && entry->type == Win32HandleFind) {
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return FALSE;
    }
    if (!handle_table_close(process_handles(), hObject)) {
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return FALSE;
    }

    /* Closing a file sets it to 0 too (Q55FILE 271), and a socket (Q114HND). */
    if (mapping || file || socket || sync) {
        thread_set_last_error(ERROR_SUCCESS);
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

    switch (entry->type) {
    case Win32HandleCharInput:
    case Win32HandleCharOutput:
    case Win32HandleConsoleInput:
    case Win32HandleConsoleOutput:
        return FILE_TYPE_CHAR;

    case Win32HandleFile: {
        /* Q69NAME dv ty: every device a character device but CLOCK$, whose type is unknown. */
        uint32_t device = ((const FileObject *) entry->object)->device;

        if (device == FILE_DEVICE_NONE) {
            return FILE_TYPE_DISK;
        }
        return device_name_is_character((device_name_t) device) ? FILE_TYPE_CHAR
                                                                : FILE_TYPE_UNKNOWN;
    }

    default:
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return FILE_TYPE_UNKNOWN;
    }
}

/*
 * Only a file has a size. Windows
 * 95 answers -1 with ERROR_INVALID_HANDLE for an object that is not a file,
 * and for a value that names nothing (Q42SYS filesize_map, filesize_bad); a
 * character device answering the same is PROVISIONAL. The high half is left
 * as it was.
 */
DWORD WINAPI k32_GetFileSize(DWORD hFile, DWORD *lpFileSizeHigh)
{
    FileObject *file = kernel32_file_of(hFile);

    if (file != NULL) {
        return kernel32_file_size(file, lpFileSizeHigh);
    }

    thread_set_last_error(ERROR_INVALID_HANDLE);

    return INVALID_FILE_SIZE;
}

static bool write_device(DWORD hFile, const void *lpBuffer, DWORD nNumberOfBytesToWrite,
                         uint32_t *written_out);
static bool read_device(DWORD hFile, void *lpBuffer, DWORD nNumberOfBytesToRead,
                        uint32_t *read_out);

/*
 * Q70FIO ovread and ovwrite: a call refused for its OVERLAPPED says it moved
 * nothing, through a count the program can be told it in.
 */
static void refuse_overlapped(DWORD hFile, DWORD *count)
{
    uint32_t none = 0;

    if (count != NULL) {
        (void) process_copy_out(count, &none, sizeof(none));
    }
    /* A handle that is closed is told as one, not the structure (Q114OVR). */
    thread_set_last_error(handle_table_find(process_handles(), hFile) == NULL
                              ? ERROR_INVALID_HANDLE
                              : ERROR_INVALID_PARAMETER);
}

static bool is_socket(DWORD hFile)
{
    const Win32HandleEntry *entry = handle_table_find(process_handles(), hFile);

    return entry != NULL && entry->type == Win32HandleSocket;
}

/* The same as recv() and send() on it, the errors too (Q114HND). */
static bool move_socket(DWORD hFile, bool write, void *bytes, uint32_t length, uint32_t *moved)
{
    uint32_t error = network_call_move(hFile, write, bytes, length, moved);

    thread_set_last_error(error);

    return error == 0;
}

/*
 * A socket's call with an OVERLAPPED, as Q114OVR has it. Without an event it
 * waits like any other, and leaves the count in the structure too. With one it
 * is still going on, whatever it moved already; but one for no bytes is over.
 */
static bool move_beside(DWORD hFile, bool write, void *bytes, uint32_t length, DWORD *count,
                        void *structure)
{
    uint32_t moved = 0;
    Overlapped overlapped;

    if (count == NULL || !process_copy_out(count, &moved, sizeof(moved))) {
        thread_set_last_error(count == NULL ? ERROR_INVALID_PARAMETER : ERROR_NOACCESS);
        return false;
    }
    if (length == 0) {
        return true;
    }
    if (!process_user_writable(structure, sizeof(overlapped)) ||
        !process_copy_in(&overlapped, structure, sizeof(overlapped)) ||
        !(write ? process_user_readable(bytes, length) : process_user_writable(bytes, length))) {
        thread_set_last_error(ERROR_NOACCESS);
        return false;
    }

    uint32_t *high = &((Overlapped *) structure)->internal_high;

    if (overlapped.event == 0) {
        return move_socket(hFile, write, bytes, length, &moved) &&
               process_copy_out(high, &moved, sizeof(moved)) &&
               process_copy_out(count, &moved, sizeof(moved));
    }

    PendingCall call = {
        .handle = hFile,
        .send = write,
        .bytes = (uint32_t) (uintptr_t) bytes,
        .length = length,
        .overlapped = (uint32_t) (uintptr_t) structure,
        .event = handle_table_find_object(process_handles(), overlapped.event, Win32HandleEvent)};
    uint32_t error = call.event == NULL ? ERROR_INVALID_HANDLE : network_call_start(&call);

    thread_set_last_error(error == 0 ? ERROR_IO_PENDING : error);

    return false;
}

/* A handle DuplicateHandle gave less access refuses as its open would (ADR-197). */
static bool refused_by_handle(DWORD hFile, bool write)
{
    if (kernel32_file_handle_allows(hFile, write)) {
        return false;
    }
    thread_set_last_error(ERROR_ACCESS_DENIED);

    return true;
}

/*
 * Why a handle that is no file and no stream cannot be read, written or
 * flushed: a driver's is a file to KERNEL32, opened for neither (Q111VW32 h).
 */
static DWORD no_stream_error(DWORD hFile)
{
    const Win32HandleEntry *entry = handle_table_find(process_handles(), hFile);

    return entry != NULL && entry->type == Win32HandleDriver ? ERROR_ACCESS_DENIED
                                                             : ERROR_INVALID_HANDLE;
}

BOOL WINAPI k32_WriteFile(DWORD hFile, const void *lpBuffer, DWORD nNumberOfBytesToWrite,
                          DWORD *lpNumberOfBytesWritten, void *lpOverlapped)
{
    /*
     * Overlapped I/O of anything but a socket is refused before anything else
     * happens, because a caller asking for it is asking for a completion this
     * profile will never deliver and must not be given a synchronous write
     * instead.
     */
    if (lpOverlapped != NULL && is_socket(hFile)) {
        return move_beside(hFile, true, (void *) (uintptr_t) lpBuffer, nNumberOfBytesToWrite,
                           lpNumberOfBytesWritten, lpOverlapped);
    }
    if (lpOverlapped != NULL) {
        refuse_overlapped(hFile, lpNumberOfBytesWritten);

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

    /* Q55FILE on_r, h2_locked: a write that fails has written nothing, and says so. */
    uint32_t written = 0;

    if (!process_copy_out(lpNumberOfBytesWritten, &written, sizeof(written))) {
        thread_set_last_error(ERROR_NOACCESS);

        return FALSE;
    }
    FileObject *file = kernel32_file_of(hFile);

    if (file != NULL && refused_by_handle(hFile, true)) {
        return FALSE;
    }
    if (is_socket(hFile)) {
        if (!move_socket(hFile, true, (void *) (uintptr_t) lpBuffer, nNumberOfBytesToWrite,
                         &written)) {
            return FALSE;
        }
    } else if (file != NULL ? !kernel32_file_write(file, lpBuffer, nNumberOfBytesToWrite, &written)
                            : !write_device(hFile, lpBuffer, nNumberOfBytesToWrite, &written)) {
        return FALSE;
    }

    if (!process_copy_out(lpNumberOfBytesWritten, &written, sizeof(written))) {
        thread_set_last_error(ERROR_NOACCESS);

        return FALSE;
    }

    return TRUE;
}

static bool write_device(DWORD hFile, const void *lpBuffer, DWORD nNumberOfBytesToWrite,
                         uint32_t *written_out)
{
    const Win32HandleEntry *entry = handle_table_find_char(process_handles(), hFile);

    if (entry == NULL) {
        thread_set_last_error(no_stream_error(hFile));

        return false;
    }

    /* A console's input is the wrong way, as stdin is (PROVISIONAL). */
    if (entry->type == Win32HandleConsoleInput) {
        thread_set_last_error(ERROR_ACCESS_DENIED);

        return false;
    }
    if (entry->type == Win32HandleConsoleOutput) {
        DWORD written = 0;
        bool ok = k32_console_write(entry->object, lpBuffer, nNumberOfBytesToWrite, &written);

        *written_out = written;

        return ok;
    }

    CharDevice *device = (CharDevice *) entry->object;
    const uint8_t *from = (const uint8_t *) lpBuffer;
    uint32_t written = 0;
    uint8_t chunk[IO_CHUNK_SIZE];

    /*
     * The device is always asked at least once, so a write of nothing still
     * learns which way the device points. The stdin handle is valid and
     * pointed the wrong way, which the contract leaves unclassified and real
     * Win32 calls access denied (ADR-015). Letting the device make that
     * distinction keeps the direction a property of the object rather than of
     * this list of checks.
     */
    do {
        uint32_t count = chunk_size(nNumberOfBytesToWrite - written);
        uint32_t accepted = 0;

        if (!process_copy_in(chunk, from + written, count)) {
            thread_set_last_error(ERROR_NOACCESS);

            return false;
        }

        if (char_device_write(device, chunk, count, &accepted) != CharDeviceOk) {
            thread_set_last_error(ERROR_ACCESS_DENIED);

            return false;
        }

        written += accepted;
    } while (written < nNumberOfBytesToWrite);

    *written_out = written;

    return true;
}

BOOL WINAPI k32_ReadFile(DWORD hFile, void *lpBuffer, DWORD nNumberOfBytesToRead,
                         DWORD *lpNumberOfBytesRead, void *lpOverlapped)
{
    /* The same order as WriteFile, for the same reasons (ADR-015, ADR-034). */
    if (lpOverlapped != NULL && is_socket(hFile)) {
        return move_beside(hFile, false, lpBuffer, nNumberOfBytesToRead, lpNumberOfBytesRead,
                           lpOverlapped);
    }
    if (lpOverlapped != NULL) {
        refuse_overlapped(hFile, lpNumberOfBytesRead);

        return FALSE;
    }

    if (lpNumberOfBytesRead == NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return FALSE;
    }

    /*
     * Cleared before anything else can fail, as Win32 does, so a caller that
     * ignores the result and trusts the count reads nothing rather than
     * whatever its variable held.
     */
    uint32_t read = 0;

    if (!process_copy_out(lpNumberOfBytesRead, &read, sizeof(read))) {
        thread_set_last_error(ERROR_NOACCESS);

        return FALSE;
    }

    if (lpBuffer == NULL && nNumberOfBytesToRead != 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return FALSE;
    }

    if (!process_user_writable(lpBuffer, nNumberOfBytesToRead)) {
        thread_set_last_error(ERROR_NOACCESS);

        return FALSE;
    }

    FileObject *file = kernel32_file_of(hFile);

    if (file != NULL && refused_by_handle(hFile, false)) {
        return FALSE;
    }
    if (is_socket(hFile)) {
        if (!move_socket(hFile, false, lpBuffer, nNumberOfBytesToRead, &read)) {
            return FALSE;
        }
    } else if (file != NULL ? !kernel32_file_read(file, lpBuffer, nNumberOfBytesToRead, &read)
                            : !read_device(hFile, lpBuffer, nNumberOfBytesToRead, &read)) {
        return FALSE;
    }

    /*
     * The end of the input is a success with a count of zero, which is how a
     * program reading redirected input learns it has all of it (ADR-034).
     */
    if (!process_copy_out(lpNumberOfBytesRead, &read, sizeof(read))) {
        thread_set_last_error(ERROR_NOACCESS);

        return FALSE;
    }

    return TRUE;
}

static bool read_device(DWORD hFile, void *lpBuffer, DWORD nNumberOfBytesToRead, uint32_t *read_out)
{
    const Win32HandleEntry *entry = handle_table_find_char(process_handles(), hFile);

    if (entry == NULL) {
        thread_set_last_error(no_stream_error(hFile));

        return false;
    }

    /* A screen buffer is the wrong way, as stdout is (PROVISIONAL). */
    if (entry->type == Win32HandleConsoleOutput) {
        thread_set_last_error(ERROR_ACCESS_DENIED);

        return false;
    }
    if (entry->type == Win32HandleConsoleInput) {
        DWORD read = 0;
        bool ok = k32_console_read(entry->object, lpBuffer, nNumberOfBytesToRead, &read, true);

        *read_out = read;

        return ok;
    }

    CharDevice *device = (CharDevice *) entry->object;
    uint8_t *to = (uint8_t *) lpBuffer;
    uint8_t chunk[IO_CHUNK_SIZE];
    uint32_t read = 0;

    /*
     * A chunk that comes back short is where the device stopped, so the loop
     * ends there and the program gets exactly what one read of the whole
     * length would have handed it. An output handle is refused by its device,
     * as stdin refuses a write.
     */
    for (;;) {
        uint32_t count = chunk_size(nNumberOfBytesToRead - read);
        uint32_t got = 0;

        if (char_device_read(device, chunk, count, &got) != CharDeviceOk) {
            thread_set_last_error(ERROR_ACCESS_DENIED);

            return false;
        }

        if (!process_copy_out(to + read, chunk, got)) {
            thread_set_last_error(ERROR_NOACCESS);

            return false;
        }

        read += got;

        if (got < count || read == nNumberOfBytesToRead) {
            break;
        }
    }

    *read_out = read;

    return true;
}

BOOL WINAPI k32_FlushFileBuffers(DWORD hFile)
{
    FileObject *file = kernel32_file_of(hFile);

    if (file != NULL) {
        return !refused_by_handle(hFile, true) && kernel32_file_flush(file);
    }

    const Win32HandleEntry *entry = handle_table_find_char(process_handles(), hFile);

    if (entry == NULL) {
        thread_set_last_error(no_stream_error(hFile));

        return FALSE;
    }

    /* A console holds nothing back (PROVISIONAL). */
    if (entry->type == Win32HandleConsoleInput || entry->type == Win32HandleConsoleOutput) {
        return TRUE;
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
    FileObject *file = kernel32_file_of(hFile);

    if (file != NULL) {
        return kernel32_file_seek(file, lDistanceToMove, lpDistanceToMoveHigh, dwMoveMethod);
    }

    const Win32HandleEntry *entry = handle_table_find_char(process_handles(), hFile);

    if (entry == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return INVALID_SET_FILE_POINTER;
    }

    /* A stream of characters has no position to move, in either direction (ADR-040). */
    thread_set_last_error(ERROR_INVALID_FUNCTION);

    return INVALID_SET_FILE_POINTER;
}

/*
 * A name on a drive no server offers answers as ADR-110 had every name
 * answer (PROVISIONAL): nothing there can be found, so opening anything is
 * ERROR_FILE_NOT_FOUND, and nothing made, so creating anything is
 * ERROR_ACCESS_DENIED. The standard handles are still what the calls on a
 * handle reach.
 */
#define CREATE_NEW 1U
#define CREATE_ALWAYS 2U
#define OPEN_EXISTING 3U
#define OPEN_ALWAYS 4U
#define HFILE_ERROR ((DWORD) 0xFFFFFFFF)
/* _llseek's last origin, the end of the file (FILE_END). */
#define LSEEK_ORIGIN_END 2U

#define GENERIC_READ 0x80000000U
#define GENERIC_WRITE 0x40000000U
#define FILE_SHARE_READ 0x00000001U
#define FILE_SHARE_WRITE 0x00000002U
#define FILE_ATTRIBUTE_NORMAL 0x00000080U

/* _lopen's share bits (OF_SHARE_*). */
#define OF_SHARE_MASK 0x70U
#define OF_SHARE_EXCLUSIVE 0x10U
#define OF_SHARE_DENY_WRITE 0x20U
#define OF_SHARE_DENY_READ 0x30U

/* The DOS attributes _lcreat gives a file it makes: read-only, hidden, system. */
#define LCREAT_ATTRIBUTES 0x07U

static bool path_readable(const char *path)
{
    char first;

    return path != NULL && process_copy_in(&first, path, 1);
}

/* What a name opens of the caller's console. */
typedef enum
{
    ConsoleNameNone,
    ConsoleNameInput,
    ConsoleNameOutput,
    /* CON opened to write: the screen buffer, which GetConsoleMode refuses. */
    ConsoleNameCon
} console_name_t;

/*
 * CONIN$ and CONOUT$ open the caller's console: its input, and the screen
 * buffer active as it is opened, with the last error kept (Q57CON `open`).
 * CON, bare, below a directory or with a dot after it, is the input when
 * opened to read and the screen buffer when opened to write (Q64CON open;
 * Q75FIO2 con); asked for neither it is the device Q69NAME's dv lines answer,
 * and asked for both too, 2 (Q75FIO2 con rw). The disposition plays no part
 * (Q75FIO2 cond).
 */
static console_name_t console_name(const char *lpFileName, DWORD access)
{
    char name[FILE_PATH_MAX];
    char found[DEVICE_NAME_SIZE];
    device_form_t form;
    DWORD asked = access & (GENERIC_READ | GENERIC_WRITE);

    if (process_user_string(name, sizeof(name), lpFileName) != UserAccessOk) {
        return ConsoleNameNone;
    }
    if (libk_strcasecmp(name, "CONIN$") == 0) {
        return ConsoleNameInput;
    }
    if (libk_strcasecmp(name, "CONOUT$") == 0) {
        return ConsoleNameOutput;
    }
    if (device_name_of(name, &form, found) != DeviceNameCon ||
        (form != DeviceFormBare && form != DeviceFormDirectory && form != DeviceFormDot) ||
        asked == 0 || asked == (GENERIC_READ | GENERIC_WRITE)) {
        return ConsoleNameNone;
    }

    return asked == GENERIC_READ ? ConsoleNameInput : ConsoleNameCon;
}

/*
 * With no console, CON, CONIN$ and CONOUT$ open nothing and leave the last
 * error alone (Q75FIO2 conn).
 */
static DWORD open_console(console_name_t name, void *lpSecurityAttributes)
{
    Console *console = process_console();
    bool input = name == ConsoleNameInput;
    uint32_t handle;

    if (console == NULL || console->ended) {
        return INVALID_HANDLE_VALUE;
    }
    if (input) {
        handle = handle_table_add(process_handles(), Win32HandleConsoleInput, console);
    } else {
        handle = handle_table_add(process_handles(), Win32HandleConsoleOutput, console->active);
    }
    if (handle == WIN32_HANDLE_NONE) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);

        return INVALID_HANDLE_VALUE;
    }
    if (input) {
        console_hold(console);
    } else {
        console_buffer_hold(console->active);
    }
    handle_table_set_inheritable(process_handles(), handle,
                                 k32_inherit_requested(lpSecurityAttributes));
    if (name == ConsoleNameCon) {
        handle_table_set_modeless(process_handles(), handle);
    }

    return handle;
}

DWORD WINAPI k32_CreateFileA(const char *lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode,
                             void *lpSecurityAttributes, DWORD dwCreationDisposition,
                             DWORD dwFlagsAndAttributes, DWORD hTemplateFile)
{
    DWORD handle;

    if (k32_open_driver(lpFileName, lpSecurityAttributes, &handle)) {
        return handle;
    }

    console_name_t console =
        path_readable(lpFileName) ? console_name(lpFileName, dwDesiredAccess) : ConsoleNameNone;

    if (console != ConsoleNameNone) {
        return open_console(console, lpSecurityAttributes);
    }
    if (kernel32_file_create(lpFileName, dwDesiredAccess, dwShareMode, lpSecurityAttributes,
                             dwCreationDisposition, dwFlagsAndAttributes, hTemplateFile, &handle)) {
        return handle;
    }
    if (!path_readable(lpFileName)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
    } else if (dwCreationDisposition == CREATE_NEW || dwCreationDisposition == CREATE_ALWAYS ||
               dwCreationDisposition == OPEN_ALWAYS) {
        thread_set_last_error(ERROR_ACCESS_DENIED);
    } else {
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
    }

    return INVALID_HANDLE_VALUE;
}

/*
 * Q70FIO lop: a file that is there opened for reading, writing or both, as
 * the mode's low bits say, and shared as its share bits say. The
 * compatibility mode shares as deny-none does: their "got" lines are the
 * same (PROVISIONAL past them); so does a share value _lopen has no name for
 * (share50), and a mode of 3 opens for both (mode3; PROVISIONAL). A
 * read-only file is not opened to write (ro_write 5), a name not there is 2
 * or 3 (missing, nodir); a success keeps the last error.
 */
DWORD WINAPI k32__lopen(const char *lpPathName, LONG iReadWrite)
{
    static const DWORD accesses[4] = {GENERIC_READ, GENERIC_WRITE, GENERIC_READ | GENERIC_WRITE,
                                      GENERIC_READ | GENERIC_WRITE};
    DWORD share;

    switch ((DWORD) iReadWrite & OF_SHARE_MASK) {
    case OF_SHARE_EXCLUSIVE:
        share = 0;
        break;
    case OF_SHARE_DENY_WRITE:
        share = FILE_SHARE_READ;
        break;
    case OF_SHARE_DENY_READ:
        share = FILE_SHARE_WRITE;
        break;
    default:
        share = FILE_SHARE_READ | FILE_SHARE_WRITE;
        break;
    }

    DWORD handle = k32_CreateFileA(lpPathName, accesses[(DWORD) iReadWrite & 3U], share, NULL,
                                   OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);

    return handle == INVALID_HANDLE_VALUE ? HFILE_ERROR : handle;
}

/*
 * Q70FIO lcr: a file made anew (the last error 0), or one that is there
 * emptied (183), keeping its own attributes (on_hidden), open for reading and
 * writing and shared as the compatibility mode shares; one it makes gets the
 * read-only, hidden and system bits given (new, attr 1 to 4). A file another
 * open holds for itself alone is refused (on_open_excl 32).
 */
DWORD WINAPI k32__lcreat(const char *lpPathName, LONG iAttribute)
{
    DWORD attributes = (DWORD) iAttribute & LCREAT_ATTRIBUTES;
    DWORD handle = k32_CreateFileA(lpPathName, GENERIC_READ | GENERIC_WRITE,
                                   FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, CREATE_ALWAYS,
                                   attributes != 0 ? attributes : FILE_ATTRIBUTE_NORMAL, 0);

    return handle == INVALID_HANDLE_VALUE ? HFILE_ERROR : handle;
}

/* The 16-bit names for ReadFile and WriteFile, as Win32 keeps them: a count, or HFILE_ERROR. */
DWORD WINAPI k32__lread(DWORD hFile, void *lpBuffer, DWORD uBytes)
{
    uint32_t read;
    FileObject *file = kernel32_file_of(hFile);

    if (lpBuffer == NULL && uBytes != 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return HFILE_ERROR;
    }
    if (file != NULL && refused_by_handle(hFile, false)) {
        return HFILE_ERROR;
    }
    if (file != NULL) {
        return kernel32_file_read(file, lpBuffer, uBytes, &read) ? read : HFILE_ERROR;
    }

    return read_device(hFile, lpBuffer, uBytes, &read) ? read : HFILE_ERROR;
}

/* Q70FIO: writing nothing to a file cuts it or grows it to the position, as DOS's write did. */
DWORD WINAPI k32__lwrite(DWORD hFile, const char *lpBuffer, DWORD uBytes)
{
    uint32_t written;
    FileObject *file = kernel32_file_of(hFile);

    if (lpBuffer == NULL && uBytes != 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return HFILE_ERROR;
    }
    if (file != NULL && refused_by_handle(hFile, true)) {
        return HFILE_ERROR;
    }
    if (file != NULL && uBytes == 0) {
        return kernel32_file_set_end(file) ? 0 : HFILE_ERROR;
    }
    if (file != NULL) {
        return kernel32_file_write(file, lpBuffer, uBytes, &written) ? written : HFILE_ERROR;
    }

    return write_device(hFile, lpBuffer, uBytes, &written) ? written : HFILE_ERROR;
}

/*
 * Q70FIO seek_origin3: an origin past the end's is refused with the last
 * error left alone, where SetFilePointer says 87 (only 3 was measured).
 */
DWORD WINAPI k32__llseek(DWORD hFile, LONG lOffset, LONG iOrigin)
{
    if ((DWORD) iOrigin > LSEEK_ORIGIN_END) {
        return HFILE_ERROR;
    }

    return k32_SetFilePointer(hFile, lOffset, NULL, (DWORD) iOrigin);
}

DWORD WINAPI k32__lclose(DWORD hFile)
{
    return k32_CloseHandle(hFile) ? 0 : HFILE_ERROR;
}

/*
 * The 16-bit calls for blocks past 64 KiB. In Win32 a count is 32 bits
 * anyway, and Windows 95 exports these at the addresses of _lread and
 * _lwrite (Q70FIO hwrite_at4, hread100: the same answers).
 */
DWORD WINAPI k32__hread(DWORD hFile, void *lpBuffer, LONG lBytes)
{
    return k32__lread(hFile, lpBuffer, (DWORD) lBytes);
}

DWORD WINAPI k32__hwrite(DWORD hFile, const char *lpBuffer, LONG lBytes)
{
    return k32__lwrite(hFile, lpBuffer, (DWORD) lBytes);
}

/*
 * A handle that names no file names a character device or nothing. A device
 * has no end, no locks, no times and no file information: Windows 95 answers
 * those calls on a device as an invalid function (PROVISIONAL), and on a
 * value that names nothing as an invalid handle.
 */
static BOOL not_for_devices(DWORD hFile)
{
    thread_set_last_error(handle_table_find_char(process_handles(), hFile) != NULL
                              ? ERROR_INVALID_FUNCTION
                              : ERROR_INVALID_HANDLE);

    return FALSE;
}

BOOL WINAPI k32_SetEndOfFile(DWORD hFile)
{
    FileObject *file = kernel32_file_of(hFile);

    if (file != NULL && refused_by_handle(hFile, true)) {
        return FALSE;
    }

    return file != NULL ? kernel32_file_set_end(file) : not_for_devices(hFile);
}

BOOL WINAPI k32_LockFile(DWORD hFile, DWORD dwFileOffsetLow, DWORD dwFileOffsetHigh,
                         DWORD nNumberOfBytesToLockLow, DWORD nNumberOfBytesToLockHigh)
{
    FileObject *file = kernel32_file_of(hFile);

    return file != NULL
               ? kernel32_file_lock(file, dwFileOffsetLow, dwFileOffsetHigh,
                                    nNumberOfBytesToLockLow, nNumberOfBytesToLockHigh, true)
               : not_for_devices(hFile);
}

BOOL WINAPI k32_UnlockFile(DWORD hFile, DWORD dwFileOffsetLow, DWORD dwFileOffsetHigh,
                           DWORD nNumberOfBytesToUnlockLow, DWORD nNumberOfBytesToUnlockHigh)
{
    FileObject *file = kernel32_file_of(hFile);

    return file != NULL
               ? kernel32_file_lock(file, dwFileOffsetLow, dwFileOffsetHigh,
                                    nNumberOfBytesToUnlockLow, nNumberOfBytesToUnlockHigh, false)
               : not_for_devices(hFile);
}

BOOL WINAPI k32_GetFileInformationByHandle(DWORD hFile, void *lpFileInformation)
{
    FileObject *file = kernel32_file_of(hFile);

    return file != NULL ? kernel32_file_information(file, lpFileInformation)
                        : not_for_devices(hFile);
}

BOOL WINAPI k32_SetFileTime(DWORD hFile, const void *lpCreationTime, const void *lpLastAccessTime,
                            const void *lpLastWriteTime)
{
    FileObject *file = kernel32_file_of(hFile);

    if (file != NULL && refused_by_handle(hFile, true)) {
        return FALSE;
    }

    return file != NULL
               ? kernel32_file_set_times(file, lpCreationTime, lpLastAccessTime, lpLastWriteTime)
               : not_for_devices(hFile);
}

BOOL WINAPI k32_GetFileTime(DWORD hFile, FILETIME *lpCreationTime, FILETIME *lpLastAccessTime,
                            FILETIME *lpLastWriteTime)
{
    FileObject *file = kernel32_file_of(hFile);

    return file != NULL
               ? kernel32_file_times(file, lpCreationTime, lpLastAccessTime, lpLastWriteTime)
               : not_for_devices(hFile);
}

/* No handle here is a pipe. */
BOOL WINAPI k32_PeekNamedPipe(DWORD hNamedPipe, void *lpBuffer, DWORD nBufferSize,
                              DWORD *lpBytesRead, DWORD *lpTotalBytesAvail,
                              DWORD *lpBytesLeftThisMessage)
{
    (void) lpBuffer;
    (void) nBufferSize;
    (void) lpBytesRead;
    (void) lpTotalBytesAvail;
    (void) lpBytesLeftThisMessage;

    return not_for_devices(hNamedPipe);
}

/*
 * Windows 95 makes anonymous pipes; there are none here, so the call is
 * refused as if memory had run out (PROVISIONAL).
 */
BOOL WINAPI k32_CreatePipe(DWORD *hReadPipe, DWORD *hWritePipe, void *lpPipeAttributes, DWORD nSize)
{
    (void) hReadPipe;
    (void) hWritePipe;
    (void) lpPipeAttributes;
    (void) nSize;

    thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);

    return FALSE;
}
