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
 * What run 9's Q90LOAD2 and run 11's Q97LOAD3 left of loading and of a
 * mapping's end, as Windows 95 answers it. One entry, Q100LOAD, in
 * C:\W95T\TMP\Q100L:
 *
 *   - alt: LOAD_WITH_ALTERED_SEARCH_PATH for a DLL whose one import lies
 *     only beside this program (Q97LOAD3 had it beside the DLL, or in both
 *     places), from the folder TSTRUN starts probes in, from this program's
 *     folder and from the DLL's own, by a relative path and with forward
 *     slashes; and the same DLL loaded plainly. The DLL is Q90D19.DLL
 *     rewritten as Q97LOAD3 rewrote it: its one import names Q90D20.DLL,
 *     each function Q90D20, and its entry point is 0, so no code of it runs.
 *     Q90's DLLs log their attaches and detaches into the shared block
 *     Q90SHARE; the line says which file the import was bound to;
 *   - term: run 9 found a view written back when TerminateProcess ended its
 *     writer. Here: whether the bytes are in the file as soon as
 *     TerminateProcess has returned, before the process is waited for (1);
 *     a writer that ends itself with TerminateProcess (2); and a writer whose
 *     view shares a named mapping this program keeps a view of, ended by
 *     TerminateProcess (3) or ExitProcess (4): whether the file has the bytes
 *     while this program's view lives, and after it is unmapped.
 *
 * The children (/q100lk N) write nothing: they answer through the shared
 * block Q100LSHR and their exit code, and each ends within 10 s. Every call
 * this project's kernel may lack is taken with GetProcAddress. The work
 * folder is removed in every outcome; nothing else is changed.
 */

#include "PROBEPX.H"

#define Q100L_ID "Q100LOAD"
#define Q100L_KID "/q100lk"
#define Q100L_KID_TERM 1
#define Q100L_KID_SELF 2
#define Q100L_KID_SHARED_TERM 3
#define Q100L_KID_SHARED_EXIT 4
#define Q100L_CODE 0x100C0000UL
#define Q100L_TERM_CODE 0x1001DEADUL
#define Q100L_SENTINEL 0x100CUL
#define Q100L_LATE_MS 30000UL
#define Q100L_KID_MS 10000UL
#define Q100L_PAGE 4096
#define Q100L_IMAGE_CAP 0x4000
#define Q100L_SHARE_NAME "Q100LSHR"
#define Q100L_MAP_NAME "Q100LMAP"
#define Q90_SHARE_NAME "Q90SHARE"

#define Q100L_TMP "C:\\W95T\\TMP"
#define Q100L_WORK "C:\\W95T\\TMP\\Q100L"
#define Q100L_ALT "C:\\W95T\\TMP\\Q100L\\ALT"

/* Q90LOAD2.C's block, word for word: Q90's DLLs log their attaches and detaches into it. */
typedef struct Q90Share
{
    DWORD done;
    DWORD seq;
    DWORD answer;
    DWORD error;
    DWORD length;
    DWORD sum;
    DWORD count;
    DWORD nest_done;
    DWORD nest_answer;
    DWORD nest_error;
    DWORD nest_length;
    DWORD loaded;
    DWORD distinct;
    BYTE order[64];
    char tail[16];
    char path[MAX_PATH];
    char directory[MAX_PATH];
    char command[600];
} Q90Share;

/* What the children and this program tell each other. */
typedef struct Q100LShare
{
    DWORD ready;
    DWORD go;
    DWORD view;
} Q100LShare;

static Q100LShare *q100l_share;
static Q90Share *q90_share;
static DWORD q100l_started;
static char q100l_self[MAX_PATH];
static char q100l_bin[MAX_PATH];
static char q100l_start_folder[MAX_PATH];
static char q100l_paths[3][MAX_PATH + 16];
static char q100l_subst_text[MAX_PATH + 8];
static char q100l_field[4];
static BYTE q100l_image[Q100L_IMAGE_CAP];
static DWORD q100l_image_size;

/* ---- helpers --------------------------------------------------------------------------- */

static void q100l_arm(void)
{
    SetLastError(Q100L_SENTINEL);
}

