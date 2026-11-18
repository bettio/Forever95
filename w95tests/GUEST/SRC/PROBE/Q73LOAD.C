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
 * Programs and DLLs as files on C:: where Windows 95 finds a bare name, what
 * it calls a module it loaded, and which files it holds while they run.
 *
 * A console program with no window. It works only inside C:\W95T\TMP\Q73,
 * which it empties and makes first and removes last, and in the system and
 * Windows directories, where it leaves nothing behind. Every call is made with
 * the last error set to a sentinel, and a line says "err=keep" when the call
 * left it alone. Two entries:
 *
 *   - (no argument) search: a finder, this program copied to @\FIND and
 *     started there with @\CWD as its current directory and a PATH of @\PATH
 *     alone, starts Q73KID.EXE by a bare name (CreateProcessA with and
 *     without lpApplicationName, WinExec, the name without ".EXE") with a copy
 *     of it in each of those places, the system directory and the Windows
 *     directory; each round names the copy that ran, which is then removed,
 *     until none is left. The same for LoadLibraryA of Q73DLL with and
 *     without ".DLL". Then Q73IMP.EXE, which imports Q73DLL, copied to @\IMP
 *     and started there, with copies of Q73DLL in the same five places,
 *     removed one by one until one is left (none at all is Q63RISK's case);
 *   - /names (Q73NAME): what GetModuleFileNameA says of a program started,
 *     and of a DLL loaded, by a lower-case path, a short alias of a long
 *     directory, a relative path, a path through "." and "..", and a long
 *     path with a space; GetModuleHandleA by each form; Q73DLL loaded from
 *     two directories, then by its bare name while one is loaded; and the
 *     files of a suspended program, an ended one whose handle is still open,
 *     a DLL loaded twice and freed once, a DLL a child holds too, and a
 *     running program made read-only, each deleted, moved or opened.
 *
 * A child prints nothing: a copy of this program started with /q73kid writes
 * its GetModuleFileNameA into the shared block Q73SHARE and exits with 0x73;
 * /q73find N is the finder; /q73hold loads the DLL it is told to and waits for
 * the event Q73GO; /q73linger only waits for it. Paths inside the work
 * directory are printed with it written "@", and "pc" says the case the work
 * directory came back in.
 */

#include "PROBE.H"

#define Q73_ID "Q73LOAD"
#define Q73_TMP "C:\\W95T\\TMP"
#define Q73_WORK "C:\\W95T\\TMP\\Q73"
#define Q73_SENTINEL 0xDEADUL
#define Q73_KID "/q73kid"
#define Q73_FIND "/q73find"
#define Q73_HOLD "/q73hold"
#define Q73_LINGER "/q73linger"
#define Q73_NAMES "/names"
#define Q73_NAMES_ID "Q73NAME"
#define Q73_GO "Q73GO"
#define Q73_WAIT_MS 8000
#define Q73_PATH_CAP 300
#define Q73_PLACES 5

/* What a child leaves for its parent; Q73IMP.C has the same block. */
typedef struct Q73Share
{
    DWORD done;
    DWORD answer;
    DWORD error;
    DWORD length;
    char path[MAX_PATH + 4];
} Q73Share;

static Q73Share *q73_share;
static char q73_self[MAX_PATH];
static char q73_bin[MAX_PATH];
static char q73_places[Q73_PLACES][MAX_PATH];
static const char *const q73_place_names[Q73_PLACES] = {"app", "cwd", "sys", "win", "path"};
static char q73_paths[4][MAX_PATH];
static char q73_text[Q73_PATH_CAP];
static char q73_command[Q73_PATH_CAP];
static char q73_short[MAX_PATH];
/* The finder's whole environment: a PATH of @\PATH and nothing else. */
static const char q73_environment[] = "PATH=" Q73_WORK "\\PATH\0";

/* ---- helpers --------------------------------------------------------------- */

static const char *q73_at(DWORD slot, const char *name)
{
    lstrcpyA(q73_paths[slot], Q73_WORK "\\");
    lstrcatA(q73_paths[slot], name);
    return q73_paths[slot];
}

static void q73_arm(void)
{
    SetLastError(Q73_SENTINEL);
}

static void q73_err_as(const char *key, DWORD error)
{
    if (error == Q73_SENTINEL) {
        probe_str(key, "keep");
    } else {
        probe_u32(key, error);
    }
}

static void q73_answer(const char *label, long result)
{
    DWORD error = GetLastError();

    probe_start("ans");
    probe_str("f", label);
    probe_s32("r", result);
    q73_err_as("err", error);
    probe_end();
}

/* The directory part of a path, without its last backslash. */
static void q73_directory_of(char *directory, const char *path)
{
    int last = -1;
    int index;

    for (index = 0; path[index] != '\0'; index++) {
        if (path[index] == '\\') {
            last = index;
        }
    }
    for (index = 0; index < last; index++) {
        directory[index] = path[index];
    }
    directory[last < 0 ? 0 : last] = '\0';
}

/* "@" for the work directory, in any case; *case_out says the case it had. */
static DWORD q73_subst(const char *path, const char **case_out)
{
    static const char work[] = Q73_WORK;
    DWORD used = 0;
    DWORD index = 0;
    int upper = 1;
    int lower = 1;

    *case_out = "-";
    while (work[index] != '\0') {
        char one = path[index];
        char two = work[index];

        if (one >= 'a' && one <= 'z') {
            upper = 0;
            one = (char) (one - 'a' + 'A');
        } else if (one >= 'A' && one <= 'Z') {
            lower = 0;
        }
        if (one != two) {
            break;
        }
        index++;
    }
    if (work[index] == '\0' && (path[index] == '\\' || path[index] == '\0')) {
        q73_text[used++] = '@';
        *case_out = upper ? "up" : (lower ? "low" : "mix");
    } else {
        index = 0;
    }
    while (path[index] != '\0' && used + 1 < Q73_PATH_CAP) {
        q73_text[used++] = path[index++];
    }
    q73_text[used] = '\0';
    return used;
}

/* A path on a line of its own: its first 48 characters, its length, its case. */
static void q73_path_line(const char *label, const char *path)
{
    char chunk[25];
    const char *work_case;
    DWORD length = q73_subst(path, &work_case);
    DWORD index;

    for (index = 0; index < 24 && 24 + index < length; index++) {
        chunk[index] = q73_text[24 + index];
    }
    chunk[index] = '\0';
    probe_start("path");
    probe_str("c", label);
    probe_u32("len", length);
    probe_str("pc", work_case);
    probe_str("p1", length != 0 ? q73_text : "-");
    probe_str("p2", chunk[0] != '\0' ? chunk : "-");
    probe_end();
}

static void q73_remove(const char *path)
{
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(path);
}

/* Empties and removes a directory, four levels down at most. */
static void q73_wipe(const char *directory, DWORD depth)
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
                q73_wipe(child, depth + 1);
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

/* @p file in place @p place, in q73_paths[slot]. */
static const char *q73_in_place(DWORD slot, DWORD place, const char *file)
{
    lstrcpyA(q73_paths[slot], q73_places[place]);
    lstrcatA(q73_paths[slot], "\\");
    lstrcatA(q73_paths[slot], file);
    return q73_paths[slot];
}

/* Every copy this program could have left in the system and Windows directories. */
static void q73_clean_places(void)
{
    static const char *const files[3] = {"Q73KID.EXE", "Q73DLL.DLL", "Q73DLL"};
    DWORD file;
    DWORD place;

    for (file = 0; file < 3; file++) {
        for (place = 2; place <= 3; place++) {
            if (q73_places[place][0] != '\0') {
                q73_remove(q73_in_place(3, place, files[file]));
            }
        }
    }
}

/* Copies @p source into all five places as @p file; prints the copies that failed. */
static void q73_place_all(const char *source, const char *file)
{
    DWORD place;
    DWORD made = 0;

    for (place = 0; place < Q73_PLACES; place++) {
        if (CopyFileA(source, q73_in_place(2, place, file), FALSE)) {
            made |= 1UL << place;
        }
    }
    probe_start("placed");
    probe_str("f", file);
    probe_hex("made", made);
    probe_end();
}

static void q73_remove_all(const char *file)
{
    DWORD place;

    for (place = 0; place < Q73_PLACES; place++) {
        q73_remove(q73_in_place(2, place, file));
    }
}

/* Which place @p path names, or Q73_PLACES for none. */
static DWORD q73_which(const char *path, const char *file)
{
    DWORD place;

    for (place = 0; place < Q73_PLACES; place++) {
        if (lstrcmpiA(path, q73_in_place(3, place, file)) == 0) {
            return place;
        }
    }
    return Q73_PLACES;
}

static void q73_share_open(void)
{
    HANDLE mapping =
        CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, "Q73SHARE");

    if (mapping != NULL) {
        q73_share = (Q73Share *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
}

static void q73_share_clear(void)
{
    if (q73_share != NULL) {
        probe_zero(q73_share, sizeof(*q73_share));
    }
}

/* Waits up to 5 s for a child to say it has written the shared block. */
static DWORD q73_share_wait(void)
{
    DWORD waited = 0;

    while (q73_share != NULL && q73_share->done == 0 && waited < 5000) {
        Sleep(50);
        waited += 50;
    }
    return q73_share != NULL ? q73_share->done : 0;
}

/* Starts @p command (with @p application, if any) and waits for it; FALSE if it never ran. */
static BOOL q73_run(const char *application, const char *command, DWORD flags,
                    const char *directory, const void *environment, PROCESS_INFORMATION *process)
{
    STARTUPINFOA startup;
    BOOL started;

    probe_zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    probe_zero(process, sizeof(*process));
    lstrcpyA(q73_command, command);
    q73_arm();
    started = CreateProcessA(application, q73_command, NULL, NULL, FALSE, flags,
                             (LPVOID) environment, directory, &startup, process);
    return started;
}

/* Waits for a started child, ends it if it lingers, and closes its handles. */
static DWORD q73_reap(PROCESS_INFORMATION *process)
{
    DWORD code = 0xFFFFFFFF;

    if (WaitForSingleObject(process->hProcess, Q73_WAIT_MS) != WAIT_OBJECT_0) {
        TerminateProcess(process->hProcess, 0xDEAD);
        WaitForSingleObject(process->hProcess, Q73_WAIT_MS);
    }
    GetExitCodeProcess(process->hProcess, &code);
    CloseHandle(process->hThread);
    CloseHandle(process->hProcess);
    return code;
}

/* ---- the children ---------------------------------------------------------- */

static void q73_child_kid(void)
{
    q73_share_open();
    if (q73_share != NULL) {
        q73_share->length = GetModuleFileNameA(NULL, q73_share->path, MAX_PATH);
        q73_share->done = 1;
    }
    ExitProcess(0x73);
}

/* Starts or loads by a bare name, as operation @p op says, and records what ran. */
static void q73_child_find(DWORD op)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    HMODULE module = NULL;
    DWORD answer = 0;
    BOOL started = FALSE;

    q73_share_open();
    if (q73_share == NULL) {
        ExitProcess(0xFE);
    }
    probe_zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    probe_zero(&process, sizeof(process));
    SetLastError(Q73_SENTINEL);
    if (op == 1) {
        lstrcpyA(q73_command, "Q73KID.EXE " Q73_KID);
        started = CreateProcessA(NULL, q73_command, NULL, NULL, FALSE, 0, NULL, NULL, &startup,
                                 &process);
        answer = (DWORD) started;
    } else if (op == 2) {
        answer = WinExec("Q73KID.EXE " Q73_KID, SW_HIDE);
    } else if (op == 3) {
        lstrcpyA(q73_command, "Q73KID.EXE " Q73_KID);
        started = CreateProcessA("Q73KID.EXE", q73_command, NULL, NULL, FALSE, 0, NULL, NULL,
                                 &startup, &process);
        answer = (DWORD) started;
    } else if (op == 4) {
        lstrcpyA(q73_command, "Q73KID " Q73_KID);
        started = CreateProcessA(NULL, q73_command, NULL, NULL, FALSE, 0, NULL, NULL, &startup,
                                 &process);
        answer = (DWORD) started;
    } else if (op == 5) {
        module = LoadLibraryA("Q73DLL.DLL");
        answer = (DWORD) (module != NULL);
    } else if (op == 6) {
        module = LoadLibraryA("Q73DLL");
        answer = (DWORD) (module != NULL);
    }
    q73_share->error = GetLastError();
    q73_share->answer = answer;
    if (started) {
        q73_reap(&process);
    } else if (op == 2 && answer > 31) {
        q73_share_wait();
    }
    if (module != NULL) {
        q73_share->length = GetModuleFileNameA(module, q73_share->path, MAX_PATH);
        q73_share->done = 1;
        FreeLibrary(module);
    }
    ExitProcess(0x73);
}

/* Loads the DLL named after /q73hold's directory, says so, and waits for the word to go. */
static void q73_child_hold(void)
{
    HANDLE go = CreateEventA(NULL, TRUE, FALSE, Q73_GO);
    HMODULE module = LoadLibraryA(Q73_WORK "\\HOLD\\SHR.DLL");

    q73_share_open();
    if (q73_share != NULL) {
        q73_share->answer = (DWORD) (module != NULL);
        q73_share->done = 1;
    }
    if (go != NULL) {
        WaitForSingleObject(go, Q73_WAIT_MS);
    }
    if (module != NULL) {
        FreeLibrary(module);
    }
    ExitProcess(0x73);
}

static void q73_child_linger(void)
{
    HANDLE go = CreateEventA(NULL, TRUE, FALSE, Q73_GO);

    q73_share_open();
    if (q73_share != NULL) {
        q73_share->done = 1;
    }
    if (go != NULL) {
        WaitForSingleObject(go, Q73_WAIT_MS);
    }
    ExitProcess(0x73);
}

/* ---- search: a bare name --------------------------------------------------- */

static const char *const q73_op_names[7] = {"-", "cp", "winexec", "app", "noext", "ll", "llnoext"};

/* Rounds of one finder operation until it finds nothing; the copy found each round goes. */
static void q73_rounds(DWORD op, const char *file)
{
    PROCESS_INFORMATION process;
    char finder[MAX_PATH];
    DWORD round;
    DWORD place;
    DWORD code;

    lstrcpyA(finder, q73_at(0, "FIND\\Q73FIND.EXE"));
    for (round = 1; round <= Q73_PLACES + 1; round++) {
        q73_share_clear();
        lstrcpyA(q73_text, "\"");
        lstrcatA(q73_text, finder);
        lstrcatA(q73_text, "\" " Q73_FIND " ");
        probe_format_hex(q73_text, (DWORD) lstrlenA(q73_text), op);
        if (!q73_run(finder, q73_text, 0, q73_at(1, "CWD"), q73_environment, &process)) {
            q73_answer("finder", 0);
            return;
        }
        code = q73_reap(&process);
        place = q73_share->done != 0 ? q73_which(q73_share->path, file) : Q73_PLACES;
        probe_start("found");
        probe_str("op", q73_op_names[op]);
        probe_u32("n", round);
        if (op == 2) {
            probe_u32("above31", q73_share->answer > 31);
            if (q73_share->answer <= 31) {
                probe_u32("r", q73_share->answer);
            }
        } else {
            probe_u32("r", q73_share->answer);
        }
        q73_err_as("err", q73_share->error);
        probe_str("at", q73_share->done == 0 ? "none"
                                             : (place < Q73_PLACES ? q73_place_names[place]
                                                                   : "other"));
        probe_hex("code", code);
        probe_end();
        if (q73_share->done != 0 && place == Q73_PLACES) {
            q73_path_line("found_other", q73_share->path);
        }
        if (q73_share->done == 0 || place == Q73_PLACES) {
            return;
        }
        q73_remove(q73_in_place(2, place, file));
    }
}

static void q73_search(void)
{
    DWORD op;

    probe_phase("search");
    CreateDirectoryA(q73_at(0, "FIND"), NULL);
    CreateDirectoryA(q73_at(0, "CWD"), NULL);
    CreateDirectoryA(q73_at(0, "PATH"), NULL);
    probe_start("finder");
    probe_u32("ok", CopyFileA(q73_self, q73_at(0, "FIND\\Q73FIND.EXE"), FALSE));
    probe_end();
    for (op = 1; op <= 4; op++) {
        q73_place_all(q73_self, "Q73KID.EXE");
        q73_rounds(op, "Q73KID.EXE");
        q73_remove_all("Q73KID.EXE");
    }
    lstrcpyA(q73_paths[0], q73_bin);
    lstrcatA(q73_paths[0], "\\Q73DLL.DLL");
    lstrcpyA(q73_short, q73_paths[0]);
    for (op = 5; op <= 6; op++) {
        q73_place_all(q73_short, "Q73DLL.DLL");
        q73_rounds(op, "Q73DLL.DLL");
        q73_remove_all("Q73DLL.DLL");
    }
    q73_clean_places();
}

/* An imported DLL: Q73IMP started from @\IMP, a copy of Q73DLL taken away each round. */
static void q73_implicit(void)
{
    PROCESS_INFORMATION process;
    char program[MAX_PATH];
    char dll[MAX_PATH];
    DWORD round;
    DWORD place;
    DWORD code;
    BOOL copied;

    probe_phase("implicit");
    CreateDirectoryA(q73_at(0, "IMP"), NULL);
    lstrcpyA(program, q73_bin);
    lstrcatA(program, "\\Q73IMP.EXE");
    copied = CopyFileA(program, q73_at(0, "IMP\\Q73IMP.EXE"), FALSE);
    lstrcpyA(program, q73_at(0, "IMP\\Q73IMP.EXE"));
    probe_start("copy");
    probe_str("f", "imp");
    probe_u32("ok", copied);
    probe_end();
    if (!copied) {
        return;
    }
    lstrcpyA(dll, q73_bin);
    lstrcatA(dll, "\\Q73DLL.DLL");
    /* The program's own directory is @\IMP for this phase, not @\FIND. */
    lstrcpyA(q73_places[0], q73_at(0, "IMP"));
    q73_place_all(dll, "Q73DLL.DLL");
    for (round = 1; round <= Q73_PLACES; round++) {
        q73_share_clear();
        lstrcpyA(q73_text, "\"");
        lstrcatA(q73_text, program);
        lstrcatA(q73_text, "\"");
        if (!q73_run(program, q73_text, 0, q73_at(1, "CWD"), q73_environment, &process)) {
            q73_answer("imp", 0);
            break;
        }
        code = q73_reap(&process);
        place = q73_share->done != 0 ? q73_which(q73_share->path, "Q73DLL.DLL") : Q73_PLACES;
        probe_start("imported");
        probe_u32("n", round);
        probe_str("at", q73_share->done == 0 ? "none"
                                             : (place < Q73_PLACES ? q73_place_names[place]
                                                                   : "other"));
        probe_hex("code", code);
        probe_end();
        if (q73_share->done != 0 && place == Q73_PLACES) {
            q73_path_line("imported_other", q73_share->path);
        }
        /* The last copy stays: a program with none is Q63RISK's, with its box. */
        if (q73_share->done == 0 || place == Q73_PLACES || round == Q73_PLACES) {
            break;
        }
        q73_remove(q73_in_place(2, place, "Q73DLL.DLL"));
    }
    q73_remove_all("Q73DLL.DLL");
    lstrcpyA(q73_places[0], q73_at(0, "FIND"));
    q73_clean_places();
}

/* ---- names ------------------------------------------------------------------ */

/* GetModuleHandleA by @p name, against @p module. */
static const char *q73_handle_of(const char *name, HMODULE module)
{
    HMODULE found = GetModuleHandleA(name);

    if (found == NULL) {
        return "null";
    }
    return found == module ? "same" : "other";
}

static void q73_name_program(const char *label, const char *application, const char *command)
{
    PROCESS_INFORMATION process;
    BOOL started;
    DWORD error;

    q73_share_clear();
    started = q73_run(application, command, 0, NULL, NULL, &process);
    error = GetLastError();
    if (started) {
        q73_reap(&process);
    }
    probe_start("name");
    probe_str("c", label);
    probe_u32("r", started);
    q73_err_as("err", error);
    probe_u32("done", q73_share->done);
    probe_end();
    if (q73_share->done != 0) {
        q73_path_line(label, q73_share->path);
    }
}

static void q73_name_dll(const char *label, const char *name)
{
    HMODULE module;
    DWORD error;
    DWORD length = 0;
    char path[MAX_PATH];
    const char *by_name;
    const char *by_bare;
    const char *by_dll;
    const char *by_lower;

    path[0] = '\0';
    q73_arm();
    module = LoadLibraryA(name);
    error = GetLastError();
    if (module != NULL) {
        length = GetModuleFileNameA(module, path, MAX_PATH);
    }
    by_name = q73_handle_of(name, module);
    by_bare = q73_handle_of("Q73DLL", module);
    by_dll = q73_handle_of("Q73DLL.DLL", module);
    by_lower = q73_handle_of("q73dll.dll", module);
    probe_start("dllname");
    probe_str("c", label);
    probe_u32("r", module != NULL);
    q73_err_as("err", error);
    probe_u32("len", length);
    probe_str("h_given", by_name);
    probe_str("h_bare", by_bare);
    probe_str("h_dll", by_dll);
    probe_str("h_low", by_lower);
    probe_end();
    if (module != NULL) {
        q73_path_line(label, path);
        FreeLibrary(module);
    }
}

static void q73_names(void)
{
    char long_dir[MAX_PATH];
    DWORD got;

    probe_phase("names");
    lstrcpyA(long_dir, q73_at(0, "Long Directory Name"));
    CreateDirectoryA(long_dir, NULL);
    CreateDirectoryA(q73_at(0, "SUB"), NULL);
    CopyFileA(q73_self, q73_at(0, "KID.EXE"), FALSE);
    CopyFileA(q73_self, q73_at(0, "Long Directory Name\\KID.EXE"), FALSE);
    lstrcpyA(q73_paths[3], q73_bin);
    lstrcatA(q73_paths[3], "\\Q73DLL.DLL");
    CopyFileA(q73_paths[3], q73_at(0, "Q73DLL.DLL"), FALSE);
    CopyFileA(q73_paths[3], q73_at(1, "Long Directory Name\\Q73DLL.DLL"), FALSE);
    q73_short[0] = '\0';
    got = GetShortPathNameA(long_dir, q73_short, MAX_PATH);
    probe_start("alias");
    probe_u32("r", got != 0 && got < MAX_PATH);
    probe_end();
    if (got == 0 || got >= MAX_PATH) {
        lstrcpyA(q73_short, long_dir);
    }

    q73_name_program("p_lower", NULL, "c:\\w95t\\tmp\\q73\\kid.exe " Q73_KID);
    lstrcpyA(q73_paths[2], q73_short);
    lstrcatA(q73_paths[2], "\\KID.EXE " Q73_KID);
    q73_name_program("p_alias", NULL, q73_paths[2]);
    q73_name_program("p_relative", NULL, "TMP\\Q73\\KID.EXE " Q73_KID);
    q73_name_program("p_dots", NULL, Q73_WORK "\\.\\SUB\\..\\KID.EXE " Q73_KID);
    q73_name_program("p_quoted", NULL,
                     "\"" Q73_WORK "\\Long Directory Name\\KID.EXE\" " Q73_KID);
    q73_name_program("p_app_lower", "c:\\w95t\\tmp\\q73\\kid.exe", "kid " Q73_KID);

    q73_name_dll("d_lower", "c:\\w95t\\tmp\\q73\\q73dll.dll");
    lstrcpyA(q73_paths[2], q73_short);
    lstrcatA(q73_paths[2], "\\Q73DLL.DLL");
    q73_name_dll("d_alias", q73_paths[2]);
    q73_name_dll("d_relative", "TMP\\Q73\\Q73DLL.DLL");
    q73_name_dll("d_dots", Q73_WORK "\\.\\SUB\\..\\Q73DLL.DLL");
    q73_name_dll("d_long", Q73_WORK "\\Long Directory Name\\Q73DLL.DLL");
}

/* ---- again: one DLL from two directories ------------------------------------ */

/* Which of @\A, @\B and this program's directory a module was loaded from. */
static const char *q73_dll_place(HMODULE module)
{
    char path[MAX_PATH];
    char bin[MAX_PATH];

    if (module == NULL) {
        return "null";
    }
    path[0] = '\0';
    GetModuleFileNameA(module, path, MAX_PATH);
    if (lstrcmpiA(path, q73_at(3, "A\\Q73DLL.DLL")) == 0) {
        return "a";
    }
    if (lstrcmpiA(path, q73_at(3, "B\\Q73DLL.DLL")) == 0) {
        return "b";
    }
    lstrcpyA(bin, q73_bin);
    lstrcatA(bin, "\\Q73DLL.DLL");
    if (lstrcmpiA(path, bin) == 0) {
        return "bin";
    }
    return "other";
}

static void q73_again_line(const char *step, HMODULE module, HMODULE first, DWORD error)
{
    const char *held = q73_handle_of("Q73DLL", first);

    probe_start("again");
    probe_str("s", step);
    probe_u32("r", module != NULL);
    probe_str("same", module == NULL ? "-" : (module == first ? "first" : "new"));
    q73_err_as("err", error);
    probe_str("from", q73_dll_place(module));
    probe_str("held", held);
    probe_end();
}

static void q73_again(void)
{
    HMODULE first;
    HMODULE second;
    HMODULE bare;
    DWORD error;
    BOOL freed;

    probe_phase("again");
    CreateDirectoryA(q73_at(0, "A"), NULL);
    CreateDirectoryA(q73_at(0, "B"), NULL);
    lstrcpyA(q73_paths[3], q73_bin);
    lstrcatA(q73_paths[3], "\\Q73DLL.DLL");
    CopyFileA(q73_paths[3], q73_at(0, "A\\Q73DLL.DLL"), FALSE);
    CopyFileA(q73_paths[3], q73_at(1, "B\\Q73DLL.DLL"), FALSE);

    q73_arm();
    first = LoadLibraryA(q73_at(0, "A\\Q73DLL.DLL"));
    error = GetLastError();
    q73_again_line("load_a", first, first, error);
    q73_arm();
    second = LoadLibraryA(q73_at(0, "B\\Q73DLL.DLL"));
    error = GetLastError();
    q73_again_line("load_b", second, first, error);
    q73_arm();
    bare = LoadLibraryA("Q73DLL.DLL");
    error = GetLastError();
    q73_again_line("load_bare", bare, first, error);

    q73_arm();
    freed = bare != NULL ? FreeLibrary(bare) : FALSE;
    error = GetLastError();
    q73_again_line(freed ? "free_bare" : "free_bare_no", first, first, error);
    q73_arm();
    freed = second != NULL ? FreeLibrary(second) : FALSE;
    error = GetLastError();
    q73_again_line(freed ? "free_b" : "free_b_no", first, first, error);
    q73_arm();
    freed = first != NULL ? FreeLibrary(first) : FALSE;
    error = GetLastError();
    probe_start("again");
    probe_str("s", freed ? "free_a" : "free_a_no");
    q73_err_as("err", error);
    probe_str("held", GetModuleHandleA("Q73DLL") != NULL ? "set" : "null");
    probe_end();
}

/* ---- use: which files a program and a DLL hold -------------------------------- */

static void q73_try_file(const char *what, const char *path)
{
    HANDLE file;
    DWORD error;
    BOOL done;

    q73_arm();
    done = DeleteFileA(path);
    error = GetLastError();
    probe_start("use");
    probe_str("c", what);
    probe_str("op", "delete");
    probe_u32("r", done);
    q73_err_as("err", error);
    probe_end();
    if (done) {
        return;
    }
    q73_arm();
    file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    probe_start("use");
    probe_str("c", what);
    probe_str("op", "open_w");
    probe_u32("r", file != INVALID_HANDLE_VALUE);
    q73_err_as("err", error);
    probe_end();
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
}

static void q73_use(void)
{
    PROCESS_INFORMATION process;
    PROCESS_INFORMATION holder;
    HANDLE go;
    HMODULE first;
    HMODULE again;
    BOOL started;
    DWORD error;
    DWORD resumed;
    HANDLE file;

    probe_phase("use");
    go = CreateEventA(NULL, TRUE, FALSE, Q73_GO);
    lstrcpyA(q73_paths[3], q73_bin);
    lstrcatA(q73_paths[3], "\\Q73DLL.DLL");

    /* A program started suspended, before it has run an instruction. */
    CopyFileA(q73_self, q73_at(0, "SUSP.EXE"), FALSE);
    lstrcpyA(q73_text, q73_at(0, "SUSP.EXE"));
    lstrcatA(q73_text, " " Q73_LINGER);
    started = q73_run(q73_at(0, "SUSP.EXE"), q73_text, CREATE_SUSPENDED, NULL, NULL, &process);
    error = GetLastError();
    probe_start("susp");
    probe_u32("r", started);
    q73_err_as("err", error);
    probe_end();
    if (started) {
        q73_try_file("suspended", q73_at(0, "SUSP.EXE"));
        q73_arm();
        resumed = ResumeThread(process.hThread);
        error = GetLastError();
        q73_answer("resume", (long) resumed);
        SetEvent(go);
        WaitForSingleObject(process.hProcess, Q73_WAIT_MS);
        /* Ended, its handles still open. */
        q73_try_file("ended_open", q73_at(0, "SUSP.EXE"));
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        q73_try_file("ended_closed", q73_at(0, "SUSP.EXE"));
        ResetEvent(go);
    }
    q73_remove(q73_at(0, "SUSP.EXE"));

    /* A DLL loaded twice and freed once. */
    CopyFileA(q73_paths[3], q73_at(0, "TWICE.DLL"), FALSE);
    first = LoadLibraryA(q73_at(0, "TWICE.DLL"));
    again = LoadLibraryA(q73_at(0, "TWICE.DLL"));
    probe_start("twice");
    probe_u32("r1", first != NULL);
    probe_u32("r2", again != NULL);
    probe_u32("same", first == again);
    probe_end();
    if (again != NULL) {
        FreeLibrary(again);
    }
    q73_try_file("dll_once_freed", q73_at(0, "TWICE.DLL"));
    if (first != NULL) {
        FreeLibrary(first);
    }
    q73_try_file("dll_freed", q73_at(0, "TWICE.DLL"));
    q73_remove(q73_at(0, "TWICE.DLL"));

    /* A DLL this process and a child both hold. */
    CreateDirectoryA(q73_at(0, "HOLD"), NULL);
    CopyFileA(q73_paths[3], q73_at(0, "HOLD\\SHR.DLL"), FALSE);
    first = LoadLibraryA(q73_at(0, "HOLD\\SHR.DLL"));
    q73_share_clear();
    lstrcpyA(q73_text, "\"");
    lstrcatA(q73_text, q73_self);
    lstrcatA(q73_text, "\" " Q73_HOLD);
    started = q73_run(q73_self, q73_text, 0, NULL, NULL, &holder);
    q73_share_wait();
    probe_start("hold");
    probe_u32("mine", first != NULL);
    probe_u32("r", started);
    probe_u32("child", q73_share->answer);
    probe_end();
    if (first != NULL) {
        FreeLibrary(first);
    }
    q73_try_file("dll_child_holds", q73_at(0, "HOLD\\SHR.DLL"));
    SetEvent(go);
    if (started) {
        q73_reap(&holder);
    }
    q73_try_file("dll_child_ended", q73_at(0, "HOLD\\SHR.DLL"));
    ResetEvent(go);
    q73_remove(q73_at(0, "HOLD\\SHR.DLL"));

    /* A running program made read-only, then opened to write. */
    CopyFileA(q73_self, q73_at(0, "RO.EXE"), FALSE);
    q73_share_clear();
    lstrcpyA(q73_text, q73_at(0, "RO.EXE"));
    lstrcatA(q73_text, " " Q73_LINGER);
    started = q73_run(q73_at(0, "RO.EXE"), q73_text, 0, NULL, NULL, &process);
    error = GetLastError();
    q73_share_wait();
    probe_start("ro");
    probe_u32("r", started);
    q73_err_as("err", error);
    probe_end();
    if (started) {
        q73_arm();
        q73_answer("ro_set",
                   (long) SetFileAttributesA(q73_at(0, "RO.EXE"), FILE_ATTRIBUTE_READONLY));
        q73_arm();
        file = CreateFileA(q73_at(0, "RO.EXE"), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        q73_answer("ro_open_w", (long) (file != INVALID_HANDLE_VALUE));
        if (file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
        }
        SetFileAttributesA(q73_at(0, "RO.EXE"), FILE_ATTRIBUTE_NORMAL);
        SetEvent(go);
        q73_reap(&process);
    }
    q73_remove(q73_at(0, "RO.EXE"));
    if (go != NULL) {
        CloseHandle(go);
    }
}

/* ---- the entry -------------------------------------------------------------- */

void w95t_entry(void)
{
    DWORD got;
    BOOL made;
    DWORD error;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    if (probe_has_argument(Q73_KID)) {
        q73_child_kid();
    }
    if (probe_has_argument(Q73_FIND)) {
        q73_child_find(probe_argument_hex(Q73_FIND));
    }
    if (probe_has_argument(Q73_HOLD)) {
        q73_child_hold();
    }
    if (probe_has_argument(Q73_LINGER)) {
        q73_child_linger();
    }
    probe_begin(probe_has_argument(Q73_NAMES) ? Q73_NAMES_ID : Q73_ID);
    q73_share_open();
    probe_check(q73_share != NULL, "shared block");
    q73_self[0] = '\0';
    GetModuleFileNameA(NULL, q73_self, MAX_PATH);
    q73_directory_of(q73_bin, q73_self);
    probe_start("self");
    probe_u32("len", (DWORD) lstrlenA(q73_self));
    probe_u32("bin", lstrcmpiA(q73_bin, "C:\\W95T\\OUT\\BIN") == 0);
    probe_end();

    lstrcpyA(q73_places[0], q73_at(0, "FIND"));
    lstrcpyA(q73_places[1], q73_at(0, "CWD"));
    got = GetSystemDirectoryA(q73_places[2], MAX_PATH);
    if (got == 0 || got >= MAX_PATH) {
        q73_places[2][0] = '\0';
    }
    got = GetWindowsDirectoryA(q73_places[3], MAX_PATH);
    if (got == 0 || got >= MAX_PATH) {
        q73_places[3][0] = '\0';
    }
    lstrcpyA(q73_places[4], q73_at(0, "PATH"));
    q73_clean_places();

    CreateDirectoryA(Q73_TMP, NULL);
    q73_wipe(Q73_WORK, 0);
    q73_arm();
    made = CreateDirectoryA(Q73_WORK, NULL);
    error = GetLastError();
    probe_start("work");
    probe_u32("made", made != 0);
    q73_err_as("err", error);
    probe_end();
    probe_check(made, "work directory");
    if (made && q73_share != NULL) {
        if (probe_has_argument(Q73_NAMES)) {
            q73_names();
            q73_again();
            q73_use();
        } else {
            q73_search();
            q73_implicit();
        }
        probe_phase("cleanup");
        q73_clean_places();
        q73_wipe(Q73_WORK, 0);
        probe_start("cleanup");
        probe_u32("gone", GetFileAttributesA(Q73_WORK) == 0xFFFFFFFF);
        probe_end();
        RemoveDirectoryA(Q73_TMP);
    }
    probe_finish();
}
