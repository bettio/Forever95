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
 * The calls WinRAR 2.00 makes that this project's kernel did not answer yet,
 * as Windows 95 answers them. A windowed program; eight entries share it,
 * each with its own trace:
 *
 *   Q93WRAR (no word): DlgDirListA, and LB_DIR and CB_DIR sent as messages, over
 *     C:\W95T\TMP\Q93 (short, long and mixed-case names, read-only, hidden,
 *     system and archive files, two folders): WinRAR's own call (no path,
 *     drives only, no static), then each DDL_ flag, a path, a folder named
 *     with no wildcard, a folder that is not there, a list box that is not
 *     there and DDL_POSTMSGS. Each case prints the answer, the last error,
 *     the spec as the call left it, the static's text, the current folder
 *     and every item;
 *   Q93OEM (/oem): CharToOemA over bytes 1 to 255 in one string, in place,
 *     and with NULL, unreadable and read-only arguments;
 *   Q93THRD (/thread): EnumThreadWindows over windows of this thread (shown,
 *     hidden, owned, a child, a tool window), another thread's, a thread with
 *     none, thread 0 and a bad id, a callback that stops, the order after a
 *     window is raised; and EnumChildWindows(NULL);
 *   Q93PRIO (/prio): SetThreadPriority and GetThreadPriority over every value
 *     on the pseudo handle, a suspended thread's handle, an ended thread's
 *     and a bad one; SetPriorityClass and GetPriorityClass on this process and
 *     on a child (/q93wait) before and after it ends;
 *   Q93FEXE (/findexe): FindExecutableA for a text file, a long-named one, a
 *     program, a batch file, a file no class takes, one with no extension, a
 *     missing file and a missing folder, each by name in a folder and by full
 *     path, with the result buffer's leftovers and the current folder after;
 *   Q93DDE (/dde): the DDEML client WinRAR's installer uses, against no server
 *     and against two raw-DDE servers on threads of this program (which
 *     windows get WM_DDE_INITIATE, in what order, which ACK wins), executes
 *     acknowledged, refused, busy and late, a server that ends the
 *     conversation, the windows DDEML makes, the callback's notices,
 *     DdeGetLastError after each call, and Pack/Unpack/FreeDDElParam;
 *   Q93SHR (/share): GMEM_DDESHARE and private blocks' handles and addresses,
 *     and what a child (/q93kid) reads through each;
 *   Q93OPEN (/oldopen): GetOpenFileNameA with a template of the probe's own
 *     laid out as WinRAR's Extract options box (the standard ids, the file
 *     list, its edit and the types moved off the dialog, an edit and a check
 *     box of its own), a hook, the filter "_" and WinRAR's flags: what the
 *     hook sees, OK after a folder change, Cancel, and OK in the standard
 *     template.
 *
 * Every name this project's kernel may lack is taken with GetProcAddress, so
 * each entry runs there as soon as its own calls exist. A child never writes a
 * line, and only the first thread writes lines; the others leave what they saw
 * in arrays it prints. The work folders are removed in every outcome.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"
#include <commdlg.h>
#include <dde.h>
#include <ddeml.h>

#define Q93_DIR_ID "Q93WRAR"
#define Q93_OEM_ID "Q93OEM"
#define Q93_THREAD_ID "Q93THRD"
#define Q93_PRIO_ID "Q93PRIO"
#define Q93_FEXE_ID "Q93FEXE"
#define Q93_DDE_ID "Q93DDE"
#define Q93_SHARE_ID "Q93SHR"
#define Q93_OPEN_ID "Q93OPEN"

#define Q93_KID "/q93kid"
#define Q93_WAIT "/q93wait"
#define Q93_GO_EVENT "Q93GO"
#define Q93_SHARE_NAME "Q93SHARE"
#define Q93_DEPTH "Q93DEPTH"
#define Q93_CODE 0x93000000UL
#define Q93_SENTINEL 0x93939393UL

#define Q93_TMP "C:\\W95T\\TMP"
#define Q93_WORK "C:\\W95T\\TMP\\Q93"
#define Q93_FEXE_WORK "C:\\W95T\\TMP\\Q93F"
#define Q93_TEXT 300
#define Q93_ITEMS 64

#define Q93_MAIN_CLASS "W95T_Q93"
#define Q93_WINDOW_CLASS "W95T_Q93T"
#define Q93_SERVER_CLASS "W95T_Q93S"

/* The probe's own dialog templates (Q93WRAR.RC). */
#define Q93_DIR_DIALOG "Q93DIRS"
#define Q93_PATH_DIALOG "Q93XPATH"
#define Q93_LIST 101
#define Q93_STATIC 102
#define Q93_COMBO 103
#define Q93_PLAIN_LIST 104

/* The 1994 headers predate these. */
#ifndef BM_CLICK
#define BM_CLICK 0x00F5
#endif
#ifndef WS_EX_TOOLWINDOW
#define WS_EX_TOOLWINDOW 0x00000080L
#endif

typedef BOOL(WINAPI *Q93SetThreadPriority)(HANDLE thread, int priority);
typedef int(WINAPI *Q93GetThreadPriority)(HANDLE thread);
typedef BOOL(WINAPI *Q93SetPriorityClass)(HANDLE process, DWORD priority);
typedef DWORD(WINAPI *Q93GetPriorityClass)(HANDLE process);
typedef BOOL(WINAPI *Q93EnumThreadWindows)(DWORD thread, WNDENUMPROC callback, LPARAM data);
typedef BOOL(WINAPI *Q93EnumChildWindows)(HWND parent, WNDENUMPROC callback, LPARAM data);
typedef int(WINAPI *Q93DlgDirList)(HWND dialog, LPSTR spec, int list, int path, UINT flags);
typedef BOOL(WINAPI *Q93CharToOem)(LPCSTR source, LPSTR target);
typedef HINSTANCE(WINAPI *Q93FindExecutable)(LPCSTR file, LPCSTR directory, LPSTR result);
typedef UINT(WINAPI *Q93DdeInitialize)(LPDWORD instance, PFNCALLBACK callback, DWORD flags,
                                       DWORD reserved);
typedef HSZ(WINAPI *Q93DdeCreateStringHandle)(DWORD instance, LPCSTR text, int code_page);
typedef BOOL(WINAPI *Q93DdeFreeStringHandle)(DWORD instance, HSZ string);
typedef HCONV(WINAPI *Q93DdeConnect)(DWORD instance, HSZ service, HSZ topic, PCONVCONTEXT context);
typedef HDDEDATA(WINAPI *Q93DdeClientTransaction)(LPBYTE data, DWORD size, HCONV conversation,
                                                  HSZ item, UINT format, UINT type, DWORD timeout,
                                                  LPDWORD result);
typedef BOOL(WINAPI *Q93DdeFreeDataHandle)(HDDEDATA data);
typedef BOOL(WINAPI *Q93DdeDisconnect)(HCONV conversation);
typedef UINT(WINAPI *Q93DdeGetLastError)(DWORD instance);
typedef BOOL(WINAPI *Q93DdeUninitialize)(DWORD instance);
typedef DWORD(WINAPI *Q93DdeQueryString)(DWORD instance, HSZ string, LPSTR text, DWORD size,
                                         int code_page);
typedef LONG(WINAPI *Q93PackDDElParam)(UINT message, UINT low, UINT high);
typedef BOOL(WINAPI *Q93UnpackDDElParam)(UINT message, LONG packed, PUINT low, PUINT high);
typedef BOOL(WINAPI *Q93FreeDDElParam)(UINT message, LONG packed);

typedef struct Q93Mode
{
    const char *word;
    const char *id;
    void (*run)(void);
} Q93Mode;

static HINSTANCE q93_instance;
static const char *q93_id = Q93_DIR_ID;
static char q93_self[MAX_PATH];
static char q93_bin[MAX_PATH];
static char q93_text[Q93_TEXT];
static char q93_line[Q93_TEXT];
static HWND q93_main;
static DWORD q93_start;

/* ---- small helpers ----------------------------------------------------------------------- */

static FARPROC q93_proc(const char *dll, const char *name)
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

static void q93_absent(const char *name)
{
    probe_start("absent");
    probe_str("f", name);
    probe_end();
}

static void q93_copy(char *target, const char *source, DWORD size)
{
    DWORD index;

    for (index = 0; index + 1 < size && source[index] != '\0'; index++) {
        target[index] = source[index];
    }
    target[index] = '\0';
}

static DWORD q93_length(const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }
    return length;
}

static void q93_join(char *target, const char *folder, const char *name)
{
    DWORD length;

    q93_copy(target, folder, MAX_PATH);
    length = q93_length(target);
    if (length + 1 < MAX_PATH) {
        target[length] = '\\';
        target[length + 1] = '\0';
        length++;
    }
    q93_copy(target + length, name, MAX_PATH - length);
}

static int q93_same_prefix(const char *text, const char *prefix)
{
    DWORD index;

    for (index = 0; prefix[index] != '\0'; index++) {
        char a = text[index];
        char b = prefix[index];

        if (a >= 'a' && a <= 'z') {
            a = (char) (a - 'a' + 'A');
        }
        if (b >= 'a' && b <= 'z') {
            b = (char) (b - 'a' + 'A');
        }
        if (a != b) {
            return 0;
        }
    }
    return 1;
}

/*
 * A path as a line prints it: the work folder as "@" whatever its case, so
 * that a long work path still fits, with the rest of the path as it came.
 */
static void q93_path_text(const char *key, const char *path, const char *work)
{
    char shown[Q93_TEXT];
    DWORD work_length = q93_length(work);

    if (q93_same_prefix(path, work)) {
        shown[0] = '@';
        q93_copy(shown + 1, path + work_length, sizeof(shown) - 1);
    } else {
        q93_copy(shown, path, sizeof(shown));
    }
    probe_short_text(key, shown);
}

static void q93_hex_bytes(char *text, const BYTE *bytes, DWORD count)
{
    static const char digits[] = "0123456789ABCDEF";
    DWORD index;

    for (index = 0; index < count; index++) {
        text[2 * index] = digits[bytes[index] >> 4];
        text[2 * index + 1] = digits[bytes[index] & 15];
    }
    text[2 * count] = '\0';
}

static void q93_say(const char *tag, const char *key, const char *value)
{
    probe_start(tag);
    probe_str(key, value);
    probe_end();
}

/* Messages this thread has, dispatched, for at most @p ms. */
static void q93_pump(DWORD ms)
{
    DWORD start = GetTickCount();
    MSG message;

    do {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    } while (1);
}

/* A file of three bytes with the given attributes. */
static void q93_file(const char *folder, const char *name, DWORD attributes)
{
    char path[MAX_PATH];
    HANDLE file;
    DWORD written;

    q93_join(path, folder, name);
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        WriteFile(file, "q93", 3, &written, NULL);
        CloseHandle(file);
    }
    SetFileAttributesA(path, attributes);
}

static void q93_unfile(const char *folder, const char *name)
{
    char path[MAX_PATH];

    q93_join(path, folder, name);
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(path);
}

/* ---- the windows ------------------------------------------------------------------------- */

static LRESULT CALLBACK q93_main_procedure(HWND window, UINT message, WPARAM wparam,
                                           LPARAM lparam);
static LRESULT CALLBACK q93_window_procedure(HWND window, UINT message, WPARAM wparam,
                                             LPARAM lparam);
static LRESULT CALLBACK q93_server_procedure(HWND window, UINT message, WPARAM wparam,
                                             LPARAM lparam);

