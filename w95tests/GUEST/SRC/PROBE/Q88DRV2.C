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
 * Two drives again, and a drive with no disc: what Q77DRV left open. The
 * second IDE disk labelled W95TFLOP (D: on the reference machine, beside C:)
 * and the CD-ROM drive (E: there), found by their label and their type. A
 * console program with no window:
 *
 *   - volume: where the disk and the CD-ROM drive are;
 *   - volfs: GetVolumeInformationA with the file system's buffer too small
 *     and the label's big enough, with both too small, with the file
 *     system's of no bytes, on D: (labelled, FAT) and on C: (FAT32, with no
 *     label), the buffers filled with '#' first;
 *   - nomedia: on the CD-ROM drive with no disc in it, the serial a failed
 *     GetVolumeInformationA writes, under two fills; a subdirectory made
 *     current, searched, asked for, made, removed and opened in; copies and
 *     moves to it, from it and within it; a watchdog closes any box;
 *   - percwd: four children (this program with /q88kid), started after the
 *     probe moved off its start directory on C:, then after it moved to D:,
 *     each in a directory of the other drive or in the probe's own: where
 *     each puts "C:X" and "D:X", and where "C:" and "D:" take it; the probe
 *     says the same of itself, and once it is back where it started;
 *   - xcopy: CopyFileA from C: onto a file of D: held open for reading with
 *     each sharing, for writing, and the other way; onto a file whose
 *     creation time was set back, across the drives both ways and on one;
 *   - full: D: filled to its last cluster: copies onto files there of one
 *     cluster, small and large, onto new names, empty and not, and a move;
 *     then D:'s root filled with names to its last entry: a directory made
 *     in the full root, a file made there, a directory made in a
 *     subdirectory with room; one root entry freed and the directory tried
 *     again; then the clusters freed with the root full again.
 *
 * It works in D:\Q88 and C:\W95T\TMP\Q88, which it empties and makes first
 * and removes last, and names its root files "R<three digits>.X", removed
 * last too; D: is left as it was found. Of the CD-ROM drive it asks only while
 * it is empty. With critical errors failing instead of asking, a machine
 * without the disk prints "present=0" and leaves out the disk's phases, and
 * one without a CD-ROM drive leaves out nomedia. Every call is made with the
 * last error set to a sentinel, and a line says "err=keep" when the call left
 * it alone. Machine-dependent values (the drive mask, serials, free space,
 * times) are printed on lines of their own.
 */

#include "PROBE.H"

#define Q88_ID "Q88DRV2"
#define Q88_KID "/q88kid"
#define Q88_LABEL "W95TFLOP"
#define Q88_SENTINEL 0xDEADUL
#define Q88_RW (GENERIC_READ | GENERIC_WRITE)
#define Q88_SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE)
#define Q88_TMP "C:\\W95T\\TMP"
#define Q88_CWORK "C:\\W95T\\TMP\\Q88"
#define Q88_SHARE "Q88SHARE"
#define Q88_DEPTH "Q88DEPTH"
#define Q88_KID_CODE 0x88000000UL
#define Q88_SLOTS 16
#define Q88_TEXT 48
#define Q88_WAIT_MS 10000UL
/* No phase starts after this; cleaning up always runs. */
#define Q88_LATE_MS 30000UL
#define Q88_PART 32768UL
#define Q88_STEP 262144UL
#define Q88_BIG 2000UL
/* The disk filled only when it is the small one: never a big disk by mistake. */
#define Q88_FILL_MAX 0x800000UL
#define Q88_FILL_MIN 0x28000UL
#define Q88_ROOT_MAX 300
#define Q88_BOXES 8
#define Q88_SEEN 32
#define Q88_WATCH_ROUNDS 240

/* What a child leaves for its parent: one answer, error and path a slot. */
typedef struct Q88Slot
{
    char label[12];
    DWORD r;
    DWORD err;
    char text[Q88_TEXT];
} Q88Slot;

typedef struct Q88Share
{
    DWORD letter;
    DWORD done;
    DWORD count;
    Q88Slot slots[Q88_SLOTS];
} Q88Share;

/* One dialog box the watchdog saw, and the call the probe was making. */
typedef struct Q88Box
{
    HWND window;
    const char *at;
    char title[24];
    DWORD whose;
    DWORD round;
} Q88Box;

/* A directory entry as FindFirstFileA reads it, which opens nothing. */
typedef struct Q88Stat
{
    BOOL found;
    DWORD attributes;
    DWORD size;
    FILETIME times[3];
} Q88Stat;

/* 1995-08-24 09:30:01.005 UTC, Q55FILE's second time: creation times set back. */
static const FILETIME q88_old = {0x2F9835D0UL, 0x01BA7204UL};

static char q88_letter;
static char q88_cd;
static DWORD q88_start;
static char q88_original[MAX_PATH];
static char q88_built[4][MAX_PATH];
static DWORD q88_turn;
static char q88_paths[4][MAX_PATH];
static char q88_text[MAX_PATH + 2];
static char q88_name[32];
static char q88_fs[16];
static BYTE q88_data[Q88_PART];
static Q88Share *q88_share;
static Q88Box q88_boxes[Q88_BOXES];
static DWORD q88_box_count;
static HWND q88_seen[Q88_SEEN];
static DWORD q88_seen_count;
static volatile LONG q88_watch_stop;
static const char *volatile q88_step = "-";
static DWORD q88_root_made;

/* ---- helpers --------------------------------------------------------------- */

/* "X:" and @p rest; four buffers used in turn, so that one call can take two. */
static const char *q88_drive(char letter, const char *rest)
{
    char *path = q88_built[q88_turn++ % 4];

    path[0] = letter;
    path[1] = ':';
    path[2] = '\0';
    if (lstrlenA(rest) + 3 < MAX_PATH) {
        lstrcatA(path, rest);
    }
    return path;
}

/* @p rest on the disk's drive: q88_on("\\Q88") is D:\Q88 on the reference machine. */
static const char *q88_on(const char *rest)
{
    return q88_drive(q88_letter, rest);
}

static const char *q88_cdrom(const char *rest)
{
    return q88_drive(q88_cd, rest);
}

/* A name in D:\Q88, in one of four buffers. */
static const char *q88_d(DWORD slot, const char *name)
{
    lstrcpyA(q88_paths[slot], q88_on("\\Q88\\"));
    lstrcatA(q88_paths[slot], name);
    return q88_paths[slot];
}

/* A name in C:\W95T\TMP\Q88, in one of the same four buffers. */
static const char *q88_c(DWORD slot, const char *name)
{
    lstrcpyA(q88_paths[slot], Q88_CWORK "\\");
    lstrcatA(q88_paths[slot], name);
    return q88_paths[slot];
}

static void q88_arm(void)
{
    SetLastError(Q88_SENTINEL);
}

static void q88_err_as(const char *key, DWORD error)
{
    if (error == Q88_SENTINEL) {
        probe_str(key, "keep");
    } else {
        probe_u32(key, error);
    }
}

