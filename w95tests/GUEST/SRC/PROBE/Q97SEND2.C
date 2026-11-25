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
 * Sends, DDE, loading and ShellExecuteA III: what Q91SEND, Q93DDE and
 * Q90LOAD2 left open (run 9's answers 9-11, B6). A windowed program; six
 * entries share it, each with its own trace:
 *
 *   Q97SEND2 (/send2): another process's windows, made by a server child
 *     (/q97kid 0100), sent to by children of their own (/q97kid 02nn), since
 *     run 9's Q91SEND died inside its own send to another process: WM_COPYDATA
 *     of 0 bytes to 1 MiB, then with no structure, with NULL data and with
 *     data on a page that is only reserved, each of those four from a child
 *     of its own; WM_GETTEXT, WM_SETTEXT, LB_GETTEXT and CB_GETLBTEXT of 500
 *     and 1000 characters (255 to 400 are in REF); LB_ADDSTRING,
 *     LB_INSERTSTRING, LB_FINDSTRING(EXACT), CB_ADDSTRING and
 *     CB_FINDSTRINGEXACT with strings in memory only the sender has;
 *     EM_REPLACESEL from a child of its own, with a string both processes
 *     hold and one only the sender has. The server reads its own windows back
 *     when asked by a message that carries no pointer;
 *   Q97THUMB (/thumb): WM_SETREDRAW(FALSE) and TRUE on a shown list box (its
 *     style, its update region, its pixels after its parent repaints); a
 *     scroll thumb held by mouse_event, on a window's bar and on a scroll bar
 *     control, twice each, while another thread posts, sends a notice and
 *     sends: answered inside the bar's loop, after it, or not at all;
 *   Q97DDE2 (/dde2): PackDDElParam, UnpackDDElParam and FreeDDElParam with
 *     real GMEM_DDESHARE blocks and atoms; the DDEML client's REQUEST, POKE,
 *     ADVSTART (with the advise data it brings) and ADVSTOP, synchronous and
 *     with TIMEOUT_ASYNC, and an EXECUTE with TIMEOUT_ASYNC, against a
 *     raw-DDE server on a thread of this program: what the server is posted,
 *     what the client answers, the callback's notices; DdeInitializeA again
 *     on the same instance with CBF_SKIP_DISCONNECTS, back, with another
 *     callback, as a server, and with an id that never was one. It runs
 *     before any hung window exists: a DDE INITIATE goes to every window;
 *   Q97LOAD3 (/load3): LOAD_WITH_ALTERED_SEARCH_PATH for a dependency only
 *     beside the DLL, one also beside this program, and a LoadLibraryA from
 *     DllMain; then, each in a child of its own (/q97job N), since a DllMain
 *     that runs on imports never bound faults: DONT_RESOLVE_DLL_REFERENCES
 *     (DllMain, the import table, a later LoadLibraryA, FreeLibrary), unknown
 *     bits and a file handle. The DLLs are copies of Q90LOAD2's, two of them
 *     rewritten to import another; and a view of a file written by a child
 *     (/q97map N) that then faults for real, by DebugBreak and by a write to a
 *     page that is only reserved, beside one that calls ExitProcess;
 *   Q97HUNG (/hung), last of all: SendMessageTimeoutA with SMTO_ABORTIFHUNG,
 *     timed, to children (/q97kid 03nn) that stop looking at their queues: a
 *     hidden window (Q91SEND's case), one on the screen, one in front with a
 *     key and a posted message waiting, and one sent a single long send;
 *   Q97SHEX (/shex), last of all: ShellExecuteA's longest parameters for
 *     three program paths of different lengths (this program, a copy in the
 *     root of C: and one nine folders down), each call made by a child
 *     (/q97try N) and reported by the program it started (/q97len), so that a
 *     limit of 489 bytes of parameters can be told from one of a 518-character
 *     line.
 *
 * Every DDE call is taken with GetProcAddress (the 1994 headers declare them
 * without dllimport; this project's kernel lacks DdeGetData). A child never
 * writes a line: it answers through the shared block Q97SHARE (Q90's DLLs
 * through Q90SHARE) and its exit code, and ends itself. Only the first thread
 * writes lines; the others leave what they saw in variables it prints. The
 * work folders are removed in every outcome, and the copy in the root of C: too.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include <dde.h>
#include <ddeml.h>

#define Q97_SEND_ID "Q97SEND2"
#define Q97_THUMB_ID "Q97THUMB"
#define Q97_DDE_ID "Q97DDE2"
#define Q97_LOAD_ID "Q97LOAD3"
#define Q97_HUNG_ID "Q97HUNG"
#define Q97_SHEX_ID "Q97SHEX"

/* The children's words; none holds a mode's word, which is matched as a substring. */
#define Q97_KID "/q97kid"
#define Q97_LEN "/q97len"
#define Q97_TRY "/q97try"
#define Q97_MAPKID "/q97map"
#define Q97_JOB "/q97job"

#define Q97_SHARE_NAME "Q97SHARE"
#define Q97_SHARE_SIZE 8192
#define Q90_SHARE_NAME "Q90SHARE"
#define Q97_DEPTH "Q97DEPTH"
#define Q97_ROLE "Q97ROLE"
#define Q97_CODE 0x97000000UL
/* The last error a call leaves alone, and a value a call writes over. */
#define Q97_SENTINEL 0x9797UL
#define Q97_KEPT 0x97979797UL
#define Q97_LATE_MS 30000
#define Q97_WAIT_MS 8000
#define Q97_TEXT_CAP 4096
#define Q97_BIG 0x100000UL
#define Q97_PAGE 4096
#define Q97_PRIVATE_AT 0x31000000UL
#define Q97_TIMER 0x97
#define Q97_SERVER_LIFE_MS 25000
#define Q97_HUNG_MS 13500
#define Q97_LINE_CAP 640

#define Q97_TMP "C:\\W95T\\TMP"
#define Q97_LOAD_WORK "C:\\W95T\\TMP\\Q97L"
#define Q97_SHEX_WORK "C:\\W95T\\TMP\\Q97S"
#define Q97_ROOT_COPY "C:\\Q97S.EXE"
#define Q97_DEEP "\\ABCDEFGH"
#define Q97_DEEP_LEVELS 9

/* /q97kid's value: the role in the high byte, a phase or a kind in the low one. */
#define Q97_ROLE_SERVER 0x0100UL
#define Q97_ROLE_SENDER 0x0200UL
#define Q97_ROLE_HUNG 0x0300UL

#define Q97_SEND_COPIES 0x01
#define Q97_SEND_TEXTS 0x03
#define Q97_SEND_ADDR 0x04
#define Q97_SEND_REPL_SAME 0x05
#define Q97_SEND_REPL_OWN 0x06
/* 0x10 to 0x13: one of the four WM_COPYDATA cases that may end their sender. */
#define Q97_SEND_ODD 0x10

#define Q97_REPORT (WM_USER + 0x97)
#define Q97_PING (WM_USER + 0x98)
#define Q97_POSTED (WM_USER + 0x99)
#define Q97_NOTE (WM_USER + 0x9A)
#define Q97_END_TALK (WM_USER + 0x9B)

/* The 1994 headers predate it. */
#ifndef WM_CAPTURECHANGED
#define WM_CAPTURECHANGED 0x0215
#endif

#define Q97_SERVER_CLASS "W95T_Q97S"
#define Q97_REDRAW_CLASS "W95T_Q97R"
#define Q97_THUMB_CLASS "W95T_Q97T"
#define Q97_HUNG_CLASS "W95T_Q97H"
#define Q97_DDE_CLASS "W95T_Q97D"

/* SetScrollInfo's structure; VC2's headers predate it, its USER32.LIB does not. */
#define Q97_SIF_RANGE 0x0001
#define Q97_SIF_PAGE 0x0002
#define Q97_SIF_POS 0x0004

typedef struct Q97ScrollInfo
{
    UINT cbSize;
    UINT fMask;
    int nMin;
    int nMax;
    UINT nPage;
    int nPos;
    int nTrackPos;
} Q97ScrollInfo;

__declspec(dllimport) int WINAPI SetScrollInfo(HWND window, int bar, const Q97ScrollInfo *info,
                                               BOOL redraw);

/*
 * The DDEML and DDE packing calls, taken by name: DDEML.H and DDE.H declare
 * them without dllimport, and this project's kernel lacks DdeGetData.
 */
typedef UINT(WINAPI *Q97DdeInitialize)(LPDWORD instance, PFNCALLBACK callback, DWORD flags,
                                       DWORD reserved);
typedef HSZ(WINAPI *Q97DdeCreateStringHandle)(DWORD instance, LPCSTR text, int code_page);
typedef BOOL(WINAPI *Q97DdeFreeStringHandle)(DWORD instance, HSZ string);
typedef HCONV(WINAPI *Q97DdeConnect)(DWORD instance, HSZ service, HSZ topic, PCONVCONTEXT context);
typedef HDDEDATA(WINAPI *Q97DdeClientTransaction)(LPBYTE data, DWORD size, HCONV conversation,
                                                  HSZ item, UINT format, UINT type, DWORD timeout,
                                                  LPDWORD result);
typedef BOOL(WINAPI *Q97DdeFreeDataHandle)(HDDEDATA data);
typedef UINT(WINAPI *Q97DdeGetLastError)(DWORD instance);
typedef BOOL(WINAPI *Q97DdeUninitialize)(DWORD instance);
typedef DWORD(WINAPI *Q97DdeGetData)(HDDEDATA data, LPBYTE target, DWORD size, DWORD offset);
typedef LONG(WINAPI *Q97PackDDElParam)(UINT message, UINT low, UINT high);
typedef BOOL(WINAPI *Q97UnpackDDElParam)(UINT message, LONG packed, PUINT low, PUINT high);
typedef BOOL(WINAPI *Q97FreeDDElParam)(UINT message, LONG packed);

typedef struct Q97Ddeml
{
    Q97DdeInitialize initialize;
    Q97DdeCreateStringHandle create;
    Q97DdeFreeStringHandle free_string;
    Q97DdeConnect connect;
    Q97DdeClientTransaction transact;
    Q97DdeFreeDataHandle free_data;
    Q97DdeGetLastError last_error;
    Q97DdeUninitialize uninitialize;
    Q97DdeGetData get_data;
    Q97PackDDElParam pack;
    Q97UnpackDDElParam unpack;
    Q97FreeDDElParam free_packed;
} Q97Ddeml;
typedef HINSTANCE(WINAPI *Q97ShellExecute)(HWND window, LPCSTR verb, LPCSTR file, LPCSTR parameters,
                                           LPCSTR directory, int show);
typedef HINSTANCE(WINAPI *Q97Export)(void);

/* ---- the shared block ---------------------------------------------------------- */

#define Q97_RESULTS 32
#define Q97_GOTS 32
#define Q97_HUNG_KIDS 4

/* One send a sender child made, and what came back into its buffer. */
typedef struct Q97Result
{
    DWORD done;
    DWORD answer;
    DWORD error;
    DWORD elapsed;
    DWORD written;
    DWORD length;
    DWORD crc;
    DWORD structure;
    DWORD pointer;
    char text[28];
} Q97Result;

/* What the server's own procedure was handed. */
typedef struct Q97Got
{
    DWORD seen;
    DWORD value;
    DWORD data;
    DWORD size;
    DWORD pointer;
    DWORD readable;
    DWORD writable;
    DWORD bad;
    DWORD first_bad;
    DWORD insend;
    DWORD length;
    DWORD crc;
} Q97Got;

/* A hung child: its window, when it stopped looking, what came once it looked again. */
typedef struct Q97HungKid
{
    DWORD window;
    DWORD ready;
    DWORD t0;
    DWORD visible;
    DWORD late;
    DWORD first;
    DWORD posts;
} Q97HungKid;

#define Q97_STEPS 4

/* One step of a load job a child made: what the call answered and what the DLLs logged. */
typedef struct Q97Step
{
    DWORD done;
    DWORD kind;
    DWORD answer;
    DWORD error;
    DWORD held;
    DWORD exported;
    DWORD attaches;
    DWORD detaches;
    char attach[16];
    char detach[16];
    char iat[8];
    char dep[28];
} Q97Step;

typedef struct Q97Share
{
    DWORD top;
    DWORD edit;
    DWORD list;
    DWORD combo;
    DWORD edit2;
    DWORD server_ready;
    DWORD server_private;
    DWORD stage;
    DWORD expect;
    DWORD private_base;
    DWORD private_made;
    Q97Result results[Q97_RESULTS];
    Q97Got gots[Q97_GOTS];
    DWORD report_done;
    DWORD top_length;
    DWORD top_crc;
    DWORD edit_length;
    DWORD edit_crc;
    DWORD list_count;
    DWORD combo_count;
    DWORD private_readable;
    char edit2_text[28];
    char list_first[28];
    char list_last[28];
    char combo_last[28];
    Q97HungKid hung[Q97_HUNG_KIDS];
    Q97Step steps[Q97_STEPS];
    DWORD map_ready;
    DWORD try_done;
    DWORD try_answer;
    DWORD try_error;
    DWORD report_ran;
    DWORD report_seq;
    DWORD report_part;
    DWORD report_sum;
    DWORD report_length;
    char report_tail[12];
} Q97Share;

/* Q90LOAD2.C's block, word for word: Q90's DLLs log their attaches and detaches into it. */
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
    BYTE order[64];
    char tail[16];
    char path[MAX_PATH];
    char directory[MAX_PATH];
    char command[600];
} Q90Share;

typedef struct Q97Mode
{
    const char *word;
    const char *id;
    void (*run)(void);
} Q97Mode;

static HINSTANCE q97_instance;
static DWORD q97_started;
static Q97Share *q97_share;
static Q90Share *q90_share;
static Q97Ddeml q97_ddeml;
static char q97_self[MAX_PATH];
static char q97_bin[MAX_PATH];
static const char *q97_work = Q97_LOAD_WORK;
static char q97_paths[4][MAX_PATH];
static char q97_subst_text[MAX_PATH + 8];
static char q97_text[Q97_TEXT_CAP];
static char q97_buffer[Q97_TEXT_CAP];
static char q97_line[Q97_LINE_CAP];
static char q97_field[4];

/* ---- helpers --------------------------------------------------------------- */

static void q97_arm(void)
{
    SetLastError(Q97_SENTINEL);
}

static void q97_err(const char *key, DWORD error)
{
    if (error == Q97_SENTINEL) {
        probe_str(key, "kept");
    } else {
        probe_u32(key, error);
    }
}

static void q97_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static int q97_late(const char *what)
{
    if (GetTickCount() - q97_started < Q97_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

/* Half-seconds, rounded: a 1000 ms timeout reads 2 on any clock grid. */
static DWORD q97_bucket(DWORD ms)
{
    return (ms + 250) / 500;
}

static void q97_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(20);
    }
}

static void q97_register(const char *name, WNDPROC proc)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = q97_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static DWORD q97_crc(const char *data, DWORD size)
{
    return probe_crc32(0, data, size);
}

static const char *q97_hex2(BYTE value)
{
    static const char table[] = "0123456789ABCDEF";

    q97_field[0] = table[value >> 4];
    q97_field[1] = table[value & 0xF];
    q97_field[2] = '\0';
    return q97_field;
}

static char q97_upper(char value)
{
    return value >= 'a' && value <= 'z' ? (char) (value - 'a' + 'A') : value;
}

/* How many characters of @p text spell @p prefix, in any case; 0 if not all. */
static DWORD q97_starts(const char *text, const char *prefix)
{
    DWORD index = 0;

    if (prefix == NULL || prefix[0] == '\0') {
        return 0;
    }
    while (prefix[index] != '\0') {
        if (q97_upper(text[index]) != q97_upper(prefix[index])) {
            return 0;
        }
        index++;
    }
    return index;
}

/* @p from with the work folder written "@" and this program's folder "$". */
static const char *q97_subst(const char *from)
{
    DWORD used = 0;
    DWORD index = 0;
    DWORD matched;

    while (from[index] != '\0' && used + 1 < sizeof(q97_subst_text)) {
        matched = q97_starts(from + index, q97_work);
        if (matched != 0) {
            q97_subst_text[used++] = '@';
            index += matched;
            continue;
        }
        matched = q97_starts(from + index, q97_bin);
        if (matched != 0) {
            q97_subst_text[used++] = '$';
            index += matched;
            continue;
        }
        q97_subst_text[used++] = from[index++];
    }
    q97_subst_text[used] = '\0';
    return q97_subst_text;
}

static const char *q97_at(DWORD slot, const char *name)
{
    lstrcpyA(q97_paths[slot], q97_work);
    lstrcatA(q97_paths[slot], "\\");
    lstrcatA(q97_paths[slot], name);
    return q97_paths[slot];
}

static const char *q97_in_bin(DWORD slot, const char *name)
{
    lstrcpyA(q97_paths[slot], q97_bin);
    lstrcatA(q97_paths[slot], "\\");
    lstrcatA(q97_paths[slot], name);
    return q97_paths[slot];
}

static void q97_remove(const char *path)
{
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(path);
}

/* Empties and removes a folder, eleven levels down at most. */
static void q97_wipe(const char *directory, DWORD depth)
{
    char pattern[MAX_PATH];
    char child[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE find;

    if (depth > 11 || lstrlenA(directory) + 5 >= MAX_PATH) {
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
                q97_wipe(child, depth + 1);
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

/* The work folder made empty; whether it was made, on its own line. */
static int q97_work_make(void)
{
    BOOL made;
    DWORD error;

    CreateDirectoryA(Q97_TMP, NULL);
    q97_wipe(q97_work, 0);
    q97_arm();
    made = CreateDirectoryA(q97_work, NULL);
    error = GetLastError();
    probe_start("work");
    probe_u32("made", made != 0);
    q97_err("err", error);
    probe_end();
    probe_check(made, "work folder");
    return made != 0;
}

static void q97_work_clean(void)
{
    q97_wipe(q97_work, 0);
    probe_start("cleanup");
    probe_u32("gone", GetFileAttributesA(q97_work) == 0xFFFFFFFF);
    probe_end();
    RemoveDirectoryA(Q97_TMP);
}

static void q97_share_open(void)
{
    HANDLE mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0,
                                        Q97_SHARE_SIZE, Q97_SHARE_NAME);

    if (mapping != NULL) {
        q97_share = (Q97Share *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
}

/* Polls a flag a child sets in the shared block, up to @p ms. */
static int q97_flag_wait(volatile DWORD *flag, DWORD ms)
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

/* This program again with @p word and @p value; its process handle, NULL if it never ran. */
static HANDLE q97_kid_start(const char *word, DWORD value)
{
    PROCESS_INFORMATION process;
    char arguments[32];
    DWORD length;

    lstrcpyA(arguments, word);
    lstrcatA(arguments, " ");
    length = (DWORD) lstrlenA(arguments);
    probe_format_hex(arguments, length, value);
    if (!probe_spawn_self(arguments, &process)) {
        return NULL;
    }
    CloseHandle(process.hThread);
    return process.hProcess;
}

/* Waits for a child, looking at this thread's queue; ends it past @p ms. Its exit code. */
static DWORD q97_kid_end(HANDLE process, DWORD ms)
{
    DWORD code = 0;
    DWORD start = GetTickCount();

    if (process == NULL) {
        return 0;
    }
    while (WaitForSingleObject(process, 50) != WAIT_OBJECT_0) {
        q97_pump(0);
        if (GetTickCount() - start >= ms) {
            TerminateProcess(process, 0xDEAD);
            WaitForSingleObject(process, 3000);
            break;
        }
    }
    GetExitCodeProcess(process, &code);
    CloseHandle(process);
    return code;
}

static int q97_alive(HANDLE process)
{
    return process != NULL && WaitForSingleObject(process, 0) != WAIT_OBJECT_0;
}

/* ---- texts ------------------------------------------------------------------- */

#define Q97_T_NONE 0
#define Q97_T_TOP 1
#define Q97_T_EDIT 2
#define Q97_T_ITEM5 3
#define Q97_T_ITEM10 4
#define Q97_T_COMBO5 5
#define Q97_T_COMBO10 6
#define Q97_T_SET5 7
#define Q97_T_SET10 8
#define Q97_T_ESET 9
#define Q97_T_COUNT 10

/* Each text's head above its length, in the order of the ids, which clang-format would scatter. */
/* clang-format off */
static const char *const q97_heads[Q97_T_COUNT] = {
    "",            "Q97 top ",     "Q97 edit ", "Q97 item5 ", "Q97 item10 ",
    "Q97 combo5 ", "Q97 combo10 ", "Q97 set5 ", "Q97 set10 ", "Q97 eset "};
static const DWORD q97_lengths[Q97_T_COUNT] = {
    0,             1000,           1000,        500,          1000,
    500,           1000,           500,         1000,         1000};
/* clang-format on */

/* Text @p id into q97_text: its head, then digits that say where they are. */
static const char *q97_text_of(DWORD id)
{
    const char *head = q97_heads[id < Q97_T_COUNT ? id : 0];
    DWORD length = q97_lengths[id < Q97_T_COUNT ? id : 0];
    DWORD used = (DWORD) lstrlenA(head);

    lstrcpyA(q97_text, head);
    while (used < length) {
        q97_text[used] = (char) ('0' + used % 10);
        used++;
    }
    q97_text[used] = '\0';
    return q97_text;
}

static void q97_buffer_fill(void)
{
    DWORD index;

    for (index = 0; index < sizeof(q97_buffer); index++) {
        q97_buffer[index] = (char) 0xEE;
    }
}

static DWORD q97_written(void)
{
    DWORD index;
    DWORD written = 0;

    for (index = 0; index < sizeof(q97_buffer); index++) {
        if ((BYTE) q97_buffer[index] != 0xEE) {
            written = index + 1;
        }
    }
    return written;
}

/* What came back into q97_buffer: bytes changed, the text's length, CRC and tail or head. */
static void q97_measure(Q97Result *result, int head)
{
    DWORD length = 0;
    DWORD start;
    DWORD index;

    result->written = q97_written();
    while (length < sizeof(q97_buffer) && q97_buffer[length] != '\0' &&
           (BYTE) q97_buffer[length] != 0xEE) {
        length++;
    }
    result->length = length;
    result->crc = q97_crc(q97_buffer, length);
    start = head || length <= 8 ? 0 : length - 8;
    for (index = 0; start + index < length && index < (DWORD) (head ? 24 : 8); index++) {
        result->text[index] = q97_buffer[start + index];
    }
    result->text[index] = '\0';
}

/* The bytes WM_COPYDATA carries: no period of 256, so a shifted copy shows. */
static BYTE q97_pattern(DWORD index)
{
    return (BYTE) ((index ^ (index >> 8) ^ 0x5A) & 0xFF);
}

/* ---- Q97SEND2: the server child --------------------------------------------------------- */

#define Q97_W_TOP 0
#define Q97_W_EDIT 1
#define Q97_W_LIST 2
#define Q97_W_COMBO 3
#define Q97_W_EDIT2 4

static HWND q97_server_window(DWORD which)
{
    switch (which) {
    case Q97_W_EDIT:
        return (HWND) q97_share->edit;
    case Q97_W_LIST:
        return (HWND) q97_share->list;
    case Q97_W_COMBO:
        return (HWND) q97_share->combo;
    case Q97_W_EDIT2:
        return (HWND) q97_share->edit2;
    default:
        return (HWND) q97_share->top;
    }
}

/* WM_COPYDATA as it arrived: the structure, its data, and whether the bytes are the sender's. */
static LRESULT q97_server_copy(LPARAM lparam)
{
    const COPYDATASTRUCT *copy = (const COPYDATASTRUCT *) lparam;
    DWORD slot = q97_share->expect;
    const BYTE *data;
    Q97Got *got;
    DWORD index;

    if (slot >= Q97_GOTS) {
        return 0;
    }
    got = &q97_share->gots[slot];
    got->seen++;
    got->value = (DWORD) lparam;
    got->insend = InSendMessage() != 0;
    got->first_bad = 0xFFFFFFFF;
    if (copy == NULL || IsBadReadPtr(copy, sizeof(*copy))) {
        return (LRESULT) (0x9700 + slot);
    }
    got->data = copy->dwData;
    got->size = copy->cbData;
    got->pointer = (DWORD) copy->lpData;
    data = (const BYTE *) copy->lpData;
    got->readable = data != NULL && !IsBadReadPtr(data, copy->cbData != 0 ? copy->cbData : 1);
    got->writable = got->readable && !IsBadWritePtr((LPVOID) data, 1);
    if (got->readable) {
        for (index = 0; index < copy->cbData; index++) {
            if (data[index] != q97_pattern(index)) {
                if (got->bad == 0) {
                    got->first_bad = index;
                }
                got->bad++;
            }
        }
        got->crc = q97_crc((const char *) data, copy->cbData < 16 ? copy->cbData : 16);
    }
    return (LRESULT) (0x9700 + slot);
}

static void q97_server_settext(LPARAM lparam)
{
    const char *text = (const char *) lparam;
    DWORD slot = q97_share->expect;
    Q97Got *got;

    if (slot >= Q97_GOTS) {
        return;
    }
    got = &q97_share->gots[slot];
    got->seen++;
    got->value = (DWORD) lparam;
    got->insend = InSendMessage() != 0;
    if (text == NULL || IsBadStringPtrA(text, 0x7FFF)) {
        got->length = 0xFFFFFFFF;
        return;
    }
    got->readable = 1;
    got->length = (DWORD) lstrlenA(text);
    got->crc = q97_crc(text, got->length);
}

/* 24 characters of a list's or combo's item, read in this process. */
static void q97_server_item(HWND window, UINT length_message, UINT text_message, long index,
                            char *out)
{
    LRESULT length = SendMessageA(window, length_message, (WPARAM) index, 0);
    DWORD at;

    out[0] = '\0';
    if (length < 0 || length >= Q97_TEXT_CAP - 1) {
        return;
    }
    q97_buffer[0] = '\0';
    if (SendMessageA(window, text_message, (WPARAM) index, (LPARAM) q97_buffer) < 0) {
        return;
    }
    for (at = 0; at < 24 && q97_buffer[at] != '\0'; at++) {
        out[at] = q97_buffer[at];
    }
    out[at] = '\0';
}

/* The server's windows as they are now, read here, so that no sender has to ask. */
static void q97_server_report(void)
{
    HWND list = (HWND) q97_share->list;
    HWND combo = (HWND) q97_share->combo;
    LRESULT count;
    DWORD length;

    length = (DWORD) GetWindowTextA((HWND) q97_share->top, q97_buffer, Q97_TEXT_CAP);
    q97_share->top_length = length;
    q97_share->top_crc = q97_crc(q97_buffer, length);
    length = (DWORD) GetWindowTextA((HWND) q97_share->edit, q97_buffer, Q97_TEXT_CAP);
    q97_share->edit_length = length;
    q97_share->edit_crc = q97_crc(q97_buffer, length);
    q97_share->edit2_text[0] = '\0';
    GetWindowTextA((HWND) q97_share->edit2, q97_share->edit2_text, 25);
    count = SendMessageA(list, LB_GETCOUNT, 0, 0);
    q97_share->list_count = (DWORD) count;
    q97_server_item(list, LB_GETTEXTLEN, LB_GETTEXT, 0, q97_share->list_first);
    q97_server_item(list, LB_GETTEXTLEN, LB_GETTEXT, (long) count - 1, q97_share->list_last);
    count = SendMessageA(combo, CB_GETCOUNT, 0, 0);
    q97_share->combo_count = (DWORD) count;
    q97_server_item(combo, CB_GETLBTEXTLEN, CB_GETLBTEXT, (long) count - 1, q97_share->combo_last);
    q97_share->private_readable =
        q97_share->private_base != 0 && !IsBadReadPtr((const void *) q97_share->private_base, 1);
    q97_share->report_done = 1;
}

static LRESULT CALLBACK q97_server_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_COPYDATA && q97_share != NULL) {
        return q97_server_copy(lparam);
    }
    if (message == WM_SETTEXT && q97_share != NULL) {
        q97_server_settext(lparam);
    }
    if (message == Q97_REPORT && q97_share != NULL) {
        q97_server_report();
        return 1;
    }
    /* Its own end, should the probe never close it. */
    if (message == WM_TIMER && wparam == Q97_TIMER) {
        KillTimer(window, Q97_TIMER);
        DestroyWindow(window);
        return 0;
    }
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static HWND q97_child_control(const char *kind, const char *text, DWORD style, long y, long height,
                              HWND parent, DWORD id)
{
    return CreateWindowA(kind, text, WS_CHILD | style, 4, y, 160, height, parent, (HMENU) id,
                         q97_instance, NULL);
}

static void q97_server(void)
{
    HWND top;
    HWND list;
    HWND combo;
    MSG message;
    DWORD start;

    q97_register(Q97_SERVER_CLASS, q97_server_proc);
    top = CreateWindowA(Q97_SERVER_CLASS, q97_text_of(Q97_T_TOP), WS_OVERLAPPEDWINDOW, 400, 280,
                        200, 180, NULL, NULL, q97_instance, NULL);
    if (top == NULL) {
        ExitProcess(Q97_CODE | 0x1EF);
    }
    q97_share->edit =
        (DWORD) q97_child_control("EDIT", q97_text_of(Q97_T_EDIT), ES_AUTOHSCROLL, 4, 20, top, 101);
    list = q97_child_control("LISTBOX", "", LBS_NOTIFY | WS_VSCROLL, 28, 60, top, 102);
    SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) "Item one");
    SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) "Item two");
    SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) q97_text_of(Q97_T_ITEM5));
    SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) q97_text_of(Q97_T_ITEM10));
    combo = q97_child_control("COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL, 92, 100, top, 103);
    SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM) "Combo one");
    SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM) q97_text_of(Q97_T_COMBO5));
    SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM) q97_text_of(Q97_T_COMBO10));
    q97_share->edit2 =
        (DWORD) q97_child_control("EDIT", "ABCDEFGHIJ", ES_AUTOHSCROLL, 120, 20, top, 104);
    q97_share->list = (DWORD) list;
    q97_share->combo = (DWORD) combo;
    q97_share->top = (DWORD) top;
    /* The senders' own memory is put here; nothing of this process should be there. */
    q97_share->server_private = !IsBadReadPtr((const void *) Q97_PRIVATE_AT, 1);
    SetTimer(top, Q97_TIMER, Q97_SERVER_LIFE_MS, NULL);
    *(volatile DWORD *) &q97_share->server_ready = 1;
    start = GetTickCount();
    while (GetMessageA(&message, NULL, 0, 0) > 0 &&
           GetTickCount() - start < Q97_SERVER_LIFE_MS + 3000) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    ExitProcess(Q97_CODE | Q97_ROLE_SERVER);
}

