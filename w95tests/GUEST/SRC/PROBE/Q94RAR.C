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
 * WinRAR 2.00 itself, as Windows 95 runs it: its installer, its 3.1-style
 * WinRAR.exe and its console UnRAR.exe. A windowed program with no window of
 * its own; four entries share it, each with its own trace, after every other
 * entry because the first three change the machine and the last puts it back:
 *
 *   Q94RAR (no word): the installer (WINRAR20.EXE, RAR's interactive
 *     self-extractor) started from C:\W95T\WINRAR or this program's folder,
 *     its wizard driven by WM_COMMAND (Next, Next with Quick setup, Install
 *     WinRAR, Ok), each page's controls traced and photographed, then what it
 *     left: C:\WinRAR's files (names, sizes, attributes, times) and the
 *     classes it wrote under HKEY_CLASSES_ROOT;
 *   Q94XTRC (/extract): C:\WinRAR\WinRAR.exe opening C:\WinRAR\UnRARDLL.rar:
 *     its windows traced and photographed; Select all, Test, then Extract
 *     (no box: the files land beside the archive, and where they landed is
 *     traced), then Extract... through its Extract options box (an old-style
 *     Open box from its own template: its folder list double-clicked down to
 *     C:\W95T\TMP\Q94X, OK) into that folder, the files and their CRCs; its
 *     Select drive box's list; then closed;
 *   Q94UNRAR (/unrar): UnRAR.exe x of the same archive into C:\W95T\TMP\Q94U,
 *     its output (a file given as its standard handles) and the files;
 *   Q94CLEAN (/clean): the Program Manager group the installer made removed by
 *     DDE ([DeleteGroup(WinRAR 2.0)]), the classes it wrote that were not there
 *     before deleted and those that were given back their old default values,
 *     or none where they had none (as Q94RAR, or the first entry to install,
 *     recorded them in C:\W95T\Q94PRE.DAT), and C:\WinRAR
 *     and the outputs deleted, so that the reference image keeps nothing;
 *   Q94PM (/progman), for a copy that runs Explorer: what the shell makes of
 *     Program Manager's DDE commands, the ones WinRAR's installer sends among
 *     them: CreateGroup, two AddItems, ShowGroup, then the group's folder under
 *     the Start menu (each shortcut's name, size and bytes), then DeleteGroup
 *     and the folder again. Under Program Manager it says so and does nothing.
 *
 * Run alone (as this project's tests run each entry), /extract and /unrar
 * first install WinRAR quietly when C:\WinRAR\WinRAR.exe is not there, and
 * say only that they did. A watchdog thread closes any box nobody expects
 * with Cancel or No, never OK or Yes, and says so. Only the first thread
 * writes lines.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"
#include <dde.h>
#include <ddeml.h>

#define Q94_INSTALL_ID "Q94RAR"
#define Q94_EXTRACT_ID "Q94XTRC"
#define Q94_UNRAR_ID "Q94UNRAR"
#define Q94_CLEAN_ID "Q94CLEAN"
#define Q94_DEPTH "Q94DEPTH"
#define Q94_CODE 0x94000000UL
#define Q94_SENTINEL 0x94949494UL

#define Q94_TMP "C:\\W95T\\TMP"
#define Q94_HOME "C:\\WinRAR"
#define Q94_PRE "C:\\W95T\\Q94PRE.DAT"
#define Q94_XOUT "C:\\W95T\\TMP\\Q94X"
#define Q94_UOUT "C:\\W95T\\TMP\\Q94U"
#define Q94_ULOG "C:\\W95T\\TMP\\Q94U.TXT"
#define Q94_ARCHIVE "C:\\WinRAR\\UnRARDLL.rar"
#define Q94_SETUP_TITLE "WinRAR 2.00 setup"
#define Q94_PM_ID "Q94PM"
#define Q94_PM_GROUP "C:\\WINDOWS\\Start Menu\\Programs\\W95T Q94"
#define Q94_TEXT 300
#define Q94_FILES 48
#define Q94_PAGE_MS 15000
#define Q94_INSTALL_MS 40000
#define Q94_STEP_MS 150

/* The installer's buttons (its SETUP, SETUPMODE, INSTALL and DONE dialogs). */
#define Q94_NEXT 102
#define Q94_DONE_OK 101

/* WinRAR.exe's menu: Change drive and Select all. */
#define Q94_CHANGE_DRIVE 206
#define Q94_SELECT_ALL 115
/* Its Extract options box: its own path edit. */
#define Q94_PATH_EDIT 1039
#define Q94_STC1 1088
#define Q94_LST2 1121

typedef UINT(WINAPI *Q94DdeInitialize)(LPDWORD instance, PFNCALLBACK callback, DWORD flags,
                                       DWORD reserved);
typedef HSZ(WINAPI *Q94DdeCreateStringHandle)(DWORD instance, LPCSTR text, int code_page);
typedef BOOL(WINAPI *Q94DdeFreeStringHandle)(DWORD instance, HSZ string);
typedef HCONV(WINAPI *Q94DdeConnect)(DWORD instance, HSZ service, HSZ topic, PCONVCONTEXT context);
typedef HDDEDATA(WINAPI *Q94DdeClientTransaction)(LPBYTE data, DWORD size, HCONV conversation,
                                                  HSZ item, UINT format, UINT type, DWORD timeout,
                                                  LPDWORD result);
typedef BOOL(WINAPI *Q94DdeDisconnect)(HCONV conversation);
typedef BOOL(WINAPI *Q94DdeUninitialize)(DWORD instance);

typedef struct Q94Mode
{
    const char *word;
    const char *id;
    void (*run)(void);
} Q94Mode;

/* A class the installer may write, and whether it was there before. */
typedef struct Q94Key
{
    const char *name;
    const char *value_of;
} Q94Key;

static const Q94Key q94_keys[] = {
    {".rar", ".rar"},
    {"RAR.Archive", "RAR.Archive"},
    {".zip", ".zip"},
    {"ZIP.Archive", "ZIP.Archive"},
    {".arj", ".arj"},
    {"ARJ.Archive", "ARJ.Archive"},
    {".lzh", ".lzh"},
    {"LZH.Archive", "LZH.Archive"},
};

#define Q94_KEYS (sizeof(q94_keys) / sizeof(q94_keys[0]))
#define Q94_VALUE 64

static const char *const q94_values[] = {
    ".rar",
    "RAR.Archive",
    "RAR.Archive\\DefaultIcon",
    "RAR.Archive\\shell\\open\\command",
    ".zip",
    "ZIP.Archive",
    "ZIP.Archive\\DefaultIcon",
    "ZIP.Archive\\shell\\open\\command",
    ".arj",
    "ARJ.Archive\\shell\\open\\command",
    ".lzh",
    "LZH.Archive\\shell\\open\\command",
};

static const char *q94_id = Q94_INSTALL_ID;
static char q94_self[MAX_PATH];
static char q94_bin[MAX_PATH];
static char q94_installer[MAX_PATH];
static char q94_text[Q94_TEXT];
static DWORD q94_pid;
static int q94_quiet;
static volatile LONG q94_guard_on;
static volatile LONG q94_guard_seen;
static char q94_guard_title[32];

/* ---- helpers ------------------------------------------------------------------------------ */

static void q94_copy(char *target, const char *source, DWORD size)
{
    DWORD index;

    for (index = 0; index + 1 < size && source[index] != '\0'; index++) {
        target[index] = source[index];
    }
    target[index] = '\0';
}

static DWORD q94_length(const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }
    return length;
}

static void q94_join(char *target, const char *folder, const char *name)
{
    DWORD length;

    q94_copy(target, folder, MAX_PATH);
    length = q94_length(target);
    if (length + 1 < MAX_PATH) {
        target[length] = '\\';
        target[length + 1] = '\0';
        length++;
    }
    q94_copy(target + length, name, MAX_PATH - length);
}

static int q94_same(const char *a, const char *b)
{
    DWORD index;

    for (index = 0;; index++) {
        char x = a[index];
        char y = b[index];

        if (x >= 'a' && x <= 'z') {
            x = (char) (x - 'a' + 'A');
        }
        if (y >= 'a' && y <= 'z') {
            y = (char) (y - 'a' + 'A');
        }
        if (x != y) {
            return 0;
        }
        if (x == '\0') {
            return 1;
        }
    }
}

static void q94_say(const char *tag, const char *key, const char *value)
{
    probe_start(tag);
    probe_str(key, value);
    probe_end();
}

static int q94_exists(const char *path)
{
    return GetFileAttributesA(path) != 0xFFFFFFFFUL;
}

static void q94_pump(DWORD ms)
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
        Sleep(20);
    } while (1);
}