static void q93_register(const char *name, WNDPROC procedure)
{
    WNDCLASSA class_info;

    probe_zero(&class_info, sizeof(class_info));
    class_info.lpfnWndProc = procedure;
    class_info.hInstance = q93_instance;
    class_info.hCursor = LoadCursorA(NULL, IDC_ARROW);
    class_info.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    class_info.lpszClassName = name;
    RegisterClassA(&class_info);
}

static void q93_register_all(void)
{
    q93_register(Q93_MAIN_CLASS, q93_main_procedure);
    q93_register(Q93_WINDOW_CLASS, q93_window_procedure);
    q93_register(Q93_SERVER_CLASS, q93_server_procedure);
}

static HWND q93_make(const char *class_name, const char *title, DWORD style, DWORD ex_style,
                     HWND parent, long x, long y)
{
    return CreateWindowExA(ex_style, class_name, title, style, x, y, 160, 90, parent, NULL,
                           q93_instance, NULL);
}

static void q93_make_main(void)
{
    q93_main = q93_make(Q93_MAIN_CLASS, "Q93", WS_OVERLAPPEDWINDOW, 0, NULL, 20, 20);
    probe_name_window(q93_main, "main");
}

/* ---- Q93DIR: DlgDirListA, LB_DIR and CB_DIR ---------------------------------------------- */

typedef struct Q93DirCase
{
    const char *label;
    const char *spec;
    int list;
    int path;
    UINT flags;
} Q93DirCase;

/* WinRAR's own call first: no spec, drives only, no static (its Select drive box). */
static const Q93DirCase q93_dir_cases[] = {
    {"winrar", NULL, Q93_LIST, 0, DDL_DRIVES},
    {"null", NULL, Q93_LIST, Q93_STATIC, DDL_READWRITE},
    {"all", "*.*", Q93_LIST, Q93_STATIC, DDL_READWRITE},
    {"dirs", "*.*", Q93_LIST, Q93_STATIC, DDL_DIRECTORY},
    {"dirdrv", "*.*", Q93_LIST, Q93_STATIC, DDL_DIRECTORY | DDL_DRIVES},
    {"exdir", "*.*", Q93_LIST, Q93_STATIC, DDL_EXCLUSIVE | DDL_DIRECTORY},
    {"exdrv", "*.*", Q93_LIST, Q93_STATIC, DDL_EXCLUSIVE | DDL_DRIVES},
    {"attrs", "*.*", Q93_LIST, Q93_STATIC, DDL_READONLY | DDL_HIDDEN | DDL_SYSTEM | DDL_ARCHIVE},
    {"exhid", "*.*", Q93_LIST, Q93_STATIC, DDL_EXCLUSIVE | DDL_HIDDEN},
    {"exro", "*.*", Q93_LIST, Q93_STATIC, DDL_EXCLUSIVE | DDL_READONLY},
    {"txt", "*.TXT", Q93_LIST, Q93_STATIC, DDL_READWRITE},
    {"plain", "*.*", Q93_PLAIN_LIST, Q93_STATIC, DDL_DIRECTORY | DDL_DRIVES},
    {"path", "C:\\W95T\\TMP\\Q93\\SUB\\*.*", Q93_LIST, Q93_STATIC, DDL_DIRECTORY},
    {"bare", "C:\\W95T\\TMP\\Q93\\SUB", Q93_LIST, Q93_STATIC, DDL_DIRECTORY},
    {"nodir", "C:\\W95T\\TMP\\Q93\\NONE\\*.*", Q93_LIST, Q93_STATIC, DDL_READWRITE},
    {"noid", "*.*", 999, Q93_STATIC, DDL_DRIVES},
    {"nolist", "*.*", 0, Q93_STATIC, DDL_READWRITE},
    {"post", "*.*", Q93_LIST, Q93_STATIC, DDL_POSTMSGS | DDL_DIRECTORY},
};

typedef struct Q93DirMessage
{
    const char *label;
    int combo;
    UINT flags;
    const char *spec;
} Q93DirMessage;

static const Q93DirMessage q93_dir_messages[] = {
    {"lbdrv", 0, DDL_DRIVES, "*.*"},
    {"lbtxt", 0, DDL_READWRITE, "*.TXT"},
    {"lbexdir", 0, DDL_EXCLUSIVE | DDL_DIRECTORY, "*.*"},
    {"lbexdrv", 0, DDL_EXCLUSIVE | DDL_DRIVES, "*.*"},
    {"lbnone", 0, DDL_READWRITE, "*.ZZZ"},
    {"cbexdrv", 1, DDL_EXCLUSIVE | DDL_DRIVES, "*.*"},
    {"cbtxt", 1, DDL_READWRITE, "*.TXT"},
};

static HWND q93_dir_dialog;

static BOOL CALLBACK q93_dir_procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) dialog;
    (void) wparam;
    (void) lparam;
    return message == WM_INITDIALOG;
}

static void q93_dir_tree(int make)
{
    char sub[MAX_PATH];
    char long_folder[MAX_PATH];

    q93_join(sub, Q93_WORK, "SUB");
    q93_join(long_folder, Q93_WORK, "Long Folder");
    if (make) {
        CreateDirectoryA(Q93_TMP, NULL);
        CreateDirectoryA(Q93_WORK, NULL);
        CreateDirectoryA(sub, NULL);
        CreateDirectoryA(long_folder, NULL);
        q93_file(Q93_WORK, "A.TXT", FILE_ATTRIBUTE_ARCHIVE);
        q93_file(Q93_WORK, "B.DAT", FILE_ATTRIBUTE_NORMAL);
        q93_file(Q93_WORK, "mixed.Txt", FILE_ATTRIBUTE_ARCHIVE);
        q93_file(Q93_WORK, "Long File Name.txt", FILE_ATTRIBUTE_ARCHIVE);
        q93_file(Q93_WORK, "RO.TXT", FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_ARCHIVE);
        q93_file(Q93_WORK, "HID.TXT", FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_ARCHIVE);
        q93_file(Q93_WORK, "SYS.TXT", FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_ARCHIVE);
        q93_file(sub, "IN.TXT", FILE_ATTRIBUTE_ARCHIVE);
        return;
    }
    SetCurrentDirectoryA(Q93_TMP);
    q93_unfile(sub, "IN.TXT");
    q93_unfile(Q93_WORK, "A.TXT");
    q93_unfile(Q93_WORK, "B.DAT");
    q93_unfile(Q93_WORK, "mixed.Txt");
    q93_unfile(Q93_WORK, "Long File Name.txt");
    q93_unfile(Q93_WORK, "RO.TXT");
    q93_unfile(Q93_WORK, "HID.TXT");
    q93_unfile(Q93_WORK, "SYS.TXT");
    RemoveDirectoryA(sub);
    RemoveDirectoryA(long_folder);
    RemoveDirectoryA(Q93_WORK);
}

/* The tree as FindFirstFileA sees it, so that the trace says what was there. */
static void q93_dir_listing(void)
{
    WIN32_FIND_DATAA found;
    HANDLE search;
    char pattern[MAX_PATH];

    q93_join(pattern, Q93_WORK, "*.*");
    search = FindFirstFileA(pattern, &found);
    if (search == INVALID_HANDLE_VALUE) {
        q93_say("tree", "none", "1");
        return;
    }
    do {
        probe_start("tree");
        probe_short_text("n", found.cFileName);
        probe_short_text("s", found.cAlternateFileName);
        probe_hex("a", found.dwFileAttributes);
        probe_end();
    } while (FindNextFileA(search, &found));
    FindClose(search);
}

static void q93_items(const char *tag, const char *label, HWND list, int combo)
{
    LRESULT count;
    LRESULT index;

    if (list == NULL) {
        return;
    }
    count = SendMessageA(list, combo ? CB_GETCOUNT : LB_GETCOUNT, 0, 0);
    probe_start(tag);
    probe_str("c", label);
    probe_s32("n", (long) count);
    probe_end();
    for (index = 0; index < count && index < Q93_ITEMS; index++) {
        q93_text[0] = '\0';
        SendMessageA(list, combo ? CB_GETLBTEXT : LB_GETTEXT, (WPARAM) index, (LPARAM) q93_text);
        probe_start(tag);
        probe_str("c", label);
        probe_s32("i", (long) index);
        probe_short_text("t", q93_text);
        probe_end();
    }
}

static void q93_dir_reset(void)
{
    SetCurrentDirectoryA(Q93_WORK);
    SendMessageA(GetDlgItem(q93_dir_dialog, Q93_LIST), LB_RESETCONTENT, 0, 0);
    SendMessageA(GetDlgItem(q93_dir_dialog, Q93_PLAIN_LIST), LB_RESETCONTENT, 0, 0);
    SendMessageA(GetDlgItem(q93_dir_dialog, Q93_COMBO), CB_RESETCONTENT, 0, 0);
    SetDlgItemTextA(q93_dir_dialog, Q93_STATIC, "x");
}

static void q93_dir_after(const char *label)
{
    char current[MAX_PATH];

    current[0] = '\0';
    GetCurrentDirectoryA(sizeof(current), current);
    q93_line[0] = '\0';
    GetDlgItemTextA(q93_dir_dialog, Q93_STATIC, q93_line, sizeof(q93_line));
    probe_start("dirs");
    probe_str("c", label);
    probe_short_text("st", q93_line);
    q93_path_text("cd", current, Q93_WORK);
    probe_end();
}

static void q93_dir_case(Q93DlgDirList list_call, const Q93DirCase *item)
{
    char spec[MAX_PATH];
    int shown = item->list == Q93_PLAIN_LIST ? Q93_PLAIN_LIST : Q93_LIST;
    int answer;
    DWORD error;

    q93_dir_reset();
    if (item->spec != NULL) {
        q93_copy(spec, item->spec, sizeof(spec));
    }
    SetLastError(Q93_SENTINEL);
    answer = list_call(q93_dir_dialog, item->spec != NULL ? spec : NULL, item->list, item->path,
                       item->flags);
    error = GetLastError();
    if ((item->flags & DDL_POSTMSGS) != 0) {
        q93_pump(300);
    }
    probe_start("dir");
    probe_str("c", item->label);
    probe_s32("r", answer);
    probe_hex("err", error);
    if (item->spec != NULL) {
        q93_path_text("spec", spec, Q93_WORK);
    }
    probe_end();
    q93_dir_after(item->label);
    q93_items("item", item->label, GetDlgItem(q93_dir_dialog, shown), 0);
}

static void q93_dir_message(const Q93DirMessage *item)
{
    HWND control = GetDlgItem(q93_dir_dialog, item->combo ? Q93_COMBO : Q93_LIST);
    char spec[MAX_PATH];
    LRESULT answer;
    DWORD error;

    q93_dir_reset();
    q93_copy(spec, item->spec, sizeof(spec));
    SetLastError(Q93_SENTINEL);
    answer = SendMessageA(control, item->combo ? CB_DIR : LB_DIR, item->flags, (LPARAM) spec);
    error = GetLastError();
    probe_start("dirm");
    probe_str("c", item->label);
    probe_s32("r", (long) answer);
    probe_hex("err", error);
    q93_path_text("spec", spec, Q93_WORK);
    probe_end();
    q93_dir_after(item->label);
    q93_items("item", item->label, control, item->combo);
}