/* ---- Q97SEND2: the sender children -------------------------------------------------------- */

#define Q97_LP_BUFFER 0
#define Q97_LP_NOSTRUCT 1
#define Q97_LP_NULLDATA 2
#define Q97_LP_RESERVED 3
#define Q97_DATA_TAG 0x97000000UL

typedef struct Q97CopyCase
{
    const char *label;
    DWORD size;
    DWORD how;
} Q97CopyCase;

/* The first twelve go from one child, smallest first; each of the rest from one of its own. */
#define Q97_COPIES_PLAIN 12
#define Q97_COPIES 16

static const Q97CopyCase q97_copies[Q97_COPIES] = {
    /* One case a line, in the order they are sent, which clang-format would pack into columns. */
    /* clang-format off */
    {"b0", 0, Q97_LP_BUFFER},
    {"b1", 1, Q97_LP_BUFFER},
    {"b12", 12, Q97_LP_BUFFER},
    {"b244", 244, Q97_LP_BUFFER},
    {"b245", 245, Q97_LP_BUFFER},
    {"b256", 256, Q97_LP_BUFFER},
    {"b4095", 4095, Q97_LP_BUFFER},
    {"b4096", 4096, Q97_LP_BUFFER},
    {"b65535", 65535, Q97_LP_BUFFER},
    {"b65536", 65536, Q97_LP_BUFFER},
    {"b65537", 65537, Q97_LP_BUFFER},
    {"b1m", Q97_BIG, Q97_LP_BUFFER},
    {"nostruct", 0, Q97_LP_NOSTRUCT},
    {"null0", 0, Q97_LP_NULLDATA},
    {"null16", 16, Q97_LP_NULLDATA},
    {"resv16", 16, Q97_LP_RESERVED},
    /* clang-format on */
};

static void q97_send_copies(DWORD first, DWORD last)
{
    HWND top = (HWND) q97_share->top;
    BYTE *data = NULL;
    BYTE *reserved = (BYTE *) VirtualAlloc(NULL, Q97_PAGE, MEM_RESERVE, PAGE_READWRITE);
    COPYDATASTRUCT copy;
    DWORD index;
    DWORD k;

    if (first < Q97_COPIES_PLAIN) {
        data = (BYTE *) VirtualAlloc(NULL, Q97_BIG, MEM_COMMIT, PAGE_READWRITE);
    }
    if (data != NULL) {
        for (index = 0; index < Q97_BIG; index++) {
            data[index] = q97_pattern(index);
        }
    }
    for (k = first; k < last; k++) {
        const Q97CopyCase *c = &q97_copies[k];
        Q97Result *result = &q97_share->results[k];
        LPARAM lparam = (LPARAM) &copy;
        DWORD start;

        copy.dwData = Q97_DATA_TAG | k;
        copy.cbData = c->size;
        copy.lpData = data;
        if (c->how == Q97_LP_NOSTRUCT) {
            lparam = 0;
        } else if (c->how == Q97_LP_NULLDATA) {
            copy.lpData = NULL;
        } else if (c->how == Q97_LP_RESERVED) {
            copy.lpData = reserved;
        }
        if ((c->how == Q97_LP_BUFFER && data == NULL) ||
            (c->how == Q97_LP_RESERVED && reserved == NULL)) {
            continue;
        }
        result->structure = (DWORD) lparam;
        result->pointer = c->how == Q97_LP_NOSTRUCT ? 0 : (DWORD) copy.lpData;
        q97_share->expect = k;
        q97_share->stage = k + 1;
        SetLastError(Q97_SENTINEL);
        start = GetTickCount();
        result->answer = (DWORD) SendMessageA(top, WM_COPYDATA, 0, lparam);
        result->error = GetLastError();
        result->elapsed = GetTickCount() - start;
        result->done = 1;
    }
}

typedef struct Q97TextCase
{
    const char *label;
    DWORD window;
    UINT message;
    DWORD wparam;
    DWORD text;
} Q97TextCase;

#define Q97_TEXT_CASES 26

static const Q97TextCase q97_text_cases[Q97_TEXT_CASES] = {
    {"top_len", Q97_W_TOP, WM_GETTEXTLENGTH, 0, Q97_T_TOP},
    {"top", Q97_W_TOP, WM_GETTEXT, 2048, Q97_T_TOP},
    {"top", Q97_W_TOP, WM_GETTEXT, 1001, Q97_T_TOP},
    {"top", Q97_W_TOP, WM_GETTEXT, 1000, Q97_T_TOP},
    {"top", Q97_W_TOP, WM_GETTEXT, 999, Q97_T_TOP},
    {"top", Q97_W_TOP, WM_GETTEXT, 600, Q97_T_TOP},
    {"top", Q97_W_TOP, WM_GETTEXT, 501, Q97_T_TOP},
    {"top", Q97_W_TOP, WM_GETTEXT, 500, Q97_T_TOP},
    {"edit", Q97_W_EDIT, WM_GETTEXT, 2048, Q97_T_EDIT},
    {"edit", Q97_W_EDIT, WM_GETTEXT, 1001, Q97_T_EDIT},
    {"edit", Q97_W_EDIT, WM_GETTEXT, 1000, Q97_T_EDIT},
    {"edit", Q97_W_EDIT, WM_GETTEXT, 500, Q97_T_EDIT},
    {"lb5_len", Q97_W_LIST, LB_GETTEXTLEN, 2, Q97_T_ITEM5},
    {"lb5", Q97_W_LIST, LB_GETTEXT, 2, Q97_T_ITEM5},
    {"lb10_len", Q97_W_LIST, LB_GETTEXTLEN, 3, Q97_T_ITEM10},
    {"lb10", Q97_W_LIST, LB_GETTEXT, 3, Q97_T_ITEM10},
    {"cb5_len", Q97_W_COMBO, CB_GETLBTEXTLEN, 1, Q97_T_COMBO5},
    {"cb5", Q97_W_COMBO, CB_GETLBTEXT, 1, Q97_T_COMBO5},
    {"cb10_len", Q97_W_COMBO, CB_GETLBTEXTLEN, 2, Q97_T_COMBO10},
    {"cb10", Q97_W_COMBO, CB_GETLBTEXT, 2, Q97_T_COMBO10},
    {"set5", Q97_W_TOP, WM_SETTEXT, 0, Q97_T_SET5},
    {"top_set5", Q97_W_TOP, WM_GETTEXT, 2048, Q97_T_SET5},
    {"set10", Q97_W_TOP, WM_SETTEXT, 0, Q97_T_SET10},
    {"top_set10", Q97_W_TOP, WM_GETTEXT, 2048, Q97_T_SET10},
    {"eset", Q97_W_EDIT, WM_SETTEXT, 0, Q97_T_ESET},
    {"edit_set", Q97_W_EDIT, WM_GETTEXT, 2048, Q97_T_ESET},
};