/* ---- windows of the driven program ---------------------------------------------------------- */

typedef struct Q94Find
{
    DWORD pid;
    const char *class_name;
    const char *title;
    HWND skip;
    HWND found;
} Q94Find;

static BOOL CALLBACK q94_find_one(HWND window, LPARAM data)
{
    Q94Find *find = (Q94Find *) data;
    DWORD pid = 0;
    char text[64];

    if (window == find->skip || !IsWindowVisible(window)) {
        return TRUE;
    }
    GetWindowThreadProcessId(window, &pid);
    if (pid != find->pid) {
        return TRUE;
    }
    if (find->class_name != NULL) {
        text[0] = '\0';
        GetClassNameA(window, text, sizeof(text));
        if (!q94_same(text, find->class_name)) {
            return TRUE;
        }
    }
    if (find->title != NULL) {
        text[0] = '\0';
        GetWindowTextA(window, text, sizeof(text));
        if (!q94_same(text, find->title)) {
            return TRUE;
        }
    }
    find->found = window;
    return FALSE;
}

/* A visible top-level window of the driven process, waited for up to @p ms. */
static HWND q94_wait_window(const char *class_name, const char *title, HWND skip, DWORD ms)
{
    DWORD start = GetTickCount();
    Q94Find find;

    find.pid = q94_pid;
    find.class_name = class_name;
    find.title = title;
    find.skip = skip;
    do {
        find.found = NULL;
        EnumWindows(q94_find_one, (LPARAM) &find);
        if (find.found != NULL) {
            q94_pump(Q94_STEP_MS);
            return find.found;
        }
        q94_pump(50);
    } while (GetTickCount() - start < ms);
    return NULL;
}

static void q94_control(const char *tag, HWND parent, HWND control)
{
    char class_name[24];
    RECT rect;
    POINT corner;

    class_name[0] = '\0';
    GetClassNameA(control, class_name, sizeof(class_name));
    GetWindowRect(control, &rect);
    corner.x = rect.left;
    corner.y = rect.top;
    ScreenToClient(parent, &corner);
    rect.right += corner.x - rect.left;
    rect.bottom += corner.y - rect.top;
    rect.left = corner.x;
    rect.top = corner.y;
    q94_text[0] = '\0';
    GetWindowTextA(control, q94_text, sizeof(q94_text));
    probe_start(tag);
    probe_s32("id", GetDlgCtrlID(control));
    probe_short_text("cl", class_name);
    probe_rect("r", &rect);
    probe_hex("st", (DWORD) GetWindowLongA(control, GWL_STYLE));
    probe_end();
    probe_start(tag);
    probe_s32("id", GetDlgCtrlID(control));
    probe_u32("vis", IsWindowVisible(control) != 0);
    probe_u32("en", IsWindowEnabled(control) != 0);
    probe_short_text("t", q94_text);
    probe_end();
}

/* A top-level window and its children, two levels down. */
static void q94_window(const char *label, HWND window)
{
    char class_name[24];
    RECT rect;
    HWND child;
    HWND grandchild;

    class_name[0] = '\0';
    GetClassNameA(window, class_name, sizeof(class_name));
    GetWindowRect(window, &rect);
    q94_text[0] = '\0';
    GetWindowTextA(window, q94_text, sizeof(q94_text));
    probe_start("win");
    probe_str("c", label);
    probe_short_text("cl", class_name);
    probe_rect("r", &rect);
    probe_hex("st", (DWORD) GetWindowLongA(window, GWL_STYLE));
    probe_end();
    probe_start("wint");
    probe_str("c", label);
    probe_short_text("t", q94_text);
    probe_hex("ex", (DWORD) GetWindowLongA(window, GWL_EXSTYLE));
    probe_end();
    for (child = GetWindow(window, GW_CHILD); child != NULL; child = GetWindow(child, GW_HWNDNEXT)) {
        q94_control("ctl", window, child);
        for (grandchild = GetWindow(child, GW_CHILD); grandchild != NULL;
             grandchild = GetWindow(grandchild, GW_HWNDNEXT)) {
            q94_control("ctl2", window, grandchild);
        }
    }
}

