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
 * Explorer's folder windows driven from outside, for the rules the shell's
 * folder windows and its views library keep PROVISIONAL: what a key, a click
 * or a change of the folder does there, timed with WINMM's clock. Nine entries
 * share this program, each with its own trace, all for copy B's Explorer boot:
 * each refuses to run ("skip|nocopyb") where C:\W95T\COPYB.TXT is not, and
 * passes with "absent" where there is no taskbar. Each drops Explorer's
 * Streams first, so that its folders open as they would the first time, and
 * again at its end, and puts back whatever else it changed:
 *
 *   Q100FTA (/fahead): type-ahead in FIX11\N26's window, "F" then "2" after
 *     900, 950, 1050 and 1100 ms, twice each (run 11 saw 531 ms extend the
 *     search and 1082 ms start a new one).
 *   Q100FTB (/fdouble): the same at 700 and 900 ms with the double-click time
 *     at 250, and at 1100 and 1300 ms with it at 1500; the time put back.
 *   Q100FSLW (/fslow): a second click 1 s after the first on an item's label,
 *     after a first click on its label and on its icon, and in details:
 *     whether the rename edit comes, how long after the click, and its id,
 *     which F2 on another item tells apart from a count of the edits.
 *   Q100FBND (/fband): a rubber band across the labels of one selected and two
 *     unselected items, with Ctrl twice and then without, the selection read
 *     during the drag and after it.
 *   Q100FADR (/faddr): the address box dropped by a click on its button and an
 *     entry clicked; dropped by F4, then Up and Enter; Up with its list
 *     closed: which windows then show which folders, and the box's selection.
 *   Q100FHIT (/fhits): Details' header asked HDM_HITTEST across its first two
 *     dividers, then each divider double-clicked, beside the widest text of
 *     each column in the list's own font.
 *   Q100FLIN (/flines): the status bar's borders and parts, a line of the
 *     scroll bar in each view, the window's icons beside SHGetFileInfoA's, and
 *     the title of a folder opened by a path typed in lower case.
 *   Q100FNT1 (/fnfold): a window's own folder removed without and with
 *     SHCNE_RMDIR, and renamed without and with SHCNE_RENAMEFOLDER, each case
 *     on a window of its own.
 *   Q100FNT2 (/fnpair): two files made half a second apart, twice; a file made
 *     and a file grown, each told with SHCNF_FLUSH, twice: when the window
 *     shows each.
 *
 * Keys go out only while one of Explorer's windows is in front ("fgmiss"
 * otherwise), clicks only onto Explorer's windows ("inmiss"). SHELL32's and
 * WINMM's calls are taken with GetProcAddress, so the program starts where
 * they are missing and says so. Only this thread writes lines.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"
#include "W95X.H"

#define QF_MARKER "C:\\W95T\\COPYB.TXT"
#define QF_TMP "C:\\W95T\\TMP"
#define QF_WORK "C:\\W95T\\TMP\\Q100F"
#define QF_FIX "C:\\W95T\\FIX11"
#define QF_EXPLORER "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer"
#define QF_STREAMS QF_EXPLORER "\\Streams"
#define QF_TEXT 64
#define QF_WINS 24

/* Past this a case is skipped with a "late" line: PROBEIN ends a probe at 50 s, TSTRUNW at 60. */
#define QF_LATE_MS 28000
#define QF_OPEN_MS 6000
#define QF_SEND_MS 1000

/* Explorer's commands and its folder window's controls (run 11 C1, sections 4 and 11-12). */
#define QF_CMD_LARGE 28713
#define QF_CMD_SMALL 28714
#define QF_CMD_LIST 28715
#define QF_CMD_DETAILS 28716
#define QF_CMD_TOOLBAR 41058
#define QF_CMD_STATUS 41059
#define QF_ID_TOOLBAR 40960
#define QF_ID_STATUS 40961
#define QF_ID_ADDRESS 40962

/* COMCTL32 4.70's messages and flags, which VC2's headers predate. */
#define QF_LVM_GETITEMCOUNT 0x1004
#define QF_LVM_GETNEXTITEM 0x100C
#define QF_LVM_GETITEMRECT 0x100E
#define QF_LVM_HITTEST 0x1012
#define QF_LVM_GETEDITCONTROL 0x1018
#define QF_LVM_GETORIGIN 0x1029
#define QF_LVM_GETITEMSTATE 0x102C
#define QF_LVM_GETITEMTEXTA 0x102D
#define QF_LVNI_FOCUSED 0x0001
#define QF_LVNI_SELECTED 0x0002
#define QF_LVIR_BOUNDS 0
#define QF_LVIR_ICON 1
#define QF_LVIR_LABEL 2
#define QF_HDM_GETITEMCOUNT 0x1200
#define QF_HDM_GETITEMA 0x1203
#define QF_HDM_HITTEST 0x1206
#define QF_HDI_WIDTH 0x0001
#define QF_HDI_TEXT 0x0002
#define QF_SB_GETPARTS 0x0406
#define QF_SB_GETBORDERS 0x0407
#define QF_SB_GETRECT 0x040A

/* SHELL32's numbers. */
#define QF_SHCNE_CREATE 0x00000002L
#define QF_SHCNE_RMDIR 0x00000010L
#define QF_SHCNE_UPDATEITEM 0x00002000L
#define QF_SHCNE_RENAMEFOLDER 0x00020000L
#define QF_SHCNF_PATH 0x0001
#define QF_SHCNF_FLUSH 0x1000
#define QF_SHGFI_LARGEICON 0x0000
#define QF_SHGFI_SMALLICON 0x0001
#define QF_SHGFI_OPENICON 0x0002
#define QF_SHGFI_ICON 0x0100
#define QF_SHGFI_DISPLAYNAME 0x0200

/* Where this program's structures live in probe_shared()'s page, past PROBESH's own. */
#define QF_AT_RECT 2048
#define QF_AT_HIT 2080
#define QF_AT_ITEM 2112
#define QF_AT_TEXT 2176
#define QF_AT_INTS 2448
#define QF_TEXT_MAX 256

typedef HINSTANCE(WINAPI *QfExecute)(HWND window, LPCSTR verb, LPCSTR file, LPCSTR parameters,
                                     LPCSTR directory, INT show);
typedef void(WINAPI *QfChangeNotify)(LONG event, UINT flags, LPCVOID one, LPCVOID two);
typedef DWORD(WINAPI *QfFileInfo)(LPCSTR path, DWORD attributes, void *info, UINT size,
                                  UINT flags);
typedef DWORD(WINAPI *QfTime)(void);
typedef BOOL(WINAPI *QfSetDouble)(UINT ms);

/* SHFILEINFOA, which VC2's headers predate. */
typedef struct QfFileInfoA
{
    HICON hIcon;
    int iIcon;
    DWORD dwAttributes;
    char szDisplayName[MAX_PATH];
    char szTypeName[80];
} QfFileInfoA;

typedef struct QfMode
{
    const char *word;
    const char *id;
    void (*run)(void);
} QfMode;

/* ---- state -------------------------------------------------------------------------- */

static const char *qf_id = "Q100FTA";
static DWORD qf_started;
static QfExecute qf_execute;
static QfChangeNotify qf_notify;
static QfFileInfo qf_file_info;
static QfTime qf_time_get;
static DWORD qf_shell_pid;
static HWND qf_view;
static HWND qf_found;
static const char *qf_find_class;
static int qf_find_id;
static DWORD qf_found_pid;
static HWND qf_entry_wins[QF_WINS];
static DWORD qf_entry_count;
static HWND qf_open_wins[QF_WINS];
static DWORD qf_open_count;
static HWND *qf_note_into;
static DWORD *qf_note_count;
static const HWND *qf_new_list;
static DWORD qf_new_count;
static int qf_tmp_made;
static char qf_path[MAX_PATH];
static char qf_text[QF_TEXT];
static char qf_title_now[QF_TEXT];
static char qf_tree_path[3][MAX_PATH];
static char qf_tree_item[3][MAX_PATH];
static WIN32_FIND_DATAA qf_tree_find[3];
static QfFileInfoA qf_info;
static BYTE qf_letters[256];
static BYTE qf_cols[64];
static DWORD qf_cols_size;
static DWORD qf_cols_type;
static int qf_cols_had;

/* ---- small helpers ----------------------------------------------------------------- */

static DWORD qf_now(void)
{
    return qf_time_get != NULL ? qf_time_get() : GetTickCount();
}

/* A timing line says so when its milliseconds are GetTickCount's coarse ones. */
static void qf_tick_field(void)
{
    if (qf_time_get == NULL) {
        probe_u32("tick", 1);
    }
}

