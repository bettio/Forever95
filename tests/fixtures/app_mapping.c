/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Anonymous file mappings, with the answers Q42SYS saw Windows 95 give: two
 * views of one mapping at one address in the shared arena, each counted and
 * unmapped in turn, a named one made twice and opened, the refusals, and the
 * view that keeps the memory after the handle is closed. It reports what it
 * found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall CreateFileMappingA(void *hFile, void *lpAttributes,
                                                         unsigned long flProtect,
                                                         unsigned long dwMaximumSizeHigh,
                                                         unsigned long dwMaximumSizeLow,
                                                         const char *lpName);
__declspec(dllimport) void *__stdcall OpenFileMappingA(unsigned long dwDesiredAccess,
                                                       int bInheritHandle, const char *lpName);
__declspec(dllimport) void *__stdcall MapViewOfFile(void *hFileMappingObject,
                                                    unsigned long dwDesiredAccess,
                                                    unsigned long dwFileOffsetHigh,
                                                    unsigned long dwFileOffsetLow,
                                                    unsigned long dwNumberOfBytesToMap);
__declspec(dllimport) int __stdcall FlushViewOfFile(const void *lpBaseAddress,
                                                    unsigned long dwNumberOfBytesToFlush);
__declspec(dllimport) int __stdcall UnmapViewOfFile(const void *lpBaseAddress);
__declspec(dllimport) unsigned long __stdcall GetFileSize(void *hFile,
                                                          unsigned long *lpFileSizeHigh);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall IsBadReadPtr(const void *lp, unsigned long ucb);
__declspec(dllimport) int __stdcall IsBadWritePtr(void *lp, unsigned long ucb);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

typedef struct
{
    void *BaseAddress;
    void *AllocationBase;
    unsigned long AllocationProtect;
    unsigned long RegionSize;
    unsigned long State;
    unsigned long Protect;
    unsigned long Type;
} MEMORY_BASIC_INFORMATION;

__declspec(dllimport) unsigned long __stdcall VirtualQuery(const void *lpAddress,
                                                           MEMORY_BASIC_INFORMATION *lpBuffer,
                                                           unsigned long dwLength);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define PAGE_NOACCESS 0x01UL
#define PAGE_READONLY 0x02UL
#define PAGE_READWRITE 0x04UL
#define FILE_MAP_WRITE 0x0002UL
#define MEM_COMMIT 0x1000UL
#define MEM_PRIVATE 0x20000UL
#define ERROR_NOT_ENOUGH_MEMORY 8UL
#define FILE_MAP_ALL_ACCESS 0x000F001FUL
#define ERROR_INVALID_HANDLE 6UL
#define ERROR_INVALID_PARAMETER 87UL
#define ERROR_INVALID_NAME 123UL
#define ERROR_ALREADY_EXISTS 183UL
#define ERROR_INVALID_ADDRESS 487UL
#define SHARED_VIEWS_BASE 0x80400000UL
#define KEPT 0xF00DUL
#define LARGE_COUNT 3
#define LARGE_SIZE 0xA00000UL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* Q42SYS anon: made with the error 0, mapped twice at one place in the shared arena. */
static int anonymous_right(void **mapping_out, unsigned char **view_out)
{
    void *mapping;
    unsigned char *first;
    unsigned char *second;
    unsigned long made_error;

    SetLastError(KEPT);
    CALL(mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, 65536, 0));
    made_error = GetLastError();
    CALL(first = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0));
    CALL(second = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0));
    if (mapping == 0 || made_error != 0 || first == 0 || second != first ||
        (unsigned long) first < SHARED_VIEWS_BASE) {
        return 0;
    }

    first[0] = 'B';
    first[65535] = 'Z';
    *mapping_out = mapping;
    *view_out = first;

    return second[0] == 'B' && second[65535] == 'Z' && second[1] == 0 &&
           !IsBadWritePtr(first, 65536);
}

