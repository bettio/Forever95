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
 * A freshly formatted 1.44 MB FAT12 volume labelled W95TFLOP: what Windows 95
 * reports of it and writes on it. It is a floppy in A: where Windows 95 has
 * one, and otherwise the one partition of a small second IDE disk, formatted
 * as the floppy is (224 root entries, 512-byte clusters): the reference
 * machine's floppy controller gives Windows 95 no A:. The probe looks for the
 * label on every drive but CD-ROMs and network drives, A: first.
 *
 * A console program with no window, run last. It touches that volume only,
 * and only when GetVolumeInformationA finds it; with critical errors failing
 * instead of asking, a machine without it ends the probe at once with
 * "present=0" (for A:). It never formats and never writes the boot sector or
 * the label. Every call is made with the last error set to a sentinel, and a
 * line says "err=keep" when the call left it alone.
 *
 *   - volume: the drive it is on, GetVolumeInformationA and
 *     GetDiskFreeSpaceA there, and the root's listing (is the label an
 *     entry?);
 *   - cwd: the drive's own current directory, kept or not while the process
 *     works on C:, through GetFullPathNameA, CreateFileA and "=X:";
 *   - keep: KEEP in the root, made and left there for the raw directory
 *     entries to be read on the host: aliases ~1 to ~12 of one long prefix
 *     (~5 deleted and a new name made after it), case-only renames, a
 *     lowercase 8.3 name, blanks, a name of three long-name entries, a
 *     high-ANSI name, the characters only long names hold, a directory, fixed
 *     file times;
 *   - long: a 255- and a 256-character name in the root, and directories
 *     whose paths are 248 and 249 characters long;
 *   - full: the disk filled to 40 KB from the end by SetEndOfFile (by
 *     32 KB writes where it cannot), then written in 32 KB chunks with
 *     WriteFile and with _lwrite until a write fails or comes up short, and
 *     emptied again;
 *   - root: the root directory (224 entries) filled with 20-character names
 *     until a creation fails, then names of two and one entries, then
 *     emptied.
 *
 * A floppy is slow: phases stop making new things after 30 s, and stop
 * cleaning up after 40 s, each saying so. GetVolumeInformationA is taken by
 * name, so the probe runs where it does not exist and says so. Names that
 * are not plain printable ASCII are printed as hex in fields ending in "x".
 * Machine-dependent values (the serial, the time taken) are printed on lines
 * of their own.
 */

#include "PROBE.H"

#define Q72_ID "Q72FLOP"
#define Q72_LABEL "W95TFLOP"
#define Q72_SENTINEL 0xDEADUL
#define Q72_RW (GENERIC_READ | GENERIC_WRITE)
#define Q72_SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE)
#define Q72_MAKE_MS 30000UL
#define Q72_CLEAN_MS 40000UL
#define Q72_CHUNK 32768UL
#define Q72_STEP 262144UL
#define Q72_FILL_MAX 90

typedef BOOL(WINAPI *Q72Volume)(LPCSTR root, LPSTR name, DWORD name_size, LPDWORD serial,
                                LPDWORD longest, LPDWORD flags, LPSTR fs, DWORD fs_size);

static Q72Volume q72_volume;
static char q72_letter = 'A';
static char q72_built[4][MAX_PATH];
static DWORD q72_turn;
static DWORD q72_start;
static char q72_original[MAX_PATH];
static char q72_paths[2][MAX_PATH];
static char q72_text[MAX_PATH];
static char q72_field[32];
static BYTE q72_chunk[Q72_CHUNK];

/*
 * The times KEEP's files are given, in UTC: 0 1996-07-15 13:45:27.1234567,
 * 1 1995-08-24 09:30:01.005, 2 2000-02-29 10:11:13.5, 3 1999-12-31 23:59:58
 * (Q55FILE's).
 */
static const FILETIME q72_fixed[4] = {
    {0xE156CC07UL, 0x01BB7253UL},
    {0x2F9835D0UL, 0x01BA7204UL},
    {0x4EE881C0UL, 0x01BF829DUL},
    {0x243C1300UL, 0x01BF53EBUL},
};

/* ---- helpers --------------------------------------------------------------- */

/*
 * @p rest on the volume's drive: q72_on("\\KEEP") is D:\KEEP on a second disk.
 * Four buffers are used in turn, so that one call can take two paths.
 */
static const char *q72_on(const char *rest)
{
    char *path = q72_built[q72_turn++ % 4];

    path[0] = q72_letter;
    path[1] = ':';
    path[2] = '\0';
    if (lstrlenA(rest) + 3 < MAX_PATH) {
        lstrcatA(path, rest);
    }
    return path;
}