static void qf_pump(DWORD ms)
{
    DWORD start = GetTickCount();
    MSG message;

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

/* Until @p ms after @p start by WINMM's clock: coarse sleeps, then short ones. */
static void qf_wait_until(DWORD start, DWORD ms)
{
    while (qf_now() - start + 12 < ms) {
        Sleep(5);
    }
    while (qf_now() - start < ms) {
        Sleep(0);
    }
}

static int qf_too_late(const char *what)
{
    if (GetTickCount() - qf_started < QF_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static void qf_put(BYTE *at, DWORD value)
{
    at[0] = (BYTE) value;
    at[1] = (BYTE) (value >> 8);
    at[2] = (BYTE) (value >> 16);
    at[3] = (BYTE) (value >> 24);
}

static DWORD qf_get(const BYTE *at)
{
    return (DWORD) at[0] | ((DWORD) at[1] << 8) | ((DWORD) at[2] << 16) | ((DWORD) at[3] << 24);
}

static void qf_join(char *to, const char *directory, const char *name)
{
    lstrcpynA(to, directory, MAX_PATH);
    if (lstrlenA(to) + lstrlenA(name) + 2 <= MAX_PATH) {
        lstrcatA(to, "\\");
        lstrcatA(to, name);
    }
}

static int qf_exists(const char *path)
{
    return GetFileAttributesA(path) != 0xFFFFFFFFUL;
}

static int qf_dots(const char *name)
{
    return name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'));
}

/* A file of @p size letters. */
static int qf_write(const char *path, DWORD size)
{
    HANDLE file;
    DWORD left = size;
    DWORD index;
    int whole = 1;

    for (index = 0; index < sizeof(qf_letters); index++) {
        qf_letters[index] = (BYTE) ('a' + index % 26);
    }
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    while (left > 0 && whole) {
        DWORD chunk = left < sizeof(qf_letters) ? left : sizeof(qf_letters);
        DWORD done = 0;

        whole = WriteFile(file, qf_letters, chunk, &done, NULL) && done == chunk;
        left -= chunk;
    }
    CloseHandle(file);
    return whole;
}

/* A folder of the case's own, holding @p count files of 10 bytes. */
static int qf_folder(const char *dir, const char *const *names, DWORD count)
{
    DWORD index;
    int made = 1;

    CreateDirectoryA(QF_WORK, NULL);
    CreateDirectoryA(dir, NULL);
    for (index = 0; index < count; index++) {
        qf_join(qf_path, dir, names[index]);
        made &= qf_write(qf_path, 10);
    }
    made &= qf_exists(dir);
    probe_start("fix");
    probe_short_text("f", dir + lstrlenA(QF_WORK));
    probe_u32("n", count);
    probe_u32("ok", (DWORD) made);
    probe_end();
    return made;
}

/* Removes @p dir, what it holds and its folders' contents, two levels deep. */
static DWORD qf_remove_tree(const char *dir, DWORD depth)
{
    HANDLE search;
    DWORD removed = 0;

    if (depth >= 3) {
        return 0;
    }
    qf_join(qf_tree_path[depth], dir, "*.*");
    search = FindFirstFileA(qf_tree_path[depth], &qf_tree_find[depth]);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (qf_dots(qf_tree_find[depth].cFileName)) {
                continue;
            }
            qf_join(qf_tree_item[depth], dir, qf_tree_find[depth].cFileName);
            if (qf_tree_find[depth].dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                removed += qf_remove_tree(qf_tree_item[depth], depth + 1);
            } else {
                SetFileAttributesA(qf_tree_item[depth], FILE_ATTRIBUTE_NORMAL);
                if (DeleteFileA(qf_tree_item[depth])) {
                    removed++;
                }
            }
        } while (FindNextFileA(search, &qf_tree_find[depth]));
        FindClose(search);
    }
    SetFileAttributesA(dir, FILE_ATTRIBUTE_NORMAL);
    if (RemoveDirectoryA(dir)) {
        removed++;
    }
    return removed;
}

static void qf_drop_streams(const char *at)
{
    LONG answer = RegDeleteKeyA(HKEY_CURRENT_USER, QF_STREAMS);

    probe_start("streams");
    probe_str("at", at);
    probe_u32("dropped", (DWORD) (answer == ERROR_SUCCESS));
    probe_end();
}

/* ---- Explorer's windows ------------------------------------------------------------- */

static int qf_shell(void)
{
    HWND tray = FindWindowA("Shell_TrayWnd", NULL);

    qf_shell_pid = 0;
    if (tray != NULL) {
        GetWindowThreadProcessId(tray, &qf_shell_pid);
    }
    return qf_shell_pid != 0;
}

static int qf_shell_front(void)
{
    HWND front = GetForegroundWindow();
    DWORD pid = 0;

    if (front != NULL) {
        GetWindowThreadProcessId(front, &pid);
    }
    return pid != 0 && pid == qf_shell_pid;
}

/* A message to another process's window, given up after a second. */
static DWORD qf_ask(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int *answered)
{
    DWORD result = 0;

    *answered = window != NULL && SendMessageTimeoutA(window, message, wparam, lparam,
                                                      SMTO_ABORTIFHUNG, QF_SEND_MS, &result) != 0;
    return result;
}

static int qf_is_cabinet(HWND window)
{
    char name[16];

    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    return IsWindowVisible(window) && lstrcmpA(name, "CabinetWClass") == 0;
}

static BOOL CALLBACK qf_note_one(HWND window, LPARAM lparam)
{
    (void) lparam;
    if (qf_is_cabinet(window) && *qf_note_count < QF_WINS) {
        qf_note_into[*qf_note_count] = window;
        (*qf_note_count)++;
    }
    return TRUE;
}

static void qf_note(HWND *into, DWORD *count)
{
    *count = 0;
    qf_note_into = into;
    qf_note_count = count;
    EnumWindows(qf_note_one, 0);
}

static int qf_listed(HWND window, const HWND *list, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        if (list[index] == window) {
            return 1;
        }
    }
    return 0;
}

static HWND qf_new_found;

static BOOL CALLBACK qf_new_one(HWND window, LPARAM lparam)
{
    (void) lparam;
    if (qf_is_cabinet(window) && !qf_listed(window, qf_new_list, qf_new_count)) {
        qf_new_found = window;
        return FALSE;
    }
    return TRUE;
}

/* The frontmost folder window not among the @p count in @p list. */
static HWND qf_new_cabinet(const HWND *list, DWORD count)
{
    qf_new_found = NULL;
    qf_new_list = list;
    qf_new_count = count;
    EnumWindows(qf_new_one, 0);
    return qf_new_found;
}

static DWORD qf_cabinets(void)
{
    HWND list[QF_WINS];
    DWORD count;

    qf_note(list, &count);
    return count;
}

static BOOL CALLBACK qf_kid_one(HWND window, LPARAM lparam)
{
    char name[32];

    (void) lparam;
    if (qf_find_id != 0) {
        if (GetDlgCtrlID(window) == qf_find_id) {
            qf_found = window;
            return FALSE;
        }
        return TRUE;
    }
    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    if (lstrcmpA(name, qf_find_class) == 0) {
        qf_found = window;
        return FALSE;
    }
    return TRUE;
}

/* A child at any depth, by its id or else by its class. */
static HWND qf_kid(HWND parent, const char *class_name, int id)
{
    qf_found = NULL;
    qf_find_class = class_name;
    qf_find_id = id;
    if (parent != NULL) {
        EnumChildWindows(parent, qf_kid_one, 0);
    }
    return qf_found;
}

static BOOL CALLBACK qf_top_one(HWND window, LPARAM lparam)
{
    char name[32];
    DWORD pid = 0;

    (void) lparam;
    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    GetWindowThreadProcessId(window, &pid);
    if (IsWindowVisible(window) && pid == qf_found_pid && lstrcmpA(name, qf_find_class) == 0) {
        qf_found = window;
        return FALSE;
    }
    return TRUE;
}

/* The frontmost visible top-level window of a class in Explorer's process. */
static HWND qf_shell_top(const char *class_name)
{
    qf_found = NULL;
    qf_find_class = class_name;
    qf_found_pid = qf_shell_pid;
    EnumWindows(qf_top_one, 0);
    return qf_found;
}

/* A window's caption: WM_GETTEXT is carried between processes. */
static void qf_title(HWND window, char *title, DWORD size)
{
    DWORD length = 0;

    title[0] = '\0';
    if (window != NULL && IsWindow(window)) {
        SendMessageTimeoutA(window, WM_GETTEXT, size, (LPARAM) title, SMTO_ABORTIFHUNG,
                            QF_SEND_MS, &length);
    }
    title[size - 1] = '\0';
}

static long qf_lv_count(void)
{
    int answered = 0;
    DWORD count = qf_ask(qf_view, QF_LVM_GETITEMCOUNT, 0, 0, &answered);

    return answered ? (long) count : -1;
}

/* Opens @p path in a window of Explorer's and waits for its list to hold @p items. */
static HWND qf_open(const char *c, const char *path, long items)
{
    DWORD start = qf_now();
    DWORD answer = 0;
    long count = -1;
    HWND window = NULL;

    qf_note(qf_open_wins, &qf_open_count);
    qf_view = NULL;
    if (qf_execute != NULL) {
        answer = (DWORD) qf_execute(NULL, "open", path, NULL, NULL, SW_SHOWNORMAL);
    }
    while (window == NULL && qf_now() - start < QF_OPEN_MS) {
        qf_pump(100);
        window = qf_new_cabinet(qf_open_wins, qf_open_count);
    }
    while (window != NULL && count != items && qf_now() - start < QF_OPEN_MS) {
        qf_pump(100);
        qf_view = qf_kid(window, "SysListView32", 0);
        count = qf_lv_count();
    }
    qf_pump(300);
    qf_title(window, qf_title_now, sizeof(qf_title_now));
    probe_start("fo");
    probe_str("c", c);
    probe_u32("r", answer);
    probe_u32("w", (DWORD) (window != NULL));
    probe_s32("n", count);
    probe_u32("fg", (DWORD) (window != NULL && GetForegroundWindow() == window));
    probe_u32("t", (qf_now() - start + 50) / 100);
    probe_short_text("tt", qf_title_now);
    probe_end();
    return qf_view != NULL ? window : NULL;
}

/*
 * A window's bars put back as a fresh window has them, no toolbar and a status
 * bar, before it closes: whether the next new window takes the last one's bars
 * is SHOTSFD's question, and no later entry should meet this one's.
 */
static void qf_bars_back(HWND window)
{
    HWND toolbar = qf_kid(window, NULL, QF_ID_TOOLBAR);
    HWND status = qf_kid(window, NULL, QF_ID_STATUS);
    int posted = 0;

    if (toolbar != NULL && IsWindowVisible(toolbar)) {
        PostMessageA(window, WM_COMMAND, QF_CMD_TOOLBAR, 0);
        posted = 1;
    }
    if (status != NULL && !IsWindowVisible(status)) {
        PostMessageA(window, WM_COMMAND, QF_CMD_STATUS, 0);
        posted = 1;
    }
    if (posted) {
        qf_pump(300);
    }
}

