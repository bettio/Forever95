/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Mappings of files on C: (ADR-201), as Q70FIO's map phase and Q74MAP
 * measured them: a page takes the file's bytes until it is first used; what
 * is written through a view reaches the file at its flush, its unmap and its
 * process's end, and never at the mapping's close; the mapping holds its
 * file; views keep Windows 95's offsets and protections. The program starts
 * itself as a child to see a view written back as its process ends.
 */

#include "app_checks.h"
#include "app_support.h"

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

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode,
                                                 void *lpSecurityAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) unsigned long __stdcall SetFilePointer(void *hFile, long lDistanceToMove,
                                                             long *lpDistanceToMoveHigh,
                                                             unsigned long dwMoveMethod);
__declspec(dllimport) unsigned long __stdcall GetFileSize(void *hFile,
                                                          unsigned long *lpFileSizeHigh);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) int __stdcall MoveFileA(const char *lpExistingFileName,
                                              const char *lpNewFileName);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName,
                                                     void *lpSecurityAttributes);
__declspec(dllimport) int __stdcall RemoveDirectoryA(const char *lpPathName);
__declspec(dllimport) void *__stdcall CreateFileMappingA(void *hFile, void *lpAttributes,
                                                        unsigned long flProtect,
                                                        unsigned long dwMaximumSizeHigh,
                                                        unsigned long dwMaximumSizeLow,
                                                        const char *lpName);
__declspec(dllimport) void *__stdcall MapViewOfFile(void *hFileMappingObject,
                                                   unsigned long dwDesiredAccess,
                                                   unsigned long dwFileOffsetHigh,
                                                   unsigned long dwFileOffsetLow,
                                                   unsigned long dwNumberOfBytesToMap);
__declspec(dllimport) int __stdcall FlushViewOfFile(const void *lpBaseAddress,
                                                    unsigned long dwNumberOfBytesToFlush);
__declspec(dllimport) int __stdcall UnmapViewOfFile(const void *lpBaseAddress);
__declspec(dllimport) unsigned long __stdcall VirtualQuery(const void *lpAddress,
                                                           MEMORY_BASIC_INFORMATION *lpBuffer,
                                                           unsigned long dwLength);
__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 0x1UL
#define FILE_SHARE_WRITE 0x2UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define FILE_BEGIN 0UL
#define INFINITE 0xFFFFFFFFUL
#define PAGE_NOACCESS 0x01UL
#define PAGE_READONLY 0x02UL
#define PAGE_READWRITE 0x04UL
#define PAGE_WRITECOPY 0x08UL
#define FILE_MAP_COPY 0x0001UL
#define FILE_MAP_WRITE 0x0002UL
#define FILE_MAP_READ 0x0004UL
#define MEM_COMMIT 0x1000UL
#define MEM_PRIVATE 0x20000UL
#define ERROR_ACCESS_DENIED 5UL
#define ERROR_NOT_ENOUGH_MEMORY 8UL
#define ERROR_SHARING_VIOLATION 32UL
#define ERROR_INVALID_PARAMETER 87UL
#define ERROR_INVALID_ADDRESS 487UL
#define ERROR_FILE_INVALID 1006UL

#define RW (GENERIC_READ | GENERIC_WRITE)
#define SHARE_BOTH (FILE_SHARE_READ | FILE_SHARE_WRITE)
#define CHILD_EXIT 0x77UL
#define CHILD_FAILED 0x78UL
/* A last error no call here sets, to see it kept. */
#define KEPT 0xF00DUL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static unsigned char fill_block[512];

/* A file made anew, size bytes of one value, left open for reading and writing. */
static void *make_file(const char *name, unsigned long size, unsigned char value)
{
    void *file;
    unsigned long written;
    unsigned long i;

    for (i = 0; i < sizeof(fill_block); i++) {
        fill_block[i] = value;
    }
    CALL(file = CreateFileA(name, RW, SHARE_BOTH, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0));
    while (file != INVALID_HANDLE_VALUE && size > 0) {
        unsigned long count = size < sizeof(fill_block) ? size : sizeof(fill_block);

        CALL(WriteFile(file, fill_block, count, &written, 0));
        size -= count;
    }

    return file;
}