/* Call, read the last error, then print: the error belongs to the call. The
 * watchdog reads q88_step to say which call a box came with. */
#define Q88_CALL(name, expression)                                                                 \
    do {                                                                                           \
        long q88_r;                                                                                \
        DWORD q88_e;                                                                               \
        q88_step = (name);                                                                         \
        q88_arm();                                                                                 \
        q88_r = (long) (expression);                                                               \
        q88_e = GetLastError();                                                                    \
        probe_start("ans");                                                                        \
        probe_str("f", (name));                                                                    \
        probe_s32("r", q88_r);                                                                     \
        q88_err_as("err", q88_e);                                                                  \
        probe_end();                                                                               \
    } while (0)

static void q88_phase(const char *name)
{
    probe_phase(name);
    probe_start("ph");
    probe_str("p", name);
    probe_end();
}

static int q88_late(const char *phase)
{
    if (GetTickCount() - q88_start < Q88_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

/* How long a phase took, on a line of its own. */
static void q88_took(const char *phase, DWORD since)
{
    DWORD now = GetTickCount();

    probe_start("tm");
    probe_str("p", phase);
    probe_u32("ms", now - since);
    probe_end();
}

/* Back to where the runner started the probe. */
static void q88_home(void)
{
    SetCurrentDirectoryA(q88_original[0] != '\0' ? q88_original : "C:\\W95T");
}

/* A NUL-terminated text, blanks at its end dropped. */
static void q88_trim(char *text, DWORD size)
{
    DWORD length;

    text[size - 1] = '\0';
    length = (DWORD) lstrlenA(text);
    while (length > 0 && text[length - 1] == ' ') {
        text[--length] = '\0';
    }
}

/* Removes everything under @p directory, then the directory itself. */
static void q88_wipe(const char *directory, DWORD depth)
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
            if (lstrcmpA(found.cFileName, ".") == 0 || lstrcmpA(found.cFileName, "..") == 0 ||
                lstrlenA(directory) + lstrlenA(found.cFileName) + 2 > MAX_PATH) {
                continue;
            }
            lstrcpyA(child, directory);
            lstrcatA(child, "\\");
            lstrcatA(child, found.cFileName);
            SetFileAttributesA(child, FILE_ATTRIBUTE_NORMAL);
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                q88_wipe(child, depth + 1);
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

/* A file of @p count bytes "0123...", made whole and closed. */
static BOOL q88_make(const char *path, DWORD count)
{
    HANDLE file;
    DWORD written = 0;
    DWORD index;

    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    file = CreateFileA(path, Q88_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    for (index = 0; index < count && index < Q88_PART; index++) {
        q88_data[index] = (BYTE) ('0' + index % 10);
    }
    if (count != 0) {
        WriteFile(file, q88_data, count < Q88_PART ? count : Q88_PART, &written, NULL);
    }
    CloseHandle(file);
    return written == count;
}

/* The creation time set back to 1995, through a handle of its own. */
static void q88_created_back(const char *path)
{
    HANDLE file;

    file =
        CreateFileA(path, Q88_RW, Q88_SHARE_ALL, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        SetFileTime(file, &q88_old, NULL, NULL);
        CloseHandle(file);
    }
}

static void q88_copy_time(FILETIME *to, const FILETIME *from)
{
    to->dwLowDateTime = from->dwLowDateTime;
    to->dwHighDateTime = from->dwHighDateTime;
}

static void q88_stat(const char *path, Q88Stat *stat)
{
    WIN32_FIND_DATAA found;
    HANDLE find;

    probe_zero(stat, sizeof(*stat));
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(path, &found);
    if (find == INVALID_HANDLE_VALUE) {
        return;
    }
    FindClose(find);
    stat->found = TRUE;
    stat->attributes = found.dwFileAttributes;
    stat->size = found.nFileSizeLow;
    q88_copy_time(&stat->times[0], &found.ftCreationTime);
    q88_copy_time(&stat->times[1], &found.ftLastAccessTime);
    q88_copy_time(&stat->times[2], &found.ftLastWriteTime);
}

static const char *q88_relation(const FILETIME *one, const FILETIME *two)
{
    if (one->dwHighDateTime == two->dwHighDateTime && one->dwLowDateTime == two->dwLowDateTime) {
        return "same";
    }
    if (one->dwHighDateTime > two->dwHighDateTime ||
        (one->dwHighDateTime == two->dwHighDateTime && one->dwLowDateTime > two->dwLowDateTime)) {
        return "newer";
    }
    return "older";
}

static void q88_exists(const char *label, const char *path)
{
    Q88Stat stat;

    q88_stat(path, &stat);
    probe_start("exists");
    probe_str("f", label);
    probe_u32("e", stat.found != 0);
    if (stat.found) {
        probe_hex("a", stat.attributes);
        probe_u32("sz", stat.size);
    }
    probe_end();
}

/* A file made empty with CREATE_NEW and closed; the last error as the create left it. */
static BOOL q88_create(const char *path)
{
    HANDLE file;
    DWORD error;

    file = CreateFileA(path, Q88_RW, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    CloseHandle(file);
    SetLastError(error);
    return TRUE;
}

/* GetDiskFreeSpaceA of @p root as a line, the answers set apart first. */
static void q88_free_line(const char *label, const char *root)
{
    DWORD per_cluster = 0xEEEE;
    DWORD per_sector = 0xEEEE;
    DWORD free_clusters = 0xEEEE;
    DWORD clusters = 0xEEEE;
    BOOL done;
    DWORD error;

    q88_step = "free";
    q88_arm();
    done = GetDiskFreeSpaceA(root, &per_cluster, &per_sector, &free_clusters, &clusters);
    error = GetLastError();
    probe_start("free");
    probe_str("c", label);
    probe_u32("r", done != 0);
    q88_err_as("err", error);
    probe_u32("spc", per_cluster);
    probe_u32("bps", per_sector);
    probe_u32("free", free_clusters);
    probe_u32("total", clusters);
    probe_end();
}

static void q88_free(const char *label)
{
    q88_free_line(label, q88_on("\\"));
}

/* The disk's free bytes, and the bytes of a cluster in @p cluster_out. */
static DWORD q88_free_bytes(DWORD *cluster_out)
{
    DWORD per_cluster = 0;
    DWORD per_sector = 0;
    DWORD free_clusters = 0;
    DWORD clusters = 0;

    *cluster_out = 0;
    if (!GetDiskFreeSpaceA(q88_on("\\"), &per_cluster, &per_sector, &free_clusters, &clusters)) {
        return 0;
    }
    *cluster_out = per_cluster * per_sector;
    return free_clusters * per_cluster * per_sector;
}

/* "R<three digits>.X" in D:'s root, in q88_text. */
static const char *q88_root_name(DWORD number)
{
    char name[12];

    name[0] = 'R';
    name[1] = (char) ('0' + number / 100 % 10);
    name[2] = (char) ('0' + number / 10 % 10);
    name[3] = (char) ('0' + number % 10);
    name[4] = '\0';
    lstrcpyA(q88_text, q88_on("\\"));
    lstrcatA(q88_text, name);
    lstrcatA(q88_text, ".X");
    return q88_text;
}

/* ---- volume ---------------------------------------------------------------- */

/*
 * The drive whose volume is labelled W95TFLOP, C: to Z:, and the first
 * CD-ROM drive. Only fixed and removable drives are asked for a label, and A:
 * and B: are left alone: a floppy drive would be asked for a disk.
 */
static void q88_seek(void)
{
    char root[4];
    char label[32];
    UINT type;
    char letter;

    lstrcpyA(root, "C:\\");
    for (letter = 'C'; letter <= 'Z'; letter++) {
        root[0] = letter;
        type = GetDriveTypeA(root);
        if (type == DRIVE_CDROM && q88_cd == 0) {
            q88_cd = letter;
        }
        if (q88_letter != 0 || (type != DRIVE_REMOVABLE && type != DRIVE_FIXED)) {
            continue;
        }
        probe_zero(label, sizeof(label));
        if (!GetVolumeInformationA(root, label, sizeof(label), NULL, NULL, NULL, NULL, 0)) {
            continue;
        }
        q88_trim(label, sizeof(label));
        if (lstrcmpiA(label, Q88_LABEL) == 0) {
            q88_letter = letter;
        }
    }
}

static void q88_root_count(const char *label)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD count = 0;
    DWORD ours = 0;

    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(q88_on("\\*.*"), &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            count++;
            if (lstrcmpiA(found.cFileName, "Q88") == 0) {
                ours = 1;
            }
            probe_zero(&found, sizeof(found));
        } while (count < 512 && FindNextFileA(find, &found));
        FindClose(find);
    }
    probe_start("root");
    probe_str("c", label);
    probe_u32("n", count);
    probe_u32("q88", ours);
    probe_end();
}

static BOOL q88_volume(void)
{
    char label[32];
    char system[16];
    DWORD serial = 0xEEEE;
    DWORD mask;
    DWORD error;
    BOOL done;
    char at[4];
    char cd[4];

    q88_phase("volume");
    q88_seek();
    mask = GetLogicalDrives();
    lstrcpyA(at, "-");
    if (q88_letter != 0) {
        lstrcpyA(at, q88_on(""));
    }
    lstrcpyA(cd, "-");
    if (q88_cd != 0) {
        lstrcpyA(cd, q88_cdrom(""));
    }
    probe_start("drive");
    probe_str("at", at);
    probe_str("cd", cd);
    probe_end();
    probe_start("drivesm");
    probe_hex("mask", mask);
    probe_end();
    if (q88_letter == 0) {
        probe_start("dsk");
        probe_u32("present", 0);
        probe_end();
        return FALSE;
    }
    probe_zero(label, sizeof(label));
    probe_zero(system, sizeof(system));
    q88_arm();
    done = GetVolumeInformationA(q88_on("\\"), label, sizeof(label), &serial, NULL, NULL, system,
                                 sizeof(system));
    error = GetLastError();
    label[sizeof(label) - 1] = '\0';
    system[sizeof(system) - 1] = '\0';
    probe_start("dsk");
    probe_u32("present", done != 0);
    q88_err_as("err", error);
    probe_str("label", label[0] != '\0' ? label : "-");
    probe_str("fs", system[0] != '\0' ? system : "-");
    probe_end();
    probe_start("dskm");
    probe_hex("serial", serial);
    probe_end();
    if (!done) {
        q88_letter = 0;
        return FALSE;
    }
    q88_free("start");
    q88_root_count("start");
    return TRUE;
}

/* ---- volfs ----------------------------------------------------------------- */

#define Q88_V_SERIAL 0x01
#define Q88_V_MAX 0x02
#define Q88_V_FLAGS 0x04
/* The file system's buffer passed even with a size of 0. */
#define Q88_V_FSBUF 0x08

/*
 * GetVolumeInformationA with only the buffers and pointers asked for, the
 * buffers filled with '#' first, so that what the call wrote shows.
 */
static void q88_vol(const char *label, const char *root, DWORD name_size, DWORD fs_size,
                    DWORD asked)
{
    DWORD serial_value = 0xEEEE;
    DWORD longest_value = 0xEEEE;
    DWORD flags_value = 0xEEEE;
    DWORD index;
    DWORD error;
    BOOL done;
    int fs_given = fs_size != 0 || (asked & Q88_V_FSBUF) != 0;

    for (index = 0; index + 1 < sizeof(q88_name); index++) {
        q88_name[index] = '#';
    }
    q88_name[sizeof(q88_name) - 1] = '\0';
    for (index = 0; index + 1 < sizeof(q88_fs); index++) {
        q88_fs[index] = '#';
    }
    q88_fs[sizeof(q88_fs) - 1] = '\0';
    q88_step = label;
    q88_arm();
    done = GetVolumeInformationA(root, name_size != 0 ? q88_name : NULL, name_size,
                                 (asked & Q88_V_SERIAL) != 0 ? &serial_value : NULL,
                                 (asked & Q88_V_MAX) != 0 ? &longest_value : NULL,
                                 (asked & Q88_V_FLAGS) != 0 ? &flags_value : NULL,
                                 fs_given ? q88_fs : NULL, fs_size);
    error = GetLastError();
    q88_name[sizeof(q88_name) - 1] = '\0';
    q88_fs[sizeof(q88_fs) - 1] = '\0';
    probe_start("vol");
    probe_str("f", label);
    probe_u32("ncap", name_size);
    probe_u32("fcap", fs_size);
    probe_u32("r", done != 0);
    q88_err_as("err", error);
    probe_str("label", q88_name[0] != '\0' ? q88_name : "-");
    probe_str("fs", q88_fs[0] != '\0' ? q88_fs : "-");
    probe_end();
    probe_start("vol2");
    probe_str("f", label);
    probe_str("ser", serial_value == 0xEEEE ? "kept" : "set");
    probe_u32("max", longest_value);
    probe_hex("flags", flags_value);
    probe_end();
}

static void q88_volfs(void)
{
    DWORD all = Q88_V_SERIAL | Q88_V_MAX | Q88_V_FLAGS;
    char root[4];

    q88_phase("volfs");
    if (q88_letter != 0) {
        lstrcpyA(root, q88_on("\\"));
        q88_vol("fs3_n32", root, 32, 3, 0);
        q88_vol("fs3_n32all", root, 32, 3, all);
        q88_vol("fs1_n32", root, 32, 1, 0);
        q88_vol("fs0buf_n32", root, 32, 0, Q88_V_FSBUF);
        q88_vol("fs0buf_none", root, 0, 0, Q88_V_FSBUF);
        q88_vol("fs3_n9", root, 9, 3, 0);
        q88_vol("fs3_n8", root, 8, 3, 0);
        q88_vol("fs3_n8all", root, 8, 3, all);
        q88_vol("fs4_n8", root, 8, 4, 0);
    }
    /* C: has no label, and its file system's name needs six bytes. */
    q88_vol("c_fs5_n32", "C:\\", 32, 5, 0);
    q88_vol("c_fs5_n32all", "C:\\", 32, 5, all);
    q88_vol("c_fs6_n32", "C:\\", 32, 6, 0);
    q88_vol("c_fs5_n1", "C:\\", 1, 5, 0);
    q88_vol("c_fs5", "C:\\", 0, 5, 0);
}

/* ---- the watchdog ---------------------------------------------------------- */

static int q88_is_box(HWND window)
{
    char name[16];

    probe_zero(name, sizeof(name));
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpA(name, "#32770") == 0 && IsWindowVisible(window);
}

static BOOL CALLBACK q88_snapshot_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q88_is_box(window) && q88_seen_count < Q88_SEEN) {
        q88_seen[q88_seen_count++] = window;
    }
    return TRUE;
}