static void qf_close(HWND window)
{
    DWORD start = GetTickCount();

    if (window == NULL || !IsWindow(window)) {
        return;
    }
    qf_bars_back(window);
    PostMessageA(window, WM_CLOSE, 0, 0);
    while (IsWindow(window) && GetTickCount() - start < 1500) {
        qf_pump(50);
    }
}

/* Every folder window the entry opened, closed. */
static void qf_close_new(void)
{
    DWORD closed = 0;
    long left;
    HWND window;

    while (closed < 12 && (window = qf_new_cabinet(qf_entry_wins, qf_entry_count)) != NULL) {
        qf_close(window);
        closed++;
        if (IsWindow(window) && IsWindowVisible(window)) {
            break;
        }
    }
    left = (long) qf_cabinets() - (long) qf_entry_count;
    probe_start("closed");
    probe_u32("n", closed);
    probe_s32("left", left);
    probe_end();
}

/* An Explorer command, as its menu sends it, and a moment for the view to follow. */
static void qf_command(HWND window, WORD command, DWORD settle)
{
    PostMessageA(window, WM_COMMAND, command, 0);
    qf_pump(settle);
}

static void qf_front(HWND window)
{
    SetForegroundWindow(window);
    qf_pump(150);
}

/* ---- the list view, through the shared page ---------------------------------------- */

static long qf_lv_next(long from, DWORD flags)
{
    int answered = 0;
    DWORD next = qf_ask(qf_view, QF_LVM_GETNEXTITEM, (WPARAM) from, flags, &answered);

    return answered ? (long) next : -2;
}

static DWORD qf_lv_state(long item)
{
    int answered = 0;

    return qf_ask(qf_view, QF_LVM_GETITEMSTATE, (WPARAM) item, 0x000F, &answered);
}

static void qf_lv_text(long item, DWORD sub, char *text, DWORD size)
{
    BYTE *page = probe_shared();
    int answered = 0;
    DWORD index;

    text[0] = '\0';
    if (page == NULL || qf_view == NULL || item < 0) {
        return;
    }
    /* LV_ITEM: mask, iItem, iSubItem, state, stateMask, pszText, cchTextMax. */
    probe_zero(page + QF_AT_ITEM, 40);
    qf_put(page + QF_AT_ITEM + 4, (DWORD) item);
    qf_put(page + QF_AT_ITEM + 8, sub);
    qf_put(page + QF_AT_ITEM + 20, (DWORD) (page + QF_AT_TEXT));
    qf_put(page + QF_AT_ITEM + 24, QF_TEXT_MAX);
    page[QF_AT_TEXT] = '\0';
    qf_ask(qf_view, QF_LVM_GETITEMTEXTA, (WPARAM) item, (LPARAM) (page + QF_AT_ITEM), &answered);
    page[QF_AT_TEXT + QF_TEXT_MAX - 1] = '\0';
    for (index = 0; index + 1 < size && page[QF_AT_TEXT + index] != '\0'; index++) {
        text[index] = (char) page[QF_AT_TEXT + index];
    }
    text[index] = '\0';
}

/* The item called @p name, case ignored, or -1. */
static long qf_lv_find(const char *name)
{
    long count = qf_lv_count();
    long item;

    for (item = 0; item < count && item < 64; item++) {
        qf_lv_text(item, 0, qf_text, sizeof(qf_text));
        if (lstrcmpiA(qf_text, name) == 0) {
            return item;
        }
    }
    return -1;
}

static void qf_to_screen(HWND window, RECT *rect)
{
    POINT corner;

    corner.x = rect->left;
    corner.y = rect->top;
    ClientToScreen(window, &corner);
    rect->right += corner.x - rect->left;
    rect->bottom += corner.y - rect->top;
    rect->left = corner.x;
    rect->top = corner.y;
}

/* One of an item's rectangles (bounds, icon, label), on the screen. */
static int qf_part(long item, long code, RECT *rect)
{
    BYTE *page = probe_shared();
    int answered = 0;

    SetRect(rect, 0, 0, 0, 0);
    if (page == NULL || qf_view == NULL || item < 0) {
        return 0;
    }
    probe_zero(page + QF_AT_RECT, 16);
    qf_put(page + QF_AT_RECT, (DWORD) code);
    if (qf_ask(qf_view, QF_LVM_GETITEMRECT, (WPARAM) item, (LPARAM) (page + QF_AT_RECT),
               &answered) == 0 ||
        !answered) {
        return 0;
    }
    rect->left = (long) qf_get(page + QF_AT_RECT);
    rect->top = (long) qf_get(page + QF_AT_RECT + 4);
    rect->right = (long) qf_get(page + QF_AT_RECT + 8);
    rect->bottom = (long) qf_get(page + QF_AT_RECT + 12);
    qf_to_screen(qf_view, rect);
    return 1;
}

/* What LVM_HITTEST says of a screen point: the item, and which part of it. */
static void qf_hit_line(const char *c, long x, long y)
{
    BYTE *page = probe_shared();
    POINT point;
    int answered = 0;
    long item = -2;
    DWORD flags = 0;

    point.x = x;
    point.y = y;
    ScreenToClient(qf_view, &point);
    if (page != NULL) {
        /* LVHITTESTINFO: pt, flags, iItem. */
        qf_put(page + QF_AT_HIT, (DWORD) point.x);
        qf_put(page + QF_AT_HIT + 4, (DWORD) point.y);
        qf_put(page + QF_AT_HIT + 8, 0);
        qf_put(page + QF_AT_HIT + 12, 0);
        item = (long) qf_ask(qf_view, QF_LVM_HITTEST, 0, (LPARAM) (page + QF_AT_HIT), &answered);
        flags = qf_get(page + QF_AT_HIT + 8);
    }
    probe_start("hit");
    probe_str("c", c);
    probe_point("pt", point.x, point.y);
    probe_s32("i", answered ? item : -2L);
    probe_hex("fl", flags);
    probe_end();
}

/* ",<n>" added to @p text while it fits. */
static DWORD qf_append(char *text, DWORD length, DWORD number, DWORD room)
{
    char digits[12];
    DWORD count = 0;

    do {
        digits[count] = (char) ('0' + number % 10);
        count++;
        number /= 10;
    } while (number != 0);
    if (length + count + 2 > room) {
        return length;
    }
    if (length > 0) {
        text[length] = ',';
        length++;
    }
    while (count > 0) {
        count--;
        text[length] = digits[count];
        length++;
    }
    text[length] = '\0';
    return length;
}

/* The selection: how many, which, and the focused item and its text. */
static void qf_sel_line(const char *c)
{
    char picked[25];
    DWORD length = 0;
    DWORD selected = 0;
    long item = -1;
    long focus = qf_lv_next(-1, QF_LVNI_FOCUSED);

    picked[0] = '\0';
    while (selected < 64) {
        item = qf_lv_next(item, QF_LVNI_SELECTED);
        if (item < 0) {
            break;
        }
        selected++;
        length = qf_append(picked, length, (DWORD) item, sizeof(picked));
    }
    qf_lv_text(focus, 0, qf_text, sizeof(qf_text));
    probe_start("sel");
    probe_str("c", c);
    probe_u32("n", selected);
    probe_s32("fo", focus);
    probe_str("s", picked[0] != '\0' ? picked : "-");
    probe_short_text("tx", qf_text);
    probe_end();
}

/* ---- input to Explorer's windows ---------------------------------------------------- */

static void qf_vk(BYTE vk, int up)
{
    BYTE scan = (BYTE) MapVirtualKeyA(vk, 0);
    DWORD flags = up ? KEYEVENTF_KEYUP : 0;

    if (vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN || vk == VK_HOME ||
        vk == VK_END || vk == VK_PRIOR || vk == VK_NEXT || vk == VK_INSERT || vk == VK_DELETE) {
        flags |= KEYEVENTF_EXTENDEDKEY;
    }
    keybd_event(vk, scan, flags, 0);
}

/* A key, only while one of Explorer's windows is in front. */
static int qf_key(BYTE vk)
{
    if (!qf_shell_front()) {
        probe_start("fgmiss");
        probe_hex("vk", vk);
        probe_end();
        return 0;
    }
    qf_vk(vk, 0);
    qf_vk(vk, 1);
    return 1;
}

/* The pointer to a screen point the way a mouse moves it; a point it did not reach is said. */
static void qf_at(const char *what, long x, long y)
{
    DWORD width = (DWORD) GetSystemMetrics(SM_CXSCREEN);
    DWORD height = (DWORD) GetSystemMetrics(SM_CYSCREEN);
    DWORD dx = ((DWORD) x * 65536UL + width - 1) / width;
    DWORD dy = ((DWORD) y * 65536UL + height - 1) / height;
    POINT got;

    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, dx, dy, 0, 0);
    Sleep(20);
    GetCursorPos(&got);
    if (got.x != x || got.y != y) {
        probe_start("atmiss");
        probe_str("w", what);
        probe_point("want", x, y);
        probe_point("got", got.x, got.y);
        probe_end();
    }
}

static int qf_on_shell(long x, long y)
{
    POINT point;
    HWND under;
    DWORD pid = 0;

    point.x = x;
    point.y = y;
    under = WindowFromPoint(point);
    if (under != NULL) {
        GetWindowThreadProcessId(under, &pid);
    }
    return pid != 0 && pid == qf_shell_pid;
}

/* A left click, only onto one of Explorer's windows. */
static int qf_click(const char *what, long x, long y)
{
    qf_at(what, x, y);
    if (!qf_on_shell(x, y)) {
        probe_start("inmiss");
        probe_str("w", what);
        probe_point("pt", x, y);
        probe_end();
        return 0;
    }
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    return 1;
}

static void qf_park(void)
{
    qf_at("park", GetSystemMetrics(SM_CXSCREEN) - 1, GetSystemMetrics(SM_CYSCREEN) / 2);
}

/* ---- Q100FTA and Q100FTB: type-ahead ------------------------------------------------- */

/*
 * One trial: Home, "F" (F01 to F02), then "2" @p gap ms later. Within the
 * search's time "F2" finds F20; after it "2" alone finds nothing and F02 stays.
 * The next trial's first key comes more than a second after this one's last.
 */
