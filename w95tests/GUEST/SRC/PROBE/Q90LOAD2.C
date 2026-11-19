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
 * Loading, mappings and command lines II: what Q73LOAD, Q74MAP and Q79SHEX
 * left open.
 *
 * A console program with no window. Each entry works only inside a directory
 * of its own under C:\W95T\TMP (Q90L, Q90M, Q90S, Q90R), which it empties and
 * makes first and removes last, and in C:\, C:\WINDOWS and C:\WINDOWS\SYSTEM,
 * where it leaves nothing behind. Every call is made with the last error set
 * to a sentinel, and "err=keep" says the call left it alone. Paths inside the
 * work directory are printed with it written "@", this program's own
 * directory "$". Five entries share this program:
 *
 *   Q90LOAD2 (no word): eighteen imported DLLs in one start (Q90FAN); an
 *     import named with a path, the import table of a copy of Q90ONE rewritten
 *     ("S\Q90D.DLL", "C:\Q90.DLL", ".\Q90D.DLL", "..\Q90.DLL"), each copy it
 *     was given removed until none is left; an import found nowhere, for a
 *     start, WinExec and LoadLibraryA, and one only another process has
 *     loaded; LoadLibraryA from a DllMain, of a DLL beside it, in the current
 *     directory and by its path, and from a DllMain run by a start;
 *     GetModuleHandleA by paths that are not the module's own;
 *   Q90MAPS (/maps): a view written by a child that is ended by
 *     TerminateProcess, by a fault and by ExitProcess; which pages go back at
 *     the unmap (touched, written, untouched, and written through another
 *     open); what a mapping holds of a file whose handle shared less than
 *     read and write; how long a file a mapping wrote stays open, polled
 *     alone while its writer lives and after it ends;
 *   Q90CMDL (/cmdline): the longest command line CreateProcessA and WinExec
 *     hand a program whole, bisected;
 *   Q90SHEX (/shell), in the tail: ShellExecuteA's longest parameters,
 *     bisected; no parameters, a bare name in WINDOWS, SYSTEM and by PATH,
 *     a directory that is a file or on no drive, and names that are no path;
 *   Q90RISK (/risky), in the tail: an import found nowhere with the error
 *     mode's critical boxes allowed, each box read and closed by a watchdog.
 *
 * A child prints nothing. This program with /q90len, or started while the
 * environment's Q90ROLE is "L", is the reporter: it writes its command line's
 * length, the length and byte sum of the line from /q90len on, its tail, its
 * module and its directory into the shared block Q90SHARE and ends. With
 * /q90try N it makes one CreateProcessA, WinExec or ShellExecuteA call for
 * the parent and writes the answer there, so that a call that faults ends
 * only it (N holds
 * the call in its top four bits, the sequence number in the next twelve and
 * the line's length in the low sixteen). With
 * /q90mapkid N it maps a file for the mappings' cases. Any process started
 * without a role while one of these runs ends at once (Q90DEPTH), so a
 * command line that loses its words cannot start the probe again.
 */

#include "PROBE.H"

#define Q90_ID "Q90LOAD2"
#define Q90_MAPS_ID "Q90MAPS"
#define Q90_CMDL_ID "Q90CMDL"
#define Q90_SHEX_ID "Q90SHEX"
#define Q90_RISK_ID "Q90RISK"
#define Q90_MAPS "/maps"
#define Q90_CMDLINE "/cmdline"
#define Q90_SHELL "/shell"
#define Q90_RISKY "/risky"
#define Q90_LEN "/q90len"
#define Q90_TRY "/q90try"
#define Q90_MAPKID "/q90mapkid"
#define Q90_TMP "C:\\W95T\\TMP"
#define Q90_LOAD_WORK "C:\\W95T\\TMP\\Q90L"
#define Q90_MAPS_WORK "C:\\W95T\\TMP\\Q90M"
#define Q90_SHEX_WORK "C:\\W95T\\TMP\\Q90S"
#define Q90_RISK_WORK "C:\\W95T\\TMP\\Q90R"
#define Q90_SHARE_NAME "Q90SHARE"
#define Q90_DEPTH "Q90DEPTH"
#define Q90_ROLE "Q90ROLE"
#define Q90_NEST "Q90NEST"
#define Q90_READY "Q90READY"
#define Q90_GO "Q90GO"
#define Q90_SENTINEL 0xDEADUL
#define Q90_CODE 0x90000000UL
#define Q90_WAIT_MS 8000
#define Q90_REPORT_MS 4000
#define Q90_LATE_MS 34000
#define Q90_TEXT 640
#define Q90_LINE_CAP 65600
#define Q90_LONGEST 65535
#define Q90_IMAGE_CAP 0x10000
#define Q90_FAN_DLLS 18
#define Q90_EVENTS 64
#define Q90_RW (GENERIC_READ | GENERIC_WRITE)
#define Q90_SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE)
#define Q90_PAGE 4096
#define Q90_LEAKS 5
#define Q90_BOXES 8
#define Q90_SEEN 32
#define Q90_STATICS 4
#define Q90_STATIC_TEXT 160
/* The watchdog's own end, 40 s of 250 ms rounds. */
#define Q90_WATCH_ROUNDS 160
#define Q90_LINGER_MS 3000
#define Q90_WATCH_MS 6000

/* The calls whose longest command line is looked for. */
#define Q90_API_CP 0
#define Q90_API_WX 1
#define Q90_API_SX 2

/* The 1994 headers predate the message; Windows 95's buttons take it. */
#ifndef BM_CLICK
#define BM_CLICK 0x00F5
#endif

typedef HINSTANCE(WINAPI *Q90ShellExecute)(HWND window, LPCSTR verb, LPCSTR file,
                                           LPCSTR parameters, LPCSTR directory, int show);

/*
 * What a child or a DLL leaves for the probe; Q90DLL.C, Q90FAN.C and Q90ONE.C
 * have the same block. The reporter writes the length of its line from
 * /q90len on into answer and that part's byte sum into sum; a /q90try child
 * writes its call's answer and last error into nest_answer and nest_error.
 */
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
    BYTE order[Q90_EVENTS];
    char tail[16];
    char path[MAX_PATH];
    char directory[MAX_PATH];
    char command[600];
} Q90Share;

/* A place a copy of a DLL goes: inside the work directory, or a full path. */
typedef struct Q90Place
{
    const char *label;
    const char *path;
} Q90Place;

/* One call with a long command line, and what its program was handed. */
typedef struct Q90Try
{
    DWORD answer;
    DWORD error;
    DWORD called;
    DWORD ran;
    DWORD got;
    DWORD whole;
    DWORD code;
} Q90Try;

/* One dialog box the watchdog saw. */
typedef struct Q90Box
{
    char title[32];
    char texts[Q90_STATICS][Q90_STATIC_TEXT];
    char buttons[48];
    DWORD statics;
    DWORD whose;
    DWORD round;
    DWORD during;
} Q90Box;

typedef struct Q90Buttons
{
    HWND first;
    HWND ok;
} Q90Buttons;

static const char *q90_id = Q90_ID;
static const char *q90_work = Q90_LOAD_WORK;
static DWORD q90_started;
static Q90Share *q90_share;
static HANDLE q90_share_mapping;
static Q90ShellExecute q90_execute;
static char q90_self[MAX_PATH];
static char q90_bin[MAX_PATH];
static char q90_twin[MAX_PATH];
static char q90_system[MAX_PATH];
static char q90_windows[MAX_PATH];
static char q90_paths[4][MAX_PATH];
static char q90_text[Q90_TEXT];
static char q90_raw[Q90_TEXT];
static char q90_line[Q90_LINE_CAP];
static BYTE q90_image[Q90_IMAGE_CAP];
static BYTE q90_data[Q90_PAGE];
static char q90_environment[MAX_PATH * 2];
static char q90_saved_path[1024];
static char q90_field[4];
static DWORD q90_seq;
static DWORD q90_last_error;
static volatile BYTE q90_touch;
/* The fault child writes through it. */
static volatile DWORD *q90_nowhere;

static DWORD q90_leak_freed[Q90_LEAKS];
static DWORD q90_leak_error[Q90_LEAKS];
static const char *const q90_leak_names[Q90_LEAKS] = {"F1", "F2", "F3", "F4", "F5"};

static HWND q90_seen[Q90_SEEN];
static DWORD q90_seen_count;
static Q90Box q90_boxes[Q90_BOXES];
static HWND q90_box_windows[Q90_BOXES];
static volatile DWORD q90_box_count;
static volatile LONG q90_watch_stop;
static volatile DWORD q90_case_index;
static const char *q90_case_labels[24];

/* ---- helpers --------------------------------------------------------------- */

static const char *q90_at(DWORD slot, const char *name)
{
    lstrcpyA(q90_paths[slot], q90_work);
    lstrcatA(q90_paths[slot], "\\");
    lstrcatA(q90_paths[slot], name);
    return q90_paths[slot];
}

/* @p name beside this program. */
static const char *q90_in_bin(DWORD slot, const char *name)
{
    lstrcpyA(q90_paths[slot], q90_bin);
    lstrcatA(q90_paths[slot], "\\");
    lstrcatA(q90_paths[slot], name);
    return q90_paths[slot];
}

/* @p name in the directory @p directory. */
static const char *q90_in(DWORD slot, const char *directory, const char *name)
{
    lstrcpyA(q90_paths[slot], directory);
    lstrcatA(q90_paths[slot], "\\");
    lstrcatA(q90_paths[slot], name);
    return q90_paths[slot];
}

static void q90_arm(void)
{
    SetLastError(Q90_SENTINEL);
}

static void q90_err_as(const char *key, DWORD error)
{
    if (error == Q90_SENTINEL) {
        probe_str(key, "keep");
    } else {
        probe_u32(key, error);
    }
}

static void q90_answer(const char *label, long result)
{
    DWORD error = GetLastError();

    probe_start("ans");
    probe_str("f", label);
    probe_s32("r", result);
    q90_err_as("err", error);
    probe_end();
}

