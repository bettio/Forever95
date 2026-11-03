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
 * What a big DLL asks of the system: the registry, shared memory, private
 * heaps, critical sections, atoms and the small KERNEL32 calls COMCTL32
 * imports, with their answers and last errors.
 *
 * A console program with no window. Everything it writes to the registry is
 * under HKEY_CURRENT_USER\Software\W95T, deleted first and last. Three cases
 * that may end a process run in children of their own (the program started
 * again with /case N, Q17BAD's way), whose exit codes the parent records.
 *
 *   - registry: keys created and opened, values of each type set, queried
 *     whole, by size and into short buffers, enumerated and deleted, a key
 *     with subkeys deleted, bad handles; and what COMCTL32 reads
 *     (Control Panel\Desktop's SmoothScroll, AppEvents\Schemes\Apps);
 *   - mapping: anonymous and named file mappings, two views of one, where
 *     the views are, the answers for bad views and handles;
 *   - heap: growable and bounded private heaps, allocation to the bound,
 *     re-allocation in place, destruction;
 *   - critsec: a section's fields entered, left and deleted, and
 *     ReinitializeCriticalSection (by GetProcAddress: VC2's library lacks it);
 *   - interlocked: Increment, Decrement and Exchange across zero and the top;
 *   - muldiv: rounding, signs, overflow and a zero divisor;
 *   - atoms: global and local atoms, their counts and names, "#123";
 *   - dbcs, locale: lead bytes and the locale ids;
 *   - badptr: the IsBad*Ptr calls on good, read-only, no-access, null and
 *     system addresses;
 *   - misc: DisableThreadLibraryCalls, RtlMoveMemory overlapping, and the
 *     resource calls on this program's own data and strings;
 *   - children: a destroyed heap used, a block freed twice, DebugBreak.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

/* x86 headers make it memmove; the probe wants KERNEL32's own export. */
#undef RtlMoveMemory
__declspec(dllimport) VOID WINAPI RtlMoveMemory(PVOID destination, CONST VOID *source,
                                                DWORD length);

typedef VOID(WINAPI *Q42Reinit)(LPCRITICAL_SECTION section);

#define Q42_ID "Q42SYS"
#define Q42_KEY "Software\\W95T\\Q42"
#define Q42_PARENT "Software\\W95T"
#define Q42_WAIT_MS 10000

static HINSTANCE q42_instance;
static BYTE q42_buffer[64];

/* ---- helpers --------------------------------------------------------------- */

static void q42_answer(const char *name, long result)
{
    DWORD error = GetLastError();

    probe_start("ans");
    probe_str("f", name);
    probe_s32("r", result);
    probe_u32("err", error);
    probe_end();
}

/* Call, read the last error, then print: the error belongs to the call. */
#define Q42_CALL(name, expression)                                                                \
    do {                                                                                          \
        long q42_r;                                                                               \
        SetLastError(0xF00D);                                                                     \
        q42_r = (long) (expression);                                                              \
        q42_answer((name), q42_r);                                                                \
    } while (0)

static const char *q42_region(const void *address)
{
    DWORD value = (DWORD) address;

    if (address == NULL) {
        return "null";
    }
    if (value >= 0x80000000 && value < 0xC0000000) {
        return "shared";
    }
    if (value >= 0xC0000000) {
        return "system";
    }
    return "private";
}

/* ---- registry -------------------------------------------------------------- */

static void q42_query(HKEY key, const char *name, DWORD capacity)
{
    DWORD type = 0xFFFF;
    DWORD size = capacity;
    LONG answer;

    probe_zero(q42_buffer, sizeof(q42_buffer));
    answer = RegQueryValueExA(key, (LPSTR) name, NULL, &type, capacity != 0 ? q42_buffer : NULL,
                              &size);
    probe_start("query");
    probe_str("f", name[0] != '\0' ? name : "(default)");
    probe_u32("cap", capacity);
    probe_s32("r", answer);
    probe_u32("type", type);
    probe_u32("size", size);
    if (answer == ERROR_SUCCESS && capacity != 0) {
        if (type == REG_SZ) {
            probe_str("data", (const char *) q42_buffer);
        } else {
            probe_hex("data", ((DWORD) q42_buffer[0]) | ((DWORD) q42_buffer[1] << 8) |
                                  ((DWORD) q42_buffer[2] << 16) | ((DWORD) q42_buffer[3] << 24));
        }
    }
    probe_end();
}

static void q42_registry(void)
{
    static const BYTE binary[5] = {1, 2, 3, 4, 5};
    DWORD dword = 0x12345678;
    HKEY key = NULL;
    HKEY again = NULL;
    HKEY sub = NULL;
    HKEY deeper = NULL;
    HKEY opened = NULL;
    HKEY desktop = NULL;
    HKEY sounds = NULL;
    DWORD disposition = 0;
    DWORD subkeys = 0;
    DWORD longest_subkey = 0;
    DWORD values = 0;
    DWORD longest_name = 0;
    DWORD longest_data = 0;
    DWORD index;
    LONG answer;
    char name[40];
    LONG size;

    probe_phase("registry");
    Q42_CALL("del_old", RegDeleteKeyA(HKEY_CURRENT_USER, Q42_KEY));
    answer = RegCreateKeyExA(HKEY_CURRENT_USER, Q42_KEY, 0, "", REG_OPTION_NON_VOLATILE,
                             KEY_ALL_ACCESS, NULL, &key, &disposition);
    probe_start("create");
    probe_s32("r", answer);
    probe_u32("disp", disposition);
    probe_end();
    answer = RegCreateKeyExA(HKEY_CURRENT_USER, Q42_KEY, 0, "", REG_OPTION_NON_VOLATILE,
                             KEY_ALL_ACCESS, NULL, &again, &disposition);
    probe_start("create2");
    probe_s32("r", answer);
    probe_u32("disp", disposition);
    probe_end();
    RegCloseKey(again);
    Q42_CALL("create_sub", RegCreateKeyA(key, "sub", &sub));
    Q42_CALL("create_deeper", RegCreateKeyA(sub, "deeper", &deeper));
    Q42_CALL("set_sz", RegSetValueExA(key, "sz", 0, REG_SZ, (const BYTE *) "hello", 6));
    Q42_CALL("set_dw", RegSetValueExA(key, "dw", 0, REG_DWORD, (const BYTE *) &dword, 4));
    Q42_CALL("set_bin", RegSetValueExA(key, "bin", 0, REG_BINARY, binary, 5));
    Q42_CALL("set_def", RegSetValueExA(key, "", 0, REG_SZ, (const BYTE *) "default", 8));
    Q42_CALL("set_nonul", RegSetValueExA(key, "nonul", 0, REG_SZ, (const BYTE *) "abc", 3));
    Q42_CALL("set_value", RegSetValueA(key, "sub", REG_SZ, "subdefault", 10));
    q42_query(key, "sz", 0);
    q42_query(key, "sz", 6);
    q42_query(key, "sz", 3);
    q42_query(key, "dw", 4);
    q42_query(key, "bin", 8);
    q42_query(key, "", 16);
    q42_query(key, "nonul", 16);
    q42_query(key, "missing", 16);
    size = sizeof(q42_buffer);
    probe_zero(q42_buffer, sizeof(q42_buffer));
    answer = RegQueryValueA(key, "sub", (char *) q42_buffer, &size);
    probe_start("queryvalue");
    probe_s32("r", answer);
    probe_s32("size", size);
    probe_str("data", (const char *) q42_buffer);
    probe_end();
    answer = RegQueryInfoKeyA(key, NULL, NULL, NULL, &subkeys, &longest_subkey, NULL, &values,
                              &longest_name, &longest_data, NULL, NULL);
    probe_start("info");
    probe_s32("r", answer);
    probe_u32("subkeys", subkeys);
    probe_u32("maxsub", longest_subkey);
    probe_u32("values", values);
    probe_u32("maxname", longest_name);
    probe_u32("maxdata", longest_data);
    probe_end();
    for (index = 0; index < 3; index++) {
        name[0] = '\0';
        answer = RegEnumKeyA(key, index, name, sizeof(name));
        probe_start("enumkey");
        probe_u32("i", index);
        probe_s32("r", answer);
        probe_str("n", name[0] != '\0' ? name : "-");
        probe_end();
    }
    for (index = 0; index < 8; index++) {
        DWORD name_size = sizeof(name);
        DWORD type = 0xFFFF;
        DWORD data_size = sizeof(q42_buffer);

        name[0] = '\0';
        answer = RegEnumValueA(key, index, name, &name_size, NULL, &type, q42_buffer, &data_size);
        probe_start("enumvalue");
        probe_u32("i", index);
        probe_s32("r", answer);
        probe_str("n", name[0] != '\0' ? name : "-");
        probe_u32("nlen", name_size);
        probe_u32("type", type);
        probe_u32("dlen", data_size);
        probe_end();
        if (answer != ERROR_SUCCESS) {
            break;
        }
    }
    Q42_CALL("open_missing", RegOpenKeyA(HKEY_CURRENT_USER, Q42_KEY "\\nope", &opened));
    Q42_CALL("openex", RegOpenKeyExA(HKEY_CURRENT_USER, Q42_KEY, 0, KEY_READ, &opened));
    Q42_CALL("close", RegCloseKey(opened));
    Q42_CALL("close_again", RegCloseKey(opened));
    Q42_CALL("close_bad", RegCloseKey((HKEY) 0x00012345));
    Q42_CALL("query_bad", RegQueryValueExA((HKEY) 0x00012345, "sz", NULL, NULL, NULL, NULL));
    Q42_CALL("delvalue", RegDeleteValueA(key, "sz"));
    Q42_CALL("delvalue2", RegDeleteValueA(key, "sz"));
    RegCloseKey(deeper);
    RegCloseKey(sub);
    Q42_CALL("delkey_tree", RegDeleteKeyA(key, "sub"));
    Q42_CALL("open_gone", RegOpenKeyA(key, "sub\\deeper", &opened));

    /* What COMCTL32 reads. Only whether it is there: the values are the machine's. */
    answer = RegOpenKeyExA(HKEY_CURRENT_USER, "Control Panel\\Desktop", 0, KEY_READ, &desktop);
    probe_start("desktop");
    probe_s32("r", answer);
    probe_end();
    if (answer == ERROR_SUCCESS) {
        DWORD type = 0xFFFF;
        DWORD data_size = 0;

        answer = RegQueryValueExA(desktop, "SmoothScroll", NULL, &type, NULL, &data_size);
        probe_start("smooth");
        probe_s32("r", answer);
        probe_u32("type", type);
        probe_u32("size", data_size);
        probe_end();
        RegCloseKey(desktop);
    }
    answer = RegOpenKeyA(HKEY_CURRENT_USER, "AppEvents\\Schemes\\Apps\\.Default", &sounds);
    probe_start("sounds");
    probe_s32("r", answer);
    probe_end();
    if (answer == ERROR_SUCCESS) {
        RegCloseKey(sounds);
    }
    RegCloseKey(key);
    Q42_CALL("del_key", RegDeleteKeyA(HKEY_CURRENT_USER, Q42_KEY));
    Q42_CALL("del_parent", RegDeleteKeyA(HKEY_CURRENT_USER, Q42_PARENT));
}

/* ---- mapping --------------------------------------------------------------- */

static void q42_mapping(void)
{
    HANDLE anonymous;
    HANDLE named;
    HANDLE named_again;
    HANDLE opened;
    BYTE *first;
    BYTE *second;
    DWORD error;

    probe_phase("mapping");
    SetLastError(0xF00D);
    anonymous = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, 65536, NULL);
    error = GetLastError();
    first = (BYTE *) MapViewOfFile(anonymous, FILE_MAP_WRITE, 0, 0, 0);
    second = (BYTE *) MapViewOfFile(anonymous, FILE_MAP_READ, 0, 0, 4096);
    if (first != NULL) {
        first[0] = 0x42;
    }
    probe_start("anon");
    probe_set("h", anonymous);
    probe_u32("err", error);
    probe_str("v1", q42_region(first));
    probe_str("v2", q42_region(second));
    probe_str("same", first == second ? "yes" : "no");
    probe_hex("low", (DWORD) first & 0xFFFF);
    probe_u32("seen", second != NULL ? second[0] : 0);
    probe_end();
    Q42_CALL("flush", FlushViewOfFile(first, 0));
    Q42_CALL("unmap2", UnmapViewOfFile(second));
    Q42_CALL("unmap2_again", UnmapViewOfFile(second));
    Q42_CALL("unmap_bad", UnmapViewOfFile((void *) 0x00012345));
    Q42_CALL("filesize_map", GetFileSize(anonymous, NULL));
    Q42_CALL("filesize_bad", GetFileSize((HANDLE) 0x00001234, NULL));
    Q42_CALL("anon_zero", CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, 0,
                                             NULL));
    SetLastError(0xF00D);
    named = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, 4096, "W95TQ42");
    error = GetLastError();
    probe_start("named");
    probe_set("h", named);
    probe_u32("err", error);
    probe_end();
    SetLastError(0xF00D);
    named_again = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, 4096,
                                     "W95TQ42");
    error = GetLastError();
    probe_start("named2");
    probe_set("h", named_again);
    probe_u32("err", error);
    probe_str("same", named == named_again ? "yes" : "no");
    probe_end();
    SetLastError(0xF00D);
    opened = OpenFileMappingA(FILE_MAP_READ, FALSE, "W95TQ42");
    error = GetLastError();
    probe_start("open");
    probe_set("h", opened);
    probe_u32("err", error);
    probe_end();
    Q42_CALL("open_missing", OpenFileMappingA(FILE_MAP_READ, FALSE, "W95TQ42NO"));
    Q42_CALL("unmap1", UnmapViewOfFile(first));
    CloseHandle(opened);
    CloseHandle(named_again);
    CloseHandle(named);
    Q42_CALL("close_map", CloseHandle(anonymous));
}

