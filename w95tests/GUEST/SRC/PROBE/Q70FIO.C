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
 * Files IV: handles and I/O on a FAT disk, beyond what Q55FILE measured.
 *
 * A console program with no window. It works only inside C:\W95T\TMP\Q70,
 * which it empties and makes first and removes last, and it puts the current
 * directory back as it found it. Every call is made with the last error set
 * to a sentinel, and a line says "err=keep" when the call left it alone.
 *
 *   - lfile: the 16-bit-style calls Notepad loads and saves with: _lopen's
 *     access and share modes against a second open, _lcreat's attributes
 *     over new, existing, read-only and open files, _lwrite of 0 bytes (DOS
 *     cuts the file there), _llseek's and _lread's failures, _lclose twice,
 *     OpenFile's OF_ flags with what its OFSTRUCT says, _hread and _hwrite;
 *   - nul: NUL read as input, and standard input under TSTRUN (NUL too);
 *   - ftimes: FindFirstFileA's three times against GetFileTime's, for a
 *     file given fixed times, a directory and its "." and ".." entries;
 *   - flags: CreateFileA's FILE_FLAG_ and FILE_ATTRIBUTE_TEMPORARY values,
 *     reads through an OVERLAPPED, and a template handle;
 *   - dup: a duplicated handle's position and locks, and an inherited handle
 *     read by a child (this program again with /fioread);
 *   - map: CreateFileMappingA on file handles, a view against ReadFile and
 *     WriteFile, and what a mapping refuses to the file under it;
 *   - temp: GetTempPathA, GetTempFileNameA, SearchPathA, GetWindowsDirectoryA
 *     and GetSystemDirectoryA, with short buffers;
 *   - busy: a copy of this program running (with /fiolinger, which waits for
 *     an event, 8 s at most) and a loaded copy of Q59DLL.DLL, deleted,
 *     renamed and opened while in use;
 *   - stamps: whether reading moves the access date, whether CREATE_ALWAYS
 *     and a delete followed by a create keep the creation time (tunnelling),
 *     and whether adding a file moves its directory's times;
 *   - misc: GetFullPathNameA of "C:." and "C:", SetFilePointer to -1 from
 *     the end of an empty file.
 *
 * The calls this kernel may lack (OpenFile, _hread, _hwrite, GetTempPathA,
 * GetTempFileNameA, SearchPathA, GetWindowsDirectoryA, GetSystemDirectoryA,
 * GetFileTime) are taken by name, so the probe runs where they do not exist
 * and says so. Paths inside the work directory are printed with it written
 * "@". Machine-dependent values (temporary and system paths, handle values,
 * times of the run) are printed on lines of their own, or as relations.
 */

#include "PROBE.H"

#define Q70_ID "Q70FIO"
#define Q70_TMP "C:\\W95T\\TMP"
#define Q70_WORK "C:\\W95T\\TMP\\Q70"
#define Q70_SENTINEL 0xDEADUL
#define Q70_BAD_HANDLE ((HANDLE) 0x00001234)
#define Q70_BAD_HFILE ((HFILE) 0x00001234)
#define Q70_RW (GENERIC_READ | GENERIC_WRITE)
#define Q70_SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE)
#define Q70_READER "/fioread"
#define Q70_LINGER "/fiolinger"
#define Q70_HANDLE "/fiohv"
#define Q70_WAIT_MS 10000
#define Q70_UP "Q70FIO_UP"
#define Q70_GO "Q70FIO_GO"
#define Q70_DLL "C:\\W95T\\OUT\\BIN\\Q59DLL.DLL"
#define Q70_PATH_CAP 300

typedef HFILE(WINAPI *Q70OpenFile)(LPCSTR name, OFSTRUCT *info, UINT style);
typedef long(WINAPI *Q70HRead)(HFILE file, LPVOID buffer, long count);
typedef long(WINAPI *Q70HWrite)(HFILE file, LPCSTR buffer, long count);
typedef DWORD(WINAPI *Q70TempPath)(DWORD size, LPSTR buffer);
typedef UINT(WINAPI *Q70TempName)(LPCSTR path, LPCSTR prefix, UINT unique, LPSTR buffer);
typedef DWORD(WINAPI *Q70SearchPath)(LPCSTR path, LPCSTR name, LPCSTR extension, DWORD size,
                                     LPSTR buffer, LPSTR *part);
typedef UINT(WINAPI *Q70Directory)(LPSTR buffer, UINT size);
typedef BOOL(WINAPI *Q70FileTime)(HANDLE file, FILETIME *created, FILETIME *accessed,
                                  FILETIME *written);

static Q70OpenFile q70_open_file;
static Q70HRead q70_hread;
static Q70HWrite q70_hwrite;
static Q70TempPath q70_temp_path;
static Q70TempName q70_temp_name;
static Q70SearchPath q70_search_path;
static Q70Directory q70_windows_dir;
static Q70Directory q70_system_dir;
static Q70FileTime q70_file_time;

static char q70_paths[3][MAX_PATH];
static char q70_text[Q70_PATH_CAP];
static char q70_buffer[Q70_PATH_CAP];
static char q70_original[MAX_PATH];
static char q70_field[32];
static BYTE q70_data[1024];
static BYTE q70_copy[4096];

/*
 * The times files are given, in UTC: 0 1996-07-15 13:45:27.1234567,
 * 1 1995-08-24 09:30:01.005, 2 2000-02-29 10:11:13.5 (Q55FILE's).
 */
static const FILETIME q70_fixed[3] = {
    {0xE156CC07UL, 0x01BB7253UL},
    {0x2F9835D0UL, 0x01BA7204UL},
    {0x4EE881C0UL, 0x01BF829DUL},
};

/* ---- helpers --------------------------------------------------------------- */

static const char *q70_at(DWORD slot, const char *name)
{
    lstrcpyA(q70_paths[slot], Q70_WORK "\\");
    lstrcatA(q70_paths[slot], name);
    return q70_paths[slot];
}

static void q70_arm(void)
{
    SetLastError(Q70_SENTINEL);
}

static void q70_err_as(const char *key, DWORD error)
{
    if (error == Q70_SENTINEL) {
        probe_str(key, "keep");
    } else {
        probe_u32(key, error);
    }
}

/* The answer of the call passed as the argument, and the last error it left;
 * the caller arms the sentinel before. */
static void q70_answer(const char *label, long result)
{
    DWORD error = GetLastError();

    probe_start("ans");
    probe_str("f", label);
    probe_s32("r", result);
    q70_err_as("err", error);
    probe_end();
}

static FARPROC q70_k32(const char *name)
{
    HMODULE module = GetModuleHandleA("KERNEL32.DLL");
    FARPROC proc = module != NULL ? GetProcAddress(module, name) : NULL;

    if (proc == NULL) {
        probe_start("miss");
        probe_str("f", name);
        probe_end();
    }
    return proc;
}

/* Up to twelve bytes as hex digits, so that a value fits one field. */
static const char *q70_hex(const BYTE *bytes, DWORD count)
{
    static const char table[] = "0123456789ABCDEF";
    DWORD index;
    DWORD used = 0;

    for (index = 0; index < count && index < 12; index++) {
        q70_field[used++] = table[bytes[index] >> 4];
        q70_field[used++] = table[bytes[index] & 0xF];
    }
    if (used == 0) {
        q70_field[used++] = '-';
    }
    q70_field[used] = '\0';
    return q70_field;
}

/* A path in q70_text with the work directory (in any case) written "@". */
static DWORD q70_subst(const char *path)
{
    static const char work[] = Q70_WORK;
    DWORD used = 0;
    DWORD index = 0;

    while (work[index] != '\0') {
        char one = path[index];
        char two = work[index];

        if (one >= 'a' && one <= 'z') {
            one = (char) (one - 'a' + 'A');
        }
        if (one != two) {
            break;
        }
        index++;
    }
    if (work[index] == '\0' && (path[index] == '\\' || path[index] == '\0')) {
        q70_text[used++] = '@';
    } else {
        index = 0;
    }
    while (path[index] != '\0' && used + 1 < Q70_PATH_CAP) {
        q70_text[used++] = path[index++];
    }
    q70_text[used] = '\0';
    return used;
}

/* A path after q70_subst on a line of its own: its first 48 characters and
 * its length. */
static void q70_path_line(const char *label, const char *path)
{
    char chunk[25];
    DWORD length = q70_subst(path);
    DWORD index;

    for (index = 0; index < 24 && 24 + index < length; index++) {
        chunk[index] = q70_text[24 + index];
    }
    chunk[index] = '\0';
    probe_start("path");
    probe_str("c", label);
    probe_u32("len", length);
    probe_str("p1", length != 0 ? q70_text : "-");
    probe_str("p2", chunk[0] != '\0' ? chunk : "-");
    probe_end();
}