/* One byte written where asked, through the handle, the mapping's own or not. */
static int write_at(void *file, unsigned long where, unsigned char byte)
{
    unsigned long written = 0;
    int ok;

    CALL(SetFilePointer(file, (long) where, 0, FILE_BEGIN));
    CALL(ok = WriteFile(file, &byte, 1, &written, 0));

    return ok && written == 1;
}

/* A byte of a file as another open reads it, or -1. */
static int file_byte(const char *name, unsigned long where)
{
    unsigned char byte = 0;
    unsigned long got = 0;
    void *file;

    CALL(file = CreateFileA(name, GENERIC_READ, SHARE_BOTH, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                            0));
    if (file == INVALID_HANDLE_VALUE) {
        return -1;
    }
    CALL(SetFilePointer(file, (long) where, 0, FILE_BEGIN));
    CALL(ReadFile(file, &byte, 1, &got, 0));
    CALL(CloseHandle(file));

    return got == 1 ? (int) byte : -1;
}

static unsigned char *map_whole(void *mapping, unsigned long access)
{
    unsigned char *view;

    CALL(view = MapViewOfFile(mapping, access, 0, 0, 0));

    return view;
}

/* A refusal and its error, the error set to KEPT before the call. */
#define REFUSED_WITH(expression, error) (SetLastError(KEPT), (expression) == 0 && GetLastError() == (error))

/*
 * Q74MAP fill: written after the mapping, before any view, the bytes are in
 * the view; once a page is read, a later write is not, while an untouched
 * page still takes it.
 */
static int check_fill(void)
{
    void *file = make_file("C:\\MAPF\\FILL.DAT", 8192, 'A');
    void *mapping;
    unsigned char *view;
    int right;

    CALL(mapping = CreateFileMappingA(file, 0, PAGE_READWRITE, 0, 0, 0));
    right = mapping != 0 && write_at(file, 0, 'X');
    view = mapping != 0 ? map_whole(mapping, FILE_MAP_WRITE) : 0;
    right = right && view != 0 && view[0] == 'X';
    right = right && write_at(file, 1, 'Z') && write_at(file, 4097, 'Y');
    right = right && view[1] == 'A' && view[4097] == 'Y';
    if (view != 0) {
        CALL(UnmapViewOfFile(view));
    }
    if (mapping != 0) {
        CALL(CloseHandle(mapping));
    }
    CALL(CloseHandle(file));

    return right && file_byte("C:\\MAPF\\FILL.DAT", 1) == 'Z';
}

/*
 * Q70FIO map: an empty file at size 0 is 1006; a larger size grows the file
 * through a handle that writes and is refused with 5 through one that only
 * reads; PAGE_READWRITE needs a handle that writes, and every protection one
 * that reads (87); PAGE_WRITECOPY goes through a reading one.
 */