static BOOL CALLBACK q88_watch_one(HWND window, LPARAM parameter)
{
    DWORD index;
    DWORD pid = 0;
    Q88Box *box;

    (void) parameter;
    if (!q88_is_box(window)) {
        return TRUE;
    }
    for (index = 0; index < q88_seen_count; index++) {
        if (q88_seen[index] == window) {
            return TRUE;
        }
    }
    for (index = 0; index < q88_box_count; index++) {
        if (q88_boxes[index].window == window) {
            return TRUE;
        }
    }
    if (q88_box_count >= Q88_BOXES) {
        return TRUE;
    }
    box = &q88_boxes[q88_box_count];
    probe_zero(box, sizeof(*box));
    box->window = window;
    box->at = q88_step;
    GetWindowTextA(window, box->title, sizeof(box->title));
    GetWindowThreadProcessId(window, &pid);
    box->whose = pid == GetCurrentProcessId() ? 1 : 3;
    q88_box_count++;
    return TRUE;
}

/* Closes each new box: WM_CLOSE first, then IDCANCEL and IDOK, a round of
 * 250 ms each (Q77DRV's watchdog, without its click). */
static DWORD WINAPI q88_watchdog(LPVOID parameter)
{
    DWORD round = 0;
    DWORD index;
    HWND window;

    (void) parameter;
    while (!q88_watch_stop && round < Q88_WATCH_ROUNDS) {
        EnumWindows(q88_watch_one, 0);
        for (index = 0; index < q88_box_count; index++) {
            window = q88_boxes[index].window;
            if (window == NULL) {
                continue;
            }
            if (!IsWindow(window)) {
                q88_boxes[index].window = NULL;
                continue;
            }
            q88_boxes[index].round++;
            if (q88_boxes[index].round % 3 == 1) {
                PostMessageA(window, WM_CLOSE, 0, 0);
            } else {
                PostMessageA(window, WM_COMMAND, q88_boxes[index].round % 3 == 2 ? IDCANCEL : IDOK,
                             0);
            }
        }
        Sleep(250);
        round++;
    }
    return 0;
}