static int q97_reads(UINT message)
{
    return message == WM_GETTEXT || message == LB_GETTEXT || message == CB_GETLBTEXT;
}

static void q97_send_texts(void)
{
    DWORD k;

    for (k = 0; k < Q97_TEXT_CASES; k++) {
        const Q97TextCase *c = &q97_text_cases[k];
        Q97Result *result = &q97_share->results[k];
        LPARAM lparam = 0;
        DWORD start;

        q97_buffer_fill();
        if (c->message == WM_SETTEXT) {
            lparam = (LPARAM) q97_text_of(c->text);
        } else if (q97_reads(c->message)) {
            lparam = (LPARAM) q97_buffer;
        }
        result->pointer = (DWORD) lparam;
        q97_share->expect = k;
        q97_share->stage = k + 1;
        SetLastError(Q97_SENTINEL);
        start = GetTickCount();
        result->answer = (DWORD) SendMessageA(q97_server_window(c->window), c->message,
                                              (WPARAM) c->wparam, lparam);
        result->error = GetLastError();
        result->elapsed = GetTickCount() - start;
        if (lparam == (LPARAM) q97_buffer) {
            q97_measure(result, 0);
        }
        result->done = 1;
    }
}

/* 4 KiB this process alone has, at an address nothing of the server's should use. */
static BYTE *q97_private(void)
{
    BYTE *block = (BYTE *) VirtualAlloc((LPVOID) Q97_PRIVATE_AT, Q97_PAGE, MEM_RESERVE | MEM_COMMIT,
                                        PAGE_READWRITE);

    q97_share->private_made = block != NULL ? 1 : 0;
    if (block == NULL) {
        block = (BYTE *) VirtualAlloc(NULL, Q97_PAGE, MEM_COMMIT, PAGE_READWRITE);
        q97_share->private_made = block != NULL ? 2 : 0;
    }
    q97_share->private_base = (DWORD) block;
    if (block != NULL) {
        lstrcpyA((char *) block, "SENDER item");
        lstrcpyA((char *) block + 64, "Item two");
        lstrcpyA((char *) block + 128, "Combo one");
        lstrcpyA((char *) block + 192, "SENDER combo");
        lstrcpyA((char *) block + 256, "SEND");
        lstrcpyA((char *) block + 320, "SENDER first");
        lstrcpyA((char *) block + 384, "SENDER");
    }
    return block;
}

static void q97_addr_send(DWORD slot, HWND window, UINT message, WPARAM wparam, LPARAM lparam,
                          int reads)
{
    Q97Result *result = &q97_share->results[slot];

    q97_share->stage = slot + 1;
    result->pointer = (DWORD) lparam;
    if (reads) {
        q97_buffer_fill();
        lparam = (LPARAM) q97_buffer;
    }
    SetLastError(Q97_SENTINEL);
    result->answer = (DWORD) SendMessageA(window, message, wparam, lparam);
    result->error = GetLastError();
    if (reads) {
        q97_measure(result, 1);
    }
    result->done = 1;
}

/* Each string lives in memory the server lacks; the reads bring the result back. */
static void q97_send_addr(void)
{
    HWND list = (HWND) q97_share->list;
    HWND combo = (HWND) q97_share->combo;
    BYTE *block = q97_private();

    if (block == NULL) {
        return;
    }
    q97_addr_send(0, list, LB_ADDSTRING, 0, (LPARAM) block, 0);
    q97_addr_send(1, list, LB_GETTEXT, (WPARAM) q97_share->results[0].answer, 0, 1);
    q97_addr_send(2, list, LB_FINDSTRINGEXACT, (WPARAM) -1, (LPARAM) (block + 64), 0);
    q97_addr_send(3, list, LB_FINDSTRINGEXACT, (WPARAM) -1, (LPARAM) block, 0);
    q97_addr_send(4, list, LB_FINDSTRING, (WPARAM) -1, (LPARAM) (block + 256), 0);
    q97_addr_send(5, list, LB_INSERTSTRING, 0, (LPARAM) (block + 320), 0);
    q97_addr_send(6, list, LB_GETTEXT, 0, 0, 1);
    q97_addr_send(7, combo, CB_ADDSTRING, 0, (LPARAM) (block + 192), 0);
    q97_addr_send(8, combo, CB_GETLBTEXT, (WPARAM) q97_share->results[7].answer, 0, 1);
    q97_addr_send(9, combo, CB_FINDSTRINGEXACT, (WPARAM) -1, (LPARAM) (block + 128), 0);
}

/*
 * EM_REPLACESEL alone, run 9's EM_GETLINE having ended its sender: "KIDKID" is
 * this binary's literal, at the same address with the same bytes in the
 * server; the other string is in memory the server lacks.
 */
static void q97_send_replace(int own)
{
    HWND edit2 = (HWND) q97_share->edit2;
    const char *text = "KIDKID";

    if (own) {
        BYTE *block = q97_private();

        text = block != NULL ? (const char *) block + 384 : NULL;
    }
    q97_share->stage = 1;
    SetLastError(Q97_SENTINEL);
    q97_share->results[0].answer = (DWORD) SendMessageA(edit2, EM_SETSEL, 0, 3);
    q97_share->results[0].error = GetLastError();
    q97_share->results[0].done = 1;
    if (text == NULL) {
        return;
    }
    q97_share->stage = 2;
    SetLastError(Q97_SENTINEL);
    q97_share->results[1].answer = (DWORD) SendMessageA(edit2, EM_REPLACESEL, FALSE, (LPARAM) text);
    q97_share->results[1].error = GetLastError();
    q97_share->results[1].done = 1;
    q97_share->stage = 3;
}

static void q97_sender(DWORD phase)
{
    switch (phase) {
    case Q97_SEND_COPIES:
        q97_send_copies(0, Q97_COPIES_PLAIN);
        break;
    case Q97_SEND_TEXTS:
        q97_send_texts();
        break;
    case Q97_SEND_ADDR:
        q97_send_addr();
        break;
    case Q97_SEND_REPL_SAME:
        q97_send_replace(0);
        break;
    case Q97_SEND_REPL_OWN:
        q97_send_replace(1);
        break;
    default:
        if (phase >= Q97_SEND_ODD && phase < Q97_SEND_ODD + Q97_COPIES - Q97_COPIES_PLAIN) {
            q97_send_copies(Q97_COPIES_PLAIN + phase - Q97_SEND_ODD,
                            Q97_COPIES_PLAIN + phase - Q97_SEND_ODD + 1);
        }
        break;
    }
    ExitProcess(Q97_CODE | Q97_ROLE_SENDER | phase);
}

/* ---- Q97SEND2: the probe's side ----------------------------------------------------------- */

static void q97_clear_sends(void)
{
    probe_zero(q97_share->results, sizeof(q97_share->results));
    probe_zero(q97_share->gots, sizeof(q97_share->gots));
    q97_share->stage = 0;
    q97_share->expect = 0xFFFFFFFF;
}

static HANDLE q97_server_start(void)
{
    HANDLE process;
    int ready;

    q97_share->server_ready = 0;
    q97_share->top = 0;
    process = q97_kid_start(Q97_KID, Q97_ROLE_SERVER);
    ready = process != NULL && q97_flag_wait(&q97_share->server_ready, 5000);
    probe_start("server");
    probe_set("r", process);
    probe_u32("ready", (DWORD) ready);
    probe_u32("priv", q97_share->server_private);
    probe_end();
    return process;
}

/* A server that a send ended is reported and started again. */
static HANDLE q97_server_keep(HANDLE process)
{
    DWORD code = 0;

    if (q97_alive(process)) {
        return process;
    }
    if (process != NULL) {
        GetExitCodeProcess(process, &code);
        CloseHandle(process);
    }
    probe_start("serverdied");
    probe_hex("code", code);
    probe_end();
    return q97_server_start();
}

/* A sender child for @p phase, waited for; the line says how it ended and where. */
static void q97_sender_run(const char *label, DWORD phase)
{
    HANDLE process;
    DWORD code;

    q97_share->stage = 0;
    process = q97_kid_start(Q97_KID, Q97_ROLE_SENDER | phase);
    code = q97_kid_end(process, Q97_WAIT_MS);
    probe_start("kid");
    probe_str("c", label);
    probe_set("r", process);
    probe_hex("code", code);
    probe_u32("stage", q97_share->stage);
    probe_end();
}

/* What the server holds now, asked by a message that carries no pointer. */
static void q97_report(const char *label, HANDLE server)
{
    DWORD result = 0;
    DWORD answer = 0;
    int alive = q97_alive(server);

    q97_share->report_done = 0;
    q97_share->list_count = 0;
    q97_share->combo_count = 0;
    q97_share->private_readable = 0;
    q97_share->edit2_text[0] = '\0';
    q97_share->list_first[0] = '\0';
    q97_share->list_last[0] = '\0';
    q97_share->combo_last[0] = '\0';
    if (alive) {
        answer = (DWORD) SendMessageTimeoutA((HWND) q97_share->top, Q97_REPORT, 0, 0, SMTO_NORMAL,
                                             3000, &result);
    }
    probe_start("rep");
    probe_str("c", label);
    probe_u32("alive", (DWORD) alive);
    probe_u32("r", answer != 0 && q97_share->report_done);
    probe_s32("lc", (long) q97_share->list_count);
    probe_str("l0", q97_share->list_first);
    probe_str("ll", q97_share->list_last);
    probe_end();
    probe_start("rep2");
    probe_str("c", label);
    probe_s32("cc", (long) q97_share->combo_count);
    probe_str("cl", q97_share->combo_last);
    probe_str("e2", q97_share->edit2_text);
    probe_u32("priv", q97_share->private_readable);
    probe_end();
}

static void q97_server_stop(HANDLE server)
{
    DWORD code;

    if (q97_alive(server)) {
        PostMessageA((HWND) q97_share->top, WM_CLOSE, 0, 0);
    }
    code = q97_kid_end(server, 5000);
    probe_start("serverend");
    probe_hex("code", code);
    probe_end();
}

static const char *q97_pointer_kind(DWORD value, DWORD sent)
{
    if (value == 0) {
        return "null";
    }
    return value == sent ? "same" : "other";
}

static void q97_copy_lines(DWORD k)
{
    const Q97CopyCase *c = &q97_copies[k];
    const Q97Result *result = &q97_share->results[k];
    const Q97Got *got = &q97_share->gots[k];

    probe_start("cd");
    probe_str("c", c->label);
    probe_u32("cb", c->size);
    if (!result->done) {
        probe_str("sent", "no");
        probe_end();
        return;
    }
    probe_hex("r", result->answer);
    q97_err("err", result->error);
    probe_u32("el", q97_bucket(result->elapsed));
    probe_end();
    probe_start("cdr");
    probe_str("c", c->label);
    probe_u32("seen", got->seen);
    probe_u32("dw", got->data == (Q97_DATA_TAG | k));
    probe_u32("sz", got->size);
    probe_str("st", q97_pointer_kind(got->value, result->structure));
    probe_str("dp", q97_pointer_kind(got->pointer, result->pointer));
    probe_u32("hi", got->pointer >= 0x80000000UL);
    probe_end();
    probe_start("cdb");
    probe_str("c", c->label);
    probe_u32("rd", got->readable);
    probe_u32("wr", got->writable);
    probe_u32("bad", got->bad);
    if (got->first_bad != 0xFFFFFFFF) {
        probe_u32("fb", got->first_bad);
    }
    probe_u32("ins", got->insend);
    probe_end();
}

static void q97_copy_phase(HANDLE *server)
{
    DWORD k;

    q97_phase("copy");
    if (q97_late("copy")) {
        return;
    }
    q97_clear_sends();
    q97_sender_run("plain", Q97_SEND_COPIES);
    for (k = Q97_COPIES_PLAIN; k < Q97_COPIES; k++) {
        *server = q97_server_keep(*server);
        q97_sender_run(q97_copies[k].label, Q97_SEND_ODD + k - Q97_COPIES_PLAIN);
    }
    for (k = 0; k < Q97_COPIES; k++) {
        q97_copy_lines(k);
    }
    *server = q97_server_keep(*server);
}

/* Whether a read gave what text @p id should give: its first @p expected characters. */
static DWORD q97_text_ok(const Q97Result *result, DWORD id, DWORD expected)
{
    const char *text = q97_text_of(id);

    return result->answer == expected && result->length == expected &&
           result->crc == q97_crc(text, expected);
}

static void q97_text_line(DWORD k)
{
    const Q97TextCase *c = &q97_text_cases[k];
    const Q97Result *result = &q97_share->results[k];
    const Q97Got *got = &q97_share->gots[k];
    DWORD full = q97_lengths[c->text];
    DWORD expected = full;

    if (!result->done) {
        probe_start("gt");
        probe_str("c", c->label);
        probe_str("sent", "no");
        probe_end();
        return;
    }
    if (c->message == WM_SETTEXT) {
        probe_start("st");
        probe_str("c", c->label);
        probe_hex("r", result->answer);
        q97_err("err", result->error);
        probe_u32("seen", got->seen);
        if (got->seen != 0) {
            probe_str("lp", q97_pointer_kind(got->value, result->pointer));
            probe_s32("len", (long) got->length);
            probe_hex("crc", got->crc);
            probe_u32("ok", got->length == full && got->crc == q97_crc(q97_text_of(c->text), full));
        }
        probe_end();
        return;
    }
    if (!q97_reads(c->message)) {
        probe_start("gtl");
        probe_str("c", c->label);
        probe_u32("wp", c->wparam);
        probe_s32("r", (long) result->answer);
        q97_err("err", result->error);
        probe_u32("ok", result->answer == full);
        probe_end();
        return;
    }
    if (c->message == WM_GETTEXT && c->wparam - 1 < full) {
        expected = c->wparam - 1;
    }
    probe_start("gt");
    probe_str("c", c->label);
    probe_u32("wp", c->wparam);
    probe_s32("r", (long) result->answer);
    q97_err("err", result->error);
    probe_u32("wr", result->written);
    probe_u32("len", result->length);
    probe_hex("crc", result->crc);
    if (result->length != 0) {
        probe_str("t", result->text);
    }
    probe_u32("ok", q97_text_ok(result, c->text, expected));
    probe_end();
}

static void q97_text_phase(HANDLE *server)
{
    DWORD k;

    q97_phase("text");
    if (q97_late("text")) {
        return;
    }
    q97_clear_sends();
    q97_sender_run("text", Q97_SEND_TEXTS);
    for (k = 0; k < Q97_TEXT_CASES; k++) {
        q97_text_line(k);
    }
    *server = q97_server_keep(*server);
    q97_report("text", *server);
    probe_start("srvtext");
    probe_u32("top", q97_share->top_length);
    probe_hex("tcrc", q97_share->top_crc);
    probe_u32("edit", q97_share->edit_length);
    probe_hex("ecrc", q97_share->edit_crc);
    probe_end();
}

static const char *const q97_addr_labels[10] = {"lb_add",    "lb_get",  "lb_find2", "lb_findnew",
                                                "lb_prefix", "lb_ins0", "lb_get0",  "cb_add",
                                                "cb_get",    "cb_find1"};

static void q97_addr_phase(HANDLE *server)
{
    DWORD k;

    q97_phase("addr");
    if (q97_late("addr")) {
        return;
    }
    q97_clear_sends();
    q97_share->private_base = 0;
    q97_share->private_made = 0;
    q97_report("before", *server);
    q97_sender_run("addr", Q97_SEND_ADDR);
    probe_start("priv");
    probe_u32("made", q97_share->private_made);
    probe_u32("at", q97_share->private_base == Q97_PRIVATE_AT);
    probe_u32("srv", q97_share->server_private);
    probe_end();
    for (k = 0; k < 10; k++) {
        const Q97Result *result = &q97_share->results[k];

        probe_start("lba");
        probe_str("c", q97_addr_labels[k]);
        if (!result->done) {
            probe_str("sent", "no");
            probe_end();
            continue;
        }
        probe_s32("r", (long) result->answer);
        q97_err("err", result->error);
        if (k == 1 || k == 6 || k == 8) {
            probe_u32("wr", result->written);
            probe_u32("len", result->length);
            probe_str("t", result->text);
        }
        probe_end();
    }
    *server = q97_server_keep(*server);
    q97_report("after", *server);
}

static void q97_replace_case(HANDLE *server, const char *label, DWORD phase)
{
    q97_clear_sends();
    *server = q97_server_keep(*server);
    q97_sender_run(label, phase);
    probe_start("em");
    probe_str("c", label);
    probe_u32("sel", q97_share->results[0].done);
    if (q97_share->results[0].done) {
        probe_s32("selr", (long) q97_share->results[0].answer);
    }
    probe_u32("repl", q97_share->results[1].done);
    if (q97_share->results[1].done) {
        probe_s32("replr", (long) q97_share->results[1].answer);
        q97_err("err", q97_share->results[1].error);
    }
    probe_end();
    q97_report(label, *server);
}

static void q97_send2(void)
{
    HANDLE server;

    q97_phase("server");
    server = q97_server_start();
    if (server == NULL) {
        return;
    }
    q97_copy_phase(&server);
    q97_text_phase(&server);
    q97_addr_phase(&server);
    q97_phase("replace");
    if (!q97_late("replace")) {
        q97_replace_case(&server, "same", Q97_SEND_REPL_SAME);
        q97_replace_case(&server, "own", Q97_SEND_REPL_OWN);
    }
    q97_server_stop(server);
}

/* ---- Q97THUMB: WM_SETREDRAW on a list box ---------------------------------------------- */

static LRESULT CALLBACK q97_plain_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q97_redraw_line(const char *label, HWND list, DWORD answer, int with_answer)
{
    RECT update;
    BOOL any;
    LONG style = GetWindowLongA(list, GWL_STYLE);

    probe_zero(&update, sizeof(update));
    any = GetUpdateRect(list, &update, FALSE);
    probe_start("rd");
    probe_str("c", label);
    if (with_answer) {
        probe_hex("r", answer);
    }
    probe_u32("style", (style & WS_VISIBLE) != 0);
    probe_u32("vis", IsWindowVisible(list) != 0);
    probe_u32("any", any != 0);
    probe_rect("rc", &update);
    probe_s32("n", (long) SendMessageA(list, LB_GETCOUNT, 0, 0));
    probe_end();
}

/*
 * The list's rectangle on the screen against its parent's background: its
 * frame alone is ink while it is there. The parent clips its children, so a
 * list that is still shown keeps its pixels when the parent repaints.
 */
static void q97_redraw_ink(const char *label, HWND list)
{
    RECT rect;
    HDC dc;

    GetWindowRect(list, &rect);
    dc = GetDC(NULL);
    probe_px_ink(label, dc, &rect, GetSysColor(COLOR_WINDOW));
    ReleaseDC(NULL, dc);
}