static int check_sizes(void)
{
    void *file = make_file("C:\\MAPF\\EMPTY.DAT", 0, 0);
    void *mapping;
    void *reader;
    void *writer;
    unsigned long size;
    int right;

    right = REFUSED_WITH(CreateFileMappingA(file, 0, PAGE_READONLY, 0, 0, 0), ERROR_FILE_INVALID);
    CALL(CloseHandle(file));

    file = make_file("C:\\MAPF\\SIZE.DAT", 100, 'S');
    CALL(mapping = CreateFileMappingA(file, 0, PAGE_READWRITE, 0, 5000, 0));
    CALL(size = GetFileSize(file, 0));
    right = right && mapping != 0 && size == 5000;
    if (mapping != 0) {
        CALL(CloseHandle(mapping));
    }
    CALL(CloseHandle(file));

    file = make_file("C:\\MAPF\\SIZE2.DAT", 100, 'S');
    CALL(CloseHandle(file));
    CALL(reader = CreateFileA("C:\\MAPF\\SIZE2.DAT", GENERIC_READ, SHARE_BOTH, 0, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, 0));
    CALL(writer = CreateFileA("C:\\MAPF\\SIZE2.DAT", GENERIC_WRITE, SHARE_BOTH, 0, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, 0));
    right = right && REFUSED_WITH(CreateFileMappingA(reader, 0, PAGE_READONLY, 0, 5000, 0),
                                  ERROR_ACCESS_DENIED);
    CALL(size = GetFileSize(reader, 0));
    right = right && size == 100;
    right = right && REFUSED_WITH(CreateFileMappingA(reader, 0, PAGE_READWRITE, 0, 0, 0),
                                  ERROR_INVALID_PARAMETER);
    right = right && REFUSED_WITH(CreateFileMappingA(writer, 0, PAGE_READONLY, 0, 0, 0),
                                  ERROR_INVALID_PARAMETER);
    CALL(mapping = CreateFileMappingA(reader, 0, PAGE_WRITECOPY, 0, 0, 0));
    right = right && mapping != 0;
    if (mapping != 0) {
        CALL(CloseHandle(mapping));
    }
    CALL(CloseHandle(reader));
    CALL(CloseHandle(writer));

    return right;
}

/*
 * Q74MAP unflushed: a view's writes are not in the file until its unmap,
 * the mapping's handle closed first or not; FlushViewOfFile writes them,
 * 0 meaning the view's end, a length past the view refused with 487; a
 * write past the file's end stays out of it (Q74MAP tail).
 */
static int check_write_back(void)
{
    void *file = make_file("C:\\MAPF\\BACK.DAT", 100, 'K');
    void *mapping;
    unsigned char *view;
    unsigned long size;
    int right;

    CALL(mapping = CreateFileMappingA(file, 0, PAGE_READWRITE, 0, 0, 0));
    view = mapping != 0 ? map_whole(mapping, FILE_MAP_WRITE) : 0;
    if (view == 0) {
        return 0;
    }
    view[10] = 'U';
    right = file_byte("C:\\MAPF\\BACK.DAT", 10) == 'K';
    CALL(CloseHandle(mapping));
    right = right && file_byte("C:\\MAPF\\BACK.DAT", 10) == 'K';
    CALL(UnmapViewOfFile(view));
    right = right && file_byte("C:\\MAPF\\BACK.DAT", 10) == 'U';
    CALL(CloseHandle(file));

    file = make_file("C:\\MAPF\\FLUSH.DAT", 100, 'F');
    CALL(mapping = CreateFileMappingA(file, 0, PAGE_READWRITE, 0, 0, 0));
    view = mapping != 0 ? map_whole(mapping, FILE_MAP_WRITE) : 0;
    if (view == 0) {
        return 0;
    }
    view[5] = 'G';
    view[200] = 'T';
    right = right && FlushViewOfFile(view, 0) && file_byte("C:\\MAPF\\FLUSH.DAT", 5) == 'G';
    CALL(size = GetFileSize(file, 0));
    right = right && size == 100;
    right = right && REFUSED_WITH(FlushViewOfFile(view, 101), ERROR_INVALID_ADDRESS);
    right = right && REFUSED_WITH(UnmapViewOfFile(view + 1), ERROR_INVALID_ADDRESS);
    CALL(UnmapViewOfFile(view));
    CALL(CloseHandle(mapping));
    CALL(CloseHandle(file));

    return right;
}

/*
 * Q74MAP held: with only the mapping left, the file is still open: deleted or
 * moved 5, opened alone 32; once the mapping is closed it goes.
 */