static HANDLE q88_watch_start(void)
{
    DWORD id;

    q88_seen_count = 0;
    q88_box_count = 0;
    EnumWindows(q88_snapshot_one, 0);
    q88_watch_stop = 0;
    q88_step = "-";
    return CreateThread(NULL, 0, q88_watchdog, NULL, 0, &id);
}

/* Lingers a second for a late box, or until every box seen has gone (10 s at
 * most), then says what each box was. */
static void q88_watch_end(HANDLE thread)
{
    DWORD index;
    DWORD waited;
    DWORD open;

    q88_step = "after";
    for (waited = 0; thread != NULL && waited < 10000; waited += 250) {
        open = 0;
        for (index = 0; index < q88_box_count; index++) {
            if (q88_boxes[index].window != NULL) {
                open++;
            }
        }
        if (open == 0 && waited >= 1000) {
            break;
        }
        Sleep(250);
    }
    q88_watch_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
    probe_start("watch");
    probe_u32("ok", thread != NULL);
    probe_u32("boxes", q88_box_count);
    probe_end();
    for (index = 0; index < q88_box_count; index++) {
        probe_start("box");
        probe_u32("n", index);
        probe_str("at", q88_boxes[index].at);
        probe_u32("whose", q88_boxes[index].whose);
        probe_u32("closes", q88_boxes[index].round);
        probe_u32("gone", q88_boxes[index].window == NULL);
        probe_str("t", q88_boxes[index].title[0] != '\0' ? q88_boxes[index].title : "-");
        probe_end();
    }
}

/* ---- nomedia --------------------------------------------------------------- */

/* GetVolumeInformationA of the empty drive with the serial alone asked for,
 * filled with @p fill first: the value written is the point. */
static void q88_cd_serial(const char *label, DWORD fill, int all)
{
    DWORD serial = fill;
    DWORD longest = 0xEEEE;
    DWORD flags = 0xEEEE;
    DWORD error;
    BOOL done;

    probe_zero(q88_name, sizeof(q88_name));
    probe_zero(q88_fs, sizeof(q88_fs));
    q88_step = label;
    q88_arm();
    if (all) {
        done = GetVolumeInformationA(q88_cdrom("\\"), q88_name, sizeof(q88_name), &serial, &longest,
                                     &flags, q88_fs, sizeof(q88_fs));
    } else {
        done = GetVolumeInformationA(q88_cdrom("\\"), NULL, 0, &serial, NULL, NULL, NULL, 0);
    }
    error = GetLastError();
    probe_start("cdser");
    probe_str("f", label);
    probe_u32("r", done != 0);
    q88_err_as("err", error);
    probe_str("ser", serial == fill ? "kept" : "set");
    probe_hex("v", serial);
    probe_u32("max", longest);
    probe_hex("flags", flags);
    probe_end();
}

static void q88_cd_open(const char *label, const char *path, DWORD access, DWORD disposition)
{
    HANDLE file;
    DWORD error;

    q88_step = label;
    q88_arm();
    file = CreateFileA(path, access, 0, NULL, disposition, FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
        if (disposition == CREATE_NEW) {
            DeleteFileA(path);
        }
    }
    probe_start("ans");
    probe_str("f", label);
    probe_s32("r", file != INVALID_HANDLE_VALUE);
    q88_err_as("err", error);
    probe_end();
}

static void q88_cd_find(const char *label, const char *pattern)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD error;

    probe_zero(&found, sizeof(found));
    q88_step = label;
    q88_arm();
    find = FindFirstFileA(pattern, &found);
    error = GetLastError();
    if (find != INVALID_HANDLE_VALUE) {
        FindClose(find);
    }
    probe_start("ans");
    probe_str("f", label);
    probe_s32("r", find != INVALID_HANDLE_VALUE);
    q88_err_as("err", error);
    probe_end();
}