static void qf_ahead_trial(HWND window, const char *c, DWORD index, DWORD gap)
{
    DWORD start;
    DWORD second;
    long home;
    long first;
    long last;

    qf_front(window);
    probe_start("pre");
    probe_str("c", c);
    probe_u32("i", index);
    probe_u32("fg", (DWORD) (GetForegroundWindow() == window));
    probe_end();
    qf_key(VK_HOME);
    qf_pump(250);
    home = qf_lv_next(-1, QF_LVNI_FOCUSED);
    start = qf_now();
    qf_key('F');
    qf_wait_until(start, 150);
    first = qf_lv_next(-1, QF_LVNI_FOCUSED);
    qf_wait_until(start, gap);
    second = qf_now();
    qf_key('2');
    qf_pump(300);
    last = qf_lv_next(-1, QF_LVNI_FOCUSED);
    qf_lv_text(last, 0, qf_text, sizeof(qf_text));
    probe_start("ta");
    probe_str("c", c);
    probe_u32("i", index);
    probe_u32("want", gap);
    probe_u32("gap", second - start);
    qf_tick_field();
    probe_s32("f0", home);
    probe_s32("f1", first);
    probe_s32("f2", last);
    probe_short_text("tx", qf_text);
    probe_end();
    qf_pump(1100);
}

static void qf_ahead(void)
{
    static const DWORD gaps[8] = {900, 1100, 950, 1050, 900, 1100, 950, 1050};
    HWND window = qf_open("n26", QF_FIX "\\N26", 26);
    DWORD index;

    probe_start("dbl");
    probe_u32("ms", GetDoubleClickTime());
    probe_end();
    for (index = 0; window != NULL && index < 8; index++) {
        if (qf_too_late("trial")) {
            break;
        }
        qf_ahead_trial(window, "g", index, gaps[index]);
    }
}

/* The same trials after SetDoubleClickTime, which the search's time-out may follow. */
static void qf_double(void)
{
    static const DWORD shorts[3] = {700, 700, 900};
    static const DWORD longs[3] = {1300, 1300, 1100};
    QfSetDouble set =
        (QfSetDouble) GetProcAddress(GetModuleHandleA("USER32.DLL"), "SetDoubleClickTime");
    UINT kept = GetDoubleClickTime();
    HWND window;
    DWORD index;

    probe_start("dbl");
    probe_u32("ms", kept);
    probe_u32("set", (DWORD) (set != NULL));
    probe_end();
    if (set == NULL) {
        return;
    }
    window = qf_open("n26", QF_FIX "\\N26", 26);
    if (window != NULL) {
        set(250);
        probe_start("dbl");
        probe_u32("ms", GetDoubleClickTime());
        probe_end();
        for (index = 0; index < 3 && !qf_too_late("short"); index++) {
            qf_ahead_trial(window, "d250", index, shorts[index]);
        }
        set(1500);
        probe_start("dbl");
        probe_u32("ms", GetDoubleClickTime());
        probe_end();
        for (index = 0; index < 3 && !qf_too_late("long"); index++) {
            qf_ahead_trial(window, "d1500", index, longs[index]);
        }
    }
    set(kept);
    probe_start("dbl");
    probe_u32("ms", GetDoubleClickTime());
    probe_u32("restored", (DWORD) (GetDoubleClickTime() == kept));
    probe_end();
    probe_check(GetDoubleClickTime() == kept, "double_click_put_back");
}

/* ---- Q100FSLW: a slow second click, and the rename edit's id ------------------------- */

/* The list's rename edit, waited for up to @p ms from @p start: when, and what it is. */
static HWND qf_edit_wait(const char *c, DWORD start, DWORD ms)
{
    int answered = 0;
    HWND edit = NULL;
    DWORD seen;
    DWORD length = 0;
    RECT rect;

    do {
        qf_pump(20);
        edit = (HWND) qf_ask(qf_view, QF_LVM_GETEDITCONTROL, 0, 0, &answered);
        if (!answered) {
            edit = NULL;
        }
    } while (edit == NULL && qf_now() - start < ms);
    seen = qf_now() - start;
    SetRect(&rect, 0, 0, 0, 0);
    qf_text[0] = '\0';
    if (edit != NULL) {
        GetWindowRect(edit, &rect);
        SendMessageTimeoutA(edit, WM_GETTEXT, sizeof(qf_text), (LPARAM) qf_text,
                            SMTO_ABORTIFHUNG, QF_SEND_MS, &length);
        qf_text[sizeof(qf_text) - 1] = '\0';
    }
    probe_start("edit");
    probe_str("c", c);
    probe_u32("found", (DWORD) (edit != NULL));
    if (edit != NULL) {
        probe_u32("el", seen);
        qf_tick_field();
        probe_s32("id", (long) GetDlgCtrlID(edit));
        probe_hex("st", (DWORD) GetWindowLongA(edit, GWL_STYLE));
    }
    probe_end();
    if (edit != NULL) {
        probe_start("editr");
        probe_str("c", c);
        probe_rect("r", &rect);
        probe_short_text("tx", qf_text);
        probe_end();
    }
    return edit;
}

/* An edit left with Escape, which renames nothing. */
static void qf_edit_cancel(const char *c, HWND edit)
{
    int answered = 0;
    DWORD left;

    if (edit == NULL) {
        return;
    }
    qf_key(VK_ESCAPE);
    qf_pump(300);
    left = qf_ask(qf_view, QF_LVM_GETEDITCONTROL, 0, 0, &answered);
    probe_start("esc");
    probe_str("c", c);
    probe_u32("gone", (DWORD) (left == 0));
    probe_end();
}

/*
 * A first click on @p first_part of the item called @p name, then 1 s later
 * one on @p second_part (well past the double-click time): whether the rename
 * edit comes after either. Both points are checked with LVM_HITTEST first.
 */
static void qf_slow_case(HWND window, const char *c, const char *name, long first_part,
                         long second_part)
{
    long item = qf_lv_find(name);
    RECT one;
    RECT two;
    long x1;
    long y1;
    long x2;
    long y2;
    DWORD start;
    HWND edit;
    DWORD state;

    if (!qf_part(item, first_part, &one) || !qf_part(item, second_part, &two)) {
        probe_start("slow");
        probe_str("c", c);
        probe_s32("i", item);
        probe_str("part", "none");
        probe_end();
        return;
    }
    x1 = (one.left + one.right) / 2;
    y1 = (one.top + one.bottom) / 2;
    x2 = (two.left + two.right) / 2;
    y2 = (two.top + two.bottom) / 2;
    qf_front(window);
    probe_start("slow");
    probe_str("c", c);
    probe_s32("i", item);
    probe_rect("p1", &one);
    probe_rect("p2", &two);
    probe_end();
    qf_hit_line(c, x1, y1);
    qf_hit_line(c, x2, y2);
    start = qf_now();
    qf_click("one", x1, y1);
    edit = qf_edit_wait("first", start, 900);
    qf_edit_cancel("first", edit);
    state = qf_lv_state(item);
    probe_start("st");
    probe_str("c", c);
    probe_hex("s", state);
    probe_end();
    qf_wait_until(start, 1000);
    start = qf_now();
    qf_click("two", x2, y2);
    edit = qf_edit_wait(c, start, 2500);
    qf_edit_cancel(c, edit);
}

static void qf_slow(void)
{
    static const char *const names[4] = {"Alpha.txt", "Beta.txt", "Delta.txt", "Gamma.txt"};
    HWND window = NULL;
    RECT icon;
    DWORD start;
    HWND edit;

    if (qf_folder(QF_WORK "\\SLOW", names, 4)) {
        window = qf_open("slow", QF_WORK "\\SLOW", 4);
    }
    if (window == NULL) {
        return;
    }
    qf_sel_line("fresh");
    /* The first edit of the window on its last item, so its id tells place from count. */
    qf_slow_case(window, "label", "Gamma", QF_LVIR_LABEL, QF_LVIR_LABEL);
    if (!qf_too_late("icon")) {
        qf_slow_case(window, "icon", "Beta", QF_LVIR_ICON, QF_LVIR_LABEL);
    }
    if (!qf_too_late("f2") && qf_part(qf_lv_find("Alpha"), QF_LVIR_ICON, &icon)) {
        qf_front(window);
        qf_click("alpha", (icon.left + icon.right) / 2, (icon.top + icon.bottom) / 2);
        qf_pump(700);
        start = qf_now();
        qf_key(VK_F2);
        edit = qf_edit_wait("f2", start, 1500);
        qf_edit_cancel("f2", edit);
    }
    if (!qf_too_late("details")) {
        qf_command(window, QF_CMD_DETAILS, 800);
        qf_view = qf_kid(window, "SysListView32", 0);
        probe_start("view");
        probe_hex("st", (DWORD) GetWindowLongA(qf_view, GWL_STYLE) & 3UL);
        probe_end();
        qf_slow_case(window, "details", "Delta", QF_LVIR_LABEL, QF_LVIR_LABEL);
    }
    qf_sel_line("end");
}

/* ---- Q100FBND: a rubber band across labels ------------------------------------------ */

/*
 * A band from @p from to @p to, Ctrl held when @p ctrl says so: the selection
 * read while the button is still down, and after.
 */
static void qf_band(HWND window, const char *c, const POINT *from, const POINT *to, int ctrl)
{
    char mid[8];
    long step;

    qf_front(window);
    if (!qf_shell_front() || !qf_on_shell(from->x, from->y)) {
        probe_start("bandmiss");
        probe_str("c", c);
        probe_end();
        return;
    }
    qf_hit_line(c, from->x, from->y);
    qf_at("from", from->x, from->y);
    if (ctrl) {
        qf_vk(VK_CONTROL, 0);
    }
    Sleep(50);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    for (step = 1; step <= 6; step++) {
        qf_at("drag", from->x + (to->x - from->x) * step / 6,
              from->y + (to->y - from->y) * step / 6);
        Sleep(40);
    }
    Sleep(300);
    lstrcpyA(mid, c);
    lstrcatA(mid, "-");
    qf_sel_line(mid);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    Sleep(50);
    if (ctrl) {
        qf_vk(VK_CONTROL, 1);
    }
    qf_pump(400);
    qf_sel_line(c);
}