/* ---- heap ------------------------------------------------------------------ */

static void q42_heap(void)
{
    HANDLE growable;
    HANDLE bounded;
    HANDLE serial;
    void *block;
    void *moved;
    DWORD count = 0;
    DWORD error;

    probe_phase("heap");
    growable = HeapCreate(0, 4096, 0);
    block = HeapAlloc(growable, 0, 100);
    probe_start("heap");
    probe_set("h", growable);
    probe_set("p", block);
    probe_str("p_in", q42_region(block));
    probe_u32("size", HeapSize(growable, 0, block));
    probe_end();
    moved = HeapReAlloc(growable, HEAP_REALLOC_IN_PLACE_ONLY, block, 50);
    probe_start("shrink");
    probe_str("same", moved == block ? "yes" : (moved == NULL ? "null" : "moved"));
    probe_u32("size", moved != NULL ? HeapSize(growable, 0, moved) : 0);
    probe_end();
    SetLastError(0xF00D);
    moved = HeapReAlloc(growable, HEAP_REALLOC_IN_PLACE_ONLY, block, 100000);
    error = GetLastError();
    probe_start("grow_inplace");
    probe_str("same", moved == block ? "yes" : (moved == NULL ? "null" : "moved"));
    probe_u32("err", error);
    probe_end();
    Q42_CALL("free", HeapFree(growable, 0, block));
    Q42_CALL("big", HeapAlloc(growable, 0, 3000000) != NULL);

    bounded = HeapCreate(0, 4096, 65536);
    for (;;) {
        SetLastError(0xF00D);
        if (HeapAlloc(bounded, 0, 16384) == NULL || count >= 64) {
            break;
        }
        count++;
    }
    error = GetLastError();
    probe_start("bounded");
    probe_set("h", bounded);
    probe_u32("blocks", count);
    probe_u32("err", error);
    probe_end();
    Q42_CALL("over_max", HeapAlloc(bounded, 0, 70000) != NULL);
    serial = HeapCreate(HEAP_NO_SERIALIZE, 0, 0);
    Q42_CALL("noserial", serial != NULL);
    Q42_CALL("huge", HeapCreate(0, 0x7FFFFFFF, 0) != NULL);
    Q42_CALL("destroy", HeapDestroy(growable));
    Q42_CALL("destroy_b", HeapDestroy(bounded));
    Q42_CALL("destroy_s", HeapDestroy(serial));
}

