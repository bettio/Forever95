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
 * Two drives at once, and a drive with no disc: what Q72FLOP left open. The
 * second IDE disk labelled W95TFLOP (D: on the reference machine, beside C:)
 * and the CD-ROM drive (E: there), found by their label and their type. Two
 * entries share this program, each with its own trace:
 *
 *   Q77DRV  (no mode word), a console program with no window:
 *     - volume: where the disk and the CD-ROM drive are;
 *     - volinfo: GetVolumeInformationA on the labelled disk with one buffer
 *       or pointer at a time, and with buffers too small for the label and
 *       the file system's name;
 *     - nomedia: the calls a program makes of a drive, made of the CD-ROM
 *       drive with no disc in it, the profile calls on an INI file there
 *       included; a watchdog thread closes any box they raise and says so;
 *     - percwd: a child (this program with /q77kid) started in D:\Q77\SUB,
 *       and names relative to the other drive resolved in it and in the
 *       parent while each moves between the drives; the child answers
 *       through the shared block Q77SHARE and prints nothing;
 *     - xdrive: CopyFileA and MoveFileA from C: to D: and back: answers, and
 *       what the copy keeps of times and attributes; directories, read-only,
 *       open and long-named sources, targets that exist or have no directory;
 *     - longsub: names of 248, 249, 255 and 256 characters made, opened and
 *       searched for by a relative name in D:\Q77\SUB, and one of 256 in D:'s
 *       root opened and searched for;
 *     - full: writes of 40 KB with 36 KB left, through WriteFile and _lwrite
 *       and over a file's own end; then the disk filled to its last cluster:
 *       a file made in a directory whose cluster is full and in one with
 *       room, directories, a write of one byte.
 *   Q77MED  (/media): a window titled "Q77 INSERT" waits for the disc
 *       labelled W95TCD1; a file opened and a search started on it are kept
 *       while the window, now "Q77 SWAP", waits for W95TCD2; then the kept
 *       handles are used, and new ones opened; then "Q77 EJECT" waits for the
 *       drive to be empty, and the files are asked for once more. Whoever runs
 *       the machine changes the disc on seeing each title; a wait gives up
 *       after 15 s, says so, and what needs its disc is left out.
 *
 * Q77DRV works in D:\Q77 and C:\W95T\TMP\Q77, which it empties and makes
 * first and removes last, so D: is left as it was found; it touches nothing
 * else on D:. Of the CD-ROM drive it asks only while it is empty. With
 * critical errors failing instead of asking, a machine without the disk
 * prints "present=0" and leaves out the disk's phases, as Q72FLOP does, and
 * one without a CD-ROM drive leaves out nomedia and Q77MED. Every call is
 * made with the last error set to a sentinel, and a line says "err=keep" when
 * the call left it alone. Machine-dependent values (the drive mask, serials,
 * free space, times) are printed on lines of their own.
 */

#include "PROBE.H"

#define Q77_ID "Q77DRV"
#define Q77_MEDIA_ID "Q77MED"
#define Q77_KID "/q77kid"
#define Q77_MEDIA "/media"
#define Q77_LABEL "W95TFLOP"
#define Q77_SENTINEL 0xDEADUL
#define Q77_RW (GENERIC_READ | GENERIC_WRITE)
#define Q77_SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE)
#define Q77_TMP "C:\\W95T\\TMP"
#define Q77_CWORK "C:\\W95T\\TMP\\Q77"
#define Q77_SHARE "Q77SHARE"
#define Q77_UP "Q77KIDUP"
#define Q77_GO "Q77KIDGO"
#define Q77_DEPTH "Q77DEPTH"
#define Q77_KID_CODE 0x77000000UL
#define Q77_KID_SLOTS 10
#define Q77_KID_TEXT 48
#define Q77_WAIT_MS 10000UL
/* No phase starts after this; cleaning up always runs. */
#define Q77_LATE_MS 30000UL
#define Q77_CHUNK 40960UL
#define Q77_PART 32768UL
#define Q77_LEFT 36864UL
#define Q77_STEP 262144UL
/* The disk filled only when it is the small one: never a big disk by mistake. */
#define Q77_FILL_MAX 0x800000UL
#define Q77_FILL_MIN 0x28000UL
#define Q77_BOXES 8
#define Q77_SEEN 32
/* The watchdog's own end, 60 s of 250 ms rounds: past Q77MED's three waits. */
#define Q77_WATCH_ROUNDS 240
#define Q77_POLL_MS 250
#define Q77_MEDIA_WAIT_MS 15000UL
#define Q77_CLASS "Q77MEDIA"

/* What the child leaves for its parent: one answer, error and path a slot. */
typedef struct Q77Share
{
    DWORD letter;
    DWORD done;
    DWORD answer[Q77_KID_SLOTS];
    DWORD error[Q77_KID_SLOTS];
    char text[Q77_KID_SLOTS][Q77_KID_TEXT];
} Q77Share;

/* One dialog box the watchdog saw, and the call the probe was making. */
typedef struct Q77Box
{
    HWND window;
    const char *at;
    char title[24];
    DWORD whose;
    DWORD round;
} Q77Box;

/* A directory entry as FindFirstFileA reads it, which opens nothing. */
typedef struct Q77Stat
{
    BOOL found;
    DWORD attributes;
    DWORD size;
    FILETIME times[3];
} Q77Stat;

typedef BOOL(WINAPI *Q77Unregister)(LPCSTR name, HINSTANCE instance);

static const char *const q77_kid_names[Q77_KID_SLOTS] = {
    "cwd", "dx", "cx", "dx_moved", "cd_c", "dx_on_c", "cx_on_c", "cd_d", "cwd_d", "cx_on_d",
};

/*
 * The times the copies' sources are given, in UTC: created 1995-08-24
 * 09:30:01.005, accessed 2000-02-29 10:11:13.5, written 1996-07-15
 * 13:45:27.1234567 (Q56DIR's).
 */
static const FILETIME q77_fixed[3] = {
    {0x2F9835D0UL, 0x01BA7204UL},
    {0x4EE881C0UL, 0x01BF829DUL},
    {0xE156CC07UL, 0x01BB7253UL},
};

static char q77_letter;
static char q77_cd;
static DWORD q77_start;
static char q77_original[MAX_PATH];
static char q77_built[4][MAX_PATH];
static DWORD q77_turn;
static char q77_paths[4][MAX_PATH];
static char q77_text[MAX_PATH + 2];
/* Room for a name of 256 characters after D:\Q77\SUB\. */
static char q77_long[600];
static char q77_name[32];
static char q77_fs[16];
static BYTE q77_data[Q77_CHUNK];
static Q77Share *q77_share;
static Q77Box q77_boxes[Q77_BOXES];
static DWORD q77_box_count;
static HWND q77_seen[Q77_SEEN];
static DWORD q77_seen_count;
static volatile LONG q77_watch_stop;
static const char *volatile q77_step = "-";

/* ---- helpers --------------------------------------------------------------- */

/* "X:" and @p rest; four buffers used in turn, so that one call can take two. */
static const char *q77_drive(char letter, const char *rest)
{
    char *path = q77_built[q77_turn++ % 4];

    path[0] = letter;
    path[1] = ':';
    path[2] = '\0';
    if (lstrlenA(rest) + 3 < MAX_PATH) {
        lstrcatA(path, rest);
    }
    return path;
}

/* @p rest on the disk's drive: q77_on("\\Q77") is D:\Q77 on the reference machine. */
static const char *q77_on(const char *rest)
{
    return q77_drive(q77_letter, rest);
}

static const char *q77_cdrom(const char *rest)
{
    return q77_drive(q77_cd, rest);
}

/* A name in D:\Q77, in one of four buffers. */
static const char *q77_d(DWORD slot, const char *name)
{
    lstrcpyA(q77_paths[slot], q77_on("\\Q77\\"));
    lstrcatA(q77_paths[slot], name);
    return q77_paths[slot];
}

/* A name in C:\W95T\TMP\Q77, in one of the same four buffers. */
static const char *q77_c(DWORD slot, const char *name)
{
    lstrcpyA(q77_paths[slot], Q77_CWORK "\\");
    lstrcatA(q77_paths[slot], name);
    return q77_paths[slot];
}

static void q77_arm(void)
{
    SetLastError(Q77_SENTINEL);
}

static void q77_err_as(const char *key, DWORD error)
{
    if (error == Q77_SENTINEL) {
        probe_str(key, "keep");
    } else {
        probe_u32(key, error);
    }
}

/* The answer of the call passed as the argument and the last error it left;
 * the caller arms the sentinel before. */
static void q77_answer(const char *label, long result)
{
    DWORD error = GetLastError();

    probe_start("ans");
    probe_str("f", label);
    probe_s32("r", result);
    q77_err_as("err", error);
    probe_end();
}

/* Call, read the last error, then print: the error belongs to the call. The
 * watchdog reads q77_step to say which call a box came with. */
#define Q77_CALL(name, expression)                                                                 \
    do {                                                                                           \
        long q77_r;                                                                                \
        DWORD q77_e;                                                                               \
        q77_step = (name);                                                                         \
        q77_arm();                                                                                 \
        q77_r = (long) (expression);                                                               \
        q77_e = GetLastError();                                                                    \
        probe_start("ans");                                                                        \
        probe_str("f", (name));                                                                    \
        probe_s32("r", q77_r);                                                                     \
        q77_err_as("err", q77_e);                                                                  \
        probe_end();                                                                               \
    } while (0)