static int q90_late(const char *what)
{
    if (GetTickCount() - q90_started < Q90_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static char q90_upper(char value)
{
    return value >= 'a' && value <= 'z' ? (char) (value - 'a' + 'A') : value;
}

/* How many characters of @p text spell @p prefix, in any case; 0 if not all. */
static DWORD q90_starts(const char *text, const char *prefix)
{
    DWORD index = 0;

    if (prefix == NULL || prefix[0] == '\0') {
        return 0;
    }
    while (prefix[index] != '\0') {
        if (q90_upper(text[index]) != q90_upper(prefix[index])) {
            return 0;
        }
        index++;
    }
    return index;
}

/* @p from into q90_text, the work directory written "@" and this program's directory "$". */
static DWORD q90_subst(const char *from)
{
    DWORD used = 0;
    DWORD index = 0;
    DWORD matched;

    while (from[index] != '\0' && used + 1 < Q90_TEXT) {
        matched = q90_starts(from + index, q90_work);
        if (matched != 0) {
            q90_text[used++] = '@';
            index += matched;
            continue;
        }
        matched = q90_starts(from + index, q90_bin);
        if (matched != 0) {
            q90_text[used++] = '$';
            index += matched;
            continue;
        }
        q90_text[used++] = from[index++];
    }
    q90_text[used] = '\0';
    return used;
}

/* The CRC-32 of zlib, bit by bit. */
static DWORD q90_crc(const char *data, DWORD size)
{
    DWORD crc = 0xFFFFFFFFUL;
    DWORD index;
    int bit;

    for (index = 0; index < size; index++) {
        crc ^= (BYTE) data[index];
        for (bit = 0; bit < 8; bit++) {
            crc = (crc & 1) != 0 ? (crc >> 1) ^ 0xEDB88320UL : crc >> 1;
        }
    }
    return crc ^ 0xFFFFFFFFUL;
}

/* A text in up to two 24-character fields from field @p first on, with their keys. */
static void q90_fields(const char *text, DWORD length, DWORD first)
{
    static const char *const keys[8] = {"t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7"};
    char piece[25];
    DWORD field;
    DWORD at;

    for (field = first; field < first + 2 && field < 8; field++) {
        if (field != 0 && field * 24 >= length) {
            break;
        }
        for (at = 0; at < 24 && field * 24 + at < length; at++) {
            piece[at] = text[field * 24 + at];
        }
        piece[at] = '\0';
        probe_str(keys[field], at != 0 ? piece : "-");
    }
}

/*
 * A path or text on lines of its own, substituted: its length and CRC, then
 * up to 192 characters, 48 a line.
 */
static void q90_text_lines(const char *tag, const char *label, const char *text)
{
    DWORD length = q90_subst(text);
    DWORD first;

    probe_start(tag);
    probe_str("c", label);
    probe_u32("len", length);
    probe_hex("crc", q90_crc(q90_text, length));
    probe_end();
    for (first = 0; first < 8 && first * 24 < length; first += 2) {
        probe_start(tag);
        probe_str("c", label);
        probe_u32("at", first * 24);
        q90_fields(q90_text, length, first);
        probe_end();
    }
}

static const char *q90_hex(BYTE value)
{
    static const char table[] = "0123456789ABCDEF";

    q90_field[0] = table[value >> 4];
    q90_field[1] = table[value & 0xF];
    q90_field[2] = '\0';
    return q90_field;
}

static void q90_remove(const char *path)
{
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(path);
}

/* Empties and removes a directory, four levels down at most. */
static void q90_wipe(const char *directory, DWORD depth)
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
                q90_wipe(child, depth + 1);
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

/* A file of @p count bytes in the work directory: "ABC..." in the first page, "abc..." after. */
static void q90_make(const char *name, DWORD count)
{
    HANDLE file;
    DWORD index;
    DWORD done = 0;
    DWORD written;

    SetFileAttributesA(q90_at(3, name), FILE_ATTRIBUTE_NORMAL);
    file = CreateFileA(q90_at(3, name), Q90_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                       NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    while (done < count) {
        DWORD chunk = count - done < sizeof(q90_data) ? count - done : sizeof(q90_data);

        for (index = 0; index < chunk; index++) {
            q90_data[index] = (BYTE) ((done + index < Q90_PAGE ? 'A' : 'a') + (done + index) % 26);
        }
        written = 0;
        if (!WriteFile(file, q90_data, chunk, &written, NULL) || written == 0) {
            break;
        }
        done += written;
    }
    CloseHandle(file);
}

static HANDLE q90_open(const char *name, DWORD access)
{
    return CreateFileA(q90_at(3, name), access, Q90_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
}

static void q90_write_at(HANDLE file, DWORD offset, BYTE value)
{
    DWORD written = 0;

    SetFilePointer(file, (LONG) offset, NULL, FILE_BEGIN);
    WriteFile(file, &value, 1, &written, NULL);
}

/* One byte of a work file through a handle of its own, "none" past its end. */
static void q90_file_byte(const char *label, const char *name, DWORD offset)
{
    HANDLE file = q90_open(name, GENERIC_READ);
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
    probe_str("b", got == 1 ? q90_hex(value) : "none");
    probe_s32("size", (long) size);
    probe_end();
}

/* A byte of a view, or "bad" when it cannot be read. */
static void q90_view_byte(const char *label, const BYTE *view, DWORD offset)
{
    int readable = view != NULL && !IsBadReadPtr(view + offset, 1);
    BYTE value = readable ? view[offset] : 0;

    probe_start("vb");
    probe_str("c", label);
    probe_str("b", readable ? q90_hex(value) : "bad");
    probe_end();
}

/* ---- the shared block and children --------------------------------------------- */

static void q90_share_open(void)
{
    q90_share_mapping =
        CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, Q90_SHARE_NAME);
    if (q90_share_mapping != NULL) {
        q90_share = (Q90Share *) MapViewOfFile(q90_share_mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
}

static void q90_share_clear(void)
{
    if (q90_share != NULL) {
        probe_zero(q90_share, sizeof(*q90_share));
    }
}

/* Waits up to @p limit ms for a child to say it has written the shared block. */
static DWORD q90_share_wait(DWORD limit)
{
    DWORD waited = 0;

    while (q90_share != NULL && q90_share->done == 0 && waited < limit) {
        Sleep(20);
        waited += 20;
    }
    return q90_share != NULL ? q90_share->done : 0;
}

/* Starts @p command and fills @p process; the last error is left in q90_last_error. */
static BOOL q90_run(const char *application, const char *command, const char *directory,
                    const void *environment, PROCESS_INFORMATION *process)
{
    STARTUPINFOA startup;
    BOOL started;

    probe_zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    probe_zero(process, sizeof(*process));
    if (command != q90_line) {
        lstrcpyA(q90_line, command);
    }
    q90_arm();
    started = CreateProcessA(application, q90_line, NULL, NULL, FALSE, 0, (LPVOID) environment,
                             directory, &startup, process);
    q90_last_error = GetLastError();
    return started;
}

/* Waits for a started child, ends it if it lingers, and closes its handles. */
static DWORD q90_reap(PROCESS_INFORMATION *process)
{
    DWORD code = 0xFFFFFFFF;

    if (WaitForSingleObject(process->hProcess, Q90_WAIT_MS) != WAIT_OBJECT_0) {
        TerminateProcess(process->hProcess, 0xDEAD);
        WaitForSingleObject(process->hProcess, Q90_WAIT_MS);
    }
    GetExitCodeProcess(process->hProcess, &code);
    CloseHandle(process->hThread);
    CloseHandle(process->hProcess);
    return code;
}

/* This program again with @p word and the number @p value; the exit code, 0 if it never ran. */
static DWORD q90_self_child(const char *word, DWORD value, HANDLE *process_out)
{
    PROCESS_INFORMATION process;
    char arguments[40];
    DWORD length;

    lstrcpyA(arguments, word);
    lstrcatA(arguments, " ");
    length = (DWORD) lstrlenA(arguments);
    probe_format_hex(arguments, length, value);
    if (!probe_spawn_self(arguments, &process)) {
        return 0;
    }
    if (process_out != NULL) {
        CloseHandle(process.hThread);
        *process_out = process.hProcess;
        return 1;
    }
    return q90_reap(&process);
}

/* The child's whole environment: PATH=@\PATH, and @p nest as Q90NEST when there is one. */
static void q90_environment_make(const char *nest)
{
    DWORD used;

    lstrcpyA(q90_environment, "PATH=");
    lstrcatA(q90_environment, q90_work);
    lstrcatA(q90_environment, "\\PATH");
    used = (DWORD) lstrlenA(q90_environment) + 1;
    if (nest != NULL) {
        lstrcpyA(q90_environment + used, Q90_NEST "=");
        lstrcatA(q90_environment + used, nest);
        used += (DWORD) lstrlenA(q90_environment + used) + 1;
    }
    q90_environment[used] = '\0';
}

/* ---- patched copies ---------------------------------------------------------- */

/* The file at @p from, into q90_image; its size, or 0. */
static DWORD q90_read_image(const char *from)
{
    HANDLE file = CreateFileA(from, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD size;
    DWORD got = 0;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    size = GetFileSize(file, NULL);
    if (size == 0xFFFFFFFF || size > Q90_IMAGE_CAP ||
        !ReadFile(file, q90_image, size, &got, NULL) || got != size) {
        size = 0;
    }
    CloseHandle(file);
    return size;
}

/* Where @p name is in the image as a whole string, in any case; @p count says how often. */
static DWORD q90_find_name(DWORD size, const char *name, DWORD *count)
{
    DWORD length = (DWORD) lstrlenA(name);
    DWORD where = 0;
    DWORD at;
    DWORD index;

    *count = 0;
    for (at = 0; at + length < size; at++) {
        for (index = 0; index < length; index++) {
            if (q90_upper((char) q90_image[at + index]) != q90_upper(name[index])) {
                break;
            }
        }
        if (index == length && q90_image[at + length] == 0) {
            (*count)++;
            where = at;
        }
    }
    return where;
}

/*
 * @p from copied to @p to, the import name @p old written @p replacement, no
 * longer, in its place: the loader reads it up to its terminator. 1 when made.
 */
static int q90_patch(const char *from, const char *to, const char *old, const char *replacement)
{
    DWORD size = q90_read_image(from);
    DWORD length = (DWORD) lstrlenA(old);
    DWORD wanted = (DWORD) lstrlenA(replacement);
    DWORD count = 0;
    DWORD written = 0;
    DWORD index;
    DWORD at;
    HANDLE file;

    if (size == 0 || wanted > length) {
        return 0;
    }
    at = q90_find_name(size, old, &count);
    if (count != 1) {
        return 0;
    }
    for (index = 0; index < length; index++) {
        q90_image[at + index] = (BYTE) (index < wanted ? replacement[index] : 0);
    }
    q90_remove(to);
    file = CreateFileA(to, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    WriteFile(file, q90_image, size, &written, NULL);
    CloseHandle(file);
    return written == size;
}

static const char *q90_place_path(DWORD slot, const Q90Place *place)
{
    if (place->path[0] != '\0' && place->path[1] == ':') {
        lstrcpyA(q90_paths[slot], place->path);
        return q90_paths[slot];
    }
    return q90_at(slot, place->path);
}

/* Which place @p path names, or @p count for none. */
static DWORD q90_which(const char *path, const Q90Place *places, DWORD count)
{
    DWORD place;

    for (place = 0; place < count; place++) {
        if (lstrcmpiA(path, q90_place_path(2, &places[place])) == 0) {
            return place;
        }
    }
    return count;
}

/* ---- the children ---------------------------------------------------------- */

/* The reporter: what its command line is, from /q90len on too. */
static void q90_reporter(void)
{
    const char *command = GetCommandLineA();
    const char *word = NULL;
    DWORD sum = 0;
    DWORD part = 0;
    DWORD length;
    DWORD start;
    DWORD index;

    q90_share_open();
    if (q90_share == NULL || command == NULL) {
        ExitProcess(Q90_CODE | 0xEF);
    }
    for (length = 0; command[length] != '\0'; length++) {
        if (word == NULL && q90_starts(command + length, Q90_LEN) != 0) {
            word = command + length;
        }
    }
    for (index = 0; word != NULL && word[index] != '\0'; index++) {
        sum += (BYTE) word[index];
        part++;
    }
    q90_share->seq = probe_argument_hex(Q90_LEN);
    q90_share->length = length;
    q90_share->answer = part;
    q90_share->sum = sum;
    start = length > 8 ? length - 8 : 0;
    for (index = 0; start + index < length; index++) {
        q90_share->tail[index] = command[start + index];
    }
    q90_share->tail[index] = '\0';
    for (index = 0; index + 1 < sizeof(q90_share->command) && command[index] != '\0'; index++) {
        q90_share->command[index] = command[index];
    }
    q90_share->command[index] = '\0';
    GetModuleFileNameA(NULL, q90_share->path, MAX_PATH);
    GetCurrentDirectoryA(MAX_PATH, q90_share->directory);
    /* Last, so that the probe never reads a block half written. */
    *(volatile DWORD *) &q90_share->done = 1;
    ExitProcess(Q90_CODE | 0x1E);
}

/* The five ways to a file a mapping wrote, for the leak phase, in @\LEAK. */
static void q90_leak_scenarios(void)
{
    HANDLE file;
    HANDLE mapping;
    HANDLE second;
    BYTE *view;
    BYTE *other;
    BYTE *third;
    DWORD made = 0;

    /* F1: two views of one mapping. */
    q90_make("LEAK\\F1.DAT", 8192);
    file = q90_open("LEAK\\F1.DAT", Q90_RW);
    mapping = file != INVALID_HANDLE_VALUE
                  ? CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL)
                  : NULL;
    view = mapping != NULL ? (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    other = mapping != NULL ? (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    if (view != NULL && other != NULL) {
        q90_touch = view[0];
        view[100] = 'Q';
        q90_share->tail[0] = (char) other[100];
        made |= 1;
    }
    if (other != NULL) {
        UnmapViewOfFile(other);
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

    /* F2: a second mapping of the same handle. */
    q90_make("LEAK\\F2.DAT", 8192);
    file = q90_open("LEAK\\F2.DAT", Q90_RW);
    mapping = file != INVALID_HANDLE_VALUE
                  ? CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL)
                  : NULL;
    view = mapping != NULL ? (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    if (view != NULL) {
        q90_touch = view[0];
        view[100] = 'Q';
        second = CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL);
        third = second != NULL ? (BYTE *) MapViewOfFile(second, FILE_MAP_WRITE, 0, 0, 0) : NULL;
        if (third != NULL) {
            q90_share->tail[1] = (char) third[100];
            view[200] = 'W';
            q90_share->tail[2] = (char) third[200];
            UnmapViewOfFile(third);
            made |= 2;
        }
        if (second != NULL) {
            CloseHandle(second);
        }
        UnmapViewOfFile(view);
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }

    /* F3: WriteFile through the handle while its view is mapped. */
    q90_make("LEAK\\F3.DAT", 8192);
    file = q90_open("LEAK\\F3.DAT", Q90_RW);
    mapping = file != INVALID_HANDLE_VALUE
                  ? CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL)
                  : NULL;
    view = mapping != NULL ? (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    if (view != NULL) {
        q90_touch = view[0];
        q90_write_at(file, 1, 'Z');
        q90_write_at(file, Q90_PAGE + 1, 'Y');
        q90_share->tail[3] = (char) view[1];
        q90_share->tail[4] = (char) view[Q90_PAGE + 1];
        view[100] = 'Q';
        UnmapViewOfFile(view);
        made |= 4;
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }

    /* F4: Q74MAP's fill2.dat, step for step (Q74MAP.C:271-328). */
    q90_make("LEAK\\F4.DAT", 8192);
    file = q90_open("LEAK\\F4.DAT", Q90_RW);
    mapping = file != INVALID_HANDLE_VALUE
                  ? CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL)
                  : NULL;
    view = mapping != NULL ? (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    if (view != NULL) {
        q90_touch = view[0];
        q90_write_at(file, 1, 'Z');
        q90_write_at(file, Q90_PAGE + 1, 'Y');
        q90_touch = view[1];
        q90_touch = view[Q90_PAGE + 1];
        other = (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0);
        view[100] = 'Q';
        if (other != NULL) {
            q90_share->tail[5] = (char) other[100];
            UnmapViewOfFile(other);
        }
        second = CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL);
        third = second != NULL ? (BYTE *) MapViewOfFile(second, FILE_MAP_WRITE, 0, 0, 0) : NULL;
        if (third != NULL) {
            q90_share->tail[6] = (char) third[100];
            view[200] = 'W';
            q90_share->tail[7] = (char) third[200];
            UnmapViewOfFile(third);
            made |= 8;
        }
        if (second != NULL) {
            CloseHandle(second);
        }
        UnmapViewOfFile(view);
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }

    /* F5: one view written, unmapped and closed (Q74MAP's unf.dat, which went). */
    q90_make("LEAK\\F5.DAT", 8192);
    file = q90_open("LEAK\\F5.DAT", Q90_RW);
    mapping = file != INVALID_HANDLE_VALUE
                  ? CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL)
                  : NULL;
    view = mapping != NULL ? (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    if (view != NULL) {
        view[10] = 'U';
        UnmapViewOfFile(view);
        made |= 16;
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    q90_share->answer = made;
    q90_share->done = 1;
}

/*
 * A view of KIDn.DAT written on both its pages ('T', 'F' or 'E' at 10 and
 * 4106), then: 1 waits to be ended by TerminateProcess, 2 faults, 3 calls
 * ExitProcess; 4 runs the leak's scenarios and waits to be told to go.
 */
static void q90_map_child(DWORD role)
{
    HANDLE ready = CreateEventA(NULL, TRUE, FALSE, Q90_READY);
    HANDLE go = CreateEventA(NULL, TRUE, FALSE, Q90_GO);
    HANDLE file;
    HANDLE mapping = NULL;
    BYTE *view = NULL;
    char name[16];

    q90_work = Q90_MAPS_WORK;
    q90_share_open();
    if (role == 4) {
        if (q90_share != NULL) {
            q90_leak_scenarios();
        }
        if (ready != NULL) {
            SetEvent(ready);
        }
        if (go != NULL) {
            WaitForSingleObject(go, 20000);
        }
        ExitProcess(Q90_CODE | 0x94);
    }
    if (role < 1 || role > 3) {
        ExitProcess(Q90_CODE | 0xEE);
    }
    lstrcpyA(name, "KIDx.DAT");
    name[3] = (char) ('0' + role);
    file = q90_open(name, Q90_RW);
    if (file != INVALID_HANDLE_VALUE) {
        mapping = CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL);
    }
    if (mapping != NULL) {
        view = (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0);
    }
    /* T, F or E: none is the file's own byte at 10 ('K') or at 4106 ('y'). */
    if (view != NULL) {
        view[10] = (BYTE) "-TFE"[role];
        view[Q90_PAGE + 10] = (BYTE) "-TFE"[role];
    }
    if (ready != NULL) {
        SetEvent(ready);
    }
    if (role == 1 && go != NULL) {
        WaitForSingleObject(go, 20000);
    }
    if (role == 2) {
        *q90_nowhere = 0x90;
    }
    ExitProcess(Q90_CODE | (view != NULL ? 0x90 + role : 0xEC));
}

/* ---- Q90LOAD2: eighteen DLLs in one start -------------------------------------- */

/* The DLLs' events in the shared block: attaches and detaches, two hex digits each. */
static void q90_order_lines(const char *label)
{
    char attach[Q90_EVENTS * 2 + 1];
    char detach[Q90_EVENTS * 2 + 1];
    DWORD attaches = 0;
    DWORD detaches = 0;
    DWORD count = q90_share->count < Q90_EVENTS ? q90_share->count : Q90_EVENTS;
    DWORD index;

    for (index = 0; index < count; index++) {
        BYTE event = q90_share->order[index];
        const char *digits = q90_hex((BYTE) (event & 0x7F));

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
    probe_start("orda");
    probe_str("c", label);
    probe_u32("n", attaches);
    q90_fields(attach, attaches * 2, 0);
    probe_end();
    probe_start("ordd");
    probe_str("c", label);
    probe_u32("n", detaches);
    q90_fields(detach, detaches * 2, 0);
    probe_end();
}

static void q90_dll_name(char *name, DWORD number)
{
    lstrcpyA(name, "Q90D00.DLL");
    name[4] = (char) ('0' + number / 10);
    name[5] = (char) ('0' + number % 10);
}

/* Q90FAN and its eighteen DLLs into @\FAN; how many DLLs were copied. */
static DWORD q90_fan_copy(void)
{
    char name[16];
    char from[MAX_PATH];
    DWORD number;
    DWORD copied = 0;

    for (number = 1; number <= Q90_FAN_DLLS; number++) {
        q90_dll_name(name, number);
        lstrcpyA(from, q90_in_bin(0, name));
        if (CopyFileA(from, q90_in(1, q90_at(2, "FAN"), name), FALSE)) {
            copied++;
        }
    }
    return copied;
}

static void q90_fan_run(const char *label, const char *nest)
{
    PROCESS_INFORMATION process;
    char program[MAX_PATH];
    DWORD code;
    BOOL started;

    lstrcpyA(program, q90_at(0, "FAN\\Q90FAN.EXE"));
    q90_share_clear();
    q90_environment_make(nest);
    lstrcpyA(q90_line, "\"");
    lstrcatA(q90_line, program);
    lstrcatA(q90_line, "\"");
    started = q90_run(program, q90_line, q90_at(1, "FAN"), q90_environment, &process);
    code = started ? q90_reap(&process) : 0;
    probe_start("fan");
    probe_str("c", label);
    probe_u32("r", started);
    q90_err_as("err", q90_last_error);
    probe_hex("code", code);
    probe_u32("done", q90_share->done);
    probe_u32("loaded", q90_share->loaded);
    probe_u32("distinct", q90_share->distinct);
    probe_end();
    q90_order_lines(label);
    if (q90_share->done != 0) {
        q90_text_lines("path", label, q90_share->path);
    }
}

static void q90_fan(void)
{
    BOOL program;
    DWORD dlls;

    probe_phase("fan");
    CreateDirectoryA(q90_at(0, "FAN"), NULL);
    program = CopyFileA(q90_in_bin(0, "Q90FAN.EXE"), q90_at(1, "FAN\\Q90FAN.EXE"), FALSE);
    dlls = q90_fan_copy();
    probe_start("fanset");
    probe_u32("exe", program);
    probe_u32("dlls", dlls);
    probe_end();
    if (program && dlls == Q90_FAN_DLLS) {
        q90_fan_run("fan18", NULL);
    }
}

/* ---- Q90LOAD2: a path in the import table ------------------------------------- */

static const Q90Place q90_sub_places[] = {
    {"app_s", "APP\\S\\Q90D.DLL"}, {"cwd_s", "CWD\\IN\\S\\Q90D.DLL"},
    {"path_s", "PATH\\S\\Q90D.DLL"}, {"app", "APP\\Q90D.DLL"},
    {"cwd", "CWD\\IN\\Q90D.DLL"}, {"path", "PATH\\Q90D.DLL"},
};
static const Q90Place q90_abs_places[] = {
    {"root", "C:\\Q90.DLL"},
    {"app", "APP\\Q90.DLL"},
    {"cwd", "CWD\\IN\\Q90.DLL"},
    {"path", "PATH\\Q90.DLL"},
};
static const Q90Place q90_dot_places[] = {
    {"cwd", "CWD\\IN\\Q90D.DLL"},
    {"app", "APP\\Q90D.DLL"},
    {"path", "PATH\\Q90D.DLL"},
};
static const Q90Place q90_up_places[] = {
    {"up_cwd", "CWD\\Q90.DLL"},
    {"up_app", "Q90.DLL"},
    {"app", "APP\\Q90.DLL"},
    {"cwd", "CWD\\IN\\Q90.DLL"},
};

/* Starts @\APP\ONE.EXE, Q90ONE with its import named @p import, until no copy is left. */
static void q90_path_case(const char *label, const char *import, const Q90Place *places,
                          DWORD count)
{
    PROCESS_INFORMATION process;
    char program[MAX_PATH];
    char source[MAX_PATH];
    DWORD round;
    DWORD place;
    DWORD made = 0;
    DWORD code;
    int patched;

    if (q90_late(label)) {
        return;
    }
    lstrcpyA(program, q90_at(0, "APP\\ONE.EXE"));
    patched = q90_patch(q90_in_bin(1, "Q90ONE.EXE"), program, "Q90D01.DLL", import);
    lstrcpyA(source, q90_in_bin(1, "Q90D01.DLL"));
    for (place = 0; place < count; place++) {
        if (CopyFileA(source, q90_place_path(2, &places[place]), FALSE)) {
            made |= 1UL << place;
        }
    }
    probe_start("pimp");
    probe_str("c", label);
    probe_u32("patched", (DWORD) patched);
    probe_hex("made", made);
    probe_end();
    for (round = 1; patched && round <= count + 1; round++) {
        q90_share_clear();
        lstrcpyA(q90_line, "\"");
        lstrcatA(q90_line, program);
        lstrcatA(q90_line, "\"");
        if (!q90_run(program, q90_line, q90_at(1, "CWD\\IN"), q90_environment, &process)) {
            probe_start("pfound");
            probe_str("c", label);
            probe_u32("n", round);
            probe_u32("r", 0);
            q90_err_as("err", q90_last_error);
            probe_end();
            break;
        }
        code = q90_reap(&process);
        place = q90_share->done != 0 ? q90_which(q90_share->path, places, count) : count;
        probe_start("pfound");
        probe_str("c", label);
        probe_u32("n", round);
        probe_u32("r", 1);
        q90_err_as("err", q90_last_error);
        probe_str("at", q90_share->done == 0 ? "none"
                                             : (place < count ? places[place].label : "other"));
        probe_hex("code", code);
        probe_end();
        if (q90_share->done != 0 && place == count) {
            q90_text_lines("path", label, q90_share->path);
        }
        if (q90_share->done == 0 || place == count) {
            break;
        }
        q90_remove(q90_place_path(2, &places[place]));
    }
    for (place = 0; place < count; place++) {
        q90_remove(q90_place_path(2, &places[place]));
    }
    q90_remove(program);
}

static void q90_path_imports(void)
{
    probe_phase("pathimp");
    CreateDirectoryA(q90_at(0, "APP"), NULL);
    CreateDirectoryA(q90_at(0, "APP\\S"), NULL);
    CreateDirectoryA(q90_at(0, "CWD"), NULL);
    CreateDirectoryA(q90_at(0, "CWD\\IN"), NULL);
    CreateDirectoryA(q90_at(0, "CWD\\IN\\S"), NULL);
    CreateDirectoryA(q90_at(0, "PATH"), NULL);
    CreateDirectoryA(q90_at(0, "PATH\\S"), NULL);
    q90_environment_make(NULL);
    q90_path_case("sub", "S\\Q90D.DLL", q90_sub_places, 6);
    q90_path_case("abs", "C:\\Q90.DLL", q90_abs_places, 4);
    q90_path_case("dot", ".\\Q90D.DLL", q90_dot_places, 3);
    q90_path_case("up", "..\\Q90.DLL", q90_up_places, 4);
    q90_remove("C:\\Q90.DLL");
}

/* ---- Q90LOAD2: an import found nowhere --------------------------------------------- */

static void q90_start_line(const char *label, const char *program)
{
    PROCESS_INFORMATION process;
    DWORD code = 0;
    BOOL started;

    q90_share_clear();
    lstrcpyA(q90_line, "\"");
    lstrcatA(q90_line, program);
    lstrcatA(q90_line, "\"");
    started = q90_run(program, q90_line, q90_at(1, "CWD\\IN"), q90_environment, &process);
    if (started) {
        code = q90_reap(&process);
    }
    probe_start("start");
    probe_str("c", label);
    probe_u32("r", started);
    q90_err_as("err", q90_last_error);
    probe_hex("code", code);
    probe_u32("done", q90_share->done);
    probe_end();
    if (q90_share->done != 0) {
        q90_text_lines("path", label, q90_share->path);
    }
}

static void q90_winexec_line(const char *label, const char *program)
{
    UINT answer;
    DWORD error;

    q90_share_clear();
    q90_arm();
    answer = WinExec(program, SW_HIDE);
    error = GetLastError();
    if (answer > 31) {
        q90_share_wait(Q90_REPORT_MS);
    }
    probe_start("wx");
    probe_str("c", label);
    probe_u32("above31", answer > 31);
    if (answer <= 31) {
        probe_u32("r", answer);
    }
    q90_err_as("err", error);
    probe_u32("done", q90_share->done);
    probe_end();
}

static void q90_nowhere_phase(void)
{
    HMODULE module;
    HMODULE held;
    DWORD error;
    int made;

    probe_phase("nowhere");
    if (q90_late("nowhere")) {
        return;
    }
    q90_environment_make(NULL);
    made = q90_patch(q90_in_bin(1, "Q90ONE.EXE"), q90_at(0, "APP\\NONE.EXE"), "Q90D01.DLL",
                     "Q90NO.DLL");
    probe_start("made");
    probe_str("c", "none_exe");
    probe_u32("r", (DWORD) made);
    probe_end();
    if (made) {
        q90_start_line("none_cp", q90_at(0, "APP\\NONE.EXE"));
        q90_winexec_line("none_wx", q90_at(0, "APP\\NONE.EXE"));
    }
    made = q90_patch(q90_in_bin(1, "Q90D19.DLL"), q90_at(0, "APP\\Q90KX.DLL"), "KERNEL32.DLL",
                     "Q90NOWHE.DLL");
    probe_start("made");
    probe_str("c", "none_dll");
    probe_u32("r", (DWORD) made);
    probe_end();
    if (made) {
        q90_arm();
        module = LoadLibraryA(q90_at(0, "APP\\Q90KX.DLL"));
        error = GetLastError();
        probe_start("ll");
        probe_str("c", "none_dll");
        probe_u32("r", module != NULL);
        q90_err_as("err", error);
        probe_set("held", GetModuleHandleA("Q90KX"));
        probe_end();
        if (module != NULL) {
            FreeLibrary(module);
        }
    }

    /* A DLL only this process has loaded, from a directory no search of the child's holds. */
    CreateDirectoryA(q90_at(0, "A"), NULL);
    CopyFileA(q90_in_bin(1, "Q90D01.DLL"), q90_at(0, "A\\Q90D01.DLL"), FALSE);
    CopyFileA(q90_in_bin(1, "Q90ONE.EXE"), q90_at(2, "APP\\ONE.EXE"), FALSE);
    q90_arm();
    held = LoadLibraryA(q90_at(0, "A\\Q90D01.DLL"));
    error = GetLastError();
    probe_start("ll");
    probe_str("c", "elsewhere_mine");
    probe_u32("r", held != NULL);
    q90_err_as("err", error);
    probe_end();
    q90_start_line("elsewhere", q90_at(2, "APP\\ONE.EXE"));
    if (held != NULL) {
        FreeLibrary(held);
    }
    q90_remove(q90_at(0, "APP\\ONE.EXE"));
    q90_remove(q90_at(0, "APP\\NONE.EXE"));
    q90_remove(q90_at(0, "APP\\Q90KX.DLL"));
    q90_remove(q90_at(0, "A\\Q90D01.DLL"));
}

/* ---- Q90LOAD2: LoadLibraryA from a DllMain ------------------------------------------ */

static void q90_nest_lines(const char *label)
{
    probe_start("nest");
    probe_str("c", label);
    probe_u32("ran", q90_share->nest_done);
    probe_u32("r", q90_share->nest_answer);
    q90_err_as("err", q90_share->nest_done != 0 ? q90_share->nest_error : Q90_SENTINEL);
    probe_u32("len", q90_share->nest_length);
    probe_end();
    if (q90_share->nest_answer != 0) {
        q90_text_lines("path", label, q90_share->directory);
    }
}

/* Q90D05 from @\N, its DllMain told to load @p name. */
static void q90_nest_case(const char *label, const char *name)
{
    HMODULE module;
    HMODULE nst;
    HMODULE d19;
    DWORD error;
    BOOL freed;
    char value[MAX_PATH + 8];

    lstrcpyA(value, "05:");
    lstrcatA(value, name);
    SetEnvironmentVariableA(Q90_NEST, value);
    q90_share_clear();
    q90_arm();
    module = LoadLibraryA(q90_at(0, "N\\Q90D05.DLL"));
    error = GetLastError();
    nst = GetModuleHandleA("Q90NST");
    d19 = GetModuleHandleA("Q90D19");
    probe_start("nll");
    probe_str("c", label);
    probe_u32("r", module != NULL);
    q90_err_as("err", error);
    /* The copy is Q90D19's bytes: which name does the module answer to? */
    probe_set("nst", nst);
    probe_set("d19", d19);
    probe_end();
    q90_nest_lines(label);
    freed = module != NULL ? FreeLibrary(module) : FALSE;
    nst = GetModuleHandleA("Q90NST");
    d19 = GetModuleHandleA("Q90D05");
    probe_start("nfree");
    probe_str("c", label);
    probe_u32("r", freed);
    probe_set("nst", nst);
    probe_set("d05", d19);
    probe_end();
    q90_order_lines(label);
    SetEnvironmentVariableA(Q90_NEST, NULL);
}

static void q90_nest(void)
{
    char directory[MAX_PATH];
    char value[MAX_PATH + 8];

    probe_phase("nest");
    if (q90_late("nest")) {
        return;
    }
    CreateDirectoryA(q90_at(0, "N"), NULL);
    CopyFileA(q90_in_bin(1, "Q90D05.DLL"), q90_at(0, "N\\Q90D05.DLL"), FALSE);
    CopyFileA(q90_in_bin(1, "Q90D19.DLL"), q90_at(0, "N\\Q90NST.DLL"), FALSE);
    q90_nest_case("beside", "Q90NST.DLL");
    directory[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, directory);
    CopyFileA(q90_in_bin(1, "Q90D19.DLL"), q90_at(0, "CWD\\IN\\Q90NST.DLL"), FALSE);
    SetCurrentDirectoryA(q90_at(0, "CWD\\IN"));
    q90_nest_case("cwd", "Q90NST.DLL");
    SetCurrentDirectoryA(directory);
    q90_remove(q90_at(0, "CWD\\IN\\Q90NST.DLL"));
    q90_nest_case("full", q90_at(1, "N\\Q90NST.DLL"));

    /* A static DLL's DllMain loads one while its program starts. */
    if (GetFileAttributesA(q90_at(0, "FAN\\Q90FAN.EXE")) != 0xFFFFFFFF) {
        lstrcpyA(value, "03:");
        lstrcatA(value, q90_at(1, "N\\Q90NST.DLL"));
        q90_fan_run("start", value);
        q90_nest_lines("start");
    }
}

/* ---- Q90LOAD2: GetModuleHandleA by a path ----------------------------------------- */

static void q90_handle_line(const char *label, const char *name, HMODULE expected)
{
    HMODULE found;
    DWORD error;

    q90_arm();
    found = GetModuleHandleA(name);
    error = GetLastError();
    probe_start("gmh");
    probe_str("c", label);
    probe_str("r", found == NULL ? "null" : (found == expected ? "same" : "other"));
    q90_err_as("err", error);
    probe_end();
}

static void q90_lower(char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        if (text[index] >= 'A' && text[index] <= 'Z') {
            text[index] = (char) (text[index] - 'A' + 'a');
        }
    }
}

static void q90_handles(void)
{
    char name[MAX_PATH];
    HMODULE module;
    HMODULE kernel = GetModuleHandleA("KERNEL32");
    HMODULE self = GetModuleHandleA(NULL);
    DWORD error;

    probe_phase("handles");
    if (q90_late("handles")) {
        return;
    }
    CreateDirectoryA(q90_at(0, "H"), NULL);
    CreateDirectoryA(q90_at(0, "H\\A"), NULL);
    CreateDirectoryA(q90_at(0, "H\\B"), NULL);
    CopyFileA(q90_in_bin(1, "Q90D07.DLL"), q90_at(0, "H\\A\\Q90D07.DLL"), FALSE);
    CopyFileA(q90_in_bin(1, "Q90D07.DLL"), q90_at(0, "H\\B\\Q90D07.DLL"), FALSE);
    q90_arm();
    module = LoadLibraryA(q90_at(0, "H\\A\\Q90D07.DLL"));
    error = GetLastError();
    probe_start("hll");
    probe_u32("r", module != NULL);
    q90_err_as("err", error);
    probe_end();
    q90_handle_line("own", q90_at(0, "H\\A\\Q90D07.DLL"), module);
    lstrcpyA(name, q90_at(0, "H\\A\\Q90D07.DLL"));
    q90_lower(name);
    q90_handle_line("own_lower", name, module);
    q90_handle_line("other_dir", q90_at(0, "H\\B\\Q90D07.DLL"), module);
    q90_handle_line("no_file", q90_at(0, "H\\C\\Q90D07.DLL"), module);
    q90_handle_line("root", "C:\\Q90D07.DLL", module);
    q90_handle_line("bare", "Q90D07", module);
    q90_handle_line("bare_dll", "Q90D07.DLL", module);
    lstrcpyA(name, q90_at(0, "H\\A\\Q90D07.DLL"));
    name[0] = 'X';
    q90_handle_line("drive_x", name, module);
    lstrcpyA(name, q90_at(0, "H\\A\\Q90D07.DLL"));
    {
        DWORD index;

        for (index = 0; name[index] != '\0'; index++) {
            if (name[index] == '\\') {
                name[index] = '/';
            }
        }
    }
    q90_handle_line("slashes", name, module);
    q90_handle_line("k32_sys", q90_in(2, q90_system, "KERNEL32.DLL"), kernel);
    q90_handle_line("k32_win", q90_in(2, q90_windows, "KERNEL32.DLL"), kernel);
    q90_handle_line("k32_root", "C:\\KERNEL32.DLL", kernel);
    q90_handle_line("k32_bin", q90_in_bin(2, "KERNEL32.DLL"), kernel);
    q90_handle_line("self_full", q90_self, self);
    q90_handle_line("self_root", "C:\\Q90LOAD2.EXE", self);
    q90_handle_line("self_bare", "Q90LOAD2", self);
    name[0] = '\0';
    GetModuleFileNameA(kernel, name, MAX_PATH);
    q90_text_lines("path", "k32", name);
    if (module != NULL) {
        FreeLibrary(module);
    }
    q90_handle_line("own_freed", q90_at(0, "H\\A\\Q90D07.DLL"), module);
}

static void q90_loading(void)
{
    q90_fan();
    q90_path_imports();
    q90_nowhere_phase();
    q90_nest();
    q90_handles();
}

/* ---- Q90MAPS: a written view at a process's end -------------------------------- */

static void q90_ended_case(const char *label, DWORD role)
{
    HANDLE ready = CreateEventA(NULL, TRUE, FALSE, Q90_READY);
    HANDLE process = NULL;
    char name[16];
    char tag[16];
    DWORD code = 0xFFFFFFFF;
    DWORD waited = WAIT_TIMEOUT;
    DWORD ended = 2;
    DWORD error = Q90_SENTINEL;
    DWORD started;

    if (ready != NULL) {
        ResetEvent(ready);
    }
    lstrcpyA(name, "KIDx.DAT");
    name[3] = (char) ('0' + role);
    q90_make(name, 8192);
    started = q90_self_child(Q90_MAPKID, role, &process);
    if (started && ready != NULL) {
        waited = WaitForSingleObject(ready, 5000);
    }
    if (started && role == 1) {
        q90_arm();
        ended = (DWORD) TerminateProcess(process, 0x90DEAD);
        error = GetLastError();
    }
    if (started) {
        if (WaitForSingleObject(process, Q90_WAIT_MS) != WAIT_OBJECT_0) {
            TerminateProcess(process, 0xDEAD);
            WaitForSingleObject(process, Q90_WAIT_MS);
        }
        GetExitCodeProcess(process, &code);
        CloseHandle(process);
    }
    probe_start("kid");
    probe_str("c", label);
    probe_u32("r", started);
    probe_u32("ready", waited == WAIT_OBJECT_0);
    if (role == 1) {
        probe_u32("term", ended);
        q90_err_as("err", error);
    }
    probe_hex("code", code);
    probe_end();
    lstrcpyA(tag, label);
    lstrcatA(tag, "_p0");
    q90_file_byte(tag, name, 10);
    lstrcpyA(tag, label);
    lstrcatA(tag, "_p1");
    q90_file_byte(tag, name, Q90_PAGE + 10);
    lstrcpyA(tag, label);
    lstrcatA(tag, "_del");
    q90_arm();
    q90_answer(tag, (long) DeleteFileA(q90_at(0, name)));
    q90_remove(q90_at(0, name));
    if (ready != NULL) {
        CloseHandle(ready);
    }
}

static void q90_ended(void)
{
    probe_phase("ended");
    q90_ended_case("term", 1);
    q90_ended_case("fault", 2);
    q90_ended_case("exit", 3);
}

/* ---- Q90MAPS: which pages go back ------------------------------------------------ */

static void q90_pages(void)
{
    static const char *const views[5] = {"v_touched_own", "v_written", "v_touched_other",
                                         "v_untouched_own", "v_untouched_other"};
    static const char *const files[5] = {"f_touched_own", "f_written", "f_touched_other",
                                         "f_untouched_own", "f_untouched_other"};
    HANDLE file;
    HANDLE other;
    HANDLE mapping = NULL;
    BYTE *view = NULL;
    DWORD page;

    probe_phase("pages");
    q90_make("PAGES.DAT", 5 * Q90_PAGE);
    file = q90_open("PAGES.DAT", Q90_RW);
    other = q90_open("PAGES.DAT", Q90_RW);
    if (file != INVALID_HANDLE_VALUE) {
        mapping = CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL);
    }
    if (mapping != NULL) {
        view = (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0);
    }
    probe_start("pmap");
    probe_u32("other", other != INVALID_HANDLE_VALUE);
    probe_u32("view", view != NULL);
    probe_end();
    if (view != NULL && other != INVALID_HANDLE_VALUE) {
        /* Pages 0 and 2 read, page 1 written, pages 3 and 4 not touched. */
        q90_touch = view[0];
        q90_touch = view[2 * Q90_PAGE];
        view[Q90_PAGE + 20] = 'W';
        q90_write_at(file, 20, 'O');
        q90_write_at(other, 2 * Q90_PAGE + 20, 'P');
        q90_write_at(file, 3 * Q90_PAGE + 20, 'Q');
        q90_write_at(other, 4 * Q90_PAGE + 20, 'R');
        for (page = 0; page < 5; page++) {
            q90_view_byte(views[page], view, page * Q90_PAGE + 20);
        }
    }
    if (view != NULL) {
        UnmapViewOfFile(view);
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    if (other != INVALID_HANDLE_VALUE) {
        CloseHandle(other);
    }
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    for (page = 0; page < 5; page++) {
        q90_file_byte(files[page], "PAGES.DAT", page * Q90_PAGE + 20);
    }
    q90_remove(q90_at(0, "PAGES.DAT"));
}

/* ---- Q90MAPS: a mapping's hold on a file its handle shared less ------------------ */

static void q90_hold_try(const char *share_name, const char *state, const char *what,
                         DWORD access, DWORD share)
{
    HANDLE file;
    DWORD error;

    q90_arm();
    file = CreateFileA(q90_at(0, "HOLD.DAT"), access, share, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    probe_start("hold");
    probe_str("s", share_name);
    probe_str("st", state);
    probe_str("t", what);
    probe_u32("r", file != INVALID_HANDLE_VALUE);
    q90_err_as("err", error);
    probe_end();
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
}

static void q90_hold_tries(const char *share_name, const char *state)
{
    BOOL done;
    DWORD error;

    q90_hold_try(share_name, state, "r_shared", GENERIC_READ, Q90_SHARE_ALL);
    q90_hold_try(share_name, state, "rw_shared", Q90_RW, Q90_SHARE_ALL);
    q90_hold_try(share_name, state, "r_alone", GENERIC_READ, 0);
    q90_hold_try(share_name, state, "r_sharer", GENERIC_READ, FILE_SHARE_READ);
    q90_arm();
    done = DeleteFileA(q90_at(0, "HOLD.DAT"));
    error = GetLastError();
    probe_start("hold");
    probe_str("s", share_name);
    probe_str("st", state);
    probe_str("t", "delete");
    probe_u32("r", done);
    q90_err_as("err", error);
    probe_end();
}

static void q90_hold(void)
{
    static const DWORD shares[3] = {0, FILE_SHARE_READ, FILE_SHARE_WRITE};
    static const char *const names[3] = {"none", "read", "write"};
    HANDLE file;
    HANDLE mapping;
    BYTE *view;
    DWORD index;

    probe_phase("hold");
    for (index = 0; index < 3; index++) {
        q90_make("HOLD.DAT", 100);
        file = CreateFileA(q90_at(0, "HOLD.DAT"), Q90_RW, shares[index], NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
        mapping = file != INVALID_HANDLE_VALUE
                      ? CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL)
                      : NULL;
        view = mapping != NULL ? (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0)
                               : NULL;
        probe_start("hmap");
        probe_str("s", names[index]);
        probe_u32("open", file != INVALID_HANDLE_VALUE);
        probe_u32("map", mapping != NULL);
        probe_u32("view", view != NULL);
        probe_end();
        if (view != NULL) {
            view[10] = 'H';
        }
        if (mapping != NULL) {
            q90_hold_tries(names[index], "open");
        }
        if (file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
        }
        if (mapping != NULL) {
            q90_hold_tries(names[index], "closed");
        }
        if (view != NULL) {
            UnmapViewOfFile(view);
        }
        if (mapping != NULL) {
            CloseHandle(mapping);
        }
        q90_hold_try(names[index], "free", "r_alone", GENERIC_READ, 0);
        q90_remove(q90_at(0, "HOLD.DAT"));
    }
}

/* ---- Q90MAPS: how long a file a mapping wrote stays open ------------------------- */

static void q90_leak_poll(DWORD round)
{
    char name[16];
    HANDLE file;
    DWORD index;

    for (index = 0; index < Q90_LEAKS; index++) {
        if (q90_leak_freed[index] != 0) {
            continue;
        }
        lstrcpyA(name, "LEAK\\");
        lstrcatA(name, q90_leak_names[index]);
        lstrcatA(name, ".DAT");
        q90_arm();
        file = CreateFileA(q90_at(0, name), GENERIC_READ, 0, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
            q90_leak_freed[index] = round;
        } else if (q90_leak_error[index] == 0) {
            q90_leak_error[index] = GetLastError();
        }
    }
}

static void q90_wait_until(DWORD start, DWORD ms)
{
    while (GetTickCount() - start < ms) {
        Sleep(20);
    }
}

/*
 * The child makes the five files and closes everything; each file is opened
 * alone at 0, 250, 500, 1000 and 2000 ms while the child lives (polls 1 to 5)
 * and at 0, 500, 1000, 2000 and 4000 ms after it ends (6 to 10).
 */
static void q90_leak(void)
{
    static const DWORD alive_at[5] = {0, 250, 500, 1000, 2000};
    static const DWORD after_at[5] = {0, 500, 1000, 2000, 4000};
    HANDLE ready = CreateEventA(NULL, TRUE, FALSE, Q90_READY);
    HANDLE go = CreateEventA(NULL, TRUE, FALSE, Q90_GO);
    HANDLE process = NULL;
    char name[16];
    DWORD code = 0xFFFFFFFF;
    DWORD waited = WAIT_TIMEOUT;
    DWORD started;
    DWORD start;
    DWORD round;
    DWORD index;
    BOOL done;
    DWORD error;

    probe_phase("leak");
    if (q90_late("leak")) {
        return;
    }
    CreateDirectoryA(q90_at(0, "LEAK"), NULL);
    if (ready != NULL) {
        ResetEvent(ready);
    }
    if (go != NULL) {
        ResetEvent(go);
    }
    q90_share_clear();
    for (index = 0; index < Q90_LEAKS; index++) {
        q90_leak_freed[index] = 0;
        q90_leak_error[index] = 0;
    }
    started = q90_self_child(Q90_MAPKID, 4, &process);
    if (started && ready != NULL) {
        waited = WaitForSingleObject(ready, 10000);
    }
    start = GetTickCount();
    for (round = 0; started && waited == WAIT_OBJECT_0 && round < 5; round++) {
        q90_wait_until(start, alive_at[round]);
        q90_leak_poll(round + 1);
    }
    if (go != NULL) {
        SetEvent(go);
    }
    if (started) {
        if (WaitForSingleObject(process, Q90_WAIT_MS) != WAIT_OBJECT_0) {
            TerminateProcess(process, 0xDEAD);
            WaitForSingleObject(process, Q90_WAIT_MS);
        }
        GetExitCodeProcess(process, &code);
        CloseHandle(process);
    }
    start = GetTickCount();
    for (round = 0; started && waited == WAIT_OBJECT_0 && round < 5; round++) {
        q90_wait_until(start, after_at[round]);
        q90_leak_poll(round + 6);
    }
    probe_start("lkkid");
    probe_u32("r", started);
    probe_u32("ready", waited == WAIT_OBJECT_0);
    probe_hex("made", q90_share->answer);
    probe_hex("code", code);
    probe_end();
    probe_start("lkv");
    probe_str("f1v2", q90_hex((BYTE) q90_share->tail[0]));
    probe_str("f2m2", q90_hex((BYTE) q90_share->tail[1]));
    probe_str("f2m2w", q90_hex((BYTE) q90_share->tail[2]));
    probe_str("f3z", q90_hex((BYTE) q90_share->tail[3]));
    probe_str("f3y", q90_hex((BYTE) q90_share->tail[4]));
    probe_str("f4v2", q90_hex((BYTE) q90_share->tail[5]));
    probe_str("f4m2", q90_hex((BYTE) q90_share->tail[6]));
    probe_str("f4m2w", q90_hex((BYTE) q90_share->tail[7]));
    probe_end();
    for (index = 0; index < Q90_LEAKS; index++) {
        lstrcpyA(name, "LEAK\\");
        lstrcatA(name, q90_leak_names[index]);
        lstrcatA(name, ".DAT");
        probe_start("leak");
        probe_str("f", q90_leak_names[index]);
        probe_u32("freed", q90_leak_freed[index]);
        probe_u32("err", q90_leak_error[index]);
        probe_end();
        q90_arm();
        done = DeleteFileA(q90_at(0, name));
        error = GetLastError();
        probe_start("leakdel");
        probe_str("f", q90_leak_names[index]);
        probe_u32("r", done);
        q90_err_as("err", error);
        probe_end();
    }
    if (ready != NULL) {
        CloseHandle(ready);
    }
    if (go != NULL) {
        CloseHandle(go);
    }
}

static void q90_maps(void)
{
    q90_ended();
    q90_pages();
    q90_hold();
    q90_leak();
}

/* ---- Q90CMDL and Q90SHEX: the longest command line -------------------------------- */

static const char *const q90_api_names[3] = {"cp", "wx", "sx"};

/*
 * q90_line for @p api: the program for CreateProcessA (quoted) and WinExec,
 * none for ShellExecuteA's parameters, then /q90len, the sequence number and
 * digits up to @p length characters. The part from /q90len on is what the
 * reporter measures: its length and byte sum go to @p part and @p sum.
 */
static void q90_build(DWORD api, DWORD length, DWORD seq, DWORD *part, DWORD *sum)
{
    DWORD used = 0;
    DWORD word;
    DWORD index;

    q90_line[0] = '\0';
    if (api == Q90_API_CP) {
        lstrcpyA(q90_line, "\"");
        lstrcatA(q90_line, q90_self);
        lstrcatA(q90_line, "\" ");
    } else if (api == Q90_API_WX) {
        lstrcpyA(q90_line, q90_self);
        lstrcatA(q90_line, " ");
    }
    word = (DWORD) lstrlenA(q90_line);
    lstrcatA(q90_line, Q90_LEN " ");
    used = probe_format_hex(q90_line, (DWORD) lstrlenA(q90_line), seq);
    q90_line[used++] = ' ';
    while (used < length && used + 1 < Q90_LINE_CAP) {
        q90_line[used] = (char) ('0' + used % 10);
        used++;
    }
    q90_line[used] = '\0';
    *sum = 0;
    for (index = word; index < used; index++) {
        *sum += (BYTE) q90_line[index];
    }
    *part = used - word;
}

/* The shortest line q90_build makes for @p api. */
static DWORD q90_shortest(DWORD api)
{
    DWORD part;
    DWORD sum;

    q90_build(api, 0, 0, &part, &sum);
    return (DWORD) lstrlenA(q90_line);
}

/* The call itself, in a /q90try child; the answer and last error. */
static void q90_call(DWORD api, DWORD *answer, DWORD *error)
{
    PROCESS_INFORMATION process;
    STARTUPINFOA startup;

    q90_arm();
    if (api == Q90_API_CP) {
        probe_zero(&startup, sizeof(startup));
        startup.cb = sizeof(startup);
        *answer = (DWORD) CreateProcessA(q90_self, q90_line, NULL, NULL, FALSE, 0, NULL, NULL,
                                         &startup, &process);
        *error = GetLastError();
        if (*answer != 0) {
            q90_reap(&process);
        }
    } else if (api == Q90_API_WX) {
        *answer = WinExec(q90_line, SW_HIDE);
        *error = GetLastError();
        if (*answer > 31) {
            q90_share_wait(Q90_REPORT_MS);
        }
    } else {
        *answer = q90_execute != NULL ? (DWORD) q90_execute(NULL, "open", q90_twin, q90_line,
                                                            NULL, SW_SHOWNORMAL)
                                      : 0;
        *error = GetLastError();
        if (*answer > 32) {
            q90_share_wait(Q90_REPORT_MS);
        }
    }
}

/* A /q90try child: one call with a long line, its answer left in the shared block. */
static void q90_try_child(DWORD value)
{
    DWORD api = value >> 28;
    DWORD seq = (value >> 16) & 0xFFF;
    DWORD length = value & 0xFFFF;
    DWORD part;
    DWORD sum;
    DWORD answer = 0;
    DWORD error = 0;
    HMODULE shell;

    q90_share_open();
    if (q90_share == NULL) {
        ExitProcess(Q90_CODE | 0xEF);
    }
    if (api == Q90_API_SX) {
        shell = LoadLibraryA("SHELL32.DLL");
        q90_execute =
            shell != NULL ? (Q90ShellExecute) GetProcAddress(shell, "ShellExecuteA") : NULL;
    }
    q90_build(api, length, seq, &part, &sum);
    q90_call(api, &answer, &error);
    q90_share->nest_answer = answer;
    q90_share->nest_error = error;
    *(volatile DWORD *) &q90_share->nest_done = 1;
    ExitProcess(Q90_CODE | 0x7C);
}

static void q90_try(DWORD api, DWORD length, Q90Try *out)
{
    DWORD seq = ++q90_seq & 0xFFF;
    DWORD part;
    DWORD sum;

    probe_zero(out, sizeof(*out));
    q90_share_clear();
    q90_build(api, length, seq, &part, &sum);
    out->code = q90_self_child(Q90_TRY, (api << 28) | (seq << 16) | length, NULL);
    out->called = q90_share->nest_done;
    out->answer = q90_share->nest_answer;
    out->error = q90_share->nest_error;
    out->ran = q90_share->done != 0;
    out->got = out->ran ? q90_share->length : 0;
    out->whole = out->ran && q90_share->seq == seq && q90_share->answer == part &&
                 q90_share->sum == sum;
}

static void q90_try_line(DWORD api, DWORD length, const Q90Try *t)
{
    DWORD high = api == Q90_API_SX ? 32 : 31;

    probe_start("cl");
    probe_str("a", q90_api_names[api]);
    probe_u32("len", length);
    if (!t->called) {
        probe_str("r", "-");
        probe_hex("code", t->code);
    } else {
        if (api == Q90_API_CP) {
            probe_u32("r", t->answer);
        } else if (t->answer > high) {
            probe_str("r", "big");
        } else {
            probe_u32("r", t->answer);
        }
        q90_err_as("err", t->error);
    }
    probe_u32("ran", t->ran);
    probe_u32("got", t->got);
    probe_u32("whole", t->whole);
    if (t->ran) {
        probe_str("tail", q90_share->tail);
    }
    probe_end();
}

/* The longest line @p api hands its program whole, between @p low (whole) and @p high. */
static void q90_bisect(DWORD api, DWORD low, DWORD high)
{
    Q90Try t;
    DWORD mid;
    DWORD steps = 0;

    q90_try(api, low, &t);
    q90_try_line(api, low, &t);
    if (!t.whole) {
        probe_start("clmax");
        probe_str("a", q90_api_names[api]);
        probe_str("ok", "none");
        probe_end();
        return;
    }
    q90_try(api, high, &t);
    q90_try_line(api, high, &t);
    if (t.whole) {
        probe_start("clmax");
        probe_str("a", q90_api_names[api]);
        probe_u32("ok", high);
        probe_str("fail", "none");
        probe_end();
        return;
    }
    while (high - low > 1 && steps < 20) {
        if (q90_late(q90_api_names[api])) {
            break;
        }
        mid = low + (high - low) / 2;
        q90_try(api, mid, &t);
        q90_try_line(api, mid, &t);
        if (t.whole) {
            low = mid;
        } else {
            high = mid;
        }
        steps++;
    }
    probe_start("clmax");
    probe_str("a", q90_api_names[api]);
    probe_u32("ok", low);
    probe_u32("fail", high);
    probe_u32("steps", steps);
    probe_end();
}

static void q90_cmdline(void)
{
    probe_phase("cp");
    q90_bisect(Q90_API_CP, q90_shortest(Q90_API_CP) + 4, Q90_LONGEST);
    probe_phase("wx");
    if (!q90_late("wx")) {
        q90_bisect(Q90_API_WX, q90_shortest(Q90_API_WX) + 4, Q90_LONGEST);
    }
}

/* ---- the watchdog (Q90SHEX, Q90RISK) ------------------------------------------- */

static int q90_is_box(HWND window)
{
    char name[16];

    probe_zero(name, sizeof(name));
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpA(name, "#32770") == 0 && IsWindowVisible(window);
}

static BOOL CALLBACK q90_snapshot_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q90_is_box(window) && q90_seen_count < Q90_SEEN) {
        q90_seen[q90_seen_count++] = window;
    }
    return TRUE;
}

/* A box's texts and buttons, as it first shows them. */
static BOOL CALLBACK q90_box_child(HWND window, LPARAM parameter)
{
    Q90Box *box = (Q90Box *) parameter;
    char name[16];
    char text[24];
    DWORD used;

    probe_zero(name, sizeof(name));
    GetClassNameA(window, name, sizeof(name));
    if (lstrcmpiA(name, "Static") == 0 && box->statics < Q90_STATICS) {
        box->texts[box->statics][0] = '\0';
        if (GetWindowTextA(window, box->texts[box->statics], Q90_STATIC_TEXT) > 0) {
            box->statics++;
        }
    } else if (lstrcmpiA(name, "Button") == 0) {
        probe_zero(text, sizeof(text));
        GetWindowTextA(window, text, sizeof(text));
        used = (DWORD) lstrlenA(box->buttons);
        if (used + (DWORD) lstrlenA(text) + 2 < sizeof(box->buttons)) {
            if (used != 0) {
                lstrcatA(box->buttons, ",");
            }
            lstrcatA(box->buttons, text);
        }
    }
    return TRUE;
}

static BOOL CALLBACK q90_find_button(HWND window, LPARAM parameter)
{
    Q90Buttons *buttons = (Q90Buttons *) parameter;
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

static BOOL CALLBACK q90_watch_one(HWND window, LPARAM parameter)
{
    DWORD index;
    DWORD pid = 0;
    Q90Box *box;

    (void) parameter;
    if (!q90_is_box(window)) {
        return TRUE;
    }
    for (index = 0; index < q90_seen_count; index++) {
        if (q90_seen[index] == window) {
            return TRUE;
        }
    }
    for (index = 0; index < q90_box_count; index++) {
        if (q90_box_windows[index] == window) {
            return TRUE;
        }
    }
    if (q90_box_count >= Q90_BOXES) {
        return TRUE;
    }
    box = &q90_boxes[q90_box_count];
    probe_zero(box, sizeof(*box));
    box->during = q90_case_index;
    GetWindowTextA(window, box->title, sizeof(box->title));
    GetWindowThreadProcessId(window, &pid);
    box->whose = pid == GetCurrentProcessId() ? 1 : 3;
    EnumChildWindows(window, q90_box_child, (LPARAM) box);
    q90_box_windows[q90_box_count] = window;
    q90_box_count++;
    return TRUE;
}

/* Closes each new box: WM_CLOSE, IDCANCEL, IDOK, then a click on OK or the first button. */
static DWORD WINAPI q90_watchdog(LPVOID parameter)
{
    DWORD round = 0;
    DWORD index;
    HWND window;
    Q90Buttons buttons;

    (void) parameter;
    while (!q90_watch_stop && round < Q90_WATCH_ROUNDS) {
        EnumWindows(q90_watch_one, 0);
        for (index = 0; index < q90_box_count; index++) {
            window = q90_box_windows[index];
            if (window == NULL) {
                continue;
            }
            if (!IsWindow(window)) {
                q90_box_windows[index] = NULL;
                continue;
            }
            q90_boxes[index].round++;
            switch (q90_boxes[index].round) {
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
                EnumChildWindows(window, q90_find_button, (LPARAM) &buttons);
                if (buttons.ok != NULL || buttons.first != NULL) {
                    PostMessageA(buttons.ok != NULL ? buttons.ok : buttons.first, BM_CLICK, 0, 0);
                }
                break;
            }
        }
        Sleep(250);
        round++;
    }
    return 0;
}

static HANDLE q90_watch_start(void)
{
    DWORD id;

    q90_seen_count = 0;
    q90_box_count = 0;
    EnumWindows(q90_snapshot_one, 0);
    q90_watch_stop = 0;
    return CreateThread(NULL, 0, q90_watchdog, NULL, 0, &id);
}

static int q90_boxes_gone(void)
{
    DWORD index;

    for (index = 0; index < q90_box_count; index++) {
        if (q90_box_windows[index] != NULL) {
            return 0;
        }
    }
    return 1;
}

static void q90_case_begin(const char *label)
{
    if (q90_case_index < 24) {
        q90_case_labels[q90_case_index] = label;
    }
    q90_case_index++;
}

/* Until every box seen has gone or, with none, Q90_LINGER_MS; then each box's lines. */
static void q90_watch_end(HANDLE thread)
{
    DWORD index;
    DWORD text;
    DWORD waited;
    DWORD during;

    for (waited = 0; thread != NULL && waited < Q90_WATCH_MS; waited += 250) {
        if (q90_box_count != 0 ? q90_boxes_gone() : waited >= Q90_LINGER_MS) {
            break;
        }
        Sleep(250);
    }
    q90_watch_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
    for (index = 0; index < q90_box_count; index++) {
        during = q90_boxes[index].during;
        probe_start("box");
        probe_u32("n", index);
        probe_str("during", during != 0 && during <= 24 && q90_case_labels[during - 1] != NULL
                                ? q90_case_labels[during - 1]
                                : "-");
        probe_u32("whose", q90_boxes[index].whose);
        probe_u32("closes", q90_boxes[index].round);
        probe_u32("gone", (DWORD) (q90_box_windows[index] == NULL));
        probe_str("t", q90_boxes[index].title);
        probe_end();
        probe_start("boxb");
        probe_u32("n", index);
        probe_u32("statics", q90_boxes[index].statics);
        probe_str("b", q90_boxes[index].buttons[0] != '\0' ? q90_boxes[index].buttons : "-");
        probe_end();
        for (text = 0; text < q90_boxes[index].statics; text++) {
            q90_text_lines("boxs", "text", q90_boxes[index].texts[text]);
        }
    }
    probe_start("boxes");
    probe_u32("n", q90_box_count);
    probe_end();
}

/* ---- Q90SHEX: ShellExecuteA ------------------------------------------------------ */

/* One call with short parameters, made here; what the reporter says, if it ran. */
static void q90_sx_case(const char *label, const char *file, const char *parameters,
                        const char *directory, DWORD seq)
{
    DWORD answer;
    DWORD error;
    DWORD ran;

    if (q90_late(label)) {
        return;
    }
    q90_case_begin(label);
    q90_share_clear();
    q90_arm();
    answer = (DWORD) q90_execute(NULL, "open", file, parameters, directory, SW_SHOWNORMAL);
    error = GetLastError();
    if (answer > 32) {
        q90_share_wait(Q90_REPORT_MS);
    }
    ran = q90_share->done != 0 && q90_share->seq == seq;
    probe_start("sx");
    probe_str("c", label);
    probe_u32("above32", answer > 32);
    if (answer <= 32) {
        probe_u32("r", answer);
    }
    q90_err_as("err", error);
    probe_u32("ran", ran);
    probe_u32("done", q90_share->done);
    probe_end();
    if (q90_share->done != 0) {
        lstrcpyA(q90_raw, q90_share->command);
        q90_text_lines("sxc", label, q90_raw);
        probe_start("sxn");
        probe_str("c", label);
        probe_u32("len", q90_share->length);
        probe_end();
        lstrcpyA(q90_raw, q90_share->directory);
        q90_text_lines("sxd", label, q90_raw);
        lstrcpyA(q90_raw, q90_share->path);
        q90_text_lines("sxm", label, q90_raw);
    }
}

/* A copy of the reporter, named Q90SX.EXE, in @p directory; whether it was made. */
static int q90_sx_place(const char *directory)
{
    return CopyFileA(q90_twin, q90_in(3, directory, "Q90SX.EXE"), FALSE) != 0;
}

static void q90_sx_clean(void)
{
    q90_remove(q90_in(3, q90_windows, "Q90SX.EXE"));
    q90_remove(q90_in(3, q90_system, "Q90SX.EXE"));
}

static void q90_shell(void)
{
    HANDLE watch;
    char directory[MAX_PATH];
    char file[MAX_PATH];
    DWORD saved;

    probe_phase("sxcases");
    q90_sx_clean();
    watch = q90_watch_start();
    q90_sx_case("params", q90_twin, Q90_LEN " 0F01 a b", NULL, 0xF01);
    q90_sx_case("noparams", q90_twin, NULL, NULL, 0);
    q90_sx_case("emptyparams", q90_twin, "", NULL, 0);
    probe_start("placed");
    probe_str("c", "win");
    probe_u32("r", (DWORD) q90_sx_place(q90_windows));
    probe_end();
    q90_sx_case("bare_win", "Q90SX.EXE", Q90_LEN " 0F02", NULL, 0xF02);
    q90_sx_case("bare_win_noext", "Q90SX", Q90_LEN " 0F03", NULL, 0xF03);
    q90_remove(q90_in(3, q90_windows, "Q90SX.EXE"));
    probe_start("placed");
    probe_str("c", "sys");
    probe_u32("r", (DWORD) q90_sx_place(q90_system));
    probe_end();
    q90_sx_case("bare_sys", "Q90SX.EXE", Q90_LEN " 0F04", NULL, 0xF04);
    q90_remove(q90_in(3, q90_system, "Q90SX.EXE"));
    CreateDirectoryA(q90_at(0, "PATH"), NULL);
    lstrcpyA(directory, q90_at(0, "PATH"));
    probe_start("placed");
    probe_str("c", "path");
    probe_u32("r", (DWORD) q90_sx_place(directory));
    probe_end();
    q90_saved_path[0] = '\0';
    saved = GetEnvironmentVariableA("PATH", q90_saved_path, sizeof(q90_saved_path));
    SetEnvironmentVariableA("PATH", directory);
    q90_sx_case("bare_path", "Q90SX.EXE", Q90_LEN " 0F05", NULL, 0xF05);
    SetEnvironmentVariableA("PATH",
                            saved != 0 && saved < sizeof(q90_saved_path) ? q90_saved_path : NULL);
    q90_remove(q90_in(3, directory, "Q90SX.EXE"));
    q90_sx_case("dir_file", q90_twin, Q90_LEN " 0F06", q90_self, 0xF06);
    q90_sx_case("dir_file_bare", "Q90GUI.EXE", Q90_LEN " 0F07", q90_self, 0xF07);
    q90_sx_case("dir_nodrive", q90_twin, Q90_LEN " 0F08", "Q:\\", 0xF08);
    q90_sx_case("nodrive", "Q:\\Q90X.EXE", NULL, NULL, 0);
    lstrcpyA(file, q90_self);
    lstrcatA(file, "\\X.EXE");
    q90_sx_case("file_as_dir", file, NULL, NULL, 0);
    q90_sx_case("rel_nodir", "NODIR\\Q90X.EXE", NULL, NULL, 0);
    probe_phase("sx");
    if (!q90_late("sx")) {
        q90_case_begin("bisect");
        q90_bisect(Q90_API_SX, q90_shortest(Q90_API_SX) + 4, Q90_LONGEST);
    }
    probe_phase("watch");
    q90_watch_end(watch);
    q90_sx_clean();
}

/* ---- Q90RISK: an import found nowhere, boxes allowed ------------------------------ */

static void q90_risky(void)
{
    HANDLE watch;
    HMODULE module;
    DWORD error;
    int made_exe;
    int made_dll;

    probe_phase("risky");
    SetErrorMode(SEM_NOGPFAULTERRORBOX);
    q90_environment_make(NULL);
    CreateDirectoryA(q90_at(0, "APP"), NULL);
    CreateDirectoryA(q90_at(0, "CWD"), NULL);
    CreateDirectoryA(q90_at(0, "CWD\\IN"), NULL);
    CreateDirectoryA(q90_at(0, "PATH"), NULL);
    made_exe = q90_patch(q90_in_bin(1, "Q90ONE.EXE"), q90_at(0, "APP\\NONE.EXE"), "Q90D01.DLL",
                         "Q90NO.DLL");
    made_dll = q90_patch(q90_in_bin(1, "Q90D19.DLL"), q90_at(0, "APP\\Q90KX.DLL"),
                         "KERNEL32.DLL", "Q90NOWHE.DLL");
    probe_start("made");
    probe_u32("exe", (DWORD) made_exe);
    probe_u32("dll", (DWORD) made_dll);
    probe_end();
    if (made_exe) {
        watch = q90_watch_start();
        q90_case_begin("cp");
        q90_start_line("cp", q90_at(0, "APP\\NONE.EXE"));
        q90_watch_end(watch);
        watch = q90_watch_start();
        q90_case_begin("wx");
        q90_winexec_line("wx", q90_at(0, "APP\\NONE.EXE"));
        q90_watch_end(watch);
    }
    if (made_dll) {
        watch = q90_watch_start();
        q90_case_begin("ll");
        q90_arm();
        module = LoadLibraryA(q90_at(0, "APP\\Q90KX.DLL"));
        error = GetLastError();
        probe_start("ll");
        probe_str("c", "ll");
        probe_u32("r", module != NULL);
        q90_err_as("err", error);
        probe_end();
        if (module != NULL) {
            FreeLibrary(module);
        }
        q90_watch_end(watch);
    }
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
}

/* ---- the entry -------------------------------------------------------------- */

static void q90_names_of_self(void)
{
    DWORD length = GetModuleFileNameA(NULL, q90_self, MAX_PATH);
    DWORD last = 0;
    DWORD index;

    if (length == 0 || length >= MAX_PATH) {
        q90_self[0] = '\0';
        length = 0;
    }
    for (index = 0; index < length; index++) {
        if (q90_self[index] == '\\') {
            last = index;
        }
    }
    for (index = 0; index < last; index++) {
        q90_bin[index] = q90_self[index];
    }
    q90_bin[last] = '\0';
    lstrcpyA(q90_twin, q90_in_bin(0, "Q90GUI.EXE"));
    if (GetSystemDirectoryA(q90_system, MAX_PATH) >= MAX_PATH) {
        q90_system[0] = '\0';
    }
    if (GetWindowsDirectoryA(q90_windows, MAX_PATH) >= MAX_PATH) {
        q90_windows[0] = '\0';
    }
}

static int q90_role_is(const char *wanted)
{
    char role[8];

    probe_zero(role, sizeof(role));
    return GetEnvironmentVariableA(Q90_ROLE, role, sizeof(role)) != 0 &&
           lstrcmpA(role, wanted) == 0;
}

void w95t_entry(void)
{
    char depth[8];
    const char *what = "load";
    HMODULE shell = NULL;
    BOOL made;
    DWORD error;
    int cmdline;
    int risky;
    int maps;
    int shell_mode;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q90_names_of_self();
    if (probe_has_argument(Q90_TRY)) {
        q90_try_child(probe_argument_hex(Q90_TRY));
    }
    if (probe_has_argument(Q90_MAPKID)) {
        q90_map_child(probe_argument_hex(Q90_MAPKID));
    }
    if (probe_has_argument(Q90_LEN) || q90_role_is("L")) {
        q90_reporter();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q90_DEPTH, depth, sizeof(depth)) != 0) {
        /* Started again without its word: never run the probe twice. */
        ExitProcess(Q90_CODE | 0xEE);
    }
    SetEnvironmentVariableA(Q90_DEPTH, "1");
    q90_started = GetTickCount();
    maps = probe_has_argument(Q90_MAPS);
    cmdline = probe_has_argument(Q90_CMDLINE);
    shell_mode = probe_has_argument(Q90_SHELL);
    risky = probe_has_argument(Q90_RISKY);
    if (maps) {
        q90_id = Q90_MAPS_ID;
        q90_work = Q90_MAPS_WORK;
        what = "maps";
    } else if (cmdline) {
        q90_id = Q90_CMDL_ID;
        q90_work = Q90_TMP "\\Q90C";
        what = "cmdline";
    } else if (shell_mode) {
        q90_id = Q90_SHEX_ID;
        q90_work = Q90_SHEX_WORK;
        what = "shell";
    } else if (risky) {
        q90_id = Q90_RISK_ID;
        q90_work = Q90_RISK_WORK;
        what = "risky";
    }
    probe_begin(q90_id);
    q90_share_open();
    probe_check(q90_share != NULL, "shared block");
    if (shell_mode) {
        shell = LoadLibraryA("SHELL32.DLL");
        q90_execute =
            shell != NULL ? (Q90ShellExecute) GetProcAddress(shell, "ShellExecuteA") : NULL;
    }
    probe_start("self");
    probe_str("mode", what);
    probe_u32("len", (DWORD) lstrlenA(q90_self));
    probe_u32("bin", lstrcmpiA(q90_bin, "C:\\W95T\\OUT\\BIN") == 0);
    probe_u32("fan", GetFileAttributesA(q90_in_bin(0, "Q90FAN.EXE")) != 0xFFFFFFFF);
    probe_u32("one", GetFileAttributesA(q90_in_bin(0, "Q90ONE.EXE")) != 0xFFFFFFFF);
    probe_u32("d19", GetFileAttributesA(q90_in_bin(0, "Q90D19.DLL")) != 0xFFFFFFFF);
    probe_u32("twin", GetFileAttributesA(q90_twin) != 0xFFFFFFFF);
    probe_end();
    if (cmdline || shell_mode) {
        /* Whatever a reporter is handed, it reports, even a line that lost its word. */
        SetEnvironmentVariableA(Q90_ROLE, "L");
    }

    CreateDirectoryA(Q90_TMP, NULL);
    q90_wipe(q90_work, 0);
    q90_arm();
    made = CreateDirectoryA(q90_work, NULL);
    error = GetLastError();
    probe_start("work");
    probe_u32("made", made != 0);
    q90_err_as("err", error);
    probe_end();
    probe_check(made, "work directory");
    if (made && q90_share != NULL) {
        if (maps) {
            q90_maps();
        } else if (cmdline) {
            q90_cmdline();
        } else if (shell_mode) {
            if (q90_execute != NULL && GetFileAttributesA(q90_twin) != 0xFFFFFFFF) {
                q90_shell();
            } else {
                probe_start("sxskip");
                probe_set("call", (const void *) q90_execute);
                probe_end();
            }
        } else if (risky) {
            q90_risky();
        } else {
            q90_loading();
        }
        probe_phase("cleanup");
        SetEnvironmentVariableA(Q90_ROLE, NULL);
        q90_remove("C:\\Q90.DLL");
        q90_sx_clean();
        q90_wipe(q90_work, 0);
        probe_start("cleanup");
        probe_u32("gone", GetFileAttributesA(q90_work) == 0xFFFFFFFF);
        probe_end();
        RemoveDirectoryA(Q90_TMP);
    }
    if (shell != NULL) {
        FreeLibrary(shell);
    }
    probe_finish();
}