/* ---- critsec --------------------------------------------------------------- */

static void q42_section_line(const char *name, const CRITICAL_SECTION *section)
{
    probe_start("cs");
    probe_str("f", name);
    probe_s32("lock", section->LockCount);
    probe_s32("rec", section->RecursionCount);
    probe_str("owner", section->OwningThread == (HANDLE) GetCurrentThreadId()
                           ? "self"
                           : (section->OwningThread == NULL ? "null" : "other"));
    probe_set("sem", section->LockSemaphore);
    probe_set("debug", section->DebugInfo);
    probe_end();
}

static void q42_critsec(void)
{
    CRITICAL_SECTION section;
    Q42Reinit reinit = (Q42Reinit) GetProcAddress(GetModuleHandleA("KERNEL32.DLL"),
                                                  "ReinitializeCriticalSection");

    probe_phase("critsec");
    probe_zero(&section, sizeof(section));
    InitializeCriticalSection(&section);
    q42_section_line("init", &section);
    EnterCriticalSection(&section);
    EnterCriticalSection(&section);
    q42_section_line("entered2", &section);
    LeaveCriticalSection(&section);
    LeaveCriticalSection(&section);
    q42_section_line("left", &section);
    DeleteCriticalSection(&section);
    q42_section_line("deleted", &section);
    probe_start("reinit");
    probe_u32("found", reinit != NULL);
    probe_end();
    if (reinit != NULL) {
        InitializeCriticalSection(&section);
        EnterCriticalSection(&section);
        reinit(&section);
        q42_section_line("reinit", &section);
        DeleteCriticalSection(&section);
    }
}