static void q97_redraw(void)
{
    char item[16];
    HWND owner;
    HWND list;
    DWORD answer;
    DWORD index;

    q97_phase("redraw");
    q97_register(Q97_REDRAW_CLASS, q97_plain_proc);
    owner = CreateWindowA(Q97_REDRAW_CLASS, "Q97 redraw",
                          WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VISIBLE, 40, 40, 300, 220,
                          NULL, NULL, q97_instance, NULL);
    list = CreateWindowA("LISTBOX", "", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_NOTIFY,
                         10, 10, 120, 90, owner, (HMENU) 201, q97_instance, NULL);
    probe_start("rdset");
    probe_set("owner", owner);
    probe_set("list", list);
    probe_end();
    if (owner == NULL || list == NULL) {
        return;
    }
    for (index = 1; index <= 12; index++) {
        lstrcpyA(item, "Item 00");
        item[5] = (char) ('0' + index / 10);
        item[6] = (char) ('0' + index % 10);
        SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) item);
    }
    SetForegroundWindow(owner);
    UpdateWindow(owner);
    q97_pump(300);
    q97_redraw_line("shown", list, 0, 0);
    q97_redraw_ink("shown", list);
    answer = (DWORD) SendMessageA(list, WM_SETREDRAW, FALSE, 0);
    q97_redraw_line("off", list, answer, 1);
    SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) "Added 1");
    SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) "Added 2");
    SendMessageA(list, LB_DELETESTRING, 0, 0);
    SendMessageA(list, LB_SETCURSEL, 3, 0);
    q97_redraw_line("changed", list, 0, 0);
    InvalidateRect(owner, NULL, TRUE);
    UpdateWindow(owner);
    q97_pump(100);
    q97_redraw_line("parent", list, 0, 0);
    q97_redraw_ink("off", list);
    answer = (DWORD) SendMessageA(list, WM_SETREDRAW, TRUE, 0);
    q97_redraw_line("on", list, answer, 1);
    UpdateWindow(list);
    q97_pump(100);
    q97_redraw_line("painted", list, 0, 0);
    q97_redraw_ink("on", list);
    DestroyWindow(owner);
    q97_pump(100);
}

/* ---- Q97THUMB: a held thumb while sends arrive ----------------------------------------- */

#define Q97_EVENTS 40

/* What the sending thread did and saw, for the first thread to print. */
typedef struct Q97ThumbSend
{
    HWND target;
    long x;
    long y;
    DWORD missed;
    DWORD posted;
    DWORD noted;
    DWORD answer;
    DWORD result;
    DWORD elapsed;
} Q97ThumbSend;

static volatile LONG q97_in_loop;
static volatile LONG q97_ping_in;
static volatile LONG q97_post_in;
static volatile LONG q97_note_in;
static HANDLE q97_loop_event;
static char q97_seq[Q97_EVENTS + 1];
static char q97_seq_in[Q97_EVENTS + 1];
static DWORD q97_seq_count;
static WNDPROC q97_bar_proc;
static Q97ThumbSend q97_thumb_send;

/* A message in the order the window met it, and whether a bar's loop was running. */
static void q97_note(char code)
{
    if (q97_seq_count < Q97_EVENTS) {
        q97_seq[q97_seq_count] = code;
        q97_seq_in[q97_seq_count] = q97_in_loop ? '1' : '0';
        q97_seq_count++;
        q97_seq[q97_seq_count] = '\0';
        q97_seq_in[q97_seq_count] = '\0';
    }
}

static LRESULT CALLBACK q97_thumb_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    switch (message) {
    case WM_SYSCOMMAND:
        if ((wparam & 0xFFF0) == SC_VSCROLL) {
            q97_in_loop = 1;
            q97_note('S');
            SetEvent(q97_loop_event);
            result = DefWindowProcA(window, message, wparam, lparam);
            q97_in_loop = 0;
            q97_note('s');
            return result;
        }
        break;
    case WM_VSCROLL:
        switch (LOWORD(wparam)) {
        case SB_THUMBTRACK:
            q97_note('T');
            break;
        case SB_THUMBPOSITION:
            q97_note('P');
            if (lparam != 0) {
                SetScrollPos((HWND) lparam, SB_CTL, (int) HIWORD(wparam), TRUE);
            } else {
                SetScrollPos(window, SB_VERT, (int) HIWORD(wparam), TRUE);
            }
            break;
        case SB_ENDSCROLL:
            q97_note('E');
            break;
        default:
            q97_note('V');
            break;
        }
        return 0;
    case WM_CAPTURECHANGED:
        q97_note('C');
        break;
    case Q97_PING:
        q97_ping_in = q97_in_loop ? 1 : 2;
        q97_note('G');
        return (LRESULT) (0x9700 + wparam);
    case Q97_POSTED:
        q97_post_in = q97_in_loop ? 1 : 2;
        q97_note('Q');
        return 0;
    case Q97_NOTE:
        q97_note_in = q97_in_loop ? 1 : 2;
        q97_note('N');
        return 0;
    default:
        break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* The scroll bar control's press, inside which its loop is expected to run. */
static LRESULT CALLBACK q97_bar_subclass(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_LBUTTONDOWN) {
        q97_in_loop = 1;
        q97_note('D');
        SetEvent(q97_loop_event);
        result = CallWindowProcA((FARPROC) q97_bar_proc, window, message, wparam, lparam);
        q97_in_loop = 0;
        q97_note('d');
        return result;
    }
    if (message == WM_CAPTURECHANGED) {
        q97_note('c');
    }
    return CallWindowProcA((FARPROC) q97_bar_proc, window, message, wparam, lparam);
}

/* Once the loop has begun: a post, a notice and a send, then a move and the release. */
static DWORD WINAPI q97_thumb_sender(LPVOID parameter)
{
    MSG message;
    DWORD start;

    (void) parameter;
    PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE);
    if (WaitForSingleObject(q97_loop_event, 3000) != WAIT_OBJECT_0) {
        q97_thumb_send.missed = 1;
        probe_in_release();
        return 0;
    }
    Sleep(300);
    q97_thumb_send.posted = (DWORD) PostMessageA(q97_thumb_send.target, Q97_POSTED, 1, 0);
    q97_thumb_send.noted = (DWORD) SendNotifyMessageA(q97_thumb_send.target, Q97_NOTE, 1, 0);
    q97_thumb_send.result = Q97_KEPT;
    start = GetTickCount();
    q97_thumb_send.answer = (DWORD) SendMessageTimeoutA(q97_thumb_send.target, Q97_PING, 1, 0,
                                                        SMTO_NORMAL, 2000, &q97_thumb_send.result);
    q97_thumb_send.elapsed = GetTickCount() - start;
    Sleep(200);
    probe_in_move(q97_thumb_send.x, q97_thumb_send.y + 12);
    Sleep(300);
    probe_in_release();
    return 0;
}

static void q97_seq_fields(const char *key, const char *key2, const char *text)
{
    DWORD length = (DWORD) lstrlenA(text);

    probe_str(key, length != 0 ? text : "-");
    if (length > 24) {
        probe_str(key2, text + 24);
    }
}

static void q97_thumb_run(const char *label, DWORD round, HWND target, HWND bar, long x, long y)
{
    Q97ScrollInfo info;
    HANDLE thread;
    DWORD id;
    DWORD start;
    int pressed;

    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = Q97_SIF_RANGE | Q97_SIF_PAGE | Q97_SIF_POS;
    info.nMax = 99;
    info.nPage = 50;
    SetScrollInfo(bar != NULL ? bar : target, bar != NULL ? SB_CTL : SB_VERT, &info, TRUE);
    probe_zero(&q97_thumb_send, sizeof(q97_thumb_send));
    q97_thumb_send.target = target;
    q97_thumb_send.x = x;
    q97_thumb_send.y = y;
    q97_in_loop = 0;
    q97_ping_in = 0;
    q97_post_in = 0;
    q97_note_in = 0;
    q97_seq_count = 0;
    q97_seq[0] = '\0';
    q97_seq_in[0] = '\0';
    ResetEvent(q97_loop_event);
    SetForegroundWindow(target);
    q97_pump(300);
    thread = CreateThread(NULL, 0, q97_thumb_sender, NULL, 0, &id);
    probe_in_watch(7000);
    pressed = probe_in_press(x, y, 5000);
    start = GetTickCount();
    while (thread != NULL && WaitForSingleObject(thread, 0) != WAIT_OBJECT_0 &&
           GetTickCount() - start < 8000) {
        q97_pump(20);
    }
    probe_in_watch_off();
    q97_pump(300);
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
    probe_start("th");
    probe_str("c", label);
    probe_u32("n", round);
    probe_u32("press", (DWORD) pressed);
    probe_u32("missed", q97_thumb_send.missed);
    probe_u32("post", q97_thumb_send.posted);
    probe_u32("note", q97_thumb_send.noted);
    probe_hex("sr", q97_thumb_send.answer);
    probe_hex("res", q97_thumb_send.result);
    probe_u32("el", q97_bucket(q97_thumb_send.elapsed));
    probe_end();
    probe_start("th2");
    probe_str("c", label);
    probe_u32("n", round);
    probe_u32("ping", (DWORD) q97_ping_in);
    probe_u32("posted", (DWORD) q97_post_in);
    probe_u32("noted", (DWORD) q97_note_in);
    probe_u32("watch", probe_in_watch_fired());
    probe_u32("fired", probe_in_fired());
    probe_u32("inloop", (DWORD) q97_in_loop);
    probe_s32("pos",
              (long) GetScrollPos(bar != NULL ? bar : target, bar != NULL ? SB_CTL : SB_VERT));
    probe_end();
    probe_start("th3");
    probe_str("c", label);
    probe_u32("n", round);
    q97_seq_fields("seq", "seq2", q97_seq);
    probe_end();
    probe_start("th4");
    probe_str("c", label);
    probe_u32("n", round);
    q97_seq_fields("in", "in2", q97_seq_in);
    probe_end();
}

static void q97_thumb(void)
{
    RECT client;
    RECT rect;
    POINT origin;
    HWND window;
    HWND parent;
    HWND bar;
    long arrow = GetSystemMetrics(SM_CYVSCROLL);
    long track;
    long x;
    long y;
    DWORD round;

    q97_phase("thumb");
    q97_register(Q97_THUMB_CLASS, q97_thumb_proc);
    q97_loop_event = CreateEventA(NULL, TRUE, FALSE, NULL);
    window =
        CreateWindowA(Q97_THUMB_CLASS, "Q97 thumb", WS_OVERLAPPEDWINDOW | WS_VSCROLL | WS_VISIBLE,
                      120, 60, 300, 240, NULL, NULL, q97_instance, NULL);
    if (window != NULL && q97_loop_event != NULL) {
        GetClientRect(window, &client);
        origin.x = 0;
        origin.y = 0;
        ClientToScreen(window, &origin);
        track = client.bottom - 2 * arrow;
        x = origin.x + client.right + GetSystemMetrics(SM_CXVSCROLL) / 2;
        y = origin.y + arrow + track / 4;
        probe_start("thset");
        probe_str("c", "win");
        probe_point("pt", x, y);
        probe_s32("track", track);
        probe_end();
        for (round = 1; round <= 2; round++) {
            if (q97_late("thumb_win")) {
                break;
            }
            q97_thumb_run("win", round, window, NULL, x, y);
        }
    }
    if (window != NULL) {
        DestroyWindow(window);
    }
    q97_pump(100);
    parent = CreateWindowA(Q97_THUMB_CLASS, "Q97 bar", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 120, 60,
                           300, 240, NULL, NULL, q97_instance, NULL);
    bar = parent != NULL ? CreateWindowA("SCROLLBAR", "", WS_CHILD | WS_VISIBLE | SBS_VERT, 20, 10,
                                         GetSystemMetrics(SM_CXVSCROLL), 160, parent, (HMENU) 301,
                                         q97_instance, NULL)
                         : NULL;
    if (bar != NULL && q97_loop_event != NULL) {
        q97_bar_proc = (WNDPROC) SetWindowLongA(bar, GWL_WNDPROC, (LONG) q97_bar_subclass);
        GetWindowRect(bar, &rect);
        track = (rect.bottom - rect.top) - 2 * arrow;
        x = (rect.left + rect.right) / 2;
        y = rect.top + arrow + track / 4;
        probe_start("thset");
        probe_str("c", "ctl");
        probe_point("pt", x, y);
        probe_s32("track", track);
        probe_end();
        for (round = 1; round <= 2; round++) {
            if (q97_late("thumb_ctl")) {
                break;
            }
            q97_thumb_run("ctl", round, parent, bar, x, y);
        }
    }
    if (parent != NULL) {
        DestroyWindow(parent);
    }
    q97_pump(100);
    if (q97_loop_event != NULL) {
        CloseHandle(q97_loop_event);
    }
}

static void q97_thumb_mode(void)
{
    q97_redraw();
    q97_thumb();
    probe_in_park();
}

/* ---- Q97DDE2: Pack/Unpack/FreeDDElParam with real handles ----------------------------- */

static const char *q97_pack_kind(DWORD value, DWORD low, DWORD high)
{
    if (value == 0) {
        return "0";
    }
    if (value == ((high << 16) | (low & 0xFFFF))) {
        return "mk";
    }
    if (value == low) {
        return "lo";
    }
    if (value == high) {
        return "hi";
    }
    return "other";
}

static const char *q97_same_kind(DWORD value, DWORD given)
{
    if (value == given) {
        return "same";
    }
    if (value == Q97_KEPT) {
        return "kept";
    }
    if (value == (given & 0xFFFF)) {
        return "lo16";
    }
    return value == 0 ? "0" : "other";
}

#define Q97_IN_NONE 0
#define Q97_IN_LOW 1
#define Q97_IN_HIGH 2

/*
 * One PackDDElParam, read back and freed, with a block of its own made with
 * @p flags and put in the word @p where says, so that a FreeDDElParam that
 * frees the block leaves no stale handle for the next case.
 */
static void q97_pack_case(const char *label, UINT message, UINT low, UINT high, UINT flags,
                          DWORD where)
{
    HGLOBAL handle = flags != 0 ? GlobalAlloc(flags, 16) : NULL;
    UINT got_low = (UINT) Q97_KEPT;
    UINT got_high = (UINT) Q97_KEPT;
    const DWORD *pair = NULL;
    const char *kind;
    DWORD first = 0;
    DWORD second = 0;
    LONG packed;
    BOOL unpacked;
    BOOL freed;
    int alive;

    if (where == Q97_IN_LOW) {
        low = (UINT) handle;
    } else if (where == Q97_IN_HIGH) {
        high = (UINT) handle;
    }
    packed = q97_ddeml.pack(message, low, high);
    unpacked = q97_ddeml.unpack(message, packed, &got_low, &got_high);
    kind = q97_pack_kind((DWORD) packed, low, high);
    /* A value that is neither word of the pair may be a block holding both. */
    if (lstrcmpA(kind, "other") == 0) {
        pair = (const DWORD *) GlobalLock((HGLOBAL) packed);
        if (pair != NULL && !IsBadReadPtr(pair, 8)) {
            first = pair[0];
            second = pair[1];
        }
        if (pair != NULL) {
            GlobalUnlock((HGLOBAL) packed);
        }
    }
    freed = q97_ddeml.free_packed(message, packed);
    alive = handle != NULL && GlobalSize(handle) != 0;
    probe_start("pack");
    probe_str("c", label);
    probe_str("p", kind);
    probe_s32("ur", unpacked);
    probe_str("lo", q97_same_kind(got_low, low));
    probe_str("hi", q97_same_kind(got_high, high));
    probe_s32("fr", freed);
    if (handle != NULL) {
        probe_u32("alive", (DWORD) alive);
    }
    probe_end();
    if (lstrcmpA(kind, "other") == 0) {
        probe_start("packx");
        probe_str("c", label);
        probe_hex("pv", (DWORD) packed);
        probe_u32("lk", pair != NULL);
        probe_str("w0", q97_same_kind(first, low));
        probe_str("w1", q97_same_kind(second, high));
        probe_end();
    }
    if (alive) {
        GlobalFree(handle);
    }
}

static void q97_pack_cases(void)
{
    const UINT shared = GMEM_MOVEABLE | GMEM_DDESHARE;
    ATOM atom = GlobalAddAtomA("Q97PACK");

    probe_start("packset");
    probe_u32("atom", atom != 0);
    probe_end();
    q97_pack_case("data", WM_DDE_DATA, 0, atom, shared, Q97_IN_LOW);
    q97_pack_case("poke", WM_DDE_POKE, 0, atom, shared, Q97_IN_LOW);
    q97_pack_case("advise", WM_DDE_ADVISE, 0, atom, shared, Q97_IN_LOW);
    q97_pack_case("ackh", WM_DDE_ACK, DDE_FACK, 0, shared, Q97_IN_HIGH);
    q97_pack_case("acka", WM_DDE_ACK, DDE_FACK, atom, 0, Q97_IN_NONE);
    q97_pack_case("exec", WM_DDE_EXECUTE, 0, 0, shared, Q97_IN_HIGH);
    q97_pack_case("req", WM_DDE_REQUEST, CF_TEXT, atom, 0, Q97_IN_NONE);
    q97_pack_case("unadv", WM_DDE_UNADVISE, CF_TEXT, atom, 0, Q97_IN_NONE);
    q97_pack_case("datafix", WM_DDE_DATA, 0, atom, GMEM_FIXED | GMEM_DDESHARE, Q97_IN_LOW);
    q97_pack_case("dataplain", WM_DDE_DATA, 0, atom, GMEM_MOVEABLE, Q97_IN_LOW);
    q97_pack_case("data0", WM_DDE_DATA, 0, atom, 0, Q97_IN_NONE);
    q97_pack_case("datanoat", WM_DDE_DATA, 0, 0, shared, Q97_IN_LOW);
    if (atom != 0) {
        GlobalDeleteAtom(atom);
    }
}

/* ---- Q97DDE2: the raw-DDE server on a thread of its own ---------------------------------- */

#define Q97_DDE_EVENTS 48
#define Q97_DDE_CALLS 24
#define Q97_DDE_SENT 0x1005
#define Q97_DDE_ENDS 0x1006

/* What the server was posted, or posted itself, for the first thread to print. */
typedef struct Q97DdeEvent
{
    DWORD message;
    DWORD lparam;
    DWORD low;
    DWORD high;
    DWORD unpacked;
    DWORD head;
    DWORD format;
    DWORD size;
    DWORD posted;
    char atom[12];
    char text[12];
} Q97DdeEvent;

/* One call of a DDEML callback. */
typedef struct Q97DdeCall
{
    DWORD type;
    DWORD format;
    DWORD conversation;
    DWORD one;
    DWORD two;
    DWORD data;
    DWORD data1;
    DWORD data2;
    char text[12];
} Q97DdeCall;

