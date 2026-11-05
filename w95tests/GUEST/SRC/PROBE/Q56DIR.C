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
 * Files II: names, searches, directories and drives on a FAT disk, with the
 * answers and last errors Windows 95 gives.
 *
 * A console program with no window. It works only inside C:\W95T\TMP\Q56,
 * which it empties and makes first and removes last, and it puts the current
 * directory back as it found it. Of the drives it only reads C:'s volume
 * and asks the type of the others: nothing here touches a floppy or a CD.
 * Every call is made with the last error set to a sentinel, and a line says
 * "err=keep" when the call left it alone.
 *
 *   - find: long, short, mixed-case, dotted and numbered names made, then
 *     FindFirstFileA/FindNextFileA over a dozen patterns, every entry with
 *     its long and short name, attributes and size, in the order returned;
 *   - paths: the current directory, GetFullPathNameA on relative, drive-
 *     relative, rooted and odd names, GetShortPathNameA, short buffers;
 *   - dirs: CreateDirectoryA and RemoveDirectoryA, including a non-empty,
 *     a read-only and the current directory;
 *   - drives: GetLogicalDrives, GetDriveTypeA, GetDiskFreeSpaceA and
 *     GetVolumeInformationA on C:, with short buffers;
 *   - copy: CopyFileA (what it keeps of attributes and times, onto existing
 *     and read-only files, while the source is open) and MoveFileA (across
 *     directories, onto existing names, directories, case changes).
 *
 * Paths inside the work directory are printed with it replaced by "@", and
 * split into fields of 24 characters. Machine-dependent values (the original
 * current directory, the drive mask, free clusters, the volume's label and
 * serial) are printed in fields or lines of their own.
 */

#include "PROBE.H"

#define Q56_ID "Q56DIR"
#define Q56_TMP "C:\\W95T\\TMP"
#define Q56_WORK "C:\\W95T\\TMP\\Q56"
#define Q56_SENTINEL 0xDEADUL
#define Q56_RW (GENERIC_READ | GENERIC_WRITE)
#define Q56_SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE)
#define Q56_ENTRIES 32

static char q56_paths[3][MAX_PATH];
static char q56_original[MAX_PATH];
static char q56_text[MAX_PATH + 2];
static BYTE q56_data[32];

/* ---- helpers --------------------------------------------------------------- */

/* Three buffers, so that a call taking two paths can name both. */
static const char *q56_at(DWORD slot, const char *name)
{
    lstrcpyA(q56_paths[slot], Q56_WORK "\\");
    lstrcatA(q56_paths[slot], name);
    return q56_paths[slot];
}

static void q56_arm(void)
{
    SetLastError(Q56_SENTINEL);
}

static void q56_err(DWORD error)
{
    if (error == Q56_SENTINEL) {
        probe_str("err", "keep");
    } else {
        probe_u32("err", error);
    }
}

static void q56_answer(const char *name, long result, DWORD error)
{
    probe_start("ans");
    probe_str("f", name);
    probe_s32("r", result);
    q56_err(error);
    probe_end();
}

/* Call, read the last error, then print: the error belongs to the call. */
#define Q56_CALL(name, expression)                                                                 \
    do {                                                                                           \
        long q56_r;                                                                                \
        DWORD q56_e;                                                                               \
        q56_arm();                                                                                 \
        q56_r = (long) (expression);                                                               \
        q56_e = GetLastError();                                                                    \
        q56_answer((name), q56_r, q56_e);                                                          \
    } while (0)

/*
 * A path as fields p1 and p2 of up to 24 characters each, with the work
 * directory written "@" when the path starts with it exactly. A longer path
 * loses its tail and says so with "more", so that no line can overflow.
 */
static void q56_path_fields(const char *path)
{
    char chunk[25];
    DWORD prefix = (DWORD) lstrlenA(Q56_WORK);
    DWORD used = 0;
    DWORD index = 0;

    while (index < prefix && path[index] == Q56_WORK[index]) {
        index++;
    }
    if (index == prefix && (path[index] == '\\' || path[index] == '\0')) {
        q56_text[used++] = '@';
    } else {
        index = 0;
    }
    while (path[index] != '\0' && used < MAX_PATH) {
        q56_text[used++] = path[index++];
    }
    q56_text[used] = '\0';
    if (used == 0) {
        probe_str("p1", "-");
        return;
    }
    probe_str("p1", q56_text);
    if (used > 24) {
        for (index = 0; index < 24 && 24 + index < used; index++) {
            chunk[index] = q56_text[24 + index];
        }
        chunk[index] = '\0';
        probe_str("p2", chunk);
    }
    if (used > 48) {
        probe_u32("more", used);
    }
}