static void q94_list(const char *label, HWND list)
{
    LRESULT count;
    LRESULT index;

    if (list == NULL) {
        q94_say("list", "none", label);
        return;
    }
    count = SendMessageA(list, LB_GETCOUNT, 0, 0);
    probe_start("list");
    probe_str("c", label);
    probe_s32("n", (long) count);
    probe_end();
    for (index = 0; index < count && index < 32; index++) {
        q94_text[0] = '\0';
        SendMessageA(list, LB_GETTEXT, (WPARAM) index, (LPARAM) q94_text);
        probe_start("item");
        probe_str("c", label);
        probe_s32("i", (long) index);
        probe_short_text("t", q94_text);
        probe_end();
    }
}

static HWND q94_button(HWND parent, const char *text)
{
    HWND child;
    char found[32];

    for (child = GetWindow(parent, GW_CHILD); child != NULL; child = GetWindow(child, GW_HWNDNEXT)) {
        found[0] = '\0';
        GetWindowTextA(child, found, sizeof(found));
        if (q94_same(found, text)) {
            return child;
        }
    }
    return NULL;
}

static void q94_press(HWND dialog, int id)
{
    PostMessageA(dialog, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), (LPARAM) GetDlgItem(dialog, id));
}

/* A button's click as its parent hears it, posted, so that a modal box it opens never holds the
 * probe up. */
static void q94_click(HWND button)
{
    PostMessageA(GetParent(button), WM_COMMAND,
                 MAKEWPARAM(GetDlgCtrlID(button), BN_CLICKED), (LPARAM) button);
}

static void q94_shot(const char *name)
{
    if (!q94_quiet) {
        probe_shot(name, q94_pid);
    }
}

/* ---- the watchdog --------------------------------------------------------------------------- */

typedef struct Q94Guard
{
    HWND known[16];
    DWORD count;
} Q94Guard;

static BOOL CALLBACK q94_guard_each(HWND window, LPARAM data)
{
    Q94Guard *guard = (Q94Guard *) data;
    char class_name[16];
    HWND button;
    DWORD pid = 0;

    if (!IsWindowVisible(window)) {
        return TRUE;
    }
    class_name[0] = '\0';
    GetClassNameA(window, class_name, sizeof(class_name));
    if (!q94_same(class_name, "#32770")) {
        return TRUE;
    }
    GetWindowThreadProcessId(window, &pid);
    if (pid == q94_pid || pid == GetCurrentProcessId()) {
        return TRUE;
    }
    (void) guard;
    q94_guard_title[0] = '\0';
    GetWindowTextA(window, q94_guard_title, sizeof(q94_guard_title));
    InterlockedIncrement((LPLONG) &q94_guard_seen);
    button = GetDlgItem(window, IDCANCEL);
    if (button == NULL) {
        button = GetDlgItem(window, IDNO);
    }
    if (button != NULL) {
        PostMessageA(window, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(button), BN_CLICKED),
                     (LPARAM) button);
    } else {
        PostMessageA(window, WM_CLOSE, 0, 0);
    }
    return TRUE;
}

static DWORD WINAPI q94_guard_thread(LPVOID data)
{
    Q94Guard guard;

    (void) data;
    probe_zero(&guard, sizeof(guard));
    while (q94_guard_on) {
        EnumWindows(q94_guard_each, (LPARAM) &guard);
        Sleep(500);
    }
    return 0;
}

/* ---- the installer -------------------------------------------------------------------------- */

static int q94_find_installer(void)
{
    static const char *const names[] = {"WINRAR20.EXE", "winrar200.exe"};
    DWORD index;

    q94_copy(q94_installer, "C:\\W95T\\WINRAR\\WINRAR20.EXE", MAX_PATH);
    if (q94_exists(q94_installer)) {
        return 1;
    }
    for (index = 0; index < 2; index++) {
        q94_join(q94_installer, q94_bin, names[index]);
        if (q94_exists(q94_installer)) {
            return 1;
        }
    }
    return 0;
}

static int q94_start(char *command, const char *folder, PROCESS_INFORMATION *process)
{
    STARTUPINFOA startup;

    probe_zero(&startup, sizeof(startup));
    probe_zero(process, sizeof(*process));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(NULL, command, NULL, NULL, FALSE, 0, NULL, folder, &startup, process)) {
        return 0;
    }
    q94_pid = process->dwProcessId;
    return 1;
}

/* Which wizard page a setup dialog is, by what it holds. */
static const char *q94_page(HWND dialog)
{
    if (GetDlgItem(dialog, 104) != NULL && GetDlgItem(dialog, 105) != NULL) {
        return "mode";
    }
    if (GetDlgItem(dialog, 114) != NULL) {
        return "install";
    }
    if (GetDlgItem(dialog, Q94_NEXT) != NULL && GetDlgItem(dialog, 101) != NULL &&
        GetDlgItem(dialog, 116) != NULL && GetDlgItem(dialog, 107) == NULL) {
        return "welcome";
    }
    if (GetDlgItem(dialog, 107) != NULL) {
        return "options";
    }
    if (GetDlgItem(dialog, Q94_DONE_OK) != NULL && GetDlgItem(dialog, Q94_NEXT) == NULL) {
        return "done";
    }
    return "other";
}

static HWND q94_next_page(HWND current, DWORD ms)
{
    HWND next = q94_wait_window("#32770", Q94_SETUP_TITLE, current, ms);

    if (next != NULL && !q94_quiet) {
        probe_start("page");
        probe_str("p", q94_page(next));
        probe_end();
    }
    return next;
}

static void q94_page_trace(const char *name, HWND dialog)
{
    if (!q94_quiet) {
        q94_window(name, dialog);
        q94_shot(name);
    }
}