/* Q42SYS flush, unmap2, unmap2_again, unmap_bad and unmap1: each view is counted at its place. */
static int views_right(unsigned char *view)
{
    int flushed;
    int unmapped;
    int again;
    int third;
    int bad;
    unsigned long third_error;

    CALL(flushed = FlushViewOfFile(view, 0));
    CALL(unmapped = UnmapViewOfFile(view));
    CALL(again = UnmapViewOfFile(view));
    SetLastError(KEPT);
    CALL(third = UnmapViewOfFile(view));
    third_error = GetLastError();
    CALL(bad = UnmapViewOfFile((void *) 0x12345678UL));

    return flushed && unmapped && again && !third && third_error == ERROR_INVALID_ADDRESS &&
           !bad && GetLastError() == ERROR_INVALID_ADDRESS;
}

/* Q42SYS filesize_map, anon_zero, and a handle that is no file (PROVISIONAL). */
static int refusals_right(void *mapping)
{
    unsigned long size;
    void *empty;
    unsigned long empty_error;
    void *from_handle;

    SetLastError(KEPT);
    CALL(size = GetFileSize(mapping, 0));
    if (size != 0xFFFFFFFFUL || GetLastError() != ERROR_INVALID_HANDLE) {
        return 0;
    }

    CALL(empty = CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, 0, 0));
    empty_error = GetLastError();
    CALL(from_handle = CreateFileMappingA((void *) 0x1234, 0, PAGE_READWRITE, 0, 4096, 0));

    return empty == 0 && empty_error == ERROR_INVALID_PARAMETER && from_handle == 0 &&
           GetLastError() == ERROR_INVALID_HANDLE;
}

/* A refusal and its error, the error set to KEPT before the call. */
static int refused_with(void *answer, unsigned long error)
{
    return answer == 0 && GetLastError() == error;
}

/*
 * Q74MAP offsets and query, memory alone too: an offset off the 64 KiB
 * granules is 87, one at the end or a view reaching past it 8, FILE_MAP_WRITE
 * on a PAGE_READONLY mapping 87; a view answers VirtualQuery as a committed,
 * private allocation of its own, PAGE_NOACCESS as its allocation's
 * protection, to its end.
 */
static int offsets_right(void)
{
    MEMORY_BASIC_INFORMATION info;
    void *mapping;
    void *reading;
    unsigned char *view;
    unsigned long answer;
    int right;

    CALL(mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, 0x20000UL, 0));
    CALL(reading = CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READONLY, 0, 4096, 0));
    if (mapping == 0 || reading == 0) {
        return 0;
    }
    SetLastError(KEPT);
    CALL(view = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0x1000UL, 0));
    right = refused_with(view, ERROR_INVALID_PARAMETER);
    SetLastError(KEPT);
    CALL(view = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0x20000UL, 0));
    right = right && refused_with(view, ERROR_NOT_ENOUGH_MEMORY);
    SetLastError(KEPT);
    CALL(view = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0x10000UL, 0x10001UL));
    right = right && refused_with(view, ERROR_NOT_ENOUGH_MEMORY);
    SetLastError(KEPT);
    CALL(view = MapViewOfFile(reading, FILE_MAP_WRITE, 0, 0, 0));
    right = right && refused_with(view, ERROR_INVALID_PARAMETER);

    CALL(view = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0x10000UL, 0));
    right = right && view != 0;
    if (view != 0) {
        CALL(answer = VirtualQuery(view + 0x10, &info, sizeof(info)));
        right = right && answer == sizeof(info) && info.BaseAddress == view &&
                info.AllocationBase == view && info.AllocationProtect == PAGE_NOACCESS &&
                info.RegionSize == 0x10000UL && info.State == MEM_COMMIT &&
                info.Protect == PAGE_READWRITE && info.Type == MEM_PRIVATE;
        CALL(UnmapViewOfFile(view));
    }
    CALL(CloseHandle(reading));
    CALL(CloseHandle(mapping));

    return right;
}