static void q72_arm(void)
{
    SetLastError(Q72_SENTINEL);
}

static void q72_err_as(const char *key, DWORD error)
{
    if (error == Q72_SENTINEL) {
        probe_str(key, "keep");
    } else {
        probe_u32(key, error);
    }
}

/* The answer of the call passed as the argument and the last error it left;
 * the caller arms the sentinel before. */
static void q72_answer(const char *label, long result)
{
    DWORD error = GetLastError();

    probe_start("ans");
    probe_str("f", label);
    probe_s32("r", result);
    q72_err_as("err", error);
    probe_end();
}

/* Whether more than @p limit ms passed since the probe started. */
static int q72_late(DWORD limit)
{
    return GetTickCount() - q72_start > limit;
}

static void q72_budget(const char *where, DWORD done)
{
    probe_start("budget");
    probe_str("at", where);
    probe_u32("done", done);
    probe_end();
}

static const char *q72_in_keep(DWORD slot, const char *name)
{
    lstrcpyA(q72_paths[slot], q72_on("\\KEEP\\"));
    lstrcatA(q72_paths[slot], name);
    return q72_paths[slot];
}

static int q72_same(const char *one, const char *two)
{
    DWORD index = 0;

    while (one[index] != '\0' && one[index] == two[index]) {
        index++;
    }
    return one[index] == two[index];
}

/* Plain: printable ASCII, no bracket, '|' or ';', no outer blank. A plain
 * name longer than a field shows its first 24 characters. */
static int q72_plain(const char *name)
{
    DWORD index;

    for (index = 0; name[index] != '\0'; index++) {
        BYTE value = (BYTE) name[index];

        if (value < 0x20 || value > 0x7E || value == '[' || value == ']' || value == '|' ||
            value == ';') {
            return 0;
        }
    }
    if (index == 0) {
        return 1;
    }
    return name[0] != ' ' && name[index - 1] != ' ';
}

static const char *q72_hex(const char *name)
{
    static const char table[] = "0123456789ABCDEF";
    DWORD index;
    DWORD used = 0;

    for (index = 0; name[index] != '\0' && index < 12; index++) {
        BYTE value = (BYTE) name[index];

        q72_field[used++] = table[value >> 4];
        q72_field[used++] = table[value & 0xF];
    }
    q72_field[used] = '\0';
    return q72_field;
}

static void q72_name_field(const char *key, const char *hex_key, const char *name)
{
    if (q72_plain(name)) {
        probe_str(key, name[0] != '\0' ? name : "-");
    } else {
        probe_str(hex_key, q72_hex(name));
    }
}

/* A file made whole and closed, @p count bytes long; the last error kept as
 * the create left it. */
static BOOL q72_create(const char *path, DWORD count)
{
    HANDLE file;
    DWORD error;
    DWORD written;

    file = CreateFileA(path, Q72_RW, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    if (count != 0) {
        WriteFile(file, "0123456789", count < 10 ? count : 10, &written, NULL);
    }
    CloseHandle(file);
    SetLastError(error);
    return TRUE;
}

static void q72_entry(const char *label, const WIN32_FIND_DATAA *found)
{
    probe_start("ent");
    probe_str("c", label);
    q72_name_field("n", "nx", found->cFileName);
    if (found->cAlternateFileName[0] != '\0') {
        q72_name_field("alt", "altx", found->cAlternateFileName);
    } else {
        probe_str("alt", "-");
    }
    probe_hex("a", found->dwFileAttributes);
    probe_u32("sz", found->nFileSizeLow);
    probe_end();
}

/* Every entry a pattern finds, in the order returned (64 at most). */
static void q72_listing(const char *label, const char *pattern)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD error;
    DWORD count = 0;

    probe_zero(&found, sizeof(found));
    q72_arm();
    find = FindFirstFileA(pattern, &found);
    error = GetLastError();
    if (find != INVALID_HANDLE_VALUE) {
        do {
            q72_entry(label, &found);
            count++;
            probe_zero(&found, sizeof(found));
            q72_arm();
        } while (count < 64 && FindNextFileA(find, &found));
        error = GetLastError();
        FindClose(find);
    }
    probe_start("lst");
    probe_str("c", label);
    probe_u32("n", count);
    q72_err_as("err", error);
    probe_end();
}