static void q88_cwd_same(const char *step)
{
    DWORD answer;

    q88_text[0] = '\0';
    answer = GetCurrentDirectoryA(MAX_PATH, q88_text);
    answer = answer != 0 && lstrcmpiA(q88_text, q88_original) == 0;
    probe_start("cwd");
    probe_str("s", step);
    probe_u32("same", answer);
    probe_end();
}

static void q88_nomedia(void)
{
    DWORD since = GetTickCount();
    char *part;
    DWORD answer;
    DWORD error;
    HANDLE watch;

    q88_phase("nomedia");
    if (q88_cd == 0) {
        probe_start("cd");
        probe_u32("present", 0);
        probe_end();
        return;
    }
    watch = q88_watch_start();
    q88_cd_serial("ser_ee", 0xEEEEUL, 0);
    q88_cd_serial("ser_12", 0x12345678UL, 0);
    q88_cd_serial("ser_all", 0xEEEEUL, 1);
    /* A disc in the drive: this phase is not about one. */
    if (GetVolumeInformationA(q88_cdrom("\\"), NULL, 0, NULL, NULL, NULL, NULL, 0)) {
        probe_start("cd");
        probe_str("skip", "disc");
        probe_end();
        q88_watch_end(watch);
        return;
    }
    Q88_CALL("cd_sub", SetCurrentDirectoryA(q88_cdrom("\\Q88")));
    q88_cwd_same("after_cd_sub");
    Q88_CALL("cd_deep", SetCurrentDirectoryA(q88_cdrom("\\Q88\\SUB")));
    Q88_CALL("cd_rel", SetCurrentDirectoryA(q88_cdrom("Q88")));
    q88_cwd_same("after_cd_rel");
    q88_home();
    q88_cd_find("find_sub", q88_cdrom("\\Q88\\*.*"));
    q88_cd_find("find_sub_one", q88_cdrom("\\Q88\\X.TXT"));
    q88_cd_find("find_sub_dir", q88_cdrom("\\Q88"));
    Q88_CALL("attr_sub", GetFileAttributesA(q88_cdrom("\\Q88")));
    Q88_CALL("attr_sub_one", GetFileAttributesA(q88_cdrom("\\Q88\\X.TXT")));
    Q88_CALL("md_sub", CreateDirectoryA(q88_cdrom("\\Q88\\SUB"), NULL));
    Q88_CALL("rd_sub", RemoveDirectoryA(q88_cdrom("\\Q88")));
    Q88_CALL("del_sub", DeleteFileA(q88_cdrom("\\Q88\\X.TXT")));
    q88_cd_open("open_sub", q88_cdrom("\\Q88\\X.TXT"), GENERIC_READ, OPEN_EXISTING);
    q88_cd_open("new_sub", q88_cdrom("\\Q88\\X.TXT"), Q88_RW, CREATE_NEW);
    q88_text[0] = '\0';
    q88_step = "full_rel";
    q88_arm();
    answer = GetFullPathNameA(q88_cdrom("Q88\\X"), MAX_PATH, q88_text, &part);
    error = GetLastError();
    probe_start("full");
    probe_str("c", "cd_rel");
    probe_u32("r", answer);
    q88_err_as("err", error);
    probe_str("p", answer != 0 && answer < MAX_PATH ? q88_text : "-");
    probe_end();
    /* Copies and moves to the empty drive, from it, and within it. */
    q88_make(q88_c(0, "SRC.TXT"), 5);
    q88_make(q88_c(0, "MV.TXT"), 4);
    Q88_CALL("cp_to", CopyFileA(q88_c(0, "SRC.TXT"), q88_cdrom("\\Q88.TXT"), FALSE));
    Q88_CALL("cp_to_sub", CopyFileA(q88_c(0, "SRC.TXT"), q88_cdrom("\\Q88\\X.TXT"), FALSE));
    Q88_CALL("cp_to_fail", CopyFileA(q88_c(0, "SRC.TXT"), q88_cdrom("\\Q88.TXT"), TRUE));
    Q88_CALL("cp_from", CopyFileA(q88_cdrom("\\X.TXT"), q88_c(1, "FROM.TXT"), FALSE));
    q88_exists("cp_from", q88_c(0, "FROM.TXT"));
    Q88_CALL("cp_within", CopyFileA(q88_cdrom("\\A.TXT"), q88_cdrom("\\B.TXT"), FALSE));
    Q88_CALL("mv_to", MoveFileA(q88_c(0, "MV.TXT"), q88_cdrom("\\Q88MV.TXT")));
    q88_exists("mv_to_from", q88_c(0, "MV.TXT"));
    Q88_CALL("mv_from", MoveFileA(q88_cdrom("\\X.TXT"), q88_c(1, "MVFROM.TXT")));
    q88_exists("mv_from", q88_c(0, "MVFROM.TXT"));
    Q88_CALL("mv_within", MoveFileA(q88_cdrom("\\A.TXT"), q88_cdrom("\\B.TXT")));
    Q88_CALL("mv_dir_to", MoveFileA(Q88_CWORK, q88_cdrom("\\Q88D")));
    q88_exists("mv_dir_to", Q88_CWORK);
    q88_watch_end(watch);
    DeleteFileA(q88_c(0, "FROM.TXT"));
    DeleteFileA(q88_c(0, "MVFROM.TXT"));
    q88_took("nomedia", since);
}

/* ---- percwd ---------------------------------------------------------------- */

static const char *const q88_kid_names[7] = {"cwd", "cx", "dx", "cd_c", "cwd_c", "cd_d", "cwd_d"};