/* Runs the whole wizard; answers 1 when the installer ended by itself after its last page. */
static int q94_install_run(void)
{
    PROCESS_INFORMATION process;
    char command[MAX_PATH + 4];
    HWND page;
    DWORD code = 0;
    int ended;

    if (!q94_find_installer()) {
        q94_say("setup", "found", "0");
        return 0;
    }
    q94_copy(command, q94_installer, sizeof(command));
    /* A copy synced again has lost C:\W95T\TMP (run 10's copy B: error 0x10B). */
    CreateDirectoryA(Q94_TMP, NULL);
    if (!q94_start(command, Q94_TMP, &process)) {
        probe_start("setup");
        probe_str("started", "0");
        probe_hex("err", GetLastError());
        probe_end();
        return 0;
    }
    page = q94_next_page(NULL, Q94_PAGE_MS);
    q94_page_trace("I01", page);
    if (page != NULL) {
        q94_press(page, Q94_NEXT);
        page = q94_next_page(page, Q94_PAGE_MS);
        q94_page_trace("I02", page);
    }
    if (page != NULL) {
        q94_press(page, Q94_NEXT);
        page = q94_next_page(page, Q94_PAGE_MS);
        q94_page_trace("I03", page);
    }
    if (page != NULL) {
        q94_press(page, Q94_NEXT);
        page = q94_next_page(page, Q94_INSTALL_MS);
        q94_page_trace("I04", page);
    }
    if (page != NULL) {
        q94_press(page, Q94_DONE_OK);
    }
    ended = WaitForSingleObject(process.hProcess, 10000) == WAIT_OBJECT_0;
    GetExitCodeProcess(process.hProcess, &code);
    if (!q94_quiet) {
        probe_start("setup");
        probe_u32("ended", ended);
        probe_hex("code", code);
        probe_end();
    }
    if (!ended) {
        TerminateProcess(process.hProcess, 0x94);
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return ended;
}

static void q94_time_text(char *text, const FILETIME *time)
{
    SYSTEMTIME parts;
    FILETIME local;
    DWORD length = 0;
    DWORD values[5];
    DWORD index;

    text[0] = '\0';
    if (!FileTimeToLocalFileTime(time, &local) || !FileTimeToSystemTime(&local, &parts)) {
        return;
    }
    values[0] = parts.wYear;
    values[1] = parts.wMonth;
    values[2] = parts.wDay;
    values[3] = parts.wHour;
    values[4] = parts.wMinute * 100 + parts.wSecond;
    for (index = 0; index < 5; index++) {
        DWORD value = values[index];
        char digits[8];
        DWORD count = 0;

        do {
            digits[count++] = (char) ('0' + value % 10);
            value /= 10;
        } while (value != 0);
        if (index > 0) {
            text[length++] = index == 3 ? 'T' : '-';
        }
        while (count > 0) {
            text[length++] = digits[--count];
        }
    }
    text[length] = '\0';
}

static DWORD q94_file_crc(const char *path)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    static BYTE buffer[4096];
    DWORD crc = 0;
    DWORD read;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    while (ReadFile(file, buffer, sizeof(buffer), &read, NULL) && read != 0) {
        crc = probe_crc32(crc, buffer, read);
    }
    CloseHandle(file);
    return crc;
}