static int q77_late(const char *phase)
{
    if (GetTickCount() - q77_start < Q77_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

/* How long a phase took, on a line of its own. */
static void q77_took(const char *phase, DWORD since)
{
    DWORD now = GetTickCount();

    probe_start("tm");
    probe_str("p", phase);
    probe_u32("ms", now - since);
    probe_end();
}

/* Back to where the runner started the probe. */
static void q77_home(void)
{
    SetCurrentDirectoryA(q77_original[0] != '\0' ? q77_original : "C:\\W95T");
}

/* A NUL-terminated text of at most 24 characters, blanks at its end dropped. */
static void q77_trim(char *text, DWORD size)
{
    DWORD length;

    text[size - 1] = '\0';
    length = (DWORD) lstrlenA(text);
    while (length > 0 && text[length - 1] == ' ') {
        text[--length] = '\0';
    }
}

/* Removes everything under @p directory, then the directory itself. A file
 * whose full name would pass MAX_PATH is deleted from inside its directory. */
static void q77_wipe(const char *directory, DWORD depth)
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
            if (lstrcmpA(found.cFileName, ".") == 0 || lstrcmpA(found.cFileName, "..") == 0) {
                continue;
            }
            if (lstrlenA(directory) + lstrlenA(found.cFileName) + 2 > MAX_PATH) {
                if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 &&
                    SetCurrentDirectoryA(directory)) {
                    SetFileAttributesA(found.cFileName, FILE_ATTRIBUTE_NORMAL);
                    DeleteFileA(found.cFileName);
                    q77_home();
                }
                continue;
            }
            lstrcpyA(child, directory);
            lstrcatA(child, "\\");
            lstrcatA(child, found.cFileName);
            SetFileAttributesA(child, FILE_ATTRIBUTE_NORMAL);
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                q77_wipe(child, depth + 1);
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

/* A file of @p count bytes "0123...", made whole and closed, then given the
 * fixed times through a handle of its own and @p attributes. */
static BOOL q77_make(const char *path, DWORD count, DWORD attributes, int fixed)
{
    HANDLE file;
    DWORD written = 0;
    DWORD index;

    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    file = CreateFileA(path, Q77_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    for (index = 0; index < count && index < 32; index++) {
        q77_data[index] = (BYTE) ('0' + index % 10);
    }
    if (count != 0) {
        WriteFile(file, q77_data, count, &written, NULL);
    }
    CloseHandle(file);
    if (fixed) {
        file = CreateFileA(path, Q77_RW, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            SetFileTime(file, &q77_fixed[0], &q77_fixed[1], &q77_fixed[2]);
            CloseHandle(file);
        }
    }
    if (attributes != FILE_ATTRIBUTE_NORMAL) {
        SetFileAttributesA(path, attributes);
    }
    return written == count;
}

static void q77_copy_time(FILETIME *to, const FILETIME *from)
{
    to->dwLowDateTime = from->dwLowDateTime;
    to->dwHighDateTime = from->dwHighDateTime;
}

static void q77_stat(const char *path, Q77Stat *stat)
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
    q77_copy_time(&stat->times[0], &found.ftCreationTime);
    q77_copy_time(&stat->times[1], &found.ftLastAccessTime);
    q77_copy_time(&stat->times[2], &found.ftLastWriteTime);
}

static const char *q77_same(const FILETIME *one, const FILETIME *two)
{
    if (one->dwLowDateTime == two->dwLowDateTime && one->dwHighDateTime == two->dwHighDateTime) {
        return "same";
    }
    return "diff";
}

/* What a copy or a move kept of its source: times, size and attributes. */
static void q77_cmp_stats(const char *label, const Q77Stat *from, const Q77Stat *to)
{
    probe_start("cmp");
    probe_str("f", label);
    probe_u32("ok", from->found && to->found);
    probe_str("c", q77_same(&from->times[0], &to->times[0]));
    probe_str("a", q77_same(&from->times[1], &to->times[1]));
    probe_str("w", q77_same(&from->times[2], &to->times[2]));
    probe_s32("ssz", from->found ? (long) from->size : -1);
    probe_s32("tsz", to->found ? (long) to->size : -1);
    probe_hex("sa", from->found ? from->attributes : 0xFFFFFFFFUL);
    probe_hex("ta", to->found ? to->attributes : 0xFFFFFFFFUL);
    probe_end();
}

static void q77_cmp(const char *label, const char *source, const char *target)
{
    Q77Stat from;
    Q77Stat to;

    q77_stat(source, &from);
    q77_stat(target, &to);
    q77_cmp_stats(label, &from, &to);
}

static void q77_exists(const char *label, const char *path)
{
    DWORD attributes = GetFileAttributesA(path);

    probe_start("exists");
    probe_str("f", label);
    probe_u32("e", attributes != 0xFFFFFFFFUL);
    if (attributes != 0xFFFFFFFFUL) {
        probe_hex("a", attributes);
    }
    probe_end();
}

/* The entry an exact name finds: its long and short names. */
static void q77_entry(const char *label, const char *path)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD error;

    probe_zero(&found, sizeof(found));
    q77_arm();
    find = FindFirstFileA(path, &found);
    error = GetLastError();
    if (find != INVALID_HANDLE_VALUE) {
        FindClose(find);
    }
    probe_start("ent");
    probe_str("f", label);
    if (find == INVALID_HANDLE_VALUE) {
        probe_str("n", "none");
        q77_err_as("err", error);
    } else {
        probe_str("n", found.cFileName[0] != '\0' ? found.cFileName : "-");
        probe_str("alt", found.cAlternateFileName[0] != '\0' ? found.cAlternateFileName : "-");
        probe_hex("a", found.dwFileAttributes);
        probe_u32("sz", found.nFileSizeLow);
    }
    probe_end();
}

/* A file made empty with CREATE_NEW and closed; the last error as the create left it. */
static BOOL q77_create(const char *path)
{
    HANDLE file;
    DWORD error;

    file = CreateFileA(path, Q77_RW, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    CloseHandle(file);
    SetLastError(error);
    return TRUE;
}

/* GetDiskFreeSpaceA of @p root as a line, the four answers set apart first. */
static void q77_free_line(const char *label, const char *root)
{
    DWORD per_cluster = 0xEEEE;
    DWORD per_sector = 0xEEEE;
    DWORD free_clusters = 0xEEEE;
    DWORD clusters = 0xEEEE;
    BOOL done;
    DWORD error;

    q77_step = "free";
    q77_arm();
    done = GetDiskFreeSpaceA(root, &per_cluster, &per_sector, &free_clusters, &clusters);
    error = GetLastError();
    probe_start("free");
    probe_str("c", label);
    probe_u32("r", done != 0);
    q77_err_as("err", error);
    probe_u32("spc", per_cluster);
    probe_u32("bps", per_sector);
    probe_u32("free", free_clusters);
    probe_u32("total", clusters);
    probe_end();
}

static void q77_free(const char *label)
{
    q77_free_line(label, q77_on("\\"));
}

/* The disk's free bytes, and the bytes of a cluster in @p cluster_out. */
static DWORD q77_free_bytes(DWORD *cluster_out)
{
    DWORD per_cluster = 0;
    DWORD per_sector = 0;
    DWORD free_clusters = 0;
    DWORD clusters = 0;

    *cluster_out = 0;
    if (!GetDiskFreeSpaceA(q77_on("\\"), &per_cluster, &per_sector, &free_clusters, &clusters)) {
        return 0;
    }
    *cluster_out = per_cluster * per_sector;
    return free_clusters * per_cluster * per_sector;
}

/* "<prefix><two digits><suffix>" in q77_name. */
static const char *q77_numbered(const char *prefix, DWORD number, const char *suffix)
{
    DWORD used;

    lstrcpyA(q77_name, prefix);
    used = (DWORD) lstrlenA(q77_name);
    q77_name[used++] = (char) ('0' + number / 10 % 10);
    q77_name[used++] = (char) ('0' + number % 10);
    q77_name[used] = '\0';
    lstrcatA(q77_name, suffix);
    return q77_name;
}

/* ---- volume ---------------------------------------------------------------- */

/*
 * The drive whose volume is labelled W95TFLOP, C: to Z:, and the first
 * CD-ROM drive. Only fixed and removable drives are asked for a label, and A:
 * and B: are left alone: a floppy drive would be asked for a disk.
 */
static void q77_seek(void)
{
    char root[4];
    char label[32];
    UINT type;
    char letter;

    lstrcpyA(root, "C:\\");
    for (letter = 'C'; letter <= 'Z'; letter++) {
        root[0] = letter;
        type = GetDriveTypeA(root);
        if (type == DRIVE_CDROM && q77_cd == 0) {
            q77_cd = letter;
        }
        if (q77_letter != 0 || (type != DRIVE_REMOVABLE && type != DRIVE_FIXED)) {
            continue;
        }
        probe_zero(label, sizeof(label));
        if (!GetVolumeInformationA(root, label, sizeof(label), NULL, NULL, NULL, NULL, 0)) {
            continue;
        }
        q77_trim(label, sizeof(label));
        if (lstrcmpiA(label, Q77_LABEL) == 0) {
            q77_letter = letter;
        }
    }
}

static void q77_root_count(const char *label)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD count = 0;
    DWORD ours = 0;

    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(q77_on("\\*.*"), &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            count++;
            if (lstrcmpiA(found.cFileName, "Q77") == 0) {
                ours = 1;
            }
            probe_zero(&found, sizeof(found));
        } while (count < 512 && FindNextFileA(find, &found));
        FindClose(find);
    }
    probe_start("root");
    probe_str("c", label);
    probe_u32("n", count);
    probe_u32("q77", ours);
    probe_end();
}