/* The entry an exact name finds, with its three times when @p times. */
static void q72_find(const char *label, DWORD number, const char *path, int times)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD error;

    probe_zero(&found, sizeof(found));
    q72_arm();
    find = FindFirstFileA(path, &found);
    error = GetLastError();
    if (find == INVALID_HANDLE_VALUE) {
        probe_start("ent");
        probe_str("c", label);
        probe_u32("i", number);
        probe_str("n", "none");
        q72_err_as("err", error);
        probe_end();
        return;
    }
    FindClose(find);
    q72_entry(label, &found);
    if (times) {
        probe_start("time");
        probe_u32("i", number);
        probe_hex("chi", found.ftCreationTime.dwHighDateTime);
        probe_hex("clo", found.ftCreationTime.dwLowDateTime);
        probe_hex("ahi", found.ftLastAccessTime.dwHighDateTime);
        probe_hex("alo", found.ftLastAccessTime.dwLowDateTime);
        probe_end();
        probe_start("time2");
        probe_u32("i", number);
        probe_hex("whi", found.ftLastWriteTime.dwHighDateTime);
        probe_hex("wlo", found.ftLastWriteTime.dwLowDateTime);
        probe_end();
    }
}

static void q72_free(const char *label)
{
    DWORD per_cluster = 0xEEEE;
    DWORD per_sector = 0xEEEE;
    DWORD free_clusters = 0xEEEE;
    DWORD clusters = 0xEEEE;
    BOOL done;
    DWORD error;

    q72_arm();
    done = GetDiskFreeSpaceA(q72_on("\\"), &per_cluster, &per_sector, &free_clusters, &clusters);
    error = GetLastError();
    probe_start("free");
    probe_str("c", label);
    probe_u32("r", done != 0);
    q72_err_as("err", error);
    probe_u32("spc", per_cluster);
    probe_u32("bps", per_sector);
    probe_u32("free", free_clusters);
    probe_u32("total", clusters);
    probe_end();
}

static DWORD q72_free_bytes(void)
{
    DWORD per_cluster = 0;
    DWORD per_sector = 0;
    DWORD free_clusters = 0;
    DWORD clusters = 0;

    if (!GetDiskFreeSpaceA(q72_on("\\"), &per_cluster, &per_sector, &free_clusters, &clusters)) {
        return 0;
    }
    return free_clusters * per_cluster * per_sector;
}

/* Removes everything under @p directory, then the directory itself. */
static void q72_wipe(const char *directory, DWORD depth)
{
    char pattern[MAX_PATH];
    char child[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE find;

    if (depth > 3 || lstrlenA(directory) + 5 >= MAX_PATH) {
        return;
    }
    lstrcpyA(pattern, directory);
    lstrcatA(pattern, "\\*.*");
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(pattern, &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (q72_same(found.cFileName, ".") || q72_same(found.cFileName, "..") ||
                lstrlenA(directory) + lstrlenA(found.cFileName) + 2 > MAX_PATH) {
                continue;
            }
            lstrcpyA(child, directory);
            lstrcatA(child, "\\");
            lstrcatA(child, found.cFileName);
            SetFileAttributesA(child, FILE_ATTRIBUTE_NORMAL);
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                q72_wipe(child, depth + 1);
            } else {
                DeleteFileA(child);
            }
            probe_zero(&found, sizeof(found));
        } while (FindNextFileA(find, &found));
        FindClose(find);
    }
    SetFileAttributesA(directory, FILE_ATTRIBUTE_NORMAL);
    RemoveDirectoryA(directory);
}

/* ---- volume ---------------------------------------------------------------- */

/*
 * The drive whose volume is labelled W95TFLOP: A: first, then C: to Z:, with
 * CD-ROMs and network drives left alone. B: is skipped, since on a machine
 * with one floppy drive it is A: again and would ask for a disk. A: when no
 * drive holds the volume.
 */
static void q72_seek(void)
{
    char root[4];
    char label[32];
    char system[16];
    DWORD serial;
    DWORD longest;
    DWORD flags;
    DWORD length;
    UINT type;
    char letter;

    lstrcpyA(root, "A:\\");
    for (letter = 'A'; letter <= 'Z'; letter++) {
        root[0] = letter;
        type = GetDriveTypeA(root);
        if (letter == 'B' ||
            (type != DRIVE_REMOVABLE && type != DRIVE_FIXED && type != DRIVE_RAMDISK)) {
            continue;
        }
        probe_zero(label, sizeof(label));
        probe_zero(system, sizeof(system));
        if (!q72_volume(root, label, sizeof(label), &serial, &longest, &flags, system,
                        sizeof(system))) {
            continue;
        }
        label[sizeof(label) - 1] = '\0';
        length = (DWORD) lstrlenA(label);
        while (length > 0 && label[length - 1] == ' ') {
            label[--length] = '\0';
        }
        if (lstrcmpiA(label, Q72_LABEL) == 0) {
            q72_letter = letter;
            return;
        }
    }
}