static Q97DdeEvent q97_dde_events[Q97_DDE_EVENTS];
static LONG q97_dde_event_count;
/* Windows 95's InterlockedIncrement answers only the sign: slots are taken under a lock. */
static CRITICAL_SECTION q97_dde_lock;
static Q97DdeCall q97_dde_calls[Q97_DDE_CALLS];
static DWORD q97_dde_call_count;
static DWORD q97_dde_other_count;
static DWORD q97_dde_other_type;
static HWND q97_dde_server;
static HWND q97_dde_client;
static HANDLE q97_dde_ready;
static DWORD q97_dde_id;
static DWORD q97_dde_xid;
static HSZ q97_hsz_service;
static HSZ q97_hsz_topic;
static HSZ q97_hsz_item;
static volatile LONG q97_dde_advise_ack;

/* A block's flags word, its format and up to 11 characters of text from @p skip on. */
static void q97_dde_block(Q97DdeEvent *event, HGLOBAL block, DWORD skip)
{
    const BYTE *bytes;
    DWORD index;

    event->size = (DWORD) GlobalSize(block);
    bytes = (const BYTE *) GlobalLock(block);
    if (bytes == NULL) {
        event->head = 0xFFFFFFFF;
        return;
    }
    if (event->size >= 4) {
        event->head = *(const WORD *) bytes;
        event->format = *(const WORD *) (bytes + 2);
    }
    for (index = 0; index < 11 && skip + index < event->size && bytes[skip + index] != 0; index++) {
        BYTE value = bytes[skip + index];

        event->text[index] = (char) (value >= ' ' && value < 0x7F ? value : '.');
    }
    event->text[index] = '\0';
    GlobalUnlock(block);
}

static Q97DdeEvent *q97_dde_event(UINT message, LPARAM lparam, DWORD low, DWORD high,
                                  DWORD unpacked, ATOM atom)
{
    Q97DdeEvent *event;
    LONG slot;

    EnterCriticalSection(&q97_dde_lock);
    slot = q97_dde_event_count;
    q97_dde_event_count++;
    LeaveCriticalSection(&q97_dde_lock);
    if (slot >= Q97_DDE_EVENTS) {
        return NULL;
    }
    event = &q97_dde_events[slot];
    probe_zero(event, sizeof(*event));
    event->message = message;
    event->lparam = (DWORD) lparam;
    event->low = low;
    event->high = high;
    event->unpacked = unpacked;
    if (atom != 0) {
        GlobalGetAtomNameA(atom, event->atom, sizeof(event->atom));
    }
    return event;
}

static int q97_dde_names_ours(LPARAM lparam)
{
    char app[12];
    char topic[12];

    app[0] = '\0';
    topic[0] = '\0';
    if (LOWORD(lparam) != 0) {
        GlobalGetAtomNameA(LOWORD(lparam), app, sizeof(app));
    }
    if (HIWORD(lparam) != 0) {
        GlobalGetAtomNameA(HIWORD(lparam), topic, sizeof(topic));
    }
    return lstrcmpiA(app, "Q97SRV") == 0 && lstrcmpiA(topic, "Q97TOP") == 0;
}

static void q97_dde_ack(HWND window, HWND client, UINT status, UINT high)
{
    PostMessageA(client, WM_DDE_ACK, (WPARAM) window, q97_ddeml.pack(WM_DDE_ACK, status, high));
}

/* WM_DDE_DATA with a GMEM_DDESHARE block: @p flags in its first word, CF_TEXT, @p text. */
static void q97_dde_data(HWND window, HWND client, ATOM atom, const char *text, WORD flags)
{
    DWORD length = (DWORD) lstrlenA(text) + 1;
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, 4 + length);
    Q97DdeEvent *event;
    BYTE *bytes;
    LONG packed;
    BOOL posted;

    if (block == NULL) {
        q97_dde_event(Q97_DDE_SENT, 0, 0, 0, 0, atom);
        return;
    }
    bytes = (BYTE *) GlobalLock(block);
    if (bytes != NULL) {
        *(WORD *) bytes = flags;
        *(WORD *) (bytes + 2) = CF_TEXT;
        lstrcpyA((char *) bytes + 4, text);
        GlobalUnlock(block);
    }
    packed = q97_ddeml.pack(WM_DDE_DATA, (UINT) block, (UINT) atom);
    posted = PostMessageA(client, WM_DDE_DATA, (WPARAM) window, packed);
    event = q97_dde_event(Q97_DDE_SENT, packed, (DWORD) block, atom, 2, atom);
    if (event != NULL) {
        event->posted = posted != 0;
    }
    if (!posted) {
        q97_ddeml.free_packed(WM_DDE_DATA, packed);
        GlobalFree(block);
    }
}

static LRESULT CALLBACK q97_dde_server_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    HWND client = (HWND) wparam;
    Q97DdeEvent *event;
    UINT low = 0;
    UINT high = 0;
    BOOL unpacked;

    switch (message) {
    case WM_DDE_INITIATE:
        if (q97_dde_names_ours(lparam)) {
            ATOM app = GlobalAddAtomA("Q97SRV");
            ATOM topic = GlobalAddAtomA("Q97TOP");

            q97_dde_client = client;
            q97_dde_event(message, lparam, LOWORD(lparam), HIWORD(lparam), 2, 0);
            SendMessageA(client, WM_DDE_ACK, (WPARAM) window, MAKELPARAM(app, topic));
        }
        return 0;
    case WM_DDE_REQUEST:
        q97_dde_event(message, lparam, LOWORD(lparam), HIWORD(lparam), 2, HIWORD(lparam));
        /* The request's item atom goes back in the data, as the protocol lets it. */
        q97_dde_data(window, client, HIWORD(lparam), "Q97DATA", 0x3000);
        return 0;
    case WM_DDE_POKE:
    case WM_DDE_ADVISE:
        unpacked = q97_ddeml.unpack(message, lparam, &low, &high);
        event = q97_dde_event(message, lparam, low, high, unpacked != 0, (ATOM) high);
        if (event != NULL && unpacked && low != 0) {
            q97_dde_block(event, (HGLOBAL) low, 4);
        }
        q97_ddeml.free_packed(message, lparam);
        if (message == WM_DDE_ADVISE) {
            q97_dde_advise_ack = event != NULL && (event->head & 0x8000) != 0;
        }
        /*
         * The poke's data and the advise's options are left alone: they are
         * this process's own blocks, and a free the protocol leaves to the
         * client would be a second one.
         */
        q97_dde_ack(window, client, DDE_FACK, high);
        if (message == WM_DDE_ADVISE) {
            q97_dde_data(window, client, GlobalAddAtomA("Q97ITEM"), "Q97ADV",
                         (WORD) (0x2000 | (q97_dde_advise_ack ? 0x8000 : 0)));
        }
        return 0;
    case WM_DDE_UNADVISE:
        q97_dde_event(message, lparam, LOWORD(lparam), HIWORD(lparam), 2, HIWORD(lparam));
        q97_dde_ack(window, client, DDE_FACK, HIWORD(lparam));
        return 0;
    case WM_DDE_EXECUTE:
        event = q97_dde_event(message, lparam, (DWORD) lparam, 0, 2, 0);
        if (event != NULL) {
            q97_dde_block(event, (HGLOBAL) lparam, 0);
        }
        q97_dde_ack(window, client, DDE_FACK, (UINT) lparam);
        return 0;
    case WM_DDE_ACK:
        unpacked = q97_ddeml.unpack(message, lparam, &low, &high);
        q97_dde_event(message, lparam, low, high, unpacked != 0, (ATOM) high);
        q97_ddeml.free_packed(message, lparam);
        return 0;
    case WM_DDE_TERMINATE:
        q97_dde_event(message, lparam, 0, 0, 2, 0);
        if (GetPropA(window, "Q97ENDED") == NULL) {
            PostMessageA(client, WM_DDE_TERMINATE, (WPARAM) window, 0);
        }
        RemovePropA(window, "Q97ENDED");
        return 0;
    case Q97_END_TALK:
        SetPropA(window, "Q97ENDED", (HANDLE) 1);
        PostMessageA(client, WM_DDE_TERMINATE, (WPARAM) window, 0);
        q97_dde_event(Q97_DDE_ENDS, 0, 0, 0, 2, 0);
        return 0;
    default:
        break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static DWORD WINAPI q97_dde_server_thread(LPVOID parameter)
{
    MSG message;

    (void) parameter;
    q97_dde_server =
        CreateWindowA(Q97_DDE_CLASS, "s", WS_POPUP, 0, 0, 10, 10, NULL, NULL, q97_instance, NULL);
    SetEvent(q97_dde_ready);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    if (q97_dde_server != NULL) {
        DestroyWindow(q97_dde_server);
    }
    return 0;
}

/* ---- Q97DDE2: the DDEML client ------------------------------------------------------------ */

static HDDEDATA CALLBACK q97_dde_callback(UINT type, UINT format, HCONV conversation, HSZ one,
                                          HSZ two, HDDEDATA data, DWORD data1, DWORD data2)
{
    if (q97_dde_call_count < Q97_DDE_CALLS) {
        Q97DdeCall *call = &q97_dde_calls[q97_dde_call_count];

        call->type = type;
        call->format = format;
        call->conversation = (DWORD) conversation;
        call->one = (DWORD) one;
        call->two = (DWORD) two;
        call->data = (DWORD) data;
        call->data1 = data1;
        call->data2 = data2;
        call->text[0] = '\0';
        if ((DWORD) data > 1 && q97_ddeml.get_data != NULL &&
            (type == XTYP_ADVDATA || type == XTYP_XACT_COMPLETE)) {
            DWORD got = q97_ddeml.get_data(data, (LPBYTE) call->text, sizeof(call->text) - 1, 0);

            call->text[got < sizeof(call->text) ? got : sizeof(call->text) - 1] = '\0';
        }
    }
    q97_dde_call_count++;
    return type == XTYP_ADVDATA ? (HDDEDATA) DDE_FACK : 0;
}

/* The callback an instance initialized again is given; it only counts. */
static HDDEDATA CALLBACK q97_dde_callback2(UINT type, UINT format, HCONV conversation, HSZ one,
                                           HSZ two, HDDEDATA data, DWORD data1, DWORD data2)
{
    (void) format;
    (void) conversation;
    (void) one;
    (void) two;
    (void) data;
    (void) data1;
    (void) data2;
    q97_dde_other_count++;
    q97_dde_other_type = type;
    return type == XTYP_ADVDATA ? (HDDEDATA) DDE_FACK : 0;
}

static const char *q97_dde_message_name(DWORD message)
{
    switch (message) {
    case WM_DDE_INITIATE:
        return "INITIATE";
    case WM_DDE_TERMINATE:
        return "TERMINATE";
    case WM_DDE_ADVISE:
        return "ADVISE";
    case WM_DDE_UNADVISE:
        return "UNADVISE";
    case WM_DDE_ACK:
        return "ACK";
    case WM_DDE_DATA:
        return "DATA";
    case WM_DDE_REQUEST:
        return "REQUEST";
    case WM_DDE_POKE:
        return "POKE";
    case WM_DDE_EXECUTE:
        return "EXECUTE";
    case Q97_DDE_SENT:
        return "datax";
    case Q97_DDE_ENDS:
        return "ends";
    default:
        return "?";
    }
}

static void q97_dde_events_print(const char *label)
{
    LONG total;
    LONG count;
    LONG index;

    EnterCriticalSection(&q97_dde_lock);
    total = q97_dde_event_count;
    LeaveCriticalSection(&q97_dde_lock);
    count = total > Q97_DDE_EVENTS ? Q97_DDE_EVENTS : total;
    probe_start("evn");
    probe_str("c", label);
    probe_u32("n", (DWORD) total);
    probe_end();
    for (index = 0; index < count; index++) {
        const Q97DdeEvent *event = &q97_dde_events[index];

        probe_start("ev");
        probe_str("c", label);
        probe_u32("i", (DWORD) index);
        probe_str("m", q97_dde_message_name(event->message));
        if (event->message != WM_DDE_TERMINATE && event->message != Q97_DDE_ENDS) {
            probe_str("lp", q97_pack_kind(event->lparam, event->low, event->high));
        }
        if (event->unpacked != 2) {
            probe_u32("un", event->unpacked);
        }
        if (event->message == WM_DDE_REQUEST || event->message == WM_DDE_UNADVISE) {
            probe_u32("cf", event->low);
        }
        if (event->message == WM_DDE_ACK) {
            probe_hex("st", event->low);
        }
        if (event->message == Q97_DDE_SENT) {
            probe_u32("posted", event->posted);
        }
        if (event->atom[0] != '\0') {
            probe_str("a", event->atom);
        }
        probe_end();
        if (event->size != 0 || event->head != 0) {
            probe_start("evb");
            probe_str("c", label);
            probe_u32("i", (DWORD) index);
            probe_u32("sz", event->size);
            probe_hex("hd", event->head);
            probe_u32("cf", event->format);
            probe_str("t", event->text[0] != '\0' ? event->text : "-");
            probe_end();
        }
    }
    EnterCriticalSection(&q97_dde_lock);
    q97_dde_event_count = 0;
    LeaveCriticalSection(&q97_dde_lock);
}

static const char *q97_hsz_kind(DWORD value)
{
    if (value == 0) {
        return "null";
    }
    if (value == (DWORD) q97_hsz_topic) {
        return "top";
    }
    if (value == (DWORD) q97_hsz_item) {
        return "item";
    }
    if (value == (DWORD) q97_hsz_service) {
        return "srv";
    }
    return "other";
}

static void q97_dde_calls_print(const char *label)
{
    DWORD index;

    probe_start("cbn");
    probe_str("c", label);
    probe_u32("n", q97_dde_call_count);
    probe_end();
    for (index = 0; index < q97_dde_call_count && index < Q97_DDE_CALLS; index++) {
        const Q97DdeCall *call = &q97_dde_calls[index];

        probe_start("cb");
        probe_str("c", label);
        probe_u32("i", index);
        probe_hex("t", call->type);
        probe_u32("f", call->format);
        probe_set("cv", (const void *) call->conversation);
        probe_str("h1", q97_hsz_kind(call->one));
        probe_str("h2", q97_hsz_kind(call->two));
        probe_end();
        probe_start("cbd");
        probe_str("c", label);
        probe_u32("i", index);
        probe_str("d", call->data == 0 ? "null" : (call->data == 1 ? "one" : "set"));
        if (call->data1 == q97_dde_xid && q97_dde_xid != 0) {
            probe_str("d1", "xid");
        } else {
            probe_hex("d1", call->data1);
        }
        probe_hex("d2", call->data2);
        probe_end();
        if (call->text[0] != '\0') {
            probe_start("cbt");
            probe_str("c", label);
            probe_u32("i", index);
            probe_str("t", call->text);
            probe_end();
        }
    }
    q97_dde_call_count = 0;
}

/* One transaction, its answer and the error, then what the server and the callback saw. */
static void q97_xact(const char *label, HCONV conversation, UINT type, DWORD timeout,
                     const char *data)
{
    DWORD result = Q97_KEPT;
    DWORD length = data != NULL ? (DWORD) lstrlenA(data) + 1 : 0;
    int execute = type == XTYP_EXECUTE;
    DWORD started;
    DWORD elapsed;
    HDDEDATA answer;
    UINT error;

    if (q97_late(label)) {
        return;
    }
    started = GetTickCount();
    answer = q97_ddeml.transact((LPBYTE) data, length, conversation, execute ? 0 : q97_hsz_item,
                                execute ? 0 : CF_TEXT, type, timeout, &result);
    elapsed = GetTickCount() - started;
    error = q97_ddeml.last_error(q97_dde_id);
    if (timeout == TIMEOUT_ASYNC) {
        q97_dde_xid = result;
    }
    probe_start("xact");
    probe_str("c", label);
    if ((DWORD) answer > 1 && type == XTYP_REQUEST && timeout != TIMEOUT_ASYNC) {
        probe_str("r", "data");
    } else {
        probe_hex("r", (DWORD) answer);
    }
    probe_hex("res", result);
    probe_hex("err", error);
    probe_u32("el", q97_bucket(elapsed));
    probe_end();
    if ((DWORD) answer > 1 && type == XTYP_REQUEST && timeout != TIMEOUT_ASYNC) {
        char text[16];
        DWORD got = 0;

        text[0] = '\0';
        if (q97_ddeml.get_data != NULL) {
            got = q97_ddeml.get_data(answer, (LPBYTE) text, sizeof(text) - 1, 0);
            text[got < sizeof(text) ? got : sizeof(text) - 1] = '\0';
        }
        probe_start("xdata");
        probe_str("c", label);
        probe_u32("n", got);
        probe_str("t", text[0] != '\0' ? text : "-");
        probe_s32("fr", q97_ddeml.free_data(answer));
        probe_end();
    }
    q97_pump(timeout == TIMEOUT_ASYNC || type == XTYP_ADVSTART ? 400 : 150);
    q97_dde_events_print(label);
    q97_dde_calls_print(label);
}

static HCONV q97_dde_connect(const char *label)
{
    HCONV conversation;

    q97_dde_client = NULL;
    conversation = q97_ddeml.connect(q97_dde_id, q97_hsz_service, q97_hsz_topic, NULL);
    probe_start("conn");
    probe_str("c", label);
    probe_u32("set", conversation != 0);
    probe_hex("err", q97_ddeml.last_error(q97_dde_id));
    probe_end();
    q97_pump(150);
    q97_dde_events_print(label);
    q97_dde_calls_print(label);
    return conversation;
}

/* The server ends the conversation; what the callbacks hear of it. */
static void q97_dde_end(const char *label)
{
    if (q97_dde_client != NULL) {
        SendMessageA(q97_dde_server, Q97_END_TALK, (WPARAM) q97_dde_client, 0);
    }
    q97_pump(400);
    q97_dde_events_print(label);
    q97_dde_calls_print(label);
}

static void q97_reinit(const char *label, PFNCALLBACK callback, DWORD flags)
{
    DWORD id = q97_dde_id;
    UINT answer;

    answer = q97_ddeml.initialize(&id, callback, flags, 0);
    probe_start("reinit");
    probe_str("c", label);
    probe_hex("r", answer);
    probe_str("id", id == q97_dde_id ? "same" : (id == 0 ? "0" : "other"));
    probe_hex("err", q97_ddeml.last_error(q97_dde_id));
    probe_end();
}

static void q97_dde_reinits(void)
{
    HCONV conversation;
    DWORD bogus = 0x12345678UL;
    UINT answer;

    q97_phase("reinit");
    q97_reinit("skip", q97_dde_callback, APPCMD_CLIENTONLY | CBF_SKIP_DISCONNECTS);
    q97_dde_end("skip_end");
    q97_reinit("back", q97_dde_callback, APPCMD_CLIENTONLY);
    conversation = q97_dde_connect("back");
    if (conversation != 0) {
        q97_dde_end("back_end");
    }
    q97_dde_other_count = 0;
    q97_reinit("newcb", q97_dde_callback2, APPCMD_CLIENTONLY);
    conversation = q97_dde_connect("newcb");
    if (conversation != 0) {
        q97_dde_end("newcb_end");
    }
    probe_start("other");
    probe_u32("n", q97_dde_other_count);
    probe_hex("t", q97_dde_other_type);
    probe_end();
    q97_reinit("standard", q97_dde_callback, APPCLASS_STANDARD);
    answer = q97_ddeml.initialize(&bogus, q97_dde_callback, APPCMD_CLIENTONLY, 0);
    probe_start("reinit");
    probe_str("c", "bogus");
    probe_hex("r", answer);
    probe_str("id", bogus == 0x12345678UL ? "same" : (bogus == 0 ? "0" : "other"));
    probe_end();
    if (answer == DMLERR_NO_ERROR && bogus != 0x12345678UL && bogus != 0) {
        q97_ddeml.uninitialize(bogus);
    }
}

static FARPROC q97_user_call(const char *name)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");

    return user != NULL ? GetProcAddress(user, name) : NULL;
}