static BOOL q77_volume(void)
{
    char label[32];
    char system[16];
    DWORD serial = 0xEEEE;
    DWORD mask;
    DWORD error;
    BOOL done;
    char at[4];
    char cd[4];

    probe_phase("volume");
    q77_seek();
    mask = GetLogicalDrives();
    lstrcpyA(at, "-");
    if (q77_letter != 0) {
        lstrcpyA(at, q77_on(""));
    }
    lstrcpyA(cd, "-");
    if (q77_cd != 0) {
        lstrcpyA(cd, q77_cdrom(""));
    }
    probe_start("drive");
    probe_str("at", at);
    probe_str("cd", cd);
    probe_end();
    probe_start("drivesm");
    probe_hex("mask", mask);
    probe_end();
    if (q77_letter == 0) {
        probe_start("dsk");
        probe_u32("present", 0);
        probe_end();
        return FALSE;
    }
    probe_zero(label, sizeof(label));
    probe_zero(system, sizeof(system));
    q77_arm();
    done = GetVolumeInformationA(q77_on("\\"), label, sizeof(label), &serial, NULL, NULL, system,
                                 sizeof(system));
    error = GetLastError();
    label[sizeof(label) - 1] = '\0';
    system[sizeof(system) - 1] = '\0';
    probe_start("dsk");
    probe_u32("present", done != 0);
    q77_err_as("err", error);
    probe_str("label", label[0] != '\0' ? label : "-");
    probe_str("fs", system[0] != '\0' ? system : "-");
    probe_end();
    /* The serial is the volume's own. */
    probe_start("dskm");
    probe_hex("serial", serial);
    probe_end();
    if (!done) {
        q77_letter = 0;
        return FALSE;
    }
    q77_free("start");
    q77_root_count("start");
    return TRUE;
}

/* ---- volinfo --------------------------------------------------------------- */

/*
 * GetVolumeInformationA with only the buffers and pointers asked for, the
 * buffers filled with '#' first, so that what the call wrote shows.
 */
static void q77_vol(const char *label, const char *root, DWORD name_size, DWORD fs_size, int serial,
                    int longest, int flags)
{
    DWORD serial_value = 0xEEEE;
    DWORD longest_value = 0xEEEE;
    DWORD flags_value = 0xEEEE;
    DWORD index;
    DWORD error;
    BOOL done;

    for (index = 0; index + 1 < sizeof(q77_name); index++) {
        q77_name[index] = '#';
    }
    q77_name[sizeof(q77_name) - 1] = '\0';
    for (index = 0; index + 1 < sizeof(q77_fs); index++) {
        q77_fs[index] = '#';
    }
    q77_fs[sizeof(q77_fs) - 1] = '\0';
    q77_step = label;
    q77_arm();
    done =
        GetVolumeInformationA(root, name_size != 0 ? q77_name : NULL, name_size,
                              serial ? &serial_value : NULL, longest ? &longest_value : NULL,
                              flags ? &flags_value : NULL, fs_size != 0 ? q77_fs : NULL, fs_size);
    error = GetLastError();
    q77_name[sizeof(q77_name) - 1] = '\0';
    q77_fs[sizeof(q77_fs) - 1] = '\0';
    probe_start("vol");
    probe_str("f", label);
    probe_u32("ncap", name_size);
    probe_u32("fcap", fs_size);
    probe_u32("r", done != 0);
    q77_err_as("err", error);
    probe_str("label", q77_name[0] != '\0' ? q77_name : "-");
    probe_str("fs", q77_fs[0] != '\0' ? q77_fs : "-");
    probe_end();
    probe_start("vol2");
    probe_str("f", label);
    probe_str("ser", serial_value == 0xEEEE ? "kept" : "set");
    probe_u32("max", longest_value);
    probe_hex("flags", flags_value);
    probe_end();
}

static void q77_volinfo(void)
{
    DWORD since = GetTickCount();
    char root[4];

    lstrcpyA(root, q77_on("\\"));
    probe_phase("volinfo");
    q77_vol("all", root, 32, 16, 1, 1, 1);
    q77_vol("none", root, 0, 0, 0, 0, 0);
    q77_vol("fsonly", root, 0, 16, 0, 0, 0);
    q77_vol("seronly", root, 0, 0, 1, 0, 0);
    q77_vol("nameonly", root, 32, 0, 0, 0, 0);
    q77_vol("maxonly", root, 0, 0, 0, 1, 0);
    q77_vol("flagsonly", root, 0, 0, 0, 0, 1);
    q77_vol("name1", root, 1, 0, 0, 0, 0);
    q77_vol("name8", root, 8, 0, 0, 0, 0);
    q77_vol("name9", root, 9, 0, 0, 0, 0);
    q77_vol("fs3", root, 0, 3, 0, 0, 0);
    q77_vol("fs4", root, 0, 4, 0, 0, 0);
    q77_vol("name8all", root, 8, 16, 1, 1, 1);
    q77_took("volinfo", since);
}

/* ---- the watchdog ---------------------------------------------------------- */

static int q77_is_box(HWND window)
{
    char name[16];

    probe_zero(name, sizeof(name));
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpA(name, "#32770") == 0 && IsWindowVisible(window);
}

static BOOL CALLBACK q77_snapshot_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q77_is_box(window) && q77_seen_count < Q77_SEEN) {
        q77_seen[q77_seen_count++] = window;
    }
    return TRUE;
}

/* A box's buttons: the first, and the one that says OK. */
typedef struct Q77Buttons
{
    HWND first;
    HWND ok;
} Q77Buttons;

static BOOL CALLBACK q77_find_button(HWND window, LPARAM parameter)
{
    Q77Buttons *buttons = (Q77Buttons *) parameter;
    char name[16];
    char text[16];

    probe_zero(name, sizeof(name));
    GetClassNameA(window, name, sizeof(name));
    if (lstrcmpiA(name, "Button") != 0) {
        return TRUE;
    }
    if (buttons->first == NULL) {
        buttons->first = window;
    }
    probe_zero(text, sizeof(text));
    GetWindowTextA(window, text, sizeof(text));
    if (lstrcmpiA(text, "OK") == 0 || lstrcmpiA(text, "&OK") == 0) {
        buttons->ok = window;
        return FALSE;
    }
    return TRUE;
}

static BOOL CALLBACK q77_watch_one(HWND window, LPARAM parameter)
{
    DWORD index;
    DWORD pid = 0;
    Q77Box *box;

    (void) parameter;
    if (!q77_is_box(window)) {
        return TRUE;
    }
    for (index = 0; index < q77_seen_count; index++) {
        if (q77_seen[index] == window) {
            return TRUE;
        }
    }
    for (index = 0; index < q77_box_count; index++) {
        if (q77_boxes[index].window == window) {
            return TRUE;
        }
    }
    if (q77_box_count >= Q77_BOXES) {
        return TRUE;
    }
    box = &q77_boxes[q77_box_count];
    probe_zero(box, sizeof(*box));
    box->window = window;
    box->at = q77_step;
    GetWindowTextA(window, box->title, sizeof(box->title));
    GetWindowThreadProcessId(window, &pid);
    box->whose = pid == GetCurrentProcessId() ? 1 : 3;
    q77_box_count++;
    return TRUE;
}

/* Closes each new box: WM_CLOSE first, then IDCANCEL, IDOK and a click on its
 * OK button, or its first, a round of 250 ms each. A box raised inside a call
 * holds the call until it goes, so the call it came with is the step then. */
static DWORD WINAPI q77_watchdog(LPVOID parameter)
{
    DWORD round = 0;
    DWORD index;
    HWND window;
    Q77Buttons buttons;

    (void) parameter;
    while (!q77_watch_stop && round < Q77_WATCH_ROUNDS) {
        EnumWindows(q77_watch_one, 0);
        for (index = 0; index < q77_box_count; index++) {
            window = q77_boxes[index].window;
            if (window == NULL) {
                continue;
            }
            if (!IsWindow(window)) {
                q77_boxes[index].window = NULL;
                continue;
            }
            q77_boxes[index].round++;
            switch (q77_boxes[index].round) {
            case 1:
                PostMessageA(window, WM_CLOSE, 0, 0);
                break;
            case 2:
                PostMessageA(window, WM_COMMAND, IDCANCEL, 0);
                break;
            case 3:
                PostMessageA(window, WM_COMMAND, IDOK, 0);
                break;
            default:
                buttons.first = NULL;
                buttons.ok = NULL;
                EnumChildWindows(window, q77_find_button, (LPARAM) &buttons);
                if (buttons.ok != NULL || buttons.first != NULL) {
                    PostMessageA(buttons.ok != NULL ? buttons.ok : buttons.first, 0x00F5, 0, 0);
                }
                break;
            }
        }
        Sleep(250);
        round++;
    }
    return 0;
}

static HANDLE q77_watch_start(void)
{
    DWORD id;

    q77_seen_count = 0;
    q77_box_count = 0;
    EnumWindows(q77_snapshot_one, 0);
    q77_watch_stop = 0;
    q77_step = "-";
    return CreateThread(NULL, 0, q77_watchdog, NULL, 0, &id);
}

/* Lingers a second for a late box, or until every box seen has gone (10 s at
 * most), then says what each box was. */
static void q77_watch_end(HANDLE thread)
{
    DWORD index;
    DWORD waited;
    DWORD open;

    q77_step = "after";
    for (waited = 0; thread != NULL && waited < 10000; waited += 250) {
        open = 0;
        for (index = 0; index < q77_box_count; index++) {
            if (q77_boxes[index].window != NULL) {
                open++;
            }
        }
        if (open == 0 && waited >= 1000) {
            break;
        }
        Sleep(250);
    }
    q77_watch_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
    probe_start("watch");
    probe_u32("ok", thread != NULL);
    probe_u32("boxes", q77_box_count);
    probe_end();
    for (index = 0; index < q77_box_count; index++) {
        probe_start("box");
        probe_u32("n", index);
        probe_str("at", q77_boxes[index].at);
        probe_u32("whose", q77_boxes[index].whose);
        probe_u32("closes", q77_boxes[index].round);
        probe_u32("gone", q77_boxes[index].window == NULL);
        probe_str("t", q77_boxes[index].title[0] != '\0' ? q77_boxes[index].title : "-");
        probe_end();
    }
}

/* ---- nomedia --------------------------------------------------------------- */

static void q77_cd_open(const char *label, const char *path, DWORD access, DWORD share,
                        DWORD disposition)
{
    HANDLE file;
    DWORD error;

    q77_step = label;
    q77_arm();
    file = CreateFileA(path, access, share, NULL, disposition, FILE_ATTRIBUTE_NORMAL, NULL);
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
    q77_err_as("err", error);
    probe_end();
}

