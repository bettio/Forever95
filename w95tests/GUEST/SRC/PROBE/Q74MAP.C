/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * Mappings of files II: what Q70FIO's map phase left open.
 *
 * A console program with no window. It works only inside C:\W95T\TMP\Q74,
 * which it empties and makes first and removes last. Every call is made with
 * the last error set to a sentinel, and a line says "err=keep" when the call
 * left it alone. Bytes are printed in hex; a file of N bytes holds "ABC..."
 * unless a line says otherwise.
 *
 *   - fill: when a view gets the file's bytes: written with WriteFile after
 *     the mapping and before the view; after the view but before a page was
 *     touched; two views of one mapping; two mappings of one file;
 *   - unflushed: a view written and never flushed, then unmapped and closed
 *     in each order, and by a child (this program with /q74kid) that exits
 *     with its view still mapped: whether the file got the byte;
 *   - tail: a byte written past the file's end, inside its last page, then
 *     flushed: the file's size;
 *   - held: what the file allows once its handle is closed and only the
 *     mapping holds it, and after the mapping's close;
 *   - offsets: views of a 128 KiB mapping at offsets and sizes in and past it;
 *   - prot: the PAGE_EXECUTE protections on a file, their views, and a
 *     FILE_MAP_COPY view written and flushed;
 *   - query: VirtualQuery on file, anonymous and read-only views;
 *   - answers: FlushViewOfFile and UnmapViewOfFile given an address inside a
 *     view, past it, or in no view, and whether their answers are zero.
 */

#include "PROBE.H"

#define Q74_ID "Q74MAP"
#define Q74_TMP "C:\\W95T\\TMP"
#define Q74_WORK "C:\\W95T\\TMP\\Q74"
#define Q74_SENTINEL 0xDEADUL
#define Q74_KID "/q74kid"
#define Q74_RW (GENERIC_READ | GENERIC_WRITE)
#define Q74_SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE)
#define Q74_WAIT_MS 8000

static char q74_paths[3][MAX_PATH];
static BYTE q74_data[4096];
static char q74_field[32];

/* ---- helpers --------------------------------------------------------------- */

static const char *q74_at(DWORD slot, const char *name)
{
    lstrcpyA(q74_paths[slot], Q74_WORK "\\");
    lstrcatA(q74_paths[slot], name);
    return q74_paths[slot];
}

static void q74_arm(void)
{
    SetLastError(Q74_SENTINEL);
}

static void q74_err_as(const char *key, DWORD error)
{
    if (error == Q74_SENTINEL) {
        probe_str(key, "keep");
    } else {
        probe_u32(key, error);
    }
}

static void q74_answer(const char *label, long result)
{
    DWORD error = GetLastError();

    probe_start("ans");
    probe_str("f", label);
    probe_s32("r", result);
    q74_err_as("err", error);
    probe_end();
}

/* Zero or not: Windows 95 answers some of these calls with pointers of its own. */
static void q74_nonzero(const char *label, DWORD result)
{
    DWORD error = GetLastError();

    probe_start("nz");
    probe_str("f", label);
    probe_u32("nz", result != 0);
    q74_err_as("err", error);
    probe_end();
}

static const char *q74_hex(BYTE value)
{
    static const char table[] = "0123456789ABCDEF";

    q74_field[0] = table[value >> 4];
    q74_field[1] = table[value & 0xF];
    q74_field[2] = '\0';
    return q74_field;
}

/* A byte of a view, or "bad" when it cannot be read. */
static void q74_view_byte(const char *label, const BYTE *view, DWORD offset)
{
    int readable = view != NULL && !IsBadReadPtr(view + offset, 1);
    BYTE value = readable ? view[offset] : 0;

    probe_start("vb");
    probe_str("c", label);
    probe_str("b", readable ? q74_hex(value) : "bad");
    probe_end();
}