static int check_held(void)
{
    void *file = make_file("C:\\MAPF\\HELD.DAT", 100, 'H');
    void *mapping;
    void *again;
    unsigned char *view;
    int right;

    CALL(mapping = CreateFileMappingA(file, 0, PAGE_READWRITE, 0, 0, 0));
    view = mapping != 0 ? map_whole(mapping, FILE_MAP_WRITE) : 0;
    CALL(CloseHandle(file));
    if (view == 0) {
        return 0;
    }
    right = REFUSED_WITH(DeleteFileA("C:\\MAPF\\HELD.DAT"), ERROR_ACCESS_DENIED);
    right = right && REFUSED_WITH(MoveFileA("C:\\MAPF\\HELD.DAT", "C:\\MAPF\\HELD2.DAT"),
                                  ERROR_ACCESS_DENIED);
    SetLastError(KEPT);
    CALL(again = CreateFileA("C:\\MAPF\\HELD.DAT", GENERIC_READ, 0, 0, OPEN_EXISTING,
                             FILE_ATTRIBUTE_NORMAL, 0));
    right = right && again == INVALID_HANDLE_VALUE && GetLastError() == ERROR_SHARING_VIOLATION;
    CALL(UnmapViewOfFile(view));
    right = right && REFUSED_WITH(DeleteFileA("C:\\MAPF\\HELD.DAT"), ERROR_ACCESS_DENIED);
    CALL(CloseHandle(mapping));
    CALL(right = right && DeleteFileA("C:\\MAPF\\HELD.DAT"));

    return right;
}

static int query_is(const void *address, const void *base, const void *allocation,
                    unsigned long region, unsigned long protect)
{
    MEMORY_BASIC_INFORMATION info;
    unsigned long answer;

    CALL(answer = VirtualQuery(address, &info, sizeof(info)));

    return answer == sizeof(info) && info.BaseAddress == base &&
           info.AllocationBase == allocation && info.AllocationProtect == PAGE_NOACCESS &&
           info.RegionSize == region && info.State == MEM_COMMIT && info.Protect == protect &&
           info.Type == MEM_PRIVATE;
}

/*
 * Q74MAP offsets and query: an offset off the 64 KiB granules is 87; one at
 * or past the end, or a view reaching past it, 8; FILE_MAP_WRITE on a
 * read-only mapping 87. A view's page is committed and private, its
 * allocation the view, PAGE_NOACCESS the allocation's protection, its own the
 * mapping's, and the region runs to the view's end.
 */
static int check_views(void)
{
    void *file = make_file("C:\\MAPF\\VIEW.DAT", 0x18000UL, 'V');
    void *mapping;
    void *reading;
    unsigned char *view;
    unsigned char *read_view;
    int right;

    CALL(mapping = CreateFileMappingA(file, 0, PAGE_READWRITE, 0, 0, 0));
    CALL(reading = CreateFileMappingA(file, 0, PAGE_READONLY, 0, 0, 0));
    if (mapping == 0 || reading == 0) {
        return 0;
    }
    right = REFUSED_WITH(MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0x1000UL, 0),
                         ERROR_INVALID_PARAMETER);
    right = right && REFUSED_WITH(MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0x20000UL, 0),
                                  ERROR_NOT_ENOUGH_MEMORY);
    right = right && REFUSED_WITH(MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0x10000UL, 0x9000UL),
                                  ERROR_NOT_ENOUGH_MEMORY);
    right = right && REFUSED_WITH(MapViewOfFile(reading, FILE_MAP_WRITE, 0, 0, 0),
                                  ERROR_INVALID_PARAMETER);

    CALL(view = MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0x10000UL, 0x8000UL));
    CALL(read_view = MapViewOfFile(reading, FILE_MAP_READ, 0, 0, 0));
    right = right && view != 0 && read_view != 0 &&
            query_is(view + 0x1234, view + 0x1000, view, 0x7000UL, PAGE_READWRITE) &&
            query_is(read_view, read_view, read_view, 0x18000UL, PAGE_READONLY);
    if (view != 0) {
        CALL(UnmapViewOfFile(view));
    }
    if (read_view != 0) {
        CALL(UnmapViewOfFile(read_view));
    }
    CALL(CloseHandle(reading));
    CALL(CloseHandle(mapping));
    CALL(CloseHandle(file));

    return right;
}