static void q77_cd_find(const char *label, const char *pattern)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD error;

    probe_zero(&found, sizeof(found));
    q77_step = label;
    q77_arm();
    find = FindFirstFileA(pattern, &found);
    error = GetLastError();
    if (find != INVALID_HANDLE_VALUE) {
        FindClose(find);
    }
    probe_start("ans");
    probe_str("f", label);
    probe_s32("r", find != INVALID_HANDLE_VALUE);
    q77_err_as("err", error);
    probe_end();
}

/* A profile read: its answer, error and value. */
static void q77_ini_get(const char *label, const char *file)
{
    DWORD answer;
    DWORD error;

    q77_text[0] = '\0';
    q77_step = label;
    q77_arm();
    answer = GetPrivateProfileStringA("s", "k", "dflt", q77_text, 64, file);
    error = GetLastError();
    probe_start("ini");
    probe_str("f", label);
    probe_u32("r", answer);
    q77_err_as("err", error);
    probe_str("v", answer < 64 && q77_text[0] != '\0' ? q77_text : "-");
    probe_end();
}

static void q77_nomedia(void)
{
    DWORD since = GetTickCount();
    DWORD serial = 0xEEEE;
    DWORD longest = 0xEEEE;
    DWORD flags = 0xEEEE;
    char *part;
    DWORD answer;
    DWORD error;
    BOOL done;
    HANDLE watch;

    probe_phase("nomedia");
    if (q77_cd == 0) {
        probe_start("cd");
        probe_u32("present", 0);
        probe_end();
        return;
    }
    watch = q77_watch_start();
    probe_zero(q77_name, sizeof(q77_name));
    probe_zero(q77_fs, sizeof(q77_fs));
    q77_step = "vi";
    q77_arm();
    done = GetVolumeInformationA(q77_cdrom("\\"), q77_name, sizeof(q77_name), &serial, &longest,
                                 &flags, q77_fs, sizeof(q77_fs));
    error = GetLastError();
    q77_name[sizeof(q77_name) - 1] = '\0';
    q77_fs[sizeof(q77_fs) - 1] = '\0';
    probe_start("cdvol");
    probe_u32("r", done != 0);
    q77_err_as("err", error);
    probe_str("label", q77_name[0] != '\0' ? q77_name : "-");
    probe_str("fs", q77_fs[0] != '\0' ? q77_fs : "-");
    probe_str("ser", serial == 0xEEEE ? "kept" : "set");
    probe_u32("max", longest);
    probe_hex("flags", flags);
    probe_end();
    /* A disc in the drive: this phase is not about one. */
    if (done) {
        q77_watch_end(watch);
        return;
    }
    Q77_CALL("vi_none", GetVolumeInformationA(q77_cdrom("\\"), NULL, 0, NULL, NULL, NULL, NULL, 0));
    Q77_CALL("vi_name", GetVolumeInformationA(q77_cdrom("\\"), q77_name, sizeof(q77_name), NULL,
                                              NULL, NULL, NULL, 0));
    q77_free_line("cd", q77_cdrom("\\"));
    Q77_CALL("dtype", GetDriveTypeA(q77_cdrom("\\")));
    q77_cd_open("open_r", q77_cdrom("\\MEDIA.TXT"), GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING);
    q77_cd_open("open_dir", q77_cdrom("\\DIR\\A.TXT"), GENERIC_READ, FILE_SHARE_READ,
                OPEN_EXISTING);
    q77_cd_open("open_new", q77_cdrom("\\Q77NEW.TXT"), GENERIC_WRITE, 0, CREATE_NEW);
    q77_cd_open("open_always", q77_cdrom("\\Q77NEW.TXT"), Q77_RW, 0, OPEN_ALWAYS);
    q77_cd_find("find", q77_cdrom("\\*.*"));
    q77_cd_find("find_one", q77_cdrom("\\MEDIA.TXT"));
    Q77_CALL("attr", GetFileAttributesA(q77_cdrom("\\MEDIA.TXT")));
    Q77_CALL("attr_root", GetFileAttributesA(q77_cdrom("\\")));
    q77_text[0] = '\0';
    q77_step = "full";
    q77_arm();
    answer = GetFullPathNameA(q77_cdrom("X"), MAX_PATH, q77_text, &part);
    error = GetLastError();
    probe_start("full");
    probe_str("c", "cd");
    probe_u32("r", answer);
    q77_err_as("err", error);
    probe_str("p", answer != 0 && answer < MAX_PATH ? q77_text : "-");
    probe_end();
    Q77_CALL("cd", SetCurrentDirectoryA(q77_cdrom("\\")));
    Q77_CALL("cd_bare", SetCurrentDirectoryA(q77_cdrom("")));
    q77_text[0] = '\0';
    answer = GetCurrentDirectoryA(MAX_PATH, q77_text);
    answer = answer != 0 && lstrcmpiA(q77_text, q77_original) == 0;
    probe_start("cwd");
    probe_str("s", "after_cd");
    probe_u32("same", answer);
    probe_end();
    q77_home();
    Q77_CALL("md", CreateDirectoryA(q77_cdrom("\\Q77"), NULL));
    Q77_CALL("rd", RemoveDirectoryA(q77_cdrom("\\Q77")));
    Q77_CALL("del", DeleteFileA(q77_cdrom("\\MEDIA.TXT")));
    Q77_CALL("setattr", SetFileAttributesA(q77_cdrom("\\MEDIA.TXT"), FILE_ATTRIBUTE_NORMAL));
    q77_ini_get("ini_get", q77_cdrom("\\Q77.INI"));
    Q77_CALL("ini_int", GetPrivateProfileIntA("s", "k", 77, q77_cdrom("\\Q77.INI")));
    Q77_CALL("ini_set", WritePrivateProfileStringA("s", "k", "v", q77_cdrom("\\Q77.INI")));
    Q77_CALL("ini_flush", WritePrivateProfileStringA(NULL, NULL, NULL, q77_cdrom("\\Q77.INI")));
    /* The cache moved to a file on C: that is not there; a change still held
     * for the empty drive would be written back now. */
    q77_ini_get("ini_evict", q77_c(0, "EVICT.INI"));
    q77_watch_end(watch);
    q77_exists("evict_ini", q77_c(0, "EVICT.INI"));
    q77_took("nomedia", since);
}

/* ---- percwd ---------------------------------------------------------------- */

static void q77_share_open(void)
{
    HANDLE mapping =
        CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, Q77_SHARE);

    if (mapping != NULL) {
        q77_share = (Q77Share *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
}

static void q77_kid_full(DWORD slot, const char *name)
{
    char *part;

    SetLastError(Q77_SENTINEL);
    q77_share->answer[slot] = GetFullPathNameA(name, Q77_KID_TEXT, q77_share->text[slot], &part);
    q77_share->error[slot] = GetLastError();
}

static void q77_kid_cwd(DWORD slot)
{
    SetLastError(Q77_SENTINEL);
    q77_share->answer[slot] = GetCurrentDirectoryA(Q77_KID_TEXT, q77_share->text[slot]);
    q77_share->error[slot] = GetLastError();
}

static void q77_kid_cd(DWORD slot, const char *path)
{
    SetLastError(Q77_SENTINEL);
    q77_share->answer[slot] = (DWORD) SetCurrentDirectoryA(path);
    q77_share->error[slot] = GetLastError();
}

/*
 * The child, started in D:\Q77\SUB: where it is and how it resolves "D:X" and
 * "C:X"; then, once its parent has moved to D:\Q77, the same while it moves to
 * C:\W95T and back to D:. It answers through the shared block only.
 */
static void q77_kid(void)
{
    HANDLE up = CreateEventA(NULL, FALSE, FALSE, Q77_UP);
    HANDLE go = CreateEventA(NULL, FALSE, FALSE, Q77_GO);
    DWORD waited = WAIT_FAILED;
    char letter;

    q77_share_open();
    if (q77_share == NULL || up == NULL || go == NULL || q77_share->letter == 0) {
        ExitProcess(Q77_KID_CODE | 0xEE);
    }
    letter = (char) q77_share->letter;
    q77_kid_cwd(0);
    q77_kid_full(1, q77_drive(letter, "X"));
    q77_kid_full(2, "C:X");
    q77_share->done = 1;
    SetEvent(up);
    waited = WaitForSingleObject(go, Q77_WAIT_MS);
    q77_kid_full(3, q77_drive(letter, "X"));
    q77_kid_cd(4, "C:\\W95T");
    q77_kid_full(5, q77_drive(letter, "X"));
    q77_kid_full(6, "C:X");
    q77_kid_cd(7, q77_drive(letter, ""));
    q77_kid_cwd(8);
    q77_kid_full(9, "C:X");
    q77_share->done = 2;
    ExitProcess(Q77_KID_CODE | (waited == WAIT_OBJECT_0 ? 0x01UL : 0x02UL));
}

static void q77_pfull(const char *step, const char *name)
{
    char *part;
    DWORD answer;
    DWORD error;

    q77_text[0] = '\0';
    q77_arm();
    answer = GetFullPathNameA(name, MAX_PATH, q77_text, &part);
    error = GetLastError();
    probe_start("pfull");
    probe_str("s", step);
    probe_str("f", name);
    probe_u32("r", answer);
    q77_err_as("err", error);
    probe_str("p", answer != 0 && answer < MAX_PATH ? q77_text : "-");
    probe_end();
}

static void q77_pcwd(const char *step)
{
    DWORD answer;
    DWORD error;

    q77_text[0] = '\0';
    q77_arm();
    answer = GetCurrentDirectoryA(MAX_PATH, q77_text);
    error = GetLastError();
    probe_start("pcwd");
    probe_str("s", step);
    probe_u32("r", answer);
    q77_err_as("err", error);
    probe_str("p", answer != 0 && answer < MAX_PATH ? q77_text : "-");
    probe_end();
}

/* Starts the child in D:\Q77\SUB; FALSE when it did not start. */
static BOOL q77_spawn_kid(PROCESS_INFORMATION *process)
{
    char path[MAX_PATH];
    char command[MAX_PATH + 16];
    STARTUPINFOA startup;
    DWORD length;
    DWORD error;
    BOOL started;

    probe_zero(process, sizeof(*process));
    length = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        probe_start("spawn");
        probe_u32("ok", 0);
        probe_str("err", "path");
        probe_end();
        return FALSE;
    }
    lstrcpyA(command, "\"");
    lstrcatA(command, path);
    lstrcatA(command, "\" " Q77_KID);
    probe_zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    q77_arm();
    started = CreateProcessA(path, command, NULL, NULL, TRUE, 0, NULL, q77_on("\\Q77\\SUB"),
                             &startup, process);
    error = GetLastError();
    probe_start("spawn");
    probe_u32("ok", started != 0);
    q77_err_as("err", error);
    probe_end();
    return started;
}