/* A file of @p count bytes: "ABC..." in the first 4 KiB, "abc..." after. */
static void q74_make(const char *name, DWORD count)
{
    HANDLE file;
    DWORD index;
    DWORD done = 0;
    DWORD written;

    SetFileAttributesA(q74_at(0, name), FILE_ATTRIBUTE_NORMAL);
    file = CreateFileA(q74_at(0, name), Q74_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                       NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    while (done < count) {
        DWORD chunk = count - done < sizeof(q74_data) ? count - done : sizeof(q74_data);

        for (index = 0; index < chunk; index++) {
            q74_data[index] = (BYTE) ((done + index < 4096 ? 'A' : 'a') + (done + index) % 26);
        }
        written = 0;
        if (!WriteFile(file, q74_data, chunk, &written, NULL) || written == 0) {
            break;
        }
        done += written;
    }
    CloseHandle(file);
}

static void q74_remove(const char *name)
{
    SetFileAttributesA(q74_at(0, name), FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(q74_at(0, name));
}

static HANDLE q74_open(const char *name, DWORD access)
{
    return CreateFileA(q74_at(0, name), access, Q74_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
}

/* One byte of a file through a handle of its own, "none" past its end. */
static void q74_file_byte(const char *label, const char *name, DWORD offset)
{
    HANDLE file = q74_open(name, GENERIC_READ);
    BYTE value = 0;
    DWORD got = 0;
    DWORD size = 0xFFFFFFFF;

    if (file != INVALID_HANDLE_VALUE) {
        size = GetFileSize(file, NULL);
        SetFilePointer(file, (LONG) offset, NULL, FILE_BEGIN);
        ReadFile(file, &value, 1, &got, NULL);
        CloseHandle(file);
    }
    probe_start("fb");
    probe_str("c", label);
    probe_str("b", got == 1 ? q74_hex(value) : "none");
    probe_s32("size", (long) size);
    probe_end();
}

static void q74_write_at(HANDLE file, DWORD offset, BYTE value)
{
    DWORD written = 0;

    SetFilePointer(file, (LONG) offset, NULL, FILE_BEGIN);
    WriteFile(file, &value, 1, &written, NULL);
}

static void q74_wipe(void)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    char child[MAX_PATH];

    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(Q74_WORK "\\*.*", &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
                lstrcpyA(child, Q74_WORK "\\");
                lstrcatA(child, found.cFileName);
                SetFileAttributesA(child, FILE_ATTRIBUTE_NORMAL);
                DeleteFileA(child);
            }
            probe_zero(&found, sizeof(found));
        } while (FindNextFileA(find, &found));
        FindClose(find);
    }
    RemoveDirectoryA(Q74_WORK);
}

/* ---- the child ---------------------------------------------------------------- */

/* Writes 'K' at 30 through a view of KID.DAT and exits with the view still mapped. */
static void q74_child(void)
{
    HANDLE file = q74_open("KID.DAT", Q74_RW);
    HANDLE mapping = NULL;
    BYTE *view = NULL;

    if (file != INVALID_HANDLE_VALUE) {
        mapping = CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL);
    }
    if (mapping != NULL) {
        view = (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0);
    }
    if (view != NULL) {
        view[30] = 'K';
    }
    ExitProcess(view != NULL ? 0x74 : 0x75);
}

/* ---- fill ------------------------------------------------------------------- */