/* The child: a view written and left mapped as its process ends. */
static void child_exits_mapped(void)
{
    void *file = CreateFileA("C:\\MAPF\\EXIT.DAT", RW, SHARE_BOTH, 0, OPEN_EXISTING,
                             FILE_ATTRIBUTE_NORMAL, 0);
    void *mapping = file != INVALID_HANDLE_VALUE
                        ? CreateFileMappingA(file, 0, PAGE_READWRITE, 0, 0, 0)
                        : 0;
    unsigned char *view = mapping != 0 ? MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : 0;

    if (view == 0) {
        ExitProcess(CHILD_FAILED);
    }
    view[30] = 'E';
    ExitProcess(CHILD_EXIT);
}

/* Q74MAP unflushed child_exited: the view is in the file once the child's wait returns. */
static int check_exit(void)
{
    static char line[] = "\"C:\\APP.EXE\" /child";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 0;
    unsigned long i;
    void *file = make_file("C:\\MAPF\\EXIT.DAT", 100, 'k');
    int ok;

    CALL(CloseHandle(file));
    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    CALL(ok = CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process));
    if (!ok) {
        return 0;
    }
    CALL(WaitForSingleObject(process.hProcess, INFINITE));
    CALL(GetExitCodeProcess(process.hProcess, &code));
    CALL(CloseHandle(process.hThread));
    CALL(CloseHandle(process.hProcess));

    return code == CHILD_EXIT && file_byte("C:\\MAPF\\EXIT.DAT", 30) == 'E';
}

/*
 * Q74MAP prot and copy: a PAGE_WRITECOPY mapping's read view is read-only to
 * VirtualQuery and refuses FILE_MAP_WRITE; a FILE_MAP_COPY view writes, and
 * its writes never reach the file, flushed or unmapped.
 */
static int check_copy(void)
{
    void *file = make_file("C:\\MAPF\\COPY.DAT", 100, 'F');
    void *reader;
    void *mapping;
    unsigned char *view;
    unsigned char *copy;
    int right;

    CALL(CloseHandle(file));
    CALL(reader = CreateFileA("C:\\MAPF\\COPY.DAT", GENERIC_READ, SHARE_BOTH, 0, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, 0));
    CALL(mapping = CreateFileMappingA(reader, 0, PAGE_WRITECOPY, 0, 0, 0));
    if (mapping == 0) {
        return 0;
    }
    view = map_whole(mapping, FILE_MAP_READ);
    right = view != 0 && query_is(view, view, view, 0x1000UL, PAGE_READONLY);
    right = right && REFUSED_WITH(MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0),
                                  ERROR_INVALID_PARAMETER);
    copy = map_whole(mapping, FILE_MAP_COPY);
    right = right && copy != 0;
    if (copy != 0) {
        copy[5] = 'C';
        CALL(right = right && FlushViewOfFile(copy, 0));
        right = right && query_is(copy, copy, copy, 0x1000UL, PAGE_READWRITE);
        CALL(UnmapViewOfFile(copy));
    }
    if (view != 0) {
        CALL(UnmapViewOfFile(view));
    }
    CALL(CloseHandle(mapping));
    CALL(CloseHandle(reader));

    return right && file_byte("C:\\MAPF\\COPY.DAT", 5) == 'F';
}

/*
 * ReadFile into a view goes through the view's own addresses, as Windows
 * 95's does: the page counts as used, so a later write to the file is not in
 * it, and as written, so its unmap writes it back.
 */
static int check_read_into(void)
{
    void *source = make_file("C:\\MAPF\\SRC.DAT", 64, 'R');
    void *file = make_file("C:\\MAPF\\INTO.DAT", 4096, 'I');
    void *mapping;
    unsigned char *view;
    unsigned long got = 0;
    int right;

    CALL(mapping = CreateFileMappingA(file, 0, PAGE_READWRITE, 0, 0, 0));
    view = mapping != 0 ? map_whole(mapping, FILE_MAP_WRITE) : 0;
    if (view == 0) {
        return 0;
    }
    CALL(SetFilePointer(source, 0, 0, FILE_BEGIN));
    CALL(right = ReadFile(source, view + 100, 10, &got, 0) && got == 10);
    right = right && write_at(file, 101, 'W') && view[101] == 'R';
    CALL(UnmapViewOfFile(view));
    CALL(CloseHandle(mapping));
    CALL(CloseHandle(file));
    CALL(CloseHandle(source));

    return right && file_byte("C:\\MAPF\\INTO.DAT", 105) == 'R';
}