/* A file of @p count bytes "0123...", made whole and closed. */
static BOOL q56_make(const char *name, DWORD count)
{
    HANDLE file;
    DWORD index;
    DWORD written = 0;

    SetFileAttributesA(q56_at(0, name), FILE_ATTRIBUTE_NORMAL);
    file =
        CreateFileA(q56_at(0, name), Q56_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    for (index = 0; index < count && index < sizeof(q56_data); index++) {
        q56_data[index] = (BYTE) ('0' + index % 10);
    }
    WriteFile(file, q56_data, count, &written, NULL);
    CloseHandle(file);
    return TRUE;
}

static DWORD q56_attributes(const char *name)
{
    return GetFileAttributesA(q56_at(0, name));
}

static void q56_exists(const char *label, const char *name)
{
    DWORD attributes = q56_attributes(name);

    probe_start("exists");
    probe_str("f", label);
    probe_u32("e", attributes != 0xFFFFFFFF);
    if (attributes != 0xFFFFFFFF) {
        probe_hex("a", attributes);
    }
    probe_end();
}

/* Removes everything under @p directory, then the directory itself. */
static void q56_wipe(const char *directory, DWORD depth)
{
    char pattern[MAX_PATH];
    char child[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE find;

    if (depth > 4 || lstrlenA(directory) + 5 >= MAX_PATH) {
        return;
    }
    lstrcpyA(pattern, directory);
    lstrcatA(pattern, "\\*.*");
    find = FindFirstFileA(pattern, &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (lstrcmpA(found.cFileName, ".") == 0 || lstrcmpA(found.cFileName, "..") == 0) {
                continue;
            }
            if (lstrlenA(directory) + lstrlenA(found.cFileName) + 2 > MAX_PATH) {
                continue;
            }
            lstrcpyA(child, directory);
            lstrcatA(child, "\\");
            lstrcatA(child, found.cFileName);
            SetFileAttributesA(child, FILE_ATTRIBUTE_NORMAL);
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                q56_wipe(child, depth + 1);
            } else {
                DeleteFileA(child);
            }
        } while (FindNextFileA(find, &found));
        FindClose(find);
    }
    SetFileAttributesA(directory, FILE_ATTRIBUTE_NORMAL);
    RemoveDirectoryA(directory);
}

static void q56_current(const char *label)
{
    char path[MAX_PATH];
    DWORD answer;
    DWORD error;

    path[0] = '\0';
    q56_arm();
    answer = GetCurrentDirectoryA(MAX_PATH, path);
    error = GetLastError();
    probe_start("cwd");
    probe_str("f", label);
    probe_u32("r", answer);
    q56_err(error);
    q56_path_fields(path);
    probe_end();
}

static void q56_chdir(const char *label, const char *path)
{
    Q56_CALL(label, SetCurrentDirectoryA(path));
    q56_current(label);
}

/* Back to where the runner started the probe, saying only whether it worked. */
static void q56_back(void)
{
    char path[MAX_PATH];

    Q56_CALL("cd_orig", SetCurrentDirectoryA(q56_original));
    path[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, path);
    probe_start("cwd_back");
    probe_str("same", lstrcmpA(path, q56_original) == 0 ? "yes" : "no");
    probe_end();
}

/* ---- find ------------------------------------------------------------------ */

static void q56_entry(const char *label, DWORD index, const WIN32_FIND_DATAA *found)
{
    probe_start("ent");
    probe_str("p", label);
    probe_u32("i", index);
    probe_str("n", found->cFileName[0] != '\0' ? found->cFileName : "-");
    probe_str("alt", found->cAlternateFileName[0] != '\0' ? found->cAlternateFileName : "-");
    probe_hex("a", found->dwFileAttributes);
    probe_u32("sz", found->nFileSizeLow);
    if (found->nFileSizeHigh != 0) {
        probe_u32("szhi", found->nFileSizeHigh);
    }
    probe_end();
}

/* Every entry a pattern finds, then how the search ended. */
static void q56_find(const char *label, const char *pattern)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD error;
    DWORD count = 0;
    BOOL more;

    probe_zero(&found, sizeof(found));
    q56_arm();
    find = FindFirstFileA(pattern, &found);
    error = GetLastError();
    probe_start("find");
    probe_str("p", label);
    probe_u32("ok", find != INVALID_HANDLE_VALUE);
    q56_err(error);
    probe_end();
    if (find == INVALID_HANDLE_VALUE) {
        return;
    }
    for (;;) {
        q56_entry(label, count, &found);
        count++;
        if (count >= Q56_ENTRIES) {
            break;
        }
        probe_zero(&found, sizeof(found));
        q56_arm();
        more = FindNextFileA(find, &found);
        error = GetLastError();
        if (!more) {
            break;
        }
    }
    probe_start("fend");
    probe_str("p", label);
    probe_u32("n", count);
    q56_err(error);
    probe_end();
    Q56_CALL("close", FindClose(find));
}