static BOOL q72_presence(void)
{
    char label[32];
    char system[16];
    DWORD serial = 0xEEEE;
    DWORD longest = 0xEEEE;
    DWORD flags = 0xEEEE;
    DWORD error;
    BOOL done;

    probe_phase("volume");
    q72_volume = (Q72Volume) GetProcAddress(GetModuleHandleA("KERNEL32.DLL"),
                                            "GetVolumeInformationA");
    if (q72_volume != NULL) {
        q72_seek();
    }
    probe_start("drive");
    probe_str("at", q72_on(""));
    probe_end();
    q72_arm();
    probe_start("dtype");
    probe_u32("r", GetDriveTypeA(q72_on("\\")));
    probe_end();
    probe_start("drivesm");
    probe_hex("mask", GetLogicalDrives());
    probe_end();
    if (q72_volume == NULL) {
        probe_start("floppy");
        probe_u32("present", 0);
        probe_str("missing", "GetVolumeInformationA");
        probe_end();
        return FALSE;
    }
    probe_zero(label, sizeof(label));
    probe_zero(system, sizeof(system));
    q72_arm();
    done = q72_volume(q72_on("\\"), label, sizeof(label), &serial, &longest, &flags, system,
                      sizeof(system));
    error = GetLastError();
    label[sizeof(label) - 1] = '\0';
    system[sizeof(system) - 1] = '\0';
    probe_start("floppy");
    probe_u32("present", done != 0);
    q72_err_as("err", error);
    probe_end();
    if (!done) {
        return FALSE;
    }
    probe_start("vol");
    probe_str("label", label[0] != '\0' ? label : "-");
    probe_u32("max", longest);
    probe_hex("flags", flags);
    probe_str("fs", system[0] != '\0' ? system : "-");
    probe_end();
    /* The serial is the volume's own. */
    probe_start("floppym");
    probe_hex("serial", serial);
    probe_end();
    q72_free("start");
    q72_listing("root", q72_on("\\*.*"));
    return TRUE;
}

/* ---- cwd ------------------------------------------------------------------- */

static void q72_where(const char *step)
{
    char variable[4] = "=A:";
    char *part;
    DWORD answer;
    DWORD error;

    q72_text[0] = '\0';
    q72_arm();
    answer = GetCurrentDirectoryA(MAX_PATH, q72_text);
    error = GetLastError();
    probe_start("cwd");
    probe_str("s", step);
    probe_u32("r", answer);
    q72_err_as("err", error);
    probe_str("p", q72_text);
    probe_end();
    q72_text[0] = '\0';
    q72_arm();
    answer = GetFullPathNameA(q72_on("X"), MAX_PATH, q72_text, &part);
    error = GetLastError();
    probe_start("full");
    probe_str("s", step);
    probe_str("f", q72_on("X"));
    probe_u32("r", answer);
    q72_err_as("err", error);
    probe_str("p", q72_text);
    probe_end();
    q72_text[0] = '\0';
    q72_arm();
    answer = GetFullPathNameA(q72_on(""), MAX_PATH, q72_text, &part);
    error = GetLastError();
    probe_start("full");
    probe_str("s", step);
    probe_str("f", q72_on(""));
    probe_u32("r", answer);
    q72_err_as("err", error);
    probe_str("p", q72_text);
    probe_end();
    q72_text[0] = '\0';
    q72_arm();
    variable[1] = q72_letter;
    answer = GetEnvironmentVariableA(variable, q72_text, MAX_PATH);
    error = GetLastError();
    probe_start("env");
    probe_str("s", step);
    probe_u32("r", answer);
    q72_err_as("err", error);
    probe_str("v", answer != 0 && answer < MAX_PATH ? q72_text : "-");
    probe_end();
}