/* Every DDE call by name; 1 when the client and the raw server's calls are all there. */
static int q97_ddeml_bind(void)
{
    Q97Ddeml *d = &q97_ddeml;

    d->initialize = (Q97DdeInitialize) q97_user_call("DdeInitializeA");
    d->create = (Q97DdeCreateStringHandle) q97_user_call("DdeCreateStringHandleA");
    d->free_string = (Q97DdeFreeStringHandle) q97_user_call("DdeFreeStringHandle");
    d->connect = (Q97DdeConnect) q97_user_call("DdeConnect");
    d->transact = (Q97DdeClientTransaction) q97_user_call("DdeClientTransaction");
    d->free_data = (Q97DdeFreeDataHandle) q97_user_call("DdeFreeDataHandle");
    d->last_error = (Q97DdeGetLastError) q97_user_call("DdeGetLastError");
    d->uninitialize = (Q97DdeUninitialize) q97_user_call("DdeUninitialize");
    d->get_data = (Q97DdeGetData) q97_user_call("DdeGetData");
    d->pack = (Q97PackDDElParam) q97_user_call("PackDDElParam");
    d->unpack = (Q97UnpackDDElParam) q97_user_call("UnpackDDElParam");
    d->free_packed = (Q97FreeDDElParam) q97_user_call("FreeDDElParam");
    probe_start("bind");
    probe_set("init", (const void *) d->initialize);
    probe_set("xact", (const void *) d->transact);
    probe_set("getdata", (const void *) d->get_data);
    probe_set("pack", (const void *) d->pack);
    probe_set("unpack", (const void *) d->unpack);
    probe_set("free", (const void *) d->free_packed);
    probe_end();
    return d->initialize != NULL && d->create != NULL && d->free_string != NULL &&
           d->connect != NULL && d->transact != NULL && d->free_data != NULL &&
           d->last_error != NULL && d->uninitialize != NULL && d->pack != NULL &&
           d->unpack != NULL && d->free_packed != NULL;
}

static void q97_dde(void)
{
    HANDLE thread;
    HCONV conversation;
    DWORD id;
    UINT answer;

    if (!q97_ddeml_bind()) {
        probe_start("absent");
        probe_str("c", "ddeml");
        probe_end();
        return;
    }
    q97_phase("pack");
    q97_pack_cases();
    InitializeCriticalSection(&q97_dde_lock);
    q97_register(Q97_DDE_CLASS, q97_dde_server_proc);
    q97_dde_ready = CreateEventA(NULL, FALSE, FALSE, NULL);
    thread = CreateThread(NULL, 0, q97_dde_server_thread, NULL, 0, &id);
    WaitForSingleObject(q97_dde_ready, 5000);
    probe_start("server");
    probe_set("r", q97_dde_server);
    probe_end();
    q97_phase("init");
    q97_dde_id = 0;
    answer = q97_ddeml.initialize(&q97_dde_id, q97_dde_callback, APPCMD_CLIENTONLY, 0);
    probe_start("init");
    probe_hex("r", answer);
    probe_set("id", (const void *) q97_dde_id);
    probe_end();
    if (answer == DMLERR_NO_ERROR && q97_dde_server != NULL) {
        q97_hsz_service = q97_ddeml.create(q97_dde_id, "Q97SRV", CP_WINANSI);
        q97_hsz_topic = q97_ddeml.create(q97_dde_id, "Q97TOP", CP_WINANSI);
        q97_hsz_item = q97_ddeml.create(q97_dde_id, "Q97ITEM", CP_WINANSI);
        q97_phase("sync");
        conversation = q97_dde_connect("talk");
        if (conversation != 0) {
            q97_xact("req", conversation, XTYP_REQUEST, 2000, NULL);
            q97_xact("poke", conversation, XTYP_POKE, 2000, "Q97POKE");
            q97_xact("advstart", conversation, XTYP_ADVSTART, 2000, NULL);
            q97_xact("advstop", conversation, XTYP_ADVSTOP, 2000, NULL);
            q97_phase("async");
            q97_xact("req_a", conversation, XTYP_REQUEST, TIMEOUT_ASYNC, NULL);
            q97_xact("poke_a", conversation, XTYP_POKE, TIMEOUT_ASYNC, "Q97POKE2");
            q97_xact("advstart_a", conversation, XTYP_ADVSTART, TIMEOUT_ASYNC, NULL);
            q97_xact("advstop_a", conversation, XTYP_ADVSTOP, TIMEOUT_ASYNC, NULL);
            q97_xact("exec_a", conversation, XTYP_EXECUTE, TIMEOUT_ASYNC, "[Q97(1)]");
            q97_dde_reinits();
        }
        q97_ddeml.free_string(q97_dde_id, q97_hsz_service);
        q97_ddeml.free_string(q97_dde_id, q97_hsz_topic);
        q97_ddeml.free_string(q97_dde_id, q97_hsz_item);
    }
    if (answer == DMLERR_NO_ERROR) {
        probe_start("uninit");
        probe_s32("r", q97_ddeml.uninitialize(q97_dde_id));
        probe_end();
    }
    q97_pump(100);
    if (q97_dde_server != NULL) {
        PostMessageA(q97_dde_server, WM_QUIT, 0, 0);
    }
    if (thread != NULL) {
        WaitForSingleObject(thread, 5000);
        CloseHandle(thread);
    }
    CloseHandle(q97_dde_ready);
    DeleteCriticalSection(&q97_dde_lock);
}

/* ---- Q97LOAD3: copies of Q90's DLLs, two rewritten ---------------------------------------- */

#define Q97_IMAGE_CAP 0x4000

static BYTE q97_image[Q97_IMAGE_CAP];
static DWORD q97_image_size;

/* A section-mapped RVA of q97_image as a file offset, or 0. */
static DWORD q97_rva_offset(DWORD rva)
{
    DWORD pe = *(const DWORD *) (q97_image + 0x3C);
    DWORD sections;
    DWORD table;
    DWORD index;

    if (pe + 0x100 > q97_image_size) {
        return 0;
    }
    sections = *(const WORD *) (q97_image + pe + 6);
    table = pe + 24 + *(const WORD *) (q97_image + pe + 20);
    for (index = 0; index < sections && table + 40 * (index + 1) <= q97_image_size; index++) {
        const BYTE *section = q97_image + table + 40 * index;
        DWORD virtual_size = *(const DWORD *) (section + 8);
        DWORD address = *(const DWORD *) (section + 12);
        DWORD raw_size = *(const DWORD *) (section + 16);
        DWORD raw = *(const DWORD *) (section + 20);
        DWORD span = virtual_size > raw_size ? virtual_size : raw_size;

        if (rva >= address && rva < address + span && raw + (rva - address) < q97_image_size) {
            return raw + (rva - address);
        }
    }
    return 0;
}

/* @p text over the string at @p offset, the rest of it zeroed; 0 if it does not fit. */
static int q97_overwrite(DWORD offset, const char *text)
{
    DWORD old = 0;
    DWORD wanted = (DWORD) lstrlenA(text);
    DWORD index;

    while (offset + old < q97_image_size && q97_image[offset + old] != 0) {
        old++;
    }
    if (offset == 0 || wanted > old) {
        return 0;
    }
    for (index = 0; index < old; index++) {
        q97_image[offset + index] = (BYTE) (index < wanted ? text[index] : 0);
    }
    return 1;
}

/*
 * Q90D19.DLL rewritten into @p to: its one import names @p dll, each
 * function in it "Q90D20" (the one export Q90D20.DLL has), and its entry
 * point is 0, so that no code of it runs on the wrong imports. 1 when made.
 */