static void q56_find_all(void)
{
    static const char *names[17] = {
        "short.txt",     "UPPER.TXT",     "Long File Name.text",
        "longname1.txt", "longname2.txt", "longname3.txt",
        "longname4.txt", "longname5.txt", "longname6.txt",
        "longname7.txt", "MiXeD.Txt",     "a b.c d.txt",
        ".start",        "trail.",        "a+b.txt",
        "page.html",     "noext",
    };
    WIN32_FIND_DATAA found;
    HANDLE find;
    HANDLE file;
    DWORD index;
    DWORD count;
    DWORD error;

    probe_phase("find");
    for (index = 0; index < 17; index++) {
        q56_arm();
        file = CreateFileA(q56_at(1, names[index]), Q56_RW, 0, NULL, CREATE_NEW,
                           FILE_ATTRIBUTE_NORMAL, NULL);
        error = GetLastError();
        probe_start("mk");
        probe_str("n", names[index]);
        probe_u32("ok", file != INVALID_HANDLE_VALUE);
        q56_err(error);
        probe_end();
        if (file != INVALID_HANDLE_VALUE) {
            for (count = 0; count <= index && count < sizeof(q56_data); count++) {
                q56_data[count] = (BYTE) ('a' + count);
            }
            WriteFile(file, q56_data, index + 1, &count, NULL);
            CloseHandle(file);
        }
    }
    Q56_CALL("mkdir_sub", CreateDirectoryA(q56_at(1, "sub"), NULL));
    Q56_CALL("mkdir_long", CreateDirectoryA(q56_at(1, "Sub Directory"), NULL));
    q56_make("sub\\inner.txt", 2);

    q56_find("star", q56_at(1, "*"));
    q56_find("starstar", q56_at(1, "*.*"));
    q56_find("txt", q56_at(1, "*.txt"));
    q56_find("tex", q56_at(1, "*.tex"));
    q56_find("TXT", q56_at(1, "*.TXT"));
    q56_find("qmark", q56_at(1, "long?ame1.*"));
    q56_find("alias", q56_at(1, "LONGNA~1.TXT"));
    q56_find("aliasq", q56_at(1, "LONGNA~?.TXT"));
    q56_find("long", q56_at(1, "Long File Name.text"));
    q56_find("longcase", q56_at(1, "long file name.text"));
    q56_find("noext", q56_at(1, "*."));
    q56_find("trail", q56_at(1, "trail."));
    q56_find("trail_bare", q56_at(1, "trail"));
    q56_find("dotstart", q56_at(1, ".*"));
    q56_find("none", q56_at(1, "nomatch*.zzz"));
    q56_find("none_exact", q56_at(1, "nomatch.zzz"));
    q56_find("sub", q56_at(1, "sub\\*.*"));
    q56_find("sub_bare", q56_at(1, "sub"));
    q56_find("sub_slash", q56_at(1, "sub\\"));
    q56_find("work", Q56_WORK);
    q56_find("nodir", q56_at(1, "nodir\\*.*"));
    q56_find("root", "C:\\");
    q56_find("empty", "");

    /* After the end, and a handle closed twice. */
    find = FindFirstFileA(q56_at(1, "short.txt"), &found);
    if (find != INVALID_HANDLE_VALUE) {
        Q56_CALL("next_end", FindNextFileA(find, &found));
        Q56_CALL("next_again", FindNextFileA(find, &found));
        Q56_CALL("close1", FindClose(find));
        Q56_CALL("close2", FindClose(find));
    }
}

/* ---- paths ----------------------------------------------------------------- */

static void q56_full(const char *label, const char *name, DWORD capacity)
{
    char path[MAX_PATH];
    char *part = (char *) 1;
    DWORD answer;
    DWORD error;

    path[0] = '\0';
    q56_arm();
    answer = GetFullPathNameA(name, capacity, path, &part);
    error = GetLastError();
    probe_start("full");
    probe_str("f", label);
    probe_u32("cap", capacity);
    probe_u32("r", answer);
    q56_err(error);
    if (part == (char *) 1) {
        probe_str("part", "unset");
    } else if (part == NULL) {
        probe_str("part", "null");
    } else if (part >= path && part < path + MAX_PATH) {
        probe_u32("part", (DWORD) (part - path));
    } else {
        probe_str("part", "other");
    }
    if (answer != 0 && answer < capacity) {
        q56_path_fields(path);
    }
    probe_end();
}

static void q56_short(const char *label, const char *name, DWORD capacity)
{
    char path[MAX_PATH];
    DWORD answer;
    DWORD error;

    path[0] = '\0';
    q56_arm();
    answer = GetShortPathNameA(name, path, capacity);
    error = GetLastError();
    probe_start("short");
    probe_str("f", label);
    probe_u32("cap", capacity);
    probe_u32("r", answer);
    q56_err(error);
    if (answer != 0 && answer < capacity) {
        q56_path_fields(path);
    }
    probe_end();
}