static void q74_fill(void)
{
    HANDLE file;
    HANDLE mapping;
    HANDLE second;
    BYTE *view;
    BYTE *other;

    probe_phase("fill");

    /* 1: written after the mapping is made, before any view. */
    q74_make("fill1.dat", 8192);
    file = q74_open("fill1.dat", Q74_RW);
    mapping = file != INVALID_HANDLE_VALUE
                  ? CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL)
                  : NULL;
    view = NULL;
    if (mapping != NULL) {
        q74_write_at(file, 0, 'X');
        q74_write_at(file, 4096, 'Y');
        view = (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0);
    }
    q74_view_byte("before_view_p0", view, 0);
    q74_view_byte("before_view_p1", view, 4096);
    if (view != NULL) {
        UnmapViewOfFile(view);
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }

    /* 2: written after the view, page 0 touched first, page 1 not. */
    q74_make("fill2.dat", 8192);
    file = q74_open("fill2.dat", Q74_RW);
    mapping = file != INVALID_HANDLE_VALUE
                  ? CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL)
                  : NULL;
    view = mapping != NULL ? (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    q74_view_byte("touched_p0", view, 0);
    if (view != NULL) {
        q74_write_at(file, 1, 'Z');
        q74_write_at(file, 4097, 'Y');
    }
    q74_view_byte("after_write_p0", view, 1);
    q74_view_byte("after_write_p1", view, 4097);

    /* 3: two views of the one mapping. */
    other = mapping != NULL ? (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    probe_start("twoviews");
    probe_u32("ok", other != NULL);
    probe_u32("same", other == view);
    probe_end();
    if (view != NULL) {
        view[100] = 'Q';
    }
    q74_view_byte("other_view", other, 100);
    if (other != NULL) {
        UnmapViewOfFile(other);
    }

    /* 4: a second mapping of the same file, made after the first view was written. */
    second = file != INVALID_HANDLE_VALUE
                 ? CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL)
                 : NULL;
    other = second != NULL ? (BYTE *) MapViewOfFile(second, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    probe_start("twomaps");
    probe_u32("ok", other != NULL);
    probe_u32("same_view", other != NULL && other == view);
    probe_end();
    q74_view_byte("second_map", other, 100);
    if (other != NULL && view != NULL) {
        view[200] = 'W';
    }
    q74_view_byte("second_map_later", other, 200);
    if (other != NULL) {
        UnmapViewOfFile(other);
    }
    if (second != NULL) {
        CloseHandle(second);
    }
    if (view != NULL) {
        UnmapViewOfFile(view);
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    q74_file_byte("fill2_after", "fill2.dat", 100);
    q74_remove("fill1.dat");
    q74_remove("fill2.dat");
}

/* ---- unflushed ---------------------------------------------------------------- */

/* A 100-byte file mapped and written at 10 ('U'), never flushed; @p order says what closes when. */
static void q74_unflushed_case(const char *label, int order)
{
    HANDLE file;
    HANDLE mapping;
    BYTE *view;

    q74_make("unf.dat", 100);
    file = q74_open("unf.dat", Q74_RW);
    mapping = file != INVALID_HANDLE_VALUE
                  ? CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL)
                  : NULL;
    view = mapping != NULL ? (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    if (view == NULL) {
        probe_start("unf");
        probe_str("c", label);
        probe_u32("ok", 0);
        probe_end();
        if (mapping != NULL) {
            CloseHandle(mapping);
        }
        if (file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
        }
        q74_remove("unf.dat");
        return;
    }
    view[10] = 'U';
    if (order == 0) {
        UnmapViewOfFile(view);
        q74_file_byte("unmapped", "unf.dat", 10);
        CloseHandle(mapping);
        q74_file_byte("map_closed", "unf.dat", 10);
        CloseHandle(file);
    } else if (order == 1) {
        CloseHandle(mapping);
        q74_file_byte("map_closed_first", "unf.dat", 10);
        UnmapViewOfFile(view);
        q74_file_byte("then_unmapped", "unf.dat", 10);
        CloseHandle(file);
    } else {
        CloseHandle(file);
        q74_file_byte("file_closed_first", "unf.dat", 10);
        UnmapViewOfFile(view);
        CloseHandle(mapping);
    }
    q74_file_byte(label, "unf.dat", 10);
    q74_remove("unf.dat");
}

static void q74_unflushed(void)
{
    PROCESS_INFORMATION process;
    DWORD code = 0xFFFFFFFF;

    probe_phase("unflushed");
    q74_unflushed_case("order_view_map_file", 0);
    q74_unflushed_case("order_map_view_file", 1);
    q74_unflushed_case("order_file_view_map", 2);

    q74_make("KID.DAT", 100);
    if (probe_spawn_self(Q74_KID, &process)) {
        if (WaitForSingleObject(process.hProcess, Q74_WAIT_MS) != WAIT_OBJECT_0) {
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, Q74_WAIT_MS);
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    probe_start("kid");
    probe_hex("code", code);
    probe_end();
    q74_file_byte("child_exited", "KID.DAT", 30);
    q74_remove("KID.DAT");
}

/* ---- tail ------------------------------------------------------------------- */

static void q74_tail(void)
{
    HANDLE file;
    HANDLE mapping;
    BYTE *view;

    probe_phase("tail");
    q74_make("tail.dat", 100);
    file = q74_open("tail.dat", Q74_RW);
    mapping = file != INVALID_HANDLE_VALUE
                  ? CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL)
                  : NULL;
    view = mapping != NULL ? (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    if (view != NULL && !IsBadWritePtr(view + 200, 1)) {
        view[200] = 'T';
        q74_arm();
        q74_answer("flush_tail", (long) (FlushViewOfFile(view, 0) != 0));
        probe_start("tailsize");
        probe_s32("size", (long) GetFileSize(file, NULL));
        probe_end();
    } else {
        probe_start("tailsize");
        probe_str("size", "unwritable");
        probe_end();
    }
    if (view != NULL) {
        UnmapViewOfFile(view);
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    q74_file_byte("tail_closed", "tail.dat", 200);
    q74_remove("tail.dat");
}

/* ---- held ------------------------------------------------------------------- */

static void q74_held(void)
{
    HANDLE file;
    HANDLE mapping;
    HANDLE again;
    BYTE *view;

    probe_phase("held");
    q74_make("held.dat", 100);
    file = q74_open("held.dat", Q74_RW);
    mapping = file != INVALID_HANDLE_VALUE
                  ? CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL)
                  : NULL;
    view = mapping != NULL ? (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    probe_start("mapped");
    probe_u32("ok", view != NULL);
    probe_end();
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    if (view != NULL) {
        q74_arm();
        q74_answer("move", (long) MoveFileA(q74_at(0, "held.dat"), q74_at(1, "held2.dat")));
        MoveFileA(q74_at(0, "held2.dat"), q74_at(1, "held.dat"));
        q74_arm();
        again = CreateFileA(q74_at(0, "held.dat"), GENERIC_READ, 0, NULL, OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL, NULL);
        q74_answer("open_excl", (long) (again != INVALID_HANDLE_VALUE));
        if (again != INVALID_HANDLE_VALUE) {
            CloseHandle(again);
        }
        q74_arm();
        again = CreateFileA(q74_at(0, "held.dat"), Q74_RW, Q74_SHARE_ALL, NULL, OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL, NULL);
        q74_answer("open_rw", (long) (again != INVALID_HANDLE_VALUE));
        if (again != INVALID_HANDLE_VALUE) {
            CloseHandle(again);
        }
        q74_arm();
        q74_answer("readonly", (long) SetFileAttributesA(q74_at(0, "held.dat"),
                                                         FILE_ATTRIBUTE_READONLY));
        SetFileAttributesA(q74_at(0, "held.dat"), FILE_ATTRIBUTE_NORMAL);
        q74_arm();
        q74_answer("delete", (long) DeleteFileA(q74_at(0, "held.dat")));
        q74_view_byte("after_tries", view, 0);
        UnmapViewOfFile(view);
    }
    q74_arm();
    q74_answer("delete_unmapped", (long) DeleteFileA(q74_at(0, "held.dat")));
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    q74_arm();
    q74_answer("delete_closed", (long) DeleteFileA(q74_at(0, "held.dat")));
    q74_remove("held.dat");
    q74_remove("held2.dat");

    /* CREATE_ALWAYS over a file only a mapping holds. */
    q74_make("held3.dat", 100);
    file = q74_open("held3.dat", Q74_RW);
    mapping = file != INVALID_HANDLE_VALUE
                  ? CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL)
                  : NULL;
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    if (mapping != NULL) {
        q74_arm();
        again = CreateFileA(q74_at(0, "held3.dat"), Q74_RW, Q74_SHARE_ALL, NULL, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, NULL);
        q74_answer("always", (long) (again != INVALID_HANDLE_VALUE));
        if (again != INVALID_HANDLE_VALUE) {
            probe_start("always_size");
            probe_s32("size", (long) GetFileSize(again, NULL));
            probe_end();
            CloseHandle(again);
        }
        CloseHandle(mapping);
    }
    q74_remove("held3.dat");
}

/* ---- offsets ----------------------------------------------------------------- */

static void q74_view_try(const char *label, HANDLE mapping, DWORD access, DWORD offset,
                         DWORD size)
{
    BYTE *view;

    q74_arm();
    view = (BYTE *) MapViewOfFile(mapping, access, 0, offset, size);
    q74_answer(label, (long) (view != NULL));
    if (view != NULL) {
        UnmapViewOfFile(view);
    }
}

static void q74_offsets(void)
{
    HANDLE file;
    HANDLE mapping;
    HANDLE anonymous;

    probe_phase("offsets");
    q74_make("big.dat", 0x20000);
    file = q74_open("big.dat", Q74_RW);
    mapping = file != INVALID_HANDLE_VALUE
                  ? CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL)
                  : NULL;
    if (mapping != NULL) {
        q74_view_try("f_0", mapping, FILE_MAP_READ, 0, 0);
        q74_view_try("f_4k", mapping, FILE_MAP_READ, 0x1000, 0);
        q74_view_try("f_64k", mapping, FILE_MAP_READ, 0x10000, 0);
        q74_view_try("f_end", mapping, FILE_MAP_READ, 0x20000, 0);
        q74_view_try("f_past", mapping, FILE_MAP_READ, 0x30000, 0);
        q74_view_try("f_0_over", mapping, FILE_MAP_READ, 0, 0x20001);
        q74_view_try("f_64k_over", mapping, FILE_MAP_READ, 0x10000, 0x10001);
        q74_view_try("f_64k_one", mapping, FILE_MAP_READ, 0x10000, 1);
        CloseHandle(mapping);
    }
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    q74_remove("big.dat");

    anonymous = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 0x20000, NULL);
    if (anonymous != NULL) {
        q74_view_try("a_4k", anonymous, FILE_MAP_READ, 0x1000, 0);
        q74_view_try("a_64k", anonymous, FILE_MAP_READ, 0x10000, 0);
        q74_view_try("a_end", anonymous, FILE_MAP_READ, 0x20000, 0);
        q74_view_try("a_write_ro", anonymous, FILE_MAP_WRITE, 0, 0);
        CloseHandle(anonymous);
    }
    anonymous = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READONLY, 0, 0x1000, NULL);
    if (anonymous != NULL) {
        q74_view_try("a_ro_write", anonymous, FILE_MAP_WRITE, 0, 0);
        q74_view_try("a_ro_read", anonymous, FILE_MAP_READ, 0, 0);
        CloseHandle(anonymous);
    }
}