static void q72_open_x(const char *label, DWORD disposition)
{
    HANDLE file;
    DWORD error;

    q72_arm();
    file = CreateFileA(q72_on("X"), Q72_RW, 0, NULL, disposition, FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    probe_start("openx");
    probe_str("c", label);
    probe_u32("ok", file != INVALID_HANDLE_VALUE);
    q72_err_as("err", error);
    probe_end();
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    probe_start("exists");
    probe_u32("root_x", GetFileAttributesA(q72_on("\\X")) != 0xFFFFFFFF);
    probe_u32("sub_x", GetFileAttributesA(q72_on("\\SUB\\X")) != 0xFFFFFFFF);
    probe_end();
}

static void q72_cwd(void)
{
    char *part;

    probe_phase("cwd");
    q72_where("start");
    q72_arm();
    q72_answer("md_sub", (long) CreateDirectoryA(q72_on("\\SUB"), NULL));
    q72_arm();
    q72_answer("cd_sub", (long) SetCurrentDirectoryA(q72_on("\\SUB")));
    q72_where("on_a");
    q72_text[0] = '\0';
    q72_arm();
    q72_answer("full_cx", (long) GetFullPathNameA("C:X", MAX_PATH, q72_text, &part));
    probe_start("fullp");
    probe_str("p", q72_text);
    probe_end();
    q72_open_x("make", CREATE_ALWAYS);
    q72_arm();
    q72_answer("cd_back", (long) SetCurrentDirectoryA(
                              q72_original[0] != '\0' ? q72_original : "C:\\W95T"));
    q72_where("back_on_c");
    q72_open_x("reopen", OPEN_EXISTING);
    q72_arm();
    q72_answer("cd_a_bare", (long) SetCurrentDirectoryA(q72_on("")));
    q72_where("cd_a_bare");
    /* The drive's directory back to its root, so that SUB is nobody's current one. */
    q72_arm();
    q72_answer("cd_a_root", (long) SetCurrentDirectoryA(q72_on("\\")));
    q72_arm();
    q72_answer("cd_back", (long) SetCurrentDirectoryA(
                              q72_original[0] != '\0' ? q72_original : "C:\\W95T"));
    q72_where("a_root");
    q72_arm();
    q72_answer("rd_sub_full", (long) RemoveDirectoryA(q72_on("\\SUB")));
    q72_arm();
    q72_answer("del_x", (long) DeleteFileA(q72_on("\\SUB\\X")));
    DeleteFileA(q72_on("\\X"));
    q72_arm();
    q72_answer("rd_sub", (long) RemoveDirectoryA(q72_on("\\SUB")));
    q72_where("end");
}

/* ---- keep ------------------------------------------------------------------ */

static void q72_alias_name(char *out, DWORD number)
{
    DWORD used;

    lstrcpyA(out, q72_on("\\KEEP\\Keep Alias Name "));
    used = (DWORD) lstrlenA(out);
    out[used++] = (char) ('0' + number / 10 % 10);
    out[used++] = (char) ('0' + number % 10);
    out[used] = '\0';
    lstrcatA(out, ".txt");
}

static void q72_keep_alias(DWORD number)
{
    BOOL made;
    DWORD error;

    q72_alias_name(q72_text, number);
    q72_arm();
    made = q72_create(q72_text, 1);
    error = GetLastError();
    probe_start("mk");
    probe_u32("i", number);
    probe_u32("ok", made != 0);
    q72_err_as("err", error);
    probe_end();
    if (made) {
        q72_find("alias", number, q72_text, 0);
    }
}

static void q72_keep_one(const char *label, DWORD number, const char *name, DWORD size)
{
    q72_arm();
    q72_answer(label, (long) q72_create(q72_in_keep(0, name), size));
    q72_find(label, number, q72_in_keep(0, name), 0);
}

static void q72_keep_times(const char *label, DWORD number, const char *name,
                           const FILETIME *created, const FILETIME *accessed,
                           const FILETIME *written)
{
    HANDLE file;
    BOOL done = FALSE;
    DWORD error;

    file = CreateFileA(q72_in_keep(0, name), Q72_RW, 0, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    q72_arm();
    if (file != INVALID_HANDLE_VALUE) {
        done = SetFileTime(file, created, accessed, written);
    }
    error = GetLastError();
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    probe_start("settime");
    probe_str("c", label);
    probe_u32("i", number);
    probe_u32("r", done != 0);
    q72_err_as("err", error);
    probe_hex("chi", created->dwHighDateTime);
    probe_hex("clo", created->dwLowDateTime);
    probe_end();
    probe_start("settime2");
    probe_u32("i", number);
    probe_hex("ahi", accessed->dwHighDateTime);
    probe_hex("alo", accessed->dwLowDateTime);
    probe_hex("whi", written->dwHighDateTime);
    probe_hex("wlo", written->dwLowDateTime);
    probe_end();
    q72_find(label, number, q72_in_keep(0, name), 1);
}

static void q72_keep(void)
{
    DWORD number;
    BOOL exists;

    probe_phase("keep");
    exists = GetFileAttributesA(q72_on("\\KEEP")) != 0xFFFFFFFF;
    probe_start("pre");
    probe_u32("keep", exists != 0);
    probe_end();
    if (exists) {
        q72_wipe(q72_on("\\KEEP"), 0);
    }
    q72_arm();
    q72_answer("md_keep", (long) CreateDirectoryA(q72_on("\\KEEP"), NULL));
    for (number = 1; number <= 11; number++) {
        q72_keep_alias(number);
    }
    q72_alias_name(q72_text, 5);
    q72_arm();
    q72_answer("del_05", (long) DeleteFileA(q72_text));
    q72_keep_alias(12);

    q72_keep_one("short", 20, "short.txt", 2);
    q72_arm();
    q72_answer("mv_short", (long) MoveFileA(q72_in_keep(0, "short.txt"),
                                            q72_in_keep(1, "SHORT.TXT")));
    q72_find("short2", 20, q72_in_keep(0, "SHORT.TXT"), 0);
    q72_keep_one("mixed", 21, "MiXeD.Txt", 3);
    q72_arm();
    q72_answer("mv_mixed", (long) MoveFileA(q72_in_keep(0, "MiXeD.Txt"),
                                            q72_in_keep(1, "MIXED.TXT")));
    q72_find("mixed2", 21, q72_in_keep(0, "MIXED.TXT"), 0);
    q72_keep_one("lower", 22, "lower.txt", 4);
    q72_keep_one("upper", 23, "UPPER.TXT", 5);
    q72_keep_one("spaces", 24, "with space.txt", 6);
    q72_keep_one("three", 25, "A Name That Needs Three Entries.txt", 7);
    q72_keep_one("high", 26, "Caf\351.txt", 8);
    q72_keep_one("lonly", 27, "a+b,c;d=e[f]g.txt", 9);
    q72_arm();
    q72_answer("md_dir", (long) CreateDirectoryA(q72_in_keep(0, "Sub Dir Long"), NULL));
    q72_find("dir", 28, q72_in_keep(0, "Sub Dir Long"), 0);
    q72_keep_times("lower", 22, "lower.txt", &q72_fixed[1], &q72_fixed[2], &q72_fixed[0]);
    q72_keep_times("spaces", 24, "with space.txt", &q72_fixed[3], &q72_fixed[3], &q72_fixed[3]);
    q72_keep_times("upper", 23, "UPPER.TXT", &q72_fixed[0], &q72_fixed[0], &q72_fixed[1]);
    q72_listing("keep", q72_on("\\KEEP\\*.*"));
}

/* ---- long ------------------------------------------------------------------ */

/* The drive's root and @p count copies of @p letter. */
static void q72_long_name(char *out, char letter, DWORD count)
{
    DWORD used = 3;
    DWORD index;

    out[0] = q72_letter;
    out[1] = ':';
    out[2] = '\\';
    for (index = 0; index < count && used + 1 < MAX_PATH; index++) {
        out[used++] = letter;
    }
    out[used] = '\0';
}

static void q72_long(void)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD count;
    BOOL made;
    DWORD error;

    probe_phase("long");
    for (count = 255; count <= 256; count++) {
        q72_long_name(q72_text, 'n', count);
        q72_arm();
        made = q72_create(q72_text, 0);
        error = GetLastError();
        probe_start("lname");
        probe_u32("len", count);
        probe_u32("ok", made != 0);
        q72_err_as("err", error);
        probe_end();
        if (made) {
            probe_zero(&found, sizeof(found));
            find = FindFirstFileA(q72_on("\\nnn*"), &found);
            probe_start("lfound");
            probe_u32("len", count);
            probe_u32("ok", find != INVALID_HANDLE_VALUE);
            probe_u32("n", (DWORD) lstrlenA(found.cFileName));
            q72_name_field("alt", "altx", found.cAlternateFileName);
            probe_end();
            if (find != INVALID_HANDLE_VALUE) {
                FindClose(find);
            }
            q72_arm();
            q72_answer("del_long", (long) DeleteFileA(q72_text));
        }
    }
    /* Paths of 248 and 249 characters, as one name after the drive's root. */
    for (count = 245; count <= 246; count++) {
        q72_long_name(q72_text, 'd', count);
        q72_arm();
        made = CreateDirectoryA(q72_text, NULL);
        error = GetLastError();
        probe_start("ldir");
        probe_u32("len", count + 3);
        probe_u32("ok", made != 0);
        q72_err_as("err", error);
        probe_end();
        if (made) {
            q72_arm();
            q72_answer("rd_long", (long) RemoveDirectoryA(q72_text));
        }
    }
}

/* ---- full ------------------------------------------------------------------ */

static void q72_full(void)
{
    HANDLE file;
    HFILE old;
    DWORD free_bytes;
    DWORD target;
    DWORD size = 0;
    DWORD steps = 0;
    DWORD index;
    DWORD written;
    DWORD error = Q72_SENTINEL;
    BOOL done = TRUE;
    UINT count;

    probe_phase("full");
    if (q72_late(Q72_MAKE_MS)) {
        q72_budget("full", 0);
        return;
    }
    for (index = 0; index < Q72_CHUNK; index++) {
        q72_chunk[index] = (BYTE) ('a' + index % 26);
    }
    free_bytes = q72_free_bytes();
    probe_start("fullm");
    probe_u32("free", free_bytes);
    probe_end();
    if (free_bytes < 81920) {
        return;
    }
    target = (free_bytes - 40960) & ~511UL;
    q72_arm();
    file = CreateFileA(q72_on("\\FILL1.DAT"), Q72_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                       NULL);
    q72_answer("mk_fill1", (long) (file != INVALID_HANDLE_VALUE));
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    /* Grown in steps, so that the time can be watched between them. */
    while (size < target && done) {
        if (q72_late(Q72_MAKE_MS)) {
            q72_budget("extend", steps);
            break;
        }
        size = size + Q72_STEP < target ? size + Q72_STEP : target;
        SetFilePointer(file, (LONG) size, NULL, FILE_BEGIN);
        q72_arm();
        done = SetEndOfFile(file);
        error = GetLastError();
        steps++;
    }
    probe_start("extend");
    probe_u32("ok", done != 0);
    q72_err_as("err", error);
    probe_u32("reached", size == target && done);
    probe_u32("steps", steps);
    probe_end();
    if (!done) {
        /* SetEndOfFile could not grow it: written in chunks instead. */
        size = SetFilePointer(file, 0, NULL, FILE_END);
        steps = 0;
        while (size != 0xFFFFFFFF && size + Q72_CHUNK <= target) {
            if (q72_late(Q72_MAKE_MS)) {
                q72_budget("chunks", steps);
                break;
            }
            written = 0;
            if (!WriteFile(file, q72_chunk, Q72_CHUNK, &written, NULL) || written != Q72_CHUNK) {
                break;
            }
            size += written;
            steps++;
        }
        probe_start("chunks");
        probe_u32("n", steps);
        probe_u32("size", GetFileSize(file, NULL));
        probe_end();
    }
    CloseHandle(file);
    q72_free("extended");

    /* WriteFile in 32 KB chunks into what is left. */
    q72_arm();
    file = CreateFileA(q72_on("\\FILL2.DAT"), Q72_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                       NULL);
    q72_answer("mk_fill2", (long) (file != INVALID_HANDLE_VALUE));
    if (file != INVALID_HANDLE_VALUE) {
        for (index = 0; index < 6; index++) {
            if (q72_late(Q72_MAKE_MS)) {
                q72_budget("writefile", index);
                break;
            }
            written = 0xFFFF;
            q72_arm();
            done = WriteFile(file, q72_chunk, Q72_CHUNK, &written, NULL);
            error = GetLastError();
            probe_start("wf");
            probe_u32("i", index);
            probe_u32("ok", done != 0);
            probe_u32("n", written);
            q72_err_as("err", error);
            probe_end();
            if (!done || written != Q72_CHUNK) {
                break;
            }
        }
        written = 0xFFFF;
        q72_arm();
        done = WriteFile(file, q72_chunk, 512, &written, NULL);
        error = GetLastError();
        probe_start("wfafter");
        probe_u32("ok", done != 0);
        probe_u32("n", written);
        q72_err_as("err", error);
        probe_u32("size", GetFileSize(file, NULL));
        probe_end();
        CloseHandle(file);
    }
    q72_free("full");
    q72_arm();
    q72_answer("del_fill2", (long) DeleteFileA(q72_on("\\FILL2.DAT")));

    /* The same with _lwrite. */
    q72_arm();
    old = _lcreat(q72_on("\\FILL3.DAT"), 0);
    q72_answer("mk_fill3", (long) (old != HFILE_ERROR));
    if (old != HFILE_ERROR) {
        for (index = 0; index < 6; index++) {
            if (q72_late(Q72_MAKE_MS)) {
                q72_budget("lwrite", index);
                break;
            }
            q72_arm();
            count = _lwrite(old, (LPCSTR) q72_chunk, (UINT) Q72_CHUNK);
            error = GetLastError();
            probe_start("lw");
            probe_u32("i", index);
            probe_s32("r", (long) count);
            q72_err_as("err", error);
            probe_end();
            if (count != Q72_CHUNK) {
                break;
            }
        }
        q72_arm();
        count = _lwrite(old, (LPCSTR) q72_chunk, 512);
        error = GetLastError();
        probe_start("lwafter");
        probe_s32("r", (long) count);
        q72_err_as("err", error);
        probe_s32("end", _llseek(old, 0, 2));
        probe_end();
        _lclose(old);
    }
    q72_arm();
    q72_answer("del_fill3", (long) DeleteFileA(q72_on("\\FILL3.DAT")));
    q72_arm();
    q72_answer("del_fill1", (long) DeleteFileA(q72_on("\\FILL1.DAT")));
    q72_free("emptied");
}

/* ---- root ------------------------------------------------------------------ */

static void q72_fill_name(char *out, DWORD number)
{
    DWORD used;

    lstrcpyA(out, q72_on("\\Root Fill Name "));
    used = (DWORD) lstrlenA(out);
    out[used++] = (char) ('0' + number / 100 % 10);
    out[used++] = (char) ('0' + number / 10 % 10);
    out[used++] = (char) ('0' + number % 10);
    out[used] = '\0';
    lstrcatA(out, ".x");
}

static void q72_root(void)
{
    DWORD made = 0;
    DWORD number;
    DWORD gone = 0;
    DWORD error = Q72_SENTINEL;
    BOOL done = TRUE;

    probe_phase("root");
    if (q72_late(Q72_MAKE_MS)) {
        q72_budget("root", 0);
        return;
    }
    q72_arm();
    q72_answer("mk_fill0", (long) q72_create(q72_on("\\FILL0.X"), 0));
    /* 20-character names: two long-name entries and the short one each. */
    for (number = 1; number <= Q72_FILL_MAX; number++) {
        if (q72_late(Q72_MAKE_MS)) {
            q72_budget("fill", made);
            break;
        }
        q72_fill_name(q72_text, number);
        q72_arm();
        done = q72_create(q72_text, 0);
        error = GetLastError();
        if (!done) {
            break;
        }
        made++;
    }
    probe_start("fill");
    probe_u32("made", made);
    probe_u32("ok", done != 0);
    q72_err_as("err", error);
    probe_end();
    q72_arm();
    q72_answer("mk_two", (long) q72_create(q72_on("\\Fill Two.x"), 0));
    q72_arm();
    q72_answer("mk_one", (long) q72_create(q72_on("\\FILL1.X"), 0));
    q72_arm();
    q72_answer("mk_dir", (long) CreateDirectoryA(q72_on("\\FILLDIR"), NULL));
    q72_free("root_full");
    /* Emptied again, as far as the time allows. */
    for (number = 1; number <= made; number++) {
        if (q72_late(Q72_CLEAN_MS)) {
            q72_budget("unfill", gone);
            break;
        }
        q72_fill_name(q72_text, number);
        if (DeleteFileA(q72_text)) {
            gone++;
        }
    }
    probe_start("unfill");
    probe_u32("gone", gone);
    probe_end();
    q72_arm();
    q72_answer("del_fill0", (long) DeleteFileA(q72_on("\\FILL0.X")));
    q72_arm();
    q72_answer("del_two", (long) DeleteFileA(q72_on("\\Fill Two.x")));
    q72_arm();
    q72_answer("del_one", (long) DeleteFileA(q72_on("\\FILL1.X")));
    RemoveDirectoryA(q72_on("\\FILLDIR"));
}

void w95t_entry(void)
{
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    probe_begin(Q72_ID);
    q72_start = GetTickCount();
    q72_original[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, q72_original);
    if (q72_presence()) {
        q72_cwd();
        q72_keep();
        q72_long();
        q72_full();
        q72_root();
        probe_phase("end");
        q72_listing("root_end", q72_on("\\*.*"));
        q72_free("end");
        if (q72_original[0] != '\0') {
            SetCurrentDirectoryA(q72_original);
        }
        /* How long the volume took belongs to this machine. */
        probe_start("timem");
        probe_u32("ms", GetTickCount() - q72_start);
        probe_end();
    }
    probe_finish();
}