static void q93_dir(void)
{
    Q93DlgDirList list_call = (Q93DlgDirList) q93_proc("USER32.DLL", "DlgDirListA");
    DWORD index;

    probe_start("drives");
    probe_hex("mask", GetLogicalDrives());
    probe_end();
    q93_dir_tree(1);
    q93_dir_listing();
    q93_dir_dialog = CreateDialogParamA(q93_instance, Q93_DIR_DIALOG, q93_main, q93_dir_procedure, 0);
    probe_check(q93_dir_dialog != NULL, "dir dialog");
    if (q93_dir_dialog != NULL) {
        if (list_call == NULL) {
            q93_absent("DlgDirListA");
        } else {
            for (index = 0; index < sizeof(q93_dir_cases) / sizeof(q93_dir_cases[0]); index++) {
                q93_dir_case(list_call, &q93_dir_cases[index]);
            }
        }
        for (index = 0; index < sizeof(q93_dir_messages) / sizeof(q93_dir_messages[0]); index++) {
            q93_dir_message(&q93_dir_messages[index]);
        }
        DestroyWindow(q93_dir_dialog);
    }
    q93_dir_tree(0);
}

/* ---- Q93OEM: CharToOemA ------------------------------------------------------------------ */

static void q93_oem_call(Q93CharToOem convert, const char *label, LPCSTR source, LPSTR target)
{
    BOOL answer;
    DWORD error;

    SetLastError(Q93_SENTINEL);
    answer = convert(source, target);
    error = GetLastError();
    probe_start("call");
    probe_str("c", label);
    probe_s32("r", answer);
    probe_hex("err", error);
    probe_end();
}

static void q93_oem(void)
{
    Q93CharToOem convert = (Q93CharToOem) q93_proc("USER32.DLL", "CharToOemA");
    BYTE source[256];
    BYTE target[260];
    BYTE again[256];
    BYTE half[8];
    char hex[20];
    DWORD index;
    DWORD row;
    DWORD column;
    DWORD differ = 0;
    BYTE *page;

    if (convert == NULL) {
        q93_absent("CharToOemA");
        return;
    }
    for (index = 0; index < 255; index++) {
        source[index] = (BYTE) (index + 1);
        again[index] = (BYTE) (index + 1);
    }
    source[255] = 0;
    again[255] = 0;
    for (index = 0; index < sizeof(target); index++) {
        target[index] = 0xEE;
    }
    q93_oem_call(convert, "all", (LPCSTR) source, (LPSTR) target);
    probe_start("tail");
    probe_hex("t", (DWORD) target[255] | ((DWORD) target[256] << 8));
    probe_end();
    /* Row r: the bytes r*16 .. r*16+15 as CharToOemA left them; byte 0 is the terminator. */
    for (row = 0; row < 16; row++) {
        for (column = 0; column < 8; column++) {
            DWORD value = row * 16 + column;

            half[column] = value == 0 ? 0 : target[value - 1];
        }
        q93_hex_bytes(hex, half, 8);
        probe_start("oem");
        probe_u32("r", row);
        probe_str("a", hex);
        for (column = 0; column < 8; column++) {
            half[column] = target[row * 16 + 8 + column - 1];
        }
        q93_hex_bytes(hex, half, 8);
        probe_str("b", hex);
        probe_end();
    }
    q93_oem_call(convert, "inplace", (LPCSTR) again, (LPSTR) again);
    for (index = 0; index < 255; index++) {
        if (again[index] != target[index]) {
            differ++;
        }
    }
    probe_start("same");
    probe_u32("differ", differ);
    probe_end();
    q93_oem_call(convert, "empty", "", (LPSTR) target);
    probe_start("emptyt");
    probe_hex("t", target[0]);
    probe_end();
    q93_oem_call(convert, "nullsrc", NULL, (LPSTR) target);
    q93_oem_call(convert, "nulldst", (LPCSTR) source, NULL);
    q93_oem_call(convert, "badsrc", (LPCSTR) 0x10, (LPSTR) target);
    page = (BYTE *) VirtualAlloc(NULL, 4096, MEM_COMMIT, PAGE_READONLY);
    probe_check(page != NULL, "read-only page");
    if (page != NULL) {
        q93_oem_call(convert, "rodst", (LPCSTR) source, (LPSTR) page);
        VirtualFree(page, 0, MEM_RELEASE);
    }
}

/* ---- Q93THRD: EnumThreadWindows ---------------------------------------------------------- */

#define Q93_ENUMS 48

static HWND q93_seen[Q93_ENUMS];
static DWORD q93_seen_count;
static DWORD q93_seen_stop;
static HWND q93_far[2];
static HANDLE q93_far_ready;
static HANDLE q93_quiet_go;

static BOOL CALLBACK q93_enum(HWND window, LPARAM data)
{
    (void) data;
    if (q93_seen_count < Q93_ENUMS) {
        q93_seen[q93_seen_count] = window;
    }
    q93_seen_count++;
    return !(q93_seen_stop != 0 && q93_seen_count >= q93_seen_stop);
}

static void q93_enum_print(const char *label, BOOL answer, DWORD error, int names)
{
    char class_name[32];
    DWORD index;

    probe_start("enum");
    probe_str("c", label);
    probe_s32("r", answer);
    probe_hex("err", error);
    if (names) {
        probe_u32("n", q93_seen_count);
    } else {
        probe_u32("some", q93_seen_count != 0);
    }
    probe_end();
    for (index = 0; names && index < q93_seen_count && index < Q93_ENUMS; index++) {
        class_name[0] = '\0';
        GetClassNameA(q93_seen[index], class_name, sizeof(class_name));
        probe_start("enumw");
        probe_str("c", label);
        probe_u32("i", index);
        probe_window("w", q93_seen[index]);
        probe_short_text("cl", class_name);
        probe_u32("vis", IsWindowVisible(q93_seen[index]) != 0);
        probe_end();
    }
}

static void q93_enum_thread(Q93EnumThreadWindows call, const char *label, DWORD thread,
                            DWORD stop, int names)
{
    BOOL answer;
    DWORD error;

    q93_seen_count = 0;
    q93_seen_stop = stop;
    SetLastError(Q93_SENTINEL);
    answer = call(thread, q93_enum, 0x93);
    error = GetLastError();
    q93_enum_print(label, answer, error, names);
}

static DWORD WINAPI q93_far_thread(LPVOID data)
{
    MSG message;

    (void) data;
    q93_far[0] = q93_make(Q93_WINDOW_CLASS, "tf", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, NULL, 320,
                          40);
    q93_far[1] = q93_make(Q93_WINDOW_CLASS, "tg", WS_OVERLAPPEDWINDOW, 0, NULL, 320, 160);
    SetEvent(q93_far_ready);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    DestroyWindow(q93_far[0]);
    DestroyWindow(q93_far[1]);
    return 0;
}

static DWORD WINAPI q93_quiet_thread(LPVOID data)
{
    (void) data;
    WaitForSingleObject(q93_quiet_go, 20000);
    return 0;
}