/* ---- interlocked, muldiv ------------------------------------------------------ */

static void q42_interlocked_line(const char *name, long before, long answer, long after)
{
    probe_start("il");
    probe_str("f", name);
    probe_s32("from", before);
    probe_s32("r", answer);
    probe_s32("now", after);
    probe_end();
}

static void q42_interlocked(void)
{
    static const long starts[6] = {0, 5, -5, 1, -1, 0x7FFFFFFF};
    long value;
    long answer;
    DWORD index;

    probe_phase("interlocked");
    for (index = 0; index < 6; index++) {
        value = starts[index];
        answer = InterlockedIncrement(&value);
        q42_interlocked_line("inc", starts[index], answer, value);
        value = starts[index];
        answer = InterlockedDecrement(&value);
        q42_interlocked_line("dec", starts[index], answer, value);
    }
    value = 9;
    answer = InterlockedExchange(&value, 7);
    q42_interlocked_line("xchg", 9, answer, value);
}

static void q42_muldiv(void)
{
    static const int cases[14][3] = {
        {5, 3, 2},   {-5, 3, 2},  {5, -3, 2},  {7, 1, 2},          {-7, 1, 2},
        {3, 1, -2},  {10, 10, 3}, {-10, 10, 3}, {0x7FFFFFFF, 2, 1}, {1, 1, 0},
        {-1, 1, 2},  {1, 1, 2},   {0x7FFFFFFF, 0x7FFFFFFF, 0x7FFFFFFF}, {2, 3, 4},
    };
    DWORD index;

    probe_phase("muldiv");
    for (index = 0; index < 14; index++) {
        probe_start("muldiv");
        probe_s32("a", cases[index][0]);
        probe_s32("b", cases[index][1]);
        probe_s32("c", cases[index][2]);
        probe_s32("r", MulDiv(cases[index][0], cases[index][1], cases[index][2]));
        probe_end();
    }
}