static void qf_band_mode(void)
{
    static const char *const names[5] = {"A1.txt", "A2.txt", "A3.txt", "A4.txt", "A5.txt"};
    static const char *const shown[3] = {"A1", "A2", "A3"};
    HWND window = NULL;
    RECT labels[3];
    RECT icon;
    RECT client;
    POINT from;
    POINT to;
    long top = -32000;
    long bottom = 32000;
    DWORD index;
    int ready = 1;

    if (qf_folder(QF_WORK "\\BAND", names, 5)) {
        window = qf_open("band", QF_WORK "\\BAND", 5);
    }
    if (window == NULL) {
        return;
    }
    for (index = 0; index < 3; index++) {
        ready &= qf_part(qf_lv_find(shown[index]), QF_LVIR_LABEL, &labels[index]);
        if (labels[index].top > top) {
            top = labels[index].top;
        }
        if (labels[index].bottom < bottom) {
            bottom = labels[index].bottom;
        }
    }
    GetClientRect(qf_view, &client);
    qf_to_screen(qf_view, &client);
    /* From the background right of A3's label, leftwards across the three labels only. */
    from.x = labels[2].right + 10;
    from.y = top + 2;
    to.x = labels[0].left - 4 > client.left + 2 ? labels[0].left - 4 : client.left + 2;
    to.y = bottom - 2;
    ready &= from.x < client.right - 2 && to.y > from.y;
    for (index = 0; index < 3; index++) {
        probe_start("lab");
        probe_u32("i", index);
        probe_rect("lb", &labels[index]);
        probe_u32("x", (DWORD) (labels[index].left < from.x && labels[index].right > to.x &&
                                labels[index].top < to.y && labels[index].bottom > from.y));
        probe_end();
    }
    probe_start("band");
    probe_point("from", from.x, from.y);
    probe_point("to", to.x, to.y);
    probe_rect("cl", &client);
    probe_u32("ok", (DWORD) ready);
    probe_end();
    if (!ready || !qf_part(qf_lv_find("A2"), QF_LVIR_ICON, &icon)) {
        return;
    }
    qf_front(window);
    qf_click("a2", (icon.left + icon.right) / 2, (icon.top + icon.bottom) / 2);
    qf_pump(700);
    qf_sel_line("before");
    qf_band(window, "ctrl1", &from, &to, 1);
    qf_pump(600);
    qf_band(window, "ctrl2", &from, &to, 1);
    qf_pump(600);
    qf_band(window, "plain", &from, &to, 0);
}

/* ---- Q100FADR: the address box ------------------------------------------------------ */

/* Each folder window's caption, front to back. */
static BOOL CALLBACK qf_win_one(HWND window, LPARAM lparam)
{
    DWORD *count = (DWORD *) lparam;

    if (qf_is_cabinet(window) && *count < 8) {
        qf_title(window, qf_text, sizeof(qf_text));
        probe_start("win");
        probe_u32("i", *count);
        probe_u32("fg", (DWORD) (GetForegroundWindow() == window));
        probe_u32("ic", (DWORD) (IsIconic(window) != 0));
        probe_short_text("tx", qf_text);
        probe_end();
        (*count)++;
    }
    return TRUE;
}

static void qf_wins_lines(void)
{
    DWORD count = 0;

    EnumWindows(qf_win_one, (LPARAM) &count);
}

/*
 * After a pick, for 3 s: when the folder windows' count or @p window's caption
 * changed, then what each window shows and where the box's selection is.
 */
static void qf_pick_watch(const char *c, HWND window, HWND combo)
{
    DWORD start = qf_now();
    DWORD before = qf_cabinets();
    DWORD count = before;
    long changed = -1;
    long current;
    int answered = 0;
    char was[QF_TEXT];

    qf_title(window, was, sizeof(was));
    while (qf_now() - start < 3000) {
        qf_pump(100);
        count = qf_cabinets();
        qf_title(window, qf_title_now, sizeof(qf_title_now));
        if (changed < 0 && (count != before || !IsWindow(window) ||
                            lstrcmpA(qf_title_now, was) != 0)) {
            changed = (long) (qf_now() - start);
        }
    }
    current = (long) qf_ask(combo, CB_GETCURSEL, 0, 0, &answered);
    probe_start("pick");
    probe_str("c", c);
    probe_u32("n0", before);
    probe_u32("n1", count);
    probe_s32("t", changed);
    qf_tick_field();
    probe_u32("ow", (DWORD) (IsWindow(window) != 0));
    probe_short_text("ot", qf_title_now);
    probe_s32("cur", answered ? current : -2L);
    probe_end();
    qf_wins_lines();
}

/* The box's state, and its dropped list's when there is one. */
static void qf_combo_line(const char *c, HWND combo)
{
    HWND list = qf_shell_top("ComboLBox");
    int answered = 0;
    DWORD dropped = qf_ask(combo, CB_GETDROPPEDSTATE, 0, 0, &answered);
    long current = (long) qf_ask(combo, CB_GETCURSEL, 0, 0, &answered);
    DWORD count = qf_ask(combo, CB_GETCOUNT, 0, 0, &answered);
    long list_current = -2;
    RECT rect;

    SetRect(&rect, 0, 0, 0, 0);
    if (list != NULL) {
        GetWindowRect(list, &rect);
        list_current = (long) qf_ask(list, LB_GETCURSEL, 0, 0, &answered);
    }
    probe_start("cb");
    probe_str("c", c);
    probe_u32("dr", dropped);
    probe_s32("cur", current);
    probe_u32("n", count);
    probe_u32("lb", (DWORD) (list != NULL));
    if (list != NULL) {
        probe_rect("lr", &rect);
        probe_s32("lcur", list_current);
    }
    probe_end();
}

/* Entry @p index of the dropped list, on the screen; 0 when there is none. */
static int qf_list_entry(long index, RECT *rect)
{
    HWND list = qf_shell_top("ComboLBox");
    BYTE *page = probe_shared();
    int answered = 0;

    SetRect(rect, 0, 0, 0, 0);
    if (list == NULL || page == NULL) {
        return 0;
    }
    probe_zero(page + QF_AT_RECT, 16);
    if (qf_ask(list, LB_GETITEMRECT, (WPARAM) index, (LPARAM) (page + QF_AT_RECT), &answered) ==
            (DWORD) LB_ERR ||
        !answered) {
        return 0;
    }
    rect->left = (long) qf_get(page + QF_AT_RECT);
    rect->top = (long) qf_get(page + QF_AT_RECT + 4);
    rect->right = (long) qf_get(page + QF_AT_RECT + 8);
    rect->bottom = (long) qf_get(page + QF_AT_RECT + 12);
    qf_to_screen(list, rect);
    return 1;
}