/* A folder's entries in the order FindFirstFileA gives them, with each file's CRC. */
static DWORD q94_tree(const char *label, const char *folder, int crcs)
{
    WIN32_FIND_DATAA found;
    HANDLE search;
    char pattern[MAX_PATH];
    char path[MAX_PATH];
    char when[24];
    DWORD count = 0;

    q94_join(pattern, folder, "*.*");
    search = FindFirstFileA(pattern, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (found.cFileName[0] == '.') {
                continue;
            }
            count++;
            q94_time_text(when, &found.ftLastWriteTime);
            probe_start("file");
            probe_str("c", label);
            probe_short_text("n", found.cFileName);
            probe_short_text("s", found.cAlternateFileName);
            probe_u32("sz", found.nFileSizeLow);
            probe_end();
            probe_start("filex");
            probe_str("c", label);
            probe_short_text("n", found.cFileName);
            probe_hex("a", found.dwFileAttributes);
            probe_str("t", when);
            if (crcs && (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
                q94_join(path, folder, found.cFileName);
                probe_hex("crc", q94_file_crc(path));
            }
            probe_end();
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    probe_start("files");
    probe_str("c", label);
    probe_u32("n", count);
    probe_end();
    return count;
}

static void q94_classes(const char *label)
{
    DWORD index;
    LONG size;
    LONG status;

    for (index = 0; index < sizeof(q94_values) / sizeof(q94_values[0]); index++) {
        size = sizeof(q94_text);
        q94_text[0] = '\0';
        status = RegQueryValueA(HKEY_CLASSES_ROOT, q94_values[index], q94_text, &size);
        probe_start("cls");
        probe_str("c", label);
        probe_short_text("k", q94_values[index]);
        probe_s32("st", status);
        probe_end();
        if (status == ERROR_SUCCESS) {
            probe_start("clsv");
            probe_str("c", label);
            probe_short_text("k", q94_values[index]);
            probe_short_text("v", q94_text);
            probe_s32("sz", size);
            probe_end();
        }
    }
}

/* Which classes were there before the install, which of them had a default value, and that
 * value, kept for /clean. RegQueryValueA answers "" for a key with no default value as for one
 * whose value is "", and the reference's .zip has none (IE's Content Type alone): putting ""
 * back would leave the key one value more than it had. */
typedef struct Q94Pre
{
    DWORD mask;
    DWORD defaults;
    char values[Q94_KEYS][Q94_VALUE];
} Q94Pre;

static Q94Pre q94_pre;

static int q94_has_default(HKEY key)
{
    char name[Q94_VALUE];
    BYTE data[256];
    DWORD index;
    DWORD name_size;
    DWORD data_size;
    DWORD type;
    LONG status;

    for (index = 0; index < 64; index++) {
        name_size = sizeof(name);
        data_size = sizeof(data);
        status = RegEnumValueA(key, index, name, &name_size, NULL, &type, data, &data_size);
        if (status == ERROR_NO_MORE_ITEMS) {
            return 0;
        }
        if (status == ERROR_SUCCESS && name[0] == '\0') {
            return 1;
        }
    }
    return 0;
}

static void q94_pre_save(int quiet)
{
    HANDLE file;
    DWORD index;
    DWORD written;
    LONG size;
    HKEY key;

    probe_zero(&q94_pre, sizeof(q94_pre));
    for (index = 0; index < Q94_KEYS; index++) {
        if (RegOpenKeyA(HKEY_CLASSES_ROOT, q94_keys[index].name, &key) == ERROR_SUCCESS) {
            q94_pre.mask |= 1UL << index;
            if (q94_has_default(key)) {
                q94_pre.defaults |= 1UL << index;
            }
            RegCloseKey(key);
            size = Q94_VALUE;
            RegQueryValueA(HKEY_CLASSES_ROOT, q94_keys[index].name, q94_pre.values[index], &size);
        }
    }
    if (!quiet) {
        probe_start("pre");
        probe_hex("mask", q94_pre.mask);
        probe_end();
    }
    file = CreateFileA(Q94_PRE, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        WriteFile(file, &q94_pre, sizeof(q94_pre), &written, NULL);
        CloseHandle(file);
    }
}

static void q94_install(void)
{
    q94_pre_save(0);
    q94_classes("before");
    probe_check(q94_install_run(), "installer ended");
    q94_tree("home", Q94_HOME, 0);
    q94_classes("after");
}

/* /extract and /unrar alone: install first, quietly. */
static void q94_ensure(void)
{
    char program[MAX_PATH];
    int installed;

    q94_join(program, Q94_HOME, "WinRAR.exe");
    if (q94_exists(program)) {
        return;
    }
    if (!q94_exists(Q94_PRE)) {
        q94_pre_save(1);
    }
    q94_quiet = 1;
    installed = q94_install_run();
    probe_start("ensure");
    probe_u32("installed", installed);
    probe_end();
    probe_check(installed, "installed first");
    q94_quiet = 0;
}

/* ---- WinRAR.exe ----------------------------------------------------------------------------- */

static void q94_delete_tree(const char *folder)
{
    WIN32_FIND_DATAA found;
    HANDLE search;
    char pattern[MAX_PATH];
    char path[MAX_PATH];

    q94_join(pattern, folder, "*.*");
    search = FindFirstFileA(pattern, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (found.cFileName[0] == '.') {
                continue;
            }
            q94_join(path, folder, found.cFileName);
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                q94_delete_tree(path);
            } else {
                SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
                DeleteFileA(path);
            }
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    RemoveDirectoryA(folder);
}

static void q94_new_boxes(const char *label, HWND main_window)
{
    HWND box = q94_wait_window("#32770", NULL, main_window, 1500);

    if (box == NULL) {
        q94_say("nobox", "c", label);
        return;
    }
    q94_window(label, box);
    q94_shot(label);
    q94_press(box, IDOK);
    q94_pump(300);
}

/*
 * Down the Extract options box's folder list (lst2) to C:\W95T\TMP\Q94X by
 * double-clicks, as a user goes. WinRAR's path edit follows the box's current
 * folder (stc1), and is taken at OK; a path only set in the edit did not
 * survive to OK (run 10's copy B: WinRAR extracted beside the archive again).
 */
static int q94_navigate(HWND box)
{
    static const char *const steps[] = {"c:\\", "W95T", "TMP", "Q94X"};
    HWND list = GetDlgItem(box, Q94_LST2);
    char name[MAX_PATH];
    DWORD step;
    LRESULT count;
    LRESULT index;

    for (step = 0; step < sizeof(steps) / sizeof(steps[0]); step++) {
        count = SendMessageA(list, LB_GETCOUNT, 0, 0);
        for (index = 0; index < count; index++) {
            name[0] = '\0';
            SendMessageA(list, LB_GETTEXT, (WPARAM) index, (LPARAM) name);
            if (lstrcmpiA(name, steps[step]) == 0) {
                break;
            }
        }
        probe_start("nav");
        probe_u32("step", step);
        probe_s32("n", (long) count);
        probe_s32("at", index < count ? (long) index : -1);
        probe_end();
        if (index >= count) {
            return 0;
        }
        SendMessageA(list, LB_SETCURSEL, (WPARAM) index, 0);
        PostMessageA(box, WM_COMMAND, MAKEWPARAM(Q94_LST2, LBN_DBLCLK), (LPARAM) list);
        q94_pump(800);
    }
    name[0] = '\0';
    GetDlgItemTextA(box, Q94_STC1, name, sizeof(name));
    probe_start("navto");
    probe_short_text("stc1", name);
    name[0] = '\0';
    GetDlgItemTextA(box, Q94_PATH_EDIT, name, sizeof(name));
    probe_short_text("own", name);
    probe_end();
    return 1;
}

/* A file the plain Extract may have put beside the archive. */
static void q94_landed(const char *name)
{
    char path[MAX_PATH];
    HANDLE file;
    DWORD size = 0;

    q94_join(path, Q94_HOME, name);
    file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        size = GetFileSize(file, NULL);
        CloseHandle(file);
    }
    probe_start("landed");
    probe_short_text("n", name);
    probe_u32("there", file != INVALID_HANDLE_VALUE);
    probe_u32("sz", size);
    probe_hex("crc", file != INVALID_HANDLE_VALUE ? q94_file_crc(path) : 0);
    probe_end();
}

static void q94_extract(void)
{
    PROCESS_INFORMATION process;
    char command[MAX_PATH * 2];
    HWND main_window;
    HWND button;
    HWND box;
    DWORD code = 0;
    int ended;

    q94_ensure();
    q94_delete_tree(Q94_XOUT);
    CreateDirectoryA(Q94_TMP, NULL);
    CreateDirectoryA(Q94_XOUT, NULL);
    q94_copy(command, "C:\\WinRAR\\WinRAR.exe " Q94_ARCHIVE, sizeof(command));
    if (!q94_start(command, Q94_HOME, &process)) {
        probe_start("winrar");
        probe_str("started", "0");
        probe_hex("err", GetLastError());
        probe_end();
        probe_check(0, "WinRAR started");
        return;
    }
    main_window = q94_wait_window(NULL, NULL, NULL, Q94_PAGE_MS);
    probe_check(main_window != NULL, "WinRAR's window");
    if (main_window == NULL) {
        TerminateProcess(process.hProcess, 0x94);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        return;
    }
    q94_pump(1000);
    q94_window("W01", main_window);
    q94_shot("W01");

    PostMessageA(main_window, WM_COMMAND, Q94_SELECT_ALL, 0);
    q94_pump(500);
    button = q94_button(main_window, "&Test");
    probe_start("btn");
    probe_str("c", "test");
    probe_u32("found", button != NULL);
    probe_end();
    if (button != NULL) {
        q94_click(button);
        q94_pump(1500);
        q94_new_boxes("W02", main_window);
    }

    PostMessageA(main_window, WM_COMMAND, Q94_SELECT_ALL, 0);
    q94_pump(500);
    button = q94_button(main_window, "&Extract");
    probe_start("btn");
    probe_str("c", "plain");
    probe_u32("found", button != NULL);
    probe_end();
    if (button != NULL) {
        q94_click(button);
        q94_pump(3000);
        q94_new_boxes("W06", main_window);
        q94_landed("UnRARDLL.Txt");
        q94_landed("UnRAR.h");
        q94_landed("UnRAR.DLL");
        q94_tree("plainx", Q94_HOME "\\Example", 1);
    }

    PostMessageA(main_window, WM_COMMAND, Q94_SELECT_ALL, 0);
    q94_pump(500);
    button = q94_button(main_window, "Extr&act...");
    probe_start("btn");
    probe_str("c", "extract");
    probe_u32("found", button != NULL);
    probe_end();
    if (button != NULL) {
        q94_click(button);
        box = q94_wait_window("#32770", NULL, main_window, 5000);
        probe_check(box != NULL, "Extract options box");
        if (box != NULL) {
            q94_pump(500);
            q94_window("W03", box);
            q94_shot("W03");
            probe_check(q94_navigate(box), "the folder list down to Q94X");
            q94_pump(300);
            q94_press(box, IDOK);
            q94_pump(3000);
            q94_new_boxes("W04", main_window);
        }
    }
    probe_check(q94_tree("xout", Q94_XOUT, 1) > 0, "extracted through the box");
    q94_tree("xoutx", Q94_XOUT "\\Example", 1);

    PostMessageA(main_window, WM_COMMAND, Q94_CHANGE_DRIVE, 0);
    box = q94_wait_window("#32770", NULL, main_window, 3000);
    if (box != NULL) {
        q94_pump(300);
        q94_window("W05", box);
        q94_list("drives", GetDlgItem(box, 101));
        q94_shot("W05");
        q94_press(box, IDCANCEL);
        q94_pump(300);
    } else {
        q94_say("nobox", "c", "W05");
    }
    PostMessageA(main_window, WM_CLOSE, 0, 0);
    ended = WaitForSingleObject(process.hProcess, 8000) == WAIT_OBJECT_0;
    GetExitCodeProcess(process.hProcess, &code);
    probe_start("winrar");
    probe_u32("ended", ended);
    probe_hex("code", code);
    probe_end();
    if (!ended) {
        TerminateProcess(process.hProcess, 0x94);
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
}

/* ---- UnRAR.exe ------------------------------------------------------------------------------ */

static void q94_output(const char *path)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    static char buffer[8192];
    DWORD read = 0;
    DWORD start = 0;
    DWORD index;
    DWORD line = 0;

    if (file == INVALID_HANDLE_VALUE) {
        q94_say("out", "none", "1");
        return;
    }
    ReadFile(file, buffer, sizeof(buffer) - 1, &read, NULL);
    CloseHandle(file);
    buffer[read] = '\0';
    probe_start("outn");
    probe_u32("bytes", read);
    probe_end();
    for (index = 0; index <= read; index++) {
        if (index == read || buffer[index] == '\n') {
            DWORD end = index;
            char part[25];
            DWORD offset;

            if (end > start && buffer[end - 1] == '\r') {
                end--;
            }
            probe_start("out");
            probe_u32("l", line);
            for (offset = start; offset < end && offset < start + 72; offset += 24) {
                DWORD count;

                for (count = 0; count < 24 && offset + count < end; count++) {
                    part[count] = buffer[offset + count];
                }
                part[count] = '\0';
                probe_short_text(offset == start ? "a" : offset == start + 24 ? "b" : "c", part);
            }
            probe_end();
            line++;
            start = index + 1;
        }
    }
}

static void q94_unrar(void)
{
    PROCESS_INFORMATION process;
    STARTUPINFOA startup;
    SECURITY_ATTRIBUTES inherit;
    HANDLE log;
    char command[MAX_PATH * 2];
    DWORD code = 0;
    int ended = 0;

    q94_ensure();
    q94_delete_tree(Q94_UOUT);
    DeleteFileA(Q94_ULOG);
    CreateDirectoryA(Q94_TMP, NULL);
    CreateDirectoryA(Q94_UOUT, NULL);
    probe_zero(&inherit, sizeof(inherit));
    inherit.nLength = sizeof(inherit);
    inherit.bInheritHandle = TRUE;
    log = CreateFileA(Q94_ULOG, GENERIC_WRITE, FILE_SHARE_READ, &inherit, CREATE_ALWAYS,
                      FILE_ATTRIBUTE_NORMAL, NULL);
    probe_check(log != INVALID_HANDLE_VALUE, "output file");
    if (log == INVALID_HANDLE_VALUE) {
        return;
    }
    q94_copy(command, "C:\\WinRAR\\UnRAR.exe x -y " Q94_ARCHIVE " " Q94_UOUT "\\", sizeof(command));
    probe_zero(&startup, sizeof(startup));
    probe_zero(&process, sizeof(process));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = log;
    startup.hStdOutput = log;
    startup.hStdError = log;
    if (CreateProcessA(NULL, command, NULL, NULL, TRUE, DETACHED_PROCESS, NULL, Q94_HOME, &startup,
                       &process)) {
        ended = WaitForSingleObject(process.hProcess, 30000) == WAIT_OBJECT_0;
        GetExitCodeProcess(process.hProcess, &code);
        if (!ended) {
            TerminateProcess(process.hProcess, 0x94);
        }
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    CloseHandle(log);
    probe_start("unrar");
    probe_u32("ended", ended);
    probe_hex("code", code);
    probe_end();
    probe_check(ended, "UnRAR ended");
    q94_output(Q94_ULOG);
    q94_tree("uout", Q94_UOUT, 1);
    q94_tree("uoutx", Q94_UOUT "\\Example", 1);
}

/* ---- putting the machine back --------------------------------------------------------------- */

static HDDEDATA CALLBACK q94_callback(UINT type, UINT format, HCONV conversation, HSZ one, HSZ two,
                                      HDDEDATA data, DWORD data1, DWORD data2)
{
    (void) type;
    (void) format;
    (void) conversation;
    (void) one;
    (void) two;
    (void) data;
    (void) data1;
    (void) data2;
    return 0;
}

static void q94_drop_group(void)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");
    Q94DdeInitialize initialize = (Q94DdeInitialize) GetProcAddress(user, "DdeInitializeA");
    Q94DdeCreateStringHandle create =
        (Q94DdeCreateStringHandle) GetProcAddress(user, "DdeCreateStringHandleA");
    Q94DdeFreeStringHandle free_string =
        (Q94DdeFreeStringHandle) GetProcAddress(user, "DdeFreeStringHandle");
    Q94DdeConnect connect = (Q94DdeConnect) GetProcAddress(user, "DdeConnect");
    Q94DdeClientTransaction transact =
        (Q94DdeClientTransaction) GetProcAddress(user, "DdeClientTransaction");
    Q94DdeDisconnect disconnect = (Q94DdeDisconnect) GetProcAddress(user, "DdeDisconnect");
    Q94DdeUninitialize uninitialize = (Q94DdeUninitialize) GetProcAddress(user, "DdeUninitialize");
    char command[40];
    DWORD instance = 0;
    HSZ name;
    HCONV conversation;
    HDDEDATA answer = 0;

    if (initialize == NULL || create == NULL || free_string == NULL || connect == NULL ||
        transact == NULL || disconnect == NULL || uninitialize == NULL) {
        q94_say("pm", "dde", "absent");
        return;
    }
    if (initialize(&instance, q94_callback, APPCMD_CLIENTONLY, 0) != DMLERR_NO_ERROR) {
        q94_say("pm", "dde", "noinit");
        return;
    }
    name = create(instance, "PROGMAN", CP_WINANSI);
    conversation = connect(instance, name, name, NULL);
    if (conversation != 0) {
        q94_copy(command, "[DeleteGroup(WinRAR 2.0)]", sizeof(command));
        answer = transact((LPBYTE) command, q94_length(command) + 1, conversation, 0, 0,
                          XTYP_EXECUTE, 5000, NULL);
        disconnect(conversation);
    }
    free_string(instance, name);
    uninitialize(instance);
    probe_start("pm");
    probe_u32("conn", conversation != 0);
    probe_hex("r", (DWORD) answer);
    probe_end();
}

static LONG q94_drop_default(const char *name)
{
    HKEY key;
    LONG status = RegOpenKeyA(HKEY_CLASSES_ROOT, name, &key);

    if (status == ERROR_SUCCESS) {
        status = RegDeleteValueA(key, "");
        RegCloseKey(key);
    }
    return status;
}

static void q94_clean(void)
{
    HANDLE file;
    DWORD read = 0;
    DWORD index;

    q94_drop_group();
    probe_zero(&q94_pre, sizeof(q94_pre));
    file = CreateFileA(Q94_PRE, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        ReadFile(file, &q94_pre, sizeof(q94_pre), &read, NULL);
        CloseHandle(file);
    }
    probe_start("pre");
    probe_hex("mask", q94_pre.mask);
    probe_hex("def", q94_pre.defaults);
    probe_u32("read", read);
    probe_end();
    for (index = 0; read == sizeof(q94_pre) && index < Q94_KEYS; index++) {
        if ((q94_pre.mask & (1UL << index)) == 0) {
            probe_start("unkey");
            probe_short_text("k", q94_keys[index].name);
            probe_s32("st", RegDeleteKeyA(HKEY_CLASSES_ROOT, q94_keys[index].value_of));
            probe_end();
        } else if ((q94_pre.defaults & (1UL << index)) == 0) {
            probe_start("undef");
            probe_short_text("k", q94_keys[index].name);
            probe_s32("st", q94_drop_default(q94_keys[index].value_of));
            probe_end();
        } else {
            probe_start("rekey");
            probe_short_text("k", q94_keys[index].name);
            probe_s32("st", RegSetValueA(HKEY_CLASSES_ROOT, q94_keys[index].value_of, REG_SZ,
                                         q94_pre.values[index],
                                         q94_length(q94_pre.values[index])));
            probe_short_text("v", q94_pre.values[index]);
            probe_end();
        }
    }
    DeleteFileA(Q94_PRE);
    q94_delete_tree(Q94_XOUT);
    q94_delete_tree(Q94_UOUT);
    DeleteFileA(Q94_ULOG);
    q94_delete_tree(Q94_HOME);
    probe_start("gone");
    probe_u32("home", !q94_exists(Q94_HOME));
    probe_end();
}


/* ---- Program Manager's DDE under Explorer --------------------------------------------------- */

static void q94_dump_file(const char *label, const char *path)
{
    static const char digits[] = "0123456789ABCDEF";
    static BYTE data[2048];
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    char hex[28];
    DWORD read = 0;
    DWORD offset;
    DWORD index;

    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    ReadFile(file, data, sizeof(data), &read, NULL);
    CloseHandle(file);
    for (offset = 0; offset < read; offset += 12) {
        for (index = 0; index < 12 && offset + index < read; index++) {
            hex[2 * index] = digits[data[offset + index] >> 4];
            hex[2 * index + 1] = digits[data[offset + index] & 15];
        }
        hex[2 * index] = '\0';
        probe_start("lnk");
        probe_str("c", label);
        probe_u32("at", offset);
        probe_str("b", hex);
        probe_end();
    }
}

static void q94_group_folder(const char *label)
{
    WIN32_FIND_DATAA found;
    HANDLE search;
    char pattern[MAX_PATH];
    char path[MAX_PATH];
    DWORD count = 0;

    q94_join(pattern, Q94_PM_GROUP, "*.*");
    search = FindFirstFileA(pattern, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (found.cFileName[0] == '.') {
                continue;
            }
            count++;
            probe_start("gfile");
            probe_str("c", label);
            probe_short_text("n", found.cFileName);
            probe_u32("sz", found.nFileSizeLow);
            probe_hex("a", found.dwFileAttributes);
            probe_end();
            q94_join(path, Q94_PM_GROUP, found.cFileName);
            q94_dump_file(found.cFileName, path);
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    probe_start("group");
    probe_str("c", label);
    probe_u32("there", q94_exists(Q94_PM_GROUP));
    probe_u32("n", count);
    probe_end();
}

static void q94_progman(void)
{
    static const char *const commands[] = {
        "[CreateGroup(W95T Q94)]",
        "[AddItem(C:\\WINDOWS\\NOTEPAD.EXE,Q94 Notepad)]",
        "[AddItem(C:\\WINDOWS\\CALC.EXE,Q94 Calculator,C:\\WINDOWS\\CALC.EXE,0)]",
        "[ShowGroup(W95T Q94,1)]",
    };
    HMODULE user = GetModuleHandleA("USER32.DLL");
    Q94DdeInitialize initialize = (Q94DdeInitialize) GetProcAddress(user, "DdeInitializeA");
    Q94DdeCreateStringHandle create =
        (Q94DdeCreateStringHandle) GetProcAddress(user, "DdeCreateStringHandleA");
    Q94DdeFreeStringHandle free_string =
        (Q94DdeFreeStringHandle) GetProcAddress(user, "DdeFreeStringHandle");
    Q94DdeConnect connect = (Q94DdeConnect) GetProcAddress(user, "DdeConnect");
    Q94DdeClientTransaction transact =
        (Q94DdeClientTransaction) GetProcAddress(user, "DdeClientTransaction");
    Q94DdeDisconnect disconnect = (Q94DdeDisconnect) GetProcAddress(user, "DdeDisconnect");
    Q94DdeUninitialize uninitialize = (Q94DdeUninitialize) GetProcAddress(user, "DdeUninitialize");
    char command[96];
    DWORD instance = 0;
    DWORD index;
    HSZ name;
    HCONV conversation;
    HWND folder;

    if (FindWindowA("Shell_TrayWnd", NULL) == NULL) {
        q94_say("pm", "shell", "none");
        return;
    }
    if (initialize == NULL || create == NULL || free_string == NULL || connect == NULL ||
        transact == NULL || disconnect == NULL || uninitialize == NULL) {
        q94_say("pm", "dde", "absent");
        return;
    }
    if (initialize(&instance, q94_callback, APPCMD_CLIENTONLY, 0) != DMLERR_NO_ERROR) {
        q94_say("pm", "dde", "noinit");
        return;
    }
    q94_group_folder("before");
    name = create(instance, "PROGMAN", CP_WINANSI);
    conversation = connect(instance, name, name, NULL);
    probe_start("pm");
    probe_u32("conn", conversation != 0);
    probe_end();
    for (index = 0; conversation != 0 && index < sizeof(commands) / sizeof(commands[0]); index++) {
        q94_copy(command, commands[index], sizeof(command));
        probe_start("pmx");
        probe_u32("i", index);
        probe_hex("r", (DWORD) transact((LPBYTE) command, q94_length(command) + 1, conversation, 0,
                                        0, XTYP_EXECUTE, 5000, NULL));
        probe_end();
        q94_pump(500);
    }
    q94_pump(1500);
    q94_group_folder("made");
    folder = FindWindowA(NULL, "W95T Q94");
    probe_start("pmwin");
    probe_u32("found", folder != NULL);
    probe_end();
    if (folder != NULL) {
        q94_window("PM01", folder);
        probe_shot("PM01", 0);
        PostMessageA(folder, WM_CLOSE, 0, 0);
        q94_pump(500);
    }
    if (conversation != 0) {
        q94_copy(command, "[DeleteGroup(W95T Q94)]", sizeof(command));
        probe_start("pmx");
        probe_str("i", "delete");
        probe_hex("r", (DWORD) transact((LPBYTE) command, q94_length(command) + 1, conversation, 0,
                                        0, XTYP_EXECUTE, 5000, NULL));
        probe_end();
        disconnect(conversation);
    }
    free_string(instance, name);
    uninitialize(instance);
    q94_pump(1000);
    q94_group_folder("deleted");
}

/* ---- the entry ------------------------------------------------------------------------------ */

static const Q94Mode q94_modes[] = {
    {"/extract", Q94_EXTRACT_ID, q94_extract},
    {"/unrar", Q94_UNRAR_ID, q94_unrar},
    {"/clean", Q94_CLEAN_ID, q94_clean},
    {"/progman", Q94_PM_ID, q94_progman},
};

void w95t_entry(void)
{
    char depth[8];
    void (*run)(void) = q94_install;
    HANDLE guard;
    DWORD guard_id = 0;
    DWORD length;
    DWORD last = 0;
    DWORD index;

    probe_no_fault_box();
    length = GetModuleFileNameA(NULL, q94_self, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        q94_self[0] = '\0';
        length = 0;
    }
    for (index = 0; index < length; index++) {
        if (q94_self[index] == '\\') {
            last = index;
        }
    }
    for (index = 0; index < last; index++) {
        q94_bin[index] = q94_self[index];
    }
    q94_bin[last] = '\0';
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q94_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(Q94_CODE | 0xEE);
    }
    SetEnvironmentVariableA(Q94_DEPTH, "1");
    for (index = 0; index < sizeof(q94_modes) / sizeof(q94_modes[0]); index++) {
        if (probe_has_argument(q94_modes[index].word)) {
            run = q94_modes[index].run;
            q94_id = q94_modes[index].id;
            break;
        }
    }
    probe_begin(q94_id);
    probe_in_init(q94_id);
    probe_env("start");
    q94_guard_on = 1;
    guard = CreateThread(NULL, 0, q94_guard_thread, NULL, 0, &guard_id);
    run();
    q94_guard_on = 0;
    if (guard != NULL) {
        WaitForSingleObject(guard, 3000);
        CloseHandle(guard);
    }
    probe_start("guard");
    probe_u32("n", (DWORD) q94_guard_seen);
    probe_short_text("t", q94_guard_title);
    probe_end();
    probe_env("end");
    probe_finish();
}