static void q77_kid_lines(void)
{
    DWORD index;

    for (index = 0; index < Q77_KID_SLOTS; index++) {
        probe_start("kid");
        probe_u32("i", index);
        probe_str("c", q77_kid_names[index]);
        probe_u32("r", q77_share->answer[index]);
        q77_err_as("err", q77_share->error[index]);
        q77_share->text[index][Q77_KID_TEXT - 1] = '\0';
        probe_str("p", q77_share->text[index][0] != '\0' ? q77_share->text[index] : "-");
        probe_end();
    }
}

static void q77_percwd(void)
{
    DWORD since = GetTickCount();
    PROCESS_INFORMATION process;
    HANDLE up;
    HANDLE go;
    DWORD waited;
    DWORD code = 0xFFFFFFFFUL;

    probe_phase("percwd");
    if (q77_late("percwd")) {
        return;
    }
    q77_pfull("start", q77_on("X"));
    q77_pfull("start", "C:X");
    up = CreateEventA(NULL, FALSE, FALSE, Q77_UP);
    go = CreateEventA(NULL, FALSE, FALSE, Q77_GO);
    probe_start("share");
    probe_u32("ok", q77_share != NULL && up != NULL && go != NULL);
    probe_end();
    if (q77_share != NULL && up != NULL && go != NULL) {
        probe_zero(q77_share, sizeof(*q77_share));
        q77_share->letter = (DWORD) (BYTE) q77_letter;
        if (q77_spawn_kid(&process)) {
            waited = WaitForSingleObject(up, Q77_WAIT_MS);
            probe_start("kidup");
            probe_u32("late", waited != WAIT_OBJECT_0);
            probe_u32("done", q77_share->done);
            probe_end();
            q77_pfull("kid_in_sub", q77_on("X"));
            q77_arm();
            q77_answer("cd_q77", (long) SetCurrentDirectoryA(q77_on("\\Q77")));
            q77_pcwd("on_q77");
            q77_pfull("on_q77", q77_on("X"));
            q77_pfull("on_q77", "C:X");
            SetEvent(go);
            waited = WaitForSingleObject(process.hProcess, Q77_WAIT_MS);
            if (waited != WAIT_OBJECT_0) {
                TerminateProcess(process.hProcess, 0xDEAD);
                WaitForSingleObject(process.hProcess, Q77_WAIT_MS);
            }
            GetExitCodeProcess(process.hProcess, &code);
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            probe_start("kidend");
            probe_u32("late", waited != WAIT_OBJECT_0);
            probe_hex("code", code);
            probe_u32("done", q77_share->done);
            probe_end();
            q77_kid_lines();
            q77_pfull("kid_gone", q77_on("X"));
            q77_pfull("kid_gone", "C:X");
        }
    }
    if (up != NULL) {
        CloseHandle(up);
    }
    if (go != NULL) {
        CloseHandle(go);
    }
    q77_arm();
    q77_answer("cd_back", (long) SetCurrentDirectoryA(q77_original));
    q77_pfull("back", q77_on("X"));
    q77_pfull("back", "C:X");
    /* Q72FLOP's steps, after a child has been in the directory. */
    q77_arm();
    q77_answer("cd_sub", (long) SetCurrentDirectoryA(q77_on("\\Q77\\SUB")));
    q77_pfull("in_sub", "C:X");
    q77_arm();
    q77_answer("cd_back", (long) SetCurrentDirectoryA(q77_original));
    q77_pfull("sub_back", q77_on("X"));
    q77_arm();
    q77_answer("cd_bare", (long) SetCurrentDirectoryA(q77_on("")));
    q77_pcwd("cd_bare");
    /* The drive's directory back to its root, so that SUB is nobody's. */
    q77_arm();
    q77_answer("cd_root", (long) SetCurrentDirectoryA(q77_on("\\")));
    q77_arm();
    q77_answer("cd_back", (long) SetCurrentDirectoryA(q77_original));
    q77_pcwd("end");
    q77_took("percwd", since);
}

/* ---- xdrive ---------------------------------------------------------------- */