static void qf_addr(void)
{
    HWND window = qf_open("n03", QF_FIX "\\N03", 3);
    HWND toolbar;
    HWND combo;
    RECT rect;
    int had;

    if (window == NULL) {
        return;
    }
    toolbar = qf_kid(window, NULL, QF_ID_TOOLBAR);
    had = toolbar != NULL && IsWindowVisible(toolbar);
    if (!had) {
        qf_command(window, QF_CMD_TOOLBAR, 800);
    }
    toolbar = qf_kid(window, NULL, QF_ID_TOOLBAR);
    combo = qf_kid(window, NULL, QF_ID_ADDRESS);
    SetRect(&rect, 0, 0, 0, 0);
    if (combo != NULL) {
        GetWindowRect(combo, &rect);
    }
    probe_start("tb");
    probe_u32("had", (DWORD) had);
    probe_u32("now", (DWORD) (toolbar != NULL && IsWindowVisible(toolbar)));
    probe_u32("cb", (DWORD) (combo != NULL));
    probe_rect("r", &rect);
    probe_end();
    if (combo == NULL) {
        return;
    }
    /* The mouse: a click on the box's button, the pointer over (C:), a click on Fix11. */
    qf_combo_line("pre", combo);
    qf_front(window);
    qf_click("button", rect.right - 8, (rect.top + rect.bottom) / 2);
    qf_pump(500);
    qf_combo_line("mdrop", combo);
    probe_shot2("FD50", qf_shell_pid, 0, PROBE_SHOT_TOPS);
    if (qf_list_entry(2, &rect)) {
        qf_at("drive", (rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
        qf_pump(300);
        qf_combo_line("mover", combo);
        probe_shot2("FD51", qf_shell_pid, 0, PROBE_SHOT_TOPS);
    }
    if (qf_list_entry(4, &rect) &&
        qf_click("fix11", (rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2)) {
        qf_pick_watch("mouse", window, combo);
    } else {
        qf_key(VK_ESCAPE);
    }
    qf_park();
    /* The keys: F4 drops it, Up moves to the parent's row, Enter picks. */
    if (!qf_too_late("enter") && IsWindow(window)) {
        qf_front(window);
        qf_key(VK_F4);
        qf_pump(500);
        qf_combo_line("kdrop", combo);
        qf_key(VK_UP);
        qf_pump(300);
        qf_combo_line("kup", combo);
        probe_shot2("FD52", qf_shell_pid, 0, PROBE_SHOT_TOPS);
        qf_key(VK_RETURN);
        qf_pick_watch("enter", window, combo);
    }
    /* Up with the list folded again: whether a move alone goes there. */
    if (!qf_too_late("closed") && IsWindow(window)) {
        qf_front(window);
        qf_key(VK_F4);
        qf_pump(400);
        qf_key(VK_F4);
        qf_pump(400);
        qf_combo_line("kfold", combo);
        qf_key(VK_UP);
        qf_pick_watch("closed", window, combo);
        qf_key(VK_ESCAPE);
    }
}

/* ---- Q100FHIT: the header's dividers ------------------------------------------------ */

static int qf_head_widths(HWND header, long *widths, long most)
{
    BYTE *page = probe_shared();
    int answered = 0;
    long count = (long) qf_ask(header, QF_HDM_GETITEMCOUNT, 0, 0, &answered);
    long item;

    if (!answered || page == NULL) {
        return 0;
    }
    for (item = 0; item < count && item < most; item++) {
        /* HD_ITEM: mask, cxy. */
        qf_put(page + QF_AT_ITEM, QF_HDI_WIDTH);
        qf_put(page + QF_AT_ITEM + 4, 0);
        qf_ask(header, QF_HDM_GETITEMA, (WPARAM) item, (LPARAM) (page + QF_AT_ITEM), &answered);
        widths[item] = (long) qf_get(page + QF_AT_ITEM + 4);
    }
    return (int) (count < most ? count : most);
}

static void qf_head_line(const char *c, HWND header)
{
    long widths[4];
    char text[25];
    DWORD length = 0;
    int count = qf_head_widths(header, widths, 4);
    int index;

    text[0] = '\0';
    for (index = 0; index < count; index++) {
        length = qf_append(text, length, (DWORD) widths[index], sizeof(text));
    }
    probe_start("hd");
    probe_str("c", c);
    probe_u32("n", (DWORD) count);
    probe_str("w", count > 0 ? text : "-");
    probe_end();
}

/* HDM_HITTEST at each pixel from 7 left of a divider to 7 right of it, half way down. */
static void qf_head_hits(HWND header, DWORD divider, long x)
{
    BYTE *page = probe_shared();
    long dx;
    int answered = 0;
    long item;

    for (dx = -7; dx <= 7 && page != NULL; dx++) {
        /* HDHITTESTINFO: pt, flags, iItem. */
        qf_put(page + QF_AT_HIT, (DWORD) (x + dx));
        qf_put(page + QF_AT_HIT + 4, 8);
        qf_put(page + QF_AT_HIT + 8, 0);
        qf_put(page + QF_AT_HIT + 12, 0xFFFFFFFFUL);
        item = (long) qf_ask(header, QF_HDM_HITTEST, 0, (LPARAM) (page + QF_AT_HIT), &answered);
        probe_start("hht");
        probe_u32("d", divider);
        probe_s32("dx", dx);
        probe_hex("fl", qf_get(page + QF_AT_HIT + 8));
        probe_s32("i", answered ? item : -2L);
        probe_end();
    }
}

/* The widest text of each column, measured in the list's own font. */
static void qf_text_widths(HWND header)
{
    BYTE *page = probe_shared();
    int answered = 0;
    HFONT font = (HFONT) qf_ask(qf_view, WM_GETFONT, 0, 0, &answered);
    LOGFONTA face;
    HFONT mine = NULL;
    HDC dc = GetDC(NULL);
    HGDIOBJ old = NULL;
    long count = qf_lv_count();
    DWORD column;
    long item;
    SIZE size;

    probe_zero(&face, sizeof(face));
    if (font == NULL || GetObjectA(font, sizeof(face), &face) == 0) {
        SystemParametersInfoA(SPI_GETICONTITLELOGFONT, sizeof(face), &face, 0);
    }
    mine = CreateFontIndirectA(&face);
    if (mine != NULL) {
        old = SelectObject(dc, mine);
    }
    probe_start("font");
    probe_u32("lv", (DWORD) (font != NULL));
    probe_s32("h", face.lfHeight);
    probe_s32("wt", face.lfWeight);
    probe_short_text("face", face.lfFaceName);
    probe_end();
    for (column = 0; column < 4; column++) {
        long widest = 0;
        char top[QF_TEXT];

        top[0] = '\0';
        for (item = 0; item < count && item < 16; item++) {
            qf_lv_text(item, column, qf_text, sizeof(qf_text));
            if (qf_text[0] != '\0' &&
                GetTextExtentPoint32A(dc, qf_text, lstrlenA(qf_text), &size) && size.cx > widest) {
                widest = size.cx;
                lstrcpyA(top, qf_text);
            }
        }
        /* The header's own text: HD_ITEM's mask, cxy, pszText, hbm, cchTextMax. */
        size.cx = 0;
        if (page != NULL) {
            probe_zero(page + QF_AT_ITEM, 40);
            qf_put(page + QF_AT_ITEM, QF_HDI_TEXT);
            qf_put(page + QF_AT_ITEM + 8, (DWORD) (page + QF_AT_TEXT));
            qf_put(page + QF_AT_ITEM + 16, QF_TEXT_MAX);
            page[QF_AT_TEXT] = '\0';
            qf_ask(header, QF_HDM_GETITEMA, column, (LPARAM) (page + QF_AT_ITEM), &answered);
            page[QF_AT_TEXT + QF_TEXT_MAX - 1] = '\0';
            lstrcpynA(qf_text, (const char *) (page + QF_AT_TEXT), sizeof(qf_text));
            GetTextExtentPoint32A(dc, qf_text, lstrlenA(qf_text), &size);
        }
        probe_start("wid");
        probe_u32("col", column);
        probe_s32("px", widest);
        probe_s32("hx", size.cx);
        probe_short_text("tx", top);
        probe_end();
    }
    if (mine != NULL) {
        SelectObject(dc, old);
        DeleteObject(mine);
    }
    ReleaseDC(NULL, dc);
}

/* Explorer keeps every file folder's column widths in DirectoryCols as it closes one. */
static void qf_cols_keep(void)
{
    HKEY key;

    qf_cols_had = 0;
    qf_cols_size = sizeof(qf_cols);
    if (RegOpenKeyExA(HKEY_CURRENT_USER, QF_EXPLORER, 0, KEY_READ, &key) == ERROR_SUCCESS) {
        qf_cols_had = RegQueryValueExA(key, "DirectoryCols", NULL, &qf_cols_type, qf_cols,
                                       &qf_cols_size) == ERROR_SUCCESS;
        RegCloseKey(key);
    }
    probe_start("cols");
    probe_u32("had", (DWORD) qf_cols_had);
    probe_u32("sz", qf_cols_had ? qf_cols_size : 0);
    probe_hex("crc", qf_cols_had ? probe_crc32(0, qf_cols, qf_cols_size) : 0);
    probe_end();
}

static void qf_cols_back(void)
{
    HKEY key;
    BYTE now[64];
    DWORD size = sizeof(now);
    DWORD type = 0;
    int same = 0;

    if (RegOpenKeyExA(HKEY_CURRENT_USER, QF_EXPLORER, 0, KEY_ALL_ACCESS, &key) != ERROR_SUCCESS) {
        return;
    }
    if (qf_cols_had) {
        RegSetValueExA(key, "DirectoryCols", 0, qf_cols_type, qf_cols, qf_cols_size);
        same = RegQueryValueExA(key, "DirectoryCols", NULL, &type, now, &size) == ERROR_SUCCESS &&
               size == qf_cols_size &&
               probe_crc32(0, now, size) == probe_crc32(0, qf_cols, qf_cols_size);
    } else {
        RegDeleteValueA(key, "DirectoryCols");
        same = RegQueryValueExA(key, "DirectoryCols", NULL, &type, now, &size) != ERROR_SUCCESS;
    }
    RegCloseKey(key);
    probe_start("cols");
    probe_str("at", "end");
    probe_u32("restored", (DWORD) same);
    probe_end();
    probe_check(same, "columns_put_back");
}

static void qf_hits(void)
{
    static const char *const names[4] = {"A long name for the fit.txt", "Pic.bmp", "Data.q1z",
                                         "Note.txt"};
    static const DWORD order[4] = {2, 0, 1, 3};
    HWND window = NULL;
    HWND header;
    long widths[4];
    long x;
    POINT point;
    DWORD index;
    DWORD column;
    int count;

    if (qf_folder(QF_WORK "\\HITS", names, 4)) {
        window = qf_open("hits", QF_WORK "\\HITS", 4);
    }
    if (window == NULL) {
        return;
    }
    qf_cols_keep();
    qf_command(window, QF_CMD_DETAILS, 800);
    qf_view = qf_kid(window, "SysListView32", 0);
    header = qf_kid(qf_view, "SysHeader32", 0);
    count = header != NULL ? qf_head_widths(header, widths, 4) : 0;
    qf_head_line("start", header);
    if (count < 4) {
        return;
    }
    qf_head_hits(header, 0, widths[0]);
    qf_head_hits(header, 1, widths[0] + widths[1]);
    qf_text_widths(header);
    for (index = 0; index < 4 && !qf_too_late("fit"); index++) {
        column = order[index];
        qf_head_widths(header, widths, 4);
        x = 0;
        for (count = 0; count <= (int) column; count++) {
            x += widths[count];
        }
        /* A pixel left of the column's right edge, where SHOTSW4 found its divider. */
        point.x = x - 1;
        point.y = 8;
        ClientToScreen(header, &point);
        qf_front(window);
        qf_click("div", point.x, point.y);
        qf_click("div", point.x, point.y);
        qf_pump(600);
        x = widths[column];
        qf_head_widths(header, widths, 4);
        probe_start("fit");
        probe_u32("col", column);
        probe_s32("was", x);
        probe_s32("now", widths[column]);
        probe_end();
    }
    qf_head_line("end", header);
    qf_close(window);
    qf_pump(500);
    qf_cols_back();
}

/* ---- Q100FLIN: the status bar, a line of scrolling, the icons, a title ------------- */

static void qf_status_lines(HWND window)
{
    HWND status = qf_kid(window, NULL, QF_ID_STATUS);
    BYTE *page = probe_shared();
    int answered = 0;
    DWORD parts = 0;
    DWORD part;
    RECT client;

    SetRect(&client, 0, 0, 0, 0);
    if (status != NULL) {
        GetClientRect(status, &client);
    }
    if (page != NULL && status != NULL) {
        probe_zero(page + QF_AT_INTS, 32);
        parts = qf_ask(status, QF_SB_GETPARTS, 4, (LPARAM) (page + QF_AT_INTS), &answered);
    }
    probe_start("sb");
    probe_u32("found", (DWORD) (status != NULL));
    probe_u32("n", parts);
    probe_rect("cl", &client);
    if (parts > 0) {
        probe_s32("p0", (long) qf_get(page + QF_AT_INTS));
    }
    if (parts > 1) {
        probe_s32("p1", (long) qf_get(page + QF_AT_INTS + 4));
    }
    probe_end();
    if (page == NULL || status == NULL) {
        return;
    }
    /* SB_GETBORDERS: the horizontal and vertical borders and the gap between parts. */
    probe_zero(page + QF_AT_INTS, 12);
    qf_ask(status, QF_SB_GETBORDERS, 0, (LPARAM) (page + QF_AT_INTS), &answered);
    probe_start("sbb");
    probe_u32("ok", (DWORD) answered);
    probe_s32("h", (long) qf_get(page + QF_AT_INTS));
    probe_s32("v", (long) qf_get(page + QF_AT_INTS + 4));
    probe_s32("gap", (long) qf_get(page + QF_AT_INTS + 8));
    probe_end();
    for (part = 0; part < parts && part < 4; part++) {
        RECT rect;

        probe_zero(page + QF_AT_RECT, 16);
        qf_ask(status, QF_SB_GETRECT, part, (LPARAM) (page + QF_AT_RECT), &answered);
        rect.left = (long) qf_get(page + QF_AT_RECT);
        rect.top = (long) qf_get(page + QF_AT_RECT + 4);
        rect.right = (long) qf_get(page + QF_AT_RECT + 8);
        rect.bottom = (long) qf_get(page + QF_AT_RECT + 12);
        probe_start("sbr");
        probe_u32("i", part);
        probe_rect("r", &rect);
        probe_end();
    }
}

/* Item 0's corner and the view's origin, then after one line and two of a scroll bar. */
static void qf_line_case(const char *c, UINT message, WPARAM line, WPARAM home)
{
    BYTE *page = probe_shared();
    RECT rect;
    long x[3];
    long y[3];
    long ox[3];
    long oy[3];
    DWORD round;
    int answered = 0;

    qf_ask(qf_view, message, home, 0, &answered);
    qf_pump(200);
    for (round = 0; round < 3; round++) {
        if (round > 0) {
            qf_ask(qf_view, message, line, 0, &answered);
            qf_pump(200);
        }
        qf_part(0, QF_LVIR_BOUNDS, &rect);
        x[round] = rect.left;
        y[round] = rect.top;
        ox[round] = 0;
        oy[round] = 0;
        if (page != NULL) {
            probe_zero(page + QF_AT_RECT, 8);
            qf_ask(qf_view, QF_LVM_GETORIGIN, 0, (LPARAM) (page + QF_AT_RECT), &answered);
            ox[round] = (long) qf_get(page + QF_AT_RECT);
            oy[round] = (long) qf_get(page + QF_AT_RECT + 4);
        }
    }
    probe_start("line");
    probe_str("c", c);
    probe_hex("st", (DWORD) GetWindowLongA(qf_view, GWL_STYLE) & 0x00300003UL);
    probe_point("i0", x[0], y[0]);
    probe_point("i1", x[1], y[1]);
    probe_point("i2", x[2], y[2]);
    probe_point("o1", ox[1] - ox[0], oy[1] - oy[0]);
    probe_point("o2", ox[2] - ox[1], oy[2] - oy[1]);
    probe_end();
}

/* An icon drawn at its own size on white in a 32x32 bitmap, as a CRC of its pixels. */
static void qf_icon_line(const char *k, HICON icon)
{
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 32, 32);
    HGDIOBJ old = SelectObject(dc, bitmap);
    RECT all;
    DWORD crc = 0;
    long x;
    long y;
    COLORREF pixel;

    SetRect(&all, 0, 0, 32, 32);
    FillRect(dc, &all, (HBRUSH) GetStockObject(WHITE_BRUSH));
    if (icon != NULL) {
        DrawIconEx(dc, 0, 0, icon, 0, 0, 0, NULL, DI_NORMAL);
        for (y = 0; y < 32; y++) {
            for (x = 0; x < 32; x++) {
                pixel = GetPixel(dc, x, y);
                crc = probe_crc32(crc, &pixel, sizeof(pixel));
            }
        }
    }
    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);
    ReleaseDC(NULL, screen);
    probe_start("ico");
    probe_str("k", k);
    probe_u32("h", (DWORD) (icon != NULL));
    probe_hex("crc", crc);
    probe_end();
}

static void qf_file_icon(const char *k, const char *path, UINT flags)
{
    probe_zero(&qf_info, sizeof(qf_info));
    if (qf_file_info != NULL) {
        qf_file_info(path, 0, &qf_info, sizeof(qf_info), QF_SHGFI_ICON | flags);
    }
    qf_icon_line(k, qf_info.hIcon);
    if (qf_info.hIcon != NULL) {
        DestroyIcon(qf_info.hIcon);
    }
}

static void qf_icons(HWND window)
{
    int answered = 0;

    qf_icon_line("wsm", (HICON) qf_ask(window, WM_GETICON, ICON_SMALL, 0, &answered));
    qf_icon_line("wbig", (HICON) qf_ask(window, WM_GETICON, ICON_BIG, 0, &answered));
    qf_icon_line("csm", (HICON) GetClassLongA(window, GCL_HICONSM));
    qf_icon_line("cbig", (HICON) GetClassLongA(window, GCL_HICON));
    qf_file_icon("fsm", QF_FIX "\\N40", QF_SHGFI_SMALLICON);
    qf_file_icon("fsmo", QF_FIX "\\N40", QF_SHGFI_SMALLICON | QF_SHGFI_OPENICON);
    qf_file_icon("fbig", QF_FIX "\\N40", QF_SHGFI_LARGEICON);
    qf_file_icon("fbigo", QF_FIX "\\N40", QF_SHGFI_LARGEICON | QF_SHGFI_OPENICON);
}

static void qf_lines(void)
{
    static const char *const none[1] = {"Keep.txt"};
    HWND window = qf_open("n40", QF_FIX "\\N40", 40);

    if (window != NULL) {
        qf_status_lines(window);
        qf_line_case("large", WM_VSCROLL, SB_LINEDOWN, SB_TOP);
        qf_icons(window);
        qf_command(window, QF_CMD_DETAILS, 800);
        qf_view = qf_kid(window, "SysListView32", 0);
        qf_line_case("details", WM_VSCROLL, SB_LINEDOWN, SB_TOP);
        /* Lower, so that small icons need their scroll bar too. */
        SetWindowPos(window, NULL, 0, 0, 424, 200, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        qf_command(window, QF_CMD_SMALL, 800);
        qf_view = qf_kid(window, "SysListView32", 0);
        qf_line_case("small", WM_VSCROLL, SB_LINEDOWN, SB_TOP);
        qf_command(window, QF_CMD_LIST, 800);
        qf_view = qf_kid(window, "SysListView32", 0);
        qf_line_case("list", WM_HSCROLL, SB_LINERIGHT, SB_LEFT);
        qf_command(window, QF_CMD_LARGE, 500);
        qf_close(window);
    }
    /* A folder whose name is mixed case, opened by its path in lower case. */
    if (!qf_too_late("title") && qf_folder(QF_WORK "\\MixCase", none, 1)) {
        window = qf_open("lower", "c:\\w95t\\tmp\\q100f\\mixcase", 1);
        probe_zero(&qf_info, sizeof(qf_info));
        if (qf_file_info != NULL) {
            qf_file_info("c:\\w95t\\tmp\\q100f\\mixcase", 0, &qf_info, sizeof(qf_info),
                         QF_SHGFI_DISPLAYNAME);
        }
        probe_start("dn");
        probe_short_text("tx", qf_info.szDisplayName);
        probe_end();
        qf_close(window);
    }
}

/* ---- Q100FNT1 and Q100FNT2: changes under an open window ------------------------------- */

/*
 * After a change at @p start, read every 50 ms for up to @p ms: when the window
 * went, when its caption changed and when its list's count did.
 */
static void qf_watch(const char *c, HWND window, DWORD start, DWORD ms)
{
    long gone = -1;
    long retitled = -1;
    long listed = -1;
    long count0 = qf_lv_count();
    long count = count0;
    char was[QF_TEXT];

    qf_title(window, was, sizeof(was));
    while (qf_now() - start < ms && gone < 0) {
        qf_pump(50);
        if (!IsWindow(window) || !IsWindowVisible(window)) {
            gone = (long) (qf_now() - start);
            break;
        }
        qf_title(window, qf_title_now, sizeof(qf_title_now));
        if (retitled < 0 && lstrcmpA(qf_title_now, was) != 0) {
            retitled = (long) (qf_now() - start);
        }
        count = qf_lv_count();
        if (listed < 0 && count != count0) {
            listed = (long) (qf_now() - start);
        }
    }
    probe_start("ch");
    probe_str("c", c);
    probe_s32("gone", gone);
    probe_s32("tt", retitled);
    probe_s32("lv", listed);
    qf_tick_field();
    probe_s32("n", count);
    probe_short_text("t1", gone < 0 ? qf_title_now : "-");
    probe_end();
}

static void qf_notify_path(LONG event, UINT flags, const char *one, const char *two)
{
    if (qf_notify != NULL) {
        qf_notify(event, QF_SHCNF_PATH | flags, one, two);
    }
}

/* One folder-level case on a window of its own: its file and itself removed, or renamed. */
static void qf_fold_case(const char *c, const char *dir, const char *moved, int notify)
{
    static const char *const one[1] = {"A.TXT"};
    HWND window = NULL;
    DWORD start;
    BOOL done;
    DWORD error;

    if (qf_folder(dir, one, 1)) {
        window = qf_open(c, dir, 1);
    }
    if (window == NULL) {
        return;
    }
    start = qf_now();
    if (moved == NULL) {
        qf_join(qf_path, dir, "A.TXT");
        DeleteFileA(qf_path);
        SetLastError(0x9898);
        done = RemoveDirectoryA(dir);
        error = GetLastError();
        if (notify) {
            qf_notify_path(QF_SHCNE_RMDIR, 0, dir, NULL);
        }
    } else {
        SetLastError(0x9898);
        done = MoveFileA(dir, moved);
        error = GetLastError();
        if (notify) {
            qf_notify_path(QF_SHCNE_RENAMEFOLDER, 0, dir, moved);
        }
    }
    probe_start("act");
    probe_str("c", c);
    probe_u32("r", (DWORD) done);
    probe_hex("e", error);
    probe_u32("ms", qf_now() - start);
    probe_end();
    qf_watch(c, window, start, 3500);
    qf_close(window);
}

static void qf_fold(void)
{
    qf_fold_case("rdp", QF_WORK "\\R1", NULL, 0);
    if (!qf_too_late("rdn")) {
        qf_fold_case("rdn", QF_WORK "\\R2", NULL, 1);
    }
    if (!qf_too_late("rnn")) {
        qf_fold_case("rnn", QF_WORK "\\R3", QF_WORK "\\R3X", 1);
    }
    if (!qf_too_late("rnp")) {
        qf_fold_case("rnp", QF_WORK "\\R4", QF_WORK "\\R4X", 0);
    }
}

/*
 * Two files made @p gap ms apart: when the list first counts one more, and
 * when it counts both, from the first file's making.
 */
static void qf_pair_case(const char *c, const char *first, const char *second)
{
    DWORD start;
    DWORD made;
    long count0 = qf_lv_count();
    long count;
    long one = -1;
    long both = -1;

    start = qf_now();
    qf_join(qf_path, QF_WORK "\\PAIR", first);
    qf_write(qf_path, 10);
    qf_wait_until(start, 500);
    made = qf_now() - start;
    qf_join(qf_path, QF_WORK "\\PAIR", second);
    qf_write(qf_path, 10);
    while (qf_now() - start < 4000 && both < 0) {
        qf_pump(50);
        count = qf_lv_count();
        if (one < 0 && count > count0) {
            one = (long) (qf_now() - start);
        }
        if (count >= count0 + 2) {
            both = (long) (qf_now() - start);
        }
    }
    count = qf_lv_count();
    probe_start("pair");
    probe_str("c", c);
    probe_u32("gap", made);
    probe_s32("t1", one);
    probe_s32("t2", both);
    qf_tick_field();
    probe_s32("n", count);
    probe_end();
}

/* A file made, then SHCNE_CREATE with SHCNF_FLUSH: the call's own time and the list's. */
static void qf_flush_case(const char *c, const char *name)
{
    DWORD start;
    DWORD call;
    long count0 = qf_lv_count();
    long seen = -1;

    qf_join(qf_path, QF_WORK "\\PAIR", name);
    start = qf_now();
    qf_write(qf_path, 10);
    qf_notify_path(QF_SHCNE_CREATE, QF_SHCNF_FLUSH, qf_path, NULL);
    call = qf_now() - start;
    while (qf_now() - start < 3000 && seen < 0) {
        if (qf_lv_count() > count0) {
            seen = (long) (qf_now() - start);
            break;
        }
        qf_pump(50);
    }
    probe_start("flush");
    probe_str("c", c);
    probe_u32("call", call);
    probe_s32("t", seen);
    qf_tick_field();
    probe_end();
}

/*
 * A file grown from 100 to 3,000 bytes, which no name change shows, then
 * SHCNE_UPDATEITEM with SHCNF_FLUSH: when Details' Size column follows.
 */
static void qf_update_case(const char *c, const char *name, const char *shown)
{
    long item = qf_lv_find(shown);
    char before[QF_TEXT];
    DWORD start;
    DWORD call;
    long seen = -1;

    qf_lv_text(item, 1, before, sizeof(before));
    qf_join(qf_path, QF_WORK "\\PAIR", name);
    start = qf_now();
    qf_write(qf_path, 3000);
    qf_notify_path(QF_SHCNE_UPDATEITEM, QF_SHCNF_FLUSH, qf_path, NULL);
    call = qf_now() - start;
    while (qf_now() - start < 3000 && seen < 0) {
        qf_lv_text(qf_lv_find(shown), 1, qf_text, sizeof(qf_text));
        if (lstrcmpA(qf_text, before) != 0) {
            seen = (long) (qf_now() - start);
            break;
        }
        qf_pump(50);
    }
    probe_start("upd");
    probe_str("c", c);
    probe_s32("i", item);
    probe_short_text("was", before);
    probe_short_text("now", qf_text);
    probe_u32("call", call);
    probe_s32("t", seen);
    qf_tick_field();
    probe_end();
}

static void qf_pair(void)
{
    static const char *const names[4] = {"Base.txt", "U1.txt", "U2.txt", "Zed.txt"};
    HWND window = NULL;
    DWORD index;

    if (qf_folder(QF_WORK "\\PAIR", names, 4)) {
        qf_join(qf_path, QF_WORK "\\PAIR", "U1.txt");
        qf_write(qf_path, 100);
        qf_join(qf_path, QF_WORK "\\PAIR", "U2.txt");
        qf_write(qf_path, 100);
        window = qf_open("pair", QF_WORK "\\PAIR", 4);
    }
    if (window == NULL) {
        return;
    }
    qf_command(window, QF_CMD_DETAILS, 800);
    qf_view = qf_kid(window, "SysListView32", 0);
    for (index = 0; index < 2 && !qf_too_late("pair"); index++) {
        qf_pair_case(index == 0 ? "p1" : "p2", index == 0 ? "P1.txt" : "P3.txt",
                     index == 0 ? "P2.txt" : "P4.txt");
        qf_pump(500);
    }
    for (index = 0; index < 2 && !qf_too_late("flush"); index++) {
        qf_flush_case(index == 0 ? "f1" : "f2", index == 0 ? "F1.txt" : "F2.txt");
        qf_pump(300);
    }
    for (index = 0; index < 2 && !qf_too_late("update"); index++) {
        qf_update_case(index == 0 ? "u1" : "u2", index == 0 ? "U1.txt" : "U2.txt",
                       index == 0 ? "U1" : "U2");
        qf_pump(300);
    }
    qf_close(window);
}

/* ---- the entry -------------------------------------------------------------------------- */

static int qf_bind(void)
{
    HMODULE shell = LoadLibraryA("SHELL32.DLL");
    HMODULE winmm = LoadLibraryA("WINMM.DLL");

    qf_execute = shell != NULL ? (QfExecute) GetProcAddress(shell, "ShellExecuteA") : NULL;
    qf_notify = shell != NULL ? (QfChangeNotify) GetProcAddress(shell, "SHChangeNotify") : NULL;
    qf_file_info = shell != NULL ? (QfFileInfo) GetProcAddress(shell, "SHGetFileInfoA") : NULL;
    qf_time_get = winmm != NULL ? (QfTime) GetProcAddress(winmm, "timeGetTime") : NULL;
    probe_start("bind");
    probe_u32("exec", (DWORD) (qf_execute != NULL));
    probe_u32("notify", (DWORD) (qf_notify != NULL));
    probe_u32("info", (DWORD) (qf_file_info != NULL));
    probe_u32("tgt", (DWORD) (qf_time_get != NULL));
    probe_end();
    return qf_execute != NULL;
}

/* One mode a line: the first word the command line holds wins. */
/* clang-format off */
static const QfMode qf_modes[9] = {
    {"/fahead", "Q100FTA", qf_ahead},
    {"/fdouble", "Q100FTB", qf_double},
    {"/fslow", "Q100FSLW", qf_slow},
    {"/fband", "Q100FBND", qf_band_mode},
    {"/faddr", "Q100FADR", qf_addr},
    {"/fhits", "Q100FHIT", qf_hits},
    {"/flines", "Q100FLIN", qf_lines},
    {"/fnfold", "Q100FNT1", qf_fold},
    {"/fnpair", "Q100FNT2", qf_pair},
};
/* clang-format on */

void w95t_entry(void)
{
    const QfMode *mode = &qf_modes[0];
    DWORD index;
    int restored = 1;

    probe_no_fault_box();
    qf_started = GetTickCount();
    for (index = 0; index < sizeof(qf_modes) / sizeof(qf_modes[0]); index++) {
        if (probe_has_argument(qf_modes[index].word)) {
            mode = &qf_modes[index];
            break;
        }
    }
    qf_id = mode->id;
    probe_begin(qf_id);
    probe_in_init(qf_id);
    probe_env("start");
    if (!qf_shell()) {
        probe_start("tray");
        probe_str("found", "absent");
        probe_end();
    } else if (!qf_exists(QF_MARKER)) {
        /* Not the copy made for Explorer: the reference itself stays as it is. */
        probe_start("skip|nocopyb");
        probe_end();
    } else if (qf_bind()) {
        qf_tmp_made = !qf_exists(QF_TMP);
        CreateDirectoryA(QF_TMP, NULL);
        qf_remove_tree(QF_WORK, 0);
        qf_note(qf_entry_wins, &qf_entry_count);
        qf_drop_streams("start");
        mode->run();
        qf_park();
        qf_close_new();
        qf_pump(500);
        qf_remove_tree(QF_WORK, 0);
        if (qf_exists(QF_WORK)) {
            qf_pump(1000);
            qf_remove_tree(QF_WORK, 0);
        }
        if (qf_tmp_made) {
            RemoveDirectoryA(QF_TMP);
        }
        qf_drop_streams("end");
        restored = !qf_exists(QF_WORK) && qf_cabinets() == qf_entry_count;
        probe_start("end");
        probe_u32("restored", (DWORD) restored);
        probe_end();
    }
    probe_env("end");
    probe_finish();
}