/*
 * Q74MAP twomaps: a second mapping of the open shows the first view's
 * unflushed write, at an address of its own, and nothing written after.
 */
static int check_two_maps(void)
{
    void *file = make_file("C:\\MAPF\\TWO.DAT", 8192, 'S');
    void *first;
    void *second;
    unsigned char *one;
    unsigned char *two;
    int right;

    CALL(first = CreateFileMappingA(file, 0, PAGE_READWRITE, 0, 0, 0));
    one = first != 0 ? map_whole(first, FILE_MAP_WRITE) : 0;
    if (one == 0) {
        return 0;
    }
    one[100] = 'Q';
    CALL(second = CreateFileMappingA(file, 0, PAGE_READWRITE, 0, 0, 0));
    two = second != 0 ? map_whole(second, FILE_MAP_WRITE) : 0;
    right = two != 0 && two != one && two[100] == 'Q';
    one[200] = 'W';
    right = right && two != 0 && two[200] == 'S';
    if (two != 0) {
        CALL(UnmapViewOfFile(two));
    }
    if (second != 0) {
        CALL(CloseHandle(second));
    }
    CALL(UnmapViewOfFile(one));
    CALL(CloseHandle(first));
    CALL(CloseHandle(file));

    return right;
}

static int is_child(void)
{
    const char *line = GetCommandLineA();

    for (; *line != '\0'; line++) {
        if (line[0] == '/' && line[1] == 'c' && line[2] == 'h' && line[3] == 'i' &&
            line[4] == 'l' && line[5] == 'd') {
            return 1;
        }
    }

    return 0;
}

static void remove_files(void)
{
    static const char *const names[] = {
        "C:\\MAPF\\FILL.DAT",  "C:\\MAPF\\EMPTY.DAT", "C:\\MAPF\\SIZE.DAT", "C:\\MAPF\\SIZE2.DAT",
        "C:\\MAPF\\BACK.DAT",  "C:\\MAPF\\FLUSH.DAT", "C:\\MAPF\\VIEW.DAT", "C:\\MAPF\\EXIT.DAT",
        "C:\\MAPF\\COPY.DAT",  "C:\\MAPF\\SRC.DAT",   "C:\\MAPF\\INTO.DAT", "C:\\MAPF\\TWO.DAT",
    };
    unsigned long i;

    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        CALL(DeleteFileA(names[i]));
    }
    CALL(RemoveDirectoryA("C:\\MAPF"));
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (is_child()) {
        child_exits_mapped();
    }

    CALL(CreateDirectoryA("C:\\MAPF", 0));
    if (check_fill()) {
        checks |= APP_MAPFILE_FILL;
    }
    if (check_sizes()) {
        checks |= APP_MAPFILE_SIZES;
    }
    if (check_write_back()) {
        checks |= APP_MAPFILE_WRITE_BACK;
    }
    if (check_held()) {
        checks |= APP_MAPFILE_HELD;
    }
    if (check_views()) {
        checks |= APP_MAPFILE_VIEWS;
    }
    if (check_exit()) {
        checks |= APP_MAPFILE_EXIT;
    }
    if (check_copy()) {
        checks |= APP_MAPFILE_COPY;
    }
    if (check_read_into()) {
        checks |= APP_MAPFILE_READ_INTO;
    }
    if (check_two_maps()) {
        checks |= APP_MAPFILE_TWO_MAPS;
    }
    remove_files();
    if (stack_balanced) {
        checks |= APP_MAPFILE_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