static void q100l_err(const char *key, DWORD error)
{
    if (error == Q100L_SENTINEL) {
        probe_str(key, "k");
    } else {
        probe_u32(key, error);
    }
}

static void q100l_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static int q100l_late(const char *what)
{
    if (GetTickCount() - q100l_started < Q100L_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static const char *q100l_hex2(BYTE value)
{
    static const char table[] = "0123456789ABCDEF";

    q100l_field[0] = table[value >> 4];
    q100l_field[1] = table[value & 0xF];
    q100l_field[2] = '\0';
    return q100l_field;
}

static char q100l_upper(char value)
{
    return value >= 'a' && value <= 'z' ? (char) (value - 'a' + 'A') : value;
}

/* How many characters of @p text spell @p prefix, in any case; 0 if not all. */
static DWORD q100l_starts(const char *text, const char *prefix)
{
    DWORD index = 0;

    if (prefix == NULL || prefix[0] == '\0') {
        return 0;
    }
    while (prefix[index] != '\0') {
        if (q100l_upper(text[index]) != q100l_upper(prefix[index])) {
            return 0;
        }
        index++;
    }
    return index;
}

/* @p from with the work folder written "@" and this program's folder "$", as Q97LOAD3 wrote. */
static const char *q100l_subst(const char *from)
{
    DWORD used = 0;
    DWORD index = 0;
    DWORD matched;

    while (from[index] != '\0' && used + 1 < sizeof(q100l_subst_text)) {
        matched = q100l_starts(from + index, Q100L_WORK);
        if (matched != 0) {
            q100l_subst_text[used++] = '@';
            index += matched;
            continue;
        }
        matched = q100l_starts(from + index, q100l_bin);
        if (matched != 0) {
            q100l_subst_text[used++] = '$';
            index += matched;
            continue;
        }
        q100l_subst_text[used++] = from[index++];
    }
    q100l_subst_text[used] = '\0';
    return q100l_subst_text;
}

static const char *q100l_join(DWORD slot, const char *folder, const char *name)
{
    lstrcpyA(q100l_paths[slot], folder);
    lstrcatA(q100l_paths[slot], "\\");
    lstrcatA(q100l_paths[slot], name);
    return q100l_paths[slot];
}

static void q100l_remove(const char *path)
{
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(path);
}

/* Empties and removes a folder, two levels down at most. */
static void q100l_wipe(const char *folder, DWORD depth)
{
    char pattern[MAX_PATH + 8];
    char child[MAX_PATH + 8];
    WIN32_FIND_DATAA found;
    HANDLE find;

    if (depth > 2 || lstrlenA(folder) + 5 >= MAX_PATH) {
        return;
    }
    lstrcpyA(pattern, folder);
    lstrcatA(pattern, "\\*.*");
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(pattern, &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (lstrcmpA(found.cFileName, ".") == 0 || lstrcmpA(found.cFileName, "..") == 0 ||
                lstrlenA(folder) + lstrlenA(found.cFileName) + 2 > MAX_PATH) {
                continue;
            }
            lstrcpyA(child, folder);
            lstrcatA(child, "\\");
            lstrcatA(child, found.cFileName);
            SetFileAttributesA(child, FILE_ATTRIBUTE_NORMAL);
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                q100l_wipe(child, depth + 1);
            } else {
                DeleteFileA(child);
            }
            probe_zero(&found, sizeof(found));
        } while (FindNextFileA(find, &found));
        FindClose(find);
    }
    SetFileAttributesA(folder, FILE_ATTRIBUTE_NORMAL);
    RemoveDirectoryA(folder);
}

static void q100l_names_of_self(void)
{
    DWORD length = GetModuleFileNameA(NULL, q100l_self, MAX_PATH);
    DWORD last = 0;
    DWORD index;

    if (length == 0 || length >= MAX_PATH) {
        q100l_self[0] = '\0';
        length = 0;
    }
    for (index = 0; index < length; index++) {
        if (q100l_self[index] == '\\') {
            last = index;
        }
    }
    for (index = 0; index < last; index++) {
        q100l_bin[index] = q100l_self[index];
    }
    q100l_bin[last] = '\0';
}