static int q97_patch(const char *to, const char *dll)
{
    HANDLE file = CreateFileA(q97_in_bin(1, "Q90D19.DLL"), GENERIC_READ, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD got = 0;
    DWORD pe;
    DWORD imports;
    DWORD descriptor;
    DWORD thunk;
    DWORD names = 0;
    DWORD written = 0;
    int ok;

    q97_image_size = 0;
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    ok = ReadFile(file, q97_image, Q97_IMAGE_CAP, &got, NULL) && got > 0x200 && got < Q97_IMAGE_CAP;
    CloseHandle(file);
    if (!ok) {
        return 0;
    }
    q97_image_size = got;
    pe = *(const DWORD *) (q97_image + 0x3C);
    if (pe + 0x100 > q97_image_size || *(const DWORD *) (q97_image + pe) != 0x00004550UL) {
        return 0;
    }
    imports = *(const DWORD *) (q97_image + pe + 24 + 104);
    descriptor = q97_rva_offset(imports);
    if (descriptor == 0 ||
        !q97_overwrite(q97_rva_offset(*(const DWORD *) (q97_image + descriptor + 12)), dll)) {
        return 0;
    }
    thunk = *(const DWORD *) (q97_image + descriptor);
    if (thunk == 0) {
        thunk = *(const DWORD *) (q97_image + descriptor + 16);
    }
    thunk = q97_rva_offset(thunk);
    while (thunk != 0 && thunk + 4 <= q97_image_size && *(const DWORD *) (q97_image + thunk) != 0) {
        DWORD entry = *(const DWORD *) (q97_image + thunk);
        DWORD name = (entry & 0x80000000UL) != 0 ? 0 : q97_rva_offset(entry);

        if (name == 0 || !q97_overwrite(name + 2, "Q90D20")) {
            return 0;
        }
        *(WORD *) (q97_image + name) = 0;
        names++;
        thunk += 4;
    }
    *(DWORD *) (q97_image + pe + 24 + 16) = 0;
    q97_remove(to);
    file = CreateFileA(to, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    WriteFile(file, q97_image, q97_image_size, &written, NULL);
    CloseHandle(file);
    return names != 0 && written == q97_image_size;
}

static void q90_share_open(void)
{
    HANDLE mapping =
        CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, Q90_SHARE_NAME);

    if (mapping != NULL) {
        q90_share = (Q90Share *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
}

static void q90_share_clear(void)
{
    if (q90_share != NULL) {
        probe_zero(q90_share, sizeof(*q90_share));
    }
}

/* The DLLs' attaches and detaches, as numbers, two hex digits each (Q90LOAD2's orda, ordd). */
static void q97_order_lines(const char *label)
{
    char attach[49];
    char detach[49];
    DWORD attaches = 0;
    DWORD detaches = 0;
    DWORD count;
    DWORD index;

    if (q90_share == NULL) {
        return;
    }
    count = q90_share->count < 24 ? q90_share->count : 24;
    for (index = 0; index < count; index++) {
        BYTE event = q90_share->order[index];
        const char *digits = q97_hex2((BYTE) (event & 0x7F));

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
    probe_start("ord");
    probe_str("c", label);
    probe_u32("na", attaches);
    probe_str("a", attaches != 0 ? attach : "-");
    probe_u32("nd", detaches);
    probe_str("d", detaches != 0 ? detach : "-");
    probe_end();
}

/* The first entry of a loaded module's import address table, and of its name table. */
static DWORD q97_first_import(HMODULE module, DWORD *names_out)
{
    const BYTE *base = (const BYTE *) module;
    DWORD pe;
    DWORD imports;
    DWORD original;
    DWORD first;

    *names_out = 0;
    if (base == NULL || ((DWORD) module & 1) != 0 || IsBadReadPtr(base, 0x40)) {
        return 0xFFFFFFFF;
    }
    pe = *(const DWORD *) (base + 0x3C);
    if (pe > 0x1000 || IsBadReadPtr(base + pe, 0x100)) {
        return 0xFFFFFFFF;
    }
    imports = *(const DWORD *) (base + pe + 24 + 104);
    if (imports == 0 || IsBadReadPtr(base + imports, 20)) {
        return 0xFFFFFFFE;
    }
    original = *(const DWORD *) (base + imports);
    first = *(const DWORD *) (base + imports + 16);
    if (first == 0 || IsBadReadPtr(base + first, 4)) {
        return 0xFFFFFFFE;
    }
    if (original != 0 && !IsBadReadPtr(base + original, 4)) {
        *names_out = *(const DWORD *) (base + original);
    }
    return *(const DWORD *) (base + first);
}

/*
 * What a loaded module looks like: whether it has its export, whether its
 * first import was bound (an address) or is still its name's RVA, and the
 * file of the module that address lies in. Nothing of the module is called:
 * a DLL whose imports were never bound would fault in its own code.
 */
static void q97_module_info(HMODULE module, const char *export_name, char *iat, char *dep,
                            DWORD *exported)
{
    MEMORY_BASIC_INFORMATION memory;
    char path[MAX_PATH];
    DWORD names = 0;
    DWORD first = q97_first_import(module, &names);
    const char *kind;
    const char *shown;
    DWORD index;

    *exported = export_name != NULL && GetProcAddress(module, export_name) != NULL;
    if (first == 0xFFFFFFFF) {
        kind = "unread";
    } else if (first == 0xFFFFFFFE) {
        kind = "none";
    } else if (first == names) {
        kind = "rva";
    } else if (first == 0) {
        kind = "zero";
    } else {
        kind = "addr";
    }
    lstrcpyA(iat, kind);
    path[0] = '\0';
    if (lstrcmpA(kind, "addr") == 0) {
        probe_zero(&memory, sizeof(memory));
        if (VirtualQuery((LPCVOID) first, &memory, sizeof(memory)) != 0 &&
            memory.AllocationBase != NULL) {
            GetModuleFileNameA((HMODULE) memory.AllocationBase, path, MAX_PATH);
        }
    }
    shown = path[0] != '\0' ? q97_subst(path) : "-";
    for (index = 0; index < 24 && shown[index] != '\0'; index++) {
        dep[index] = shown[index];
    }
    dep[index] = '\0';
}

static void q97_module_lines(const char *label, HMODULE module)
{
    char iat[8];
    char dep[28];
    DWORD exported;

    q97_module_info(module, NULL, iat, dep, &exported);
    probe_start("mod");
    probe_str("c", label);
    probe_str("iat", iat);
    probe_str("dep", dep);
    probe_end();
}

static HMODULE q97_load_line(const char *label, const char *path, HANDLE file, DWORD flags)
{
    HMODULE module;
    DWORD error;

    q90_share_clear();
    q97_arm();
    module = LoadLibraryExA(path, file, flags);
    error = GetLastError();
    probe_start("lx");
    probe_str("c", label);
    probe_hex("f", flags);
    probe_set("r", module);
    if (module != NULL) {
        probe_u32("odd", ((DWORD) module & 1) != 0);
    }
    q97_err("err", error);
    probe_end();
    return module;
}

static void q97_free_line(const char *label, HMODULE module, const char *name)
{
    BOOL freed;
    DWORD error;

    q90_share_clear();
    q97_arm();
    freed = FreeLibrary(module);
    error = GetLastError();
    probe_start("free");
    probe_str("c", label);
    probe_s32("r", freed);
    q97_err("err", error);
    if (name != NULL) {
        probe_set("held", GetModuleHandleA(name));
    }
    probe_end();
    q97_order_lines(label);
}

/* A rewritten DLL loaded with @p flags: whether it loaded, and which copy of its import came. */
static void q97_dep_case(const char *label, const char *name, DWORD flags, const char *dependency)
{
    HMODULE module = q97_load_line(label, q97_at(0, name), NULL, flags);

    q97_order_lines(label);
    if (module == NULL) {
        return;
    }
    q97_module_lines(label, module);
    probe_start("dep");
    probe_str("c", label);
    probe_set("held", GetModuleHandleA(dependency));
    probe_end();
    q97_free_line(label, module, dependency);
}

static void q97_load_deps(void)
{
    q97_phase("dep");
    q97_dep_case("dr_dep", "ALT\\Q97A.DLL", DONT_RESOLVE_DLL_REFERENCES, "Q97B");
    q97_dep_case("plain_b", "ALT\\Q97A.DLL", 0, "Q97B");
    q97_dep_case("alt_b", "ALT\\Q97A.DLL", LOAD_WITH_ALTERED_SEARCH_PATH, "Q97B");
    q97_dep_case("plain_c", "ALT\\Q97C.DLL", 0, "Q90D20");
    q97_dep_case("alt_c", "ALT\\Q97C.DLL", LOAD_WITH_ALTERED_SEARCH_PATH, "Q90D20");
}

/* Q90D05's DllMain loads the bare Q90NST.DLL, which lies beside it only. */
static void q97_nest_case(const char *label, DWORD flags)
{
    HMODULE module;

    SetEnvironmentVariableA("Q90NEST", "05:Q90NST.DLL");
    module = q97_load_line(label, q97_at(0, "N\\Q90D05.DLL"), NULL, flags);
    probe_start("nest");
    probe_str("c", label);
    probe_u32("ran", q90_share != NULL ? q90_share->nest_done : 0);
    if (q90_share != NULL && q90_share->nest_done != 0) {
        probe_u32("r", q90_share->nest_answer);
        q97_err("err", q90_share->nest_error == 0xDEAD ? Q97_SENTINEL : q90_share->nest_error);
        probe_str("path", q90_share->nest_answer != 0 ? q97_subst(q90_share->directory) : "-");
    }
    probe_end();
    q97_order_lines(label);
    if (module != NULL) {
        q97_free_line(label, module, "Q90NST");
    }
    SetEnvironmentVariableA("Q90NEST", NULL);
}

/* LoadLibraryExA's flags that this kernel does not know, and two that hold DONT_RESOLVE. */
#define Q97_FLAG_CASES 9

static const DWORD q97_flag_cases[Q97_FLAG_CASES] = {0x00000004UL, 0x00000010UL, 0x00000020UL,
                                                     0x00000100UL, 0x00001000UL, 0x00010000UL,
                                                     0x80000000UL, 0x00000003UL, 0x00000009UL};

/* The load jobs a child makes, /q97job's value. */
#define Q97_JOB_DONT 0x01
#define Q97_JOB_FLAGS 0x10
#define Q97_JOB_HANDLE 0x20
#define Q97_JOB_BOGUS 0x21
#define Q97_JOB_EMPTY 0x22

#define Q97_STEP_LOAD 1
#define Q97_STEP_FREE 2

/* The DLLs' attaches and detaches since the block was cleared, two hex digits each. */
static void q97_step_events(Q97Step *step)
{
    DWORD count = q90_share->count < 7 ? q90_share->count : 7;
    DWORD index;

    for (index = 0; index < count; index++) {
        BYTE event = q90_share->order[index];
        const char *digits = q97_hex2((BYTE) (event & 0x7F));
        char *list = (event & 0x80) != 0 ? step->detach : step->attach;
        DWORD *used = (event & 0x80) != 0 ? &step->detaches : &step->attaches;

        list[*used * 2] = digits[0];
        list[*used * 2 + 1] = digits[1];
        (*used)++;
        list[*used * 2] = '\0';
    }
}

static HMODULE q97_job_load(DWORD index, const char *path, HANDLE file, DWORD flags,
                            const char *name, int plain)
{
    Q97Step *step = &q97_share->steps[index];
    HMODULE module;

    q97_share->stage = index + 1;
    probe_zero(q90_share, sizeof(*q90_share));
    SetLastError(Q97_SENTINEL);
    module = plain ? LoadLibraryA(path) : LoadLibraryExA(path, file, flags);
    step->error = GetLastError();
    step->kind = Q97_STEP_LOAD;
    step->answer = (DWORD) module;
    q97_step_events(step);
    if (name != NULL) {
        step->held = GetModuleHandleA(name) != NULL;
    }
    if (module != NULL && ((DWORD) module & 1) == 0) {
        q97_module_info(module, name, step->iat, step->dep, &step->exported);
    }
    step->done = 1;
    return module;
}

static void q97_job_free(DWORD index, HMODULE module, const char *name)
{
    Q97Step *step = &q97_share->steps[index];

    q97_share->stage = index + 1;
    probe_zero(q90_share, sizeof(*q90_share));
    SetLastError(Q97_SENTINEL);
    step->answer = (DWORD) FreeLibrary(module);
    step->error = GetLastError();
    step->kind = Q97_STEP_FREE;
    q97_step_events(step);
    if (name != NULL) {
        step->held = GetModuleHandleA(name) != NULL;
    }
    step->done = 1;
}

/*
 * A load job in a child of its own: a DLL whose imports DONT_RESOLVE left
 * unbound faults if its DllMain runs at a later load or at FreeLibrary, and a
 * flag no one knows, or a file handle, may do anything.
 */
static void q97_load_job(DWORD job)
{
    const char *path;
    HMODULE first;
    HMODULE second;
    HANDLE file;

    q97_share_open();
    q90_share_open();
    if (q97_share == NULL || q90_share == NULL) {
        ExitProcess(Q97_CODE | 0x4EF);
    }
    q97_work = Q97_LOAD_WORK;
    path = q97_at(0, job == Q97_JOB_DONT ? "D\\Q90D11.DLL" : "D\\Q90D12.DLL");
    if (job == Q97_JOB_DONT) {
        first = q97_job_load(0, path, NULL, DONT_RESOLVE_DLL_REFERENCES, "Q90D11", 0);
        if (first != NULL) {
            second = q97_job_load(1, path, NULL, 0, "Q90D11", 1);
            if (second != NULL) {
                q97_job_free(2, second, "Q90D11");
            }
            q97_job_free(3, first, "Q90D11");
        }
    } else if (job >= Q97_JOB_FLAGS && job < Q97_JOB_FLAGS + Q97_FLAG_CASES) {
        first = q97_job_load(0, path, NULL, q97_flag_cases[job - Q97_JOB_FLAGS], "Q90D12", 0);
        if (first != NULL) {
            q97_job_free(1, first, "Q90D12");
        }
    } else if (job == Q97_JOB_HANDLE || job == Q97_JOB_BOGUS) {
        file = job == Q97_JOB_BOGUS ? (HANDLE) 0x1234
                                    : CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                                                  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file == INVALID_HANDLE_VALUE) {
            ExitProcess(Q97_CODE | 0x4FE);
        }
        first = q97_job_load(0, path, file, 0, "Q90D12", 0);
        if (first != NULL) {
            q97_job_free(1, first, "Q90D12");
        }
    } else if (job == Q97_JOB_EMPTY) {
        first = q97_job_load(0, "", NULL, 0, NULL, 0);
        if (first != NULL) {
            q97_job_free(1, first, NULL);
        }
    }
    ExitProcess(Q97_CODE | 0x400 | job);
}

/* A load job run, and what each of its steps left in the shared block. */
static void q97_job_run(const char *label, DWORD job)
{
    HANDLE process;
    DWORD code;
    DWORD index;

    q97_share->stage = 0;
    probe_zero(q97_share->steps, sizeof(q97_share->steps));
    process = q97_kid_start(Q97_JOB, job);
    code = q97_kid_end(process, Q97_WAIT_MS);
    probe_start("job");
    probe_str("c", label);
    probe_set("r", process);
    probe_hex("code", code);
    probe_u32("stage", q97_share->stage);
    probe_end();
    for (index = 0; index < Q97_STEPS; index++) {
        const Q97Step *step = &q97_share->steps[index];

        if (!step->done) {
            continue;
        }
        probe_start("step");
        probe_str("c", label);
        probe_u32("i", index);
        if (step->kind == Q97_STEP_LOAD) {
            probe_str("op", "load");
            probe_set("r", (const void *) step->answer);
            if (step->answer != 0) {
                probe_u32("odd", (step->answer & 1) != 0);
                probe_u32("same", step->answer == q97_share->steps[0].answer);
            }
        } else {
            probe_str("op", "free");
            probe_s32("r", (long) step->answer);
        }
        q97_err("err", step->error);
        probe_u32("held", step->held);
        probe_end();
        probe_start("stepe");
        probe_str("c", label);
        probe_u32("i", index);
        probe_str("a", step->attaches != 0 ? step->attach : "-");
        probe_str("d", step->detaches != 0 ? step->detach : "-");
        probe_end();
        if (step->iat[0] != '\0') {
            probe_start("stepm");
            probe_str("c", label);
            probe_u32("i", index);
            probe_u32("ex", step->exported);
            probe_str("iat", step->iat);
            probe_str("dep", step->dep);
            probe_end();
        }
    }
}

static void q97_load_jobs(void)
{
    char label[12];
    DWORD index;

    q97_phase("dont");
    q97_job_run("dont", Q97_JOB_DONT);
    q97_phase("flags");
    for (index = 0; index < Q97_FLAG_CASES; index++) {
        if (q97_late("flags")) {
            break;
        }
        lstrcpyA(label, "f");
        probe_format_hex(label, 1, q97_flag_cases[index]);
        q97_job_run(label, Q97_JOB_FLAGS + index);
    }
    q97_phase("file");
    if (!q97_late("file")) {
        q97_job_run("handle", Q97_JOB_HANDLE);
        q97_job_run("bogus", Q97_JOB_BOGUS);
        q97_job_run("empty", Q97_JOB_EMPTY);
    }
}

/* ---- Q97LOAD3: a view written back at a real fault --------------------------------------- */

/* A file of 8192 bytes in the work folder: "ABC..." in its first page, "abc..." after. */
static void q97_make_file(const char *name)
{
    static BYTE page[Q97_PAGE];
    HANDLE file;
    DWORD written;
    DWORD index;
    DWORD round;

    q97_remove(q97_at(3, name));
    file = CreateFileA(q97_at(3, name), GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    for (round = 0; round < 2; round++) {
        for (index = 0; index < Q97_PAGE; index++) {
            page[index] = (BYTE) ((round == 0 ? 'A' : 'a') + (round * Q97_PAGE + index) % 26);
        }
        written = 0;
        WriteFile(file, page, Q97_PAGE, &written, NULL);
    }
    CloseHandle(file);
}

static void q97_file_byte(const char *label, const char *name, DWORD offset)
{
    HANDLE file = CreateFileA(q97_at(3, name), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD error = GetLastError();
    BYTE value = 0;
    DWORD got = 0;

    if (file != INVALID_HANDLE_VALUE) {
        SetFilePointer(file, (LONG) offset, NULL, FILE_BEGIN);
        ReadFile(file, &value, 1, &got, NULL);
        CloseHandle(file);
    }
    probe_start("fb");
    probe_str("c", label);
    probe_str("b", got == 1 ? q97_hex2(value) : "none");
    if (file == INVALID_HANDLE_VALUE) {
        probe_u32("err", error);
    }
    probe_end();
}

/* The child: a view of KIDn.DAT written on both pages, then the end @p role asks for. */
static void q97_map_child(DWORD role)
{
    HANDLE file;
    HANDLE mapping = NULL;
    BYTE *view = NULL;
    BYTE *reserved;
    char name[16];

    q97_share_open();
    if (q97_share == NULL || role < 1 || role > 3) {
        ExitProcess(Q97_CODE | 0x6EF);
    }
    q97_work = Q97_LOAD_WORK;
    lstrcpyA(name, "KIDx.DAT");
    name[3] = (char) ('0' + role);
    file = CreateFileA(q97_at(3, name), GENERIC_READ | GENERIC_WRITE,
                       FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        mapping = CreateFileMappingA(file, NULL, PAGE_READWRITE, 0, 0, NULL);
    }
    if (mapping != NULL) {
        view = (BYTE *) MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0);
    }
    /* B, R or E: none is the file's own byte at 10 ('K') or at 4106 ('y'). */
    if (view != NULL) {
        view[10] = (BYTE) "-BRE"[role];
        view[Q97_PAGE + 10] = (BYTE) "-BRE"[role];
    }
    reserved = (BYTE *) VirtualAlloc(NULL, Q97_PAGE, MEM_RESERVE, PAGE_READWRITE);
    *(volatile DWORD *) &q97_share->map_ready = view != NULL ? 1 : 2;
    if (role == 1) {
        DebugBreak();
    }
    if (role == 2 && reserved != NULL) {
        *(volatile DWORD *) reserved = 0x97;
    }
    ExitProcess(Q97_CODE | 0x690 | role);
}

static void q97_fault_case(const char *label, DWORD role)
{
    char name[16];
    char tag[16];
    HANDLE process;
    DWORD code;
    DWORD error;
    BOOL deleted;
    int ready;

    lstrcpyA(name, "KIDx.DAT");
    name[3] = (char) ('0' + role);
    q97_make_file(name);
    q97_share->map_ready = 0;
    process = q97_kid_start(Q97_MAPKID, role);
    ready = process != NULL && q97_flag_wait(&q97_share->map_ready, 5000);
    code = q97_kid_end(process, Q97_WAIT_MS);
    probe_start("fk");
    probe_str("c", label);
    probe_set("r", process);
    probe_u32("ready", (DWORD) ready);
    probe_u32("view", q97_share->map_ready == 1);
    probe_hex("code", code);
    probe_end();
    lstrcpyA(tag, label);
    lstrcatA(tag, "_p0");
    q97_file_byte(tag, name, 10);
    lstrcpyA(tag, label);
    lstrcatA(tag, "_p1");
    q97_file_byte(tag, name, Q97_PAGE + 10);
    q97_arm();
    deleted = DeleteFileA(q97_at(3, name));
    error = GetLastError();
    probe_start("fdel");
    probe_str("c", label);
    probe_s32("r", deleted);
    q97_err("err", error);
    probe_end();
}

static void q97_load3(void)
{
    int d11;
    int d12;
    int patched_a;
    int patched_c;
    int b;
    int c20;
    int n05;
    int nst;

    q97_work = Q97_LOAD_WORK;
    if (!q97_work_make()) {
        return;
    }
    q90_share_open();
    probe_check(q90_share != NULL, "Q90SHARE");
    CreateDirectoryA(q97_at(0, "D"), NULL);
    CreateDirectoryA(q97_at(0, "ALT"), NULL);
    CreateDirectoryA(q97_at(0, "N"), NULL);
    d11 = CopyFileA(q97_in_bin(1, "Q90D11.DLL"), q97_at(0, "D\\Q90D11.DLL"), FALSE) != 0;
    d12 = CopyFileA(q97_in_bin(1, "Q90D12.DLL"), q97_at(0, "D\\Q90D12.DLL"), FALSE) != 0;
    patched_a = q97_patch(q97_at(0, "ALT\\Q97A.DLL"), "Q97B.DLL");
    patched_c = q97_patch(q97_at(0, "ALT\\Q97C.DLL"), "Q90D20.DLL");
    b = CopyFileA(q97_in_bin(1, "Q90D20.DLL"), q97_at(0, "ALT\\Q97B.DLL"), FALSE) != 0;
    c20 = CopyFileA(q97_in_bin(1, "Q90D20.DLL"), q97_at(0, "ALT\\Q90D20.DLL"), FALSE) != 0;
    n05 = CopyFileA(q97_in_bin(1, "Q90D05.DLL"), q97_at(0, "N\\Q90D05.DLL"), FALSE) != 0;
    nst = CopyFileA(q97_in_bin(1, "Q90D19.DLL"), q97_at(0, "N\\Q90NST.DLL"), FALSE) != 0;
    probe_start("lset");
    probe_u32("d11", (DWORD) d11);
    probe_u32("d12", (DWORD) d12);
    probe_u32("a", (DWORD) patched_a);
    probe_u32("c", (DWORD) patched_c);
    probe_u32("b", (DWORD) b);
    probe_u32("d20", (DWORD) c20);
    probe_u32("n05", (DWORD) n05);
    probe_u32("nst", (DWORD) nst);
    probe_u32("bin20", GetFileAttributesA(q97_in_bin(1, "Q90D20.DLL")) != 0xFFFFFFFF);
    probe_end();
    if (q90_share != NULL) {
        if (patched_a && patched_c && b && c20 && !q97_late("dep")) {
            q97_load_deps();
        }
        if (n05 && nst && !q97_late("nest")) {
            q97_phase("nest");
            q97_nest_case("nest_alt", LOAD_WITH_ALTERED_SEARCH_PATH);
            q97_nest_case("nest_plain", 0);
        }
        if (d11 && d12 && !q97_late("jobs")) {
            q97_load_jobs();
        }
    }
    q97_phase("fault");
    if (!q97_late("fault")) {
        q97_fault_case("brk", 1);
        q97_fault_case("resv", 2);
        q97_fault_case("exit", 3);
    }
    q97_phase("cleanup");
    q97_work_clean();
}

/* ---- Q97HUNG: SMTO_ABORTIFHUNG with a hung window on the screen --------------------------- */

#define Q97_HUNG_SENDS 8
#define Q97_H_HID 0
#define Q97_H_VIS 1
#define Q97_H_FGK 2
#define Q97_H_LONG 3

typedef struct Q97HungSend
{
    DWORD at;
    UINT flags;
    DWORD timeout;
    DWORD sent;
    DWORD answer;
    DWORD result;
    DWORD error;
    DWORD elapsed;
} Q97HungSend;

static const char *const q97_hung_names[Q97_HUNG_KIDS] = {"hid", "vis", "fgk", "vlong"};
static Q97HungSend q97_hung_sends[Q97_HUNG_KIDS][Q97_HUNG_SENDS];
static DWORD q97_hung_counts[Q97_HUNG_KIDS];
static DWORD q97_hung_kind;

static LRESULT CALLBACK q97_hung_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == Q97_PING && q97_share != NULL) {
        Q97HungKid *kid = &q97_share->hung[q97_hung_kind];

        if (kid->late == 0) {
            kid->first = (DWORD) wparam;
        }
        kid->late++;
        return (LRESULT) (0x9700 + wparam);
    }
    if (message == Q97_POSTED && q97_share != NULL) {
        q97_share->hung[q97_hung_kind].posts++;
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* A window, half a second of looking at its queue, then 13.5 s of not looking at it. */
static void q97_hung_kid(DWORD kind)
{
    char title[16];
    Q97HungKid *kid;
    HWND window;
    MSG message;
    DWORD start;

    if (kind >= Q97_HUNG_KIDS) {
        ExitProcess(Q97_CODE | 0x3EE);
    }
    q97_hung_kind = kind;
    kid = &q97_share->hung[kind];
    q97_register(Q97_HUNG_CLASS, q97_hung_proc);
    lstrcpyA(title, "Q97 hung ");
    lstrcatA(title, q97_hung_names[kind]);
    window = CreateWindowA(Q97_HUNG_CLASS, title, WS_OVERLAPPEDWINDOW, 20 + 150 * (long) kind, 300,
                           140, 100, NULL, NULL, q97_instance, NULL);
    if (window == NULL) {
        ExitProcess(Q97_CODE | 0x3EF);
    }
    if (kind == Q97_H_FGK) {
        ShowWindow(window, SW_SHOWNORMAL);
        SetForegroundWindow(window);
    } else if (kind != Q97_H_HID) {
        ShowWindow(window, SW_SHOWNOACTIVATE);
    }
    UpdateWindow(window);
    for (start = GetTickCount(); GetTickCount() - start < 500;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        Sleep(20);
    }
    kid->window = (DWORD) window;
    kid->visible = IsWindowVisible(window) != 0;
    kid->t0 = GetTickCount();
    *(volatile DWORD *) &kid->ready = 1;
    Sleep(Q97_HUNG_MS);
    for (start = GetTickCount(); GetTickCount() - start < 1500;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        Sleep(20);
    }
    DestroyWindow(window);
    ExitProcess(Q97_CODE | 0x300 | (kid->late & 0xFF));
}

static void q97_hung_plan(void)
{
    static const DWORD at[Q97_HUNG_SENDS] = {300, 2500, 4200, 5600, 7000, 8400, 9800, 11200};
    static const UINT flags[Q97_HUNG_SENDS] = {
        SMTO_ABORTIFHUNG, SMTO_NORMAL, SMTO_ABORTIFHUNG, SMTO_ABORTIFHUNG,
        SMTO_ABORTIFHUNG, SMTO_NORMAL, SMTO_ABORTIFHUNG, SMTO_ABORTIFHUNG | SMTO_BLOCK};
    DWORD kind;
    DWORD index;

    probe_zero(q97_hung_sends, sizeof(q97_hung_sends));
    for (kind = 0; kind < Q97_H_LONG; kind++) {
        for (index = 0; index < Q97_HUNG_SENDS; index++) {
            q97_hung_sends[kind][index].at = at[index];
            q97_hung_sends[kind][index].flags = flags[index];
            q97_hung_sends[kind][index].timeout = 1000;
        }
        q97_hung_counts[kind] = Q97_HUNG_SENDS;
    }
    /* One send that outlasts the 5 s Windows calls hung, made before the receiver stopped. */
    q97_hung_sends[Q97_H_LONG][0].at = 300;
    q97_hung_sends[Q97_H_LONG][0].flags = SMTO_ABORTIFHUNG;
    q97_hung_sends[Q97_H_LONG][0].timeout = 12000;
    q97_hung_counts[Q97_H_LONG] = 1;
}

static DWORD WINAPI q97_hung_sender(LPVOID parameter)
{
    DWORD kind = (DWORD) parameter;
    const Q97HungKid *kid = &q97_share->hung[kind];
    HWND window = (HWND) kid->window;
    MSG message;
    DWORD index;
    DWORD start;

    /* The thread's queue first, so that no send is its first USER call (Q91SEND's err=0). */
    PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE);
    for (index = 0; index < q97_hung_counts[kind]; index++) {
        Q97HungSend *send = &q97_hung_sends[kind][index];

        while (GetTickCount() - kid->t0 < send->at) {
            Sleep(10);
        }
        send->sent = GetTickCount() - kid->t0;
        send->result = Q97_KEPT;
        SetLastError(Q97_SENTINEL);
        start = GetTickCount();
        send->answer = (DWORD) SendMessageTimeoutA(window, Q97_PING, (WPARAM) index, 0, send->flags,
                                                   send->timeout, &send->result);
        send->error = GetLastError();
        send->elapsed = GetTickCount() - start;
    }
    return 0;
}

static const char *q97_result_kind(DWORD value)
{
    if (value == Q97_KEPT) {
        return "kept";
    }
    if (value == 0) {
        return "zero";
    }
    return value >= 0x9700 && value < 0x9710 ? "answer" : "other";
}

static void q97_hung(void)
{
    static const DWORD order[Q97_HUNG_KIDS] = {Q97_H_HID, Q97_H_VIS, Q97_H_LONG, Q97_H_FGK};
    HANDLE processes[Q97_HUNG_KIDS];
    HANDLE threads[Q97_HUNG_KIDS];
    HWND front = NULL;
    DWORD ready[Q97_HUNG_KIDS];
    DWORD codes[Q97_HUNG_KIDS];
    DWORD posted = 0;
    DWORD keyed = 0;
    DWORD front1 = 0;
    DWORD kind;
    DWORD index;
    DWORD id;
    BYTE scan = (BYTE) MapVirtualKeyA(VK_SHIFT, 0);

    q97_phase("kids");
    q97_hung_plan();
    /* Each child's sends are timed from its own stop, so its sender starts as soon as it stops. */
    for (index = 0; index < Q97_HUNG_KIDS; index++) {
        kind = order[index];
        processes[kind] = q97_kid_start(Q97_KID, Q97_ROLE_HUNG | kind);
        ready[kind] = processes[kind] != NULL && q97_flag_wait(&q97_share->hung[kind].ready, 5000);
        threads[kind] =
            ready[kind] ? CreateThread(NULL, 0, q97_hung_sender, (LPVOID) kind, 0, &id) : NULL;
    }
    /* The window in front (started last) gets a posted message and a key it will not look at. */
    if (ready[Q97_H_FGK]) {
        const Q97HungKid *kid = &q97_share->hung[Q97_H_FGK];

        while (GetTickCount() - kid->t0 < 200) {
            Sleep(10);
        }
        posted = (DWORD) PostMessageA((HWND) kid->window, Q97_POSTED, 0, 0);
        front = GetForegroundWindow();
        if (front == (HWND) kid->window) {
            keybd_event(VK_SHIFT, scan, 0, 0);
            keybd_event(VK_SHIFT, scan, KEYEVENTF_KEYUP, 0);
            keyed = 1;
        }
        while (GetTickCount() - kid->t0 < 1000) {
            Sleep(10);
        }
        front1 = GetForegroundWindow() == (HWND) kid->window;
    }
    for (kind = 0; kind < Q97_HUNG_KIDS; kind++) {
        probe_start("hk");
        probe_str("k", q97_hung_names[kind]);
        probe_set("r", processes[kind]);
        probe_u32("ready", ready[kind]);
        probe_u32("vis", q97_share->hung[kind].visible);
        probe_set("snd", threads[kind]);
        probe_end();
    }
    probe_start("fgk");
    probe_u32("fg", front != NULL && front == (HWND) q97_share->hung[Q97_H_FGK].window);
    probe_u32("key", keyed);
    probe_u32("post", posted);
    probe_u32("fg1", front1);
    probe_end();
    q97_phase("sends");
    for (kind = 0; kind < Q97_HUNG_KIDS; kind++) {
        if (threads[kind] != NULL) {
            WaitForSingleObject(threads[kind], 20000);
            CloseHandle(threads[kind]);
        }
    }
    for (kind = 0; kind < Q97_HUNG_KIDS; kind++) {
        codes[kind] = q97_kid_end(processes[kind], 10000);
    }
    for (kind = 0; kind < Q97_HUNG_KIDS; kind++) {
        for (index = 0; ready[kind] && index < q97_hung_counts[kind]; index++) {
            const Q97HungSend *send = &q97_hung_sends[kind][index];

            probe_start("smto");
            probe_str("k", q97_hung_names[kind]);
            probe_u32("i", index);
            probe_u32("fl", send->flags);
            probe_u32("to", q97_bucket(send->timeout));
            probe_u32("at", q97_bucket(send->sent));
            probe_hex("r", send->answer);
            probe_str("res", q97_result_kind(send->result));
            q97_err("err", send->error);
            probe_u32("el", q97_bucket(send->elapsed));
            probe_end();
        }
        probe_start("woke");
        probe_str("k", q97_hung_names[kind]);
        probe_hex("code", codes[kind]);
        probe_u32("late", q97_share->hung[kind].late);
        probe_u32("first", q97_share->hung[kind].first);
        probe_u32("posts", q97_share->hung[kind].posts);
        probe_end();
    }
}

/* ---- Q97SHEX: ShellExecuteA's limit, three program paths --------------------------------- */

#define Q97_SHEX_PATHS 3

/* The three copies' paths into q97_paths[0..2]: this program, C:\'s copy, the deep copy. */
static void q97_shex_paths(void)
{
    DWORD level;

    lstrcpyA(q97_paths[0], q97_self);
    lstrcpyA(q97_paths[1], Q97_ROOT_COPY);
    lstrcpyA(q97_paths[2], Q97_SHEX_WORK);
    for (level = 0; level < Q97_DEEP_LEVELS; level++) {
        lstrcatA(q97_paths[2], Q97_DEEP);
    }
    lstrcatA(q97_paths[2], "\\Q97S.EXE");
}

/* The parameters: /q97len, the sequence number, then digits up to @p length characters. */
static DWORD q97_build_params(DWORD length, DWORD seq, DWORD *sum)
{
    DWORD used;
    DWORD index;

    lstrcpyA(q97_line, Q97_LEN " ");
    used = probe_format_hex(q97_line, (DWORD) lstrlenA(q97_line), seq);
    q97_line[used++] = ' ';
    while (used < length && used + 1 < sizeof(q97_line)) {
        q97_line[used] = (char) ('0' + used % 10);
        used++;
    }
    q97_line[used] = '\0';
    *sum = 0;
    for (index = 0; index < used; index++) {
        *sum += (BYTE) q97_line[index];
    }
    return used;
}

/* The reporter: what its command line is, from /q97len on too. */
static void q97_reporter(void)
{
    const char *command = GetCommandLineA();
    const char *word = NULL;
    DWORD sum = 0;
    DWORD part = 0;
    DWORD length;
    DWORD start;
    DWORD index;

    q97_share_open();
    if (q97_share == NULL || command == NULL) {
        ExitProcess(Q97_CODE | 0x5EF);
    }
    for (length = 0; command[length] != '\0'; length++) {
        if (word == NULL && q97_starts(command + length, Q97_LEN) != 0) {
            word = command + length;
        }
    }
    for (index = 0; word != NULL && word[index] != '\0'; index++) {
        sum += (BYTE) word[index];
        part++;
    }
    q97_share->report_seq = probe_argument_hex(Q97_LEN);
    q97_share->report_length = length;
    q97_share->report_part = part;
    q97_share->report_sum = sum;
    start = length > 8 ? length - 8 : 0;
    for (index = 0; start + index < length; index++) {
        q97_share->report_tail[index] = command[start + index];
    }
    q97_share->report_tail[index] = '\0';
    /* Last, so that no one reads a block half written. */
    *(volatile DWORD *) &q97_share->report_ran = 1;
    ExitProcess(Q97_CODE | 0x51E);
}

/* A /q97try child: one ShellExecuteA, its answer left in the shared block. */
static void q97_try_child(DWORD value)
{
    Q97ShellExecute execute = NULL;
    HMODULE shell;
    DWORD sum;
    DWORD answer = 0;
    DWORD error;

    q97_share_open();
    if (q97_share == NULL) {
        ExitProcess(Q97_CODE | 0x7EF);
    }
    shell = LoadLibraryA("SHELL32.DLL");
    if (shell != NULL) {
        execute = (Q97ShellExecute) GetProcAddress(shell, "ShellExecuteA");
    }
    q97_shex_paths();
    q97_build_params(value & 0xFFFF, (value >> 16) & 0xFFF, &sum);
    q97_arm();
    if (execute != NULL) {
        answer = (DWORD) execute(NULL, "open", q97_paths[(value >> 28) % Q97_SHEX_PATHS], q97_line,
                                 NULL, SW_SHOWNORMAL);
    }
    error = GetLastError();
    if (answer > 32) {
        q97_flag_wait(&q97_share->report_ran, 4000);
    }
    q97_share->try_answer = answer;
    q97_share->try_error = error;
    *(volatile DWORD *) &q97_share->try_done = 1;
    ExitProcess(Q97_CODE | 0x77C);
}

static DWORD q97_shex_seq;

/* One call with parameters of @p length for path @p path; 1 when its program got them whole. */
static int q97_shex_try(DWORD path, DWORD length)
{
    DWORD seq = ++q97_shex_seq & 0xFFF;
    DWORD sum;
    DWORD part = q97_build_params(length, seq, &sum);
    HANDLE process;
    DWORD code;
    int ran;
    int whole;

    q97_share->try_done = 0;
    q97_share->try_answer = 0;
    q97_share->try_error = 0;
    q97_share->report_ran = 0;
    q97_share->report_seq = 0;
    q97_share->report_length = 0;
    q97_share->report_tail[0] = '\0';
    process = q97_kid_start(Q97_TRY, (path << 28) | (seq << 16) | length);
    code = q97_kid_end(process, Q97_WAIT_MS);
    ran = q97_share->report_ran != 0;
    whole = ran && q97_share->report_seq == seq && q97_share->report_part == part &&
            q97_share->report_sum == sum;
    probe_start("sx");
    probe_u32("p", path);
    probe_u32("len", length);
    if (!q97_share->try_done) {
        probe_str("r", "-");
        probe_hex("code", code);
    } else {
        if (q97_share->try_answer > 32) {
            probe_str("r", "big");
        } else {
            probe_u32("r", q97_share->try_answer);
        }
        q97_err("err", q97_share->try_error);
    }
    probe_u32("ran", (DWORD) ran);
    probe_u32("got", ran ? q97_share->report_length : 0);
    probe_u32("whole", (DWORD) whole);
    if (ran) {
        probe_str("tail", q97_share->report_tail);
    }
    probe_end();
    return whole;
}

/*
 * Lengths that tell the two limits apart for a path of @p length
 * characters: 489 and 490 for a limit on the parameters, and the two around
 * 515 minus the path for a limit on the whole line, the path quoted and
 * followed by a space; then a bisection if neither holds.
 */
static void q97_shex_path(DWORD path)
{
    DWORD length = (DWORD) lstrlenA(q97_paths[path]);
    DWORD candidates[4];
    DWORD ok = 0;
    DWORD fail = 0xFFFF;
    DWORD steps = 0;
    DWORD index;
    DWORD other;
    DWORD mid;

    candidates[0] = 489;
    candidates[1] = 490;
    candidates[2] = length < 515 ? 515 - length : 17;
    candidates[3] = length < 515 ? 516 - length : 18;
    for (index = 0; index < 4; index++) {
        for (other = 0; other < index; other++) {
            if (candidates[other] == candidates[index]) {
                break;
            }
        }
        if (other != index || q97_late("sx")) {
            continue;
        }
        if (q97_shex_try(path, candidates[index])) {
            ok = candidates[index] > ok ? candidates[index] : ok;
        } else if (candidates[index] < fail) {
            fail = candidates[index];
        }
    }
    while (ok != 0 && fail != 0xFFFF && ok < fail && fail - ok > 1 && steps < 8 &&
           !q97_late("sxbisect")) {
        mid = ok + (fail - ok) / 2;
        if (q97_shex_try(path, mid)) {
            ok = mid;
        } else {
            fail = mid;
        }
        steps++;
    }
    probe_start("sxmax");
    probe_u32("p", path);
    probe_u32("plen", length);
    probe_u32("ok", ok);
    probe_u32("fail", fail);
    probe_u32("steps", steps);
    probe_end();
}

static void q97_shex(void)
{
    char folder[MAX_PATH];
    DWORD level;
    DWORD path;
    int root;
    int deep;

    q97_work = Q97_SHEX_WORK;
    q97_remove(Q97_ROOT_COPY);
    if (!q97_work_make()) {
        return;
    }
    q97_shex_paths();
    lstrcpyA(folder, Q97_SHEX_WORK);
    for (level = 0; level < Q97_DEEP_LEVELS; level++) {
        lstrcatA(folder, Q97_DEEP);
        CreateDirectoryA(folder, NULL);
    }
    root = CopyFileA(q97_self, q97_paths[1], FALSE) != 0;
    deep = CopyFileA(q97_self, q97_paths[2], FALSE) != 0;
    probe_start("sxset");
    probe_u32("root", (DWORD) root);
    probe_u32("deep", (DWORD) deep);
    probe_u32("l0", (DWORD) lstrlenA(q97_paths[0]));
    probe_u32("l1", (DWORD) lstrlenA(q97_paths[1]));
    probe_u32("l2", (DWORD) lstrlenA(q97_paths[2]));
    probe_u32("bin", lstrcmpiA(q97_bin, "C:\\W95T\\OUT\\BIN") == 0);
    probe_end();
    /* Whatever a reporter is handed, it reports, even a line that lost its word. */
    SetEnvironmentVariableA(Q97_ROLE, "L");
    for (path = 0; path < Q97_SHEX_PATHS; path++) {
        if ((path == 1 && !root) || (path == 2 && !deep)) {
            continue;
        }
        q97_phase(path == 0 ? "self" : (path == 1 ? "root" : "deep"));
        q97_shex_path(path);
    }
    SetEnvironmentVariableA(Q97_ROLE, NULL);
    q97_phase("cleanup");
    /* A reporter may still be on its way out of a copy. */
    for (level = 0; level < 10 && GetFileAttributesA(Q97_ROOT_COPY) != 0xFFFFFFFF; level++) {
        q97_remove(Q97_ROOT_COPY);
        Sleep(200);
    }
    Sleep(300);
    probe_start("restored");
    probe_u32("restored", GetFileAttributesA(Q97_ROOT_COPY) == 0xFFFFFFFF);
    probe_end();
    q97_work_clean();
}

/* ---- the entry ----------------------------------------------------------------------- */

/* A child of any role: never a line, always its own end. */
static void q97_kid(DWORD value)
{
    q97_share_open();
    if (q97_share == NULL) {
        ExitProcess(Q97_CODE | 0xEF);
    }
    switch (value & 0xFF00) {
    case Q97_ROLE_SERVER:
        q97_server();
        break;
    case Q97_ROLE_SENDER:
        q97_sender(value & 0xFF);
        break;
    case Q97_ROLE_HUNG:
        q97_hung_kid(value & 0xFF);
        break;
    default:
        break;
    }
    ExitProcess(Q97_CODE | 0xFF);
}

static void q97_names_of_self(void)
{
    DWORD length = GetModuleFileNameA(NULL, q97_self, MAX_PATH);
    DWORD last = 0;
    DWORD index;

    if (length == 0 || length >= MAX_PATH) {
        q97_self[0] = '\0';
        length = 0;
    }
    for (index = 0; index < length; index++) {
        if (q97_self[index] == '\\') {
            last = index;
        }
    }
    for (index = 0; index < last; index++) {
        q97_bin[index] = q97_self[index];
    }
    q97_bin[last] = '\0';
}

static int q97_role_is(const char *wanted)
{
    char role[8];

    probe_zero(role, sizeof(role));
    return GetEnvironmentVariableA(Q97_ROLE, role, sizeof(role)) != 0 &&
           lstrcmpA(role, wanted) == 0;
}

static const Q97Mode q97_modes[] = {
    {"/send2", Q97_SEND_ID, q97_send2}, {"/thumb", Q97_THUMB_ID, q97_thumb_mode},
    {"/dde2", Q97_DDE_ID, q97_dde},     {"/load3", Q97_LOAD_ID, q97_load3},
    {"/hung", Q97_HUNG_ID, q97_hung},   {"/shex", Q97_SHEX_ID, q97_shex},
};

void w95t_entry(void)
{
    char depth[8];
    const Q97Mode *mode = &q97_modes[0];
    DWORD index;

    probe_no_fault_box();
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q97_instance = GetModuleHandleA(NULL);
    q97_names_of_self();
    if (probe_has_argument(Q97_KID)) {
        q97_kid(probe_argument_hex(Q97_KID));
    }
    if (probe_has_argument(Q97_TRY)) {
        q97_try_child(probe_argument_hex(Q97_TRY));
    }
    if (probe_has_argument(Q97_MAPKID)) {
        q97_map_child(probe_argument_hex(Q97_MAPKID));
    }
    if (probe_has_argument(Q97_JOB)) {
        q97_load_job(probe_argument_hex(Q97_JOB));
    }
    if (probe_has_argument(Q97_LEN) || q97_role_is("L")) {
        q97_reporter();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q97_DEPTH, depth, sizeof(depth)) != 0) {
        /* Started again without its word: never run the probe twice. */
        ExitProcess(Q97_CODE | 0xEE);
    }
    SetEnvironmentVariableA(Q97_DEPTH, "1");
    for (index = 0; index < sizeof(q97_modes) / sizeof(q97_modes[0]); index++) {
        if (probe_has_argument(q97_modes[index].word)) {
            mode = &q97_modes[index];
            break;
        }
    }
    probe_begin(mode->id);
    probe_in_init(mode->id);
    q97_started = GetTickCount();
    probe_env("start");
    q97_share_open();
    probe_check(q97_share != NULL, "shared block");
    if (q97_share != NULL) {
        probe_zero(q97_share, sizeof(*q97_share));
        mode->run();
    }
    probe_env("end");
    probe_finish();
}
