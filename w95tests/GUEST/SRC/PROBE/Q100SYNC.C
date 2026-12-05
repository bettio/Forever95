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
 * KERNEL32's objects and handles, and a few of the disk and registry calls
 * around them, as Windows 95 answers them. A console program, so that it has
 * a console of its own to hand out. Two entries share it, each with its own
 * trace:
 *
 *   Q100SYNC (/sync):
 *     - open: one name table for events, mutexes, semaphores and mappings:
 *       OpenEventA, OpenMutexA and OpenSemaphoreA by the name, in another
 *       case, by a missing name, another type's name, NULL and "", with an
 *       access of 0; Create* of another type's name; names of 255 to 261
 *       characters; SECURITY_ATTRIBUTES of the wrong length; an existing
 *       object made again with other arguments (an event's state, a mutex's
 *       owner, a semaphore's counts, which are then not looked at); new
 *       semaphores with odd counts; which handles a child inherits (/q100sk 1);
 *     - rel: ReleaseMutex by a thread that does not own the mutex, while the
 *       owner holds it once and twice and while it is free, and CreateMutexA
 *       by that thread with bInitialOwner; ReleaseSemaphore by 0, by -1, past
 *       the maximum and with an unwritable lpPreviousCount;
 *     - close: CloseHandle's answer and last error for every kind of handle
 *       this program can make, pseudo, bogus and closed ones, and a
 *       FindFirstFileA handle, after which FindNextFileA and FindClose are
 *       tried on it;
 *     - dup: DuplicateHandle of a Toolhelp snapshot, a search, a console
 *       handle and an event into this process and into a child that tries
 *       each copy (/q100sk 5); a console handle into a child with another
 *       console (6) and one with none (7); the STD_ values; a process handle
 *       without PROCESS_DUP_HANDLE; DUPLICATE_CLOSE_SOURCE's last error;
 *     - apc: QueueUserAPC to this thread and another, and what SleepEx,
 *       WaitForSingleObjectEx and WaitForMultipleObjectsEx answer with an
 *       APC queued, alertable or not, an object already signalled or not;
 *     - mn63: run 11's MsgWaitForMultipleObjects of 63 handles left the last
 *       error 0 in a child whose first USER call it was: here three children
 *       make it, or one handle, or GetSystemMetrics, their first USER call
 *       (/q100sk 2, 3, 4), then wait again on 63, 62, 32 and 1 handles, and
 *       a second thread makes its own first USER call;
 *   Q100DISK (/disk), in C:\W95T\TMP\Q100D and its sibling Q100E:
 *     - chk: FindFirstChangeNotificationA where two of its checks fail, to
 *       see which answers;
 *     - opens: twenty files in a watched folder held open for writing at
 *       once, each written and closed in turn, and two opened before the
 *       watch was made: which closes signal it;
 *     - copy: five watches (one per filter bit) against CopyFileA into the
 *       folder, over a file there, refused, and out of it, and MoveFileA in
 *       and out;
 *     - free: GetDiskFreeSpaceExA and GetDiskFreeSpaceA on roots, folders
 *       below them, a file, missing paths, relative and bare names;
 *     - th: Toolhelp snapshots until 64 are open; Process32First and
 *       Process32Next in every order and size; this program's own entry;
 *     - rcr: RegConnectRegistryA where the key is no root and there is no
 *       place for the result at once, a key that is not a root, and the
 *       roots Windows 95 adds.
 *
 * The last error is set to a sentinel before each call and read right after
 * it ("k" when the call left it alone). Every call this project's kernel may
 * lack, and WINMM's timeGetTime, are taken with GetProcAddress. Children
 * either write their own lines while this process waits (2, 3, 4), or answer
 * through the shared block Q100SSHR and their exit code; each ends by itself
 * within 8 s. Only the first thread writes lines. The work folders, the
 * objects and the handles are gone in every outcome.
 */

#include "PROBEPX.H"

#define Q100S_SYNC_ID "Q100SYNC"
#define Q100S_DISK_ID "Q100DISK"
#define Q100S_DISK "/disk"
#define Q100S_KID "/q100sk"
#define Q100S_KID_A "/q100sa"
#define Q100S_KID_B "/q100sb"
#define Q100S_KID_C "/q100sc"
#define Q100S_KID_INHERIT 1
#define Q100S_KID_MN63 2
#define Q100S_KID_MNMETRIC 3
#define Q100S_KID_MNONE 4
#define Q100S_KID_HOLDER 5
#define Q100S_KID_CONSOLE 6
#define Q100S_KID_DETACHED 7
#define Q100S_KID_SEARCH 8
#define Q100S_KID_QUICK 9
#define Q100S_CODE 0x10050000UL
#define Q100S_SENTINEL 0x1005UL
#define Q100S_KEPT 0x77777777UL
#define Q100S_LATE_MS 30000UL
#define Q100S_KID_MS 8000UL
#define Q100S_SHARE_NAME "Q100SSHR"
#define Q100S_EVENTS 64
#define Q100S_SNAPSHOTS 64
#define Q100S_OPENS 20
#define Q100S_POLLS 15
#define Q100S_POLL_MS 10
#define Q100S_SETTLE_MS 30

#define Q100S_TMP "C:\\W95T\\TMP"
#define Q100S_WORK "C:\\W95T\\TMP\\Q100D"
#define Q100S_SIBLING "C:\\W95T\\TMP\\Q100E"

/* The 1994 headers predate these. */
#ifndef HKEY_CURRENT_CONFIG
#define HKEY_CURRENT_CONFIG ((HKEY) 0x80000005UL)
#endif
#ifndef HKEY_DYN_DATA
#define HKEY_DYN_DATA ((HKEY) 0x80000006UL)
#endif
#define Q100S_TH32CS_SNAPPROCESS 0x00000002UL
#define Q100S_WAIT_IO_COMPLETION 0x000000C0UL

/* Toolhelp's PROCESSENTRY32, which the 1994 headers lack: nine DWORDs, then the path. */
typedef struct Q100SProcessEntry
{
    DWORD size;
    DWORD usage;
    DWORD process;
    DWORD heap;
    DWORD module;
    DWORD threads;
    DWORD parent;
    LONG base;
    DWORD flags;
    char file[MAX_PATH];
} Q100SProcessEntry;

typedef void(WINAPI *Q100SApcProc)(DWORD data);
typedef DWORD(WINAPI *Q100SQueueApc)(Q100SApcProc apc, HANDLE thread, DWORD data);
typedef DWORD(WINAPI *Q100SSleepEx)(DWORD ms, BOOL alertable);
typedef DWORD(WINAPI *Q100SWaitOneEx)(HANDLE handle, DWORD ms, BOOL alertable);
typedef DWORD(WINAPI *Q100SWaitManyEx)(DWORD count, CONST HANDLE *handles, BOOL all, DWORD ms,
                                       BOOL alertable);
typedef HANDLE(WINAPI *Q100SOpenEvent)(DWORD access, BOOL inherit, LPCSTR name);
typedef HANDLE(WINAPI *Q100SSnapshot)(DWORD flags, DWORD process);
typedef BOOL(WINAPI *Q100SWalk)(HANDLE snapshot, Q100SProcessEntry *entry);
typedef DWORD(WINAPI *Q100SMsgWait)(DWORD count, LPHANDLE handles, BOOL all, DWORD ms,
                                    DWORD mask);
typedef BOOL(WINAPI *Q100SFreeEx)(LPCSTR path, void *available, void *total, void *free);
typedef LONG(WINAPI *Q100SConnect)(LPCSTR machine, HKEY key, HKEY *result);
typedef HANDLE(WINAPI *Q100SFindFirst)(LPCSTR path, BOOL subtree, DWORD filter);
typedef BOOL(WINAPI *Q100SHandleCall)(HANDLE handle);
typedef DWORD(WINAPI *Q100SClock)(void);

/* What the children answer with: a holder's tries, the inheritance child's findings. */
typedef struct Q100SShare
{
    DWORD ready;
    DWORD go;
    DWORD done;
    DWORD values[4];
    DWORD answers[4];
    DWORD errors[4];
    DWORD inherited[3];
    DWORD inherited_errors[3];
} Q100SShare;

typedef struct Q100SCopyOp
{
    const char *name;
    int kind;
    const char *from_folder;
    const char *from;
    const char *to_folder;
    const char *to;
} Q100SCopyOp;

typedef struct Q100SFreePath
{
    const char *label;
    const char *path;
} Q100SFreePath;

static const char *q100s_id = Q100S_SYNC_ID;
static DWORD q100s_started;
static Q100SShare *q100s_share;
static HANDLE q100s_share_mapping;
static BYTE *q100s_unreadable;
static char q100s_self[MAX_PATH];
static char q100s_bin[MAX_PATH];
static char q100s_path[MAX_PATH + 8];
static char q100s_path2[MAX_PATH + 8];
static char q100s_text[400];
static HANDLE q100s_events[Q100S_EVENTS];

static Q100SQueueApc q100s_queue_apc;
static Q100SSleepEx q100s_sleep_ex;
static Q100SWaitOneEx q100s_wait_one_ex;
static Q100SWaitManyEx q100s_wait_many_ex;
static Q100SOpenEvent q100s_open_event;
static Q100SSnapshot q100s_snapshot;
static Q100SWalk q100s_first;
static Q100SWalk q100s_next;
static Q100SMsgWait q100s_msg_wait;
static Q100SFreeEx q100s_free_ex;
static Q100SConnect q100s_connect;
static Q100SFindFirst q100s_find_first;
static Q100SHandleCall q100s_find_next_change;
static Q100SHandleCall q100s_find_close_change;
static Q100SClock q100s_clock;

/* ---- helpers --------------------------------------------------------------------------- */

static FARPROC q100s_proc(const char *dll, const char *name)
{
    HMODULE module = GetModuleHandleA(dll);

    if (module == NULL) {
        module = LoadLibraryA(dll);
    }
    if (module == NULL) {
        return NULL;
    }
    return GetProcAddress(module, name);
}

static void q100s_bind(void)
{
    q100s_queue_apc = (Q100SQueueApc) q100s_proc("KERNEL32.DLL", "QueueUserAPC");
    q100s_sleep_ex = (Q100SSleepEx) q100s_proc("KERNEL32.DLL", "SleepEx");
    q100s_wait_one_ex = (Q100SWaitOneEx) q100s_proc("KERNEL32.DLL", "WaitForSingleObjectEx");
    q100s_wait_many_ex =
        (Q100SWaitManyEx) q100s_proc("KERNEL32.DLL", "WaitForMultipleObjectsEx");
    q100s_open_event = (Q100SOpenEvent) q100s_proc("KERNEL32.DLL", "OpenEventA");
    q100s_snapshot = (Q100SSnapshot) q100s_proc("KERNEL32.DLL", "CreateToolhelp32Snapshot");
    q100s_first = (Q100SWalk) q100s_proc("KERNEL32.DLL", "Process32First");
    q100s_next = (Q100SWalk) q100s_proc("KERNEL32.DLL", "Process32Next");
    q100s_free_ex = (Q100SFreeEx) q100s_proc("KERNEL32.DLL", "GetDiskFreeSpaceExA");
    q100s_find_first =
        (Q100SFindFirst) q100s_proc("KERNEL32.DLL", "FindFirstChangeNotificationA");
    q100s_find_next_change =
        (Q100SHandleCall) q100s_proc("KERNEL32.DLL", "FindNextChangeNotification");
    q100s_find_close_change =
        (Q100SHandleCall) q100s_proc("KERNEL32.DLL", "FindCloseChangeNotification");
    q100s_connect = (Q100SConnect) q100s_proc("ADVAPI32.DLL", "RegConnectRegistryA");
    q100s_clock = (Q100SClock) q100s_proc("WINMM.DLL", "timeGetTime");
}

static void q100s_arm(void)
{
    SetLastError(Q100S_SENTINEL);
}

static void q100s_err(const char *key, DWORD error)
{
    if (error == Q100S_SENTINEL) {
        probe_str(key, "k");
    } else {
        probe_u32(key, error);
    }
}

static DWORD q100s_now(void)
{
    return q100s_clock != NULL ? q100s_clock() : GetTickCount();
}

/* Milliseconds rounded to 10, so that a reading is never a clock's own step. */
static DWORD q100s_ms(DWORD elapsed)
{
    return (elapsed + 5) / 10 * 10;
}

static void q100s_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static void q100s_absent(const char *name)
{
    probe_start("absent");
    probe_str("f", name);
    probe_end();
}

static int q100s_late(const char *what)
{
    if (GetTickCount() - q100s_started < Q100S_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static void q100s_join(char *to, const char *folder, const char *name)
{
    lstrcpyA(to, folder);
    lstrcatA(to, "\\");
    lstrcatA(to, name);
}

/* "set", "null" or "inv" (INVALID_HANDLE_VALUE) for a handle a call answered. */
static const char *q100s_handle_kind(HANDLE handle)
{
    if (handle == NULL) {
        return "null";
    }
    if (handle == INVALID_HANDLE_VALUE) {
        return "inv";
    }
    return "set";
}

static void q100s_remove(const char *path)
{
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(path);
}

/* Empties and removes a folder, two levels down at most. */
static void q100s_wipe(const char *folder, DWORD depth)
{
    char pattern[MAX_PATH + 8];
    char child[MAX_PATH + 8];
    WIN32_FIND_DATAA found;
    HANDLE find;

    if (depth > 2 || lstrlenA(folder) + 5 >= MAX_PATH) {
        return;
    }
    q100s_join(pattern, folder, "*.*");
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(pattern, &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (lstrcmpA(found.cFileName, ".") == 0 || lstrcmpA(found.cFileName, "..") == 0 ||
                lstrlenA(folder) + lstrlenA(found.cFileName) + 2 > MAX_PATH) {
                continue;
            }
            q100s_join(child, folder, found.cFileName);
            SetFileAttributesA(child, FILE_ATTRIBUTE_NORMAL);
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                q100s_wipe(child, depth + 1);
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

static int q100s_make_file(const char *path, DWORD size)
{
    static BYTE bytes[512];
    HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                              NULL);
    DWORD written = 0;
    DWORD index;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    for (index = 0; index < sizeof(bytes); index++) {
        bytes[index] = (BYTE) ('a' + index % 26);
    }
    if (size > sizeof(bytes)) {
        size = sizeof(bytes);
    }
    WriteFile(file, bytes, size, &written, NULL);
    CloseHandle(file);
    return written == size;
}

static void q100s_names_of_self(void)
{
    DWORD length = GetModuleFileNameA(NULL, q100s_self, MAX_PATH);
    DWORD last = 0;
    DWORD index;

    if (length == 0 || length >= MAX_PATH) {
        q100s_self[0] = '\0';
        length = 0;
    }
    for (index = 0; index < length; index++) {
        if (q100s_self[index] == '\\') {
            last = index;
        }
    }
    for (index = 0; index < last; index++) {
        q100s_bin[index] = q100s_self[index];
    }
    q100s_bin[last] = '\0';
}

/* The last part of a path; probe_str keeps 24 characters of it. */
static const char *q100s_base(const char *path)
{
    const char *base = path;
    DWORD index;

    for (index = 0; path[index] != '\0'; index++) {
        if (path[index] == '\\' || path[index] == '/') {
            base = path + index + 1;
        }
    }
    return base;
}

static void q100s_share_open(void)
{
    q100s_share_mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096,
                                             Q100S_SHARE_NAME);
    if (q100s_share_mapping != NULL) {
        q100s_share =
            (Q100SShare *) MapViewOfFile(q100s_share_mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
}

/* Polls a flag the other side sets in the shared block, up to @p ms. */
static int q100s_flag_wait(volatile DWORD *flag, DWORD ms)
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

/* This program again with /q100sk @p role and up to three values; its process, or NULL. */
static int q100s_spawn(DWORD role, DWORD a, DWORD b, DWORD c, DWORD flags,
                       PROCESS_INFORMATION *process)
{
    STARTUPINFOA startup;
    char command[MAX_PATH + 96];
    DWORD length;

    lstrcpyA(command, "\"");
    lstrcatA(command, q100s_self);
    lstrcatA(command, "\" " Q100S_KID " ");
    length = probe_format_hex(command, (DWORD) lstrlenA(command), role);
    lstrcpyA(command + length, " " Q100S_KID_A " ");
    length = probe_format_hex(command, (DWORD) lstrlenA(command), a);
    lstrcpyA(command + length, " " Q100S_KID_B " ");
    length = probe_format_hex(command, (DWORD) lstrlenA(command), b);
    lstrcpyA(command + length, " " Q100S_KID_C " ");
    probe_format_hex(command, (DWORD) lstrlenA(command), c);
    probe_zero(&startup, sizeof(startup));
    probe_zero(process, sizeof(*process));
    startup.cb = sizeof(startup);
    if ((flags & (CREATE_NEW_CONSOLE | DETACHED_PROCESS)) != 0) {
        startup.dwFlags = STARTF_USESHOWWINDOW;
        startup.wShowWindow = SW_HIDE;
    } else {
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
        startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    }
    return CreateProcessA(q100s_self, command, NULL, NULL, TRUE, flags, NULL, NULL, &startup,
                          process) != 0;
}

/* Waits for a child, ending it past the limit; its exit code, and whether it had to be ended. */
static DWORD q100s_reap(PROCESS_INFORMATION *process, int *killed)
{
    DWORD code = 0;

    *killed = 0;
    if (WaitForSingleObject(process->hProcess, Q100S_KID_MS) != WAIT_OBJECT_0) {
        TerminateProcess(process->hProcess, 0xDEAD);
        WaitForSingleObject(process->hProcess, 3000);
        *killed = 1;
    }
    GetExitCodeProcess(process->hProcess, &code);
    CloseHandle(process->hThread);
    CloseHandle(process->hProcess);
    return code;
}

static void q100s_kid_line(const char *label, int spawned, DWORD code, int killed)
{
    probe_start("kid");
    probe_str("c", label);
    probe_u32("spawned", (DWORD) spawned);
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
}

/* ---- open: named objects ---------------------------------------------------------------- */

static void q100s_handle_line(const char *tag, const char *label, HANDLE handle, DWORD error)
{
    probe_start(tag);
    probe_str("c", label);
    probe_str("r", q100s_handle_kind(handle));
    q100s_err("e", error);
    probe_end();
}

/* A name of @p length characters: Q100SL and then letters. */
static const char *q100s_long_name(DWORD length)
{
    DWORD index;

    lstrcpyA(q100s_text, "Q100SL");
    for (index = 6; index < length && index < sizeof(q100s_text) - 1; index++) {
        q100s_text[index] = (char) ('a' + index % 26);
    }
    q100s_text[index] = '\0';
    return q100s_text;
}

static HANDLE q100s_open_kind(int kind, DWORD access, BOOL inherit, LPCSTR name)
{
    if (kind == 0) {
        return q100s_open_event != NULL ? q100s_open_event(access, inherit, name) : NULL;
    }
    if (kind == 1) {
        return OpenMutexA(access, inherit, name);
    }
    return OpenSemaphoreA(access, inherit, name);
}

/* One Open call and its line; the handle is closed. */
static void q100s_open_case(int kind, const char *label, DWORD access, LPCSTR name)
{
    HANDLE handle;
    DWORD error;

    q100s_arm();
    handle = q100s_open_kind(kind, access, FALSE, name);
    error = GetLastError();
    q100s_handle_line("op", label, handle, error);
    if (handle != NULL) {
        CloseHandle(handle);
    }
}

static void q100s_open_cases(void)
{
    static const char *const kinds[3] = {"e", "m", "s"};
    static const char *const names[3] = {"Q100SEv", "Q100SMx", "Q100SSe"};
    static const char *const others[3] = {"Q100SMx", "Q100SEv", "Q100SMap"};
    static const char *const lowered[3] = {"q100sev", "q100smx", "q100sse"};
    char label[16];
    int kind;

    for (kind = 0; kind < 3; kind++) {
        if (kind == 0 && q100s_open_event == NULL) {
            q100s_absent("OpenEventA");
            continue;
        }
        lstrcpyA(label, kinds[kind]);
        lstrcatA(label, "_own");
        q100s_open_case(kind, label, kind == 0 ? EVENT_ALL_ACCESS : 0x001F0003UL, names[kind]);
        lstrcpyA(label, kinds[kind]);
        lstrcatA(label, "_acc0");
        q100s_open_case(kind, label, 0, names[kind]);
        lstrcpyA(label, kinds[kind]);
        lstrcatA(label, "_case");
        q100s_open_case(kind, label, 0x001F0003UL, lowered[kind]);
        lstrcpyA(label, kinds[kind]);
        lstrcatA(label, "_miss");
        q100s_open_case(kind, label, 0x001F0003UL, "Q100SNone");
        lstrcpyA(label, kinds[kind]);
        lstrcatA(label, "_type");
        q100s_open_case(kind, label, 0x001F0003UL, others[kind]);
        lstrcpyA(label, kinds[kind]);
        lstrcatA(label, "_null");
        q100s_open_case(kind, label, 0x001F0003UL, NULL);
        lstrcpyA(label, kinds[kind]);
        lstrcatA(label, "_empty");
        q100s_open_case(kind, label, 0x001F0003UL, "");
    }
}

/* Names around 260 characters, made as events and opened again. */
static void q100s_length_cases(void)
{
    static const DWORD lengths[6] = {255, 256, 259, 260, 261, 300};
    HANDLE made;
    HANDLE opened;
    DWORD made_error;
    DWORD open_error;
    DWORD index;

    for (index = 0; index < 6; index++) {
        q100s_arm();
        made = CreateEventA(NULL, TRUE, FALSE, q100s_long_name(lengths[index]));
        made_error = GetLastError();
        opened = NULL;
        open_error = Q100S_SENTINEL;
        if (q100s_open_event != NULL) {
            q100s_arm();
            opened = q100s_open_event(EVENT_ALL_ACCESS, FALSE, q100s_long_name(lengths[index]));
            open_error = GetLastError();
        }
        probe_start("len");
        probe_u32("n", lengths[index]);
        probe_str("r", q100s_handle_kind(made));
        q100s_err("e", made_error);
        probe_str("ro", q100s_handle_kind(opened));
        q100s_err("eo", open_error);
        probe_end();
        if (opened != NULL) {
            CloseHandle(opened);
        }
        if (made != NULL) {
            CloseHandle(made);
        }
    }
}

/* Create* of a name another type has: one table for all of them, mappings included. */
static void q100s_type_cases(void)
{
    HANDLE handle;
    DWORD error;

    q100s_arm();
    handle = CreateMutexA(NULL, FALSE, "Q100SEv");
    error = GetLastError();
    q100s_handle_line("cr", "m_on_e", handle, error);
    if (handle != NULL) {
        CloseHandle(handle);
    }
    q100s_arm();
    handle = CreateSemaphoreA(NULL, 0, 1, "Q100SEv");
    error = GetLastError();
    q100s_handle_line("cr", "s_on_e", handle, error);
    if (handle != NULL) {
        CloseHandle(handle);
    }
    q100s_arm();
    handle = CreateEventA(NULL, TRUE, FALSE, "Q100SMap");
    error = GetLastError();
    q100s_handle_line("cr", "e_on_map", handle, error);
    if (handle != NULL) {
        CloseHandle(handle);
    }
    q100s_arm();
    handle = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, "Q100SEv");
    error = GetLastError();
    q100s_handle_line("cr", "map_on_e", handle, error);
    if (handle != NULL) {
        CloseHandle(handle);
    }
}

/* SECURITY_ATTRIBUTES' nLength, and an empty name. */
static void q100s_create_cases(void)
{
    static const DWORD lengths[4] = {0, 11, 12, 13};
    SECURITY_ATTRIBUTES security;
    HANDLE handle;
    HANDLE second;
    DWORD error;
    DWORD index;
    char label[16];

    for (index = 0; index < 4; index++) {
        probe_zero(&security, sizeof(security));
        security.nLength = lengths[index];
        q100s_arm();
        handle = CreateEventA(&security, TRUE, FALSE, NULL);
        error = GetLastError();
        lstrcpyA(label, "salen");
        label[5] = (char) ('0' + lengths[index] / 10);
        label[6] = (char) ('0' + lengths[index] % 10);
        label[7] = '\0';
        q100s_handle_line("cr", label, handle, error);
        if (handle != NULL) {
            CloseHandle(handle);
        }
    }
    q100s_arm();
    handle = CreateEventA(NULL, TRUE, FALSE, "");
    error = GetLastError();
    q100s_handle_line("cr", "empty1", handle, error);
    q100s_arm();
    second = CreateEventA(NULL, TRUE, FALSE, "");
    error = GetLastError();
    q100s_handle_line("cr", "empty2", second, error);
    if (handle != NULL && second != NULL) {
        DWORD same;

        SetEvent(handle);
        same = WaitForSingleObject(second, 0) == WAIT_OBJECT_0;
        probe_start("cre");
        probe_str("c", "empty");
        probe_u32("same", same);
        probe_end();
    }
    if (handle != NULL) {
        CloseHandle(handle);
    }
    if (second != NULL) {
        CloseHandle(second);
    }
    if (q100s_unreadable != NULL) {
        q100s_arm();
        handle = CreateEventA(NULL, TRUE, FALSE, (LPCSTR) q100s_unreadable);
        error = GetLastError();
        q100s_handle_line("cr", "namebad", handle, error);
        if (handle != NULL) {
            CloseHandle(handle);
        }
    }
}

/* What a wait and a release show of a semaphore's count: the waits taken, up to five. */
static DWORD q100s_takes(HANDLE semaphore)
{
    DWORD taken = 0;

    while (taken < 5 && WaitForSingleObject(semaphore, 0) == WAIT_OBJECT_0) {
        taken++;
    }
    return taken;
}

/* A new semaphore's counts: the waits it lets through, then one release and the waits again. */
static void q100s_semaphore_new(const char *label, LONG initial, LONG most)
{
    HANDLE semaphore;
    DWORD error;
    LONG previous = (LONG) Q100S_KEPT;
    BOOL released = FALSE;
    DWORD release_error = Q100S_SENTINEL;
    DWORD takes = 0;
    DWORD after = 0;

    q100s_arm();
    semaphore = CreateSemaphoreA(NULL, initial, most, NULL);
    error = GetLastError();
    if (semaphore != NULL) {
        takes = q100s_takes(semaphore);
        q100s_arm();
        released = ReleaseSemaphore(semaphore, 1, &previous);
        release_error = GetLastError();
        after = q100s_takes(semaphore);
        CloseHandle(semaphore);
    }
    probe_start("sem");
    probe_str("c", label);
    probe_str("r", q100s_handle_kind(semaphore));
    q100s_err("e", error);
    if (semaphore != NULL) {
        probe_u32("takes", takes);
        probe_s32("rel", (long) released);
        q100s_err("erel", release_error);
        probe_s32("prev", previous);
        probe_u32("after", after);
    }
    probe_end();
}

/* Objects made again under their names, with other arguments, and new semaphores' counts. */
static void q100s_again_cases(HANDLE event, HANDLE mutex, HANDLE semaphore)
{
    HANDLE again;
    DWORD error;
    BOOL first;
    BOOL second;
    DWORD second_error;
    DWORD state;
    DWORD same;
    DWORD manual;

    q100s_arm();
    again = CreateEventA(NULL, FALSE, TRUE, "Q100SEv");
    error = GetLastError();
    state = again != NULL ? WaitForSingleObject(again, 0) : 0xFFFFFFFFUL;
    probe_start("ag");
    probe_str("c", "event");
    probe_str("r", q100s_handle_kind(again));
    q100s_err("e", error);
    probe_hex("w", state);
    probe_end();
    if (again != NULL) {
        /* The first event is manual-reset: two waits through the old handle both pass. */
        SetEvent(again);
        same = WaitForSingleObject(event, 0) == WAIT_OBJECT_0;
        manual = WaitForSingleObject(event, 0) == WAIT_OBJECT_0;
        probe_start("ags");
        probe_str("c", "event");
        probe_u32("same", same);
        probe_u32("manual", manual);
        probe_end();
        ResetEvent(event);
        CloseHandle(again);
    }

    /* This thread owns the mutex once; asking again with bInitialOwner must not take it twice. */
    q100s_arm();
    again = CreateMutexA(NULL, TRUE, "Q100SMx");
    error = GetLastError();
    q100s_arm();
    first = ReleaseMutex(mutex);
    q100s_arm();
    second = ReleaseMutex(mutex);
    second_error = GetLastError();
    probe_start("ag");
    probe_str("c", "mutex");
    probe_str("r", q100s_handle_kind(again));
    q100s_err("e", error);
    probe_s32("rel1", (long) first);
    probe_s32("rel2", (long) second);
    q100s_err("e2", second_error);
    probe_end();
    if (again != NULL) {
        CloseHandle(again);
    }

    q100s_arm();
    again = CreateSemaphoreA(NULL, 5, 10, "Q100SSe");
    error = GetLastError();
    state = q100s_takes(semaphore);
    probe_start("ag");
    probe_str("c", "sem");
    probe_str("r", q100s_handle_kind(again));
    q100s_err("e", error);
    probe_u32("takes", state);
    probe_end();
    if (again != NULL) {
        CloseHandle(again);
    }
    q100s_arm();
    again = CreateSemaphoreA(NULL, 5, 1, "Q100SSe");
    error = GetLastError();
    q100s_handle_line("ag", "sem_bad", again, error);
    if (again != NULL) {
        CloseHandle(again);
    }
    q100s_semaphore_new("n0_0", 0, 0);
    q100s_semaphore_new("nm1_5", -1, 5);
    q100s_semaphore_new("nm5_m1", -5, -1);
    q100s_semaphore_new("n2_1", 2, 1);
    q100s_semaphore_new("n0_m5", 0, -5);
    q100s_semaphore_new("n1_1", 1, 1);
}

/* The inheritance child: whether each value names a live object in its process. */
static void q100s_kid_inherit(void)
{
    DWORD values[3];
    DWORD index;

    values[0] = probe_argument_hex(Q100S_KID_A);
    values[1] = probe_argument_hex(Q100S_KID_B);
    values[2] = probe_argument_hex(Q100S_KID_C);
    if (q100s_share == NULL) {
        ExitProcess(Q100S_CODE | 0xEE);
    }
    for (index = 0; index < 3; index++) {
        q100s_arm();
        q100s_share->inherited[index] = WaitForSingleObject((HANDLE) values[index], 0);
        q100s_share->inherited_errors[index] = GetLastError();
    }
    ExitProcess(Q100S_CODE | Q100S_KID_INHERIT);
}

static void q100s_inherit_case(void)
{
    SECURITY_ATTRIBUTES security;
    PROCESS_INFORMATION process;
    HANDLE with = NULL;
    HANDLE without = NULL;
    HANDLE made;
    DWORD code = 0;
    int killed = 0;
    int spawned;
    DWORD index;

    if (q100s_open_event != NULL) {
        with = q100s_open_event(EVENT_ALL_ACCESS, TRUE, "Q100SEv");
        without = q100s_open_event(EVENT_ALL_ACCESS, FALSE, "Q100SEv");
    }
    probe_zero(&security, sizeof(security));
    security.nLength = sizeof(security);
    security.bInheritHandle = TRUE;
    made = CreateEventA(&security, TRUE, TRUE, NULL);
    for (index = 0; index < 3; index++) {
        q100s_share->inherited[index] = Q100S_KEPT;
        q100s_share->inherited_errors[index] = Q100S_KEPT;
    }
    spawned = q100s_spawn(Q100S_KID_INHERIT, (DWORD) with, (DWORD) without, (DWORD) made, 0,
                          &process);
    if (spawned) {
        code = q100s_reap(&process, &killed);
    }
    q100s_kid_line("inherit", spawned, code, killed);
    probe_start("inh");
    probe_str("open1", with != NULL ? "set" : "null");
    probe_hex("w1", q100s_share->inherited[0]);
    probe_hex("w0", q100s_share->inherited[1]);
    probe_hex("wsa", q100s_share->inherited[2]);
    probe_end();
    if (with != NULL) {
        CloseHandle(with);
    }
    if (without != NULL) {
        CloseHandle(without);
    }
    if (made != NULL) {
        CloseHandle(made);
    }
}

static void q100s_open_phase(void)
{
    HANDLE event;
    HANDLE mutex;
    HANDLE semaphore;
    HANDLE mapping;
    DWORD error;

    q100s_phase("open");
    q100s_arm();
    event = CreateEventA(NULL, TRUE, FALSE, "Q100SEv");
    error = GetLastError();
    q100s_handle_line("cr", "event", event, error);
    q100s_arm();
    mutex = CreateMutexA(NULL, TRUE, "Q100SMx");
    error = GetLastError();
    q100s_handle_line("cr", "mutex", mutex, error);
    q100s_arm();
    semaphore = CreateSemaphoreA(NULL, 0, 1, "Q100SSe");
    error = GetLastError();
    q100s_handle_line("cr", "sem", semaphore, error);
    q100s_arm();
    mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, "Q100SMap");
    error = GetLastError();
    q100s_handle_line("cr", "map", mapping, error);
    probe_check(event != NULL && mutex != NULL && semaphore != NULL && mapping != NULL,
                "named objects");
    if (event == NULL || mutex == NULL || semaphore == NULL || mapping == NULL) {
        return;
    }
    q100s_open_cases();
    q100s_type_cases();
    q100s_length_cases();
    q100s_create_cases();
    q100s_again_cases(event, mutex, semaphore);
    q100s_inherit_case();
    CloseHandle(event);
    CloseHandle(mutex);
    CloseHandle(semaphore);
    CloseHandle(mapping);
}

/* ---- rel: releases by a thread that does not own ------------------------------------------- */

typedef struct Q100SOther
{
    HANDLE mutex;
    DWORD steps;
    BOOL answers[4];
    DWORD errors[4];
    HANDLE made;
    DWORD made_error;
} Q100SOther;

static Q100SOther q100s_other;

/* The second thread: one release of the mutex, or (steps 2) CreateMutexA and two releases. */
static DWORD WINAPI q100s_other_thread(LPVOID parameter)
{
    (void) parameter;
    if (q100s_other.steps == 2) {
        SetLastError(Q100S_SENTINEL);
        q100s_other.made = CreateMutexA(NULL, TRUE, "Q100SMr");
        q100s_other.made_error = GetLastError();
        SetLastError(Q100S_SENTINEL);
        q100s_other.answers[0] = ReleaseMutex(q100s_other.made);
        q100s_other.errors[0] = GetLastError();
        SetLastError(Q100S_SENTINEL);
        q100s_other.answers[1] = ReleaseMutex(q100s_other.mutex);
        q100s_other.errors[1] = GetLastError();
        if (q100s_other.made != NULL) {
            CloseHandle(q100s_other.made);
        }
        return 0;
    }
    SetLastError(Q100S_SENTINEL);
    q100s_other.answers[0] = ReleaseMutex(q100s_other.mutex);
    q100s_other.errors[0] = GetLastError();
    return 0;
}

static void q100s_other_case(const char *label, HANDLE mutex, DWORD steps)
{
    HANDLE thread;
    DWORD id;
    DWORD waited = WAIT_TIMEOUT;

    probe_zero(&q100s_other, sizeof(q100s_other));
    q100s_other.mutex = mutex;
    q100s_other.steps = steps;
    q100s_other.answers[0] = 7;
    q100s_other.answers[1] = 7;
    thread = CreateThread(NULL, 0, q100s_other_thread, NULL, 0, &id);
    if (thread != NULL) {
        waited = WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
    probe_start("rm");
    probe_str("c", label);
    probe_u32("ran", waited == WAIT_OBJECT_0);
    probe_s32("r", (long) q100s_other.answers[0]);
    q100s_err("e", q100s_other.errors[0]);
    if (steps == 2) {
        probe_str("made", q100s_handle_kind(q100s_other.made));
        q100s_err("em", q100s_other.made_error);
        probe_s32("r2", (long) q100s_other.answers[1]);
        q100s_err("e2", q100s_other.errors[1]);
    }
    probe_end();
}

static void q100s_release_semaphore(const char *label, HANDLE semaphore, LONG count,
                                    LONG *previous_at)
{
    LONG previous = (LONG) Q100S_KEPT;
    BOOL answer;
    DWORD error;

    q100s_arm();
    answer = ReleaseSemaphore(semaphore, count, previous_at != NULL ? previous_at : &previous);
    error = GetLastError();
    probe_start("rs");
    probe_str("c", label);
    probe_s32("r", (long) answer);
    q100s_err("e", error);
    if (previous_at == NULL) {
        probe_s32("prev", previous);
    }
    probe_end();
}

/* How many waits the semaphore lets through now, which leaves it at 0. */
static void q100s_takes_line(const char *label, HANDLE semaphore)
{
    DWORD takes = q100s_takes(semaphore);

    probe_start("rsn");
    probe_str("c", label);
    probe_u32("takes", takes);
    probe_end();
}

static void q100s_release_phase(void)
{
    HANDLE mutex;
    HANDLE semaphore;
    BOOL mine;

    q100s_phase("rel");
    mutex = CreateMutexA(NULL, TRUE, "Q100SMr");
    if (mutex == NULL) {
        q100s_absent("CreateMutexA");
        return;
    }
    q100s_other_case("held1", mutex, 1);
    WaitForSingleObject(mutex, 0);
    q100s_other_case("held2", mutex, 1);
    q100s_other_case("create", mutex, 2);
    mine = ReleaseMutex(mutex);
    mine = ReleaseMutex(mutex) && mine;
    probe_start("rmo");
    probe_u32("own2", (DWORD) mine);
    probe_end();
    q100s_other_case("free", mutex, 1);
    CloseHandle(mutex);

    semaphore = CreateSemaphoreA(NULL, 2, 5, NULL);
    if (semaphore == NULL) {
        return;
    }
    q100s_release_semaphore("by0", semaphore, 0, NULL);
    q100s_release_semaphore("bym1", semaphore, -1, NULL);
    q100s_takes_line("bym1", semaphore);
    q100s_release_semaphore("past", semaphore, 6, NULL);
    q100s_release_semaphore("fill", semaphore, 5, NULL);
    if (q100s_unreadable != NULL) {
        q100s_takes(semaphore);
        q100s_release_semaphore("prevbad", semaphore, 1, (LONG *) q100s_unreadable);
        q100s_takes_line("prevbad", semaphore);
    }
    CloseHandle(semaphore);
}

/* ---- close: CloseHandle on every kind -------------------------------------------------------- */

static DWORD WINAPI q100s_quiet_thread(LPVOID parameter)
{
    (void) parameter;
    return 0x100;
}

static DWORD WINAPI q100s_sleepy_thread(LPVOID parameter)
{
    (void) parameter;
    Sleep(300);
    return 0x101;
}

static void q100s_close_line(const char *label, HANDLE handle)
{
    BOOL answer;
    DWORD error;

    q100s_arm();
    answer = CloseHandle(handle);
    error = GetLastError();
    probe_start("ch");
    probe_str("c", label);
    probe_s32("r", (long) answer);
    q100s_err("e", error);
    probe_end();
}

/*
 * The search child: CloseHandle on its own FindFirstFileA handle, then
 * FindNextFileA and FindClose on it. A search's number may name one of the
 * process's own handles, which CloseHandle would then close; in a child that
 * can only cost the child. values[1] says which of its handles the number
 * equals: 1 standard input, 2 output, 4 error, 8 the shared mapping.
 */
static void q100s_kid_search(void)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD clash = 0;

    if (q100s_share == NULL) {
        ExitProcess(Q100S_CODE | 0xEE);
    }
    q100s_join(q100s_path, q100s_bin, "*.*");
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(q100s_path, &found);
    q100s_share->values[0] = (DWORD) find;
    if (find == INVALID_HANDLE_VALUE) {
        ExitProcess(Q100S_CODE | 0xED);
    }
    if (find == GetStdHandle(STD_INPUT_HANDLE)) {
        clash |= 1;
    }
    if (find == GetStdHandle(STD_OUTPUT_HANDLE)) {
        clash |= 2;
    }
    if (find == GetStdHandle(STD_ERROR_HANDLE)) {
        clash |= 4;
    }
    if (find == q100s_share_mapping) {
        clash |= 8;
    }
    q100s_share->values[1] = clash;
    q100s_arm();
    q100s_share->answers[0] = (DWORD) CloseHandle(find);
    q100s_share->errors[0] = GetLastError();
    q100s_arm();
    q100s_share->answers[1] = (DWORD) FindNextFileA(find, &found);
    q100s_share->errors[1] = GetLastError();
    q100s_arm();
    q100s_share->answers[2] = (DWORD) FindClose(find);
    q100s_share->errors[2] = GetLastError();
    q100s_share->done = 1;
    ExitProcess(Q100S_CODE | Q100S_KID_SEARCH);
}

static void q100s_close_search(void)
{
    PROCESS_INFORMATION process;
    DWORD code = 0;
    int killed = 0;
    int spawned;

    if (q100s_share == NULL) {
        return;
    }
    probe_zero(q100s_share, sizeof(*q100s_share));
    spawned = q100s_spawn(Q100S_KID_SEARCH, 0, 0, 0, 0, &process);
    if (spawned) {
        code = q100s_reap(&process, &killed);
    }
    q100s_kid_line("search", spawned, code, killed);
    if (!q100s_share->done) {
        return;
    }
    probe_start("chf");
    probe_hex("h", q100s_share->values[0]);
    probe_u32("clash", q100s_share->values[1]);
    probe_s32("r", (long) q100s_share->answers[0]);
    q100s_err("e", q100s_share->errors[0]);
    probe_s32("next", (long) q100s_share->answers[1]);
    q100s_err("en", q100s_share->errors[1]);
    probe_s32("fc", (long) q100s_share->answers[2]);
    q100s_err("ef", q100s_share->errors[2]);
    probe_end();
}

/* A child's process and thread handles, closed once it has ended by itself. */
static void q100s_close_child(void)
{
    PROCESS_INFORMATION process;

    if (!q100s_spawn(Q100S_KID_QUICK, 0, 0, 0, 0, &process)) {
        q100s_absent("child");
        return;
    }
    if (WaitForSingleObject(process.hProcess, Q100S_KID_MS) != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 0xDEAD);
        WaitForSingleObject(process.hProcess, 3000);
    }
    q100s_close_line("process", process.hProcess);
    q100s_close_line("pthread", process.hThread);
}

static void q100s_close_phase(void)
{
    HANDLE handle;
    HANDLE thread;
    DWORD id;

    q100s_phase("close");
    q100s_close_line("event", CreateEventA(NULL, TRUE, FALSE, NULL));
    q100s_close_line("mutex", CreateMutexA(NULL, FALSE, NULL));
    q100s_close_line("mutex_own", CreateMutexA(NULL, TRUE, NULL));
    q100s_close_line("sem", CreateSemaphoreA(NULL, 0, 1, NULL));
    q100s_close_line("map",
                     CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, NULL));
    q100s_join(q100s_path, Q100S_TMP, "Q100SCL.TXT");
    handle = CreateFileA(q100s_path, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, NULL);
    if (handle != INVALID_HANDLE_VALUE) {
        q100s_close_line("file", handle);
    }
    q100s_remove(q100s_path);
    if (q100s_find_first != NULL) {
        handle = q100s_find_first(Q100S_TMP, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
        if (handle != INVALID_HANDLE_VALUE) {
            q100s_close_line("change", handle);
        }
    }
    q100s_close_child();
    handle = OpenProcess(PROCESS_ALL_ACCESS, FALSE, GetCurrentProcessId());
    if (handle != NULL) {
        q100s_close_line("openself", handle);
    }
    thread = CreateThread(NULL, 0, q100s_quiet_thread, NULL, 0, &id);
    if (thread != NULL) {
        WaitForSingleObject(thread, 2000);
        q100s_close_line("thread", thread);
    }
    thread = CreateThread(NULL, 0, q100s_sleepy_thread, NULL, 0, &id);
    if (thread != NULL) {
        q100s_close_line("thread_live", thread);
    }
    handle = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE,
                         FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (handle != INVALID_HANDLE_VALUE) {
        q100s_close_line("conout", handle);
    } else {
        q100s_absent("CONOUT$");
    }
    handle = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE,
                         FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (handle != INVALID_HANDLE_VALUE) {
        q100s_close_line("conin", handle);
    }
    if (q100s_snapshot != NULL) {
        handle = q100s_snapshot(Q100S_TH32CS_SNAPPROCESS, 0);
        if (handle != INVALID_HANDLE_VALUE) {
            q100s_close_line("snapshot", handle);
        }
    }
    q100s_close_line("pseudo_p", GetCurrentProcess());
    q100s_close_line("pseudo_t", GetCurrentThread());
    q100s_close_line("minus1", INVALID_HANDLE_VALUE);
    q100s_close_line("null", NULL);
    q100s_close_line("bogus", (HANDLE) 0x00001234UL);
    handle = CreateEventA(NULL, TRUE, FALSE, NULL);
    CloseHandle(handle);
    q100s_close_line("closed", handle);
    q100s_close_search();
    /* The live thread ends by itself; its handle is gone. */
    Sleep(400);
}

/* ---- dup: DuplicateHandle ------------------------------------------------------------------- */

static void q100s_dup_line(const char *label, BOOL answer, DWORD error, HANDLE copy)
{
    probe_start("dh");
    probe_str("c", label);
    probe_s32("r", (long) answer);
    q100s_err("e", error);
    probe_str("copy", copy == (HANDLE) Q100S_KEPT ? "k" : q100s_handle_kind(copy));
    probe_end();
}

/* @p handle copied from @p from into @p to; the copy, or NULL, and the line. */
static HANDLE q100s_dup(const char *label, HANDLE from, HANDLE handle, HANDLE to, DWORD access,
                        DWORD options)
{
    HANDLE copy = (HANDLE) Q100S_KEPT;
    BOOL answer;
    DWORD error;

    q100s_arm();
    answer = DuplicateHandle(from, handle, to, &copy, access, FALSE, options);
    error = GetLastError();
    q100s_dup_line(label, answer, error, copy);
    return answer ? copy : NULL;
}

/* Copies into this process: a snapshot, a search, a console handle, the STD_ values. */
static void q100s_dup_own(HANDLE snapshot, HANDLE find, HANDLE console)
{
    Q100SProcessEntry entry;
    HANDLE self = GetCurrentProcess();
    HANDLE copy;
    BOOL walked;
    DWORD type;

    if (snapshot != INVALID_HANDLE_VALUE) {
        copy = q100s_dup("snap", self, snapshot, self, 0, DUPLICATE_SAME_ACCESS);
        if (copy != NULL && q100s_first != NULL) {
            probe_zero(&entry, sizeof(entry));
            entry.size = sizeof(entry);
            walked = q100s_first(copy, &entry);
            probe_start("dhu");
            probe_str("c", "snap");
            probe_s32("walk", (long) walked);
            probe_end();
            CloseHandle(copy);
        }
    }
    if (find != INVALID_HANDLE_VALUE) {
        copy = q100s_dup("find", self, find, self, 0, DUPLICATE_SAME_ACCESS);
        if (copy != NULL) {
            CloseHandle(copy);
        }
    }
    if (console != INVALID_HANDLE_VALUE) {
        copy = q100s_dup("con", self, console, self, 0, DUPLICATE_SAME_ACCESS);
        if (copy != NULL) {
            CloseHandle(copy);
        }
    }
    copy = q100s_dup("std_out", self, (HANDLE) STD_OUTPUT_HANDLE, self, 0, DUPLICATE_SAME_ACCESS);
    if (copy != NULL) {
        type = GetFileType(copy);
        probe_start("dhu");
        probe_str("c", "std_out");
        probe_u32("type", type);
        probe_u32("same", type == GetFileType(GetStdHandle(STD_OUTPUT_HANDLE)));
        probe_end();
        CloseHandle(copy);
    }
    copy = q100s_dup("std_in", self, (HANDLE) STD_INPUT_HANDLE, self, 0, DUPLICATE_SAME_ACCESS);
    if (copy != NULL) {
        CloseHandle(copy);
    }
    copy = q100s_dup("std_bad", self, (HANDLE) 0xFFFFFFF0UL, self, 0, DUPLICATE_SAME_ACCESS);
    if (copy != NULL) {
        CloseHandle(copy);
    }
}

/* The holder: tries each value the parent copied into it, as its own handle. */
static void q100s_kid_holder(void)
{
    Q100SProcessEntry entry;
    WIN32_FIND_DATAA found;
    DWORD mode;
    DWORD index;

    if (q100s_share == NULL) {
        ExitProcess(Q100S_CODE | 0xEE);
    }
    q100s_share->ready = 1;
    if (!q100s_flag_wait(&q100s_share->go, 6000)) {
        ExitProcess(Q100S_CODE | 0xED);
    }
    for (index = 0; index < 4; index++) {
        HANDLE value = (HANDLE) q100s_share->values[index];

        q100s_arm();
        if (value == NULL) {
            q100s_share->answers[index] = 0xFFFFFFFFUL;
        } else if (index == 0) {
            probe_zero(&entry, sizeof(entry));
            entry.size = sizeof(entry);
            q100s_share->answers[index] =
                q100s_first != NULL ? (DWORD) q100s_first(value, &entry) : 0xFFFFFFFEUL;
        } else if (index == 1) {
            probe_zero(&found, sizeof(found));
            q100s_share->answers[index] = (DWORD) FindNextFileA(value, &found);
        } else if (index == 2) {
            mode = 0;
            q100s_share->answers[index] = (DWORD) GetConsoleMode(value, &mode);
        } else {
            q100s_share->answers[index] = WaitForSingleObject(value, 0);
        }
        q100s_share->errors[index] = GetLastError();
    }
    q100s_share->done = 1;
    ExitProcess(Q100S_CODE | Q100S_KID_HOLDER);
}

static void q100s_dup_holder(HANDLE snapshot, HANDLE find, HANDLE console)
{
    static const char *const labels[4] = {"x_snap", "x_find", "x_con", "x_event"};
    PROCESS_INFORMATION process;
    HANDLE originals[4];
    HANDLE copy;
    DWORD code = 0;
    int killed = 0;
    int spawned;
    int ready = 0;
    DWORD index;

    originals[0] = snapshot;
    originals[1] = find;
    originals[2] = console;
    originals[3] = CreateEventA(NULL, TRUE, TRUE, NULL);
    probe_zero(q100s_share, sizeof(*q100s_share));
    spawned = q100s_spawn(Q100S_KID_HOLDER, 0, 0, 0, 0, &process);
    if (spawned) {
        ready = q100s_flag_wait(&q100s_share->ready, 5000);
    }
    for (index = 0; index < 4 && ready; index++) {
        if (originals[index] == INVALID_HANDLE_VALUE || originals[index] == NULL) {
            continue;
        }
        copy = q100s_dup(labels[index], GetCurrentProcess(), originals[index], process.hProcess, 0,
                         DUPLICATE_SAME_ACCESS);
        q100s_share->values[index] = (DWORD) copy;
    }
    q100s_share->go = 1;
    if (spawned) {
        q100s_flag_wait(&q100s_share->done, 5000);
        code = q100s_reap(&process, &killed);
    }
    q100s_kid_line("holder", spawned, code, killed);
    for (index = 0; index < 4 && ready; index++) {
        if (q100s_share->values[index] == 0) {
            continue;
        }
        probe_start("dhx");
        probe_str("c", labels[index]);
        probe_hex("r", q100s_share->answers[index]);
        q100s_err("e", q100s_share->errors[index]);
        probe_end();
    }
    if (originals[3] != NULL) {
        CloseHandle(originals[3]);
    }
}

/* A child on another console, or on none: only a target for the console handle's copy. */
static void q100s_kid_target(void)
{
    if (q100s_share == NULL) {
        ExitProcess(Q100S_CODE | 0xEE);
    }
    q100s_share->ready = 1;
    q100s_flag_wait(&q100s_share->go, 6000);
    ExitProcess(Q100S_CODE | 0x60);
}

static void q100s_dup_console_into(const char *label, DWORD role, DWORD flags, HANDLE console)
{
    PROCESS_INFORMATION process;
    HANDLE copy;
    DWORD code = 0;
    int killed = 0;
    int spawned;
    int ready = 0;

    probe_zero(q100s_share, sizeof(*q100s_share));
    spawned = q100s_spawn(role, 0, 0, 0, flags, &process);
    if (spawned) {
        ready = q100s_flag_wait(&q100s_share->ready, 5000);
    }
    if (ready) {
        copy = q100s_dup(label, GetCurrentProcess(), console, process.hProcess, 0,
                         DUPLICATE_SAME_ACCESS);
        (void) copy;
    }
    q100s_share->go = 1;
    if (spawned) {
        code = q100s_reap(&process, &killed);
    }
    q100s_kid_line(label, spawned, code, killed);
}

/* A process handle that does not carry PROCESS_DUP_HANDLE, at either end of the copy. */
static void q100s_dup_access(void)
{
    HANDLE query = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, GetCurrentProcessId());
    HANDLE dup = OpenProcess(PROCESS_DUP_HANDLE, FALSE, GetCurrentProcessId());
    HANDLE event = CreateEventA(NULL, TRUE, FALSE, NULL);
    HANDLE copy;

    probe_start("dha");
    probe_str("query", q100s_handle_kind(query));
    probe_str("dup", q100s_handle_kind(dup));
    probe_end();
    if (query != NULL) {
        copy = q100s_dup("from_q", query, event, GetCurrentProcess(), 0, DUPLICATE_SAME_ACCESS);
        if (copy != NULL) {
            CloseHandle(copy);
        }
        copy = q100s_dup("to_q", GetCurrentProcess(), event, query, 0, DUPLICATE_SAME_ACCESS);
        if (copy != NULL) {
            CloseHandle(copy);
        }
        CloseHandle(query);
    }
    if (dup != NULL) {
        copy = q100s_dup("from_d", dup, event, GetCurrentProcess(), 0, DUPLICATE_SAME_ACCESS);
        if (copy != NULL) {
            CloseHandle(copy);
        }
        CloseHandle(dup);
    }
    CloseHandle(event);
}

/* DUPLICATE_CLOSE_SOURCE, and a plain copy, for four kinds. */
static void q100s_dup_close_source(void)
{
    HANDLE self = GetCurrentProcess();
    HANDLE handles[4];
    HANDLE copy;
    DWORD id;
    DWORD index;
    char label[16];
    static const char *const kinds[4] = {"event", "sem", "file", "thread"};

    for (index = 0; index < 4; index++) {
        int pass;

        for (pass = 0; pass < 2; pass++) {
            if (index == 0) {
                handles[index] = CreateEventA(NULL, TRUE, FALSE, NULL);
            } else if (index == 1) {
                handles[index] = CreateSemaphoreA(NULL, 0, 1, NULL);
            } else if (index == 2) {
                q100s_join(q100s_path, Q100S_TMP, "Q100SDP.TXT");
                handles[index] = CreateFileA(q100s_path, GENERIC_READ | GENERIC_WRITE, 0, NULL,
                                             CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            } else {
                handles[index] = CreateThread(NULL, 0, q100s_quiet_thread, NULL, 0, &id);
                if (handles[index] != NULL) {
                    WaitForSingleObject(handles[index], 2000);
                }
            }
            if (handles[index] == NULL || handles[index] == INVALID_HANDLE_VALUE) {
                continue;
            }
            lstrcpyA(label, pass == 0 ? "plain_" : "cs_");
            lstrcatA(label, kinds[index]);
            copy = q100s_dup(label, self, handles[index], self, 0,
                             pass == 0 ? DUPLICATE_SAME_ACCESS
                                       : DUPLICATE_SAME_ACCESS | DUPLICATE_CLOSE_SOURCE);
            if (copy != NULL) {
                CloseHandle(copy);
            }
            if (pass == 0) {
                CloseHandle(handles[index]);
            } else {
                q100s_close_line(label, handles[index]);
            }
        }
    }
    q100s_join(q100s_path, Q100S_TMP, "Q100SDP.TXT");
    q100s_remove(q100s_path);
}

static void q100s_dup_phase(void)
{
    WIN32_FIND_DATAA found;
    HANDLE snapshot = INVALID_HANDLE_VALUE;
    HANDLE find;
    HANDLE console;

    q100s_phase("dup");
    if (q100s_snapshot != NULL) {
        snapshot = q100s_snapshot(Q100S_TH32CS_SNAPPROCESS, 0);
    } else {
        q100s_absent("CreateToolhelp32Snapshot");
    }
    q100s_join(q100s_path, q100s_bin, "*.*");
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(q100s_path, &found);
    console = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE,
                          FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    probe_start("dhs");
    probe_str("snap", q100s_handle_kind(snapshot));
    probe_str("find", q100s_handle_kind(find));
    probe_str("con", q100s_handle_kind(console));
    probe_end();
    q100s_dup_own(snapshot, find, console);
    if (q100s_share != NULL && !q100s_late("holder")) {
        q100s_dup_holder(snapshot, find, console);
    }
    if (q100s_share != NULL && console != INVALID_HANDLE_VALUE && !q100s_late("consoles")) {
        q100s_dup_console_into("x_newcon", Q100S_KID_CONSOLE, CREATE_NEW_CONSOLE, console);
        q100s_dup_console_into("x_nocon", Q100S_KID_DETACHED, DETACHED_PROCESS, console);
    }
    q100s_dup_access();
    q100s_dup_close_source();
    if (console != INVALID_HANDLE_VALUE) {
        CloseHandle(console);
    }
    if (find != INVALID_HANDLE_VALUE) {
        FindClose(find);
    }
    if (snapshot != INVALID_HANDLE_VALUE) {
        CloseHandle(snapshot);
    }
}

/* ---- apc: asynchronous calls ---------------------------------------------------------------- */

static volatile DWORD q100s_apc_runs;
static volatile DWORD q100s_apc_data;

static void WINAPI q100s_apc(DWORD data)
{
    q100s_apc_runs++;
    q100s_apc_data = data;
}

static void q100s_apc_line(const char *label, DWORD queued, DWORD answer, DWORD error,
                           DWORD elapsed)
{
    probe_start("apc");
    probe_str("c", label);
    probe_u32("q", queued);
    probe_hex("r", answer);
    q100s_err("e", error);
    probe_u32("runs", q100s_apc_runs);
    probe_hex("data", q100s_apc_data);
    probe_u32("el", q100s_ms(elapsed));
    probe_end();
}

/*
 * One wait with @p count APCs queued to @p thread first: @p kind 0 is
 * SleepEx, 1 WaitForSingleObjectEx, 2 WaitForMultipleObjectsEx and 3 a plain
 * WaitForSingleObject.
 */
static void q100s_apc_case(const char *label, HANDLE thread, DWORD count, int kind, HANDLE event,
                           DWORD ms, BOOL alertable)
{
    DWORD queued = 0;
    DWORD answer = 0xFFFFFFFFUL;
    DWORD error;
    DWORD start;
    DWORD index;

    q100s_apc_runs = 0;
    q100s_apc_data = 0;
    for (index = 0; index < count; index++) {
        queued += q100s_queue_apc(q100s_apc, thread, 0x51 + index) != 0;
    }
    q100s_arm();
    start = q100s_now();
    if (kind == 0) {
        answer = q100s_sleep_ex(ms, alertable);
    } else if (kind == 1) {
        answer = q100s_wait_one_ex(event, ms, alertable);
    } else if (kind == 2 && q100s_wait_many_ex != NULL) {
        answer = q100s_wait_many_ex(1, &event, FALSE, ms, alertable);
    } else {
        answer = WaitForSingleObject(event, ms);
    }
    error = GetLastError();
    q100s_apc_line(label, queued, answer, error, q100s_now() - start);
}

typedef struct Q100SSleeper
{
    DWORD answer;
    DWORD elapsed;
    DWORD runs;
} Q100SSleeper;

static Q100SSleeper q100s_sleeper;

static DWORD WINAPI q100s_sleeper_thread(LPVOID parameter)
{
    DWORD start = q100s_now();

    (void) parameter;
    q100s_sleeper.answer = q100s_sleep_ex(2000, TRUE);
    q100s_sleeper.elapsed = q100s_now() - start;
    q100s_sleeper.runs = q100s_apc_runs;
    return 0;
}

static void q100s_apc_phase(void)
{
    HANDLE thread = NULL;
    HANDLE event;
    HANDLE set;
    HANDLE sleeper;
    DWORD id;
    DWORD queued;

    q100s_phase("apc");
    if (q100s_queue_apc == NULL || q100s_sleep_ex == NULL || q100s_wait_one_ex == NULL) {
        q100s_absent(q100s_queue_apc == NULL ? "QueueUserAPC"
                     : q100s_sleep_ex == NULL ? "SleepEx"
                                              : "WaitForSingleObjectEx");
        return;
    }
    /*
     * Only real thread handles: what a pseudo or a bad one does is not known
     * and may stop the machine, so none is queued to.
     */
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &thread, 0,
                    FALSE, DUPLICATE_SAME_ACCESS);
    event = CreateEventA(NULL, TRUE, FALSE, NULL);
    set = CreateEventA(NULL, TRUE, TRUE, NULL);
    if (thread == NULL || event == NULL || set == NULL) {
        q100s_absent("thread handle");
        return;
    }
    /* Each "_late" case is an alertable wait that runs what the case before it left queued. */
    q100s_apc_case("plain_wait", thread, 0, 3, event, 50, FALSE);
    q100s_apc_case("sleep_on", thread, 0, 0, event, 50, TRUE);
    q100s_apc_case("sleep_ex", thread, 1, 0, event, 50, TRUE);
    q100s_apc_case("sleep_no", thread, 1, 0, event, 50, FALSE);
    q100s_apc_case("sleep_late", thread, 0, 0, event, 0, TRUE);
    q100s_apc_case("wait_ex", thread, 1, 1, event, 100, TRUE);
    q100s_apc_case("wait_set", thread, 1, 1, set, 100, TRUE);
    q100s_apc_case("wset_late", thread, 0, 0, event, 0, TRUE);
    q100s_apc_case("wait_no", thread, 1, 1, event, 50, FALSE);
    q100s_apc_case("wait_late", thread, 0, 1, event, 0, TRUE);
    q100s_apc_case("many_ex", thread, 1, 2, event, 100, TRUE);
    q100s_apc_case("many_set", thread, 1, 2, set, 100, TRUE);
    q100s_apc_case("mset_late", thread, 0, 0, event, 0, TRUE);
    q100s_apc_case("two", thread, 2, 0, event, 50, TRUE);
    q100s_apc_case("two_late", thread, 0, 0, event, 0, TRUE);
    q100s_apc_case("plain_q", thread, 1, 3, event, 50, FALSE);
    q100s_apc_case("plain_late", thread, 0, 0, event, 0, TRUE);

    probe_zero(&q100s_sleeper, sizeof(q100s_sleeper));
    q100s_apc_runs = 0;
    sleeper = CreateThread(NULL, 0, q100s_sleeper_thread, NULL, 0, &id);
    if (sleeper != NULL) {
        Sleep(100);
        queued = q100s_queue_apc(q100s_apc, sleeper, 0x53);
        WaitForSingleObject(sleeper, 4000);
        probe_start("apo");
        probe_u32("q", queued);
        probe_hex("r", q100s_sleeper.answer);
        probe_u32("runs", q100s_sleeper.runs);
        probe_u32("early", q100s_sleeper.elapsed < 1500);
        probe_end();
        CloseHandle(sleeper);
    }
    CloseHandle(event);
    CloseHandle(set);
    CloseHandle(thread);
}

/* ---- mn63: the first USER call ------------------------------------------------------------- */

static void q100s_msg_line(const char *c, DWORD count, DWORD signalled)
{
    DWORD start;
    DWORD answer;
    DWORD error;
    DWORD index;

    for (index = 0; index < Q100S_EVENTS; index++) {
        ResetEvent(q100s_events[index]);
    }
    SetEvent(q100s_events[signalled]);
    q100s_arm();
    start = q100s_now();
    answer = q100s_msg_wait(count, q100s_events, FALSE, 100, QS_ALLINPUT);
    error = GetLastError();
    probe_start("mw");
    probe_str("c", c);
    probe_s32("r", (long) answer);
    q100s_err("e", error);
    probe_u32("el", q100s_ms(q100s_now() - start));
    probe_end();
}

static DWORD q100s_thread_answer;
static DWORD q100s_thread_error;

/* A second thread's first USER call: one handle, already signalled. */
static DWORD WINAPI q100s_msg_thread(LPVOID parameter)
{
    (void) parameter;
    SetEvent(q100s_events[0]);
    SetLastError(Q100S_SENTINEL);
    q100s_thread_answer = q100s_msg_wait(1, q100s_events, FALSE, 100, QS_ALLINPUT);
    q100s_thread_error = GetLastError();
    return 0;
}

/* The child: its first USER call is @p role's, then the counts again. It writes its own lines. */
static void q100s_kid_msg(DWORD role)
{
    HANDLE thread;
    DWORD id;
    DWORD index;
    int metric;
    DWORD status;
    DWORD error;

    probe_begin(Q100S_SYNC_ID);
    q100s_clock = (Q100SClock) q100s_proc("WINMM.DLL", "timeGetTime");
    q100s_msg_wait =
        (Q100SMsgWait) GetProcAddress(GetModuleHandleA("USER32.DLL"), "MsgWaitForMultipleObjects");
    if (q100s_msg_wait == NULL) {
        ExitProcess(Q100S_CODE | 0xEE);
    }
    for (index = 0; index < Q100S_EVENTS; index++) {
        q100s_events[index] = CreateEventA(NULL, TRUE, FALSE, NULL);
    }
    if (role == Q100S_KID_MN63) {
        q100s_msg_line("first63", 63, 62);
    } else if (role == Q100S_KID_MNONE) {
        q100s_msg_line("first1", 1, 0);
    } else {
        /* A USER call that may not need the thread's queue, then one that does. */
        q100s_arm();
        metric = GetSystemMetrics(SM_CXSCREEN);
        error = GetLastError();
        probe_start("mwm");
        probe_str("c", "metrics");
        probe_s32("r", metric);
        q100s_err("e", error);
        probe_end();
        q100s_arm();
        status = GetQueueStatus(QS_ALLINPUT);
        error = GetLastError();
        probe_start("mwm");
        probe_str("c", "qstatus");
        probe_hex("r", status);
        q100s_err("e", error);
        probe_end();
    }
    q100s_msg_line("again63", 63, 62);
    q100s_msg_line("n62", 62, 61);
    q100s_msg_line("n32", 32, 31);
    q100s_msg_line("n1", 1, 0);
    q100s_msg_line("idx0of63", 63, 0);
    if (role == Q100S_KID_MN63) {
        q100s_thread_answer = 0xFFFFFFFFUL;
        q100s_thread_error = 0;
        thread = CreateThread(NULL, 0, q100s_msg_thread, NULL, 0, &id);
        if (thread != NULL) {
            WaitForSingleObject(thread, 2000);
            CloseHandle(thread);
        }
        probe_start("mwt");
        probe_s32("r", (long) q100s_thread_answer);
        q100s_err("e", q100s_thread_error);
        probe_end();
    }
    for (index = 0; index < Q100S_EVENTS; index++) {
        CloseHandle(q100s_events[index]);
    }
    ExitProcess(Q100S_CODE | role);
}

static void q100s_msg_phase(void)
{
    static const char *const labels[3] = {"mn63", "mnmetric", "mnone"};
    PROCESS_INFORMATION process;
    DWORD code;
    int killed;
    int spawned;
    DWORD role;

    q100s_phase("mn63");
    for (role = Q100S_KID_MN63; role <= Q100S_KID_MNONE; role++) {
        code = 0;
        killed = 0;
        spawned = q100s_spawn(role, 0, 0, 0, 0, &process);
        if (spawned) {
            code = q100s_reap(&process, &killed);
        }
        q100s_kid_line(labels[role - Q100S_KID_MN63], spawned, code, killed);
    }
}

/* ---- Q100DISK: chk, change checks that fail together ---------------------------------------- */

static void q100s_watch_case(const char *label, const char *path, BOOL subtree, DWORD filter)
{
    HANDLE handle;
    DWORD error;

    q100s_arm();
    handle = q100s_find_first(path, subtree, filter);
    error = GetLastError();
    probe_start("fc");
    probe_str("c", label);
    probe_str("r", q100s_handle_kind(handle));
    q100s_err("e", error);
    probe_end();
    if (handle != INVALID_HANDLE_VALUE && handle != NULL) {
        q100s_find_close_change(handle);
    }
}

static void q100s_check_phase(void)
{
    char longer[MAX_PATH + 40];
    DWORD index;

    q100s_phase("chk");
    lstrcpyA(longer, Q100S_WORK "\\");
    for (index = (DWORD) lstrlenA(longer); index < MAX_PATH + 20; index++) {
        longer[index] = 'L';
    }
    longer[index] = '\0';
    q100s_watch_case("ok", Q100S_WORK, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    q100s_watch_case("empty_f0", "", FALSE, 0);
    q100s_watch_case("empty_s2", "", 2, FILE_NOTIFY_CHANGE_FILE_NAME);
    q100s_watch_case("miss_f0", Q100S_WORK "\\NOSUCH", FALSE, 0);
    q100s_watch_case("miss_s2", Q100S_WORK "\\NOSUCH", 2, FILE_NOTIFY_CHANGE_FILE_NAME);
    q100s_watch_case("miss_fbig", Q100S_WORK "\\NOSUCH", FALSE, 0x200);
    q100s_watch_case("slash_f0", Q100S_WORK "\\", FALSE, 0);
    q100s_watch_case("slash_s2", Q100S_WORK "\\", 2, FILE_NOTIFY_CHANGE_FILE_NAME);
    q100s_watch_case("file_f0", Q100S_WORK "\\HAVE.TXT", FALSE, 0);
    q100s_watch_case("wild_f0", Q100S_WORK "\\*.*", FALSE, 0);
    q100s_watch_case("long_f0", longer, FALSE, 0);
    q100s_watch_case("long_s2", longer, 2, FILE_NOTIFY_CHANGE_FILE_NAME);
    q100s_watch_case("ok_f0s2", Q100S_WORK, 2, 0);
    q100s_watch_case("bare_f0", "Q100D", FALSE, 0);
    q100s_watch_case("nodrv_f0", "Q:\\", FALSE, 0);
}

/* ---- opens: writes closed while a watch lives ------------------------------------------------ */

static HANDLE q100s_watch(const char *path, DWORD filter)
{
    HANDLE handle = q100s_find_first(path, FALSE, filter);

    return handle == INVALID_HANDLE_VALUE ? NULL : handle;
}

/* The first 10 ms poll at which @p watch was seen signalled, or -1; it is re-armed after. */
static long q100s_seen(HANDLE watch)
{
    DWORD start = q100s_now();
    long poll;

    for (poll = 0; poll < Q100S_POLLS; poll++) {
        if (poll != 0) {
            if (q100s_now() - start >= Q100S_POLLS * Q100S_POLL_MS) {
                break;
            }
            Sleep(Q100S_POLL_MS);
        }
        if (WaitForSingleObject(watch, 0) == WAIT_OBJECT_0) {
            q100s_find_next_change(watch);
            Sleep(Q100S_SETTLE_MS);
            if (WaitForSingleObject(watch, 0) == WAIT_OBJECT_0) {
                q100s_find_next_change(watch);
            }
            return poll;
        }
    }
    return -1;
}

static char q100s_poll_char(long poll)
{
    if (poll < 0) {
        return '-';
    }
    return poll < 10 ? (char) ('0' + poll) : '+';
}

/*
 * The watches polled together every 10 ms, as Q98WAIT polled its matrix:
 * @p firsts gets the poll each was first seen signalled at (-1 never, -2 no
 * watch). Poll 0 is taken as soon as the operation has returned. Then each
 * one seen is re-armed, and again if it is signalled once more 30 ms later.
 */
static DWORD q100s_poll_all(HANDLE *watches, DWORD count, long *firsts)
{
    DWORD start = q100s_now();
    DWORD live = 0;
    DWORD hit = 0;
    DWORD poll;
    DWORD index;

    for (index = 0; index < count; index++) {
        firsts[index] = watches[index] != NULL ? -1 : -2;
        if (watches[index] != NULL) {
            live |= 1UL << index;
        }
    }
    for (poll = 0; poll < Q100S_POLLS && hit != live; poll++) {
        if (poll != 0) {
            if (q100s_now() - start >= Q100S_POLLS * Q100S_POLL_MS) {
                break;
            }
            Sleep(Q100S_POLL_MS);
        }
        for (index = 0; index < count; index++) {
            if ((live & (1UL << index)) != 0 && firsts[index] == -1 &&
                WaitForSingleObject(watches[index], 0) == WAIT_OBJECT_0) {
                firsts[index] = (long) poll;
                hit |= 1UL << index;
            }
        }
    }
    for (index = 0; index < count; index++) {
        if ((hit & (1UL << index)) != 0) {
            q100s_find_next_change(watches[index]);
        }
    }
    if (hit != 0) {
        Sleep(Q100S_SETTLE_MS);
        for (index = 0; index < count; index++) {
            if ((hit & (1UL << index)) != 0 &&
                WaitForSingleObject(watches[index], 0) == WAIT_OBJECT_0) {
                q100s_find_next_change(watches[index]);
            }
        }
    }
    return hit;
}

/*
 * One byte added at the end: the size changes, so the close has a change to
 * tell even within the two seconds a FAT time keeps.
 */
static void q100s_append(HANDLE file, const char *byte)
{
    DWORD written = 0;

    SetFilePointer(file, 0, NULL, FILE_END);
    WriteFile(file, byte, 1, &written, NULL);
}

static void q100s_opens_phase(void)
{
    static HANDLE files[Q100S_OPENS];
    static char marks[Q100S_OPENS + 1];
    HANDLE early_written;
    HANDLE early_later;
    HANDLE watch;
    DWORD opened = 0;
    DWORD index;
    char name[16];
    long early1;
    long early2;
    DWORD signalled;

    q100s_phase("opens");
    for (index = 0; index < Q100S_OPENS; index++) {
        lstrcpyA(name, "W00.TXT");
        name[1] = (char) ('0' + index / 10);
        name[2] = (char) ('0' + index % 10);
        q100s_join(q100s_path, Q100S_WORK, name);
        q100s_make_file(q100s_path, 10);
    }
    q100s_join(q100s_path, Q100S_WORK, "E1.TXT");
    q100s_make_file(q100s_path, 10);
    early_written = CreateFileA(q100s_path, GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                                FILE_ATTRIBUTE_NORMAL, NULL);
    if (early_written != INVALID_HANDLE_VALUE) {
        q100s_append(early_written, "x");
    }
    q100s_join(q100s_path, Q100S_WORK, "E2.TXT");
    q100s_make_file(q100s_path, 10);
    early_later = CreateFileA(q100s_path, GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    watch = q100s_watch(Q100S_WORK, FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE);
    signalled = watch != NULL && WaitForSingleObject(watch, 0) == WAIT_OBJECT_0;
    probe_start("ow");
    probe_str("watch", watch != NULL ? "set" : "null");
    probe_u32("pre", signalled);
    probe_end();
    if (watch == NULL) {
        if (early_written != INVALID_HANDLE_VALUE) {
            CloseHandle(early_written);
        }
        if (early_later != INVALID_HANDLE_VALUE) {
            CloseHandle(early_later);
        }
        return;
    }
    if (early_later != INVALID_HANDLE_VALUE) {
        q100s_append(early_later, "y");
    }
    for (index = 0; index < Q100S_OPENS; index++) {
        lstrcpyA(name, "W00.TXT");
        name[1] = (char) ('0' + index / 10);
        name[2] = (char) ('0' + index % 10);
        q100s_join(q100s_path, Q100S_WORK, name);
        files[index] = CreateFileA(q100s_path, GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                                   FILE_ATTRIBUTE_NORMAL, NULL);
        if (files[index] != INVALID_HANDLE_VALUE) {
            opened++;
            q100s_append(files[index], "z");
        }
    }
    /* Opening and writing signal nothing in Q98WAIT's matrix: a signal here is re-armed. */
    signalled = WaitForSingleObject(watch, 0) == WAIT_OBJECT_0;
    probe_start("owb");
    probe_u32("opened", opened);
    probe_u32("sig", signalled);
    probe_end();
    if (signalled) {
        q100s_find_next_change(watch);
    }
    early1 = -2;
    early2 = -2;
    if (early_written != INVALID_HANDLE_VALUE) {
        CloseHandle(early_written);
        early1 = q100s_seen(watch);
    }
    if (early_later != INVALID_HANDLE_VALUE) {
        CloseHandle(early_later);
        early2 = q100s_seen(watch);
    }
    for (index = 0; index < Q100S_OPENS; index++) {
        if (files[index] == INVALID_HANDLE_VALUE) {
            marks[index] = 'x';
            continue;
        }
        CloseHandle(files[index]);
        marks[index] = q100s_poll_char(q100s_seen(watch));
    }
    marks[Q100S_OPENS] = '\0';
    probe_start("oc");
    probe_s32("e1", early1);
    probe_s32("e2", early2);
    probe_str("t", marks);
    probe_end();
    q100s_find_close_change(watch);
}

/* ---- copy: what CopyFileA and MoveFileA tell five watches ---------------------------------- */

#define Q100S_OP_COPY 1
#define Q100S_OP_COPY_NEW 2
#define Q100S_OP_MOVE 3

static const Q100SCopyOp q100s_copy_ops[] = {
    {"copy_in", Q100S_OP_COPY, Q100S_SIBLING, "SRC.TXT", Q100S_WORK, "CPY.TXT"},
    {"copy_over", Q100S_OP_COPY, Q100S_SIBLING, "SRC2.TXT", Q100S_WORK, "CPY.TXT"},
    {"copy_fail", Q100S_OP_COPY_NEW, Q100S_SIBLING, "SRC.TXT", Q100S_WORK, "CPY.TXT"},
    {"copy_out", Q100S_OP_COPY, Q100S_WORK, "CPY.TXT", Q100S_SIBLING, "OUT.TXT"},
    {"copy_here", Q100S_OP_COPY, Q100S_WORK, "CPY.TXT", Q100S_WORK, "CPY2.TXT"},
    {"move_in", Q100S_OP_MOVE, Q100S_SIBLING, "MV.TXT", Q100S_WORK, "MV.TXT"},
    {"move_out", Q100S_OP_MOVE, Q100S_WORK, "MV.TXT", Q100S_SIBLING, "MV2.TXT"},
};

static void q100s_copy_phase(void)
{
    static const DWORD bits[5] = {0x01, 0x02, 0x04, 0x08, 0x10};
    HANDLE watches[5];
    long firsts[5];
    char marks[16];
    DWORD index;
    DWORD op;
    DWORD pre;
    DWORD hit;
    BOOL done;
    DWORD error;

    q100s_phase("copy");
    q100s_join(q100s_path, Q100S_SIBLING, "SRC.TXT");
    q100s_make_file(q100s_path, 100);
    q100s_join(q100s_path, Q100S_SIBLING, "SRC2.TXT");
    q100s_make_file(q100s_path, 300);
    q100s_join(q100s_path, Q100S_SIBLING, "MV.TXT");
    q100s_make_file(q100s_path, 50);
    for (index = 0; index < 5; index++) {
        watches[index] = q100s_watch(Q100S_WORK, bits[index]);
    }
    for (op = 0; op < sizeof(q100s_copy_ops) / sizeof(q100s_copy_ops[0]); op++) {
        const Q100SCopyOp *item = &q100s_copy_ops[op];
        DWORD length = 0;

        pre = 0;
        for (index = 0; index < 5; index++) {
            if (watches[index] != NULL && WaitForSingleObject(watches[index], 0) == WAIT_OBJECT_0) {
                pre |= 1UL << index;
                q100s_find_next_change(watches[index]);
            }
        }
        Sleep(Q100S_SETTLE_MS);
        q100s_join(q100s_path, item->from_folder, item->from);
        q100s_join(q100s_path2, item->to_folder, item->to);
        q100s_arm();
        if (item->kind == Q100S_OP_MOVE) {
            done = MoveFileA(q100s_path, q100s_path2);
        } else {
            done = CopyFileA(q100s_path, q100s_path2, item->kind == Q100S_OP_COPY_NEW);
        }
        error = GetLastError();
        hit = q100s_poll_all(watches, 5, firsts);
        for (index = 0; index < 5; index++) {
            if (index != 0) {
                marks[length++] = ',';
            }
            marks[length++] = firsts[index] == -2 ? 'x' : q100s_poll_char(firsts[index]);
        }
        marks[length] = '\0';
        probe_start("mx");
        probe_str("op", item->name);
        probe_s32("ok", (long) done);
        q100s_err("e", error);
        probe_hex("pre", pre);
        probe_hex("hit", hit);
        probe_str("t", marks);
        probe_end();
    }
    for (index = 0; index < 5; index++) {
        if (watches[index] != NULL) {
            q100s_find_close_change(watches[index]);
        }
    }
}

/* ---- free: GetDiskFreeSpaceExA and GetDiskFreeSpaceA ---------------------------------------- */

static const Q100SFreePath q100s_free_paths[] = {
    {"root", "C:\\"},
    {"w95t", "C:\\W95T"},
    {"w95t_", "C:\\W95T\\"},
    {"work", Q100S_WORK},
    {"file", Q100S_WORK "\\HAVE.TXT"},
    {"miss", "C:\\NOSUCH"},
    {"miss_", "C:\\NOSUCH\\"},
    {"drive", "C:"},
    {"rel", "W95T"},
    {"slash", "\\"},
    {"slashw", "\\W95T"},
    {"empty", ""},
    {"null", NULL},
    {"droot", "D:\\"},
    {"dmiss", "D:\\NOSUCH"},
    {"nodrv", "Q:\\"},
};

static void q100s_free_phase(void)
{
    DWORD root[6];
    DWORD ex[6];
    DWORD old[4];
    BOOL answer;
    BOOL old_answer;
    DWORD error;
    DWORD old_error;
    DWORD index;

    q100s_phase("free");
    probe_zero(root, sizeof(root));
    if (q100s_free_ex != NULL) {
        q100s_free_ex("C:\\", &root[0], &root[2], &root[4]);
    } else {
        q100s_absent("GetDiskFreeSpaceExA");
    }
    probe_start("fr");
    probe_u32("tothi", root[3]);
    probe_u32("big", root[3] != 0 || root[2] > 0x7FFFFFFFUL);
    probe_u32("availfree", root[0] == root[4] && root[1] == root[5]);
    probe_end();
    for (index = 0; index < sizeof(q100s_free_paths) / sizeof(q100s_free_paths[0]); index++) {
        const char *path = q100s_free_paths[index].path;
        DWORD same = 0;

        probe_zero(ex, sizeof(ex));
        answer = FALSE;
        error = Q100S_SENTINEL;
        if (q100s_free_ex != NULL) {
            q100s_arm();
            answer = q100s_free_ex(path, &ex[0], &ex[2], &ex[4]);
            error = GetLastError();
            same = ex[2] == root[2] && ex[3] == root[3];
        }
        probe_zero(old, sizeof(old));
        q100s_arm();
        old_answer = GetDiskFreeSpaceA(path, &old[0], &old[1], &old[2], &old[3]);
        old_error = GetLastError();
        probe_start("fs");
        probe_str("c", q100s_free_paths[index].label);
        probe_s32("rx", (long) answer);
        q100s_err("ex", error);
        if (answer) {
            probe_u32("same", same);
        }
        probe_s32("r", (long) old_answer);
        q100s_err("e", old_error);
        if (old_answer) {
            probe_u32("spc", old[0]);
            probe_u32("bps", old[1]);
        }
        probe_end();
    }
}

/* ---- th: Toolhelp's snapshots and walks ------------------------------------------------------ */

static DWORD q100s_pids[32];
static DWORD q100s_pid_count;

/* The index in the full walk of the process @p entry names, or 99. */
static DWORD q100s_pid_index(const Q100SProcessEntry *entry)
{
    DWORD index;

    for (index = 0; index < q100s_pid_count; index++) {
        if (q100s_pids[index] == entry->process) {
            return index;
        }
    }
    return 99;
}

static void q100s_walk_line(const char *label, BOOL answer, DWORD error,
                            const Q100SProcessEntry *entry)
{
    probe_start("tw");
    probe_str("c", label);
    probe_s32("r", (long) answer);
    q100s_err("e", error);
    probe_u32("size", entry->size);
    if (answer) {
        probe_u32("at", q100s_pid_index(entry));
    }
    probe_end();
}

/* One First or Next with dwSize @p size; the entry is filled with 0xA5 first. */
static BOOL q100s_walk(const char *label, HANDLE snapshot, int first, DWORD size,
                       Q100SProcessEntry *entry)
{
    BOOL answer;
    DWORD error;
    DWORD index;
    BYTE *bytes = (BYTE *) entry;

    for (index = 0; index < sizeof(*entry); index++) {
        bytes[index] = 0xA5;
    }
    entry->size = size;
    q100s_arm();
    answer = first ? q100s_first(snapshot, entry) : q100s_next(snapshot, entry);
    error = GetLastError();
    if (label != NULL) {
        q100s_walk_line(label, answer, error, entry);
    }
    return answer;
}

static void q100s_entry_lines(void)
{
    Q100SProcessEntry entry;
    HANDLE snapshot = q100s_snapshot(Q100S_TH32CS_SNAPPROCESS, 0);
    BOOL more;
    DWORD index = 0;
    DWORD parent_at = 99;
    DWORD self_at = 99;
    DWORD self_parent = 0;

    if (snapshot == INVALID_HANDLE_VALUE) {
        return;
    }
    q100s_pid_count = 0;
    more = q100s_walk(NULL, snapshot, 1, sizeof(entry), &entry);
    while (more && index < 32) {
        q100s_pids[index] = entry.process;
        if (entry.process == GetCurrentProcessId()) {
            self_at = index;
            self_parent = entry.parent;
        }
        probe_start("te");
        probe_u32("i", index);
        probe_u32("use", entry.usage);
        probe_u32("thr", entry.threads);
        probe_s32("pri", entry.base);
        probe_hex("fl", entry.flags);
        probe_str("heap", entry.heap == 0 ? "0"
                          : entry.heap == (DWORD) GetProcessHeap() ? "ph"
                                                                    : "nz");
        probe_str("mod", entry.module == 0 ? "0"
                         : entry.module == (DWORD) GetModuleHandleA(NULL) ? "hm"
                                                                           : "nz");
        probe_str("f", q100s_base(entry.file));
        probe_end();
        index++;
        more = q100s_walk(NULL, snapshot, 0, sizeof(entry), &entry);
    }
    q100s_pid_count = index;
    for (index = 0; index < q100s_pid_count; index++) {
        if (q100s_pids[index] == self_parent) {
            parent_at = index;
        }
    }
    probe_start("tself");
    probe_u32("n", q100s_pid_count);
    probe_u32("at", self_at);
    probe_u32("parent", parent_at);
    probe_end();
    CloseHandle(snapshot);
}

static void q100s_walk_orders(void)
{
    Q100SProcessEntry entry;
    HANDLE snapshot = q100s_snapshot(Q100S_TH32CS_SNAPPROCESS, 0);
    DWORD index;

    if (snapshot == INVALID_HANDLE_VALUE) {
        return;
    }
    q100s_walk("next_first", snapshot, 0, sizeof(entry), &entry);
    q100s_walk("next_then", snapshot, 0, sizeof(entry), &entry);
    q100s_walk("first", snapshot, 1, sizeof(entry), &entry);
    q100s_walk("first_0", snapshot, 1, 0, &entry);
    q100s_walk("next_a", snapshot, 0, sizeof(entry), &entry);
    q100s_walk("next_0", snapshot, 0, 0, &entry);
    q100s_walk("next_b", snapshot, 0, sizeof(entry), &entry);
    q100s_walk("next_36", snapshot, 0, 36, &entry);
    probe_start("twb");
    probe_hex("usage", entry.usage);
    probe_hex("file0", (DWORD) (BYTE) entry.file[0]);
    probe_end();
    q100s_walk("next_40", snapshot, 0, 40, &entry);
    q100s_walk("next_big", snapshot, 0, sizeof(entry) + 4, &entry);
    for (index = 0; index < 40; index++) {
        if (!q100s_walk(NULL, snapshot, 0, sizeof(entry), &entry)) {
            break;
        }
    }
    q100s_walk("past", snapshot, 0, sizeof(entry), &entry);
    probe_start("twp");
    probe_hex("usage", entry.usage);
    probe_hex("file0", (DWORD) (BYTE) entry.file[0]);
    probe_end();
    q100s_walk("past2", snapshot, 0, sizeof(entry), &entry);
    q100s_walk("again", snapshot, 1, sizeof(entry), &entry);
    CloseHandle(snapshot);
    q100s_walk("closed", snapshot, 1, sizeof(entry), &entry);
}

static void q100s_snapshot_count(void)
{
    static HANDLE snapshots[Q100S_SNAPSHOTS];
    DWORD count = 0;
    DWORD error = Q100S_SENTINEL;
    DWORD flags[3];
    DWORD index;

    for (count = 0; count < Q100S_SNAPSHOTS; count++) {
        q100s_arm();
        snapshots[count] = q100s_snapshot(Q100S_TH32CS_SNAPPROCESS, 0);
        if (snapshots[count] == INVALID_HANDLE_VALUE) {
            error = GetLastError();
            break;
        }
    }
    probe_start("tn");
    probe_u32("n", count);
    probe_u32("capped", count == Q100S_SNAPSHOTS);
    q100s_err("e", error);
    probe_end();
    for (index = 0; index < count; index++) {
        CloseHandle(snapshots[index]);
    }
    flags[0] = 0;
    flags[1] = 0x00000008UL;
    flags[2] = 0x80000000UL;
    for (index = 0; index < 3; index++) {
        HANDLE snapshot;

        q100s_arm();
        snapshot = q100s_snapshot(flags[index], 0);
        error = GetLastError();
        probe_start("tf");
        probe_hex("f", flags[index]);
        probe_str("r", q100s_handle_kind(snapshot));
        q100s_err("e", error);
        probe_end();
        if (snapshot != INVALID_HANDLE_VALUE) {
            CloseHandle(snapshot);
        }
    }
}

static void q100s_toolhelp_phase(void)
{
    q100s_phase("th");
    if (q100s_snapshot == NULL || q100s_first == NULL || q100s_next == NULL) {
        q100s_absent("Toolhelp");
        return;
    }
    q100s_entry_lines();
    q100s_walk_orders();
    q100s_snapshot_count();
}

/* ---- rcr: RegConnectRegistryA's checks ------------------------------------------------------- */

static void q100s_connect_case(const char *c, LPCSTR machine, HKEY root, int with_result)
{
    HKEY key = (HKEY) Q100S_KEPT;
    LONG answer;
    DWORD error;

    q100s_arm();
    answer = q100s_connect(machine, root, with_result ? &key : NULL);
    error = GetLastError();
    probe_start("rcn");
    probe_str("c", c);
    probe_s32("r", answer);
    q100s_err("e", error);
    probe_str("k", key == (HKEY) Q100S_KEPT ? "k"
                   : key == NULL            ? "0"
                   : key == root            ? "root"
                                            : "other");
    probe_end();
    if (answer == ERROR_SUCCESS && key != NULL && key != (HKEY) Q100S_KEPT && key != root) {
        RegCloseKey(key);
    }
}

static void q100s_connect_phase(void)
{
    HKEY sub = NULL;

    q100s_phase("rcr");
    if (q100s_connect == NULL) {
        q100s_absent("RegConnectRegistryA");
        return;
    }
    q100s_connect_case("badk_nores", NULL, (HKEY) 0x1234, 0);
    q100s_connect_case("badk7_nores", NULL, (HKEY) 0x80000007UL, 0);
    q100s_connect_case("empm_nores", "", HKEY_LOCAL_MACHINE, 0);
    q100s_connect_case("empm_badk", "", (HKEY) 0x1234, 1);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software", 0, KEY_READ, &sub) == ERROR_SUCCESS) {
        q100s_connect_case("subkey", NULL, sub, 1);
        q100s_connect_case("subkey_nores", NULL, sub, 0);
        RegCloseKey(sub);
    }
    q100s_connect_case("hkcr", NULL, HKEY_CLASSES_ROOT, 1);
    q100s_connect_case("hkcc", NULL, HKEY_CURRENT_CONFIG, 1);
    q100s_connect_case("hkdd", NULL, HKEY_DYN_DATA, 1);
    q100s_connect_case("hkpd", NULL, HKEY_PERFORMANCE_DATA, 1);
}

/* ---- the entries ----------------------------------------------------------------------------- */

static void q100s_sync(void)
{
    q100s_open_phase();
    if (!q100s_late("rel")) {
        q100s_release_phase();
    }
    if (!q100s_late("close")) {
        q100s_close_phase();
    }
    if (!q100s_late("dup")) {
        q100s_dup_phase();
    }
    if (!q100s_late("apc")) {
        q100s_apc_phase();
    }
    if (!q100s_late("mn63")) {
        q100s_msg_phase();
    }
}

static void q100s_disk(void)
{
    BOOL made;
    DWORD error;

    CreateDirectoryA(Q100S_TMP, NULL);
    q100s_wipe(Q100S_WORK, 0);
    q100s_wipe(Q100S_SIBLING, 0);
    q100s_arm();
    made = CreateDirectoryA(Q100S_WORK, NULL) && CreateDirectoryA(Q100S_SIBLING, NULL);
    error = GetLastError();
    q100s_join(q100s_path, Q100S_WORK, "HAVE.TXT");
    made = made && q100s_make_file(q100s_path, 10);
    probe_start("work");
    probe_u32("made", (DWORD) made);
    q100s_err("e", error);
    probe_end();
    probe_check(made, "work folders");
    if (made) {
        if (q100s_find_first == NULL || q100s_find_next_change == NULL ||
            q100s_find_close_change == NULL) {
            q100s_absent("FindFirstChangeNotificationA");
        } else {
            q100s_check_phase();
            if (!q100s_late("opens")) {
                q100s_opens_phase();
            }
            if (!q100s_late("copy")) {
                q100s_copy_phase();
            }
        }
        if (!q100s_late("free")) {
            q100s_free_phase();
        }
    }
    if (!q100s_late("th")) {
        q100s_toolhelp_phase();
    }
    if (!q100s_late("rcr")) {
        q100s_connect_phase();
    }
    q100s_wipe(Q100S_WORK, 0);
    q100s_wipe(Q100S_SIBLING, 0);
    probe_start("cleanup");
    probe_u32("gone", GetFileAttributesA(Q100S_WORK) == 0xFFFFFFFFUL &&
                          GetFileAttributesA(Q100S_SIBLING) == 0xFFFFFFFFUL);
    probe_end();
    RemoveDirectoryA(Q100S_TMP);
}

/* A child: the role /q100sk names; it always ends by itself. */
static void q100s_kid(DWORD role)
{
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    q100s_share_open();
    q100s_first = (Q100SWalk) q100s_proc("KERNEL32.DLL", "Process32First");
    if (role == Q100S_KID_INHERIT) {
        q100s_kid_inherit();
    }
    if (role >= Q100S_KID_MN63 && role <= Q100S_KID_MNONE) {
        q100s_kid_msg(role);
    }
    if (role == Q100S_KID_HOLDER) {
        q100s_kid_holder();
    }
    if (role == Q100S_KID_CONSOLE || role == Q100S_KID_DETACHED) {
        q100s_kid_target();
    }
    if (role == Q100S_KID_SEARCH) {
        q100s_kid_search();
    }
    if (role == Q100S_KID_QUICK) {
        ExitProcess(Q100S_CODE | Q100S_KID_QUICK);
    }
    ExitProcess(Q100S_CODE | 0xFF);
}

void w95t_entry(void)
{
    int disk;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q100s_names_of_self();
    if (probe_has_argument(Q100S_KID)) {
        q100s_kid(probe_argument_hex(Q100S_KID));
    }
    q100s_started = GetTickCount();
    disk = probe_has_argument(Q100S_DISK);
    q100s_id = disk ? Q100S_DISK_ID : Q100S_SYNC_ID;
    probe_begin(q100s_id);
    probe_env("start");
    q100s_bind();
    probe_start("clk");
    probe_str("src", q100s_clock != NULL ? "mm" : "tick");
    probe_end();
    q100s_unreadable = (BYTE *) VirtualAlloc(NULL, 4096, MEM_RESERVE, PAGE_NOACCESS);
    q100s_share_open();
    probe_check(q100s_share != NULL, "shared block");
    if (disk) {
        q100s_disk();
    } else {
        q100s_sync();
    }
    if (q100s_unreadable != NULL) {
        VirtualFree(q100s_unreadable, 0, MEM_RELEASE);
    }
    if (q100s_share != NULL) {
        UnmapViewOfFile(q100s_share);
    }
    if (q100s_share_mapping != NULL) {
        CloseHandle(q100s_share_mapping);
    }
    probe_env("end");
    probe_finish();
}