static void *q100l_share_map(const char *name, DWORD size)
{
    HANDLE mapping =
        CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, size, name);

    return mapping != NULL ? MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0) : NULL;
}

/* Polls a flag the other side sets in the shared block, up to @p ms. */
static int q100l_flag_wait(volatile DWORD *flag, DWORD ms)
{
    DWORD start = GetTickCount();

    while (*flag == 0) {
        if (GetTickCount() - start >= ms) {
            return 0;
        }
        Sleep(20);
    }
    return 1;
}

/* This program again with /q100lk @p role; its process handle, or NULL. */
static HANDLE q100l_kid_start(DWORD role)
{
    PROCESS_INFORMATION process;
    char arguments[32];

    lstrcpyA(arguments, Q100L_KID " ");
    probe_format_hex(arguments, (DWORD) lstrlenA(arguments), role);
    if (!probe_spawn_self(arguments, &process)) {
        return NULL;
    }
    CloseHandle(process.hThread);
    return process.hProcess;
}

/* Waits for a child, ending it past the limit; its exit code. */
static DWORD q100l_kid_end(HANDLE process, int *killed)
{
    DWORD code = 0;

    *killed = 0;
    if (process == NULL) {
        return 0;
    }
    if (WaitForSingleObject(process, Q100L_KID_MS) != WAIT_OBJECT_0) {
        TerminateProcess(process, 0xDEAD);
        WaitForSingleObject(process, 3000);
        *killed = 1;
    }
    GetExitCodeProcess(process, &code);
    CloseHandle(process);
    return code;
}

/* ---- alt: Q90D19.DLL rewritten to import Q90D20.DLL ---------------------------------------- */

/* A section-mapped RVA of q100l_image as a file offset, or 0. */
static DWORD q100l_rva_offset(DWORD rva)
{
    DWORD pe = *(const DWORD *) (q100l_image + 0x3C);
    DWORD sections;
    DWORD table;
    DWORD index;

    if (pe + 0x100 > q100l_image_size) {
        return 0;
    }
    sections = *(const WORD *) (q100l_image + pe + 6);
    table = pe + 24 + *(const WORD *) (q100l_image + pe + 20);
    for (index = 0; index < sections && table + 40 * (index + 1) <= q100l_image_size; index++) {
        const BYTE *section = q100l_image + table + 40 * index;
        DWORD virtual_size = *(const DWORD *) (section + 8);
        DWORD address = *(const DWORD *) (section + 12);
        DWORD raw_size = *(const DWORD *) (section + 16);
        DWORD raw = *(const DWORD *) (section + 20);
        DWORD span = virtual_size > raw_size ? virtual_size : raw_size;

        if (rva >= address && rva < address + span && raw + (rva - address) < q100l_image_size) {
            return raw + (rva - address);
        }
    }
    return 0;
}

/* @p text over the string at @p offset, the rest of it zeroed; 0 if it does not fit. */
static int q100l_overwrite(DWORD offset, const char *text)
{
    DWORD old = 0;
    DWORD wanted = (DWORD) lstrlenA(text);
    DWORD index;

    while (offset + old < q100l_image_size && q100l_image[offset + old] != 0) {
        old++;
    }
    if (offset == 0 || wanted > old) {
        return 0;
    }
    for (index = 0; index < old; index++) {
        q100l_image[offset + index] = (BYTE) (index < wanted ? text[index] : 0);
    }
    return 1;
}

/*
 * Q90D19.DLL rewritten into @p to as Q97LOAD3's q97_patch does: its one
 * import names Q90D20.DLL, each function in it Q90D20 (the one export
 * Q90D20.DLL has), and its entry point is 0. 1 when made.
 */