/* A file of @p count bytes "ABC...", made whole and closed. */
static void q70_make(const char *name, DWORD count)
{
    HANDLE file;
    DWORD index;
    DWORD written = 0;

    SetFileAttributesA(q70_at(0, name), FILE_ATTRIBUTE_NORMAL);
    file =
        CreateFileA(q70_at(0, name), Q70_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    for (index = 0; index < count && index < sizeof(q70_data); index++) {
        q70_data[index] = (BYTE) ('A' + index % 26);
    }
    if (count != 0) {
        WriteFile(file, q70_data, count, &written, NULL);
    }
    CloseHandle(file);
}

static void q70_remove(const char *name)
{
    SetFileAttributesA(q70_at(0, name), FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(q70_at(0, name));
}

static DWORD q70_size_of(const char *name)
{
    HANDLE file;
    DWORD size;

    file = CreateFileA(q70_at(0, name), GENERIC_READ, Q70_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return 0xFFFFFFFF;
    }
    size = GetFileSize(file, NULL);
    CloseHandle(file);
    return size;
}

static void q70_exists(const char *label, const char *name)
{
    DWORD attributes = GetFileAttributesA(q70_at(0, name));

    probe_start("exists");
    probe_str("f", label);
    probe_u32("e", attributes != 0xFFFFFFFF);
    if (attributes != 0xFFFFFFFF) {
        probe_hex("a", attributes);
        probe_s32("size", (long) q70_size_of(name));
    }
    probe_end();
}

static HANDLE q70_open(const char *label, const char *path, DWORD access, DWORD share,
                       DWORD disposition, DWORD flags)
{
    HANDLE file;
    DWORD error;

    q70_arm();
    file = CreateFileA(path, access, share, NULL, disposition, flags, NULL);
    error = GetLastError();
    probe_start("open");
    probe_str("f", label);
    probe_u32("ok", file != INVALID_HANDLE_VALUE);
    q70_err_as("err", error);
    probe_end();
    return file;
}

static void q70_close(HANDLE file)
{
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
}

static void q70_read(const char *label, HANDLE file, DWORD count)
{
    DWORD got = 0xFFFF;
    DWORD error;
    BOOL done;

    probe_zero(q70_data, 16);
    q70_arm();
    done = ReadFile(file, q70_data, count, &got, NULL);
    error = GetLastError();
    probe_start("read");
    probe_str("f", label);
    probe_u32("ok", done != 0);
    probe_u32("n", got);
    q70_err_as("err", error);
    probe_str("b", q70_hex(q70_data, got <= count ? got : 0));
    probe_end();
}

static void q70_write(const char *label, HANDLE file, const char *bytes, DWORD count)
{
    DWORD written = 0xFFFF;
    DWORD error;
    BOOL done;

    q70_arm();
    done = WriteFile(file, bytes, count, &written, NULL);
    error = GetLastError();
    probe_start("write");
    probe_str("f", label);
    probe_u32("ok", done != 0);
    probe_u32("n", written);
    q70_err_as("err", error);
    probe_s32("size", (long) GetFileSize(file, NULL));
    probe_end();
}

static void q70_position(const char *label, HANDLE file)
{
    probe_start("pos");
    probe_str("f", label);
    probe_s32("p", (long) SetFilePointer(file, 0, NULL, FILE_CURRENT));
    probe_end();
}

/* Removes everything under @p directory, then the directory itself. */
static void q70_wipe(const char *directory, DWORD depth)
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
                q70_wipe(child, depth + 1);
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

static const char *q70_relation(const FILETIME *one, const FILETIME *two)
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

/* A name's three times as FindFirstFileA reports them; FALSE when not found. */
static void q70_copy_time(FILETIME *to, const FILETIME *from)
{
    to->dwLowDateTime = from->dwLowDateTime;
    to->dwHighDateTime = from->dwHighDateTime;
}

static BOOL q70_found_times(const char *path, FILETIME *times)
{
    WIN32_FIND_DATAA found;
    HANDLE find;

    probe_zero(times, 3 * sizeof(FILETIME));
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(path, &found);
    if (find == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    FindClose(find);
    q70_copy_time(&times[0], &found.ftCreationTime);
    q70_copy_time(&times[1], &found.ftLastAccessTime);
    q70_copy_time(&times[2], &found.ftLastWriteTime);
    return TRUE;
}

/* A name's three times through GetFileTime on a fresh handle. */
static BOOL q70_handle_times(const char *path, FILETIME *times)
{
    HANDLE file;
    BOOL done;

    probe_zero(times, 3 * sizeof(FILETIME));
    if (q70_file_time == NULL) {
        return FALSE;
    }
    file = CreateFileA(path, GENERIC_READ, Q70_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    done = q70_file_time(file, &times[0], &times[1], &times[2]);
    CloseHandle(file);
    return done;
}

static void q70_time_line(const char *label, const char *which, const FILETIME *time)
{
    probe_start("time");
    probe_str("f", label);
    probe_str("k", which);
    probe_hex("hi", time->dwHighDateTime);
    probe_hex("lo", time->dwLowDateTime);
    probe_end();
}

static BOOL q70_set_times(const char *name, const FILETIME *created, const FILETIME *accessed,
                          const FILETIME *written)
{
    HANDLE file;
    BOOL done;

    file =
        CreateFileA(q70_at(0, name), Q70_RW, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    done = SetFileTime(file, created, accessed, written);
    CloseHandle(file);
    return done;
}

/* Copies a file by hand, so that no CopyFileA is needed; the bytes copied. */
static DWORD q70_copy_file(const char *from, const char *to)
{
    HANDLE source;
    HANDLE target;
    DWORD got = 0;
    DWORD written;
    DWORD total = 0;

    source = CreateFileA(from, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL, NULL);
    if (source == INVALID_HANDLE_VALUE) {
        return 0;
    }
    target = CreateFileA(to, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (target == INVALID_HANDLE_VALUE) {
        CloseHandle(source);
        return 0;
    }
    while (total < 0x400000 && ReadFile(source, q70_copy, sizeof(q70_copy), &got, NULL) &&
           got != 0) {
        written = 0;
        WriteFile(target, q70_copy, got, &written, NULL);
        total += written;
    }
    CloseHandle(target);
    CloseHandle(source);
    return total;
}

/* ---- the children ---------------------------------------------------------- */

/* Reads three bytes through the handle its parent named, and exits with the
 * position the handle is left at. */
static void q70_child_reader(void)
{
    HANDLE file = (HANDLE) probe_argument_hex(Q70_HANDLE);
    DWORD before;
    DWORD after;
    DWORD got = 0;
    DWORD error;
    BOOL done;

    q70_arm();
    before = SetFilePointer(file, 0, NULL, FILE_CURRENT);
    probe_zero(q70_data, 16);
    done = ReadFile(file, q70_data, 3, &got, NULL);
    error = GetLastError();
    after = SetFilePointer(file, 0, NULL, FILE_CURRENT);
    probe_start("child");
    probe_s32("before", (long) before);
    probe_u32("ok", done != 0);
    probe_u32("n", got);
    q70_err_as("err", error);
    probe_str("b", q70_hex(q70_data, got <= 3 ? got : 0));
    probe_s32("after", (long) after);
    probe_end();
    ExitProcess(after == 0xFFFFFFFF ? 0xFF : after);
}

/* Running while its parent tries its image: says it is up, then waits for
 * the word to go, 8 s at most. Prints nothing. */
static void q70_child_linger(void)
{
    HANDLE up = CreateEventA(NULL, FALSE, FALSE, Q70_UP);
    HANDLE go = CreateEventA(NULL, FALSE, FALSE, Q70_GO);
    DWORD waited = WAIT_FAILED;

    if (up != NULL) {
        SetEvent(up);
    }
    if (go != NULL) {
        waited = WaitForSingleObject(go, 8000);
    }
    ExitProcess(waited == WAIT_OBJECT_0 ? 0x70 : 0x71);
}

/* ---- lfile ----------------------------------------------------------------- */

static const int q70_of_access[3] = {OF_READ, OF_WRITE, OF_READWRITE};
static const char *const q70_of_access_names[3] = {"r", "w", "rw"};
static const int q70_of_share[5] = {OF_SHARE_COMPAT, OF_SHARE_EXCLUSIVE, OF_SHARE_DENY_WRITE,
                                    OF_SHARE_DENY_READ, OF_SHARE_DENY_NONE};
static const char *const q70_of_share_names[5] = {"compat", "excl", "denyw", "denyr", "denyn"};

/* 'o' opened, 's' sharing violation, 'a' access denied, 'e' anything else. */
static char q70_outcome(BOOL opened, DWORD error, DWORD *other)
{
    if (opened) {
        return 'o';
    }
    if (error == ERROR_SHARING_VIOLATION) {
        return 's';
    }
    if (error == ERROR_ACCESS_DENIED) {
        return 'a';
    }
    if (*other == Q70_SENTINEL) {
        *other = error;
    }
    return 'e';
}

/*
 * One line per first _lopen. Its "got" string has a character for each
 * second _lopen, the access outer (r, w, rw) and the share mode inner
 * (compat, excl, denyw, denyr, denyn), then '/' and two CreateFileA opens
 * sharing everything, for reading and for both.
 */
static void q70_lopen_matrix(void)
{
    const char *path = q70_at(1, "lo.dat");
    char got[24];
    DWORD used;
    DWORD a1;
    DWORD s1;
    DWORD a2;
    DWORD s2;
    DWORD first_error;
    DWORD error;
    DWORD other;
    HFILE first;
    HFILE second;
    HANDLE file;

    q70_make("lo.dat", 10);
    for (a1 = 0; a1 < 3; a1++) {
        for (s1 = 0; s1 < 5; s1++) {
            q70_arm();
            first = _lopen(path, q70_of_access[a1] | q70_of_share[s1]);
            first_error = GetLastError();
            other = Q70_SENTINEL;
            used = 0;
            if (first != HFILE_ERROR) {
                for (a2 = 0; a2 < 3; a2++) {
                    for (s2 = 0; s2 < 5; s2++) {
                        q70_arm();
                        second = _lopen(path, q70_of_access[a2] | q70_of_share[s2]);
                        error = GetLastError();
                        got[used++] = q70_outcome(second != HFILE_ERROR, error, &other);
                        if (second != HFILE_ERROR) {
                            _lclose(second);
                        }
                    }
                }
                got[used++] = '/';
                q70_arm();
                file = CreateFileA(path, GENERIC_READ, Q70_SHARE_ALL, NULL, OPEN_EXISTING,
                                   FILE_ATTRIBUTE_NORMAL, NULL);
                error = GetLastError();
                got[used++] = q70_outcome(file != INVALID_HANDLE_VALUE, error, &other);
                q70_close(file);
                q70_arm();
                file = CreateFileA(path, Q70_RW, Q70_SHARE_ALL, NULL, OPEN_EXISTING,
                                   FILE_ATTRIBUTE_NORMAL, NULL);
                error = GetLastError();
                got[used++] = q70_outcome(file != INVALID_HANDLE_VALUE, error, &other);
                q70_close(file);
                _lclose(first);
            }
            got[used] = '\0';
            probe_start("lop");
            probe_str("a", q70_of_access_names[a1]);
            probe_str("s", q70_of_share_names[s1]);
            probe_u32("ok", first != HFILE_ERROR);
            q70_err_as("err", first_error);
            probe_str("got", used != 0 ? got : "-");
            q70_err_as("oerr", other);
            probe_end();
        }
    }
    /* Modes no table lists, and files _lopen cannot have. */
    q70_arm();
    first = _lopen(path, 3);
    q70_answer("mode3", (long) (first != HFILE_ERROR));
    if (first != HFILE_ERROR) {
        _lclose(first);
    }
    q70_arm();
    first = _lopen(path, OF_READ | 0x50);
    q70_answer("share50", (long) (first != HFILE_ERROR));
    if (first != HFILE_ERROR) {
        _lclose(first);
    }
    q70_arm();
    first = _lopen(path, OF_READ | OF_SHARE_DENY_NONE | 0x80);
    q70_answer("inherit80", (long) (first != HFILE_ERROR));
    if (first != HFILE_ERROR) {
        _lclose(first);
    }
    SetFileAttributesA(path, FILE_ATTRIBUTE_READONLY);
    q70_arm();
    first = _lopen(path, OF_WRITE);
    q70_answer("ro_write", (long) (first != HFILE_ERROR));
    if (first != HFILE_ERROR) {
        _lclose(first);
    }
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    q70_arm();
    first = _lopen(q70_at(2, "none.dat"), OF_READ);
    q70_answer("missing", (long) (first != HFILE_ERROR));
    q70_arm();
    first = _lopen(q70_at(2, "nodir\\x.dat"), OF_READ);
    q70_answer("nodir", (long) (first != HFILE_ERROR));
    q70_remove("lo.dat");
}

/* _lcreat, then three bytes through its handle, then what the file became. */
static void q70_lcreat(const char *label, const char *name, int attribute)
{
    HFILE file;
    DWORD error;
    UINT written = 0xFFFF;

    q70_arm();
    file = _lcreat(q70_at(0, name), attribute);
    error = GetLastError();
    if (file != HFILE_ERROR) {
        written = _lwrite(file, "abc", 3);
        _lclose(file);
    }
    probe_start("lcr");
    probe_str("c", label);
    probe_s32("attr", (long) attribute);
    probe_u32("ok", file != HFILE_ERROR);
    q70_err_as("err", error);
    probe_u32("w", written);
    probe_hex("a", GetFileAttributesA(q70_at(0, name)));
    probe_s32("size", (long) q70_size_of(name));
    probe_end();
}

static void q70_lcreat_phase(void)
{
    HANDLE file;
    int attribute;

    for (attribute = 0; attribute <= 4; attribute++) {
        q70_lcreat("new", "lc.dat", attribute);
        q70_remove("lc.dat");
    }
    q70_make("lc.dat", 10);
    q70_lcreat("existing", "lc.dat", 0);
    q70_make("lc.dat", 10);
    q70_lcreat("exist_ro", "lc.dat", 1);
    q70_lcreat("on_ro", "lc.dat", 0);
    SetFileAttributesA(q70_at(0, "lc.dat"), FILE_ATTRIBUTE_HIDDEN);
    q70_lcreat("on_hidden", "lc.dat", 0);
    q70_make("lc.dat", 10);
    file = CreateFileA(q70_at(0, "lc.dat"), GENERIC_READ, Q70_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    q70_lcreat("on_open_shared", "lc.dat", 0);
    q70_close(file);
    q70_make("lc.dat", 10);
    file = CreateFileA(q70_at(0, "lc.dat"), GENERIC_READ, 0, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    q70_lcreat("on_open_excl", "lc.dat", 0);
    q70_close(file);
    q70_remove("lc.dat");
}

/* _lwrite or _hwrite of nothing at a position: does the file end there? */
static void q70_write_nothing(const char *label, long position, int how)
{
    HFILE file;
    long answer = -2;
    long moved;
    DWORD error;

    q70_make("tr.dat", 10);
    file = _lopen(q70_at(0, "tr.dat"), OF_READWRITE);
    if (file == HFILE_ERROR) {
        return;
    }
    moved = _llseek(file, position, 0);
    q70_arm();
    if (how == 0) {
        answer = (long) _lwrite(file, "x", 0);
    } else if (how == 1 && q70_hwrite != NULL) {
        answer = q70_hwrite(file, "x", 0);
    } else if (how == 2) {
        DWORD written = 0xFFFF;

        answer = (long) WriteFile((HANDLE) file, "x", 0, &written, NULL);
    }
    error = GetLastError();
    probe_start("w0");
    probe_str("c", label);
    probe_s32("seek", moved);
    probe_s32("r", answer);
    q70_err_as("err", error);
    probe_s32("end", _llseek(file, 0, 2));
    probe_end();
    _lclose(file);
    probe_start("w0size");
    probe_str("c", label);
    probe_s32("size", (long) q70_size_of("tr.dat"));
    probe_end();
    q70_remove("tr.dat");
}

static void q70_lfile_errors(void)
{
    HFILE file;
    BYTE eight[8];

    q70_arm();
    q70_answer("seek_bad", _llseek(Q70_BAD_HFILE, 0, 0));
    q70_arm();
    q70_answer("read_bad", (long) _lread(Q70_BAD_HFILE, eight, 4));
    q70_arm();
    q70_answer("write_bad", (long) _lwrite(Q70_BAD_HFILE, "ab", 2));
    q70_arm();
    q70_answer("close_bad", (long) _lclose(Q70_BAD_HFILE));
    q70_make("ls.dat", 10);
    file = _lopen(q70_at(0, "ls.dat"), OF_READWRITE);
    if (file == HFILE_ERROR) {
        return;
    }
    q70_arm();
    q70_answer("seek_neg", _llseek(file, -5, 0));
    q70_arm();
    q70_answer("seek_cur", _llseek(file, 0, 1));
    q70_arm();
    q70_answer("seek_origin3", _llseek(file, 1, 3));
    q70_arm();
    q70_answer("seek_end_1", _llseek(file, -1, 2));
    q70_arm();
    q70_answer("seek_cur_100", _llseek(file, -100, 1));
    q70_arm();
    q70_answer("seek_cur", _llseek(file, 0, 1));
    q70_arm();
    q70_answer("seek_end", _llseek(file, 0, 2));
    q70_arm();
    q70_answer("read_eof", (long) _lread(file, eight, 4));
    q70_arm();
    q70_answer("seek_begin2", _llseek(file, 2, 0));
    q70_arm();
    q70_answer("read_zero", (long) _lread(file, eight, 0));
    q70_arm();
    q70_answer("read4", (long) _lread(file, eight, 4));
    q70_arm();
    q70_answer("seek_past", _llseek(file, 30, 0));
    q70_arm();
    q70_answer("read_past", (long) _lread(file, eight, 4));
    q70_arm();
    q70_answer("close", (long) _lclose(file));
    q70_arm();
    q70_answer("close_again", (long) _lclose(file));
    q70_remove("ls.dat");
}

/* What an OFSTRUCT says after OpenFile; the handle only as whether it is one. */
static void q70_of_line(const char *label, HFILE answer, DWORD error, const OFSTRUCT *info)
{
    probe_start("of");
    probe_str("c", label);
    probe_str("hf", answer == HFILE_ERROR ? "err" : (answer == 0 ? "0" : "set"));
    q70_err_as("err", error);
    probe_u32("cb", info->cBytes);
    probe_u32("fixed", info->fFixedDisk);
    probe_u32("ec", info->nErrCode);
    probe_end();
    q70_path_line(label, info->szPathName);
}

static HFILE q70_of(const char *label, const char *name, UINT style)
{
    OFSTRUCT info;
    HFILE answer;
    DWORD error;

    probe_zero(&info, sizeof(info));
    q70_arm();
    answer = q70_open_file(name, &info, style);
    error = GetLastError();
    q70_of_line(label, answer, error, &info);
    return answer;
}

static void q70_openfile_phase(void)
{
    OFSTRUCT info;
    HFILE file;
    HFILE other;
    HANDLE held;
    BYTE eight[8];

    if (q70_open_file == NULL) {
        return;
    }
    q70_make("of.dat", 10);
    q70_make("Q70SRCH.TXT", 3);
    q70_make("Q70FIO.EXE", 1);
    SetCurrentDirectoryA(Q70_WORK);
    q70_of("exist", q70_at(1, "of.dat"), OF_EXIST);
    q70_of("exist_none", q70_at(1, "none.dat"), OF_EXIST);
    q70_of("exist_nodir", q70_at(1, "nodir\\none.dat"), OF_EXIST);
    q70_of("parse", "of.dat", OF_PARSE);
    q70_of("parse_up", "..\\x.dat", OF_PARSE);
    q70_of("parse_none", "none.dat", OF_PARSE);
    q70_of("parse_lower", "c:\\w95t\\x.dat", OF_PARSE);
    /* Q70FIO.EXE is beside this program and, one byte long, in the work directory. */
    q70_of("search_both", "Q70FIO.EXE", OF_EXIST);
    q70_of("search_cwd", "Q70SRCH.TXT", OF_EXIST);
    q70_of("search_none", "Q70NONE.TXT", OF_EXIST);
    file = q70_of("read", q70_at(1, "of.dat"), OF_READ);
    if (file != HFILE_ERROR) {
        probe_zero(eight, sizeof(eight));
        q70_arm();
        q70_answer("of_lread", (long) _lread(file, eight, 4));
        q70_arm();
        q70_answer("of_lwrite", (long) _lwrite(file, "zz", 2));
        _lclose(file);
    }
    file = q70_of("excl", q70_at(1, "of.dat"), OF_READ | OF_SHARE_EXCLUSIVE);
    other = q70_of("excl_second", q70_at(1, "of.dat"), OF_READ);
    if (other != HFILE_ERROR) {
        _lclose(other);
    }
    if (file != HFILE_ERROR) {
        _lclose(file);
    }
    held = CreateFileA(q70_at(1, "of.dat"), GENERIC_READ, 0, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    other = q70_of("held", q70_at(1, "of.dat"), OF_READ);
    if (other != HFILE_ERROR) {
        _lclose(other);
    }
    q70_close(held);
    file = q70_of("create", q70_at(1, "ofnew.dat"), OF_CREATE);
    if (file != HFILE_ERROR) {
        _lwrite(file, "abc", 3);
        _lclose(file);
    }
    q70_exists("of_created", "ofnew.dat");
    file = q70_of("create_rw", q70_at(1, "ofnew.dat"), OF_CREATE | OF_READWRITE);
    if (file != HFILE_ERROR) {
        _lclose(file);
    }
    q70_exists("of_recreated", "ofnew.dat");
    q70_of("delete", q70_at(1, "ofnew.dat"), OF_DELETE);
    q70_exists("of_deleted", "ofnew.dat");
    q70_of("delete_none", q70_at(1, "ofnew.dat"), OF_DELETE);
    /* OF_REOPEN takes its path from the OFSTRUCT, not from the name. */
    probe_zero(&info, sizeof(info));
    file = q70_open_file(q70_at(1, "of.dat"), &info, OF_EXIST);
    q70_arm();
    file = q70_open_file("nothing.dat", &info, OF_REOPEN | OF_READ);
    q70_of_line("reopen", file, GetLastError(), &info);
    if (file != HFILE_ERROR) {
        _lclose(file);
    }
    SetCurrentDirectoryA(q70_original[0] != '\0' ? q70_original : "C:\\");
    q70_remove("of.dat");
    q70_remove("Q70SRCH.TXT");
    q70_remove("Q70FIO.EXE");
}

static void q70_huge_calls(void)
{
    HFILE file;

    if (q70_hread == NULL || q70_hwrite == NULL) {
        return;
    }
    file = _lcreat(q70_at(0, "hr.dat"), 0);
    if (file == HFILE_ERROR) {
        return;
    }
    q70_arm();
    q70_answer("hwrite5", q70_hwrite(file, "abcde", 5));
    _llseek(file, 0, 0);
    q70_arm();
    q70_answer("hread100", q70_hread(file, q70_data, 100));
    q70_arm();
    q70_answer("hread_eof", q70_hread(file, q70_data, 4));
    q70_arm();
    q70_answer("hread_zero", q70_hread(file, q70_data, 0));
    _lclose(file);
    q70_arm();
    q70_answer("hread_bad", q70_hread(Q70_BAD_HFILE, q70_data, 4));
    probe_start("hsize");
    probe_s32("size", (long) q70_size_of("hr.dat"));
    probe_end();
    q70_remove("hr.dat");
}

static void q70_lfile(void)
{
    probe_phase("lfile");
    q70_lopen_matrix();
    q70_lcreat_phase();
    q70_write_nothing("lwrite_at4", 4, 0);
    q70_write_nothing("lwrite_at20", 20, 0);
    q70_write_nothing("lwrite_at10", 10, 0);
    q70_write_nothing("hwrite_at4", 4, 1);
    q70_write_nothing("writefile_at4", 4, 2);
    q70_write_nothing("writefile_at20", 20, 2);
    q70_lfile_errors();
    q70_openfile_phase();
    q70_huge_calls();
}

/* ---- nul ------------------------------------------------------------------- */

static void q70_nul(void)
{
    HANDLE file;
    HANDLE input;
    HFILE old;
    DWORD mode = 0;
    BOOL console;

    probe_phase("nul");
    file = q70_open("nul_r", "NUL", GENERIC_READ, Q70_SHARE_ALL, OPEN_EXISTING, 0);
    if (file != INVALID_HANDLE_VALUE) {
        probe_start("nultype");
        probe_u32("type", GetFileType(file));
        probe_s32("size", (long) GetFileSize(file, NULL));
        probe_end();
        q70_read("nul10", file, 10);
        q70_read("nul0", file, 0);
        q70_arm();
        q70_answer("nul_seek", (long) SetFilePointer(file, 5, NULL, FILE_BEGIN));
        q70_write("nul_w_on_r", file, "ab", 2);
        CloseHandle(file);
    }
    q70_arm();
    old = _lopen("NUL", OF_READ);
    q70_answer("nul_lopen", (long) (old != HFILE_ERROR));
    if (old != HFILE_ERROR) {
        BYTE eight[8];

        q70_arm();
        q70_answer("nul_lread", (long) _lread(old, eight, 8));
        _lclose(old);
    }
    /* Standard input: NUL under TSTRUN. A console is never read, as nothing
     * would end the wait. */
    input = GetStdHandle(STD_INPUT_HANDLE);
    console = GetConsoleMode(input, &mode);
    probe_start("stdin");
    probe_u32("type", GetFileType(input));
    probe_u32("console", console != 0);
    probe_end();
    if (!console && input != INVALID_HANDLE_VALUE && input != NULL) {
        q70_read("stdin10", input, 10);
    }
}

/* ---- ftimes ---------------------------------------------------------------- */

static void q70_compare_times(const char *label, const char *path)
{
    FILETIME found[3];
    FILETIME held[3];
    BOOL have_found;
    BOOL have_held;

    have_found = q70_found_times(path, found);
    have_held = q70_handle_times(path, held);
    probe_start("tcmp");
    probe_str("f", label);
    probe_u32("find", have_found != 0);
    probe_u32("get", have_held != 0);
    probe_str("c", q70_relation(&found[0], &held[0]));
    probe_str("a", q70_relation(&found[1], &held[1]));
    probe_str("w", q70_relation(&found[2], &held[2]));
    probe_end();
}

static void q70_ftimes(void)
{
    FILETIME file_times[3];
    FILETIME dir_times[3];
    FILETIME dot_times[3];
    FILETIME up_times[3];
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD index;

    probe_phase("ftimes");
    q70_make("ft.dat", 10);
    q70_arm();
    q70_answer("set", (long) q70_set_times("ft.dat", &q70_fixed[1], &q70_fixed[2], &q70_fixed[0]));
    q70_found_times(q70_at(0, "ft.dat"), file_times);
    q70_time_line("file", "c", &file_times[0]);
    q70_time_line("file", "a", &file_times[1]);
    q70_time_line("file", "w", &file_times[2]);
    q70_compare_times("file", q70_at(0, "ft.dat"));

    /* A directory against its own "." and ".." entries. */
    CreateDirectoryA(q70_at(0, "ftdir"), NULL);
    q70_found_times(q70_at(0, "ftdir"), dir_times);
    probe_zero(dot_times, sizeof(dot_times));
    probe_zero(up_times, sizeof(up_times));
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(q70_at(0, "ftdir\\*.*"), &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (lstrcmpA(found.cFileName, ".") == 0) {
                q70_copy_time(&dot_times[0], &found.ftCreationTime);
                q70_copy_time(&dot_times[1], &found.ftLastAccessTime);
                q70_copy_time(&dot_times[2], &found.ftLastWriteTime);
            } else if (lstrcmpA(found.cFileName, "..") == 0) {
                q70_copy_time(&up_times[0], &found.ftCreationTime);
                q70_copy_time(&up_times[1], &found.ftLastAccessTime);
                q70_copy_time(&up_times[2], &found.ftLastWriteTime);
            }
            probe_zero(&found, sizeof(found));
        } while (FindNextFileA(find, &found));
        FindClose(find);
    }
    for (index = 0; index < 3; index++) {
        probe_start("dtime");
        probe_str("k", index == 0 ? "c" : (index == 1 ? "a" : "w"));
        probe_str("dot_dir", q70_relation(&dot_times[index], &dir_times[index]));
        probe_str("up_dir", q70_relation(&up_times[index], &dir_times[index]));
        probe_u32("dot_zero", dot_times[index].dwHighDateTime == 0);
        probe_u32("up_zero", up_times[index].dwHighDateTime == 0);
        probe_end();
    }
    q70_compare_times("dir", q70_at(0, "ftdir"));
    RemoveDirectoryA(q70_at(0, "ftdir"));
    q70_remove("ft.dat");
}

/* ---- flags ----------------------------------------------------------------- */

static void q70_flag_file(const char *label, DWORD flags)
{
    HANDLE file;

    q70_remove("fl.dat");
    file = q70_open(label, q70_at(1, "fl.dat"), Q70_RW, 0, CREATE_ALWAYS, flags);
    if (file != INVALID_HANDLE_VALUE) {
        q70_write(label, file, "abc", 3);
        CloseHandle(file);
    }
    q70_exists(label, "fl.dat");
}

static void q70_overlapped(void)
{
    OVERLAPPED overlapped;
    HANDLE file;
    DWORD got;
    DWORD error;
    DWORD waited;
    BOOL done;

    q70_make("ov.dat", 10);
    file = q70_open("overlapped", q70_at(1, "ov.dat"), Q70_RW, Q70_SHARE_ALL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED);
    if (file != INVALID_HANDLE_VALUE) {
        probe_zero(&overlapped, sizeof(overlapped));
        overlapped.Offset = 2;
        probe_zero(q70_data, 16);
        got = 0xFFFF;
        q70_arm();
        done = ReadFile(file, q70_data, 4, &got, &overlapped);
        error = GetLastError();
        waited = 0xFFFF;
        if (!done && error == ERROR_IO_PENDING) {
            waited = WaitForSingleObject(file, 2000);
        }
        probe_start("ovread");
        probe_str("f", "ov_handle");
        probe_u32("ok", done != 0);
        probe_u32("n", got);
        q70_err_as("err", error);
        probe_str("b", q70_hex(q70_data, got <= 4 ? got : 0));
        probe_end();
        probe_start("ovst");
        probe_str("f", "ov_handle");
        probe_hex("st", overlapped.Internal);
        probe_u32("xfer", overlapped.InternalHigh);
        probe_hex("wait", waited);
        probe_end();
        q70_position("ov_after", file);
        q70_read("ov_nolap", file, 4);
        probe_zero(&overlapped, sizeof(overlapped));
        overlapped.Offset = 8;
        got = 0xFFFF;
        q70_arm();
        done = WriteFile(file, "xy", 2, &got, &overlapped);
        error = GetLastError();
        if (!done && error == ERROR_IO_PENDING) {
            WaitForSingleObject(file, 2000);
        }
        probe_start("ovwrite");
        probe_u32("ok", done != 0);
        probe_u32("n", got);
        q70_err_as("err", error);
        probe_s32("size", (long) GetFileSize(file, NULL));
        probe_end();
        CloseHandle(file);
    }
    /* An OVERLAPPED given to a handle opened without the flag. */
    file = q70_open("plain", q70_at(1, "ov.dat"), Q70_RW, Q70_SHARE_ALL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL);
    if (file != INVALID_HANDLE_VALUE) {
        probe_zero(&overlapped, sizeof(overlapped));
        overlapped.Offset = 5;
        probe_zero(q70_data, 16);
        got = 0xFFFF;
        q70_arm();
        done = ReadFile(file, q70_data, 3, &got, &overlapped);
        error = GetLastError();
        if (!done && error == ERROR_IO_PENDING) {
            WaitForSingleObject(file, 2000);
        }
        probe_start("ovread");
        probe_str("f", "plain_handle");
        probe_u32("ok", done != 0);
        probe_u32("n", got);
        q70_err_as("err", error);
        probe_str("b", q70_hex(q70_data, got <= 3 ? got : 0));
        probe_end();
        probe_start("ovst");
        probe_str("f", "plain_handle");
        probe_hex("st", overlapped.Internal);
        probe_u32("xfer", overlapped.InternalHigh);
        probe_end();
        q70_position("plain_after", file);
        CloseHandle(file);
    }
    q70_remove("ov.dat");
}

static void q70_no_buffering(void)
{
    HANDLE file;
    BYTE *aligned;

    aligned = q70_data + ((512 - ((DWORD) q70_data & 511)) & 511);
    q70_remove("nb.dat");
    file = q70_open("nobuf", q70_at(1, "nb.dat"), Q70_RW, 0, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL | FILE_FLAG_NO_BUFFERING);
    if (file != INVALID_HANDLE_VALUE) {
        q70_write("nobuf3", file, "abc", 3);
        q70_arm();
        q70_answer("nobuf_seek0", (long) SetFilePointer(file, 0, NULL, FILE_BEGIN));
        q70_write("nobuf512", file, (const char *) aligned, 512);
        q70_arm();
        q70_answer("nobuf_seek3", (long) SetFilePointer(file, 3, NULL, FILE_BEGIN));
        q70_read("nobuf_read2", file, 2);
        CloseHandle(file);
    }
    q70_exists("nobuf", "nb.dat");
    q70_remove("nb.dat");
}

static void q70_flags(void)
{
    HANDLE file;
    HANDLE second;
    HANDLE template_file;
    BY_HANDLE_FILE_INFORMATION info;

    probe_phase("flags");
    /* FILE_FLAG_DELETE_ON_CLOSE alone, with a second handle, on an old file. */
    q70_remove("doc.dat");
    file = q70_open("doc", q70_at(1, "doc.dat"), Q70_RW, Q70_SHARE_ALL, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE);
    if (file != INVALID_HANDLE_VALUE) {
        q70_write("doc", file, "abc", 3);
        q70_exists("doc_open", "doc.dat");
        CloseHandle(file);
    }
    q70_exists("doc_closed", "doc.dat");
    q70_remove("doc.dat");
    file = q70_open("doc2", q70_at(1, "doc.dat"), Q70_RW, Q70_SHARE_ALL, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE);
    second = q70_open("doc2_second", q70_at(1, "doc.dat"), GENERIC_READ, Q70_SHARE_ALL,
                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    q70_close(file);
    q70_exists("doc2_first_closed", "doc.dat");
    q70_close(second);
    q70_exists("doc2_both_closed", "doc.dat");
    q70_remove("doc.dat");
    q70_make("doc.dat", 5);
    file = q70_open("doc_old", q70_at(1, "doc.dat"), GENERIC_READ, Q70_SHARE_ALL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE);
    q70_close(file);
    q70_exists("doc_old_closed", "doc.dat");
    q70_remove("doc.dat");

    q70_overlapped();
    q70_flag_file("through", FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH);
    q70_flag_file("random", FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS);
    q70_flag_file("sequential", FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN);
    q70_flag_file("posix", FILE_ATTRIBUTE_NORMAL | FILE_FLAG_POSIX_SEMANTICS);
    q70_flag_file("temporary", FILE_ATTRIBUTE_TEMPORARY);
    q70_flag_file("temp_hidden", FILE_ATTRIBUTE_TEMPORARY | FILE_ATTRIBUTE_HIDDEN);
    q70_flag_file("none", 0);
    q70_flag_file("compressed", FILE_ATTRIBUTE_NORMAL | FILE_ATTRIBUTE_COMPRESSED);
    q70_flag_file("ro", FILE_ATTRIBUTE_READONLY);
    q70_remove("fl.dat");
    q70_no_buffering();

    /* FILE_FLAG_BACKUP_SEMANTICS on a directory. */
    CreateDirectoryA(q70_at(0, "fdir"), NULL);
    file = q70_open("backup_dir", q70_at(1, "fdir"), GENERIC_READ, Q70_SHARE_ALL, OPEN_EXISTING,
                    FILE_FLAG_BACKUP_SEMANTICS);
    if (file != INVALID_HANDLE_VALUE) {
        probe_zero(&info, sizeof(info));
        q70_arm();
        q70_answer("backup_info", (long) GetFileInformationByHandle(file, &info));
        probe_start("backup");
        probe_hex("attr", info.dwFileAttributes);
        probe_u32("type", GetFileType(file));
        probe_end();
        CloseHandle(file);
    }
    file = q70_open("backup_dir_rw", q70_at(1, "fdir"), Q70_RW, Q70_SHARE_ALL, OPEN_EXISTING,
                    FILE_FLAG_BACKUP_SEMANTICS);
    q70_close(file);
    RemoveDirectoryA(q70_at(0, "fdir"));

    /* A template handle: a hidden, system file, then a bad handle. */
    q70_make("tpl.dat", 4);
    SetFileAttributesA(q70_at(0, "tpl.dat"), FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM);
    template_file = CreateFileA(q70_at(0, "tpl.dat"), GENERIC_READ, Q70_SHARE_ALL, NULL,
                                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    q70_remove("tpl_new.dat");
    q70_arm();
    file = CreateFileA(q70_at(1, "tpl_new.dat"), Q70_RW, 0, NULL, CREATE_NEW,
                       FILE_ATTRIBUTE_NORMAL, template_file);
    q70_answer("template", (long) (file != INVALID_HANDLE_VALUE));
    q70_close(file);
    q70_exists("template", "tpl_new.dat");
    q70_remove("tpl_new.dat");
    q70_arm();
    file = CreateFileA(q70_at(1, "tpl_new.dat"), Q70_RW, 0, NULL, CREATE_NEW,
                       FILE_ATTRIBUTE_NORMAL, Q70_BAD_HANDLE);
    q70_answer("template_bad", (long) (file != INVALID_HANDLE_VALUE));
    q70_close(file);
    q70_exists("template_bad", "tpl_new.dat");
    q70_arm();
    file = CreateFileA(q70_at(0, "tpl.dat"), GENERIC_READ, Q70_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, template_file);
    q70_answer("template_open", (long) (file != INVALID_HANDLE_VALUE));
    q70_close(file);
    q70_close(template_file);
    q70_remove("tpl_new.dat");
    q70_remove("tpl.dat");
}

/* ---- dup ------------------------------------------------------------------- */

static void q70_inherit(const char *label, BOOL inheritable)
{
    SECURITY_ATTRIBUTES security;
    PROCESS_INFORMATION process;
    char arguments[48];
    HANDLE file;
    DWORD waited;
    DWORD code = 0xFFFFFFFF;
    DWORD length;

    security.nLength = sizeof(security);
    security.lpSecurityDescriptor = NULL;
    security.bInheritHandle = inheritable;
    file = CreateFileA(q70_at(0, "dup.dat"), GENERIC_READ, Q70_SHARE_ALL, &security,
                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    SetFilePointer(file, 2, NULL, FILE_BEGIN);
    lstrcpyA(arguments, Q70_READER " " Q70_HANDLE " ");
    length = (DWORD) lstrlenA(arguments);
    probe_format_hex(arguments, length, (DWORD) file);
    probe_start("spawn");
    probe_str("c", label);
    probe_end();
    if (!probe_spawn_self(arguments, &process)) {
        probe_start("spawned");
        probe_str("c", label);
        probe_u32("ok", 0);
        probe_u32("err", GetLastError());
        probe_end();
        CloseHandle(file);
        return;
    }
    waited = WaitForSingleObject(process.hProcess, Q70_WAIT_MS);
    if (waited != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 0xDEAD);
        WaitForSingleObject(process.hProcess, Q70_WAIT_MS);
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    probe_start("inh");
    probe_str("c", label);
    probe_u32("stopped", waited != WAIT_OBJECT_0);
    probe_hex("code", code);
    probe_s32("pos", (long) SetFilePointer(file, 0, NULL, FILE_CURRENT));
    probe_end();
    CloseHandle(file);
}

static void q70_dup(void)
{
    HANDLE file;
    HANDLE copy = INVALID_HANDLE_VALUE;
    HANDLE reader = INVALID_HANDLE_VALUE;
    HANDLE third;
    BOOL done;

    probe_phase("dup");
    q70_make("dup.dat", 26);
    file = q70_open("dup", q70_at(1, "dup.dat"), Q70_RW, Q70_SHARE_ALL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL);
    if (file != INVALID_HANDLE_VALUE) {
        q70_arm();
        done = DuplicateHandle(GetCurrentProcess(), file, GetCurrentProcess(), &copy, 0, FALSE,
                               DUPLICATE_SAME_ACCESS);
        q70_answer("duplicate", (long) done);
        if (done) {
            q70_read("orig3", file, 3);
            q70_position("dup_after_orig", copy);
            q70_read("dup2", copy, 2);
            q70_position("orig_after_dup", file);
            q70_arm();
            q70_answer("lock_orig", (long) LockFile(file, 10, 0, 5, 0));
            SetFilePointer(copy, 10, NULL, FILE_BEGIN);
            q70_read("dup_locked", copy, 4);
            third = CreateFileA(q70_at(0, "dup.dat"), GENERIC_READ, Q70_SHARE_ALL, NULL,
                                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
            if (third != INVALID_HANDLE_VALUE) {
                SetFilePointer(third, 10, NULL, FILE_BEGIN);
                q70_read("other_locked", third, 4);
            }
            q70_arm();
            q70_answer("unlock_dup", (long) UnlockFile(copy, 10, 0, 5, 0));
            q70_arm();
            q70_answer("unlock_orig", (long) UnlockFile(file, 10, 0, 5, 0));
            q70_arm();
            q70_answer("lock_dup", (long) LockFile(copy, 20, 0, 3, 0));
            q70_arm();
            q70_answer("close_orig", (long) CloseHandle(file));
            file = INVALID_HANDLE_VALUE;
            SetFilePointer(copy, 0, NULL, FILE_BEGIN);
            q70_read("dup_alone", copy, 2);
            q70_arm();
            q70_answer("close_dup", (long) CloseHandle(copy));
            copy = INVALID_HANDLE_VALUE;
            if (third != INVALID_HANDLE_VALUE) {
                SetFilePointer(third, 20, NULL, FILE_BEGIN);
                q70_read("after_lock_closed", third, 3);
                CloseHandle(third);
            }
        }
        q70_close(file);
    }
    /* A duplicate asking for less access than its source. */
    file = CreateFileA(q70_at(0, "dup.dat"), Q70_RW, Q70_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        q70_arm();
        done = DuplicateHandle(GetCurrentProcess(), file, GetCurrentProcess(), &reader,
                               GENERIC_READ, FALSE, 0);
        q70_answer("dup_read", (long) done);
        if (done) {
            q70_write("dup_read_w", reader, "zz", 2);
            CloseHandle(reader);
        }
        q70_arm();
        done = DuplicateHandle(GetCurrentProcess(), file, GetCurrentProcess(), &reader, 0, FALSE,
                               DUPLICATE_SAME_ACCESS | DUPLICATE_CLOSE_SOURCE);
        q70_answer("dup_close_src", (long) done);
        q70_arm();
        q70_answer("src_after", (long) CloseHandle(file));
        if (done) {
            CloseHandle(reader);
        }
    }
    q70_inherit("inherit", TRUE);
    q70_inherit("private", FALSE);
    q70_remove("dup.dat");
}

/* ---- map ------------------------------------------------------------------- */

static void q70_mapping(const char *label, const char *name, DWORD access, DWORD protect,
                        DWORD size)
{
    HANDLE file;
    HANDLE mapping;
    DWORD error;

    file = CreateFileA(q70_at(0, name), access, Q70_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    q70_arm();
    mapping = CreateFileMappingA(file, NULL, protect, 0, size, NULL);
    error = GetLastError();
    probe_start("mp");
    probe_str("c", label);
    probe_u32("ok", mapping != NULL);
    q70_err_as("err", error);
    probe_s32("size", (long) GetFileSize(file, NULL));
    probe_end();
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    CloseHandle(file);
    probe_start("mpsize");
    probe_str("c", label);
    probe_s32("size", (long) q70_size_of(name));
    probe_end();
}

static void q70_view_byte(const char *label, const BYTE *view, DWORD offset)
{
    probe_start("vb");
    probe_str("c", label);
    if (view != NULL && !IsBadReadPtr(view + offset, 1)) {
        probe_str("b", q70_hex(view + offset, 1));
    } else {
        probe_str("b", "bad");
    }
    probe_end();
}

static void q70_map(void)
{
    MEMORY_BASIC_INFORMATION memory;
    HANDLE file;
    HANDLE again;
    HANDLE mapping;
    BYTE *view = NULL;
    DWORD error;
    DWORD got;

    probe_phase("map");
    q70_make("map.dat", 100);
    file = q70_open("map", q70_at(1, "map.dat"), Q70_RW, Q70_SHARE_ALL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL);
    if (file != INVALID_HANDLE_VALUE) {
        q70_arm();
        mapping = CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL);
        error = GetLastError();
        probe_start("mp");
        probe_str("c", "size0");
        probe_u32("ok", mapping != NULL);
        q70_err_as("err", error);
        probe_s32("size", (long) GetFileSize(file, NULL));
        probe_end();
        if (mapping != NULL) {
            q70_arm();
            view = (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0);
            q70_answer("view", (long) (view != NULL));
        }
        if (view != NULL) {
            probe_zero(&memory, sizeof(memory));
            VirtualQuery(view, &memory, sizeof(memory));
            probe_start("vq");
            probe_hex("region", memory.RegionSize);
            probe_hex("prot", memory.Protect);
            probe_hex("state", memory.State);
            probe_hex("type", memory.Type);
            probe_end();
            probe_start("vbytes");
            probe_str("b", q70_hex(view, 4));
            probe_u32("tail_zero", !IsBadReadPtr(view + 100, 1) && view[100] == 0);
            probe_end();
            view[10] = 'X';
            SetFilePointer(file, 10, NULL, FILE_BEGIN);
            q70_read("view_to_read", file, 1);
            again = CreateFileA(q70_at(0, "map.dat"), GENERIC_READ, Q70_SHARE_ALL, NULL,
                                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
            if (again != INVALID_HANDLE_VALUE) {
                SetFilePointer(again, 10, NULL, FILE_BEGIN);
                q70_read("view_to_other", again, 1);
            }
            SetFilePointer(file, 20, NULL, FILE_BEGIN);
            WriteFile(file, "Y", 1, &got, NULL);
            q70_view_byte("write_to_view", view, 20);
            q70_arm();
            q70_answer("flush_view", (long) FlushViewOfFile(view, 0));
            if (again != INVALID_HANDLE_VALUE) {
                SetFilePointer(again, 10, NULL, FILE_BEGIN);
                q70_read("flushed_other", again, 1);
                CloseHandle(again);
            }
            /* What the file may and may not do while it is mapped. */
            q70_arm();
            q70_answer("del_mapped", (long) DeleteFileA(q70_at(1, "map.dat")));
            q70_arm();
            again = CreateFileA(q70_at(1, "map.dat"), Q70_RW, Q70_SHARE_ALL, NULL, CREATE_ALWAYS,
                                FILE_ATTRIBUTE_NORMAL, NULL);
            q70_answer("always_mapped", (long) (again != INVALID_HANDLE_VALUE));
            q70_close(again);
            probe_start("mapsize");
            probe_s32("size", (long) GetFileSize(file, NULL));
            probe_end();
            SetFilePointer(file, 50, NULL, FILE_BEGIN);
            q70_arm();
            q70_answer("shrink_mapped", (long) SetEndOfFile(file));
            probe_start("mapsize");
            probe_s32("size", (long) GetFileSize(file, NULL));
            probe_end();
            q70_arm();
            q70_answer("close_file", (long) CloseHandle(file));
            file = INVALID_HANDLE_VALUE;
            q70_view_byte("after_file_closed", view, 0);
            q70_arm();
            q70_answer("unmap", (long) UnmapViewOfFile(view));
        }
        if (mapping != NULL) {
            q70_arm();
            q70_answer("close_map", (long) CloseHandle(mapping));
        }
        q70_close(file);
    }
    q70_exists("map_after", "map.dat");
    q70_remove("map.dat");

    q70_make("map2.dat", 100);
    q70_mapping("grow", "map2.dat", Q70_RW, PAGE_READWRITE, 8192);
    q70_make("map2.dat", 100);
    q70_mapping("grow_ro", "map2.dat", GENERIC_READ, PAGE_READONLY, 8192);
    q70_make("map2.dat", 0);
    q70_mapping("empty", "map2.dat", Q70_RW, PAGE_READWRITE, 0);
    q70_mapping("empty_4k", "map2.dat", Q70_RW, PAGE_READWRITE, 4096);
    q70_make("map2.dat", 100);
    q70_mapping("r_rw", "map2.dat", GENERIC_READ, PAGE_READWRITE, 0);
    q70_mapping("r_ro", "map2.dat", GENERIC_READ, PAGE_READONLY, 0);
    q70_mapping("r_wc", "map2.dat", GENERIC_READ, PAGE_WRITECOPY, 0);
    q70_mapping("w_ro", "map2.dat", GENERIC_WRITE, PAGE_READONLY, 0);
    q70_mapping("w_rw", "map2.dat", GENERIC_WRITE, PAGE_READWRITE, 0);
    q70_mapping("bad_prot", "map2.dat", Q70_RW, PAGE_EXECUTE, 0);
    q70_remove("map2.dat");

    /* A view asking for more than its mapping allows. */
    q70_make("map3.dat", 100);
    file = CreateFileA(q70_at(0, "map3.dat"), GENERIC_READ, Q70_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        mapping = CreateFileMappingA(file, NULL, PAGE_READONLY, 0, 0, NULL);
        if (mapping != NULL) {
            q70_arm();
            view = (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0);
            q70_answer("view_write_on_ro", (long) (view != NULL));
            if (view != NULL) {
                UnmapViewOfFile(view);
            }
            q70_arm();
            view = (BYTE *) MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
            q70_answer("view_read_on_ro", (long) (view != NULL));
            if (view != NULL) {
                q70_view_byte("ro_view", view, 1);
                UnmapViewOfFile(view);
            }
            q70_arm();
            view = (BYTE *) MapViewOfFile(mapping, FILE_MAP_READ, 0, 4096, 0);
            q70_answer("view_off4k", (long) (view != NULL));
            if (view != NULL) {
                UnmapViewOfFile(view);
            }
            q70_arm();
            view = (BYTE *) MapViewOfFile(mapping, FILE_MAP_READ, 0, 0x10000, 0);
            q70_answer("view_off64k", (long) (view != NULL));
            if (view != NULL) {
                UnmapViewOfFile(view);
            }
            CloseHandle(mapping);
        }
        CloseHandle(file);
    }
    q70_remove("map3.dat");
}

/* ---- temp ------------------------------------------------------------------ */

static void q70_temp_file(const char *label, const char *path, const char *prefix, UINT unique)
{
    UINT answer;
    DWORD error;
    DWORD length;
    const char *tail;
    DWORD index;

    q70_buffer[0] = '\0';
    q70_arm();
    answer = q70_temp_name(path, prefix, unique, q70_buffer);
    error = GetLastError();
    tail = q70_buffer;
    for (index = 0; q70_buffer[index] != '\0'; index++) {
        if (q70_buffer[index] == '\\') {
            tail = q70_buffer + index + 1;
        }
    }
    length = (DWORD) lstrlenA(q70_buffer);
    probe_start("tf");
    probe_str("c", label);
    probe_hex("r", unique != 0 ? answer : (answer != 0));
    q70_err_as("err", error);
    if (unique != 0) {
        probe_u32("len", length);
    } else {
        probe_u32("named", length != 0);
    }
    probe_u32("made", length != 0 && GetFileAttributesA(q70_buffer) != 0xFFFFFFFF);
    probe_str("t", unique != 0 && tail[0] != '\0' ? tail : "-");
    probe_end();
    if (unique == 0 && length != 0) {
        /* A number of its own choosing: the name on a line of its own. */
        probe_start("tfm");
        probe_str("c", label);
        probe_hex("r", answer);
        probe_str("t", tail);
        probe_end();
    }
    if (length != 0) {
        if (unique != 0) {
            q70_path_line(label, q70_buffer);
        }
        SetFileAttributesA(q70_buffer, FILE_ATTRIBUTE_NORMAL);
        DeleteFileA(q70_buffer);
    }
}

static void q70_search(const char *label, const char *path, const char *name,
                       const char *extension, DWORD size)
{
    char *part = (char *) 1;
    DWORD answer;
    DWORD error;

    q70_buffer[0] = '\0';
    q70_arm();
    answer = q70_search_path(path, name, extension, size, q70_buffer, &part);
    error = GetLastError();
    probe_start("sp");
    probe_str("c", label);
    probe_u32("cap", size);
    probe_u32("r", answer);
    q70_err_as("err", error);
    if (part == (char *) 1) {
        probe_str("part", "unset");
    } else if (part == NULL) {
        probe_str("part", "null");
    } else if (part >= q70_buffer && part < q70_buffer + Q70_PATH_CAP) {
        probe_u32("part", (DWORD) (part - q70_buffer));
    } else {
        probe_str("part", "other");
    }
    probe_end();
    if (answer != 0 && answer < size) {
        q70_path_line(label, q70_buffer);
    }
}

/* Get{Windows,System}DirectoryA with a buffer of @p size: the answer, and how
 * many characters the buffer then holds. */
static void q70_directory(const char *label, Q70Directory call, UINT size)
{
    UINT answer;
    DWORD error;
    DWORD index;

    for (index = 0; index < 16; index++) {
        q70_buffer[index] = '#';
    }
    q70_buffer[16] = '\0';
    q70_arm();
    answer = call(size != 0 ? q70_buffer : NULL, size);
    error = GetLastError();
    for (index = 0; index < Q70_PATH_CAP - 1 && q70_buffer[index] != '\0'; index++) {
    }
    probe_start("dir");
    probe_str("c", label);
    probe_u32("cap", size);
    probe_u32("r", answer);
    q70_err_as("err", error);
    probe_u32("held", index);
    probe_u32("first", (BYTE) q70_buffer[0]);
    probe_end();
}

static void q70_directories(const char *label, Q70Directory call)
{
    char path[MAX_PATH];
    UINT length;

    path[0] = '\0';
    length = call(path, MAX_PATH);
    /* The machine's own directory: a line of its own. */
    probe_start("dirm");
    probe_str("c", label);
    probe_u32("r", length);
    probe_str("p", path);
    probe_end();
    if (length == 0 || length >= MAX_PATH) {
        return;
    }
    q70_directory(label, call, 0);
    q70_directory(label, call, 1);
    q70_directory(label, call, length);
    q70_directory(label, call, length + 1);
    q70_directory(label, call, MAX_PATH);
}

static void q70_temp(void)
{
    DWORD answer;
    DWORD error;
    DWORD needed;

    probe_phase("temp");
    if (q70_temp_path != NULL) {
        q70_buffer[0] = '\0';
        q70_arm();
        answer = q70_temp_path(MAX_PATH, q70_buffer);
        error = GetLastError();
        probe_start("tp");
        probe_u32("ok", answer != 0 && answer < MAX_PATH);
        q70_err_as("err", error);
        probe_u32("slash", answer != 0 && answer < MAX_PATH && q70_buffer[answer - 1] == '\\');
        probe_u32("colon", q70_buffer[0] != '\0' && q70_buffer[1] == ':');
        probe_end();
        probe_start("tpm");
        probe_u32("r", answer);
        probe_u32("drive", (BYTE) q70_buffer[0]);
        probe_end();
        q70_arm();
        needed = q70_temp_path(0, NULL);
        error = GetLastError();
        probe_start("tp0");
        probe_s32("more", (long) (needed - answer));
        q70_err_as("err", error);
        probe_end();
        /* Three characters offered, in a buffer of 300 in case more are written. */
        lstrcpyA(q70_text, "xxxxxxxx");
        q70_arm();
        needed = q70_temp_path(3, q70_text);
        error = GetLastError();
        probe_start("tp3");
        probe_s32("more", (long) (needed - answer));
        q70_err_as("err", error);
        probe_u32("first", (BYTE) q70_text[0]);
        probe_u32("held", (DWORD) lstrlenA(q70_text));
        probe_end();
    }
    if (q70_temp_name != NULL) {
        SetCurrentDirectoryA(Q70_WORK);
        q70_temp_file("own", Q70_WORK, "Q70", 0);
        q70_temp_file("given", Q70_WORK, "Q70", 0x1234);
        q70_temp_file("hexcase", Q70_WORK, "Q70", 0xABCD);
        q70_temp_file("small", Q70_WORK, "Q70", 0x5);
        q70_temp_file("wide", Q70_WORK, "Q70", 0x12345);
        q70_temp_file("prefix7", Q70_WORK, "Q70LONG", 0x12);
        q70_temp_file("prefix0", Q70_WORK, "", 0x12);
        q70_temp_file("prefix_lc", Q70_WORK, "abc", 0x12);
        q70_temp_file("slash", Q70_WORK "\\", "Q70", 0x12);
        q70_temp_file("dot", ".", "Q70", 0x12);
        q70_temp_file("dot_own", ".", "Q70", 0);
        q70_temp_file("nodir", Q70_WORK "\\nodir", "Q70", 0x12);
        SetCurrentDirectoryA(q70_original[0] != '\0' ? q70_original : "C:\\");
    }
    if (q70_search_path != NULL) {
        q70_make("Q70SP.TXT", 3);
        q70_make("Q70FIO.EXE", 1);
        SetCurrentDirectoryA(Q70_WORK);
        q70_search("cwd", NULL, "Q70SP.TXT", NULL, MAX_PATH);
        q70_search("ext", NULL, "Q70SP", ".TXT", MAX_PATH);
        q70_search("ext_ignored", NULL, "Q70SP.TXT", ".DAT", MAX_PATH);
        q70_search("no_ext", NULL, "Q70SP", NULL, MAX_PATH);
        q70_search("ext_nodot", NULL, "Q70SP", "TXT", MAX_PATH);
        q70_search("app_or_cwd", NULL, "Q70FIO.EXE", NULL, MAX_PATH);
        q70_search("missing", NULL, "Q70NONE.TXT", NULL, MAX_PATH);
        q70_search("given", Q70_WORK, "Q70SP.TXT", NULL, MAX_PATH);
        q70_search("given_none", Q70_WORK, "NOTEPAD.EXE", NULL, MAX_PATH);
        q70_search("given_dot", ".", "Q70SP.TXT", NULL, MAX_PATH);
        q70_search("full", NULL, Q70_WORK "\\Q70SP.TXT", NULL, MAX_PATH);
        q70_search("relative", NULL, ".\\Q70SP.TXT", NULL, MAX_PATH);
        q70_search("short5", NULL, "Q70SP.TXT", NULL, 5);
        q70_search("exact", NULL, "Q70SP.TXT", NULL, 21);
        q70_search("exact1", NULL, "Q70SP.TXT", NULL, 22);
        /* Found where Windows keeps them: the paths are the machine's. */
        q70_search("windows", NULL, "NOTEPAD.EXE", NULL, MAX_PATH);
        q70_search("windows_ext", NULL, "NOTEPAD", ".EXE", MAX_PATH);
        q70_search("system", NULL, "KERNEL32.DLL", NULL, MAX_PATH);
        SetCurrentDirectoryA(q70_original[0] != '\0' ? q70_original : "C:\\");
        q70_remove("Q70SP.TXT");
        q70_remove("Q70FIO.EXE");
    }
    if (q70_windows_dir != NULL) {
        q70_directories("windows", q70_windows_dir);
    }
    if (q70_system_dir != NULL) {
        q70_directories("system", q70_system_dir);
    }
}

/* ---- busy ------------------------------------------------------------------ */

/* One call on a file in use: its answer and last error. */
static void q70_use(const char *what, const char *op, long result)
{
    DWORD error = GetLastError();

    probe_start("use");
    probe_str("c", what);
    probe_str("op", op);
    probe_s32("r", result);
    q70_err_as("err", error);
    probe_end();
}

static void q70_use_open(const char *what, const char *op, const char *name, DWORD access,
                         DWORD share)
{
    HANDLE file;

    q70_arm();
    file = CreateFileA(q70_at(1, name), access, share, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                       NULL);
    q70_use(what, op, (long) (file != INVALID_HANDLE_VALUE));
    q70_close(file);
}

static void q70_in_use(const char *what, const char *name)
{
    q70_arm();
    q70_use(what, "delete", (long) DeleteFileA(q70_at(1, name)));
    q70_exists(what, name);
    q70_arm();
    q70_use(what, "move", (long) MoveFileA(q70_at(1, name), q70_at(2, "MOVED.BIN")));
    if (GetFileAttributesA(q70_at(1, "MOVED.BIN")) != 0xFFFFFFFF) {
        q70_arm();
        q70_use(what, "move_back", (long) MoveFileA(q70_at(1, "MOVED.BIN"), q70_at(2, name)));
    }
    q70_use_open(what, "open_w", name, GENERIC_WRITE, Q70_SHARE_ALL);
    q70_use_open(what, "open_r_excl", name, GENERIC_READ, 0);
    q70_use_open(what, "open_r_share_r", name, GENERIC_READ, FILE_SHARE_READ);
    q70_use_open(what, "open_r_share_rw", name, GENERIC_READ, Q70_SHARE_ALL);
    q70_use_open(what, "open_rw_share_rw", name, Q70_RW, Q70_SHARE_ALL);
    q70_arm();
    q70_use(what, "readonly", (long) SetFileAttributesA(q70_at(1, name), FILE_ATTRIBUTE_READONLY));
    SetFileAttributesA(q70_at(1, name), FILE_ATTRIBUTE_NORMAL);
}

static void q70_busy(void)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    char command[MAX_PATH + 32];
    HANDLE up;
    HANDLE go;
    HMODULE module;
    DWORD copied;
    DWORD waited;
    DWORD code = 0xFFFFFFFF;
    DWORD error;
    BOOL started;

    probe_phase("busy");
    GetModuleFileNameA(NULL, q70_buffer, MAX_PATH);
    copied = q70_copy_file(q70_buffer, q70_at(0, "RUN.EXE"));
    probe_start("copy");
    probe_str("f", "exe");
    probe_u32("ok", copied != 0);
    probe_end();
    up = CreateEventA(NULL, FALSE, FALSE, Q70_UP);
    go = CreateEventA(NULL, FALSE, FALSE, Q70_GO);
    if (copied != 0 && up != NULL && go != NULL) {
        lstrcpyA(command, "\"");
        lstrcatA(command, q70_at(0, "RUN.EXE"));
        lstrcatA(command, "\" " Q70_LINGER);
        probe_zero(&startup, sizeof(startup));
        probe_zero(&process, sizeof(process));
        startup.cb = sizeof(startup);
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
        startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
        q70_arm();
        started = CreateProcessA(q70_at(0, "RUN.EXE"), command, NULL, NULL, TRUE, 0, NULL, NULL,
                                 &startup, &process);
        error = GetLastError();
        probe_start("run");
        probe_u32("ok", started != 0);
        q70_err_as("err", error);
        probe_end();
        if (started) {
            waited = WaitForSingleObject(up, 5000);
            probe_start("up");
            probe_hex("w", waited);
            probe_end();
            q70_in_use("exe", "RUN.EXE");
            SetEvent(go);
            waited = WaitForSingleObject(process.hProcess, Q70_WAIT_MS);
            if (waited != WAIT_OBJECT_0) {
                TerminateProcess(process.hProcess, 0xDEAD);
                WaitForSingleObject(process.hProcess, Q70_WAIT_MS);
            }
            GetExitCodeProcess(process.hProcess, &code);
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            probe_start("ended");
            probe_u32("stopped", waited != WAIT_OBJECT_0);
            probe_hex("code", code);
            probe_end();
            q70_arm();
            q70_answer("exe_after", (long) DeleteFileA(q70_at(1, "RUN.EXE")));
        }
    }
    if (up != NULL) {
        CloseHandle(up);
    }
    if (go != NULL) {
        CloseHandle(go);
    }
    q70_remove("RUN.EXE");
    q70_remove("MOVED.BIN");

    /* A DLL this process has loaded. */
    copied = q70_copy_file(Q70_DLL, q70_at(0, "Q59DLL.DLL"));
    probe_start("copy");
    probe_str("f", "dll");
    probe_u32("ok", copied != 0);
    probe_end();
    if (copied != 0) {
        q70_arm();
        module = LoadLibraryA(q70_at(1, "Q59DLL.DLL"));
        q70_answer("load", (long) (module != NULL));
        if (module != NULL) {
            q70_buffer[0] = '\0';
            GetModuleFileNameA(module, q70_buffer, MAX_PATH);
            q70_path_line("dll_name", q70_buffer);
            q70_in_use("dll", "Q59DLL.DLL");
            q70_arm();
            q70_answer("free", (long) FreeLibrary(module));
            q70_arm();
            q70_answer("dll_after", (long) DeleteFileA(q70_at(1, "Q59DLL.DLL")));
        }
    }
    q70_remove("Q59DLL.DLL");
    q70_remove("MOVED.BIN");
}

/* ---- stamps ---------------------------------------------------------------- */

static void q70_stamp_line(const char *label, const FILETIME *before, const FILETIME *after)
{
    probe_start("stamp");
    probe_str("f", label);
    probe_str("c", q70_relation(&after[0], &before[0]));
    probe_str("a", q70_relation(&after[1], &before[1]));
    probe_str("w", q70_relation(&after[2], &before[2]));
    probe_end();
}

static void q70_stamps(void)
{
    FILETIME before[3];
    FILETIME after[3];
    const FILETIME *old = &q70_fixed[1];
    HANDLE file;
    DWORD got;

    probe_phase("stamps");
    /* The access date: set old, then opened, read and written. */
    q70_make("ac.dat", 10);
    q70_set_times("ac.dat", old, old, old);
    q70_found_times(q70_at(0, "ac.dat"), before);
    file = CreateFileA(q70_at(0, "ac.dat"), GENERIC_READ, Q70_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    q70_close(file);
    q70_found_times(q70_at(0, "ac.dat"), after);
    q70_stamp_line("open_only", before, after);
    file = CreateFileA(q70_at(0, "ac.dat"), GENERIC_READ, Q70_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        ReadFile(file, q70_data, 4, &got, NULL);
        q70_found_times(q70_at(0, "ac.dat"), after);
        q70_stamp_line("read_open", before, after);
        CloseHandle(file);
    }
    q70_found_times(q70_at(0, "ac.dat"), after);
    q70_stamp_line("read_closed", before, after);
    q70_set_times("ac.dat", old, old, old);
    file = CreateFileA(q70_at(0, "ac.dat"), Q70_RW, Q70_SHARE_ALL, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        WriteFile(file, "z", 1, &got, NULL);
        q70_found_times(q70_at(0, "ac.dat"), after);
        q70_stamp_line("write_open", before, after);
        CloseHandle(file);
    }
    q70_found_times(q70_at(0, "ac.dat"), after);
    q70_stamp_line("write_closed", before, after);
    q70_remove("ac.dat");

    /* CREATE_ALWAYS and TRUNCATE_EXISTING over a file with an old creation time. */
    q70_make("cr.dat", 10);
    q70_set_times("cr.dat", old, NULL, NULL);
    q70_found_times(q70_at(0, "cr.dat"), before);
    file = CreateFileA(q70_at(0, "cr.dat"), Q70_RW, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                       NULL);
    q70_close(file);
    q70_found_times(q70_at(0, "cr.dat"), after);
    q70_stamp_line("always", before, after);
    q70_set_times("cr.dat", old, NULL, NULL);
    q70_found_times(q70_at(0, "cr.dat"), before);
    file = CreateFileA(q70_at(0, "cr.dat"), Q70_RW, 0, NULL, TRUNCATE_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    q70_close(file);
    q70_found_times(q70_at(0, "cr.dat"), after);
    q70_stamp_line("truncate", before, after);
    q70_remove("cr.dat");

    /* Tunnelling: deleted, or renamed away, then made again at once. */
    q70_make("tun.dat", 4);
    q70_set_times("tun.dat", old, NULL, NULL);
    q70_found_times(q70_at(0, "tun.dat"), before);
    DeleteFileA(q70_at(0, "tun.dat"));
    q70_make("tun.dat", 4);
    q70_found_times(q70_at(0, "tun.dat"), after);
    q70_stamp_line("tunnel_delete", before, after);
    q70_remove("tun.dat");
    q70_make("Tunnel Long Name.txt", 4);
    q70_set_times("Tunnel Long Name.txt", old, NULL, NULL);
    q70_found_times(q70_at(0, "Tunnel Long Name.txt"), before);
    DeleteFileA(q70_at(0, "Tunnel Long Name.txt"));
    q70_make("Tunnel Long Name.txt", 4);
    q70_found_times(q70_at(0, "Tunnel Long Name.txt"), after);
    q70_stamp_line("tunnel_long", before, after);
    q70_remove("Tunnel Long Name.txt");
    q70_make("tun2.dat", 4);
    q70_set_times("tun2.dat", old, NULL, NULL);
    q70_found_times(q70_at(0, "tun2.dat"), before);
    MoveFileA(q70_at(0, "tun2.dat"), q70_at(1, "tun3.dat"));
    q70_make("tun2.dat", 4);
    q70_found_times(q70_at(0, "tun2.dat"), after);
    q70_stamp_line("tunnel_rename", before, after);
    q70_remove("tun2.dat");
    q70_remove("tun3.dat");

    /* A directory's own times when a file is added to it, 2 s later. */
    CreateDirectoryA(q70_at(0, "stampdir"), NULL);
    q70_found_times(q70_at(0, "stampdir"), before);
    Sleep(2100);
    q70_make("stampdir\\f.txt", 4);
    q70_found_times(q70_at(0, "stampdir"), after);
    q70_stamp_line("dir_add", before, after);
    q70_remove("stampdir\\f.txt");
    q70_found_times(q70_at(0, "stampdir"), after);
    q70_stamp_line("dir_remove", before, after);
    RemoveDirectoryA(q70_at(0, "stampdir"));
}

/* ---- misc ------------------------------------------------------------------ */

static void q70_full(const char *label, const char *name)
{
    char *part = (char *) 1;
    DWORD answer;
    DWORD error;

    q70_buffer[0] = '\0';
    q70_arm();
    answer = GetFullPathNameA(name, MAX_PATH, q70_buffer, &part);
    error = GetLastError();
    probe_start("full");
    probe_str("c", label);
    probe_u32("r", answer);
    q70_err_as("err", error);
    if (part == (char *) 1) {
        probe_str("part", "unset");
    } else if (part == NULL) {
        probe_str("part", "null");
    } else if (part >= q70_buffer && part < q70_buffer + Q70_PATH_CAP) {
        probe_u32("part", (DWORD) (part - q70_buffer));
    } else {
        probe_str("part", "other");
    }
    probe_end();
    if (answer != 0 && answer < MAX_PATH) {
        q70_path_line(label, q70_buffer);
    }
}

static void q70_misc(void)
{
    HANDLE file;

    probe_phase("misc");
    CreateDirectoryA(q70_at(0, "cd"), NULL);
    SetCurrentDirectoryA(q70_at(0, "cd"));
    q70_full("c_dot", "C:.");
    q70_full("c_bare", "C:");
    q70_full("c_dot_x", "C:.\\x");
    q70_full("c_x", "C:x");
    SetCurrentDirectoryA(q70_original[0] != '\0' ? q70_original : "C:\\");
    RemoveDirectoryA(q70_at(0, "cd"));
    q70_make("empty.dat", 0);
    file = CreateFileA(q70_at(0, "empty.dat"), Q70_RW, 0, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        q70_arm();
        q70_answer("end_minus1", (long) SetFilePointer(file, -1, NULL, FILE_END));
        q70_position("after_minus1", file);
        q70_arm();
        q70_answer("cur_minus1", (long) SetFilePointer(file, -1, NULL, FILE_CURRENT));
        q70_position("after_cur", file);
        CloseHandle(file);
    }
    q70_remove("empty.dat");
}

void w95t_entry(void)
{
    BOOL made;
    DWORD error;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    probe_begin(Q70_ID);
    if (probe_has_argument(Q70_READER)) {
        q70_child_reader();
    }
    if (probe_has_argument(Q70_LINGER)) {
        q70_child_linger();
    }
    q70_open_file = (Q70OpenFile) q70_k32("OpenFile");
    q70_hread = (Q70HRead) q70_k32("_hread");
    q70_hwrite = (Q70HWrite) q70_k32("_hwrite");
    q70_temp_path = (Q70TempPath) q70_k32("GetTempPathA");
    q70_temp_name = (Q70TempName) q70_k32("GetTempFileNameA");
    q70_search_path = (Q70SearchPath) q70_k32("SearchPathA");
    q70_windows_dir = (Q70Directory) q70_k32("GetWindowsDirectoryA");
    q70_system_dir = (Q70Directory) q70_k32("GetSystemDirectoryA");
    q70_file_time = (Q70FileTime) q70_k32("GetFileTime");
    q70_original[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, q70_original);
    CreateDirectoryA(Q70_TMP, NULL);
    q70_wipe(Q70_WORK, 0);
    q70_arm();
    made = CreateDirectoryA(Q70_WORK, NULL);
    error = GetLastError();
    probe_start("work");
    probe_u32("made", made != 0);
    q70_err_as("err", error);
    probe_end();
    probe_check(made, "work directory");
    if (made) {
        q70_lfile();
        q70_nul();
        q70_ftimes();
        q70_flags();
        q70_dup();
        q70_map();
        q70_temp();
        q70_busy();
        q70_stamps();
        q70_misc();
        probe_phase("cleanup");
        if (q70_original[0] != '\0') {
            SetCurrentDirectoryA(q70_original);
        }
        q70_wipe(Q70_WORK, 0);
        probe_start("cleanup");
        probe_u32("gone", GetFileAttributesA(Q70_WORK) == 0xFFFFFFFF);
        probe_end();
        RemoveDirectoryA(Q70_TMP);
    }
    probe_finish();
}