static void q88_share_open(void)
{
    HANDLE mapping =
        CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, Q88_SHARE);

    if (mapping != NULL) {
        q88_share = (Q88Share *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
}

static Q88Slot *q88_slot(DWORD index)
{
    Q88Slot *slot = &q88_share->slots[index];

    lstrcpyA(slot->label, q88_kid_names[index]);
    q88_share->count = index + 1;
    return slot;
}

static void q88_kid_full(DWORD index, const char *name)
{
    Q88Slot *slot = q88_slot(index);
    char *part;

    SetLastError(Q88_SENTINEL);
    slot->r = GetFullPathNameA(name, Q88_TEXT, slot->text, &part);
    slot->err = GetLastError();
}

static void q88_kid_cwd(DWORD index)
{
    Q88Slot *slot = q88_slot(index);

    SetLastError(Q88_SENTINEL);
    slot->r = GetCurrentDirectoryA(Q88_TEXT, slot->text);
    slot->err = GetLastError();
}

static void q88_kid_cd(DWORD index, const char *path)
{
    Q88Slot *slot = q88_slot(index);

    SetLastError(Q88_SENTINEL);
    slot->r = (DWORD) SetCurrentDirectoryA(path);
    slot->err = GetLastError();
}

/* The child: where it started, how it reads "C:X" and "D:X", and where "C:"
 * and then "D:" take it. It answers through the shared block only. */
static void q88_kid(void)
{
    char letter;
    char drive[4];

    q88_share_open();
    if (q88_share == NULL || q88_share->letter == 0) {
        ExitProcess(Q88_KID_CODE | 0xEE);
    }
    letter = (char) q88_share->letter;
    q88_kid_cwd(0);
    q88_kid_full(1, "C:X");
    q88_kid_full(2, q88_drive(letter, "X"));
    q88_kid_cd(3, "C:");
    q88_kid_cwd(4);
    lstrcpyA(drive, q88_drive(letter, ""));
    q88_kid_cd(5, drive);
    q88_kid_cwd(6);
    q88_share->done = 1;
    ExitProcess(Q88_KID_CODE | 0x01);
}

static void q88_pfull(const char *step, const char *name)
{
    char *part;
    DWORD answer;
    DWORD error;

    q88_text[0] = '\0';
    q88_arm();
    answer = GetFullPathNameA(name, MAX_PATH, q88_text, &part);
    error = GetLastError();
    probe_start("pfull");
    probe_str("s", step);
    probe_str("f", name);
    probe_u32("r", answer);
    q88_err_as("err", error);
    probe_str("p", answer != 0 && answer < MAX_PATH ? q88_text : "-");
    probe_end();
}

static void q88_pcwd(const char *step)
{
    DWORD answer;
    DWORD error;

    q88_text[0] = '\0';
    q88_arm();
    answer = GetCurrentDirectoryA(MAX_PATH, q88_text);
    error = GetLastError();
    probe_start("pcwd");
    probe_str("s", step);
    probe_u32("r", answer);
    q88_err_as("err", error);
    probe_str("p", answer != 0 && answer < MAX_PATH ? q88_text : "-");
    probe_end();
}

/* Where the probe is and how it reads "C:X" and "D:X". */
static void q88_where(const char *step)
{
    q88_pcwd(step);
    q88_pfull(step, "C:X");
    q88_pfull(step, q88_on("X"));
}

/* A child started in @p directory (NULL: the probe's own), and its answers. */
static void q88_kid_run(const char *step, const char *directory)
{
    static char path[MAX_PATH];
    static char command[MAX_PATH + 16];
    PROCESS_INFORMATION process;
    STARTUPINFOA startup;
    DWORD length;
    DWORD error;
    DWORD waited;
    DWORD code = 0xFFFFFFFFUL;
    DWORD index;
    BOOL started;
    const char *slot_text;

    probe_zero(q88_share, sizeof(*q88_share));
    q88_share->letter = (DWORD) (BYTE) q88_letter;
    probe_zero(&process, sizeof(process));
    length = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        probe_start("spawn");
        probe_str("s", step);
        probe_u32("ok", 0);
        probe_str("err", "path");
        probe_end();
        return;
    }
    lstrcpyA(command, "\"");
    lstrcatA(command, path);
    lstrcatA(command, "\" " Q88_KID);
    probe_zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    q88_arm();
    started =
        CreateProcessA(path, command, NULL, NULL, TRUE, 0, NULL, directory, &startup, &process);
    error = GetLastError();
    probe_start("spawn");
    probe_str("s", step);
    probe_str("in", directory != NULL ? directory : "own");
    probe_u32("ok", started != 0);
    q88_err_as("err", error);
    probe_end();
    if (!started) {
        return;
    }
    waited = WaitForSingleObject(process.hProcess, Q88_WAIT_MS);
    if (waited != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 0xDEAD);
        WaitForSingleObject(process.hProcess, Q88_WAIT_MS);
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    probe_start("kidend");
    probe_str("s", step);
    probe_u32("late", waited != WAIT_OBJECT_0);
    probe_hex("code", code);
    probe_u32("done", q88_share->done);
    probe_end();
    for (index = 0; index < q88_share->count && index < 7; index++) {
        q88_share->slots[index].text[Q88_TEXT - 1] = '\0';
        probe_start("kid");
        probe_str("s", step);
        probe_str("c", q88_kid_names[index]);
        probe_u32("r", q88_share->slots[index].r);
        q88_err_as("err", q88_share->slots[index].err);
        slot_text = q88_share->slots[index].text;
        probe_str("p", index == 3 || index == 5 || slot_text[0] == '\0' ? "-" : slot_text);
        probe_end();
    }
}

static void q88_percwd(void)
{
    DWORD since = GetTickCount();
    char sub_c[MAX_PATH];
    char sub_d[MAX_PATH];

    q88_phase("percwd");
    if (q88_late("percwd")) {
        return;
    }
    if (q88_share == NULL) {
        probe_start("share");
        probe_u32("ok", 0);
        probe_end();
        return;
    }
    lstrcpyA(sub_c, Q88_CWORK "\\SUB");
    lstrcpyA(sub_d, q88_on("\\Q88\\SUB"));
    q88_where("start");
    /* Moved on C: off the directory it started in. */
    Q88_CALL("cd_cwork", SetCurrentDirectoryA(Q88_CWORK));
    q88_where("moved");
    q88_kid_run("moved", sub_d);
    q88_kid_run("moved_own", NULL);
    /* Then on D:, the last directory on C: being C:\W95T\TMP\Q88. */
    Q88_CALL("cd_dwork", SetCurrentDirectoryA(q88_on("\\Q88")));
    q88_where("on_d");
    q88_kid_run("on_d", sub_c);
    q88_kid_run("on_d_own", NULL);
    /* Back where it started: does it keep D:\Q88 for "D:X"? */
    Q88_CALL("cd_home", SetCurrentDirectoryA(q88_original));
    q88_where("home");
    /* D:'s directory back to its root, so that D:\Q88 is nobody's. */
    Q88_CALL("cd_droot", SetCurrentDirectoryA(q88_on("\\")));
    Q88_CALL("cd_back", SetCurrentDirectoryA(q88_original));
    q88_pcwd("end");
    q88_took("percwd", since);
}

/* ---- xcopy ----------------------------------------------------------------- */