static int q100l_patch(const char *to)
{
    HANDLE file = CreateFileA(q100l_join(2, q100l_bin, "Q90D19.DLL"), GENERIC_READ,
                              FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD got = 0;
    DWORD pe;
    DWORD imports;
    DWORD descriptor;
    DWORD thunk;
    DWORD names = 0;
    DWORD written = 0;
    int ok;

    q100l_image_size = 0;
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    ok = ReadFile(file, q100l_image, Q100L_IMAGE_CAP, &got, NULL) && got > 0x200 &&
         got < Q100L_IMAGE_CAP;
    CloseHandle(file);
    if (!ok) {
        return 0;
    }
    q100l_image_size = got;
    pe = *(const DWORD *) (q100l_image + 0x3C);
    if (pe + 0x100 > q100l_image_size || *(const DWORD *) (q100l_image + pe) != 0x00004550UL) {
        return 0;
    }
    imports = *(const DWORD *) (q100l_image + pe + 24 + 104);
    descriptor = q100l_rva_offset(imports);
    if (descriptor == 0 ||
        !q100l_overwrite(q100l_rva_offset(*(const DWORD *) (q100l_image + descriptor + 12)),
                         "Q90D20.DLL")) {
        return 0;
    }
    thunk = *(const DWORD *) (q100l_image + descriptor);
    if (thunk == 0) {
        thunk = *(const DWORD *) (q100l_image + descriptor + 16);
    }
    thunk = q100l_rva_offset(thunk);
    while (thunk != 0 && thunk + 4 <= q100l_image_size &&
           *(const DWORD *) (q100l_image + thunk) != 0) {
        DWORD entry = *(const DWORD *) (q100l_image + thunk);
        DWORD name = (entry & 0x80000000UL) != 0 ? 0 : q100l_rva_offset(entry);

        if (name == 0 || !q100l_overwrite(name + 2, "Q90D20")) {
            return 0;
        }
        *(WORD *) (q100l_image + name) = 0;
        names++;
        thunk += 4;
    }
    *(DWORD *) (q100l_image + pe + 24 + 16) = 0;
    q100l_remove(to);
    file = CreateFileA(to, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    WriteFile(file, q100l_image, q100l_image_size, &written, NULL);
    CloseHandle(file);
    return names != 0 && written == q100l_image_size;
}

/* The DLLs' attaches and detaches, as numbers, two hex digits each (Q90LOAD2's orda, ordd). */
static void q100l_order_line(const char *label)
{
    char attach[49];
    char detach[49];
    DWORD attaches = 0;
    DWORD detaches = 0;
    DWORD count;
    DWORD index;

    if (q90_share == NULL) {
        return;
    }
    count = q90_share->count < 24 ? q90_share->count : 24;
    for (index = 0; index < count; index++) {
        BYTE event = q90_share->order[index];
        const char *digits = q100l_hex2((BYTE) (event & 0x7F));

        if ((event & 0x80) != 0) {
            detach[detaches * 2] = digits[0];
            detach[detaches * 2 + 1] = digits[1];
            detaches++;
        } else {
            attach[attaches * 2] = digits[0];
            attach[attaches * 2 + 1] = digits[1];
            attaches++;
        }
    }
    attach[attaches * 2] = '\0';
    detach[detaches * 2] = '\0';
    probe_start("ord");
    probe_str("c", label);
    probe_u32("na", attaches);
    probe_str("a", attaches != 0 ? attach : "-");
    probe_u32("nd", detaches);
    probe_str("d", detaches != 0 ? detach : "-");
    probe_end();
}

/* The file of the module the first import of @p module was bound into, or "-". */
static const char *q100l_bound_file(HMODULE module)
{
    static char path[MAX_PATH];
    const BYTE *base = (const BYTE *) module;
    MEMORY_BASIC_INFORMATION memory;
    DWORD pe;
    DWORD imports;
    DWORD first;
    DWORD address;

    path[0] = '\0';
    if (base == NULL || IsBadReadPtr(base, 0x40)) {
        return "-";
    }
    pe = *(const DWORD *) (base + 0x3C);
    if (pe > 0x1000 || IsBadReadPtr(base + pe, 0x100)) {
        return "-";
    }
    imports = *(const DWORD *) (base + pe + 24 + 104);
    if (imports == 0 || IsBadReadPtr(base + imports, 20)) {
        return "-";
    }
    first = *(const DWORD *) (base + imports + 16);
    if (first == 0 || IsBadReadPtr(base + first, 4)) {
        return "-";
    }
    address = *(const DWORD *) (base + first);
    probe_zero(&memory, sizeof(memory));
    if (VirtualQuery((LPCVOID) address, &memory, sizeof(memory)) == 0 ||
        memory.AllocationBase == NULL ||
        GetModuleFileNameA((HMODULE) memory.AllocationBase, path, MAX_PATH) == 0) {
        return "-";
    }
    return q100l_subst(path);
}

/* One load of the rewritten DLL: the answer, the attaches, the import's file, the free. */
static void q100l_load_case(const char *label, const char *path, DWORD flags)
{
    HMODULE module;
    DWORD error;
    BOOL freed;
    DWORD free_error;
    HMODULE held;

    if (q90_share != NULL) {
        probe_zero(q90_share, sizeof(*q90_share));
    }
    q100l_arm();
    module = LoadLibraryExA(path, NULL, flags);
    error = GetLastError();
    probe_start("lx");
    probe_str("c", label);
    probe_hex("f", flags);
    probe_set("r", module);
    q100l_err("err", error);
    probe_end();
    q100l_order_line(label);
    if (module == NULL) {
        return;
    }
    held = GetModuleHandleA("Q90D20");
    probe_start("dep");
    probe_str("c", label);
    probe_set("held", held);
    probe_str("file", q100l_bound_file(module));
    probe_end();
    if (q90_share != NULL) {
        probe_zero(q90_share, sizeof(*q90_share));
    }
    q100l_arm();
    freed = FreeLibrary(module);
    free_error = GetLastError();
    probe_start("free");
    probe_str("c", label);
    probe_s32("r", (long) freed);
    q100l_err("err", free_error);
    probe_set("held", GetModuleHandleA("Q90D20"));
    probe_end();
    q100l_order_line(label);
}

/* Whether PATH names this program's folder, which would find the import without any rule. */
static int q100l_bin_in_path(void)
{
    static char path[2048];
    DWORD length = GetEnvironmentVariableA("PATH", path, sizeof(path));
    DWORD index;

    if (length == 0 || length >= sizeof(path)) {
        return 0;
    }
    for (index = 0; index < length; index++) {
        DWORD matched = q100l_starts(path + index, q100l_bin);

        if (matched != 0 && (path[index + matched] == ';' || path[index + matched] == '\0' ||
                             path[index + matched] == '\\')) {
            return 1;
        }
    }
    return 0;
}

static void q100l_alt_phase(void)
{
    char current[MAX_PATH];
    char forward[MAX_PATH + 16];
    int patched;
    DWORD index;

    q100l_phase("alt");
    CreateDirectoryA(Q100L_ALT, NULL);
    patched = q100l_patch(q100l_join(0, Q100L_ALT, "Q10A.DLL"));
    current[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, current);
    probe_start("aset");
    probe_u32("patched", (DWORD) patched);
    probe_u32("bin20", GetFileAttributesA(q100l_join(2, q100l_bin, "Q90D20.DLL")) != 0xFFFFFFFFUL);
    probe_u32("alt20", GetFileAttributesA(q100l_join(2, Q100L_ALT, "Q90D20.DLL")) !=
                           0xFFFFFFFFUL);
    probe_u32("inpath", (DWORD) q100l_bin_in_path());
    probe_str("cwd", q100l_subst(current));
    probe_end();
    probe_check(patched, "patched DLL");
    if (!patched) {
        return;
    }
    q100l_join(0, Q100L_ALT, "Q10A.DLL");
    q100l_load_case("alt_bin", q100l_paths[0], LOAD_WITH_ALTERED_SEARCH_PATH);
    q100l_load_case("plain_bin", q100l_paths[0], 0);
    if (SetCurrentDirectoryA(q100l_bin)) {
        q100l_load_case("alt_cwdbin", q100l_paths[0], LOAD_WITH_ALTERED_SEARCH_PATH);
    }
    if (SetCurrentDirectoryA(Q100L_ALT)) {
        q100l_load_case("alt_cwdalt", q100l_paths[0], LOAD_WITH_ALTERED_SEARCH_PATH);
    }
    SetCurrentDirectoryA(q100l_start_folder);
    q100l_load_case("alt_rel", "TMP\\Q100L\\ALT\\Q10A.DLL", LOAD_WITH_ALTERED_SEARCH_PATH);
    lstrcpyA(forward, q100l_paths[0]);
    for (index = 0; forward[index] != '\0'; index++) {
        if (forward[index] == '\\') {
            forward[index] = '/';
        }
    }
    q100l_load_case("alt_fwd", forward, LOAD_WITH_ALTERED_SEARCH_PATH);
    q100l_load_case("alt_again", q100l_paths[0], LOAD_WITH_ALTERED_SEARCH_PATH);
}

/* ---- term: a view written back when its writer is ended ------------------------------------- */

/*
 * A file of 8192 bytes in the work folder: "ABC..." in its first page,
 * "abc..." after; a line says so when it could not be made.
 */
static int q100l_make_data(const char *name)
{
    static BYTE page[Q100L_PAGE];
    HANDLE file;
    DWORD written = 0;
    DWORD total = 0;
    DWORD index;
    DWORD round;

    q100l_remove(q100l_join(1, Q100L_WORK, name));
    file = CreateFileA(q100l_paths[1], GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        probe_start("mk");
        probe_str("f", name);
        probe_u32("ok", 0);
        probe_u32("err", GetLastError());
        probe_end();
        return 0;
    }
    for (round = 0; round < 2; round++) {
        for (index = 0; index < Q100L_PAGE; index++) {
            page[index] = (BYTE) ((round == 0 ? 'A' : 'a') + (round * Q100L_PAGE + index) % 26);
        }
        written = 0;
        WriteFile(file, page, Q100L_PAGE, &written, NULL);
        total += written;
    }
    CloseHandle(file);
    if (total != 2 * Q100L_PAGE) {
        probe_start("mk");
        probe_str("f", name);
        probe_u32("ok", 0);
        probe_end();
        return 0;
    }
    return 1;
}

/* The file's bytes at 10 and 4106, read through an open of its own, as two hex digits each. */
static void q100l_file_bytes(const char *label, const char *name)
{
    HANDLE file = CreateFileA(q100l_join(1, Q100L_WORK, name), GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD error = GetLastError();
    BYTE first = 0;
    BYTE second = 0;
    DWORD got_first = 0;
    DWORD got_second = 0;
    char text[8];

    if (file != INVALID_HANDLE_VALUE) {
        SetFilePointer(file, 10, NULL, FILE_BEGIN);
        ReadFile(file, &first, 1, &got_first, NULL);
        SetFilePointer(file, Q100L_PAGE + 10, NULL, FILE_BEGIN);
        ReadFile(file, &second, 1, &got_second, NULL);
        CloseHandle(file);
    }
    probe_start("fb");
    probe_str("c", label);
    lstrcpyA(text, got_first == 1 ? q100l_hex2(first) : "none");
    probe_str("p0", text);
    lstrcpyA(text, got_second == 1 ? q100l_hex2(second) : "none");
    probe_str("p1", text);
    if (file == INVALID_HANDLE_VALUE) {
        probe_u32("err", error);
    }
    probe_end();
}

static void q100l_delete_line(const char *label, const char *name)
{
    BOOL deleted;
    DWORD error;

    q100l_arm();
    deleted = DeleteFileA(q100l_join(1, Q100L_WORK, name));
    error = GetLastError();
    probe_start("fdel");
    probe_str("c", label);
    probe_s32("r", (long) deleted);
    q100l_err("err", error);
    probe_end();
}

/*
 * A child: a view of KIDn.DAT, its own mapping for roles 1 and 2 and the
 * named one this program made for roles 3 and 4, written on both pages with
 * the role's letter; then it waits to be ended (1, 3), ends itself with
 * TerminateProcess (2) or with ExitProcess (4).
 */
static void q100l_map_child(DWORD role)
{
    HANDLE file;
    HANDLE mapping = NULL;
    BYTE *view = NULL;
    char name[16];

    q100l_share = (Q100LShare *) q100l_share_map(Q100L_SHARE_NAME, 4096);
    if (q100l_share == NULL || role < 1 || role > 4) {
        ExitProcess(Q100L_CODE | 0xEE);
    }
    if (role == Q100L_KID_SHARED_TERM || role == Q100L_KID_SHARED_EXIT) {
        mapping = OpenFileMappingA(FILE_MAP_WRITE, FALSE, Q100L_MAP_NAME);
    } else {
        lstrcpyA(name, "KIDx.DAT");
        name[3] = (char) ('0' + role);
        file = CreateFileA(q100l_join(1, Q100L_WORK, name), GENERIC_READ | GENERIC_WRITE,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            mapping = CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL);
        }
    }
    if (mapping != NULL) {
        view = (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0);
    }
    /* T, S, H or E: none is the file's own byte at 10 ('K') or at 4106 ('y'). */
    if (view != NULL) {
        view[10] = (BYTE) "-TSHE"[role];
        view[Q100L_PAGE + 10] = (BYTE) "-TSHE"[role];
    }
    q100l_share->view = view != NULL ? 1 : 2;
    q100l_share->ready = 1;
    if (role == Q100L_KID_SELF) {
        TerminateProcess(GetCurrentProcess(), Q100L_TERM_CODE);
    }
    if (role == Q100L_KID_TERM || role == Q100L_KID_SHARED_TERM) {
        q100l_flag_wait(&q100l_share->go, 8000);
    }
    ExitProcess(Q100L_CODE | 0x90 | role);
}

static void q100l_kid_line(const char *label, HANDLE process, int ready, DWORD code, int killed)
{
    probe_start("fk");
    probe_str("c", label);
    probe_set("r", process);
    probe_u32("ready", (DWORD) ready);
    probe_u32("view", q100l_share->view == 1);
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
}

/* A writer ended by TerminateProcess: the file read before and after the wait on it. */
static void q100l_term_case(void)
{
    HANDLE process;
    DWORD code;
    BOOL ended = FALSE;
    DWORD error = Q100L_SENTINEL;
    int killed;
    int ready;

    if (!q100l_make_data("KID1.DAT")) {
        return;
    }
    probe_zero(q100l_share, sizeof(*q100l_share));
    process = q100l_kid_start(Q100L_KID_TERM);
    ready = process != NULL && q100l_flag_wait(&q100l_share->ready, 5000);
    if (ready) {
        q100l_arm();
        ended = TerminateProcess(process, Q100L_TERM_CODE);
        error = GetLastError();
    }
    probe_start("tp");
    probe_str("c", "term");
    probe_s32("r", (long) ended);
    q100l_err("err", error);
    probe_end();
    q100l_file_bytes("term_now", "KID1.DAT");
    q100l_share->go = 1;
    code = q100l_kid_end(process, &killed);
    q100l_kid_line("term", process, ready, code, killed);
    q100l_file_bytes("term_after", "KID1.DAT");
    q100l_delete_line("term", "KID1.DAT");
}

/* A writer that ends itself with TerminateProcess. */
static void q100l_self_case(void)
{
    HANDLE process;
    DWORD code;
    int killed;
    int ready;

    if (!q100l_make_data("KID2.DAT")) {
        return;
    }
    probe_zero(q100l_share, sizeof(*q100l_share));
    process = q100l_kid_start(Q100L_KID_SELF);
    ready = process != NULL && q100l_flag_wait(&q100l_share->ready, 5000);
    code = q100l_kid_end(process, &killed);
    q100l_kid_line("self", process, ready, code, killed);
    q100l_file_bytes("self_after", "KID2.DAT");
    q100l_delete_line("self", "KID2.DAT");
}

/*
 * A writer whose view shares the named mapping this program keeps a view of:
 * the file while this program's view lives, then after it is unmapped and
 * the mapping closed.
 */
static void q100l_shared_case(const char *label, DWORD role, const char *name)
{
    HANDLE file;
    HANDLE mapping = NULL;
    BYTE *view = NULL;
    HANDLE process;
    DWORD code = 0;
    BOOL ended = FALSE;
    DWORD error = Q100L_SENTINEL;
    int killed = 0;
    int ready;
    char tag[16];
    char seen[8];

    if (!q100l_make_data(name)) {
        return;
    }
    file = CreateFileA(q100l_join(1, Q100L_WORK, name), GENERIC_READ | GENERIC_WRITE,
                       FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        mapping = CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, Q100L_MAP_NAME);
    }
    if (mapping != NULL) {
        view = (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0);
    }
    probe_start("sm");
    probe_str("c", label);
    probe_str("file", file != INVALID_HANDLE_VALUE ? "set" : "null");
    probe_set("map", mapping);
    probe_set("view", view);
    probe_end();
    if (view == NULL) {
        if (mapping != NULL) {
            CloseHandle(mapping);
        }
        if (file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
        }
        q100l_delete_line(label, name);
        return;
    }
    probe_zero(q100l_share, sizeof(*q100l_share));
    process = q100l_kid_start(role);
    ready = process != NULL && q100l_flag_wait(&q100l_share->ready, 5000);
    if (ready && role == Q100L_KID_SHARED_TERM) {
        q100l_arm();
        ended = TerminateProcess(process, Q100L_TERM_CODE);
        error = GetLastError();
        probe_start("tp");
        probe_str("c", label);
        probe_s32("r", (long) ended);
        q100l_err("err", error);
        probe_end();
    }
    q100l_share->go = 1;
    code = q100l_kid_end(process, &killed);
    q100l_kid_line(label, process, ready, code, killed);
    lstrcpyA(seen, q100l_hex2(view[10]));
    probe_start("sv");
    probe_str("c", label);
    probe_str("v0", seen);
    probe_str("v1", q100l_hex2(view[Q100L_PAGE + 10]));
    probe_end();
    lstrcpyA(tag, label);
    lstrcatA(tag, "_held");
    q100l_file_bytes(tag, name);
    UnmapViewOfFile(view);
    CloseHandle(mapping);
    lstrcpyA(tag, label);
    lstrcatA(tag, "_unmap");
    q100l_file_bytes(tag, name);
    CloseHandle(file);
    q100l_delete_line(label, name);
}

static void q100l_term_phase(void)
{
    q100l_phase("term");
    q100l_term_case();
    if (!q100l_late("self")) {
        q100l_self_case();
    }
    if (!q100l_late("shared")) {
        q100l_shared_case("sh_term", Q100L_KID_SHARED_TERM, "KID3.DAT");
        q100l_shared_case("sh_exit", Q100L_KID_SHARED_EXIT, "KID4.DAT");
    }
}

/* ---- the entry ---------------------------------------------------------------------------- */

void w95t_entry(void)
{
    BOOL made;
    DWORD error;

    probe_no_fault_box();
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q100l_names_of_self();
    if (probe_has_argument(Q100L_KID)) {
        q100l_map_child(probe_argument_hex(Q100L_KID));
    }
    q100l_started = GetTickCount();
    q100l_start_folder[0] = '\0';
    if (GetCurrentDirectoryA(MAX_PATH, q100l_start_folder) == 0) {
        lstrcpyA(q100l_start_folder, "C:\\W95T");
    }
    probe_begin(Q100L_ID);
    probe_env("start");
    q100l_share = (Q100LShare *) q100l_share_map(Q100L_SHARE_NAME, 4096);
    q90_share = (Q90Share *) q100l_share_map(Q90_SHARE_NAME, 4096);
    probe_check(q100l_share != NULL && q90_share != NULL, "shared blocks");
    CreateDirectoryA(Q100L_TMP, NULL);
    q100l_wipe(Q100L_WORK, 0);
    q100l_arm();
    made = CreateDirectoryA(Q100L_WORK, NULL);
    error = GetLastError();
    probe_start("work");
    probe_u32("made", (DWORD) made);
    q100l_err("err", error);
    probe_end();
    probe_check(made, "work folder");
    if (made && q100l_share != NULL) {
        q100l_alt_phase();
        SetCurrentDirectoryA(q100l_start_folder);
        if (!q100l_late("term")) {
            q100l_term_phase();
        }
    }
    SetCurrentDirectoryA(q100l_start_folder);
    q100l_wipe(Q100L_WORK, 0);
    probe_start("cleanup");
    probe_u32("gone", GetFileAttributesA(Q100L_WORK) == 0xFFFFFFFFUL);
    probe_end();
    RemoveDirectoryA(Q100L_TMP);
    probe_env("end");
    probe_finish();
}