/* ---- atoms ------------------------------------------------------------------- */

static void q42_atoms(void)
{
    ATOM first;
    ATOM second;
    ATOM folded;
    ATOM number;
    ATOM local;
    char name[32];
    UINT length;

    probe_phase("atoms");
    first = GlobalAddAtomA("W95T_Q42");
    second = GlobalAddAtomA("W95T_Q42");
    folded = GlobalAddAtomA("w95t_q42");
    name[0] = '\0';
    length = GlobalGetAtomNameA(first, name, sizeof(name));
    probe_start("gatom");
    probe_str("range", first >= 0xC000 ? "string" : "low");
    probe_str("same", first == second ? "yes" : "no");
    probe_str("folded", first == folded ? "yes" : "no");
    probe_str("find", GlobalFindAtomA("W95T_Q42") == first ? "yes" : "no");
    probe_u32("len", length);
    probe_str("name", name);
    probe_end();
    number = GlobalAddAtomA("#123");
    name[0] = '\0';
    length = GlobalGetAtomNameA(number, name, sizeof(name));
    probe_start("gnum");
    probe_u32("atom", number);
    probe_u32("len", length);
    probe_str("name", name);
    probe_u32("zero", GlobalAddAtomA("#0"));
    probe_u32("big", GlobalAddAtomA("#49152"));
    probe_end();
    Q42_CALL("gdel1", GlobalDeleteAtom(first));
    Q42_CALL("gfind1", GlobalFindAtomA("W95T_Q42") == first);
    Q42_CALL("gdel2", GlobalDeleteAtom(first));
    Q42_CALL("gdel3", GlobalDeleteAtom(first));
    Q42_CALL("gfind3", GlobalFindAtomA("W95T_Q42") != 0);
    Q42_CALL("gdelnum", GlobalDeleteAtom(number));
    Q42_CALL("inittable", InitAtomTable(37));
    local = AddAtomA("W95T_Q42");
    name[0] = '\0';
    length = GetAtomNameA(local, name, sizeof(name));
    probe_start("latom");
    probe_str("range", local >= 0xC000 ? "string" : "low");
    probe_u32("len", length);
    probe_str("name", name);
    probe_str("find", FindAtomA("w95t_q42") == local ? "yes" : "no");
    probe_end();
    Q42_CALL("ldel", DeleteAtom(local));
    Q42_CALL("lfind", FindAtomA("W95T_Q42") != 0);
}