/* ---- prot ------------------------------------------------------------------- */

static void q74_query_line(const char *label, const BYTE *view, const BYTE *address)
{
    MEMORY_BASIC_INFORMATION memory;
    DWORD got;

    probe_zero(&memory, sizeof(memory));
    got = VirtualQuery(address, &memory, sizeof(memory));
    /* Two lines: one would pass the trace writer's 120 characters. */
    probe_start("vq");
    probe_str("c", label);
    probe_u32("r", got != 0);
    probe_str("base", (const BYTE *) memory.BaseAddress == address ? "addr" : "other");
    probe_str("alloc", (const BYTE *) memory.AllocationBase == view
                           ? "view"
                           : (memory.AllocationBase == NULL ? "null" : "other"));
    probe_hex("aprot", memory.AllocationProtect);
    probe_end();
    probe_start("vq2");
    probe_str("c", label);
    probe_hex("region", memory.RegionSize);
    probe_hex("state", memory.State);
    probe_hex("prot", memory.Protect);
    probe_hex("type", memory.Type);
    probe_end();
}

static void q74_prot_one(const char *label, DWORD protect)
{
    HANDLE file;
    HANDLE mapping;
    BYTE *view;
    DWORD error;
    static const DWORD accesses[3] = {FILE_MAP_READ, FILE_MAP_WRITE, FILE_MAP_ALL_ACCESS};
    static const char *const names[3] = {"read", "write", "all"};
    DWORD index;

    q74_make("prot.dat", 100);
    file = q74_open("prot.dat", Q74_RW);
    q74_arm();
    mapping = file != INVALID_HANDLE_VALUE ? CreateFileMappingA(file, NULL, protect, 0, 0, NULL)
                                           : NULL;
    error = GetLastError();
    probe_start("mp");
    probe_str("c", label);
    probe_u32("ok", mapping != NULL);
    q74_err_as("err", error);
    probe_end();
    for (index = 0; mapping != NULL && index < 3; index++) {
        q74_arm();
        view = (BYTE *) MapViewOfFile(mapping, accesses[index], 0, 0, 0);
        error = GetLastError();
        probe_start("pv");
        probe_str("c", label);
        probe_str("a", names[index]);
        probe_u32("ok", view != NULL);
        q74_err_as("err", error);
        probe_end();
        if (view != NULL) {
            q74_query_line(names[index], view, view);
            UnmapViewOfFile(view);
        }
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    q74_remove("prot.dat");
}

static void q74_prot(void)
{
    HANDLE file;
    HANDLE mapping;
    BYTE *view;

    probe_phase("prot");
    q74_prot_one("exec", PAGE_EXECUTE);
    q74_prot_one("exec_r", PAGE_EXECUTE_READ);
    q74_prot_one("exec_rw", PAGE_EXECUTE_READWRITE);
    q74_prot_one("wcopy", PAGE_WRITECOPY);

    /* A copy-on-write view of a read-only handle, written and flushed. */
    q74_make("copy.dat", 100);
    file = q74_open("copy.dat", GENERIC_READ);
    mapping = file != INVALID_HANDLE_VALUE
                  ? CreateFileMappingA(file, NULL, PAGE_WRITECOPY, 0, 0, NULL)
                  : NULL;
    q74_arm();
    view = mapping != NULL ? (BYTE *) MapViewOfFile(mapping, FILE_MAP_COPY, 0, 0, 0) : NULL;
    q74_answer("copy_view", (long) (view != NULL));
    if (view != NULL) {
        q74_query_line("copy", view, view);
        if (!IsBadWritePtr(view + 5, 1)) {
            view[5] = 'C';
            q74_arm();
            q74_answer("copy_flush", (long) (FlushViewOfFile(view, 0) != 0));
        } else {
            q74_answer("copy_unwritable", 0);
        }
        q74_view_byte("copy_view_5", view, 5);
        UnmapViewOfFile(view);
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    q74_file_byte("copy_file_5", "copy.dat", 5);
    q74_remove("copy.dat");
}

/* ---- query and answers -------------------------------------------------------- */

static void q74_query(void)
{
    HANDLE file;
    HANDLE mapping;
    HANDLE anonymous;
    BYTE *view;
    BYTE *reader;
    BYTE *anon_view;

    probe_phase("query");
    q74_make("query.dat", 8192);
    file = q74_open("query.dat", Q74_RW);
    mapping = file != INVALID_HANDLE_VALUE
                  ? CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL)
                  : NULL;
    view = mapping != NULL ? (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    reader = mapping != NULL ? (BYTE *) MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0) : NULL;
    if (view != NULL) {
        q74_query_line("file_rw", view, view);
        q74_query_line("file_page2", view, view + 4096);
    }
    if (reader != NULL) {
        q74_query_line("file_read", reader, reader);
    }
    anonymous = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 8192, NULL);
    anon_view = anonymous != NULL
                    ? (BYTE *) MapViewOfFile(anonymous, FILE_MAP_WRITE, 0, 0, 0)
                    : NULL;
    if (anon_view != NULL) {
        q74_query_line("anon", anon_view, anon_view);
    }

    probe_phase("answers");
    if (view != NULL) {
        q74_arm();
        q74_nonzero("flush_inside", FlushViewOfFile(view + 10, 0));
        q74_arm();
        q74_nonzero("flush_past", FlushViewOfFile(view, 0x20000));
        q74_arm();
        q74_nonzero("flush_one", FlushViewOfFile(view + 5, 1));
        q74_arm();
        q74_nonzero("flush_file", FlushViewOfFile(view, 0));
        q74_arm();
        q74_nonzero("unmap_inside", UnmapViewOfFile(view + 10));
    }
    q74_arm();
    q74_nonzero("flush_none", FlushViewOfFile(q74_data, 0));
    if (anon_view != NULL) {
        q74_arm();
        q74_nonzero("flush_anon", FlushViewOfFile(anon_view, 0));
        q74_arm();
        q74_nonzero("unmap_anon", UnmapViewOfFile(anon_view));
    }
    if (reader != NULL) {
        q74_arm();
        q74_nonzero("unmap_reader", UnmapViewOfFile(reader));
    }
    if (view != NULL) {
        q74_arm();
        q74_nonzero("unmap_file", UnmapViewOfFile(view));
    }
    if (anonymous != NULL) {
        CloseHandle(anonymous);
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    q74_remove("query.dat");
}

/* ---- the entry -------------------------------------------------------------- */

void w95t_entry(void)
{
    BOOL made;
    DWORD error;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    if (probe_has_argument(Q74_KID)) {
        q74_child();
    }
    probe_begin(Q74_ID);
    CreateDirectoryA(Q74_TMP, NULL);
    q74_wipe();
    q74_arm();
    made = CreateDirectoryA(Q74_WORK, NULL);
    error = GetLastError();
    probe_start("work");
    probe_u32("made", made != 0);
    q74_err_as("err", error);
    probe_end();
    probe_check(made, "work directory");
    if (made) {
        q74_fill();
        q74_unflushed();
        q74_tail();
        q74_held();
        q74_offsets();
        q74_prot();
        q74_query();
        probe_phase("cleanup");
        q74_wipe();
        probe_start("cleanup");
        probe_u32("gone", GetFileAttributesA(Q74_WORK) == 0xFFFFFFFF);
        probe_end();
        RemoveDirectoryA(Q74_TMP);
    }
    probe_finish();
}
