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
 * VERSION.DLL's answers past what W2's Q102VER asked: where a bare name is
 * looked for, VerLanguageNameA's names and cuts, VerQueryValueA over a
 * program's own raw (Unicode) version resource, and GetFileVersionInfoA with a
 * short length. What it finds is taken for the 16-bit VER.DLL's rules too. A
 * console program; one entry, Q108VER:
 *
 *   - size: GetFileVersionInfoSizeA's size, handle and error for bare names
 *     (USER.EXE, user.exe, USER32.DLL, VER.DLL, NOTEPAD.EXE, its own),
 *     a relative path and a missing name;
 *   - order: one name in five places (the current directory, Windows,
 *     System, the program's own and C:\WINDOWS\COMMAND on the PATH), each a
 *     copy of a different file; the name is asked for, the copy found is
 *     deleted, and so on until none is left; every copy is deleted again;
 *   - names: every language id up to 5000h whose name is its own, not the
 *     name of id 0, and how many answer that name or nothing;
 *   - cuts: a name cut by nSize 1, 8, 23 and 24, and unknown ids;
 *   - raw: VerQueryValueA on the program's own RT_VERSION as LoadResource
 *     gives it, a binary node and a text node;
 *   - short: GetFileVersionInfoA with dwLen 100 and 0, and how many bytes
 *     each wrote;
 *   - zero: a name with nSize 0, last of all, because it ended the probe on
 *     Windows 95.
 *
 * The calls are taken with GetProcAddress, so no VERSION.LIB is needed.
 */

#include "PROBEPX.H"

#define Q108V_ID "Q108VER"
#define Q108V_TWIN "Q108TW32.DLL"
#define Q108V_PLACES 5
#define Q108V_BLOCK 4096
#define Q108V_TEXT 64
#define Q108V_LAST_ID 0x5000UL

typedef DWORD(WINAPI *Q108VSize)(LPSTR name, LPDWORD handle);
typedef BOOL(WINAPI *Q108VInfo)(LPSTR name, DWORD handle, DWORD length, LPVOID data);
typedef BOOL(WINAPI *Q108VQuery)(LPVOID block, LPSTR path, LPVOID *value, PUINT length);
typedef DWORD(WINAPI *Q108VName)(DWORD language, LPSTR name, DWORD size);

static Q108VSize q108v_size;
static Q108VInfo q108v_info;
static Q108VQuery q108v_query;
static Q108VName q108v_name;

static BYTE q108v_block[Q108V_BLOCK];
static char q108v_neutral[Q108V_TEXT];

typedef struct
{
    const char *name;
    char path[MAX_PATH];
    DWORD size;
    BOOL present;
} Q108VPlace;

static Q108VPlace q108v_places[Q108V_PLACES];

/* Text fit for a line: no ';' and no '|', nothing outside ASCII's printable. */
static void q108v_clean(char *out, const char *in, DWORD size)
{
    DWORD i;

    for (i = 0; i + 1 < size && in[i] != '\0'; i++) {
        out[i] = (in[i] >= ' ' && in[i] < 127 && in[i] != ';' && in[i] != '|') ? in[i] : '?';
    }
    out[i] = '\0';
}

static DWORD q108v_length(const char *text)
{
    DWORD n = 0;

    while (text[n] != '\0') {
        n++;
    }
    return n;
}

static int q108v_same(const char *a, const char *b)
{
    DWORD i;

    for (i = 0; a[i] == b[i]; i++) {
        if (a[i] == '\0') {
            return 1;
        }
    }
    return 0;
}

static void q108v_join(char *out, const char *dir, const char *name)
{
    DWORD at = 0;
    DWORD i;

    for (i = 0; dir[i] != '\0' && at + 2 < MAX_PATH; i++) {
        out[at++] = dir[i];
    }
    if (at > 0 && out[at - 1] != '\\') {
        out[at++] = '\\';
    }
    for (i = 0; name[i] != '\0' && at + 1 < MAX_PATH; i++) {
        out[at++] = name[i];
    }
    out[at] = '\0';
}

static DWORD q108v_ask(const char *tag, const char *name)
{
    DWORD handle = 0xDEADBEEFUL;
    DWORD size;

    SetLastError(0xBEEFUL);
    size = q108v_size((LPSTR) name, &handle);
    probe_start("size");
    probe_str("n", tag);
    probe_str("name", name);
    probe_u32("size", size);
    probe_hex("handle", handle);
    probe_u32("err", GetLastError());
    probe_end();
    return size;
}

static void q108v_size_phase(void)
{
    char dir[MAX_PATH];
    char own[MAX_PATH];

    GetCurrentDirectoryA(sizeof(dir), dir);
    probe_start("cwd");
    probe_str("dir", dir);
    probe_end();
    GetModuleFileNameA(NULL, own, sizeof(own));
    probe_start("own");
    probe_str("path", own);
    probe_end();
    q108v_ask("bare_user", "USER.EXE");
    q108v_ask("bare_lower", "user.exe");
    q108v_ask("bare_user32", "USER32.DLL");
    q108v_ask("bare_ver", "VER.DLL");
    q108v_ask("bare_notepad", "NOTEPAD.EXE");
    q108v_ask("bare_own", "Q108VER.EXE");
    q108v_ask("bare_missing", "NOSUCH.DLL");
    q108v_ask("relative", "..\\WINDOWS\\SYSTEM\\USER.EXE");
}

static void q108v_order_phase(void)
{
    static const char *const names[Q108V_PLACES] = {"cwd", "windows", "system", "own", "path"};
    static const char *const sources[Q108V_PLACES] = {
        "C:\\WINDOWS\\SYSTEM\\USER32.DLL", "C:\\WINDOWS\\SYSTEM\\VER.DLL",
        "C:\\WINDOWS\\SYSTEM\\USER.EXE", "C:\\WINDOWS\\SYSTEM\\GDI.EXE",
        "C:\\WINDOWS\\SYSTEM\\KRNL386.EXE"};
    char dirs[Q108V_PLACES][MAX_PATH];
    DWORD step;
    DWORD handle;
    int i;
    int j;
    int unique = 1;

    GetCurrentDirectoryA(MAX_PATH, dirs[0]);
    GetWindowsDirectoryA(dirs[1], MAX_PATH);
    GetSystemDirectoryA(dirs[2], MAX_PATH);
    GetModuleFileNameA(NULL, dirs[3], MAX_PATH);
    for (i = (int) q108v_length(dirs[3]); i > 0 && dirs[3][i - 1] != '\\'; i--) {
    }
    dirs[3][i > 1 ? i - 1 : i] = '\0';
    q108v_join(dirs[4], "C:\\WINDOWS", "COMMAND");
    for (i = 0; i < Q108V_PLACES; i++) {
        q108v_places[i].name = names[i];
        q108v_join(q108v_places[i].path, dirs[i], Q108V_TWIN);
        q108v_places[i].size = q108v_size((LPSTR) sources[i], &handle);
        q108v_places[i].present = CopyFileA(sources[i], q108v_places[i].path, FALSE);
        probe_start("twin");
        probe_str("place", names[i]);
        probe_str("path", q108v_places[i].path);
        probe_u32("size", q108v_places[i].size);
        probe_u32("made", (DWORD) q108v_places[i].present);
        probe_end();
    }
    for (i = 0; i < Q108V_PLACES; i++) {
        for (j = i + 1; j < Q108V_PLACES; j++) {
            if (q108v_places[i].size == q108v_places[j].size) {
                unique = 0;
            }
        }
    }
    probe_start("twin");
    probe_u32("sizes_unique", (DWORD) unique);
    probe_end();
    for (step = 0; step <= Q108V_PLACES; step++) {
        DWORD size;
        int found = -1;

        handle = 0xDEADBEEFUL;
        SetLastError(0xBEEFUL);
        size = q108v_size(Q108V_TWIN, &handle);
        for (i = 0; i < Q108V_PLACES; i++) {
            if (q108v_places[i].present && q108v_places[i].size == size) {
                found = i;
            }
        }
        probe_start("order");
        probe_u32("step", step);
        probe_u32("size", size);
        probe_u32("err", GetLastError());
        probe_str("found", found >= 0 ? q108v_places[found].name : "none");
        probe_end();
        if (found < 0 || !unique) {
            break;
        }
        q108v_places[found].present = !DeleteFileA(q108v_places[found].path);
    }
    for (i = 0; i < Q108V_PLACES; i++) {
        if (q108v_places[i].present) {
            probe_start("twin");
            probe_str("left", q108v_places[i].name);
            probe_u32("deleted", (DWORD) DeleteFileA(q108v_places[i].path));
            probe_end();
        }
    }
}

static void q108v_names_phase(void)
{
    char name[300];
    char shown[Q108V_TEXT];
    DWORD id;
    DWORD length;
    DWORD as_neutral = 0;
    DWORD as_nothing = 0;

    length = q108v_name(0, q108v_neutral, sizeof(q108v_neutral));
    probe_start("neutral");
    probe_u32("ret", length);
    q108v_clean(shown, q108v_neutral, sizeof(shown));
    probe_str("text", shown);
    probe_end();
    for (id = 1; id <= Q108V_LAST_ID; id++) {
        name[0] = '\0';
        length = q108v_name(id, name, sizeof(name));
        if (length == 0) {
            as_nothing++;
        } else if (q108v_same(name, q108v_neutral)) {
            as_neutral++;
        } else {
            probe_start("name");
            probe_hex("id", id);
            probe_u32("ret", length);
            q108v_clean(shown, name, sizeof(shown));
            probe_str("text", shown);
            probe_end();
        }
    }
    probe_start("names");
    probe_u32("as_neutral", as_neutral);
    probe_u32("as_nothing", as_nothing);
    probe_end();
}

static void q108v_cut(const char *tag, DWORD id, DWORD size)
{
    char name[300];
    char shown[Q108V_TEXT];
    DWORD length;
    DWORD i;

    for (i = 0; i + 1 < sizeof(name); i++) {
        name[i] = '#';
    }
    name[sizeof(name) - 1] = '\0';
    length = q108v_name(id, name, size);
    name[40] = '\0';
    q108v_clean(shown, name, sizeof(shown));
    probe_start("cut");
    probe_str("n", tag);
    probe_hex("id", id);
    probe_u32("size", size);
    probe_u32("ret", length);
    probe_str("text", shown);
    probe_end();
}

static void q108v_cuts_phase(void)
{
    q108v_cut("us", 0x0409, 260);
    q108v_cut("it8", 0x0410, 8);
    q108v_cut("us1", 0x0409, 1);
    q108v_cut("us23", 0x0409, 23);
    q108v_cut("us24", 0x0409, 24);
    q108v_cut("unknown1", 0x0001, 260);
    q108v_cut("unknown1234", 0x1234, 260);
}

/* The unknown id first: for a known one, a size of 0 is what faulted. */
static void q108v_zero_phase(void)
{
    q108v_cut("unknown0", 0x1234, 0);
    q108v_cut("us0", 0x0409, 0);
}

/* @p count bytes at @p bytes as hex, 16 a line. */
static void q108v_dump(const char *tag, const void *bytes, DWORD count)
{
    static const char digits[] = "0123456789ABCDEF";
    const BYTE *b = (const BYTE *) bytes;
    char line[40];
    DWORD at;
    DWORD i;

    for (at = 0; at < count; at += 16) {
        for (i = 0; i < 16 && at + i < count; i++) {
            line[2 * i] = digits[b[at + i] >> 4];
            line[2 * i + 1] = digits[b[at + i] & 15];
        }
        line[2 * i] = '\0';
        probe_start(tag);
        probe_u32("at", at);
        probe_str("hex", line);
        probe_end();
    }
}

static void q108v_raw_query(const char *tag, LPVOID block, const char *path)
{
    LPVOID value = (LPVOID) 0x12345678UL;
    UINT length = 0x5555;
    BOOL ok;

    ok = q108v_query(block, (LPSTR) path, &value, &length);
    probe_start("raw");
    probe_str("n", tag);
    probe_str("path", path);
    probe_u32("ok", (DWORD) ok);
    probe_u32("len", length);
    probe_s32("delta", ok ? (long) ((BYTE *) value - (BYTE *) block) : -1L);
    probe_end();
}

static void q108v_raw_phase(void)
{
    HRSRC found = FindResourceA(NULL, MAKEINTRESOURCE(1), MAKEINTRESOURCE(16));
    HGLOBAL loaded = found != NULL ? LoadResource(NULL, found) : NULL;
    LPVOID block = loaded != NULL ? LockResource(loaded) : NULL;

    probe_start("raw");
    probe_set("block", block);
    probe_u32("bytes", found != NULL ? SizeofResource(NULL, found) : 0);
    probe_end();
    if (block == NULL) {
        return;
    }
    q108v_dump("rawhead", block, 64);
    q108v_raw_query("root", block, "\\");
    q108v_raw_query("translation", block, "\\VarFileInfo\\Translation");
    q108v_raw_query("text", block, "\\StringFileInfo\\040904B0\\FileVersion");
    q108v_raw_query("table", block, "\\StringFileInfo\\040904B0");
}

static DWORD q108v_written(DWORD count)
{
    DWORD i;
    DWORD changed = 0;

    for (i = 0; i < count && i < Q108V_BLOCK; i++) {
        if (q108v_block[i] != 0xCC) {
            changed++;
        }
    }
    return changed;
}

static void q108v_short(const char *tag, const char *name, DWORD length)
{
    DWORD handle = 0;
    DWORD size = q108v_size((LPSTR) name, &handle);
    DWORD i;
    BOOL ok;

    for (i = 0; i < Q108V_BLOCK; i++) {
        q108v_block[i] = 0xCC;
    }
    SetLastError(0xBEEFUL);
    ok = q108v_info((LPSTR) name, handle, length, q108v_block);
    probe_start("short");
    probe_str("n", tag);
    probe_u32("size", size);
    probe_u32("len", length);
    probe_u32("ok", (DWORD) ok);
    probe_u32("err", GetLastError());
    probe_u32("written", q108v_written(size + 64));
    probe_end();
}

static void q108v_short_phase(void)
{
    q108v_short("user_exe", "C:\\WINDOWS\\SYSTEM\\USER.EXE", 100);
    q108v_short("user_exe", "C:\\WINDOWS\\SYSTEM\\USER.EXE", 0);
    q108v_short("user32", "C:\\WINDOWS\\SYSTEM\\USER32.DLL", 100);
    q108v_short("user32", "C:\\WINDOWS\\SYSTEM\\USER32.DLL", 0);
}

void w95t_entry(void)
{
    HMODULE version;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    probe_begin(Q108V_ID);
    probe_env("start");
    version = LoadLibraryA("VERSION.DLL");
    q108v_size = (Q108VSize) GetProcAddress(version, "GetFileVersionInfoSizeA");
    q108v_info = (Q108VInfo) GetProcAddress(version, "GetFileVersionInfoA");
    q108v_query = (Q108VQuery) GetProcAddress(version, "VerQueryValueA");
    q108v_name = (Q108VName) GetProcAddress(version, "VerLanguageNameA");
    probe_start("have");
    probe_set("version", (const void *) version);
    probe_set("size", (const void *) q108v_size);
    probe_set("info", (const void *) q108v_info);
    probe_set("query", (const void *) q108v_query);
    probe_set("name", (const void *) q108v_name);
    probe_end();
    probe_check(q108v_size != NULL && q108v_info != NULL && q108v_query != NULL &&
                    q108v_name != NULL,
                "version_calls");
    if (q108v_size != NULL && q108v_info != NULL && q108v_query != NULL && q108v_name != NULL) {
        probe_phase("size");
        q108v_size_phase();
        probe_phase("order");
        q108v_order_phase();
        probe_phase("names");
        q108v_names_phase();
        probe_phase("cuts");
        q108v_cuts_phase();
        probe_phase("short");
        q108v_short_phase();
        probe_phase("raw");
        q108v_raw_phase();
        probe_env("end");
        probe_phase("zero");
        q108v_zero_phase();
    }
    probe_finish();
}