/* ---- dbcs, locale ------------------------------------------------------------- */

static void q42_dbcs(void)
{
    CPINFO info;
    DWORD lead = 0;
    UINT index;
    const char *text = "a\xE9z";

    probe_phase("dbcs");
    for (index = 0; index < 256; index++) {
        if (IsDBCSLeadByte((BYTE) index)) {
            lead++;
        }
    }
    probe_zero(&info, sizeof(info));
    GetCPInfo(CP_ACP, &info);
    probe_start("dbcs");
    probe_u32("lead", lead);
    probe_u32("max", info.MaxCharSize);
    probe_u32("lb0", info.LeadByte[0]);
    probe_end();
    Q42_CALL("lead1252", IsDBCSLeadByteEx(1252, 0x81));
    Q42_CALL("lead932", IsDBCSLeadByteEx(932, 0x81));
    Q42_CALL("next", CharNextA(text) - text);
    Q42_CALL("prev", CharPrevA(text, text + 2) - text);
    probe_start("locale");
    probe_hex("thread", (DWORD) GetThreadLocale());
    probe_hex("sys", (DWORD) GetSystemDefaultLCID());
    probe_hex("user", (DWORD) GetUserDefaultLCID());
    probe_hex("syslang", GetSystemDefaultLangID());
    probe_hex("userlang", GetUserDefaultLangID());
    probe_u32("acp", GetACP());
    probe_u32("oemcp", GetOEMCP());
    probe_end();
}

/* ---- badptr -------------------------------------------------------------------- */

static void q42_bad_line(const char *name, const void *address, UINT length)
{
    probe_start("bad");
    probe_str("f", name);
    probe_u32("n", length);
    probe_u32("read", (DWORD) IsBadReadPtr(address, length));
    probe_u32("write", (DWORD) IsBadWritePtr((void *) address, length));
    probe_u32("str", (DWORD) IsBadStringPtrA((LPCSTR) address, length));
    probe_end();
}

static void q42_badptr(void)
{
    BYTE *readonly = (BYTE *) VirtualAlloc(NULL, 4096, MEM_COMMIT, PAGE_READWRITE);
    BYTE *noaccess = (BYTE *) VirtualAlloc(NULL, 4096, MEM_COMMIT, PAGE_NOACCESS);
    DWORD old = 0;
    FARPROC code = GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetVersion");

    probe_phase("badptr");
    if (readonly != NULL) {
        readonly[0] = 'a';
        readonly[1] = '\0';
        VirtualProtect(readonly, 4096, PAGE_READONLY, &old);
    }
    q42_bad_line("good", q42_buffer, 4);
    q42_bad_line("readonly", readonly, 4);
    q42_bad_line("noaccess", noaccess, 4);
    q42_bad_line("null", NULL, 4);
    q42_bad_line("null0", NULL, 0);
    q42_bad_line("shared", (const void *) 0x80000000, 4);
    q42_bad_line("system", (const void *) 0xC0000000, 4);
    q42_bad_line("top", (const void *) 0xFFFFF000, 4);
    q42_bad_line("span", readonly != NULL ? readonly + 4094 : NULL, 8);
    probe_start("code");
    probe_u32("good", (DWORD) IsBadCodePtr(code));
    probe_u32("null", (DWORD) IsBadCodePtr(NULL));
    probe_end();
    VirtualFree(readonly, 0, MEM_RELEASE);
    VirtualFree(noaccess, 0, MEM_RELEASE);
}

/* ---- misc ------------------------------------------------------------------------- */