static void q93_thread(void)
{
    Q93EnumThreadWindows call =
        (Q93EnumThreadWindows) q93_proc("USER32.DLL", "EnumThreadWindows");
    Q93EnumChildWindows children = (Q93EnumChildWindows) q93_proc("USER32.DLL", "EnumChildWindows");
    HWND shown;
    HWND hidden;
    HWND owned;
    HWND child;
    HWND tool;
    HANDLE far_thread;
    HANDLE quiet_thread;
    DWORD far_id = 0;
    DWORD quiet_id = 0;
    BOOL answer;
    DWORD error;

    shown = q93_make(Q93_WINDOW_CLASS, "ta", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, NULL, 40, 40);
    hidden = q93_make(Q93_WINDOW_CLASS, "tb", WS_OVERLAPPEDWINDOW, 0, NULL, 40, 140);
    owned = q93_make(Q93_WINDOW_CLASS, "tc", WS_POPUP | WS_CAPTION | WS_VISIBLE, 0, shown, 60, 60);
    child = q93_make(Q93_WINDOW_CLASS, "td", WS_CHILD | WS_VISIBLE, 0, shown, 4, 4);
    tool = q93_make(Q93_WINDOW_CLASS, "te", WS_POPUP, WS_EX_TOOLWINDOW, NULL, 80, 80);
    probe_name_window(shown, "ta");
    probe_name_window(hidden, "tb");
    probe_name_window(owned, "tc");
    probe_name_window(child, "td");
    probe_name_window(tool, "te");
    q93_far_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    q93_quiet_go = CreateEventA(NULL, TRUE, FALSE, NULL);
    far_thread = CreateThread(NULL, 0, q93_far_thread, NULL, 0, &far_id);
    quiet_thread = CreateThread(NULL, 0, q93_quiet_thread, NULL, 0, &quiet_id);
    WaitForSingleObject(q93_far_ready, 5000);
    probe_name_window(q93_far[0], "tf");
    probe_name_window(q93_far[1], "tg");
    q93_pump(200);
    if (call == NULL) {
        q93_absent("EnumThreadWindows");
    } else {
        q93_enum_thread(call, "self", GetCurrentThreadId(), 0, 1);
        q93_enum_thread(call, "far", far_id, 0, 1);
        q93_enum_thread(call, "quiet", quiet_id, 0, 1);
        q93_enum_thread(call, "zero", 0, 0, 1);
        q93_enum_thread(call, "bad", 0xFFF0FFF1UL, 0, 1);
        q93_enum_thread(call, "stop", GetCurrentThreadId(), 2, 1);
        SetWindowPos(hidden, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        SetWindowPos(tool, HWND_TOP, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        q93_enum_thread(call, "raised", GetCurrentThreadId(), 0, 1);
    }
    if (children != NULL) {
        q93_seen_count = 0;
        q93_seen_stop = 0;
        SetLastError(Q93_SENTINEL);
        answer = children(NULL, q93_enum, 0x93);
        error = GetLastError();
        q93_enum_print("childnull", answer, error, 0);
    }
    SetEvent(q93_quiet_go);
    PostMessageA(q93_far[0], WM_QUIT, 0, 0);
    WaitForSingleObject(far_thread, 5000);
    WaitForSingleObject(quiet_thread, 5000);
    CloseHandle(far_thread);
    CloseHandle(quiet_thread);
    CloseHandle(q93_far_ready);
    CloseHandle(q93_quiet_go);
    DestroyWindow(tool);
    DestroyWindow(owned);
    DestroyWindow(hidden);
    DestroyWindow(shown);
}

/* ---- Q93PRIO: priorities and priority classes -------------------------------------------- */

static const long q93_priorities[] = {0, 1, 2, -1, -2, 15, -15, 3, -3, 7, -7, 16, -16, 0x7FFFFFFF};
static const DWORD q93_classes[] = {0x20, 0x40, 0x80, 0x100, 0, 0x10, 0x60, 0x8000, 0x20};

static Q93SetThreadPriority q93_set_thread;
static Q93GetThreadPriority q93_get_thread;
static Q93SetPriorityClass q93_set_class;
static Q93GetPriorityClass q93_get_class;

static void q93_thread_value(const char *label, HANDLE thread, long value)
{
    BOOL answer;
    DWORD error;
    int now;

    SetLastError(Q93_SENTINEL);
    answer = q93_set_thread(thread, (int) value);
    error = GetLastError();
    SetLastError(Q93_SENTINEL);
    now = q93_get_thread(thread);
    probe_start("tp");
    probe_str("c", label);
    probe_s32("v", value);
    probe_s32("r", answer);
    probe_hex("err", error);
    probe_s32("now", now);
    probe_hex("gerr", GetLastError());
    probe_end();
}

static void q93_class_value(const char *label, HANDLE process, DWORD value)
{
    BOOL answer;
    DWORD error;
    DWORD now;

    SetLastError(Q93_SENTINEL);
    answer = q93_set_class(process, value);
    error = GetLastError();
    SetLastError(Q93_SENTINEL);
    now = q93_get_class(process);
    probe_start("pc");
    probe_str("c", label);
    probe_hex("v", value);
    probe_s32("r", answer);
    probe_hex("err", error);
    probe_hex("now", now);
    probe_hex("gerr", GetLastError());
    probe_s32("tp", q93_get_thread(GetCurrentThread()));
    probe_end();
}

static DWORD WINAPI q93_idle_thread(LPVOID data)
{
    (void) data;
    return 0x93;
}

static void q93_prio(void)
{
    PROCESS_INFORMATION child;
    HANDLE suspended;
    HANDLE go;
    DWORD id = 0;
    DWORD index;
    int started;

    q93_set_thread = (Q93SetThreadPriority) q93_proc("KERNEL32.DLL", "SetThreadPriority");
    q93_get_thread = (Q93GetThreadPriority) q93_proc("KERNEL32.DLL", "GetThreadPriority");
    q93_set_class = (Q93SetPriorityClass) q93_proc("KERNEL32.DLL", "SetPriorityClass");
    q93_get_class = (Q93GetPriorityClass) q93_proc("KERNEL32.DLL", "GetPriorityClass");
    if (q93_set_thread == NULL || q93_get_thread == NULL || q93_set_class == NULL ||
        q93_get_class == NULL) {
        q93_absent("priorities");
        return;
    }
    probe_start("start");
    probe_s32("tp", q93_get_thread(GetCurrentThread()));
    probe_hex("pc", q93_get_class(GetCurrentProcess()));
    probe_end();
    for (index = 0; index < sizeof(q93_priorities) / sizeof(q93_priorities[0]); index++) {
        q93_thread_value("self", GetCurrentThread(), q93_priorities[index]);
    }
    q93_thread_value("self", GetCurrentThread(), 0);
    suspended = CreateThread(NULL, 0, q93_idle_thread, NULL, CREATE_SUSPENDED, &id);
    probe_check(suspended != NULL, "suspended thread");
    if (suspended != NULL) {
        probe_start("susp");
        probe_s32("tp", q93_get_thread(suspended));
        probe_end();
        q93_thread_value("susp", suspended, 2);
        q93_thread_value("susp", suspended, -15);
        ResumeThread(suspended);
        WaitForSingleObject(suspended, 5000);
        q93_thread_value("ended", suspended, 1);
        CloseHandle(suspended);
    }
    q93_thread_value("bad", (HANDLE) 0x00001234, 1);
    for (index = 0; index < sizeof(q93_classes) / sizeof(q93_classes[0]); index++) {
        q93_class_value("self", GetCurrentProcess(), q93_classes[index]);
    }
    q93_class_value("bad", (HANDLE) 0x00001234, 0x40);
    go = CreateEventA(NULL, TRUE, FALSE, Q93_GO_EVENT);
    probe_zero(&child, sizeof(child));
    started = probe_spawn_self(Q93_WAIT, &child);
    probe_check(started, "waiting child");
    if (started) {
        probe_start("kid");
        probe_hex("pc", q93_get_class(child.hProcess));
        probe_s32("tp", q93_get_thread(child.hThread));
        probe_end();
        q93_class_value("kid", child.hProcess, 0x40);
        q93_class_value("kid", child.hProcess, 0x80);
        q93_thread_value("kidt", child.hThread, -1);
        SetEvent(go);
        WaitForSingleObject(child.hProcess, 8000);
        q93_class_value("kidend", child.hProcess, 0x20);
        CloseHandle(child.hThread);
        CloseHandle(child.hProcess);
    }
    if (go != NULL) {
        CloseHandle(go);
    }
}

static void q93_wait_child(void)
{
    /* CreateEventA opens the parent's event by its name; this kernel has no OpenEventA. */
    HANDLE go = CreateEventA(NULL, TRUE, FALSE, Q93_GO_EVENT);

    if (go != NULL) {
        WaitForSingleObject(go, 8000);
        CloseHandle(go);
    }
    ExitProcess(Q93_CODE | 0x11);
}

/* ---- Q93FEXE: FindExecutableA ------------------------------------------------------------ */

typedef struct Q93FexeCase
{
    const char *label;
    const char *file;
    const char *folder;
} Q93FexeCase;

static const Q93FexeCase q93_fexe_cases[] = {
    {"txt", "DOC.TXT", Q93_FEXE_WORK},
    {"txtpath", "C:\\W95T\\TMP\\Q93F\\DOC.TXT", NULL},
    {"lower", "doc.txt", Q93_FEXE_WORK},
    {"long", "Long Document.txt", Q93_FEXE_WORK},
    {"exe", "PROG.EXE", Q93_FEXE_WORK},
    {"exepath", "C:\\W95T\\TMP\\Q93F\\PROG.EXE", NULL},
    {"bat", "RUN.BAT", Q93_FEXE_WORK},
    {"xyz", "X.XYZ", Q93_FEXE_WORK},
    {"noext", "NOEXT", Q93_FEXE_WORK},
    {"rar", "A.RAR", Q93_FEXE_WORK},
    {"missing", "MISSING.TXT", Q93_FEXE_WORK},
    {"nofolder", "DOC.TXT", "C:\\W95T\\TMP\\Q93NONE"},
    {"subpath", "NONE\\DOC.TXT", Q93_FEXE_WORK},
    {"cwd", "DOC.TXT", NULL},
    {"empty", "", Q93_FEXE_WORK},
};

static void q93_fexe_tree(int make)
{
    char path[MAX_PATH];

    if (make) {
        CreateDirectoryA(Q93_TMP, NULL);
        CreateDirectoryA(Q93_FEXE_WORK, NULL);
        q93_file(Q93_FEXE_WORK, "DOC.TXT", FILE_ATTRIBUTE_ARCHIVE);
        q93_file(Q93_FEXE_WORK, "Long Document.txt", FILE_ATTRIBUTE_ARCHIVE);
        q93_file(Q93_FEXE_WORK, "RUN.BAT", FILE_ATTRIBUTE_ARCHIVE);
        q93_file(Q93_FEXE_WORK, "X.XYZ", FILE_ATTRIBUTE_ARCHIVE);
        q93_file(Q93_FEXE_WORK, "NOEXT", FILE_ATTRIBUTE_ARCHIVE);
        q93_file(Q93_FEXE_WORK, "A.RAR", FILE_ATTRIBUTE_ARCHIVE);
        q93_join(path, Q93_FEXE_WORK, "PROG.EXE");
        CopyFileA(q93_self, path, FALSE);
        return;
    }
    SetCurrentDirectoryA(Q93_TMP);
    q93_unfile(Q93_FEXE_WORK, "DOC.TXT");
    q93_unfile(Q93_FEXE_WORK, "Long Document.txt");
    q93_unfile(Q93_FEXE_WORK, "RUN.BAT");
    q93_unfile(Q93_FEXE_WORK, "X.XYZ");
    q93_unfile(Q93_FEXE_WORK, "NOEXT");
    q93_unfile(Q93_FEXE_WORK, "A.RAR");
    q93_unfile(Q93_FEXE_WORK, "PROG.EXE");
    RemoveDirectoryA(Q93_FEXE_WORK);
}

static void q93_fexe_case(Q93FindExecutable call, const Q93FexeCase *item)
{
    char result[MAX_PATH];
    char current[MAX_PATH];
    DWORD index;
    DWORD answer;
    DWORD error;

    for (index = 0; index + 1 < sizeof(result); index++) {
        result[index] = 'Z';
    }
    result[sizeof(result) - 1] = '\0';
    SetCurrentDirectoryA(item->folder == NULL ? Q93_FEXE_WORK : "C:\\W95T");
    SetLastError(Q93_SENTINEL);
    answer = (DWORD) call(item->file, item->folder, result);
    error = GetLastError();
    current[0] = '\0';
    GetCurrentDirectoryA(sizeof(current), current);
    probe_start("fexe");
    probe_str("c", item->label);
    probe_u32("r", answer);
    probe_hex("err", error);
    probe_hex("r0", (BYTE) result[0]);
    probe_end();
    probe_start("fexer");
    probe_str("c", item->label);
    if (result[0] == 'Z' && result[1] == 'Z') {
        probe_str("res", "untouched");
    } else {
        q93_path_text("res", result, Q93_FEXE_WORK);
    }
    q93_path_text("cd", current, Q93_FEXE_WORK);
    probe_end();
}

static void q93_findexe(void)
{
    Q93FindExecutable call = (Q93FindExecutable) q93_proc("SHELL32.DLL", "FindExecutableA");
    DWORD index;

    q93_fexe_tree(1);
    if (call == NULL) {
        q93_absent("FindExecutableA");
    } else {
        for (index = 0; index < sizeof(q93_fexe_cases) / sizeof(q93_fexe_cases[0]); index++) {
            q93_fexe_case(call, &q93_fexe_cases[index]);
        }
    }
    q93_fexe_tree(0);
}

/* ---- Q93SHR: GMEM_DDESHARE across processes ---------------------------------------------- */

typedef struct Q93Share
{
    DWORD done;
    DWORD shared_lock;
    DWORD shared_size;
    DWORD shared_read;
    char shared_text[12];
    DWORD plain_lock;
    DWORD plain_read;
    char plain_text[12];
    DWORD direct_read;
    char direct_text[12];
} Q93Share;

static Q93Share *q93_share_open(void)
{
    HANDLE mapping = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, 4096,
                                        Q93_SHARE_NAME);

    if (mapping == NULL) {
        return NULL;
    }
    return (Q93Share *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
}

static void q93_read_eight(const BYTE *pointer, DWORD *read, char *text)
{
    DWORD index;

    *read = pointer != NULL && !IsBadReadPtr(pointer, 8);
    text[0] = '\0';
    if (*read) {
        for (index = 0; index < 8; index++) {
            BYTE value = pointer[index];

            text[index] = (char) (value >= ' ' && value < 0x7F && value != '|' ? value : '.');
        }
        text[8] = '\0';
    }
}

/* The child: what each of the parent's handles and its pointer give in another process. */
static void q93_share_child(void)
{
    Q93Share *share = q93_share_open();
    HGLOBAL shared = (HGLOBAL) probe_argument_hex("/h1");
    HGLOBAL plain = (HGLOBAL) probe_argument_hex("/h2");
    const BYTE *direct = (const BYTE *) probe_argument_hex("/p1");
    const BYTE *pointer;

    if (share == NULL) {
        ExitProcess(Q93_CODE | 0x21);
    }
    pointer = (const BYTE *) GlobalLock(shared);
    share->shared_lock = pointer != NULL;
    share->shared_size = (DWORD) GlobalSize(shared);
    q93_read_eight(pointer, &share->shared_read, share->shared_text);
    if (pointer != NULL) {
        GlobalUnlock(shared);
    }
    pointer = (const BYTE *) GlobalLock(plain);
    share->plain_lock = pointer != NULL;
    q93_read_eight(pointer, &share->plain_read, share->plain_text);
    if (pointer != NULL) {
        GlobalUnlock(plain);
    }
    q93_read_eight(direct, &share->direct_read, share->direct_text);
    share->done = 1;
    ExitProcess(Q93_CODE | 0x22);
}

static void q93_block(const char *label, HGLOBAL handle, const BYTE *pointer)
{
    probe_start("blk");
    probe_str("c", label);
    probe_hex("h", (DWORD) handle);
    probe_hex("p", (DWORD) pointer);
    probe_u32("hi", (DWORD) pointer >= 0x80000000UL);
    probe_u32("sz", (DWORD) GlobalSize(handle));
    probe_hex("fl", GlobalFlags(handle));
    probe_end();
}

static void q93_share(void)
{
    Q93Share *share = q93_share_open();
    PROCESS_INFORMATION child;
    HGLOBAL shared = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, 64);
    HGLOBAL plain = GlobalAlloc(GMEM_MOVEABLE, 64);
    HGLOBAL fixed = GlobalAlloc(GMEM_FIXED | GMEM_DDESHARE, 64);
    BYTE *shared_pointer = (BYTE *) GlobalLock(shared);
    BYTE *plain_pointer = (BYTE *) GlobalLock(plain);
    char arguments[80];
    DWORD length;
    DWORD index;

    probe_check(share != NULL, "shared block");
    q93_block("dde", shared, shared_pointer);
    q93_block("plain", plain, plain_pointer);
    q93_block("ddefix", fixed, (const BYTE *) fixed);
    if (share == NULL || shared_pointer == NULL || plain_pointer == NULL) {
        return;
    }
    for (index = 0; index < 8; index++) {
        shared_pointer[index] = (BYTE) "Q93SHARE"[index];
        plain_pointer[index] = (BYTE) "Q93PLAIN"[index];
    }
    share->done = 0;
    q93_copy(arguments, Q93_KID " /h1 ", sizeof(arguments));
    length = probe_format_hex(arguments, q93_length(arguments), (DWORD) shared);
    arguments[length] = '\0';
    q93_copy(arguments + length, " /h2 ", sizeof(arguments) - length);
    length = probe_format_hex(arguments, q93_length(arguments), (DWORD) plain);
    arguments[length] = '\0';
    q93_copy(arguments + length, " /p1 ", sizeof(arguments) - length);
    length = probe_format_hex(arguments, q93_length(arguments), (DWORD) shared_pointer);
    arguments[length] = '\0';
    GlobalUnlock(shared);
    GlobalUnlock(plain);
    probe_zero(&child, sizeof(child));
    if (probe_spawn_self(arguments, &child)) {
        WaitForSingleObject(child.hProcess, 8000);
        CloseHandle(child.hThread);
        CloseHandle(child.hProcess);
    }
    probe_start("kid");
    probe_u32("done", share->done);
    probe_u32("slock", share->shared_lock);
    probe_u32("ssize", share->shared_size);
    probe_u32("sread", share->shared_read);
    probe_short_text("stext", share->shared_text);
    probe_end();
    probe_start("kid2");
    probe_u32("plock", share->plain_lock);
    probe_u32("pread", share->plain_read);
    probe_short_text("ptext", share->plain_text);
    probe_u32("dread", share->direct_read);
    probe_short_text("dtext", share->direct_text);
    probe_end();
    GlobalFree(shared);
    GlobalFree(plain);
    GlobalFree(fixed);
}

/* ---- Q93DDE: the DDEML client --------------------------------------------------------------- */

#define Q93_EVENTS 96
#define Q93_CALLS 16
#define Q93_DURING (WM_USER + 0x93)
#define Q93_END_TALK (WM_USER + 0x94)
#define Q93_LATE_TIMER 0x93
#define Q93_WHO_S1 1
#define Q93_WHO_S2 2
#define Q93_WHO_O1 3
#define Q93_WHO_O2 4
#define Q93_WHO_O3 5
#define Q93_WHO_O4 6
#define Q93_WHO_COUNT 7

#define Q93_ACK 1
#define Q93_NACK 2
#define Q93_BUSY 3
#define Q93_SILENT 4
#define Q93_LATE 5

/* What a server or observer window saw, left for the first thread to print. */
typedef struct Q93Event
{
    DWORD who;
    DWORD message;
    DWORD wparam;
    DWORD low;
    DWORD high;
    DWORD extra;
    char text[20];
} Q93Event;

/* One call of the DDEML callback. */
typedef struct Q93Call
{
    DWORD type;
    DWORD format;
    DWORD conversation;
    DWORD one;
    DWORD two;
    DWORD data;
    DWORD data1;
    DWORD data2;
} Q93Call;

static const char *const q93_who_names[Q93_WHO_COUNT] = {"?", "s1", "s2", "o1", "o2", "o3", "o4"};

static Q93Event q93_events[Q93_EVENTS];
static LONG q93_event_count;
/* Windows 95's InterlockedIncrement answers only the result's sign, so slots are taken under a
 * lock (run 10's first Q93DDE wrote every event into slot 0). */
static CRITICAL_SECTION q93_event_lock;
static Q93Call q93_calls[Q93_CALLS];
static DWORD q93_call_count;
static volatile LONG q93_execute_mode = Q93_ACK;
static volatile LONG q93_both_answer;
static volatile LONG q93_observing;
static volatile LONG q93_in_call;
static volatile LONG q93_during_seen;
static volatile LONG q93_during_inside;
static HWND q93_servers[3];
static HWND q93_observers[4];
static HANDLE q93_server_ready;
static HWND q93_client_window;
static HWND q93_late_client;
static HGLOBAL q93_late_handle;
static Q93PackDDElParam q93_pack;
static Q93UnpackDDElParam q93_unpack;
static Q93FreeDDElParam q93_free_packed;
static DWORD q93_other_hsz;
static DWORD q93_other_error;

static void q93_event(DWORD who, UINT message, WPARAM wparam, DWORD low, DWORD high, DWORD extra,
                      const char *text)
{
    LONG slot;
    Q93Event *event;

    EnterCriticalSection(&q93_event_lock);
    slot = q93_event_count;
    q93_event_count++;
    LeaveCriticalSection(&q93_event_lock);
    if (slot >= Q93_EVENTS) {
        return;
    }
    event = &q93_events[slot];
    event->who = who;
    event->message = message;
    event->wparam = (DWORD) wparam;
    event->low = low;
    event->high = high;
    event->extra = extra;
    q93_copy(event->text, text != NULL ? text : "", sizeof(event->text));
}

static void q93_atom_name(ATOM atom, char *name, DWORD size)
{
    name[0] = '\0';
    if (atom != 0) {
        GlobalGetAtomNameA(atom, name, (int) size);
    }
}

/* "<app>/<topic>" in at most 19 characters. */
static void q93_pair_text(char *text, LPARAM lparam)
{
    char app[12];
    char topic[12];
    DWORD length;

    q93_atom_name(LOWORD(lparam), app, sizeof(app));
    q93_atom_name(HIWORD(lparam), topic, sizeof(topic));
    q93_copy(text, app, 10);
    length = q93_length(text);
    text[length] = '/';
    q93_copy(text + length + 1, topic, 9);
}

static int q93_names_ours(LPARAM lparam)
{
    char app[12];
    char topic[12];

    q93_atom_name(LOWORD(lparam), app, sizeof(app));
    q93_atom_name(HIWORD(lparam), topic, sizeof(topic));
    return q93_same_prefix(app, "Q93SRV") && app[6] == '\0' && q93_same_prefix(topic, "Q93TOP") &&
           topic[6] == '\0';
}

static void q93_post_ack(HWND window, DWORD who, HWND client, HGLOBAL commands, UINT status)
{
    LONG packed;
    BOOL posted;

    if (q93_pack == NULL) {
        q93_event(who, 0x1003, (WPARAM) client, 0, 0, 0, "nopack");
        return;
    }
    packed = q93_pack(WM_DDE_ACK, status, (UINT) commands);
    posted = PostMessageA(client, WM_DDE_ACK, (WPARAM) window, packed);
    q93_event(who, 0x1002, (WPARAM) client, status, (DWORD) packed, posted, "ackx");
}

static LRESULT CALLBACK q93_server_procedure(HWND window, UINT message, WPARAM wparam,
                                             LPARAM lparam)
{
    DWORD who = (DWORD) GetWindowLongA(window, GWL_USERDATA);
    char text[20];

    switch (message) {
        case WM_DDE_INITIATE:
            q93_pair_text(text, lparam);
            if (who == Q93_WHO_S1 && q93_same_prefix(text, "Q93SRV/")) {
                q93_client_window = (HWND) wparam;
            }
            q93_event(who, message, wparam, 0, 0, 0, text);
            if (q93_names_ours(lparam) && (who == Q93_WHO_S1 || q93_both_answer)) {
                ATOM app = GlobalAddAtomA("Q93SRV");
                ATOM topic = GlobalAddAtomA("Q93TOP");
                LRESULT answer = SendMessageA((HWND) wparam, WM_DDE_ACK, (WPARAM) window,
                                              MAKELPARAM(app, topic));

                q93_event(who, 0x1001, wparam, 0, 0, (DWORD) answer, "acki");
            }
            return 0;

        case WM_DDE_EXECUTE: {
            HGLOBAL commands = (HGLOBAL) lparam;
            const BYTE *pointer = (const BYTE *) GlobalLock(commands);
            char shown[20];
            DWORD index;

            shown[0] = '\0';
            for (index = 0; pointer != NULL && index < 15 && pointer[index] != 0; index++) {
                shown[index] = (char) pointer[index];
            }
            shown[index] = '\0';
            q93_event(who, message, wparam, (DWORD) lparam, (DWORD) GlobalSize(commands),
                      pointer != NULL && (DWORD) pointer >= 0x80000000UL, shown);
            if (pointer != NULL) {
                GlobalUnlock(commands);
            }
            switch (q93_execute_mode) {
                case Q93_ACK:
                    q93_post_ack(window, who, (HWND) wparam, commands, DDE_FACK);
                    break;
                case Q93_NACK:
                    q93_post_ack(window, who, (HWND) wparam, commands, 0);
                    break;
                case Q93_BUSY:
                    q93_post_ack(window, who, (HWND) wparam, commands, DDE_FBUSY);
                    break;
                case Q93_LATE:
                    q93_late_client = (HWND) wparam;
                    q93_late_handle = commands;
                    SetTimer(window, Q93_LATE_TIMER, 600, NULL);
                    break;
                default:
                    break;
            }
            return 0;
        }

        case WM_TIMER:
            if (wparam == Q93_LATE_TIMER) {
                KillTimer(window, Q93_LATE_TIMER);
                q93_post_ack(window, who, q93_late_client, q93_late_handle, DDE_FACK);
            }
            return 0;

        case WM_DDE_TERMINATE:
            q93_event(who, message, wparam, 0, 0, 0, NULL);
            if (GetPropA(window, "Q93ENDED") == NULL) {
                PostMessageA((HWND) wparam, WM_DDE_TERMINATE, (WPARAM) window, 0);
                q93_event(who, 0x1004, wparam, 0, 0, 0, "termx");
            }
            RemovePropA(window, "Q93ENDED");
            return 0;

        case Q93_END_TALK:
            SetPropA(window, "Q93ENDED", (HANDLE) 1);
            PostMessageA((HWND) wparam, WM_DDE_TERMINATE, (WPARAM) window, 0);
            q93_event(who, 0x1005, wparam, 0, 0, 0, "ends");
            return 0;

        default:
            break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static LRESULT CALLBACK q93_window_procedure(HWND window, UINT message, WPARAM wparam,
                                             LPARAM lparam)
{
    if (message == WM_DDE_INITIATE && q93_observing) {
        char text[20];

        q93_pair_text(text, lparam);
        q93_event((DWORD) GetWindowLongA(window, GWL_USERDATA), message, wparam, 0, 0, 0, text);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static LRESULT CALLBACK q93_main_procedure(HWND window, UINT message, WPARAM wparam,
                                           LPARAM lparam)
{
    if (message == Q93_DURING) {
        q93_during_seen = 1;
        q93_during_inside = q93_in_call;
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static HWND q93_tagged(const char *class_name, const char *title, DWORD style, HWND owner,
                       long x, long y, DWORD who)
{
    HWND window = q93_make(class_name, title, style, 0, owner, x, y);

    SetWindowLongA(window, GWL_USERDATA, (LONG) who);
    return window;
}

/* Thread 1: s1 and the observers; thread 2: s2. Each pumps until WM_QUIT. */
static DWORD WINAPI q93_server_thread(LPVOID data)
{
    MSG message;
    DWORD which = (DWORD) data;

    if (which == 1) {
        q93_servers[1] = q93_tagged(Q93_SERVER_CLASS, "s1", WS_POPUP, NULL, 0, 0, Q93_WHO_S1);
        q93_observers[3] = q93_tagged(Q93_WINDOW_CLASS, "o4", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                      NULL, 420, 300, Q93_WHO_O4);
        q93_observers[0] = q93_tagged(Q93_WINDOW_CLASS, "o1", WS_OVERLAPPEDWINDOW, NULL, 420,
                                      200, Q93_WHO_O1);
        q93_observers[1] = q93_tagged(Q93_WINDOW_CLASS, "o2",
                                      WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_DISABLED, NULL, 460,
                                      240, Q93_WHO_O2);
        q93_observers[2] = q93_tagged(Q93_WINDOW_CLASS, "o3", WS_POPUP | WS_CAPTION | WS_VISIBLE,
                                      q93_observers[3], 480, 320, Q93_WHO_O3);
    } else {
        q93_servers[2] = q93_tagged(Q93_SERVER_CLASS, "s2", WS_POPUP, NULL, 0, 0, Q93_WHO_S2);
    }
    SetEvent(q93_server_ready);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    if (which == 1) {
        DestroyWindow(q93_observers[2]);
        DestroyWindow(q93_observers[0]);
        DestroyWindow(q93_observers[1]);
        DestroyWindow(q93_observers[3]);
        DestroyWindow(q93_servers[1]);
    } else {
        DestroyWindow(q93_servers[2]);
    }
    return 0;
}

static HDDEDATA CALLBACK q93_callback(UINT type, UINT format, HCONV conversation, HSZ one, HSZ two,
                                      HDDEDATA data, DWORD data1, DWORD data2)
{
    if (q93_call_count < Q93_CALLS) {
        Q93Call *call = &q93_calls[q93_call_count];

        call->type = type;
        call->format = format;
        call->conversation = (DWORD) conversation;
        call->one = (DWORD) one;
        call->two = (DWORD) two;
        call->data = (DWORD) data;
        call->data1 = data1;
        call->data2 = data2;
    }
    q93_call_count++;
    return 0;
}

static const char *q93_bucket(DWORD ms)
{
    if (ms < 100) {
        return "lt100";
    }
    if (ms < 500) {
        return "lt500";
    }
    if (ms < 1500) {
        return "lt1500";
    }
    return "ge1500";
}

static const char *q93_window_kind(DWORD window, HWND talk)
{
    DWORD index;

    if (window == 0) {
        return "null";
    }
    if ((HWND) window == talk) {
        return "cw";
    }
    for (index = 1; index < 3; index++) {
        if ((HWND) window == q93_servers[index]) {
            return index == 1 ? "s1" : "s2";
        }
    }
    return "other";
}

static void q93_events_print(const char *label)
{
    LONG total;
    LONG count;
    LONG index;

    EnterCriticalSection(&q93_event_lock);
    total = q93_event_count;
    LeaveCriticalSection(&q93_event_lock);
    count = total > Q93_EVENTS ? Q93_EVENTS : total;
    probe_start("evn");
    probe_str("c", label);
    probe_u32("n", (DWORD) total);
    probe_end();
    for (index = 0; index < count; index++) {
        const Q93Event *event = &q93_events[index];

        probe_start("ev");
        probe_str("c", label);
        probe_u32("i", (DWORD) index);
        probe_str("who", q93_who_names[event->who < Q93_WHO_COUNT ? event->who : 0]);
        probe_hex("m", event->message);
        probe_str("wp", q93_window_kind(event->wparam, q93_client_window));
        probe_short_text("t", event->text);
        probe_end();
        if (event->low != 0 || event->high != 0 || event->extra != 0) {
            probe_start("evx");
            probe_str("c", label);
            probe_u32("i", (DWORD) index);
            probe_hex("lo", event->low);
            probe_hex("hi", event->high);
            probe_hex("x", event->extra);
            probe_end();
        }
    }
    EnterCriticalSection(&q93_event_lock);
    q93_event_count = 0;
    LeaveCriticalSection(&q93_event_lock);
}

static void q93_calls_print(const char *label)
{
    DWORD index;

    probe_start("cbn");
    probe_str("c", label);
    probe_u32("n", q93_call_count);
    probe_end();
    for (index = 0; index < q93_call_count && index < Q93_CALLS; index++) {
        const Q93Call *call = &q93_calls[index];

        probe_start("cb");
        probe_str("c", label);
        probe_hex("t", call->type);
        probe_hex("f", call->format);
        probe_hex("cv", call->conversation);
        probe_hex("h1", call->one);
        probe_hex("h2", call->two);
        probe_end();
        probe_start("cbx");
        probe_str("c", label);
        probe_hex("d", call->data);
        probe_hex("d1", call->data1);
        probe_hex("d2", call->data2);
        probe_end();
    }
    q93_call_count = 0;
}

static void q93_client_describe(const char *label, HWND window)
{
    char class_name[40];
    DWORD process = 0;
    DWORD thread;

    class_name[0] = '\0';
    if (window == NULL) {
        q93_say("cwin", "c", "none");
        return;
    }
    GetClassNameA(window, class_name, sizeof(class_name));
    thread = GetWindowThreadProcessId(window, &process);
    probe_start("cwin");
    probe_str("c", label);
    probe_short_text("cl", class_name);
    probe_hex("st", (DWORD) GetWindowLongA(window, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(window, GWL_EXSTYLE));
    probe_end();
    probe_start("cwin2");
    probe_str("c", label);
    probe_str("par", GetParent(window) == NULL ? "none" : "other");
    probe_str("own", GetWindow(window, GW_OWNER) == NULL ? "none" : "other");
    probe_u32("vis", IsWindowVisible(window) != 0);
    probe_u32("self", thread == GetCurrentThreadId() && process == GetCurrentProcessId());
    probe_end();
}

/* How many top-level windows this thread has, and the classes of those it did not make. */
static void q93_own_windows(const char *label)
{
    Q93EnumThreadWindows call =
        (Q93EnumThreadWindows) q93_proc("USER32.DLL", "EnumThreadWindows");
    char class_name[40];
    DWORD index;

    if (call == NULL) {
        return;
    }
    q93_seen_count = 0;
    q93_seen_stop = 0;
    call(GetCurrentThreadId(), q93_enum, 0);
    probe_start("own");
    probe_str("c", label);
    probe_u32("n", q93_seen_count);
    probe_end();
    for (index = 0; index < q93_seen_count && index < Q93_ENUMS; index++) {
        if (q93_seen[index] == q93_main) {
            continue;
        }
        class_name[0] = '\0';
        GetClassNameA(q93_seen[index], class_name, sizeof(class_name));
        probe_start("ownw");
        probe_str("c", label);
        probe_u32("i", index);
        probe_short_text("cl", class_name);
        probe_u32("vis", IsWindowVisible(q93_seen[index]) != 0);
        probe_end();
    }
}

typedef struct Q93Dde
{
    Q93DdeInitialize initialize;
    Q93DdeCreateStringHandle create;
    Q93DdeFreeStringHandle free_string;
    Q93DdeConnect connect;
    Q93DdeClientTransaction transact;
    Q93DdeFreeDataHandle free_data;
    Q93DdeDisconnect disconnect;
    Q93DdeGetLastError last_error;
    Q93DdeUninitialize uninitialize;
    Q93DdeQueryString query;
} Q93Dde;

static Q93Dde q93_dde_calls;
static DWORD q93_dde_instance;

static DWORD WINAPI q93_other_thread(LPVOID data)
{
    (void) data;
    q93_other_hsz = (DWORD) q93_dde_calls.create(q93_dde_instance, "Q93OTHER", CP_WINANSI);
    q93_other_error = q93_dde_calls.last_error(q93_dde_instance);
    return 0;
}

static void q93_execute(const char *label, HCONV conversation, LONG mode, DWORD timeout)
{
    const Q93Dde *dde = &q93_dde_calls;
    char command[16];
    HDDEDATA answer;
    DWORD result = Q93_SENTINEL;
    DWORD started;
    DWORD elapsed;
    UINT error;

    q93_copy(command, "[Q93(1)]", sizeof(command));
    q93_execute_mode = mode;
    q93_during_seen = 0;
    q93_during_inside = 0;
    PostMessageA(q93_main, Q93_DURING, 0, 0);
    q93_in_call = 1;
    started = GetTickCount();
    answer = dde->transact((LPBYTE) command, q93_length(command) + 1, conversation, 0, 0,
                           XTYP_EXECUTE, timeout, &result);
    elapsed = GetTickCount() - started;
    q93_in_call = 0;
    error = dde->last_error(q93_dde_instance);
    probe_start("xact");
    probe_str("c", label);
    probe_hex("r", (DWORD) answer);
    probe_hex("res", result);
    probe_hex("err", error);
    probe_str("ms", q93_bucket(elapsed));
    probe_u32("during", q93_during_inside);
    probe_end();
    if (answer != 0) {
        BOOL freed = dde->free_data(answer);

        probe_start("freed");
        probe_str("c", label);
        probe_s32("r", freed);
        probe_hex("err", dde->last_error(q93_dde_instance));
        probe_end();
    }
    q93_pump(mode == Q93_LATE ? 1000 : 150);
    q93_events_print(label);
}

static void q93_dde_pack(void)
{
    LONG packed;
    UINT low = Q93_SENTINEL;
    UINT high = Q93_SENTINEL;
    BOOL answer;

    if (q93_pack == NULL || q93_unpack == NULL || q93_free_packed == NULL) {
        q93_absent("PackDDElParam");
        return;
    }
    packed = q93_pack(WM_DDE_ACK, DDE_FACK, 0x1234);
    answer = q93_unpack(WM_DDE_ACK, packed, &low, &high);
    probe_start("pack");
    probe_str("c", "ack");
    probe_hex("p", (DWORD) packed);
    probe_s32("ur", answer);
    probe_hex("lo", low);
    probe_hex("hi", high);
    probe_end();
    probe_start("packf");
    probe_str("c", "ack");
    probe_s32("f1", q93_free_packed(WM_DDE_ACK, packed));
    probe_s32("f2", q93_free_packed(WM_DDE_ACK, packed));
    probe_end();
    probe_start("pack");
    probe_str("c", "init");
    probe_hex("p", (DWORD) q93_pack(WM_DDE_INITIATE, 0x11, 0x22));
    probe_end();
    probe_start("pack");
    probe_str("c", "exec");
    probe_hex("p", (DWORD) q93_pack(WM_DDE_EXECUTE, 0, 0x1234));
    probe_end();
    packed = q93_pack(WM_DDE_DATA, 0x1234, 0x56);
    low = Q93_SENTINEL;
    high = Q93_SENTINEL;
    answer = q93_unpack(WM_DDE_DATA, packed, &low, &high);
    probe_start("pack");
    probe_str("c", "data");
    probe_hex("p", (DWORD) packed);
    probe_s32("ur", answer);
    probe_hex("lo", low);
    probe_hex("hi", high);
    probe_end();
    probe_start("packf");
    probe_str("c", "data");
    probe_s32("f1", q93_free_packed(WM_DDE_DATA, packed));
    probe_end();
    low = Q93_SENTINEL;
    high = Q93_SENTINEL;
    answer = q93_unpack(WM_DDE_ACK, 0x00560034, &low, &high);
    probe_start("pack");
    probe_str("c", "raw");
    probe_s32("ur", answer);
    probe_hex("lo", low);
    probe_hex("hi", high);
    probe_end();
}

static void q93_dde(void)
{
    Q93Dde *dde = &q93_dde_calls;
    HANDLE threads[2];
    HANDLE other;
    DWORD id = 0;
    DWORD second = 0;
    HSZ none;
    HSZ none_again;
    HSZ server;
    HSZ topic;
    HSZ empty;
    HCONV conversation;
    DWORD started;
    UINT answer;
    char text[40];
    DWORD length;

    dde->initialize = (Q93DdeInitialize) q93_proc("USER32.DLL", "DdeInitializeA");
    dde->create = (Q93DdeCreateStringHandle) q93_proc("USER32.DLL", "DdeCreateStringHandleA");
    dde->free_string = (Q93DdeFreeStringHandle) q93_proc("USER32.DLL", "DdeFreeStringHandle");
    dde->connect = (Q93DdeConnect) q93_proc("USER32.DLL", "DdeConnect");
    dde->transact = (Q93DdeClientTransaction) q93_proc("USER32.DLL", "DdeClientTransaction");
    dde->free_data = (Q93DdeFreeDataHandle) q93_proc("USER32.DLL", "DdeFreeDataHandle");
    dde->disconnect = (Q93DdeDisconnect) q93_proc("USER32.DLL", "DdeDisconnect");
    dde->last_error = (Q93DdeGetLastError) q93_proc("USER32.DLL", "DdeGetLastError");
    dde->uninitialize = (Q93DdeUninitialize) q93_proc("USER32.DLL", "DdeUninitialize");
    dde->query = (Q93DdeQueryString) q93_proc("USER32.DLL", "DdeQueryStringA");
    q93_pack = (Q93PackDDElParam) q93_proc("USER32.DLL", "PackDDElParam");
    q93_unpack = (Q93UnpackDDElParam) q93_proc("USER32.DLL", "UnpackDDElParam");
    q93_free_packed = (Q93FreeDDElParam) q93_proc("USER32.DLL", "FreeDDElParam");
    q93_dde_pack();
    if (dde->initialize == NULL || dde->create == NULL || dde->free_string == NULL ||
        dde->connect == NULL || dde->transact == NULL || dde->free_data == NULL ||
        dde->disconnect == NULL || dde->last_error == NULL || dde->uninitialize == NULL ||
        dde->query == NULL) {
        q93_absent("DDEML");
        return;
    }
    InitializeCriticalSection(&q93_event_lock);
    q93_server_ready = CreateEventA(NULL, FALSE, FALSE, NULL);
    threads[0] = CreateThread(NULL, 0, q93_server_thread, (LPVOID) 1, 0, &started);
    WaitForSingleObject(q93_server_ready, 5000);
    threads[1] = CreateThread(NULL, 0, q93_server_thread, (LPVOID) 2, 0, &started);
    WaitForSingleObject(q93_server_ready, 5000);
    probe_name_window(q93_servers[1], "s1");
    probe_name_window(q93_servers[2], "s2");
    q93_pump(200);
    q93_own_windows("before");

    answer = dde->initialize(&id, q93_callback, APPCMD_CLIENTONLY, 0);
    q93_dde_instance = id;
    probe_start("init");
    probe_hex("r", answer);
    probe_hex("id", id);
    probe_hex("err", dde->last_error(id));
    probe_end();
    q93_own_windows("inited");
    answer = dde->initialize(&second, q93_callback, APPCMD_CLIENTONLY, 0);
    probe_start("init2");
    probe_hex("r", answer);
    probe_hex("id", second);
    probe_s32("un", dde->uninitialize(second));
    probe_end();

    none = dde->create(id, "W95TNONE", CP_WINANSI);
    none_again = dde->create(id, "W95TNONE", CP_WINANSI);
    server = dde->create(id, "Q93SRV", CP_WINANSI);
    topic = dde->create(id, "Q93TOP", CP_WINANSI);
    empty = dde->create(id, "", CP_WINANSI);
    probe_start("hsz");
    probe_hex("none", (DWORD) none);
    probe_hex("again", (DWORD) none_again);
    probe_hex("srv", (DWORD) server);
    probe_hex("empty", (DWORD) empty);
    probe_hex("err", dde->last_error(id));
    probe_end();
    text[0] = '\0';
    length = dde->query(id, server, text, sizeof(text), CP_WINANSI);
    probe_start("query");
    probe_u32("n", length);
    probe_short_text("t", text);
    probe_u32("size", dde->query(id, server, NULL, 0, CP_WINANSI));
    text[0] = '\0';
    GlobalGetAtomNameA((ATOM) server, text, sizeof(text));
    probe_short_text("atom", text);
    probe_end();
    probe_start("hszbad");
    probe_hex("h", (DWORD) dde->create(0, "Q93BAD", CP_WINANSI));
    probe_hex("err", dde->last_error(0));
    probe_end();

    q93_observing = 1;
    started = GetTickCount();
    conversation = dde->connect(id, none, none, NULL);
    probe_start("conn");
    probe_str("c", "none");
    probe_hex("h", (DWORD) conversation);
    probe_hex("err", dde->last_error(id));
    probe_str("ms", q93_bucket(GetTickCount() - started));
    probe_end();
    q93_pump(100);
    q93_events_print("none");
    q93_calls_print("none");

    conversation = dde->connect(id, server, topic, NULL);
    q93_observing = 0;
    probe_start("conn");
    probe_str("c", "s1");
    probe_u32("set", conversation != 0);
    probe_hex("err", dde->last_error(id));
    probe_end();
    q93_pump(100);
    q93_events_print("s1");
    q93_client_describe("s1", q93_client_window);
    q93_own_windows("talking");
    if (conversation != 0) {
        q93_execute("ack", conversation, Q93_ACK, 2000);
        q93_execute("nack", conversation, Q93_NACK, 2000);
        q93_execute("busy", conversation, Q93_BUSY, 2000);
        q93_execute("silent", conversation, Q93_SILENT, 300);
        q93_execute("late", conversation, Q93_LATE, 300);
        q93_calls_print("talk");
        SendMessageA(q93_servers[1], Q93_END_TALK, (WPARAM) q93_client_window, 0);
        q93_pump(300);
        q93_events_print("ended");
        q93_calls_print("ended");
        q93_execute("dead", conversation, Q93_ACK, 500);
        probe_start("disc");
        probe_str("c", "dead");
        probe_s32("r", dde->disconnect(conversation));
        probe_hex("err", dde->last_error(id));
        probe_end();
    }
    q93_execute("zero", 0, Q93_ACK, 500);
    probe_start("freed");
    probe_str("c", "values");
    probe_s32("z", dde->free_data(0));
    probe_hex("ze", dde->last_error(id));
    probe_s32("one", dde->free_data((HDDEDATA) 1));
    probe_hex("oe", dde->last_error(id));
    probe_end();

    q93_both_answer = 1;
    q93_observing = 1;
    conversation = dde->connect(id, server, topic, NULL);
    q93_observing = 0;
    q93_both_answer = 0;
    probe_start("conn");
    probe_str("c", "both");
    probe_u32("set", conversation != 0);
    probe_hex("err", dde->last_error(id));
    probe_end();
    q93_pump(200);
    q93_events_print("both");
    if (conversation != 0) {
        started = GetTickCount();
        probe_start("disc");
        probe_str("c", "both");
        probe_s32("r", dde->disconnect(conversation));
        probe_hex("err", dde->last_error(id));
        probe_str("ms", q93_bucket(GetTickCount() - started));
        probe_end();
        q93_pump(200);
        q93_events_print("bothend");
    }
    q93_calls_print("both");

    other = CreateThread(NULL, 0, q93_other_thread, NULL, 0, &started);
    WaitForSingleObject(other, 5000);
    CloseHandle(other);
    probe_start("other");
    probe_hex("h", q93_other_hsz);
    probe_hex("err", q93_other_error);
    probe_end();

    probe_start("unhsz");
    probe_s32("a", dde->free_string(id, none));
    probe_s32("b", dde->free_string(id, none_again));
    probe_s32("c", dde->free_string(id, none));
    probe_s32("d", dde->free_string(id, server));
    probe_s32("e", dde->free_string(id, topic));
    probe_hex("err", dde->last_error(id));
    probe_end();
    probe_start("uninit");
    probe_s32("r", dde->uninitialize(id));
    probe_hex("err", dde->last_error(id));
    probe_s32("again", dde->uninitialize(id));
    probe_end();
    q93_pump(100);
    q93_own_windows("done");
    q93_calls_print("done");
    PostMessageA(q93_servers[1], WM_QUIT, 0, 0);
    PostMessageA(q93_servers[2], WM_QUIT, 0, 0);
    WaitForSingleObject(threads[0], 5000);
    WaitForSingleObject(threads[1], 5000);
    CloseHandle(threads[0]);
    CloseHandle(threads[1]);
    CloseHandle(q93_server_ready);
    DeleteCriticalSection(&q93_event_lock);
}

/* ---- Q93OPEN: the old-style Open box ------------------------------------------------------- */

#define Q93_OPEN_TIMER 0x9393
#define Q93_EDT1 1152
#define Q93_LST2 1121
#define Q93_CMB2 1137
#define Q93_STC1 1088
#define Q93_OWN_EDIT 1039
#define Q93_OWN_CHECK 1041
/* WinRAR's flags: HIDEREADONLY, NOCHANGEDIR, SHOWHELP, ENABLEHOOK, ENABLETEMPLATE, NOVALIDATE,
 * NOTESTFILECREATE. */
#define Q93_WINRAR_FLAGS 0x0001017CUL

typedef BOOL(APIENTRY *Q93GetOpenFileName)(LPOPENFILENAMEA open);
typedef DWORD(APIENTRY *Q93CommDlgExtendedError)(void);

typedef struct Q93OpenCase
{
    const char *label;
    int templated;
    int navigate;
    int cancel;
} Q93OpenCase;

static const Q93OpenCase q93_open_cases[] = {
    {"tmpl", 1, 0, 0},
    {"nav", 1, 1, 0},
    {"cancel", 1, 0, 1},
    {"std", 0, 0, 0},
};

static const Q93OpenCase *q93_open_case;
static OPENFILENAMEA q93_open;
static DWORD q93_open_step;
static DWORD q93_hook_index;
static DWORD q93_hook_noise;
static UINT q93_registered[4];
static const char *const q93_registered_names[4] = {"lbsel", "share", "fileok", "help"};

static void q93_hook_head(const char *tag)
{
    probe_start(tag);
    probe_str("c", q93_open_case->label);
    probe_u32("i", q93_hook_index);
    q93_hook_index++;
}

static int q93_hook_is_noise(UINT message)
{
    return message == WM_PAINT || message == WM_ERASEBKGND || message == WM_NCPAINT ||
           (message >= 0x0132 && message <= 0x0138) || message == 0x0019 ||
           message == WM_NCHITTEST || message == WM_SETCURSOR || message == WM_TIMER ||
           message == WM_ENTERIDLE || message == WM_GETDLGCODE || message == 0x0118 ||
           (message >= WM_MOUSEFIRST && message <= 0x020A) ||
           (message >= WM_NCMOUSEMOVE && message <= 0x00A9);
}

static void q93_control(HWND dialog, HWND control)
{
    char class_name[24];
    RECT rect;
    POINT corner;

    class_name[0] = '\0';
    GetClassNameA(control, class_name, sizeof(class_name));
    GetWindowRect(control, &rect);
    corner.x = rect.left;
    corner.y = rect.top;
    ScreenToClient(dialog, &corner);
    rect.right += corner.x - rect.left;
    rect.bottom += corner.y - rect.top;
    rect.left = corner.x;
    rect.top = corner.y;
    q93_line[0] = '\0';
    GetWindowTextA(control, q93_line, sizeof(q93_line));
    probe_start("ctl");
    probe_str("c", q93_open_case->label);
    probe_s32("id", GetDlgCtrlID(control));
    probe_short_text("cl", class_name);
    probe_rect("r", &rect);
    probe_end();
    probe_start("ctl2");
    probe_str("c", q93_open_case->label);
    probe_s32("id", GetDlgCtrlID(control));
    probe_hex("st", (DWORD) GetWindowLongA(control, GWL_STYLE));
    probe_short_text("t", q93_line);
    probe_end();
}

static void q93_box_state(HWND dialog, const char *when)
{
    q93_line[0] = '\0';
    GetDlgItemTextA(dialog, Q93_STC1, q93_line, sizeof(q93_line));
    probe_start("box");
    probe_str("c", q93_open_case->label);
    probe_str("w", when);
    probe_short_text("stc1", q93_line);
    q93_line[0] = '\0';
    GetDlgItemTextA(dialog, Q93_EDT1, q93_line, sizeof(q93_line));
    probe_short_text("edt1", q93_line);
    probe_end();
    q93_items("lst2", when, GetDlgItem(dialog, Q93_LST2), 0);
    q93_items("cmb2", when, GetDlgItem(dialog, Q93_CMB2), 1);
}

static void q93_hook_init(HWND dialog, LPARAM lparam)
{
    const OPENFILENAMEA *seen = (const OPENFILENAMEA *) lparam;
    RECT rect;
    HWND control;

    GetWindowRect(dialog, &rect);
    q93_hook_head("hinit");
    probe_str("l", seen == &q93_open ? "same" : "other");
    probe_hex("cust", seen != NULL ? seen->lCustData : 0);
    probe_hex("st", (DWORD) GetWindowLongA(dialog, GWL_STYLE));
    probe_end();
    probe_start("boxr");
    probe_str("c", q93_open_case->label);
    probe_rect("r", &rect);
    q93_line[0] = '\0';
    GetWindowTextA(dialog, q93_line, sizeof(q93_line));
    probe_short_text("t", q93_line);
    probe_end();
    for (control = GetWindow(dialog, GW_CHILD); control != NULL;
         control = GetWindow(control, GW_HWNDNEXT)) {
        q93_control(dialog, control);
    }
    q93_box_state(dialog, "init");
    q93_open_step = 0;
    SetTimer(dialog, Q93_OPEN_TIMER, 300, NULL);
}

static void q93_hook_tick(HWND dialog)
{
    HWND list = GetDlgItem(dialog, Q93_LST2);
    LRESULT index;
    char name[16];

    q93_open_step++;
    if (q93_open_step == 1) {
        if (q93_open_case->templated) {
            SetDlgItemTextA(dialog, Q93_OWN_EDIT, "c:\\w95t\\tmp\\q93\\sub");
        } else {
            SetDlgItemTextA(dialog, Q93_EDT1, "A.TXT");
        }
        return;
    }
    if (q93_open_step == 2 && q93_open_case->navigate) {
        for (index = 0; index < SendMessageA(list, LB_GETCOUNT, 0, 0); index++) {
            name[0] = '\0';
            SendMessageA(list, LB_GETTEXT, (WPARAM) index, (LPARAM) name);
            if (q93_same_prefix(name, "SUB") && name[3] == '\0') {
                SendMessageA(list, LB_SETCURSEL, (WPARAM) index, 0);
                SendMessageA(dialog, WM_COMMAND, MAKEWPARAM(Q93_LST2, LBN_DBLCLK), (LPARAM) list);
                break;
            }
        }
        return;
    }
    if (q93_open_step == 3) {
        q93_box_state(dialog, "before");
        probe_shot(q93_open_case->label, 0);
        return;
    }
    if (q93_open_step == 4) {
        KillTimer(dialog, Q93_OPEN_TIMER);
        if (q93_open_case->cancel) {
            PostMessageA(dialog, WM_COMMAND, MAKEWPARAM(IDCANCEL, BN_CLICKED),
                         (LPARAM) GetDlgItem(dialog, IDCANCEL));
        } else {
            PostMessageA(dialog, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED),
                         (LPARAM) GetDlgItem(dialog, IDOK));
        }
    }
}

static UINT APIENTRY q93_hook(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    const char *name;
    DWORD index;

    if (message == WM_INITDIALOG) {
        q93_hook_init(dialog, lparam);
        return TRUE;
    }
    if (message == WM_TIMER && wparam == Q93_OPEN_TIMER) {
        q93_hook_tick(dialog);
        return TRUE;
    }
    for (index = 0; index < 4; index++) {
        if (q93_registered[index] != 0 && message == q93_registered[index]) {
            q93_hook_head("hreg");
            probe_str("m", q93_registered_names[index]);
            probe_hex("w", (DWORD) wparam);
            probe_str("l", lparam == (LPARAM) &q93_open ? "same" : lparam == 0 ? "null" : "other");
            probe_end();
            return 0;
        }
    }
    if (q93_hook_is_noise(message)) {
        q93_hook_noise++;
        return 0;
    }
    name = probe_message_name(message);
    q93_hook_head("hk");
    if (name != NULL) {
        probe_str("m", name);
    } else {
        probe_hex("m", message);
    }
    if (message == WM_COMMAND) {
        probe_s32("id", (long) LOWORD(wparam));
        probe_hex("code", (DWORD) HIWORD(wparam));
    } else if (message == WM_MEASUREITEM || message == WM_DRAWITEM || message == WM_DELETEITEM) {
        probe_s32("id", (long) wparam);
    } else {
        probe_hex("w", (DWORD) wparam);
    }
    probe_end();
    if (message == WM_COMMAND && LOWORD(wparam) == IDOK && q93_open_case->templated) {
        q93_line[0] = '\0';
        GetDlgItemTextA(dialog, Q93_OWN_EDIT, q93_line, sizeof(q93_line));
        probe_start("hok");
        probe_str("c", q93_open_case->label);
        probe_short_text("own", q93_line);
        probe_end();
    }
    return 0;
}

static void q93_open_run(Q93GetOpenFileName call, Q93CommDlgExtendedError extended,
                         const Q93OpenCase *item)
{
    char file[MAX_PATH];
    char current[MAX_PATH];
    BOOL answer;
    DWORD error;

    q93_open_case = item;
    q93_hook_index = 0;
    q93_hook_noise = 0;
    file[0] = '\0';
    probe_zero(&q93_open, sizeof(q93_open));
    q93_open.lStructSize = sizeof(q93_open);
    q93_open.hwndOwner = q93_main;
    q93_open.hInstance = q93_instance;
    q93_open.lpstrFile = file;
    q93_open.nMaxFile = sizeof(file);
    q93_open.lpstrTitle = "Q93 options";
    q93_open.lCustData = 0x93;
    q93_open.lpfnHook = q93_hook;
    if (item->templated) {
        q93_open.lpstrFilter = "_\0_\0";
        q93_open.Flags = Q93_WINRAR_FLAGS;
        q93_open.lpTemplateName = Q93_PATH_DIALOG;
    } else {
        q93_open.lpstrFilter = "Text (*.txt)\0*.txt\0All (*.*)\0*.*\0";
        q93_open.nFilterIndex = 1;
        q93_open.Flags = OFN_ENABLEHOOK | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    }
    SetCurrentDirectoryA(Q93_WORK);
    SetLastError(Q93_SENTINEL);
    answer = call(&q93_open);
    error = GetLastError();
    current[0] = '\0';
    GetCurrentDirectoryA(sizeof(current), current);
    probe_start("open");
    probe_str("c", item->label);
    probe_s32("r", answer);
    probe_hex("err", error);
    probe_hex("ext", extended());
    probe_hex("fl", q93_open.Flags);
    probe_end();
    probe_start("open2");
    probe_str("c", item->label);
    q93_path_text("file", file, Q93_WORK);
    probe_u32("off", q93_open.nFileOffset);
    probe_u32("ext", q93_open.nFileExtension);
    q93_path_text("cd", current, Q93_WORK);
    probe_u32("noise", q93_hook_noise != 0);
    probe_end();
}

static void q93_oldopen(void)
{
    Q93GetOpenFileName call = (Q93GetOpenFileName) q93_proc("COMDLG32.DLL", "GetOpenFileNameA");
    Q93CommDlgExtendedError extended =
        (Q93CommDlgExtendedError) q93_proc("COMDLG32.DLL", "CommDlgExtendedError");
    DWORD index;

    if (call == NULL || extended == NULL) {
        q93_absent("GetOpenFileNameA");
        return;
    }
    q93_registered[0] = RegisterWindowMessageA(LBSELCHSTRINGA);
    q93_registered[1] = RegisterWindowMessageA(SHAREVISTRINGA);
    q93_registered[2] = RegisterWindowMessageA(FILEOKSTRINGA);
    q93_registered[3] = RegisterWindowMessageA(HELPMSGSTRINGA);
    q93_dir_tree(1);
    ShowWindow(q93_main, SW_SHOWNORMAL);
    q93_pump(200);
    for (index = 0; index < sizeof(q93_open_cases) / sizeof(q93_open_cases[0]); index++) {
        q93_open_run(call, extended, &q93_open_cases[index]);
    }
    ShowWindow(q93_main, SW_HIDE);
    q93_dir_tree(0);
}

/* ---- the entry ------------------------------------------------------------------------------- */

static const Q93Mode q93_modes[] = {
    {"/oem", Q93_OEM_ID, q93_oem},
    {"/thread", Q93_THREAD_ID, q93_thread},
    {"/prio", Q93_PRIO_ID, q93_prio},
    {"/findexe", Q93_FEXE_ID, q93_findexe},
    {"/dde", Q93_DDE_ID, q93_dde},
    {"/share", Q93_SHARE_ID, q93_share},
    {"/oldopen", Q93_OPEN_ID, q93_oldopen},
};

void w95t_entry(void)
{
    char depth[8];
    void (*run)(void) = q93_dir;
    DWORD length;
    DWORD last = 0;
    DWORD index;

    probe_no_fault_box();
    q93_instance = GetModuleHandleA(NULL);
    length = GetModuleFileNameA(NULL, q93_self, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        q93_self[0] = '\0';
        length = 0;
    }
    for (index = 0; index < length; index++) {
        if (q93_self[index] == '\\') {
            last = index;
        }
    }
    for (index = 0; index < last; index++) {
        q93_bin[index] = q93_self[index];
    }
    q93_bin[last] = '\0';
    if (probe_has_argument(Q93_KID)) {
        q93_share_child();
    }
    if (probe_has_argument(Q93_WAIT)) {
        q93_wait_child();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q93_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(Q93_CODE | 0xEE);
    }
    SetEnvironmentVariableA(Q93_DEPTH, "1");
    for (index = 0; index < sizeof(q93_modes) / sizeof(q93_modes[0]); index++) {
        if (probe_has_argument(q93_modes[index].word)) {
            run = q93_modes[index].run;
            q93_id = q93_modes[index].id;
            break;
        }
    }
    probe_begin(q93_id);
    probe_in_init(q93_id);
    probe_env("start");
    q93_start = GetTickCount();
    q93_register_all();
    q93_make_main();
    run();
    DestroyWindow(q93_main);
    probe_env("end");
    probe_finish();
}