static void q77_xdrive(void)
{
    DWORD since = GetTickCount();
    Q77Stat saved;
    Q77Stat moved;
    HANDLE file;

    probe_phase("xdrive");
    if (q77_late("xdrive")) {
        return;
    }
    q77_make(q77_c(0, "SRC.TXT"), 5, FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_HIDDEN, 1);
    Q77_CALL("cp_cd", CopyFileA(q77_c(0, "SRC.TXT"), q77_d(1, "CP1.TXT"), TRUE));
    q77_cmp("cp_cd", q77_c(0, "SRC.TXT"), q77_d(1, "CP1.TXT"));
    Q77_CALL("cp_cd_exists", CopyFileA(q77_c(0, "SRC.TXT"), q77_d(1, "CP1.TXT"), TRUE));
    Q77_CALL("cp_cd_over", CopyFileA(q77_c(0, "SRC.TXT"), q77_d(1, "CP1.TXT"), FALSE));
    q77_cmp("cp_cd_over", q77_c(0, "SRC.TXT"), q77_d(1, "CP1.TXT"));
    Q77_CALL("cp_dc", CopyFileA(q77_d(0, "CP1.TXT"), q77_c(1, "BACK.TXT"), FALSE));
    q77_cmp("cp_dc", q77_d(0, "CP1.TXT"), q77_c(1, "BACK.TXT"));
    q77_make(q77_c(0, "RO.TXT"), 3, FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_READONLY, 1);
    Q77_CALL("cp_ro", CopyFileA(q77_c(0, "RO.TXT"), q77_d(1, "RO.TXT"), FALSE));
    q77_cmp("cp_ro", q77_c(0, "RO.TXT"), q77_d(1, "RO.TXT"));
    Q77_CALL("cp_onto_ro", CopyFileA(q77_c(0, "SRC.TXT"), q77_d(1, "RO.TXT"), FALSE));
    q77_make(q77_c(0, "Long Source Name.txt"), 7, FILE_ATTRIBUTE_NORMAL, 0);
    Q77_CALL("cp_long",
             CopyFileA(q77_c(0, "Long Source Name.txt"), q77_d(1, "Long Copy Name.txt"), TRUE));
    q77_entry("cp_long", q77_d(0, "Long Copy Name.txt"));
    Q77_CALL("cp_missing", CopyFileA(q77_c(0, "NOPE.TXT"), q77_d(1, "X.TXT"), FALSE));
    Q77_CALL("cp_nodir", CopyFileA(q77_c(0, "SRC.TXT"), q77_d(1, "NODIR\\X.TXT"), FALSE));
    CreateDirectoryA(q77_c(0, "DIRX"), NULL);
    q77_make(q77_c(0, "DIRX\\IN.TXT"), 2, FILE_ATTRIBUTE_NORMAL, 0);
    Q77_CALL("cp_dir", CopyFileA(q77_c(0, "DIRX"), q77_d(1, "DIRC"), FALSE));
    q77_exists("cp_dir", q77_d(0, "DIRC"));

    q77_make(q77_c(0, "MV1.TXT"), 4, FILE_ATTRIBUTE_ARCHIVE, 1);
    q77_stat(q77_c(0, "MV1.TXT"), &saved);
    Q77_CALL("mv_cd", MoveFileA(q77_c(0, "MV1.TXT"), q77_d(1, "MV1.TXT")));
    q77_exists("mv_cd_from", q77_c(0, "MV1.TXT"));
    q77_stat(q77_d(0, "MV1.TXT"), &moved);
    q77_cmp_stats("mv_cd", &saved, &moved);
    q77_stat(q77_d(0, "MV1.TXT"), &saved);
    Q77_CALL("mv_dc", MoveFileA(q77_d(0, "MV1.TXT"), q77_c(1, "MV2.TXT")));
    q77_exists("mv_dc_from", q77_d(0, "MV1.TXT"));
    q77_stat(q77_c(0, "MV2.TXT"), &moved);
    q77_cmp_stats("mv_dc", &saved, &moved);
    Q77_CALL("mv_dir", MoveFileA(q77_c(0, "DIRX"), q77_d(1, "DIRX")));
    q77_exists("mv_dir_from", q77_c(0, "DIRX"));
    q77_exists("mv_dir_to", q77_d(0, "DIRX"));
    q77_exists("mv_dir_in", q77_d(0, "DIRX\\IN.TXT"));
    q77_make(q77_c(0, "MV3.TXT"), 6, FILE_ATTRIBUTE_NORMAL, 0);
    Q77_CALL("mv_onto", MoveFileA(q77_c(0, "MV3.TXT"), q77_d(1, "CP1.TXT")));
    q77_exists("mv_onto_from", q77_c(0, "MV3.TXT"));
    q77_entry("mv_onto_to", q77_d(0, "CP1.TXT"));
    q77_make(q77_c(0, "MVRO.TXT"), 3, FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_READONLY, 0);
    Q77_CALL("mv_ro", MoveFileA(q77_c(0, "MVRO.TXT"), q77_d(1, "MVRO.TXT")));
    q77_exists("mv_ro_from", q77_c(0, "MVRO.TXT"));
    q77_exists("mv_ro_to", q77_d(0, "MVRO.TXT"));
    q77_make(q77_c(0, "OPEN.TXT"), 3, FILE_ATTRIBUTE_NORMAL, 0);
    file = CreateFileA(q77_c(0, "OPEN.TXT"), GENERIC_READ, Q77_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    Q77_CALL("mv_open", MoveFileA(q77_c(0, "OPEN.TXT"), q77_d(1, "OPEN.TXT")));
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    q77_exists("mv_open_from", q77_c(0, "OPEN.TXT"));
    q77_exists("mv_open_to", q77_d(0, "OPEN.TXT"));
    q77_make(q77_c(0, "Long Move Name.txt"), 8, FILE_ATTRIBUTE_NORMAL, 0);
    Q77_CALL("mv_long", MoveFileA(q77_c(0, "Long Move Name.txt"), q77_d(1, "Long Moved Name.txt")));
    q77_entry("mv_long", q77_d(0, "Long Moved Name.txt"));
    Q77_CALL("mv_nodir", MoveFileA(q77_c(0, "SRC.TXT"), q77_d(1, "NODIR\\X.TXT")));
    q77_exists("mv_nodir_from", q77_c(0, "SRC.TXT"));
    Q77_CALL("mv_missing", MoveFileA(q77_c(0, "NOPE.TXT"), q77_d(1, "NOPE.TXT")));
    q77_took("xdrive", since);
}

/* ---- longsub --------------------------------------------------------------- */

/* @p count copies of 'n' after @p prefix, in q77_long. */
static void q77_long_name(const char *prefix, DWORD count)
{
    DWORD used;
    DWORD index;

    lstrcpyA(q77_long, prefix);
    used = (DWORD) lstrlenA(q77_long);
    for (index = 0; index < count && used + 1 < sizeof(q77_long); index++) {
        q77_long[used++] = 'n';
    }
    q77_long[used] = '\0';
}

/* The name in q77_long made, opened, searched for and asked for its
 * attributes, then deleted if it was made; @p at says where it is. */
static void q77_long_try(const char *at, DWORD length, DWORD full)
{
    WIN32_FIND_DATAA found;
    HANDLE file;
    HANDLE find;
    DWORD error;
    DWORD attributes;
    DWORD named;
    BOOL made;

    q77_arm();
    file = CreateFileA(q77_long, Q77_RW, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    made = file != INVALID_HANDLE_VALUE;
    if (made) {
        CloseHandle(file);
    }
    probe_start("lmk");
    probe_str("at", at);
    probe_u32("len", length);
    probe_u32("path", full);
    probe_u32("ok", made);
    q77_err_as("err", error);
    probe_end();
    q77_arm();
    file = CreateFileA(q77_long, GENERIC_READ, Q77_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    probe_start("lop");
    probe_str("at", at);
    probe_u32("len", length);
    probe_u32("ok", file != INVALID_HANDLE_VALUE);
    q77_err_as("err", error);
    probe_end();
    probe_zero(&found, sizeof(found));
    q77_arm();
    find = FindFirstFileA(q77_long, &found);
    error = GetLastError();
    if (find != INVALID_HANDLE_VALUE) {
        FindClose(find);
    }
    named = (DWORD) lstrlenA(found.cFileName);
    probe_start("lfd");
    probe_str("at", at);
    probe_u32("len", length);
    probe_u32("ok", find != INVALID_HANDLE_VALUE);
    q77_err_as("err", error);
    probe_u32("n", named);
    probe_str("alt", found.cAlternateFileName[0] != '\0' ? found.cAlternateFileName : "-");
    probe_end();
    q77_arm();
    attributes = GetFileAttributesA(q77_long);
    error = GetLastError();
    probe_start("lat");
    probe_str("at", at);
    probe_u32("len", length);
    probe_hex("r", attributes);
    q77_err_as("err", error);
    probe_end();
    if (made) {
        q77_arm();
        q77_answer("ldel", (long) DeleteFileA(q77_long));
    }
}

static void q77_longsub(void)
{
    static const DWORD lengths[4] = {248, 249, 255, 256};
    DWORD since = GetTickCount();
    DWORD sub;
    DWORD index;
    BOOL inside;

    probe_phase("longsub");
    if (q77_late("longsub")) {
        return;
    }
    q77_arm();
    inside = SetCurrentDirectoryA(q77_on("\\Q77\\SUB"));
    q77_answer("cd_sub", (long) inside);
    /* "D:\Q77\SUB" and the '\' before the name. */
    sub = (DWORD) lstrlenA(q77_on("\\Q77\\SUB")) + 1;
    if (inside) {
        for (index = 0; index < 4; index++) {
            q77_long_name("", lengths[index]);
            q77_long_try("sub", lengths[index], sub + lengths[index]);
        }
    }
    q77_home();
    q77_long_name(q77_on("\\Q77\\SUB\\"), 256);
    q77_long_try("subfull", 256, sub + 256);
    q77_long_name(q77_on("\\"), 256);
    q77_long_try("root", 256, 3 + 256);
    q77_took("longsub", since);
}

/* ---- full ------------------------------------------------------------------ */

/*
 * A new file grown by SetEndOfFile until @p keep bytes of the disk are left,
 * in steps; by 32 KB writes where SetEndOfFile cannot grow it. The free space
 * is read once the file is there, as its entry may have taken a cluster.
 */
static BOOL q77_grow(const char *label, const char *path, DWORD keep)
{
    HANDLE file;
    DWORD size = 0;
    DWORD steps = 0;
    DWORD error = Q77_SENTINEL;
    DWORD count;
    DWORD written;
    DWORD final;
    DWORD cluster;
    DWORD target;
    BOOL done = TRUE;

    q77_arm();
    file = CreateFileA(path, Q77_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        error = GetLastError();
        probe_start("grow");
        probe_str("c", label);
        probe_u32("made", 0);
        q77_err_as("err", error);
        probe_end();
        return FALSE;
    }
    target = q77_free_bytes(&cluster);
    target = target > keep ? target - keep : 0;
    while (size < target && done) {
        size = size + Q77_STEP < target ? size + Q77_STEP : target;
        SetFilePointer(file, (LONG) size, NULL, FILE_BEGIN);
        q77_arm();
        done = SetEndOfFile(file);
        error = GetLastError();
        steps++;
    }
    if (!done) {
        size = SetFilePointer(file, 0, NULL, FILE_END);
        while (size != 0xFFFFFFFFUL && size < target) {
            count = target - size < Q77_PART ? target - size : Q77_PART;
            written = 0;
            if (!WriteFile(file, q77_data, count, &written, NULL) || written != count) {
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
    q77_err_as("err", error);
    probe_u32("reached", final == target);
    probe_u32("steps", steps);
    probe_end();
    return final == target;
}

/* One write of @p count bytes at the end of a file; the file's size after. */
static void q77_append(const char *label, const char *path, DWORD count)
{
    HANDLE file;
    DWORD written = 0xFFFF;
    DWORD error = Q77_SENTINEL;
    DWORD size = 0xFFFFFFFFUL;
    BOOL done = FALSE;

    file = CreateFileA(path, Q77_RW, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        SetFilePointer(file, 0, NULL, FILE_END);
        q77_arm();
        done = WriteFile(file, q77_data, count, &written, NULL);
        error = GetLastError();
        size = GetFileSize(file, NULL);
        CloseHandle(file);
    }
    probe_start("w1");
    probe_str("c", label);
    probe_u32("open", file != INVALID_HANDLE_VALUE);
    probe_u32("ok", done != 0);
    probe_u32("n", written);
    q77_err_as("err", error);
    probe_s32("size", (long) size);
    probe_end();
}

/* 40 KB through WriteFile into a new file, with 36 KB left. */
static void q77_write_big(void)
{
    HANDLE file;
    DWORD written = 0xFFFF;
    DWORD error;
    DWORD size;
    BOOL done;

    q77_arm();
    file = CreateFileA(q77_d(0, "FILL2.DAT"), Q77_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                       NULL);
    q77_answer("mk_fill2", (long) (file != INVALID_HANDLE_VALUE));
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    q77_arm();
    done = WriteFile(file, q77_data, Q77_CHUNK, &written, NULL);
    error = GetLastError();
    size = GetFileSize(file, NULL);
    CloseHandle(file);
    probe_start("wbig");
    probe_u32("ok", done != 0);
    probe_u32("n", written);
    q77_err_as("err", error);
    probe_s32("size", (long) size);
    probe_end();
    q77_free("after_wbig");
    q77_arm();
    q77_answer("del_fill2", (long) DeleteFileA(q77_d(0, "FILL2.DAT")));
}

/* The same through _lwrite. */
static void q77_lwrite_big(void)
{
    HFILE old;
    UINT count;
    DWORD error;
    LONG end;

    q77_arm();
    old = _lcreat(q77_d(0, "FILL3.DAT"), 0);
    q77_answer("mk_fill3", (long) (old != HFILE_ERROR));
    if (old == HFILE_ERROR) {
        return;
    }
    q77_arm();
    count = _lwrite(old, (LPCSTR) q77_data, (UINT) Q77_CHUNK);
    error = GetLastError();
    end = _llseek(old, 0, 2);
    _lclose(old);
    probe_start("lbig");
    probe_s32("r", (long) (int) count);
    q77_err_as("err", error);
    probe_s32("end", (long) end);
    probe_end();
    q77_free("after_lbig");
    q77_arm();
    q77_answer("del_fill3", (long) DeleteFileA(q77_d(0, "FILL3.DAT")));
}

/* 32 KB written, then 40 KB from the start: 8 KB past the end with 4 KB left. */
static void q77_write_over(void)
{
    HANDLE file;
    DWORD written = 0xFFFF;
    DWORD error;
    DWORD size;
    DWORD position;
    BOOL done;

    q77_arm();
    file = CreateFileA(q77_d(0, "FILL4.DAT"), Q77_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                       NULL);
    q77_answer("mk_fill4", (long) (file != INVALID_HANDLE_VALUE));
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    q77_arm();
    done = WriteFile(file, q77_data, Q77_PART, &written, NULL);
    error = GetLastError();
    probe_start("wpart");
    probe_u32("ok", done != 0);
    probe_u32("n", written);
    q77_err_as("err", error);
    probe_end();
    SetFilePointer(file, 0, NULL, FILE_BEGIN);
    written = 0xFFFF;
    q77_arm();
    done = WriteFile(file, q77_data, Q77_CHUNK, &written, NULL);
    error = GetLastError();
    position = SetFilePointer(file, 0, NULL, FILE_CURRENT);
    size = GetFileSize(file, NULL);
    CloseHandle(file);
    probe_start("wover");
    probe_u32("ok", done != 0);
    probe_u32("n", written);
    q77_err_as("err", error);
    probe_s32("size", (long) size);
    probe_s32("pos", (long) position);
    probe_end();
    q77_free("after_wover");
    q77_arm();
    q77_answer("del_fill4", (long) DeleteFileA(q77_d(0, "FILL4.DAT")));
}

/* A file made empty with CREATE_NEW where the disk has no cluster left. */
static BOOL q77_full_make(const char *label, const char *path)
{
    BOOL made;
    DWORD error;

    q77_arm();
    made = q77_create(path);
    error = GetLastError();
    probe_start("fmk");
    probe_str("c", label);
    probe_u32("ok", made != 0);
    q77_err_as("err", error);
    probe_end();
    return made;
}

static void q77_full(void)
{
    DWORD since = GetTickCount();
    DWORD cluster;
    DWORD free_bytes;
    DWORD slots;
    DWORD made = 0;
    DWORD index;

    probe_phase("full");
    if (q77_late("full")) {
        return;
    }
    for (index = 0; index < Q77_CHUNK; index++) {
        q77_data[index] = (BYTE) ('a' + index % 26);
    }
    free_bytes = q77_free_bytes(&cluster);
    probe_start("fullm");
    probe_u32("free", free_bytes);
    probe_u32("cluster", cluster);
    probe_end();
    if (cluster == 0 || free_bytes > Q77_FILL_MAX || free_bytes < Q77_FILL_MIN) {
        probe_start("fullskip");
        probe_u32("big", free_bytes > Q77_FILL_MAX);
        probe_end();
        return;
    }
    /* A directory whose first cluster holds ".", ".." and 8.3 names to the last slot. */
    q77_arm();
    q77_answer("md_full", (long) CreateDirectoryA(q77_d(0, "FULL"), NULL));
    slots = cluster / 32 - 2;
    if (slots <= 62) {
        for (index = 1; index <= slots; index++) {
            q77_numbered("FULL\\F", index, ".X");
            if (q77_create(q77_d(0, q77_name))) {
                made++;
            }
        }
    }
    probe_start("fdir");
    probe_u32("slots", slots);
    probe_u32("made", made);
    probe_end();
    /* And one that has every slot of its first cluster but two free. */
    q77_arm();
    q77_answer("md_roomy", (long) CreateDirectoryA(q77_d(0, "ROOMY"), NULL));
    q77_free("full_dir");

    q77_grow("fill1", q77_d(0, "FILL1.DAT"), Q77_LEFT);
    q77_free("left36");
    q77_write_big();
    q77_lwrite_big();
    q77_write_over();

    /* The rest of the disk, to its last cluster. */
    q77_grow("fill5", q77_d(0, "FILL5.DAT"), 0);
    q77_free("zero");
    q77_numbered("FULL\\F", slots + 1, ".X");
    q77_full_make("in_full_dir", q77_d(0, q77_name));
    q77_arm();
    q77_answer("md_in_full_dir", (long) CreateDirectoryA(q77_d(0, "FULL\\DNEW"), NULL));
    if (q77_full_make("room", q77_d(0, "ROOMY\\ROOM.X"))) {
        q77_append("room", q77_d(0, "ROOMY\\ROOM.X"), 1);
    }
    q77_arm();
    q77_answer("md_room", (long) CreateDirectoryA(q77_d(0, "ROOMY\\D"), NULL));
    q77_append("fill5", q77_d(0, "FILL5.DAT"), 1);
    q77_free("full_end");

    DeleteFileA(q77_d(0, "FILL1.DAT"));
    DeleteFileA(q77_d(0, "FILL5.DAT"));
    lstrcpyA(q77_text, q77_d(0, "ROOMY"));
    q77_wipe(q77_text, 0);
    lstrcpyA(q77_text, q77_d(0, "FULL"));
    q77_wipe(q77_text, 0);
    q77_free("emptied");
    q77_took("full", since);
}

/* ---- Q77MED ---------------------------------------------------------------- */

static LRESULT CALLBACK q77_media_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    PAINTSTRUCT paint;
    char title[32];
    HDC dc;

    if (message == WM_PAINT) {
        dc = BeginPaint(window, &paint);
        probe_zero(title, sizeof(title));
        GetWindowTextA(window, title, sizeof(title));
        TextOutA(dc, 24, 24, title, lstrlenA(title));
        EndPaint(window, &paint);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q77_pump(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

/* The disc's label in q77_name, its blanks at the end dropped; the call's
 * error in @p error_out. */
static BOOL q77_label(DWORD *error_out)
{
    BOOL done;

    probe_zero(q77_name, sizeof(q77_name));
    q77_arm();
    done = GetVolumeInformationA(q77_cdrom("\\"), q77_name, sizeof(q77_name), NULL, NULL, NULL,
                                 NULL, 0);
    *error_out = GetLastError();
    q77_trim(q77_name, sizeof(q77_name));
    return done;
}

/*
 * Retitles the window and polls the label every 250 ms, 15 s at most, until
 * it reads @p want, or, for NULL, until the lookup fails: the drive is empty.
 */
static BOOL q77_wait(HWND window, const char *step, const char *title, const char *want)
{
    DWORD start;
    DWORD error = Q77_SENTINEL;
    DWORD first_error = Q77_SENTINEL;
    DWORD polls = 0;
    BOOL done;
    BOOL first_done = FALSE;
    BOOL seen = FALSE;

    SetWindowTextA(window, title);
    InvalidateRect(window, NULL, TRUE);
    UpdateWindow(window);
    q77_pump();
    q77_step = step;
    start = GetTickCount();
    for (;;) {
        done = q77_label(&error);
        if (polls == 0) {
            first_done = done;
            first_error = error;
        }
        polls++;
        if (want != NULL ? (done && lstrcmpiA(q77_name, want) == 0) : !done) {
            seen = TRUE;
            break;
        }
        if (GetTickCount() - start >= Q77_MEDIA_WAIT_MS) {
            break;
        }
        q77_pump();
        Sleep(Q77_POLL_MS);
    }
    probe_start("wait");
    probe_str("s", step);
    probe_u32("seen", seen);
    probe_u32("r0", first_done != 0);
    q77_err_as("err0", first_error);
    probe_u32("r", done != 0);
    q77_err_as("err", error);
    probe_end();
    start = GetTickCount() - start;
    probe_start("waitm");
    probe_str("s", step);
    probe_u32("polls", polls);
    probe_u32("ms", start);
    probe_end();
    return seen;
}

static void q77_disc(const char *step)
{
    DWORD serial = 0xEEEE;
    DWORD longest = 0xEEEE;
    DWORD flags = 0xEEEE;
    DWORD error;
    BOOL done;

    probe_zero(q77_name, sizeof(q77_name));
    probe_zero(q77_fs, sizeof(q77_fs));
    q77_step = step;
    q77_arm();
    done = GetVolumeInformationA(q77_cdrom("\\"), q77_name, sizeof(q77_name), &serial, &longest,
                                 &flags, q77_fs, sizeof(q77_fs));
    error = GetLastError();
    q77_trim(q77_name, sizeof(q77_name));
    q77_fs[sizeof(q77_fs) - 1] = '\0';
    probe_start("disc");
    probe_str("s", step);
    probe_u32("r", done != 0);
    q77_err_as("err", error);
    probe_str("label", q77_name[0] != '\0' ? q77_name : "-");
    probe_str("fs", q77_fs[0] != '\0' ? q77_fs : "-");
    probe_u32("max", longest);
    probe_hex("flags", flags);
    probe_end();
    /* The disc's serial is its maker's. */
    probe_start("discm");
    probe_str("s", step);
    probe_hex("serial", serial);
    probe_end();
    q77_free_line(step, q77_cdrom("\\"));
}

/* @p count bytes read at the handle's position, as text with '_' for a
 * blank, so that none ends a line. */
static void q77_read(const char *step, HANDLE file, DWORD count)
{
    DWORD got = 0xFFFF;
    DWORD error;
    DWORD index;
    BOOL done;

    probe_zero(q77_name, sizeof(q77_name));
    q77_step = step;
    q77_arm();
    done = ReadFile(file, q77_name, count < 24 ? count : 24, &got, NULL);
    error = GetLastError();
    q77_name[24] = '\0';
    for (index = 0; index < 24; index++) {
        if (q77_name[index] == ' ') {
            q77_name[index] = '_';
        }
    }
    probe_start("read");
    probe_str("s", step);
    probe_u32("ok", done != 0);
    probe_u32("n", got);
    q77_err_as("err", error);
    probe_str("b", q77_name[0] != '\0' ? q77_name : "-");
    probe_end();
}

static void q77_size(const char *step, HANDLE file)
{
    DWORD size;
    DWORD error;

    q77_step = step;
    q77_arm();
    size = GetFileSize(file, NULL);
    error = GetLastError();
    probe_start("size");
    probe_str("s", step);
    probe_s32("r", (long) size);
    q77_err_as("err", error);
    probe_end();
}

static void q77_seek_to(const char *step, HANDLE file, DWORD method)
{
    DWORD position;
    DWORD error;

    q77_step = step;
    q77_arm();
    position = SetFilePointer(file, 0, NULL, method);
    error = GetLastError();
    probe_start("seek");
    probe_str("s", step);
    probe_s32("r", (long) position);
    q77_err_as("err", error);
    probe_end();
}

/* The kept search, run on to its end, then closed. */
static void q77_kept_search(HANDLE find)
{
    WIN32_FIND_DATAA found;
    DWORD index;
    DWORD error;
    BOOL more = TRUE;

    q77_step = "knext";
    for (index = 0; index < 8 && more; index++) {
        probe_zero(&found, sizeof(found));
        q77_arm();
        more = FindNextFileA(find, &found);
        error = GetLastError();
        probe_start("knext");
        probe_u32("i", index);
        probe_u32("ok", more != 0);
        q77_err_as("err", error);
        probe_str("n", more && found.cFileName[0] != '\0' ? found.cFileName : "-");
        probe_end();
    }
    q77_step = "kclose_find";
    q77_arm();
    q77_answer("kclose_find", (long) FindClose(find));
}

/* Every entry of the disc's DIR, in the order returned (16 at most). */
static void q77_listing(const char *step)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD error;
    DWORD count = 0;

    probe_zero(&found, sizeof(found));
    q77_step = "listing";
    q77_arm();
    find = FindFirstFileA(q77_cdrom("\\DIR\\*.*"), &found);
    error = GetLastError();
    if (find != INVALID_HANDLE_VALUE) {
        do {
            probe_start("nent");
            probe_str("s", step);
            probe_u32("i", count);
            probe_str("n", found.cFileName[0] != '\0' ? found.cFileName : "-");
            probe_hex("a", found.dwFileAttributes);
            probe_u32("sz", found.nFileSizeLow);
            probe_end();
            count++;
            probe_zero(&found, sizeof(found));
            q77_arm();
        } while (count < 16 && FindNextFileA(find, &found));
        error = GetLastError();
        FindClose(find);
    }
    probe_start("nlst");
    probe_str("s", step);
    probe_u32("n", count);
    q77_err_as("err", error);
    probe_end();
}

static void q77_media(void)
{
    WNDCLASSA kind;
    WIN32_FIND_DATAA found;
    HINSTANCE instance = GetModuleHandleA(NULL);
    HWND window;
    HANDLE file = INVALID_HANDLE_VALUE;
    HANDLE find = INVALID_HANDLE_VALUE;
    HANDLE watch;
    DWORD error;
    BOOL swapped;
    Q77Unregister unregister;

    probe_phase("media");
    q77_seek();
    probe_start("cd");
    probe_u32("present", q77_cd != 0);
    probe_end();
    if (q77_cd == 0) {
        return;
    }
    probe_zero(&kind, sizeof(kind));
    kind.lpfnWndProc = q77_media_proc;
    kind.hInstance = instance;
    kind.hCursor = LoadCursorA(NULL, IDC_ARROW);
    kind.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    kind.lpszClassName = Q77_CLASS;
    RegisterClassA(&kind);
    /* Topmost, so that it shows on a screendump whatever else is in front. */
    window = CreateWindowExA(WS_EX_TOPMOST, Q77_CLASS, "Q77 INSERT",
                             WS_OVERLAPPED | WS_CAPTION | WS_VISIBLE, 140, 160, 360, 120, NULL,
                             NULL, instance, NULL);
    probe_start("win");
    probe_u32("ok", window != NULL);
    probe_end();
    if (window != NULL) {
        UpdateWindow(window);
        q77_pump();
        /* A handle kept across the change may make Windows ask for its disc. */
        watch = q77_watch_start();
        if (q77_wait(window, "insert", "Q77 INSERT", "W95TCD1")) {
            q77_disc("cd1");
            q77_step = "kopen";
            q77_arm();
            file = CreateFileA(q77_cdrom("\\MEDIA.TXT"), GENERIC_READ, FILE_SHARE_READ, NULL,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
            q77_answer("kopen", (long) (file != INVALID_HANDLE_VALUE));
            probe_zero(&found, sizeof(found));
            q77_step = "kfind";
            q77_arm();
            find = FindFirstFileA(q77_cdrom("\\DIR\\*.*"), &found);
            error = GetLastError();
            probe_start("kfind");
            probe_u32("ok", find != INVALID_HANDLE_VALUE);
            q77_err_as("err", error);
            probe_str("n", find != INVALID_HANDLE_VALUE && found.cFileName[0] != '\0'
                               ? found.cFileName
                               : "-");
            probe_end();
            if (file != INVALID_HANDLE_VALUE) {
                q77_read("cd1", file, 4);
                q77_size("cd1", file);
            }
        }
        swapped = q77_wait(window, "swap", "Q77 SWAP", "W95TCD2");
        if (swapped && file != INVALID_HANDLE_VALUE) {
            q77_read("kept", file, 4);
            q77_size("kept", file);
            q77_seek_to("kept_begin", file, FILE_BEGIN);
            q77_read("kept0", file, 8);
            q77_seek_to("kept_end", file, FILE_END);
        }
        if (swapped && find != INVALID_HANDLE_VALUE) {
            q77_kept_search(find);
            find = INVALID_HANDLE_VALUE;
        }
        if (swapped && file != INVALID_HANDLE_VALUE) {
            q77_step = "kclose_file";
            q77_arm();
            q77_answer("kclose_file", (long) CloseHandle(file));
            file = INVALID_HANDLE_VALUE;
        }
        /* Kept handles nothing above used go quietly. */
        if (find != INVALID_HANDLE_VALUE) {
            FindClose(find);
        }
        if (file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
        }
        if (swapped) {
            q77_disc("cd2");
            q77_step = "nopen";
            q77_arm();
            file = CreateFileA(q77_cdrom("\\MEDIA.TXT"), GENERIC_READ, FILE_SHARE_READ, NULL,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
            q77_answer("nopen", (long) (file != INVALID_HANDLE_VALUE));
            if (file != INVALID_HANDLE_VALUE) {
                q77_read("new", file, 24);
                q77_size("new", file);
                CloseHandle(file);
            }
            q77_listing("cd2");
        }
        if (q77_wait(window, "eject", "Q77 EJECT", NULL)) {
            Q77_CALL("eattr", GetFileAttributesA(q77_cdrom("\\MEDIA.TXT")));
            q77_cd_open("eopen", q77_cdrom("\\MEDIA.TXT"), GENERIC_READ, FILE_SHARE_READ,
                        OPEN_EXISTING);
            q77_cd_find("efind", q77_cdrom("\\*.*"));
        }
        q77_watch_end(watch);
        DestroyWindow(window);
        q77_pump();
    }
    unregister = (Q77Unregister) GetProcAddress(GetModuleHandleA("USER32.DLL"), "UnregisterClassA");
    if (unregister != NULL) {
        unregister(Q77_CLASS, instance);
    }
}

/* ---- the entry -------------------------------------------------------------- */

static void q77_work(void)
{
    BOOL made;
    DWORD error;

    CreateDirectoryA(Q77_TMP, NULL);
    q77_wipe(Q77_CWORK, 0);
    q77_arm();
    made = CreateDirectoryA(Q77_CWORK, NULL);
    error = GetLastError();
    probe_start("work");
    probe_str("w", "c");
    probe_u32("made", made != 0);
    q77_err_as("err", error);
    probe_end();
    if (q77_letter == 0) {
        return;
    }
    lstrcpyA(q77_text, q77_on("\\Q77"));
    made = GetFileAttributesA(q77_text) != 0xFFFFFFFFUL;
    probe_start("pre");
    probe_u32("q77", made);
    probe_end();
    q77_wipe(q77_text, 0);
    q77_arm();
    made = CreateDirectoryA(q77_text, NULL);
    error = GetLastError();
    probe_start("work");
    probe_str("w", "d");
    probe_u32("made", made != 0);
    q77_err_as("err", error);
    probe_end();
    CreateDirectoryA(q77_on("\\Q77\\SUB"), NULL);
}

static void q77_cleanup(void)
{
    BOOL gone;

    probe_phase("cleanup");
    q77_home();
    q77_wipe(Q77_CWORK, 0);
    RemoveDirectoryA(Q77_TMP);
    gone = GetFileAttributesA(Q77_CWORK) == 0xFFFFFFFFUL;
    probe_start("cleanup");
    probe_str("w", "c");
    probe_u32("gone", gone);
    probe_end();
    if (q77_letter == 0) {
        return;
    }
    /* Nothing on the disk may be a current directory while it goes. */
    SetCurrentDirectoryA(q77_on("\\"));
    q77_home();
    lstrcpyA(q77_text, q77_on("\\Q77"));
    q77_wipe(q77_text, 0);
    gone = GetFileAttributesA(q77_text) == 0xFFFFFFFFUL;
    probe_start("cleanup");
    probe_str("w", "d");
    probe_u32("gone", gone);
    probe_end();
    q77_free("end");
    q77_root_count("end");
}

void w95t_entry(void)
{
    char depth[8];
    DWORD length;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    if (probe_has_argument(Q77_KID)) {
        q77_kid();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q77_DEPTH, depth, sizeof(depth)) != 0) {
        /* Started again without its word: never run the probe twice. */
        ExitProcess(Q77_KID_CODE | 0xEF);
    }
    SetEnvironmentVariableA(Q77_DEPTH, "1");
    q77_start = GetTickCount();
    q77_original[0] = '\0';
    length = GetCurrentDirectoryA(MAX_PATH, q77_original);
    if (length == 0 || length >= MAX_PATH) {
        lstrcpyA(q77_original, "C:\\W95T");
    }
    if (probe_has_argument(Q77_MEDIA)) {
        probe_begin(Q77_MEDIA_ID);
        q77_media();
        length = GetTickCount() - q77_start;
        probe_start("timem");
        probe_u32("ms", length);
        probe_end();
        probe_finish();
    }
    probe_begin(Q77_ID);
    q77_share_open();
    q77_volume();
    q77_work();
    if (q77_letter != 0) {
        q77_volinfo();
    }
    q77_nomedia();
    if (q77_letter != 0) {
        q77_percwd();
        q77_xdrive();
        q77_longsub();
        q77_full();
    }
    q77_cleanup();
    length = GetTickCount() - q77_start;
    probe_start("timem");
    probe_u32("ms", length);
    probe_end();
    probe_finish();
}