static void q42_misc(void)
{
    char text[10];
    HRSRC data;
    HRSRC strings;
    HGLOBAL loaded;
    const char *locked;
    DWORD index;

    probe_phase("misc");
    Q42_CALL("dtlc_exe", DisableThreadLibraryCalls(q42_instance));
    Q42_CALL("dtlc_null", DisableThreadLibraryCalls(NULL));
    for (index = 0; index < 9; index++) {
        text[index] = (char) ('a' + index);
    }
    text[9] = '\0';
    RtlMoveMemory(text + 2, text, 5);
    probe_start("move");
    probe_str("t", text);
    probe_end();
    data = FindResourceA(q42_instance, "Q42DATA", RT_RCDATA);
    loaded = data != NULL ? LoadResource(q42_instance, data) : NULL;
    locked = loaded != NULL ? (const char *) LockResource(loaded) : NULL;
    probe_start("res");
    probe_set("find", data);
    probe_u32("size", data != NULL ? SizeofResource(q42_instance, data) : 0);
    probe_set("load", loaded);
    probe_str("data", locked != NULL ? locked : "-");
    probe_u32("free", loaded != NULL ? (DWORD) FreeResource(loaded) : 9);
    probe_end();
    strings = FindResourceA(q42_instance, MAKEINTRESOURCE(1), RT_STRING);
    probe_start("strres");
    probe_set("block1", strings);
    probe_u32("size", strings != NULL ? SizeofResource(q42_instance, strings) : 0);
    probe_set("block2", FindResourceA(q42_instance, MAKEINTRESOURCE(2), RT_STRING));
    probe_set("block9", FindResourceA(q42_instance, MAKEINTRESOURCE(9), RT_STRING));
    probe_end();
    Q42_CALL("find_missing", FindResourceA(q42_instance, "NOPE", RT_RCDATA) != NULL);
}

/* ---- children ----------------------------------------------------------------- */

static void q42_child(DWORD which)
{
    HANDLE heap;
    void *block;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    probe_start("case");
    probe_u32("n", which);
    probe_end();
    if (which == 1) {
        heap = HeapCreate(0, 4096, 0);
        HeapDestroy(heap);
        Q42_CALL("dead_alloc", HeapAlloc(heap, 0, 16) != NULL);
    } else if (which == 2) {
        heap = HeapCreate(0, 4096, 0);
        block = HeapAlloc(heap, 0, 16);
        Q42_CALL("free1", HeapFree(heap, 0, block));
        Q42_CALL("free2", HeapFree(heap, 0, block));
    } else if (which == 3) {
        DebugBreak();
    }
    probe_start("case_end");
    probe_u32("n", which);
    probe_end();
    probe_exit(0);
}

static void q42_children(void)
{
    DWORD which;

    probe_phase("children");
    for (which = 1; which <= 3; which++) {
        PROCESS_INFORMATION process;
        char arguments[20];
        DWORD code = 0xFFFFFFFF;
        DWORD waited;

        arguments[0] = '/';
        arguments[1] = 'c';
        arguments[2] = 'a';
        arguments[3] = 's';
        arguments[4] = 'e';
        arguments[5] = ' ';
        probe_format_hex(arguments, 6, which);
        if (!probe_spawn_self(arguments, &process)) {
            probe_start("ended");
            probe_u32("n", which);
            probe_str("spawn", "failed");
            probe_end();
            continue;
        }
        waited = WaitForSingleObject(process.hProcess, Q42_WAIT_MS);
        if (waited != WAIT_OBJECT_0) {
            TerminateProcess(process.hProcess, 0xDEADDEAD);
            WaitForSingleObject(process.hProcess, Q42_WAIT_MS);
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        probe_start("ended");
        probe_u32("n", which);
        probe_u32("stopped", waited != WAIT_OBJECT_0);
        probe_hex("code", code);
        probe_end();
    }
}

void w95t_entry(void)
{
    probe_begin(Q42_ID);
    q42_instance = GetModuleHandleA(NULL);
    if (probe_has_argument("/case")) {
        q42_child(probe_argument_hex("/case"));
    }
    probe_in_init(Q42_ID);
    probe_env("start");
    q42_registry();
    q42_mapping();
    q42_heap();
    q42_critsec();
    q42_interlocked();
    q42_muldiv();
    q42_atoms();
    q42_dbcs();
    q42_badptr();
    q42_misc();
    q42_children();
    probe_env("end");
    probe_finish();
}