/* Q42SYS named, named2, open and open_missing; an event cannot take the name. */
static int named_right(void)
{
    void *first;
    void *second;
    void *opened;
    void *missing;
    void *event;
    unsigned char *one;
    unsigned char *two;
    unsigned long first_error;
    unsigned long second_error;
    unsigned long opened_error;
    unsigned long missing_error;
    int right;

    SetLastError(KEPT);
    CALL(first = CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, 4096, "W95T_MAP"));
    first_error = GetLastError();
    CALL(second = CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, 8192, "W95T_MAP"));
    second_error = GetLastError();
    SetLastError(KEPT);
    CALL(opened = OpenFileMappingA(FILE_MAP_ALL_ACCESS, 0, "W95T_MAP"));
    opened_error = GetLastError();
    CALL(missing = OpenFileMappingA(FILE_MAP_ALL_ACCESS, 0, "W95T_NONE"));
    missing_error = GetLastError();
    CALL(event = CreateEventA(0, 1, 0, "W95T_MAP"));

    right = first != 0 && first_error == 0 && second != 0 && second != first &&
            second_error == ERROR_ALREADY_EXISTS && opened != 0 && opened_error == KEPT &&
            missing == 0 && missing_error == ERROR_INVALID_NAME && event == 0 &&
            GetLastError() == ERROR_INVALID_HANDLE;
    if (!right) {
        return 0;
    }

    one = MapViewOfFile(first, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    two = MapViewOfFile(opened, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    one[100] = 'n';
    right = one != 0 && two == one && two[100] == 'n' && UnmapViewOfFile(one) &&
            UnmapViewOfFile(two);

    return right && CloseHandle(first) && CloseHandle(second) && CloseHandle(opened);
}

/*
 * Q42SYS close_map: closing a mapping sets the error to 0. A view outlives
 * the handle, and once the last one goes the memory is no program's.
 */
static int close_right(void *mapping, unsigned char *view)
{
    unsigned char *kept;
    int closed;

    CALL(kept = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0));
    SetLastError(KEPT);
    CALL(closed = CloseHandle(mapping));
    if (!closed || GetLastError() != 0 || kept != view || kept[0] != 'B' || IsBadReadPtr(kept, 1)) {
        return 0;
    }

    return UnmapViewOfFile(kept) && IsBadReadPtr(kept, 1) && IsBadReadPtr((void *) 0x80000000UL, 4);
}

/*
 * Three mappings of 10 MB held at once, each at a place of its own, which a
 * program that maps its data files whole asks for.
 */
static int large_right(void)
{
    void *mappings[LARGE_COUNT];
    unsigned char *views[LARGE_COUNT];
    int right = 1;
    int i;

    for (i = 0; i < LARGE_COUNT; i++) {
        views[i] = 0;
        CALL(mappings[i] =
                 CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, LARGE_SIZE, 0));
        if (mappings[i] != 0) {
            CALL(views[i] = MapViewOfFile(mappings[i], FILE_MAP_ALL_ACCESS, 0, 0, 0));
        }
        if (views[i] != 0) {
            views[i][0] = (unsigned char) (i + 1);
            views[i][LARGE_SIZE - 1UL] = (unsigned char) (i + 11);
        }
    }
    for (i = 0; i < LARGE_COUNT; i++) {
        right = right && views[i] != 0 && views[i][0] == i + 1 &&
                views[i][LARGE_SIZE - 1UL] == i + 11 && UnmapViewOfFile(views[i]);
        right = CloseHandle(mappings[i]) && right;
    }

    return right;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *mapping = 0;
    unsigned char *view = 0;
    void *left;

    if (anonymous_right(&mapping, &view)) {
        checks |= APP_MAPPING_ANONYMOUS;
    }
    if (view != 0 && views_right(view)) {
        checks |= APP_MAPPING_VIEWS;
    }
    if (mapping != 0 && refusals_right(mapping)) {
        checks |= APP_MAPPING_REFUSALS;
    }
    if (named_right()) {
        checks |= APP_MAPPING_NAMED;
    }
    if (mapping != 0 && close_right(mapping, view)) {
        checks |= APP_MAPPING_CLOSE;
    }
    if (offsets_right()) {
        checks |= APP_MAPPING_OFFSETS;
    }
    if (large_right()) {
        checks |= APP_MAPPING_LARGE;
    }
    if (stack_balanced) {
        checks |= APP_MAPPING_STACK_BALANCE;
    }

    /* One left open and mapped, for the reap to give back. */
    left = CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, 4096, "W95T_LEFT");
    MapViewOfFile(left, FILE_MAP_ALL_ACCESS, 0, 0, 0);

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