/* A copy from @p source onto @p target while @p target is held open. */
static void q88_cp_open(const char *label, const char *source, const char *target, DWORD access,
                        DWORD share)
{
    Q88Stat stat;
    HANDLE held;
    DWORD error;
    BOOL done;

    q88_make(target, 10);
    held = CreateFileA(target, access, share, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    q88_step = label;
    q88_arm();
    done = CopyFileA(source, target, FALSE);
    error = GetLastError();
    if (held != INVALID_HANDLE_VALUE) {
        CloseHandle(held);
    }
    q88_stat(target, &stat);
    probe_start("cpo");
    probe_str("f", label);
    probe_u32("held", held != INVALID_HANDLE_VALUE);
    probe_u32("r", done != 0);
    q88_err_as("err", error);
    probe_s32("tsz", stat.found ? (long) stat.size : -1);
    probe_end();
}

/* A copy onto a target whose creation time was set back: is it kept? */
static void q88_cp_keep(const char *label, const char *source, const char *target)
{
    Q88Stat from;
    Q88Stat before;
    Q88Stat after;
    DWORD error;
    BOOL done;

    q88_make(target, 9);
    q88_created_back(target);
    q88_stat(source, &from);
    q88_stat(target, &before);
    q88_step = label;
    q88_arm();
    done = CopyFileA(source, target, FALSE);
    error = GetLastError();
    q88_stat(target, &after);
    probe_start("cpk");
    probe_str("f", label);
    probe_u32("r", done != 0);
    q88_err_as("err", error);
    probe_str("c", q88_relation(&after.times[0], &before.times[0]));
    probe_str("c_src", q88_relation(&after.times[0], &from.times[0]));
    probe_str("w_src", q88_relation(&after.times[2], &from.times[2]));
    probe_s32("tsz", after.found ? (long) after.size : -1);
    probe_end();
}

static void q88_xcopy(void)
{
    DWORD since = GetTickCount();

    q88_phase("xcopy");
    if (q88_late("xcopy")) {
        return;
    }
    q88_make(q88_c(0, "SRC.TXT"), 5);
    q88_cp_open("cd_r_none", q88_c(0, "SRC.TXT"), q88_d(1, "OPEN.TXT"), GENERIC_READ, 0);
    q88_cp_open("cd_r_read", q88_c(0, "SRC.TXT"), q88_d(1, "OPEN.TXT"), GENERIC_READ,
                FILE_SHARE_READ);
    q88_cp_open("cd_r_all", q88_c(0, "SRC.TXT"), q88_d(1, "OPEN.TXT"), GENERIC_READ, Q88_SHARE_ALL);
    q88_cp_open("cd_w_all", q88_c(0, "SRC.TXT"), q88_d(1, "OPEN.TXT"), GENERIC_WRITE,
                Q88_SHARE_ALL);
    q88_make(q88_d(0, "DSRC.TXT"), 5);
    q88_cp_open("dc_r_none", q88_d(0, "DSRC.TXT"), q88_c(1, "OPEN.TXT"), GENERIC_READ, 0);
    q88_cp_open("dc_r_all", q88_d(0, "DSRC.TXT"), q88_c(1, "OPEN.TXT"), GENERIC_READ,
                Q88_SHARE_ALL);
    q88_cp_keep("keep_cd", q88_c(0, "SRC.TXT"), q88_d(1, "TGT.TXT"));
    q88_cp_keep("keep_dc", q88_d(0, "DSRC.TXT"), q88_c(1, "TGT.TXT"));
    q88_cp_keep("keep_cc", q88_c(0, "SRC.TXT"), q88_c(1, "TGT2.TXT"));
    q88_cp_keep("keep_dd", q88_d(0, "DSRC.TXT"), q88_d(1, "TGT2.TXT"));
    DeleteFileA(q88_d(0, "OPEN.TXT"));
    DeleteFileA(q88_d(0, "TGT.TXT"));
    DeleteFileA(q88_d(0, "TGT2.TXT"));
    DeleteFileA(q88_d(0, "DSRC.TXT"));
    DeleteFileA(q88_c(0, "OPEN.TXT"));
    DeleteFileA(q88_c(0, "TGT.TXT"));
    DeleteFileA(q88_c(0, "TGT2.TXT"));
    q88_took("xcopy", since);
}

/* ---- full ------------------------------------------------------------------ */

/*
 * A new file grown by SetEndOfFile until @p keep bytes of the disk are left,
 * in steps; by 32 KB writes where SetEndOfFile cannot grow it (Q77DRV's).
 */
static BOOL q88_grow(const char *label, const char *path, DWORD keep)
{
    HANDLE file;
    DWORD size = 0;
    DWORD error = Q88_SENTINEL;
    DWORD count;
    DWORD written;
    DWORD final;
    DWORD cluster;
    DWORD target;
    BOOL done = TRUE;

    q88_arm();
    file = CreateFileA(path, Q88_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        error = GetLastError();
        probe_start("grow");
        probe_str("c", label);
        probe_u32("made", 0);
        q88_err_as("err", error);
        probe_end();
        return FALSE;
    }
    target = q88_free_bytes(&cluster);
    target = target > keep ? target - keep : 0;
    while (size < target && done) {
        size = size + Q88_STEP < target ? size + Q88_STEP : target;
        SetFilePointer(file, (LONG) size, NULL, FILE_BEGIN);
        q88_arm();
        done = SetEndOfFile(file);
        error = GetLastError();
    }
    if (!done) {
        size = SetFilePointer(file, 0, NULL, FILE_END);
        while (size != 0xFFFFFFFFUL && size < target) {
            count = target - size < Q88_PART ? target - size : Q88_PART;
            written = 0;
            if (!WriteFile(file, q88_data, count, &written, NULL) || written != count) {
                break;
            }
            size += written;
        }
    }
    final = GetFileSize(file, NULL);
    CloseHandle(file);
    probe_start("grow");
    probe_str("c", label);
    probe_u32("made", 1);
    probe_u32("ok", done != 0);
    q88_err_as("err", error);
    probe_u32("reached", final == target);
    probe_end();
    return final == target;
}

/* A copy onto D: with no cluster free; what is left of the target after it. */
static void q88_cp_full(const char *label, const char *source, const char *target)
{
    Q88Stat stat;
    DWORD error;
    BOOL done;

    q88_step = label;
    q88_arm();
    done = CopyFileA(source, target, FALSE);
    error = GetLastError();
    q88_stat(target, &stat);
    probe_start("cpf");
    probe_str("f", label);
    probe_u32("r", done != 0);
    q88_err_as("err", error);
    probe_u32("e", stat.found != 0);
    probe_s32("tsz", stat.found ? (long) stat.size : -1);
    probe_end();
}

/* Root names made until one is refused: how many, and the refusal's error. */
static void q88_root_fill(const char *label)
{
    DWORD error = Q88_SENTINEL;
    DWORD made = 0;
    BOOL done = TRUE;

    while (q88_root_made < Q88_ROOT_MAX) {
        q88_arm();
        done = q88_create(q88_root_name(q88_root_made));
        error = GetLastError();
        if (!done) {
            break;
        }
        q88_root_made++;
        made++;
    }
    probe_start("rfill");
    probe_str("c", label);
    probe_u32("made", made);
    probe_u32("ok", done != 0);
    q88_err_as("err", error);
    probe_end();
}

static void q88_root_unfill(void)
{
    DWORD gone = 0;
    DWORD number;

    for (number = 0; number < q88_root_made; number++) {
        if (DeleteFileA(q88_root_name(number))) {
            gone++;
        }
    }
    probe_start("runfill");
    probe_u32("all", gone == q88_root_made);
    probe_end();
    q88_root_made = 0;
}

static void q88_full(void)
{
    DWORD since = GetTickCount();
    DWORD cluster;
    DWORD free_bytes;

    q88_phase("full");
    if (q88_late("full")) {
        return;
    }
    free_bytes = q88_free_bytes(&cluster);
    probe_start("fullm");
    probe_u32("free", free_bytes);
    probe_u32("cluster", cluster);
    probe_end();
    if (cluster == 0 || free_bytes > Q88_FILL_MAX || free_bytes < Q88_FILL_MIN) {
        probe_start("fullskip");
        probe_u32("big", free_bytes > Q88_FILL_MAX);
        probe_end();
        return;
    }
    /* The targets that exist, of one cluster each, and the sources on C:. */
    q88_make(q88_d(0, "T1.TXT"), 10);
    q88_make(q88_d(0, "T2.TXT"), 10);
    q88_make(q88_c(0, "SMALL.TXT"), 5);
    q88_make(q88_c(0, "BIG.TXT"), Q88_BIG);
    q88_make(q88_c(0, "EMPTY.TXT"), 0);
    q88_make(q88_c(0, "MVBIG.TXT"), Q88_BIG);
    q88_grow("fill", q88_d(0, "FILL.DAT"), 0);
    q88_free("zero");
    q88_cp_full("small_onto", q88_c(0, "SMALL.TXT"), q88_d(1, "T1.TXT"));
    q88_cp_full("big_onto", q88_c(0, "BIG.TXT"), q88_d(1, "T2.TXT"));
    q88_cp_full("small_new", q88_c(0, "SMALL.TXT"), q88_d(1, "N1.TXT"));
    q88_cp_full("empty_new", q88_c(0, "EMPTY.TXT"), q88_d(1, "N2.TXT"));
    Q88_CALL("mv_big", MoveFileA(q88_c(0, "MVBIG.TXT"), q88_d(1, "MV.TXT")));
    q88_exists("mv_big_from", q88_c(0, "MVBIG.TXT"));
    q88_exists("mv_big_to", q88_d(0, "MV.TXT"));
    q88_free("after_copies");
    /* The root filled to its last entry, no cluster free. */
    q88_root_made = 0;
    q88_root_fill("full_disk");
    Q88_CALL("md_root", CreateDirectoryA(q88_on("\\Q88NEWD"), NULL));
    Q88_CALL("mk_root", q88_create(q88_on("\\Q88NEWF.X")));
    Q88_CALL("md_sub", CreateDirectoryA(q88_d(0, "NEWSUB"), NULL));
    /* One root entry free again, still no cluster. */
    if (q88_root_made > 0) {
        q88_root_made--;
        Q88_CALL("free_entry", DeleteFileA(q88_root_name(q88_root_made)));
        Q88_CALL("md_room", CreateDirectoryA(q88_on("\\Q88NEWD"), NULL));
    }
    q88_free("root_full");
    /* Clusters free again, the root full again. */
    DeleteFileA(q88_d(0, "FILL.DAT"));
    q88_root_fill("free_disk");
    Q88_CALL("md_root_free", CreateDirectoryA(q88_on("\\Q88NEWD"), NULL));
    q88_free("clusters_back");
    RemoveDirectoryA(q88_on("\\Q88NEWD"));
    DeleteFileA(q88_on("\\Q88NEWF.X"));
    RemoveDirectoryA(q88_d(0, "NEWSUB"));
    q88_root_unfill();
    q88_free("emptied");
    q88_took("full", since);
}

/* ---- the entry -------------------------------------------------------------- */

static void q88_work(void)
{
    BOOL made;
    DWORD error;

    CreateDirectoryA(Q88_TMP, NULL);
    q88_wipe(Q88_CWORK, 0);
    q88_arm();
    made = CreateDirectoryA(Q88_CWORK, NULL);
    error = GetLastError();
    probe_start("work");
    probe_str("w", "c");
    probe_u32("made", made != 0);
    q88_err_as("err", error);
    probe_end();
    CreateDirectoryA(Q88_CWORK "\\SUB", NULL);
    if (q88_letter == 0) {
        return;
    }
    lstrcpyA(q88_text, q88_on("\\Q88"));
    made = GetFileAttributesA(q88_text) != 0xFFFFFFFFUL;
    probe_start("pre");
    probe_u32("q88", made);
    probe_end();
    q88_wipe(q88_text, 0);
    q88_arm();
    made = CreateDirectoryA(q88_text, NULL);
    error = GetLastError();
    probe_start("work");
    probe_str("w", "d");
    probe_u32("made", made != 0);
    q88_err_as("err", error);
    probe_end();
    CreateDirectoryA(q88_on("\\Q88\\SUB"), NULL);
}

/* Root names an earlier run may have left, "R000.X" and on. */
static void q88_root_leftovers(void)
{
    DWORD number;
    DWORD gone = 0;

    for (number = 0; number < Q88_ROOT_MAX; number++) {
        if (DeleteFileA(q88_root_name(number))) {
            gone++;
        }
    }
    RemoveDirectoryA(q88_on("\\Q88NEWD"));
    DeleteFileA(q88_on("\\Q88NEWF.X"));
    probe_start("stale");
    probe_u32("root", gone);
    probe_end();
}

static void q88_cleanup(void)
{
    BOOL gone;

    q88_phase("cleanup");
    q88_home();
    q88_wipe(Q88_CWORK, 0);
    RemoveDirectoryA(Q88_TMP);
    gone = GetFileAttributesA(Q88_CWORK) == 0xFFFFFFFFUL;
    probe_start("cleanup");
    probe_str("w", "c");
    probe_u32("gone", gone);
    probe_end();
    if (q88_letter == 0) {
        return;
    }
    /* Nothing on the disk may be a current directory while it goes. */
    SetCurrentDirectoryA(q88_on("\\"));
    q88_home();
    q88_root_unfill();
    RemoveDirectoryA(q88_on("\\Q88NEWD"));
    DeleteFileA(q88_on("\\Q88NEWF.X"));
    lstrcpyA(q88_text, q88_on("\\Q88"));
    q88_wipe(q88_text, 0);
    gone = GetFileAttributesA(q88_text) == 0xFFFFFFFFUL;
    probe_start("cleanup");
    probe_str("w", "d");
    probe_u32("gone", gone);
    probe_end();
    q88_free("end");
    q88_root_count("end");
}

void w95t_entry(void)
{
    char depth[8];
    DWORD length;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    if (probe_has_argument(Q88_KID)) {
        q88_kid();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q88_DEPTH, depth, sizeof(depth)) != 0) {
        /* Started again without its word: never run the probe twice. */
        ExitProcess(Q88_KID_CODE | 0xEF);
    }
    SetEnvironmentVariableA(Q88_DEPTH, "1");
    q88_start = GetTickCount();
    q88_original[0] = '\0';
    length = GetCurrentDirectoryA(MAX_PATH, q88_original);
    if (length == 0 || length >= MAX_PATH) {
        lstrcpyA(q88_original, "C:\\W95T");
    }
    probe_begin(Q88_ID);
    q88_share_open();
    q88_volume();
    q88_work();
    if (q88_letter != 0) {
        q88_root_leftovers();
    }
    q88_volfs();
    q88_nomedia();
    if (q88_letter != 0) {
        q88_percwd();
        q88_xcopy();
        q88_full();
    }
    q88_cleanup();
    length = GetTickCount() - q88_start;
    probe_start("timem");
    probe_u32("ms", length);
    probe_end();
    probe_finish();
}