static void q56_relative_open(const char *label, const char *name)
{
    HANDLE file;
    DWORD error;

    q56_arm();
    file = CreateFileA(name, GENERIC_READ, Q56_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    probe_start("ropen");
    probe_str("f", label);
    probe_u32("ok", file != INVALID_HANDLE_VALUE);
    q56_err(error);
    if (file != INVALID_HANDLE_VALUE) {
        probe_u32("size", GetFileSize(file, NULL));
        CloseHandle(file);
    }
    probe_end();
}

static void q56_paths_phase(void)
{
    char small[4];
    DWORD answer;
    DWORD error;

    probe_phase("paths");
    q56_original[0] = '\0';
    q56_arm();
    answer = GetCurrentDirectoryA(MAX_PATH, q56_original);
    error = GetLastError();
    /* Where the runner started the probe: its own line, for a test to mask. */
    probe_start("orig");
    probe_u32("r", answer);
    q56_err(error);
    q56_path_fields(q56_original);
    probe_end();
    Q56_CALL("cwd_null", GetCurrentDirectoryA(0, NULL));
    small[0] = 'x';
    small[1] = 'x';
    small[2] = 'x';
    small[3] = '\0';
    q56_arm();
    answer = GetCurrentDirectoryA(3, small);
    error = GetLastError();
    probe_start("cwd_small");
    probe_u32("r", answer);
    q56_err(error);
    probe_u32("first", (BYTE) small[0]);
    probe_end();

    q56_chdir("cd_work", Q56_WORK);
    q56_chdir("cd_sub", "sub");
    q56_chdir("cd_up", "..");
    q56_chdir("cd_long", "Sub Directory");
    q56_chdir("cd_back", Q56_WORK);
    q56_chdir("cd_alias", "SUBDIR~1");
    q56_chdir("cd_back", Q56_WORK);
    q56_chdir("cd_slash", Q56_WORK "\\");
    q56_chdir("cd_dot", ".");
    q56_chdir("cd_nodir", "nodir");
    q56_chdir("cd_file", "short.txt");
    q56_chdir("cd_empty", "");
    q56_chdir("cd_drive", "C:");
    q56_chdir("cd_back", Q56_WORK);

    q56_relative_open("plain", "short.txt");
    q56_relative_open("dot_sub", ".\\sub\\inner.txt");
    q56_relative_open("forward", "sub/inner.txt");
    q56_relative_open("drive_rel", "C:short.txt");
    q56_relative_open("alias", "LONGFI~1.TEX");
    q56_relative_open("long_case", "LONG FILE NAME.TEXT");
    q56_relative_open("dots", "sub\\..\\short.txt");

    q56_full("x", "x.txt", MAX_PATH);
    q56_full("up", "..\\x.txt", MAX_PATH);
    q56_full("dotdot", ".\\a\\..\\b", MAX_PATH);
    q56_full("drive_rel", "C:x.txt", MAX_PATH);
    q56_full("root", "C:\\", MAX_PATH);
    q56_full("rooted", "\\x", MAX_PATH);
    q56_full("trailing", "a\\", MAX_PATH);
    q56_full("long", "Long File Name.text", MAX_PATH);
    q56_full("alias", "LONGFI~1.TEX", MAX_PATH);
    q56_full("forward", "a/b", MAX_PATH);
    q56_full("above", "..\\..\\..\\..\\..\\x", MAX_PATH);
    q56_full("empty", "", MAX_PATH);
    q56_full("trail_dot", "a.b.", MAX_PATH);
    q56_full("lower", "c:\\w95t", MAX_PATH);
    q56_full("wild", "*.txt", MAX_PATH);
    q56_full("dot", ".", MAX_PATH);
    q56_full("up_only", "..", MAX_PATH);
    q56_full("double", "a\\\\b", MAX_PATH);
    q56_full("dir_alone", "sub", MAX_PATH);
    q56_full("short5", "x.txt", 5);
    q56_full("exact", "x.txt", 21);
    q56_full("exact1", "x.txt", 22);

    q56_short("long", q56_at(1, "Long File Name.text"), MAX_PATH);
    q56_short("long_rel", "Long File Name.text", MAX_PATH);
    q56_short("long_lower", q56_at(1, "long file name.text"), MAX_PATH);
    q56_short("short", q56_at(1, "short.txt"), MAX_PATH);
    q56_short("mixed", q56_at(1, "MiXeD.Txt"), MAX_PATH);
    q56_short("dir", q56_at(1, "Sub Directory"), MAX_PATH);
    q56_short("dir_slash", q56_at(1, "Sub Directory\\"), MAX_PATH);
    q56_short("missing", q56_at(1, "Missing Long Name.text"), MAX_PATH);
    q56_short("root", "C:\\", MAX_PATH);
    q56_short("small", q56_at(1, "Long File Name.text"), 5);
    q56_short("empty", "", MAX_PATH);
    q56_back();
}

/* ---- dirs ------------------------------------------------------------------ */

static void q56_dirs(void)
{
    WIN32_FIND_DATAA found;
    HANDLE find;

    probe_phase("dirs");
    Q56_CALL("mk", CreateDirectoryA(q56_at(1, "newdir"), NULL));
    Q56_CALL("mk_again", CreateDirectoryA(q56_at(1, "newdir"), NULL));
    Q56_CALL("mk_noparent", CreateDirectoryA(q56_at(1, "nodir\\x"), NULL));
    Q56_CALL("mk_on_file", CreateDirectoryA(q56_at(1, "short.txt"), NULL));
    Q56_CALL("mk_slash", CreateDirectoryA(q56_at(1, "newdir2\\"), NULL));
    Q56_CALL("mk_star", CreateDirectoryA(q56_at(1, "a*b"), NULL));
    Q56_CALL("mk_empty", CreateDirectoryA("", NULL));
    Q56_CALL("mk_long", CreateDirectoryA(q56_at(1, "Long Directory Name"), NULL));
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(q56_at(1, "Long Directory Name"), &found);
    if (find != INVALID_HANDLE_VALUE) {
        q56_entry("longdir", 0, &found);
        FindClose(find);
    }
    q56_exists("newdir", "newdir");
    q56_exists("newdir2", "newdir2");

    Q56_CALL("rm_full", RemoveDirectoryA(q56_at(1, "sub")));
    Q56_CALL("rm_missing", RemoveDirectoryA(q56_at(1, "nodir")));
    Q56_CALL("rm_missing2", RemoveDirectoryA(q56_at(1, "nodir\\x")));
    Q56_CALL("rm_file", RemoveDirectoryA(q56_at(1, "short.txt")));
    Q56_CALL("rm_slash", RemoveDirectoryA(q56_at(1, "newdir2\\")));
    Q56_CALL("rm_empty", RemoveDirectoryA(""));
    Q56_CALL("rm", RemoveDirectoryA(q56_at(1, "newdir")));
    Q56_CALL("rm_again", RemoveDirectoryA(q56_at(1, "newdir")));

    CreateDirectoryA(q56_at(1, "rodir"), NULL);
    Q56_CALL("ro_set", SetFileAttributesA(q56_at(1, "rodir"), FILE_ATTRIBUTE_READONLY));
    Q56_CALL("rm_ro", RemoveDirectoryA(q56_at(1, "rodir")));
    q56_exists("rodir", "rodir");
    SetFileAttributesA(q56_at(1, "rodir"), FILE_ATTRIBUTE_NORMAL);
    RemoveDirectoryA(q56_at(1, "rodir"));

    CreateDirectoryA(q56_at(1, "hiddir"), NULL);
    SetFileAttributesA(q56_at(1, "hiddir"), FILE_ATTRIBUTE_HIDDEN);
    Q56_CALL("rm_hidden", RemoveDirectoryA(q56_at(1, "hiddir")));
    q56_exists("hiddir", "hiddir");
    SetFileAttributesA(q56_at(1, "hiddir"), FILE_ATTRIBUTE_NORMAL);
    RemoveDirectoryA(q56_at(1, "hiddir"));

    /* The current directory itself, then its parent's view of it. */
    CreateDirectoryA(q56_at(1, "cur"), NULL);
    q56_chdir("cd_cur", q56_at(1, "cur"));
    Q56_CALL("rm_current", RemoveDirectoryA(q56_at(1, "cur")));
    q56_exists("cur", "cur");
    q56_current("after_rm");
    q56_chdir("cd_work", Q56_WORK);
    Q56_CALL("rm_cur_after", RemoveDirectoryA(q56_at(1, "cur")));
    q56_back();
}

/* ---- drives ---------------------------------------------------------------- */

static void q56_type(const char *label, const char *root)
{
    UINT answer;
    DWORD error;

    q56_arm();
    answer = GetDriveTypeA(root);
    error = GetLastError();
    probe_start("dtype");
    probe_str("f", label);
    probe_u32("r", answer);
    q56_err(error);
    probe_end();
}

static void q56_free(const char *label, const char *root)
{
    DWORD per_cluster = 0xEEEE;
    DWORD per_sector = 0xEEEE;
    DWORD free_clusters = 0xEEEE;
    DWORD clusters = 0xEEEE;
    BOOL done;
    DWORD error;

    q56_arm();
    done = GetDiskFreeSpaceA(root, &per_cluster, &per_sector, &free_clusters, &clusters);
    error = GetLastError();
    probe_start("free");
    probe_str("f", label);
    probe_u32("r", (DWORD) done);
    q56_err(error);
    probe_u32("spc", per_cluster);
    probe_u32("bps", per_sector);
    probe_end();
    /* What the disk holds today: a line of its own. */
    probe_start("freem");
    probe_str("f", label);
    probe_u32("free", free_clusters);
    probe_u32("total", clusters);
    probe_end();
}

static void q56_volume(const char *label, const char *root, DWORD name_size, DWORD fs_size)
{
    char name[32];
    char fs[16];
    DWORD serial = 0xEEEE;
    DWORD longest = 0xEEEE;
    DWORD flags = 0xEEEE;
    BOOL done;
    DWORD error;

    probe_zero(name, sizeof(name));
    probe_zero(fs, sizeof(fs));
    q56_arm();
    done = GetVolumeInformationA(root, name_size != 0 ? name : NULL, name_size, &serial, &longest,
                                 &flags, fs_size != 0 ? fs : NULL, fs_size);
    error = GetLastError();
    probe_start("vol");
    probe_str("f", label);
    probe_u32("ncap", name_size);
    probe_u32("fcap", fs_size);
    probe_u32("r", (DWORD) done);
    q56_err(error);
    probe_u32("max", longest);
    probe_hex("flags", flags);
    fs[sizeof(fs) - 1] = '\0';
    probe_str("fs", fs[0] != '\0' ? fs : "-");
    probe_end();
    /* The label and serial belong to this disk. */
    probe_start("volm");
    probe_str("f", label);
    name[sizeof(name) - 1] = '\0';
    probe_str("label", name[0] != '\0' ? name : "-");
    probe_hex("serial", serial);
    probe_end();
}

static void q56_drives(void)
{
    DWORD error;
    DWORD mask;

    probe_phase("drives");
    q56_arm();
    mask = GetLogicalDrives();
    error = GetLastError();
    probe_start("drivesm");
    probe_hex("mask", mask);
    q56_err(error);
    probe_end();
    q56_type("a", "A:\\");
    q56_type("c", "C:\\");
    q56_type("c_lower", "c:\\");
    q56_type("d", "D:\\");
    q56_type("z", "Z:\\");
    q56_type("c_noslash", "C:");
    q56_type("null", NULL);
    q56_type("c_dir", "C:\\W95T\\");
    q56_type("c_dir_noslash", "C:\\W95T");
    q56_type("backslash", "\\");
    q56_type("empty", "");
    q56_free("c", "C:\\");
    q56_free("null", NULL);
    q56_free("c_noslash", "C:");
    q56_free("c_dir", "C:\\W95T\\");
    q56_free("z", "Z:\\");
    q56_volume("c", "C:\\", 32, 16);
    q56_volume("null", NULL, 32, 16);
    q56_volume("c_nobufs", "C:\\", 0, 0);
    q56_volume("c_name1", "C:\\", 1, 16);
    q56_volume("c_fs2", "C:\\", 32, 2);
    q56_volume("c_fs4", "C:\\", 32, 4);
    q56_volume("c_dir", "C:\\W95T\\", 32, 16);
    q56_volume("c_noslash", "C:", 32, 16);
    q56_volume("z", "Z:\\", 32, 16);
}

/* ---- copy ------------------------------------------------------------------ */

/*
 * The times the copy's source is given, in UTC: created 1995-08-24 09:30:01.005,
 * accessed 2000-02-29 10:11:13.5, written 1996-07-15 13:45:27.1234567.
 */
static const FILETIME q56_fixed[3] = {
    {0x2F9835D0UL, 0x01BA7204UL},
    {0x4EE881C0UL, 0x01BF829DUL},
    {0xE156CC07UL, 0x01BB7253UL},
};

/* A file's times and size, read through a handle that shares everything. */
static BOOL q56_stat(const char *name, FILETIME *times, DWORD *size)
{
    HANDLE file;
    BOOL done;

    probe_zero(times, 3 * sizeof(FILETIME));
    *size = 0xFFFFFFFF;
    file = CreateFileA(q56_at(0, name), GENERIC_READ, Q56_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    done = GetFileTime(file, &times[0], &times[1], &times[2]);
    *size = GetFileSize(file, NULL);
    CloseHandle(file);
    return done;
}

static const char *q56_same(const FILETIME *one, const FILETIME *two)
{
    if (one->dwLowDateTime == two->dwLowDateTime && one->dwHighDateTime == two->dwHighDateTime) {
        return "same";
    }
    return "diff";
}

/* What a copy kept of its source: times, size and attributes. */
static void q56_compare(const char *label, const char *source, const char *target)
{
    FILETIME from[3];
    FILETIME to[3];
    DWORD from_size;
    DWORD to_size;
    BOOL have_from;
    BOOL have_to;

    have_from = q56_stat(source, from, &from_size);
    have_to = q56_stat(target, to, &to_size);
    probe_start("cmp");
    probe_str("f", label);
    probe_u32("ok", have_from && have_to);
    probe_str("c", q56_same(&from[0], &to[0]));
    probe_str("a", q56_same(&from[1], &to[1]));
    probe_str("w", q56_same(&from[2], &to[2]));
    probe_str("wfix", q56_same(&to[2], &q56_fixed[2]));
    probe_s32("ssz", (long) from_size);
    probe_s32("tsz", (long) to_size);
    probe_hex("sa", q56_attributes(source));
    probe_hex("ta", q56_attributes(target));
    probe_end();
}

static void q56_size(const char *label, const char *name)
{
    FILETIME times[3];
    DWORD size;

    q56_stat(name, times, &size);
    probe_start("size");
    probe_str("f", label);
    probe_s32("sz", (long) size);
    probe_end();
}

static HANDLE q56_hold(const char *name, DWORD access, DWORD share)
{
    return CreateFileA(q56_at(0, name), access, share, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                       NULL);
}

static void q56_release(HANDLE file)
{
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
}

static void q56_copy(void)
{
    HANDLE file;

    probe_phase("copy");
    q56_make("src.txt", 5);
    file = q56_hold("src.txt", Q56_RW, 0);
    if (file != INVALID_HANDLE_VALUE) {
        Q56_CALL("set_times", SetFileTime(file, &q56_fixed[0], &q56_fixed[1], &q56_fixed[2]));
        CloseHandle(file);
    }
    SetFileAttributesA(q56_at(0, "src.txt"), FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_HIDDEN);
    Q56_CALL("copy_new", CopyFileA(q56_at(1, "src.txt"), q56_at(2, "dst1.txt"), TRUE));
    q56_compare("dst1", "src.txt", "dst1.txt");
    Q56_CALL("copy_exists", CopyFileA(q56_at(1, "src.txt"), q56_at(2, "dst1.txt"), TRUE));
    Q56_CALL("copy_over", CopyFileA(q56_at(1, "src.txt"), q56_at(2, "dst1.txt"), FALSE));
    q56_compare("dst1_over", "src.txt", "dst1.txt");
    SetFileAttributesA(q56_at(0, "src.txt"), FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_READONLY);
    Q56_CALL("copy_ro", CopyFileA(q56_at(1, "src.txt"), q56_at(2, "dst2.txt"), TRUE));
    q56_compare("dst2", "src.txt", "dst2.txt");
    Q56_CALL("copy_onto_ro", CopyFileA(q56_at(1, "src.txt"), q56_at(2, "dst2.txt"), FALSE));
    SetFileAttributesA(q56_at(0, "src.txt"), FILE_ATTRIBUTE_ARCHIVE);
    SetFileAttributesA(q56_at(0, "dst2.txt"), FILE_ATTRIBUTE_ARCHIVE);
    Q56_CALL("copy_missing", CopyFileA(q56_at(1, "nope.txt"), q56_at(2, "x.txt"), FALSE));
    Q56_CALL("copy_nodir", CopyFileA(q56_at(1, "src.txt"), q56_at(2, "nodir\\x.txt"), FALSE));
    Q56_CALL("copy_dir", CopyFileA(q56_at(1, "sub"), q56_at(2, "subcopy"), FALSE));
    q56_exists("subcopy", "subcopy");
    Q56_CALL("copy_onto_dir", CopyFileA(q56_at(1, "src.txt"), q56_at(2, "sub"), FALSE));
    q56_exists("sub", "sub");
    Q56_CALL("copy_self", CopyFileA(q56_at(1, "src.txt"), q56_at(2, "src.txt"), FALSE));
    q56_size("self", "src.txt");
    Q56_CALL("copy_long",
             CopyFileA(q56_at(1, "Long File Name.text"), q56_at(2, "Copy Of Long.text"), TRUE));
    q56_find("copied", q56_at(1, "Copy Of Long.text"));

    /* The source or the target already open. */
    file = q56_hold("src.txt", GENERIC_READ, 0);
    Q56_CALL("src_excl", CopyFileA(q56_at(1, "src.txt"), q56_at(2, "dst3.txt"), FALSE));
    q56_release(file);
    q56_exists("dst3_excl", "dst3.txt");
    file = q56_hold("src.txt", GENERIC_READ, FILE_SHARE_READ);
    Q56_CALL("src_shr", CopyFileA(q56_at(1, "src.txt"), q56_at(2, "dst3.txt"), FALSE));
    q56_release(file);
    file = q56_hold("src.txt", GENERIC_WRITE, Q56_SHARE_ALL);
    Q56_CALL("src_w", CopyFileA(q56_at(1, "src.txt"), q56_at(2, "dst3.txt"), FALSE));
    q56_release(file);
    file = q56_hold("dst1.txt", GENERIC_READ, 0);
    Q56_CALL("dst_excl", CopyFileA(q56_at(1, "src.txt"), q56_at(2, "dst1.txt"), FALSE));
    q56_release(file);
    file = q56_hold("dst1.txt", GENERIC_READ, Q56_SHARE_ALL);
    Q56_CALL("dst_shared", CopyFileA(q56_at(1, "src.txt"), q56_at(2, "dst1.txt"), FALSE));
    q56_release(file);

    /* MoveFileA. */
    q56_make("mv.txt", 3);
    Q56_CALL("mv_dir", MoveFileA(q56_at(1, "mv.txt"), q56_at(2, "sub\\mv.txt")));
    q56_exists("mv_from", "mv.txt");
    q56_exists("mv_to", "sub\\mv.txt");
    Q56_CALL("mv_onto", MoveFileA(q56_at(1, "sub\\mv.txt"), q56_at(2, "short.txt")));
    q56_size("short", "short.txt");
    Q56_CALL("mv_self", MoveFileA(q56_at(1, "short.txt"), q56_at(2, "short.txt")));
    Q56_CALL("mv_self_case", MoveFileA(q56_at(1, "short.txt"), q56_at(2, "SHORT.TXT")));
    q56_find("self_case", q56_at(1, "short.txt"));
    Q56_CALL("mv_case", MoveFileA(q56_at(1, "MiXeD.Txt"), q56_at(2, "MIXED.TXT")));
    q56_find("mixed", q56_at(1, "mixed.txt"));
    Q56_CALL("mv_long", MoveFileA(q56_at(1, "Long File Name.text"), q56_at(2, "Renamed Long.txt")));
    q56_find("renamed", q56_at(1, "Renamed Long.txt"));
    Q56_CALL("mv_alias", MoveFileA(q56_at(1, "LONGNA~2.TXT"), q56_at(2, "second.txt")));
    q56_find("second", q56_at(1, "second.txt"));
    Q56_CALL("mv_to_short", MoveFileA(q56_at(1, "longname3.txt"), q56_at(2, "LN3.TXT")));
    q56_find("ln3", q56_at(1, "LN3.TXT"));
    Q56_CALL("mv_dirname", MoveFileA(q56_at(1, "sub"), q56_at(2, "sub2")));
    q56_exists("sub_old", "sub");
    q56_exists("sub2", "sub2");
    Q56_CALL("mv_dir_into", MoveFileA(q56_at(1, "sub2"), q56_at(2, "Sub Directory\\sub3")));
    q56_exists("sub2_after", "sub2");
    q56_exists("sub3", "Sub Directory\\sub3");
    file = q56_hold("short.txt", GENERIC_READ, Q56_SHARE_ALL);
    Q56_CALL("mv_open", MoveFileA(q56_at(1, "short.txt"), q56_at(2, "short2.txt")));
    q56_release(file);
    q56_exists("open_from", "short.txt");
    q56_exists("open_to", "short2.txt");
    Q56_CALL("mv_nodir", MoveFileA(q56_at(1, "UPPER.TXT"), q56_at(2, "nodir\\x.txt")));
    Q56_CALL("mv_missing", MoveFileA(q56_at(1, "nope.txt"), q56_at(2, "x.txt")));
    SetFileAttributesA(q56_at(0, "UPPER.TXT"), FILE_ATTRIBUTE_READONLY);
    Q56_CALL("mv_ro", MoveFileA(q56_at(1, "UPPER.TXT"), q56_at(2, "UPPER2.TXT")));
    q56_exists("ro_from", "UPPER.TXT");
    q56_exists("ro_to", "UPPER2.TXT");
    Q56_CALL("mv_wild", MoveFileA(q56_at(1, "longname*.txt"), q56_at(2, "lnall.txt")));
    q56_exists("wild_to", "lnall.txt");
    Q56_CALL("mv_star_to", MoveFileA(q56_at(1, "page.html"), q56_at(2, "p*.html")));
    Q56_CALL("mv_empty", MoveFileA("", q56_at(2, "x.txt")));
    q56_find("after", q56_at(1, "*.*"));
}

void w95t_entry(void)
{
    BOOL made;
    DWORD error;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    probe_begin(Q56_ID);
    CreateDirectoryA(Q56_TMP, NULL);
    q56_wipe(Q56_WORK, 0);
    q56_arm();
    made = CreateDirectoryA(Q56_WORK, NULL);
    error = GetLastError();
    probe_start("work");
    probe_u32("made", (DWORD) made);
    q56_err(error);
    probe_end();
    probe_check(made, "work directory");
    if (made) {
        q56_find_all();
        q56_paths_phase();
        q56_dirs();
        q56_drives();
        q56_copy();
        probe_phase("cleanup");
        if (q56_original[0] != '\0') {
            SetCurrentDirectoryA(q56_original);
        }
        q56_wipe(Q56_WORK, 0);
        probe_start("cleanup");
        probe_u32("gone", GetFileAttributesA(Q56_WORK) == 0xFFFFFFFF);
        probe_end();
        RemoveDirectoryA(Q56_TMP);
    }
    probe_finish();
}
