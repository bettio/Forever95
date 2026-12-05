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
 * Explorer's desktop and Start menu seen from a program, for run 12's copy B
 * (the reference with Windows 95's own Explorer as the shell, pruned to what
 * this project's shell shows). Each entry is a mode of this program with a
 * trace of its own; every case opens with a "case" line.
 *
 * Copy B's first boot, under Program Manager (list RUN12P), reading only:
 *   Q100BANP (/banpm) SHELL32 #100, SHRestricted, for each mask it knows and a
 *     few it does not, beside the Policies values it reads. Program Manager is
 *     the shell here.
 * Copy B's boot M, under Program Manager (list RUN12M), its last entry:
 *   Q100STUP (/startlinks) two StartUp shortcuts to this program, made with
 *     IShellLinkA as run 11's Q95STUP made its own, but B's before A's: the
 *     folder's order and the names' order disagree, so the order the peers
 *     start in says which one Explorer follows. Then the folder as listed, and
 *     how a process snapshot orders two children started one after the other,
 *     which tells the peers' snapshots apart.
 * Copy B's second boot, Explorer's first start: the shortcuts start /peer A and
 * /peer B, which make no window (a window with a button would stop the banner).
 * Each writes C:\W95T\RESULTS\STARTUP\Q100PERA.TXT (or B) as its standard
 * output: when it started and whether it was first, where a process snapshot
 * puts it beside the other, SHRestricted under Explorer, the band's style at
 * its first look and every change of it, of the work area and of the band's tab
 * control for 30 s (WS_CLIPCHILDREN on the band is the banner stopped for
 * good), the foreground's changes, StuckRects at both ends. The one that ends
 * second, or alone, deletes both shortcuts. Copy B's capture boot (list RUN12E,
 * TSTRUNW). Each entry says "absent" and passes where there is no
 * Shell_TrayWnd, and those that change anything say "skip" without
 * C:\W95T\COPYB.TXT:
 *   Q100STUK (/stuckread), the list's first: StuckRects as Explorer wrote it
 *     when boot 2's session ended, beside the bar, the work area, the band's
 *     style and SHRestricted at this boot; reading only.
 *   Q100WORK (/workarea) SPI_SETWORKAREA from Explorer's own area and from a
 *     smaller one: NULL, past the screen on every side and on one, empty,
 *     inverted; and an area a child sets before it ends. Each put back at once,
 *     with no flag, so that no window hears of it.
 *   Q100NARW (/narrow) Start menu cascades whose labels are 6 to 41 pixels
 *     wide, under Programs\Q100 narrow, every level of a chain open at once by
 *     the keys and photographed (DK07, DK08); the folders removed.
 *   Q100RCNT (/recent20) Documents with 20 and then 25 shortcuts in Recent,
 *     made with IShellLinkA past SHAddToRecentDocs' 15 (DK09, DK10); Recent and
 *     RecentDocs put back.
 *   Q100LOGO (/logo) the Start button's picture: its bitmap's colours, the
 *     screen's, and the system's logo icon drawn here with DrawCaptionTempA; a
 *     4-bit icon whose colour table is not the VGA one, drawn, to see whether
 *     icons keep their table's colours.
 *
 * Children (/k-wait, /k-wa) never write a line. A process that finds the
 * variable Q100DDEPTH but no role ends at once. Only the main thread writes
 * lines. Keys go out only while the foreground window is this program's or the
 * shell's ("fgmiss" otherwise). The peers' times are GetTickCount's, from
 * their own start, but for the tick each starts at, which is the boot's.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "PROBESH.H"
#include "W95X.H"

#define QD_PROGRAM "Q100DESK"
#define QD_CODE 0x10D00000UL
#define QD_DEPTH "Q100DDEPTH"
#define QD_MARKER "C:\\W95T\\COPYB.TXT"
#define QD_KID_WAIT "/k-wait"
#define QD_KID_AREA "/k-wa"
#define QD_GO_EVENT "Q100DESKGO"
#define QD_RANK_MUTEX "Q100PEERRANK"

#define QD_CLASS "W95T_QDK"
#define QD_TRAY_CLASS "Shell_TrayWnd"
#define QD_MENU_CLASS "#32768"

/* Past this a part is skipped with a "late" line: TSTRUN ends an entry at 60 s, PROBEIN at 50. */
#define QD_LATE_MS 30000
#define QD_SETTLE_MS 200
#define QD_SEND_MS 1000
#define QD_KEY_MS 350
#define QD_MENU_MS 2500
#define QD_KID_WAIT_MS 5000
#define QD_PEER_WATCH_MS 30000
#define QD_PEER_POLL_MS 250
#define QD_CHANGES 8
#define QD_FG_CHANGES 24
#define QD_VALUES 32
#define QD_VALUE_DATA 600
#define QD_RECENT_KEPT 48
#define QD_RECENT_LINKS 25

/* Where this program's structures live in probe_shared()'s page, clear of PROBESH's. */
#define QD_AT_ITEM 1024
#define QD_AT_TEXT 1536
#define QD_AT_TEXT_MAX 200

/* ---- Windows 95's names the 1994 headers predate --------------------------------------- */

#ifndef SPI_SETWORKAREA
#define SPI_SETWORKAREA 0x002F
#endif
#ifndef SM_CLEANBOOT
#define SM_CLEANBOOT 67
#endif
#ifndef ABM_GETSTATE
#define ABM_GETSTATE 0x00000004
#define ABM_GETTASKBARPOS 0x00000005
#endif
#define QD_SPI_GETNONCLIENTMETRICS 0x0029
#define QD_TCM_GETITEMCOUNT 0x1304
#define QD_SHCNE_CREATE 0x00000002L
#define QD_SHCNE_DELETE 0x00000004L
#define QD_SHCNE_MKDIR 0x00000008L
#define QD_SHCNE_RMDIR 0x00000010L
#define QD_SHCNE_UPDATEDIR 0x00001000L
#define QD_SHCNF_PATH 0x0001
#define QD_SHCNF_FLUSH 0x1000
#define QD_TH32CS_SNAPPROCESS 0x00000002UL
#define QD_DC_ICON 0x0004
#define QD_DC_TEXT 0x0008
#define QD_DC_INBUTTON 0x0010
/* The flags the Start picture is drawn with here. */
#define QD_START_CAPTION 0x201C
#define QD_LOGO_ICON 105

/* ---- types ------------------------------------------------------------------------------ */

typedef DWORD(WINAPI *QdRestricted)(DWORD mask);
typedef void(WINAPI *QdChangeNotify)(LONG event, UINT flags, LPCVOID first, LPCVOID second);
typedef UINT(WINAPI *QdAppBar)(DWORD message, void *data);
typedef BOOL(WINAPI *QdDrawCaption)(HWND window, HDC dc, const RECT *rect, HFONT font,
                                    HICON icon, LPCSTR text, UINT flags);
typedef HICON(WINAPI *QdIconFromResource)(BYTE *bits, DWORD size, BOOL icon, DWORD version,
                                          int cx, int cy, UINT flags);

typedef struct QdGuid
{
    DWORD d1;
    WORD d2;
    WORD d3;
    BYTE d4[8];
} QdGuid;

typedef LONG(WINAPI *QdCoInitialize)(LPVOID reserved);
typedef void(WINAPI *QdCoUninitialize)(void);
typedef LONG(WINAPI *QdCoCreate)(const QdGuid *clsid, LPVOID outer, DWORD context,
                                 const QdGuid *iid, LPVOID *object);
typedef LONG(WINAPI *QdMethodText)(LPVOID self, LPCSTR text);
typedef LONG(WINAPI *QdMethodGetText)(LPVOID self, LPSTR text, int size);
typedef LONG(WINAPI *QdMethodGetPath)(LPVOID self, LPSTR text, int size, void *find, DWORD flags);
typedef LONG(WINAPI *QdMethodInt)(LPVOID self, int value);
typedef LONG(WINAPI *QdMethodGetInt)(LPVOID self, int *value);
typedef LONG(WINAPI *QdMethodQuery)(LPVOID self, const QdGuid *iid, LPVOID *object);
typedef ULONG(WINAPI *QdMethodRelease)(LPVOID self);
typedef LONG(WINAPI *QdMethodSave)(LPVOID self, const WORD *name, BOOL remember);
typedef LONG(WINAPI *QdMethodLoad)(LPVOID self, const WORD *name, DWORD mode);

/* PROCESSENTRY32 as Windows 95's Toolhelp fills it (296 bytes). */
typedef struct QdProcessEntry
{
    DWORD dwSize;
    DWORD cntUsage;
    DWORD th32ProcessID;
    DWORD th32DefaultHeapID;
    DWORD th32ModuleID;
    DWORD cntThreads;
    DWORD th32ParentProcessID;
    LONG pcPriClassBase;
    DWORD dwFlags;
    char szExeFile[MAX_PATH];
} QdProcessEntry;

typedef HANDLE(WINAPI *QdSnapshot)(DWORD flags, DWORD pid);
typedef BOOL(WINAPI *QdProcessWalk)(HANDLE snapshot, QdProcessEntry *entry);

/* APPBARDATA, 36 bytes. */
typedef struct QdAppBarData
{
    DWORD cbSize;
    HWND hWnd;
    UINT uCallbackMessage;
    UINT uEdge;
    RECT rc;
    LPARAM lParam;
} QdAppBarData;

/* NONCLIENTMETRICSA, for the menus' font. */
typedef struct QdMetrics
{
    UINT cbSize;
    int iBorderWidth;
    int iScrollWidth;
    int iScrollHeight;
    int iCaptionWidth;
    int iCaptionHeight;
    LOGFONTA lfCaptionFont;
    int iSmCaptionWidth;
    int iSmCaptionHeight;
    LOGFONTA lfSmCaptionFont;
    int iMenuWidth;
    int iMenuHeight;
    LOGFONTA lfMenuFont;
    LOGFONTA lfStatusFont;
    LOGFONTA lfMessageFont;
} QdMetrics;

/* A key's value kept to be put back. */
typedef struct QdValue
{
    char name[40];
    DWORD type;
    DWORD size;
    int kept;
    BYTE data[QD_VALUE_DATA];
} QdValue;

/* Something the peers watch change: when, and what it became. */
typedef struct QdChange
{
    DWORD t;
    DWORD value;
    RECT rect;
} QdChange;

typedef struct QdMode
{
    const char *word;
    const char *id;
    void (*run)(void);
} QdMode;

/* ---- the program's state ---------------------------------------------------------------- */

static const char *qd_id = QD_PROGRAM;
static HINSTANCE qd_instance;
static DWORD qd_started;
static HMODULE qd_shell;
static HWND qd_tray;
static DWORD qd_tray_pid;
static BYTE *qd_page;
static HWND qd_own;
static char qd_self[MAX_PATH];

static QdValue qd_values[QD_VALUES];
static DWORD qd_value_count;
static int qd_key_existed;
static const char *qd_key_path;
static char qd_value_names[QD_VALUES][40];

/* ---- time, the pump and the budget ------------------------------------------------------ */

static void qd_pump_pending(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}

static void qd_pump(DWORD ms)
{
    DWORD start = GetTickCount();

    for (;;) {
        qd_pump_pending();
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

static int qd_late(const char *what)
{
    if (GetTickCount() - qd_started < QD_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static void qd_case(const char *tag)
{
    probe_start("case");
    probe_str("c", tag);
    probe_u32("ds", (GetTickCount() - qd_started + 50) / 100);
    probe_end();
}

/* The last error as a field, "kept" when the call left the sentinel 0x9595. */
static void qd_error(const char *key, DWORD error)
{
    if (error == 0x9595UL) {
        probe_str(key, "kept");
    } else {
        probe_u32(key, error);
    }
}

static void qd_copy(char *to, const char *from, DWORD cap)
{
    DWORD index;

    for (index = 0; index + 1 < cap && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static int qd_exists(const char *path)
{
    return GetFileAttributesA(path) != 0xFFFFFFFFUL;
}

/* The part of a path after its last backslash. */
static const char *qd_file_part(const char *path)
{
    const char *part = path;
    DWORD index;

    for (index = 0; path[index] != '\0'; index++) {
        if (path[index] == '\\') {
            part = path + index + 1;
        }
    }
    return part;
}

/* ---- windows ---------------------------------------------------------------------------- */

static void qd_class_of(HWND window, char *text, int size)
{
    text[0] = '\0';
    if (window != NULL) {
        GetClassNameA(window, text, size);
    }
}

static int qd_is_class(HWND window, const char *name)
{
    char text[32];

    qd_class_of(window, text, sizeof(text));
    return window != NULL && lstrcmpA(text, name) == 0;
}

static DWORD qd_pid_of(HWND window)
{
    DWORD pid = 0;

    if (window != NULL) {
        GetWindowThreadProcessId(window, &pid);
    }
    return pid;
}

/* Whose a window is: s this program, e the shell, o another process, n none. */
static char qd_whose(HWND window)
{
    DWORD pid;

    if (window == NULL) {
        return 'n';
    }
    pid = qd_pid_of(window);
    if (pid == GetCurrentProcessId()) {
        return 's';
    }
    if (pid != 0 && pid == qd_tray_pid) {
        return 'e';
    }
    return 'o';
}

typedef struct QdSeek
{
    const char *class_name;
    HWND found;
} QdSeek;

static BOOL CALLBACK qd_kid_one(HWND window, LPARAM parameter)
{
    QdSeek *seek = (QdSeek *) parameter;

    if (qd_is_class(window, seek->class_name)) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

/* The first descendant of a class, or NULL. */
static HWND qd_kid(HWND parent, const char *class_name)
{
    QdSeek seek;

    seek.class_name = class_name;
    seek.found = NULL;
    if (parent != NULL) {
        EnumChildWindows(parent, (WNDENUMPROC) qd_kid_one, (LPARAM) &seek);
    }
    return seek.found;
}

static void qd_rect_of(HWND window, RECT *rect)
{
    SetRect(rect, 0, 0, 0, 0);
    if (window != NULL) {
        GetWindowRect(window, rect);
    }
}

static DWORD qd_style_of(HWND window)
{
    return window != NULL ? (DWORD) GetWindowLongA(window, GWL_STYLE) : 0;
}

/* A message to a window that may be another process's, given up after a second. */
static DWORD qd_send(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int *answered)
{
    DWORD result = 0;
    int ok;

    ok = window != NULL && SendMessageTimeoutA(window, message, wparam, lparam, SMTO_ABORTIFHUNG,
                                               QD_SEND_MS, &result) != 0;
    if (answered != NULL) {
        *answered = ok;
    }
    return ok ? result : 0;
}

static int qd_tray_bind(void)
{
    qd_tray = FindWindowA(QD_TRAY_CLASS, NULL);
    qd_tray_pid = qd_pid_of(qd_tray);
    qd_page = probe_shared();
    return qd_tray != NULL;
}

/* The tray, its band and the band's tab control: rectangles and styles. */
static void qd_bar_lines(const char *tag)
{
    HWND band = qd_kid(qd_tray, "MSTaskSwWClass");
    HWND tabs = qd_kid(qd_tray, "SysTabControl32");
    RECT tray;
    RECT band_rect;
    RECT tabs_rect;

    qd_rect_of(qd_tray, &tray);
    qd_rect_of(band, &band_rect);
    qd_rect_of(tabs, &tabs_rect);
    probe_start("bar");
    probe_str("c", tag);
    probe_rect("tr", &tray);
    probe_rect("band", &band_rect);
    probe_rect("tabs", &tabs_rect);
    probe_end();
    probe_start("bars");
    probe_str("c", tag);
    probe_hex("trst", qd_style_of(qd_tray));
    probe_hex("trex", qd_tray != NULL ? (DWORD) GetWindowLongA(qd_tray, GWL_EXSTYLE) : 0);
    probe_hex("bst", qd_style_of(band));
    probe_hex("tst", qd_style_of(tabs));
    probe_end();
}

static void qd_work_line(const char *tag, const char *when)
{
    RECT work;

    SetRect(&work, -1, -1, -1, -1);
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
    probe_start("wk");
    probe_str("c", tag);
    probe_str("w", when);
    probe_rect("wa", &work);
    probe_end();
}

/* ---- input aimed at the shell's windows ------------------------------------------------- */

static void qd_vk(BYTE vk, int up)
{
    BYTE scan = (BYTE) MapVirtualKeyA(vk, 0);
    DWORD flags = up ? KEYEVENTF_KEYUP : 0;

    if (vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN || vk == VK_HOME ||
        vk == VK_END || vk == VK_PRIOR || vk == VK_NEXT || vk == VK_INSERT || vk == VK_DELETE) {
        flags |= KEYEVENTF_EXTENDEDKEY;
    }
    keybd_event(vk, scan, flags, 0);
}

/* Whether keys may go out now: the foreground window is this program's or the shell's. */
static int qd_keys_allowed(void)
{
    char whose = qd_whose(GetForegroundWindow());

    return whose == 's' || whose == 'e';
}

/* One key (with @p modifier held round it when not 0), then a pause; 0 when it may not go. */
static int qd_key(const char *tag, BYTE modifier, BYTE vk)
{
    if (!qd_keys_allowed()) {
        probe_start("fgmiss");
        probe_str("c", tag);
        probe_hex("vk", vk);
        probe_end();
        return 0;
    }
    if (modifier != 0) {
        qd_vk(modifier, 0);
        Sleep(30);
    }
    qd_vk(vk, 0);
    qd_vk(vk, 1);
    if (modifier != 0) {
        Sleep(30);
        qd_vk(modifier, 1);
    }
    qd_pump(QD_KEY_MS);
    return 1;
}

static BOOL CALLBACK qd_menu_one(HWND window, LPARAM parameter)
{
    DWORD *count = (DWORD *) parameter;

    if (IsWindowVisible(window) && qd_is_class(window, QD_MENU_CLASS)) {
        (*count)++;
    }
    return TRUE;
}

/* How many menus are open, anyone's. */
static DWORD qd_menus_open(void)
{
    DWORD count = 0;

    EnumWindows((WNDENUMPROC) qd_menu_one, (LPARAM) &count);
    return count;
}

/* Waits, pumping, for at least @p count open menus; answers whether they came. */
static int qd_menus_wait(DWORD count, DWORD ms)
{
    DWORD start = GetTickCount();

    while (qd_menus_open() < count) {
        if (GetTickCount() - start >= ms) {
            return 0;
        }
        qd_pump(20);
    }
    return 1;
}

/* Every open menu let go with Esc, only while the shell or this program is in front. */
static void qd_menus_close(const char *tag)
{
    DWORD guard = 0;

    while (qd_menus_open() > 0 && guard < 12) {
        guard++;
        if (!qd_key(tag, 0, VK_ESCAPE)) {
            return;
        }
    }
}

/* ---- text on lines ---------------------------------------------------------------------- */

/* A long text in up to three lines of three 24-character fields (key0..key8). */
static void qd_long_lines(const char *tag, const char *key, const char *text)
{
    static const char digits[] = "012345678";
    DWORD length = (DWORD) lstrlenA(text);
    DWORD line;
    DWORD field;
    char piece[25];
    char name[8];
    DWORD at;

    for (line = 0; line < 3; line++) {
        if (line != 0 && line * 72 >= length) {
            break;
        }
        probe_start(tag);
        probe_u32("l", line);
        for (field = 0; field < 3; field++) {
            DWORD from = line * 72 + field * 24;

            if (field != 0 && from >= length) {
                break;
            }
            for (at = 0; at < 24 && from + at < length; at++) {
                piece[at] = text[from + at];
                if (piece[at] == '|' || piece[at] == ';' || piece[at] < ' ') {
                    piece[at] = '_';
                }
            }
            piece[at] = '\0';
            qd_copy(name, key, 6);
            name[lstrlenA(name) + 1] = '\0';
            name[lstrlenA(name)] = digits[line * 3 + field];
            probe_str(name, at != 0 ? piece : "-");
        }
        probe_end();
    }
}

static void qd_hex_text(char *text, const BYTE *data, DWORD count)
{
    static const char table[] = "0123456789ABCDEF";
    DWORD index;

    for (index = 0; index < count; index++) {
        text[index * 2] = table[data[index] >> 4];
        text[index * 2 + 1] = table[data[index] & 0xF];
    }
    text[count * 2] = '\0';
}

/* A value's bytes, 36 to a line as three fields of 12. */
static void qd_bytes_lines(const char *tag, const char *at, const BYTE *data, DWORD size)
{
    static const char *const keys[3] = {"h0", "h1", "h2"};
    char text[25];
    DWORD offset;
    DWORD field;

    for (offset = 0; offset < size; offset += 36) {
        probe_start(tag);
        probe_str("at", at);
        probe_u32("o", offset);
        for (field = 0; field < 3 && offset + field * 12 < size; field++) {
            DWORD count = size - (offset + field * 12);

            if (count > 12) {
                count = 12;
            }
            qd_hex_text(text, data + offset + field * 12, count);
            probe_str(keys[field], text);
        }
        probe_end();
    }
}

static DWORD qd_le32(const BYTE *at)
{
    return (DWORD) at[0] | ((DWORD) at[1] << 8) | ((DWORD) at[2] << 16) | ((DWORD) at[3] << 24);
}

/* ---- a key's values saved and put back --------------------------------------------------- */

static DWORD qd_value_names_of(HKEY key)
{
    DWORD count = 0;
    DWORD index;

    for (index = 0; count < QD_VALUES; index++) {
        DWORD name_size = sizeof(qd_value_names[0]);
        DWORD type = 0;

        if (RegEnumValueA(key, index, qd_value_names[count], &name_size, NULL, &type, NULL,
                          NULL) != ERROR_SUCCESS) {
            break;
        }
        count++;
    }
    return count;
}

static void qd_key_save(const char *path)
{
    HKEY key;
    DWORD count;
    DWORD index;

    qd_key_path = path;
    qd_value_count = 0;
    qd_key_existed = RegOpenKeyExA(HKEY_CURRENT_USER, path, 0, KEY_ALL_ACCESS, &key) ==
                     ERROR_SUCCESS;
    if (qd_key_existed) {
        count = qd_value_names_of(key);
        for (index = 0; index < count; index++) {
            QdValue *one = &qd_values[qd_value_count++];

            qd_copy(one->name, qd_value_names[index], sizeof(one->name));
            one->size = sizeof(one->data);
            one->kept = RegQueryValueExA(key, one->name, NULL, &one->type, one->data,
                                         &one->size) == ERROR_SUCCESS;
        }
        RegCloseKey(key);
    }
    probe_start("keysave");
    probe_u32("existed", (DWORD) qd_key_existed);
    probe_u32("n", qd_value_count);
    probe_end();
}

/* The key as qd_key_save found it: values it lacked go, the kept ones are written back. */
static int qd_key_restore(void)
{
    HKEY key;
    DWORD count;
    DWORD index;
    DWORD saved;
    DWORD dropped = 0;
    DWORD written = 0;
    DWORD kept = 0;

    if (qd_key_path == NULL) {
        return 1;
    }
    if (!qd_key_existed) {
        LONG gone = RegDeleteKeyA(HKEY_CURRENT_USER, qd_key_path);

        probe_start("keyrestore");
        probe_u32("existed", 0);
        probe_u32("deleted", (DWORD) (gone == ERROR_SUCCESS));
        probe_u32("restored", 1);
        probe_end();
        qd_key_path = NULL;
        return 1;
    }
    if (RegOpenKeyExA(HKEY_CURRENT_USER, qd_key_path, 0, KEY_ALL_ACCESS, &key) != ERROR_SUCCESS) {
        probe_start("keyrestore");
        probe_str("open", "fail");
        probe_u32("restored", 0);
        probe_end();
        qd_key_path = NULL;
        return 0;
    }
    count = qd_value_names_of(key);
    for (index = 0; index < count; index++) {
        int found = 0;

        for (saved = 0; saved < qd_value_count; saved++) {
            if (lstrcmpiA(qd_values[saved].name, qd_value_names[index]) == 0) {
                found = 1;
            }
        }
        if (!found && RegDeleteValueA(key, qd_value_names[index]) == ERROR_SUCCESS) {
            dropped++;
        }
    }
    for (saved = 0; saved < qd_value_count; saved++) {
        QdValue *one = &qd_values[saved];

        if (one->kept) {
            kept++;
            if (RegSetValueExA(key, one->name, 0, one->type, one->data, one->size) ==
                ERROR_SUCCESS) {
                written++;
            }
        }
    }
    RegCloseKey(key);
    probe_start("keyrestore");
    probe_u32("existed", 1);
    probe_u32("dropped", dropped);
    probe_u32("written", written);
    probe_u32("restored", (DWORD) (written == kept));
    probe_end();
    qd_key_path = NULL;
    return written == kept;
}

/* ---- the entries' common start ------------------------------------------------------------- */

static LRESULT CALLBACK qd_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static void qd_register(void)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = qd_proc;
    wc.hInstance = qd_instance;
    wc.hIcon = LoadIconA(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = QD_CLASS;
    RegisterClassA(&wc);
}

static void qd_bind(void)
{
    qd_shell = LoadLibraryA("SHELL32.DLL");
    qd_self[0] = '\0';
    GetModuleFileNameA(NULL, qd_self, sizeof(qd_self));
    probe_start("bind");
    probe_u32("shell", (DWORD) (qd_shell != NULL));
    probe_end();
}

/*
 * An entry for copy B: "absent" and nothing else without Explorer's tray, "skip"
 * without the copy's marker when it changes state. Answers whether it goes on.
 */
static int qd_explorer_begin(int changes_state)
{
    probe_in_init(qd_id);
    probe_env("start");
    qd_bind();
    if (!qd_tray_bind()) {
        probe_start("tray");
        probe_str("found", "absent");
        probe_end();
        return 0;
    }
    if (changes_state && !qd_exists(QD_MARKER)) {
        probe_start("skip|nocopyb");
        probe_end();
        return 0;
    }
    probe_start("tray");
    probe_str("found", "s");
    probe_u32("page", (DWORD) (qd_page != NULL));
    probe_end();
    qd_bar_lines("start");
    return 1;
}

/* This program's own window, in front, where the shell's menus and lists do not reach. */
static void qd_own_window(void)
{
    qd_register();
    qd_own = CreateWindowExA(0, QD_CLASS, "Q100 desk", WS_OVERLAPPEDWINDOW, 380, 40, 220, 120,
                             NULL, NULL, qd_instance, NULL);
    if (qd_own != NULL) {
        probe_name_window(qd_own, "own");
        ShowWindow(qd_own, SW_SHOWNORMAL);
        SetForegroundWindow(qd_own);
    }
    qd_pump(QD_SETTLE_MS);
}

static void qd_own_gone(void)
{
    if (qd_own != NULL) {
        DestroyWindow(qd_own);
        qd_own = NULL;
    }
    qd_pump(100);
}

/* ---- SHRestricted and the Policies it reads ---------------------------------------------- */

#define QD_POLICIES "Software\\Microsoft\\Windows\\CurrentVersion\\Policies"

/* The 22 masks SHRestricted knows, then 0, two it does not know and every bit at once. */
static const DWORD qd_rest_masks[] = {
    0x1UL,     0x2UL,     0x4UL,      0x8UL,      0x10UL,     0x20UL,     0x40UL,
    0x80UL,    0x100UL,   0x200UL,    0x400UL,    0x800UL,    0x1000UL,   0x2000UL,
    0x4000UL,  0x8000UL,  0x10000UL,  0x20000UL,  0x40000UL,  0x80000UL,  0x100000UL,
    0x400000UL, 0x0UL,    0x200000UL, 0x800000UL, 0xFFFFFFFFUL};

/* A Policies subkey's values: name, type, size and the first four bytes. */
static void qd_policy_values(const char *tag, const char *subkey)
{
    static char path[160];
    static char name[64];
    static BYTE data[64];
    HKEY key;
    DWORD index;
    DWORD count = 0;
    LONG opened;

    lstrcpyA(path, QD_POLICIES "\\");
    lstrcatA(path, subkey);
    opened = RegOpenKeyExA(HKEY_CURRENT_USER, path, 0, KEY_READ, &key);
    if (opened == ERROR_SUCCESS) {
        for (index = 0; index < 32; index++) {
            DWORD name_size = sizeof(name);
            DWORD size = sizeof(data);
            DWORD type = 0;
            LONG got;

            probe_zero(data, sizeof(data));
            got = RegEnumValueA(key, index, name, &name_size, NULL, &type, data, &size);
            if (got == ERROR_NO_MORE_ITEMS) {
                break;
            }
            probe_start("polv");
            probe_str("c", tag);
            probe_short_text("v", got == ERROR_SUCCESS || got == ERROR_MORE_DATA ? name : "?");
            probe_s32("got", got);
            probe_u32("t", type);
            probe_u32("n", size);
            probe_hex("d", qd_le32(data));
            probe_end();
            count++;
        }
        RegCloseKey(key);
    }
    probe_start("pol");
    probe_str("c", tag);
    probe_short_text("k", subkey);
    probe_u32("open", (DWORD) (opened == ERROR_SUCCESS));
    probe_u32("n", count);
    probe_end();
}

/*
 * SHELL32 #100 for every mask, each answer on its line, beside the values it
 * reads; Safe Mode reads every restriction 0, so the boot's kind comes first.
 */
static void qd_rest_lines(const char *tag)
{
    QdRestricted restricted =
        qd_shell != NULL ? (QdRestricted) GetProcAddress(qd_shell, (LPCSTR) 100) : NULL;
    DWORD index;
    DWORD on = 0;

    probe_start("restf");
    probe_str("c", tag);
    probe_u32("fn", (DWORD) (restricted != NULL));
    probe_u32("clean", (DWORD) GetSystemMetrics(SM_CLEANBOOT));
    probe_end();
    for (index = 0; restricted != NULL && index < sizeof(qd_rest_masks) / sizeof(DWORD);
         index++) {
        DWORD answer;

        SetLastError(0x9595);
        answer = restricted(qd_rest_masks[index]);
        probe_start("rest");
        probe_str("c", tag);
        probe_hex("m", qd_rest_masks[index]);
        probe_hex("r", answer);
        qd_error("err", GetLastError());
        probe_end();
        if (answer != 0 && index < 22) {
            on |= qd_rest_masks[index];
        }
    }
    probe_start("restn");
    probe_str("c", tag);
    probe_hex("on", on);
    probe_end();
    qd_policy_values(tag, "Explorer");
    qd_policy_values(tag, "WinOldApp");
}

/* Explorer's Tips "Show" (Welcome runs when it is absent or not 0) and the run lists' sizes. */
static void qd_start_keys_line(const char *tag)
{
    static const char *const lists[4] = {"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                                          "Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce",
                                          "Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                                          "Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce"};
    static const char *const keys[4] = {"hr", "hro", "ur", "uro"};
    BYTE data[8];
    DWORD size = sizeof(data);
    DWORD type = 0;
    LONG got = -1;
    HKEY key;
    DWORD index;

    probe_zero(data, sizeof(data));
    if (RegOpenKeyExA(HKEY_CURRENT_USER,
                      "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Tips", 0, KEY_READ,
                      &key) == ERROR_SUCCESS) {
        got = RegQueryValueExA(key, "Show", NULL, &type, data, &size);
        RegCloseKey(key);
    }
    probe_start("tips");
    probe_str("c", tag);
    probe_s32("got", got);
    probe_u32("t", type);
    probe_u32("n", got == ERROR_SUCCESS ? size : 0);
    probe_hex("d", qd_le32(data));
    probe_end();
    probe_start("runk");
    probe_str("c", tag);
    for (index = 0; index < 4; index++) {
        DWORD values = 0;

        if (RegOpenKeyExA(index < 2 ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER, lists[index], 0,
                          KEY_READ, &key) == ERROR_SUCCESS) {
            char name[64];
            DWORD name_size = sizeof(name);

            while (RegEnumValueA(key, values, name, &name_size, NULL, NULL, NULL, NULL) ==
                       ERROR_SUCCESS &&
                   values < 64) {
                values++;
                name_size = sizeof(name);
            }
            RegCloseKey(key);
            probe_u32(keys[index], values);
        } else {
            probe_str(keys[index], "-");
        }
    }
    probe_end();
}

/* ---- StuckRects ------------------------------------------------------------------------- */

#define QD_STUCK_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StuckRects"

/* StuckRects' Settings: its bytes, then its fields as run 11 read them (SP2:28-33). */
static void qd_stuck_lines(const char *when)
{
    static BYTE data[128];
    HKEY key;
    DWORD size = sizeof(data);
    DWORD type = 0;
    LONG got;
    RECT rect;

    if (RegOpenKeyExA(HKEY_CURRENT_USER, QD_STUCK_KEY, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        probe_start("stuck");
        probe_str("at", when);
        probe_u32("key", 0);
        probe_end();
        return;
    }
    got = RegQueryValueExA(key, "Settings", NULL, &type, data, &size);
    RegCloseKey(key);
    probe_start("stuck");
    probe_str("at", when);
    probe_u32("key", 1);
    probe_s32("got", got);
    probe_u32("t", type);
    probe_u32("n", got == ERROR_SUCCESS ? size : 0);
    probe_end();
    if (got != ERROR_SUCCESS) {
        return;
    }
    qd_bytes_lines("stuckx", when, data, size < sizeof(data) ? size : sizeof(data));
    if (size >= 0x38) {
        rect.left = (LONG) qd_le32(data + 0x20);
        rect.top = (LONG) qd_le32(data + 0x24);
        rect.right = (LONG) qd_le32(data + 0x28);
        rect.bottom = (LONG) qd_le32(data + 0x2C);
        probe_start("stuckf");
        probe_str("at", when);
        probe_u32("sz", qd_le32(data));
        probe_point("scr", (long) qd_le32(data + 4), (long) qd_le32(data + 8));
        probe_u32("hide", qd_le32(data + 0x1C));
        probe_u32("edge", qd_le32(data + 0x30));
        probe_hex("fl", qd_le32(data + 0x34));
        probe_end();
        probe_start("stuckr");
        probe_str("at", when);
        probe_rect("r", &rect);
        probe_end();
    }
}

/* ---- processes ------------------------------------------------------------------------- */

static QdSnapshot qd_snapshot;
static QdProcessWalk qd_first;
static QdProcessWalk qd_next;

static void qd_toolhelp_bind(void)
{
    HMODULE kernel = GetModuleHandleA("KERNEL32.DLL");

    qd_snapshot =
        kernel != NULL ? (QdSnapshot) GetProcAddress(kernel, "CreateToolhelp32Snapshot") : NULL;
    qd_first = kernel != NULL ? (QdProcessWalk) GetProcAddress(kernel, "Process32First") : NULL;
    qd_next = kernel != NULL ? (QdProcessWalk) GetProcAddress(kernel, "Process32Next") : NULL;
}

/*
 * A process snapshot, walked: how many processes, where Explorer and each copy
 * of this program come, as letters in the walk's order: M this process, the
 * letter of a pid in @p pids (1, 2), O another copy. Answers 0 when there is no
 * Toolhelp.
 */
static int qd_procs_line(const char *tag, const DWORD *pids, DWORD pid_count)
{
    static QdProcessEntry entry;
    char order[12];
    DWORD used = 0;
    DWORD count = 0;
    long explorer = -1;
    HANDLE snapshot;
    BOOL more;

    if (qd_snapshot == NULL || qd_first == NULL || qd_next == NULL) {
        probe_start("procs");
        probe_str("c", tag);
        probe_str("th", "none");
        probe_end();
        return 0;
    }
    snapshot = qd_snapshot(QD_TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE || snapshot == NULL) {
        probe_start("procs");
        probe_str("c", tag);
        probe_str("th", "fail");
        probe_end();
        return 0;
    }
    probe_zero(&entry, sizeof(entry));
    entry.dwSize = sizeof(entry);
    for (more = qd_first(snapshot, &entry); more; more = qd_next(snapshot, &entry)) {
        const char *file = qd_file_part(entry.szExeFile);

        if (lstrcmpiA(file, "EXPLORER.EXE") == 0 && explorer < 0) {
            explorer = (long) count;
        }
        if (lstrcmpiA(file, QD_PROGRAM ".EXE") == 0 && used + 1 < sizeof(order)) {
            char letter = 'O';
            DWORD index;

            if (entry.th32ProcessID == GetCurrentProcessId()) {
                letter = 'M';
            }
            for (index = 0; index < pid_count; index++) {
                if (entry.th32ProcessID == pids[index]) {
                    letter = (char) ('1' + index);
                }
            }
            order[used++] = letter;
        }
        count++;
        entry.dwSize = sizeof(entry);
    }
    order[used] = '\0';
    CloseHandle(snapshot);
    probe_start("procs");
    probe_str("c", tag);
    probe_u32("n", count);
    probe_s32("exp", explorer);
    probe_str("ord", used != 0 ? order : "-");
    probe_end();
    return 1;
}

/* ---- shortcuts ------------------------------------------------------------------------- */

static const QdGuid qd_clsid_link = {0x00021401UL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const QdGuid qd_iid_link = {0x000214EEUL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const QdGuid qd_iid_file = {0x0000010BUL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

static QdCoCreate qd_co_create;
static QdCoUninitialize qd_co_uninitialize;
static WORD qd_wide[MAX_PATH];
static char qd_path[MAX_PATH];

static void qd_widen(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0' && index + 1 < MAX_PATH; index++) {
        qd_wide[index] = (WORD) (BYTE) text[index];
    }
    qd_wide[index] = 0;
}

/* OLE32 taken by name and initialized; answers whether shortcuts can be made. */
static int qd_ole_begin(void)
{
    HMODULE ole = LoadLibraryA("OLE32.DLL");
    QdCoInitialize co_initialize =
        ole != NULL ? (QdCoInitialize) GetProcAddress(ole, "CoInitialize") : NULL;

    qd_co_uninitialize =
        ole != NULL ? (QdCoUninitialize) GetProcAddress(ole, "CoUninitialize") : NULL;
    qd_co_create = ole != NULL ? (QdCoCreate) GetProcAddress(ole, "CoCreateInstance") : NULL;
    probe_start("ole");
    probe_u32("lib", (DWORD) (ole != NULL));
    probe_u32("init", (DWORD) (co_initialize != NULL));
    probe_u32("create", (DWORD) (qd_co_create != NULL));
    probe_end();
    if (co_initialize != NULL) {
        co_initialize(NULL);
    }
    return qd_co_create != NULL;
}

static void qd_ole_end(void)
{
    if (qd_co_uninitialize != NULL) {
        qd_co_uninitialize();
    }
}

/* One shortcut at @p where, made as Windows 95 makes them: IShellLinkA, IPersistFile::Save. */
static LONG qd_link_make(const char *where, const char *target, const char *arguments,
                         const char *directory, int show)
{
    LPVOID link = NULL;
    LPVOID persist = NULL;
    LONG saved = -1;
    LPVOID *methods;
    LPVOID *file_methods;

    if (qd_co_create == NULL) {
        return -2;
    }
    if (qd_co_create(&qd_clsid_link, NULL, 1, &qd_iid_link, &link) != 0 || link == NULL) {
        return -3;
    }
    methods = *(LPVOID **) link;
    ((QdMethodText) methods[20])(link, target);
    if (arguments != NULL) {
        ((QdMethodText) methods[11])(link, arguments);
    }
    if (directory != NULL) {
        ((QdMethodText) methods[9])(link, directory);
    }
    if (show != 0) {
        ((QdMethodInt) methods[15])(link, show);
    }
    if (((QdMethodQuery) methods[0])(link, &qd_iid_file, &persist) == 0 && persist != NULL) {
        file_methods = *(LPVOID **) persist;
        qd_widen(where);
        saved = ((QdMethodSave) file_methods[6])(persist, qd_wide, TRUE);
        ((QdMethodRelease) file_methods[2])(persist);
    }
    ((QdMethodRelease) methods[2])(link);
    return saved;
}

/* A shortcut read back through IShellLinkA: its target, arguments, folder and show command. */
static void qd_link_read(const char *tag, const char *where)
{
    static char target[MAX_PATH];
    static char arguments[MAX_PATH];
    static char directory[MAX_PATH];
    static WIN32_FIND_DATAA find;
    LPVOID link = NULL;
    LPVOID persist = NULL;
    LONG loaded = -1;
    int show = -1;
    LPVOID *methods;
    LPVOID *file_methods;
    HANDLE file;
    DWORD size = 0xFFFFFFFFUL;

    target[0] = '\0';
    arguments[0] = '\0';
    directory[0] = '\0';
    file = CreateFileA(where, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        size = GetFileSize(file, NULL);
        CloseHandle(file);
    }
    if (qd_co_create != NULL && qd_co_create(&qd_clsid_link, NULL, 1, &qd_iid_link, &link) == 0 &&
        link != NULL) {
        methods = *(LPVOID **) link;
        if (((QdMethodQuery) methods[0])(link, &qd_iid_file, &persist) == 0 && persist != NULL) {
            file_methods = *(LPVOID **) persist;
            qd_widen(where);
            loaded = ((QdMethodLoad) file_methods[5])(persist, qd_wide, 0);
            ((QdMethodRelease) file_methods[2])(persist);
        }
        if (loaded == 0) {
            ((QdMethodGetPath) methods[3])(link, target, MAX_PATH, &find, 0);
            ((QdMethodGetText) methods[10])(link, arguments, MAX_PATH);
            ((QdMethodGetText) methods[8])(link, directory, MAX_PATH);
            ((QdMethodGetInt) methods[14])(link, &show);
        }
        ((QdMethodRelease) methods[2])(link);
    }
    probe_start("lnkr");
    probe_str("f", tag);
    probe_hex("hr", (DWORD) loaded);
    probe_s32("show", (long) show);
    probe_s32("size", (long) size);
    probe_end();
    qd_long_lines("lnkp", "p", target[0] != '\0' ? target : "-");
    qd_long_lines("lnka", "a", arguments[0] != '\0' ? arguments : "-");
    qd_long_lines("lnkd", "d", directory[0] != '\0' ? directory : "-");
}

static QdChangeNotify qd_change_notify(void)
{
    return qd_shell != NULL ? (QdChangeNotify) GetProcAddress(qd_shell, "SHChangeNotify") : NULL;
}

/* ---- Q100BANP: SHRestricted under Program Manager --------------------------------------- */

static void qd_banner_pm(void)
{
    probe_env("start");
    qd_bind();
    qd_tray_bind();
    probe_start("tray");
    probe_str("found", qd_tray != NULL ? "s" : "absent");
    probe_end();
    qd_case("rest");
    qd_rest_lines("pm");
    qd_start_keys_line("pm");
    qd_stuck_lines("pm");
}

/* ---- Q100STUP: the StartUp shortcuts ----------------------------------------------------- */

#define QD_FOLDERS_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Shell Folders"
#define QD_PEER_DIR "C:\\W95T\\RESULTS\\STARTUP"
#define QD_LINK_A "\\Q100 peer A.lnk"
#define QD_LINK_B "\\Q100 peer B.lnk"

static char qd_folder[MAX_PATH];

/* StartUp as Shell Folders names it, else where Windows 95 keeps it. */
static int qd_startup_folder(void)
{
    HKEY key;
    DWORD type = 0;
    DWORD size = sizeof(qd_folder);
    int from_key = 0;

    qd_folder[0] = '\0';
    if (RegOpenKeyExA(HKEY_CURRENT_USER, QD_FOLDERS_KEY, 0, KEY_READ, &key) == ERROR_SUCCESS) {
        from_key = RegQueryValueExA(key, "Startup", NULL, &type, (BYTE *) qd_folder, &size) ==
                       ERROR_SUCCESS &&
                   type == REG_SZ && qd_folder[0] != '\0';
        RegCloseKey(key);
    }
    if (!from_key) {
        qd_copy(qd_folder, "C:\\WINDOWS\\Start Menu\\Programs\\StartUp", sizeof(qd_folder));
    }
    return from_key;
}

static void qd_link_path(const char *name)
{
    qd_copy(qd_path, qd_folder, sizeof(qd_path) - 24);
    lstrcatA(qd_path, name);
}

/* A folder's entries in the order FindFirstFileA gives them, eight at most. */
static void qd_folder_list(const char *tag, const char *folder)
{
    static WIN32_FIND_DATAA found;
    HANDLE search;
    DWORD count = 0;

    qd_copy(qd_path, folder, sizeof(qd_path) - 8);
    lstrcatA(qd_path, "\\*.*");
    search = FindFirstFileA(qd_path, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (found.cFileName[0] != '.') {
                if (count < 8) {
                    probe_start("sfi");
                    probe_str("c", tag);
                    probe_u32("i", count);
                    probe_short_text("n", found.cFileName);
                    probe_u32("size", found.nFileSizeLow);
                    probe_end();
                }
                count++;
            }
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    probe_start("sfn");
    probe_str("c", tag);
    probe_u32("n", count);
    probe_end();
}

/*
 * How a snapshot orders two children made one after the other, each waiting for
 * an event: the peers' "ord" letters mean their start order only if the walk
 * keeps the order processes were made in.
 */
static void qd_snapshot_calibrate(void)
{
    PROCESS_INFORMATION first;
    PROCESS_INFORMATION second;
    HANDLE go = CreateEventA(NULL, TRUE, FALSE, QD_GO_EVENT);
    DWORD pids[2];
    int made_first;
    int made_second = 0;

    qd_case("cal");
    probe_zero(&first, sizeof(first));
    probe_zero(&second, sizeof(second));
    made_first = probe_spawn_self(QD_KID_WAIT, &first);
    if (made_first) {
        Sleep(300);
        made_second = probe_spawn_self(QD_KID_WAIT, &second);
    }
    Sleep(300);
    pids[0] = made_first ? first.dwProcessId : 0;
    pids[1] = made_second ? second.dwProcessId : 0;
    probe_start("cal");
    probe_u32("k1", (DWORD) made_first);
    probe_u32("k2", (DWORD) made_second);
    probe_end();
    qd_procs_line("cal", pids, 2);
    if (go != NULL) {
        SetEvent(go);
    }
    if (made_first) {
        WaitForSingleObject(first.hProcess, QD_KID_WAIT_MS);
        CloseHandle(first.hThread);
        CloseHandle(first.hProcess);
    }
    if (made_second) {
        WaitForSingleObject(second.hProcess, QD_KID_WAIT_MS);
        CloseHandle(second.hThread);
        CloseHandle(second.hProcess);
    }
    if (go != NULL) {
        CloseHandle(go);
    }
}

static void qd_startup(void)
{
    int from_key;
    LONG made;

    probe_in_init(qd_id);
    probe_env("start");
    qd_bind();
    qd_toolhelp_bind();
    if (!qd_exists(QD_MARKER)) {
        probe_start("skip|nocopyb");
        probe_end();
        return;
    }
    qd_case("links");
    from_key = qd_startup_folder();
    probe_start("sf");
    probe_str("src", from_key ? "reg" : "default");
    probe_u32("there", (DWORD) qd_exists(qd_folder));
    probe_end();
    qd_long_lines("sfp", "p", qd_folder);
    if (!qd_exists(qd_folder)) {
        CreateDirectoryA(qd_folder, NULL);
    }
    qd_folder_list("pre", qd_folder);
    CreateDirectoryA("C:\\W95T\\RESULTS", NULL);
    CreateDirectoryA(QD_PEER_DIR, NULL);
    DeleteFileA(QD_PEER_DIR "\\Q100PERA.TXT");
    DeleteFileA(QD_PEER_DIR "\\Q100PERB.TXT");
    qd_ole_begin();
    /* B's first: the folder's order then disagrees with the names'. */
    qd_link_path(QD_LINK_B);
    made = qd_link_make(qd_path, qd_self, "/peer B", NULL, SW_SHOWMINNOACTIVE);
    probe_start("lnk");
    probe_str("f", "B");
    probe_hex("hr", (DWORD) made);
    probe_end();
    qd_link_read("B", qd_path);
    qd_link_path(QD_LINK_A);
    made = qd_link_make(qd_path, qd_self, "/peer A one  two", QD_PEER_DIR, 0);
    probe_start("lnk");
    probe_str("f", "A");
    probe_hex("hr", (DWORD) made);
    probe_end();
    qd_link_read("A", qd_path);
    qd_ole_end();
    qd_folder_list("made", qd_folder);
    qd_snapshot_calibrate();
}

/*
 * A child for the calibration: it waits for the parent's word, at most five
 * seconds. CreateEventA opens the parent's event by its name.
 */
static void qd_kid_wait(void)
{
    HANDLE go = CreateEventA(NULL, TRUE, FALSE, QD_GO_EVENT);

    if (go != NULL) {
        WaitForSingleObject(go, QD_KID_WAIT_MS);
        CloseHandle(go);
    } else {
        Sleep(2000);
    }
    ExitProcess(QD_CODE | 0x01);
}

/* ---- the StartUp peers ------------------------------------------------------------------ */

static void qd_handle_field(const char *key, HANDLE handle)
{
    if (handle == NULL) {
        probe_str(key, "null");
    } else if (handle == INVALID_HANDLE_VALUE) {
        probe_str(key, "inv");
    } else {
        probe_str(key, "set");
    }
}

typedef struct QdSeen
{
    const char *what;
    DWORD there;
    DWORD shown;
} QdSeen;

static QdChange qd_band_changes[QD_CHANGES];
static DWORD qd_band_count;
static QdChange qd_area_changes[QD_CHANGES];
static DWORD qd_area_count;
static QdChange qd_tabs_changes[QD_CHANGES];
static DWORD qd_tabs_count;
static DWORD qd_front_at[QD_FG_CHANGES];
static char qd_front_class[QD_FG_CHANGES][25];
static char qd_front_whose[QD_FG_CHANGES];
static DWORD qd_front_count;

static void qd_change_note(QdChange *changes, DWORD *count, DWORD t, DWORD value,
                           const RECT *rect)
{
    if (*count >= QD_CHANGES) {
        return;
    }
    changes[*count].t = t;
    changes[*count].value = value;
    if (rect != NULL) {
        changes[*count].rect = *rect;
    } else {
        SetRect(&changes[*count].rect, 0, 0, 0, 0);
    }
    (*count)++;
}

static void qd_changes_print(const char *tag, const QdChange *changes, DWORD count, int rects)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        probe_start(tag);
        probe_u32("i", index);
        probe_u32("t", changes[index].t - 1);
        if (rects) {
            probe_rect("r", &changes[index].rect);
        } else {
            probe_hex("v", changes[index].value);
        }
        probe_end();
    }
    probe_start("chn");
    probe_str("c", tag);
    probe_u32("n", count);
    probe_end();
}

/* What the peer sees at once: the tray, the band's style, the work area, the tab control. */
static void qd_peer_look(DWORD started)
{
    HWND tray = FindWindowA(QD_TRAY_CLASS, NULL);
    HWND band = qd_kid(tray, "MSTaskSwWClass");
    HWND tabs = qd_kid(tray, "SysTabControl32");
    DWORD style = qd_style_of(band);
    DWORD t = GetTickCount() - started;
    RECT work;
    RECT tabs_rect;

    SetRect(&work, -1, -1, -1, -1);
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
    qd_rect_of(tabs, &tabs_rect);
    probe_start("look");
    probe_u32("t", t);
    probe_u32("tr", (DWORD) (tray != NULL));
    probe_u32("bd", (DWORD) (band != NULL));
    probe_hex("bst", style);
    probe_rect("wa", &work);
    probe_end();
    probe_start("lookt");
    probe_rect("tabs", &tabs_rect);
    probe_u32("clip", (DWORD) ((style & WS_CLIPCHILDREN) != 0));
    probe_end();
}

/*
 * The 30 s watch: when the tray, Progman and the band appear and show, and each
 * change of the band's style, the work area, the tab control's place (it grows
 * from nothing with the first button) and the foreground. Nothing here sends a
 * message, so the peer never waits on Explorer and never counts as idle.
 */
static void qd_peer_watch(DWORD started, QdSeen *seen)
{
    HWND last_front = (HWND) 1;
    DWORD last_style = 0xFFFFFFFFUL;
    RECT last_work;
    RECT last_tabs;
    DWORD index;

    SetRect(&last_work, -2, -2, -2, -2);
    SetRect(&last_tabs, -2, -2, -2, -2);
    while (GetTickCount() - started < QD_PEER_WATCH_MS) {
        HWND tray = FindWindowA(QD_TRAY_CLASS, NULL);
        HWND manager = FindWindowA("Progman", NULL);
        HWND band = qd_kid(tray, "MSTaskSwWClass");
        HWND tabs = qd_kid(tray, "SysTabControl32");
        HWND front = GetForegroundWindow();
        DWORD now = GetTickCount() - started + 1;
        DWORD style = qd_style_of(band);
        HWND watched[3];
        RECT work;
        RECT tabs_rect;

        if (tray != NULL && qd_tray_pid == 0) {
            qd_tray_pid = qd_pid_of(tray);
        }
        watched[0] = tray;
        watched[1] = manager;
        watched[2] = band;
        for (index = 0; index < 3; index++) {
            if (watched[index] != NULL && seen[index].there == 0) {
                seen[index].there = now;
            }
            if (watched[index] != NULL && IsWindowVisible(watched[index]) &&
                seen[index].shown == 0) {
                seen[index].shown = now;
            }
        }
        if (band != NULL && style != last_style) {
            qd_change_note(qd_band_changes, &qd_band_count, now, style, NULL);
            last_style = style;
        }
        SetRect(&work, -1, -1, -1, -1);
        SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
        if (!EqualRect(&work, &last_work)) {
            qd_change_note(qd_area_changes, &qd_area_count, now, 0, &work);
            last_work = work;
        }
        qd_rect_of(tabs, &tabs_rect);
        if (!EqualRect(&tabs_rect, &last_tabs)) {
            qd_change_note(qd_tabs_changes, &qd_tabs_count, now, 0, &tabs_rect);
            last_tabs = tabs_rect;
        }
        if (front != last_front && qd_front_count < QD_FG_CHANGES) {
            qd_front_at[qd_front_count] = now;
            qd_class_of(front, qd_front_class[qd_front_count], 25);
            if (front == NULL) {
                qd_copy(qd_front_class[qd_front_count], "null", 25);
            }
            qd_front_whose[qd_front_count] = qd_whose(front);
            qd_front_count++;
            last_front = front;
        }
        Sleep(QD_PEER_POLL_MS);
    }
}

static void qd_peer_watch_print(const QdSeen *seen)
{
    DWORD index;

    for (index = 0; index < 3; index++) {
        probe_start("seen");
        probe_str("w", seen[index].what);
        probe_s32("there", (long) seen[index].there - 1);
        probe_s32("shown", (long) seen[index].shown - 1);
        probe_end();
    }
    qd_changes_print("bst", qd_band_changes, qd_band_count, 0);
    qd_changes_print("bwa", qd_area_changes, qd_area_count, 1);
    qd_changes_print("btb", qd_tabs_changes, qd_tabs_count, 1);
    for (index = 0; index < qd_front_count; index++) {
        char whose[2];

        whose[0] = qd_front_whose[index];
        whose[1] = '\0';
        probe_start("fgc");
        probe_u32("i", index);
        probe_u32("t", qd_front_at[index] - 1);
        probe_short_text("fg", qd_front_class[index]);
        probe_str("p", whose);
        probe_end();
    }
}

/* The one that ends second, or alone, deletes both shortcuts. */
static void qd_peer_last(char which)
{
    HANDLE done_mine = CreateEventA(NULL, TRUE, FALSE, which == 'B' ? "Q100PDONEB" : "Q100PDONEA");
    HANDLE done_other =
        CreateEventA(NULL, TRUE, FALSE, which == 'B' ? "Q100PDONEA" : "Q100PDONEB");
    const char *how = "-";
    int last = 0;
    DWORD error;
    BOOL gone;

    if (done_mine != NULL) {
        SetEvent(done_mine);
    }
    if (done_other != NULL && WaitForSingleObject(done_other, 0) == WAIT_OBJECT_0) {
        last = 1;
        how = "after";
    } else {
        HANDLE other;

        SetLastError(0);
        other = CreateEventA(NULL, TRUE, FALSE, which == 'B' ? "Q100PLIVEA" : "Q100PLIVEB");
        error = GetLastError();
        if (other != NULL) {
            CloseHandle(other);
        }
        if (error != ERROR_ALREADY_EXISTS) {
            last = 1;
            how = "alone";
        }
    }
    probe_start("last");
    probe_u32("r", (DWORD) last);
    probe_str("how", how);
    probe_end();
    if (!last) {
        return;
    }
    qd_startup_folder();
    qd_link_path(QD_LINK_A);
    SetLastError(0x9595);
    gone = DeleteFileA(qd_path);
    error = GetLastError();
    probe_start("del");
    probe_str("f", "A");
    probe_u32("ok", (DWORD) (gone != 0));
    qd_error("err", gone ? 0x9595UL : error);
    probe_end();
    qd_link_path(QD_LINK_B);
    SetLastError(0x9595);
    gone = DeleteFileA(qd_path);
    error = GetLastError();
    probe_start("del");
    probe_str("f", "B");
    probe_u32("ok", (DWORD) (gone != 0));
    qd_error("err", gone ? 0x9595UL : error);
    probe_end();
}

/*
 * A StartUp peer (A or B): it writes into its own file, makes no window, and
 * reads first what decides "Click here to begin" (the band's style, the work
 * area the tray set, SHRestricted), then watches the shell for 30 s.
 */
static void qd_peer(void)
{
    static char path[64];
    static char directory[MAX_PATH];
    DWORD started = GetTickCount();
    HANDLE rank = CreateMutexA(NULL, FALSE, QD_RANK_MUTEX);
    DWORD rank_error = GetLastError();
    HANDLE out_before = GetStdHandle(STD_OUTPUT_HANDLE);
    const char *rest = probe_has_argument("/peer B") ? "B" : "A";
    char which = rest[0];
    QdSeen seen[3];
    STARTUPINFOA startup;
    HANDLE file;
    HANDLE alive;

    lstrcpyA(path, QD_PEER_DIR "\\Q100PERA.TXT");
    path[lstrlenA(path) - 5] = which;
    CreateDirectoryA("C:\\W95T\\RESULTS", NULL);
    CreateDirectoryA(QD_PEER_DIR, NULL);
    file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        ExitProcess(QD_CODE | 0xE5);
    }
    /* A StartUp program has no output handle: the file is made the one. */
    SetStdHandle(STD_OUTPUT_HANDLE, file);
    qd_id = which == 'B' ? "Q100PERB" : "Q100PERA";
    probe_begin(qd_id);
    alive = CreateEventA(NULL, TRUE, FALSE, which == 'B' ? "Q100PLIVEB" : "Q100PLIVEA");
    probe_start("tick");
    probe_u32("t", started);
    probe_u32("rank", rank != NULL && rank_error == ERROR_ALREADY_EXISTS ? 2UL : 1UL);
    probe_end();
    qd_peer_look(started);
    qd_toolhelp_bind();
    qd_procs_line("start", NULL, 0);
    probe_env("start");
    qd_long_lines("cmd", "c", GetCommandLineA());
    directory[0] = '\0';
    GetCurrentDirectoryA(sizeof(directory), directory);
    qd_long_lines("dir", "d", directory);
    probe_zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    GetStartupInfoA(&startup);
    probe_start("si");
    probe_hex("fl", startup.dwFlags);
    probe_u32("sw", startup.wShowWindow);
    qd_handle_field("in", startup.hStdInput);
    qd_handle_field("out", startup.hStdOutput);
    qd_handle_field("so", out_before);
    probe_end();
    qd_shell = LoadLibraryA("SHELL32.DLL");
    qd_rest_lines("peer");
    qd_start_keys_line("peer");
    qd_stuck_lines("start");

    seen[0].what = "tray";
    seen[1].what = "pm";
    seen[2].what = "band";
    seen[0].there = seen[1].there = seen[2].there = 0;
    seen[0].shown = seen[1].shown = seen[2].shown = 0;
    qd_peer_watch(started, seen);
    qd_peer_watch_print(seen);
    qd_tray_bind();
    {
        int answered = 0;
        DWORD buttons = qd_send(qd_kid(qd_tray, "SysTabControl32"), QD_TCM_GETITEMCOUNT, 0, 0,
                                &answered);

        probe_start("tabs");
        probe_s32("n", answered ? (long) buttons : -1L);
        probe_end();
    }
    qd_bar_lines("late");
    qd_work_line("peer", "late");
    qd_stuck_lines("late");
    qd_procs_line("late", NULL, 0);
    probe_env("late");
    qd_peer_last(which);
    if (alive != NULL) {
        CloseHandle(alive);
    }
    probe_start("end");
    probe_u32("t", GetTickCount());
    probe_end();
    if (rank != NULL) {
        CloseHandle(rank);
    }
    probe_finish();
}

/* ---- Q100STUK: StuckRects at the next boot -------------------------------------------- */

static void qd_stuck_read(void)
{
    QdAppBar app_bar;
    QdAppBarData data;
    UINT state = 0;
    UINT got = 0;

    if (!qd_explorer_begin(0)) {
        return;
    }
    qd_case("stuck");
    qd_stuck_lines("boot3");
    app_bar = qd_shell != NULL ? (QdAppBar) GetProcAddress(qd_shell, "SHAppBarMessage") : NULL;
    probe_zero(&data, sizeof(data));
    data.cbSize = sizeof(data);
    if (app_bar != NULL) {
        state = app_bar(ABM_GETSTATE, &data);
        probe_zero(&data, sizeof(data));
        data.cbSize = sizeof(data);
        got = app_bar(ABM_GETTASKBARPOS, &data);
    }
    probe_start("abm");
    probe_u32("fn", (DWORD) (app_bar != NULL));
    probe_u32("st", state);
    probe_u32("ok", got);
    probe_rect("rc", &data.rc);
    probe_u32("edge", data.uEdge);
    probe_end();
    qd_work_line("stuck", "boot3");
    qd_case("rest");
    qd_rest_lines("e3");
    qd_start_keys_line("e3");
}

/* ---- Q100WORK: SPI_SETWORKAREA from a smaller area ------------------------------------- */

typedef struct QdAreaCase
{
    const char *tag;
    int from_small;
    int null_area;
    RECT area;
} QdAreaCase;

/* Each starts from Explorer's area, or from a smaller one set first, and is put back. */
static const QdAreaCase qd_area_cases[] = {
    {"null", 0, 1, {0, 0, 0, 0}},
    {"out", 0, 0, {-10, -10, 700, 500}},
    {"right", 0, 0, {0, 0, 700, 452}},
    {"left", 0, 0, {-20, 0, 640, 452}},
    {"empty", 0, 0, {10, 10, 10, 10}},
    {"inv", 0, 0, {100, 100, 50, 50}},
    {"small", 0, 0, {0, 0, 600, 400}},
    {"snull", 1, 1, {0, 0, 0, 0}},
    {"sout", 1, 0, {-10, -10, 700, 500}},
    {"sempty", 1, 0, {10, 10, 10, 10}},
};

static const RECT qd_small_area = {0, 0, 600, 400};

static int qd_area_set(const RECT *area, DWORD *error)
{
    BOOL ok;

    SetLastError(0x9595);
    ok = SystemParametersInfoA(SPI_SETWORKAREA, 0, (PVOID) area, 0);
    *error = GetLastError();
    return ok != 0;
}

static void qd_area_get(RECT *area)
{
    SetRect(area, -1, -1, -1, -1);
    SystemParametersInfoA(SPI_GETWORKAREA, 0, area, 0);
}

static int qd_area_case(const QdAreaCase *one, const RECT *found)
{
    RECT got;
    RECT back;
    RECT before;
    DWORD error = 0;
    DWORD back_error = 0;
    int ok;
    int back_ok;

    qd_case(one->tag);
    if (one->from_small) {
        qd_area_set(&qd_small_area, &error);
    }
    qd_area_get(&before);
    ok = qd_area_set(one->null_area ? NULL : &one->area, &error);
    qd_area_get(&got);
    back_ok = qd_area_set(found, &back_error);
    qd_area_get(&back);
    probe_start("wa");
    probe_str("c", one->tag);
    probe_rect("pre", &before);
    probe_u32("ok", (DWORD) ok);
    qd_error("err", error);
    probe_rect("got", &got);
    probe_end();
    probe_start("wb");
    probe_str("c", one->tag);
    probe_u32("ok", (DWORD) back_ok);
    probe_rect("back", &back);
    probe_end();
    return EqualRect(&back, found);
}

/* A child that sets the smaller area and ends at once, so that its end can be seen to matter. */
static void qd_kid_area(void)
{
    SystemParametersInfoA(SPI_SETWORKAREA, 0, (PVOID) &qd_small_area, 0);
    ExitProcess(QD_CODE | 0x02);
}

static void qd_work_area(void)
{
    PROCESS_INFORMATION kid;
    RECT found;
    RECT got;
    DWORD index;
    DWORD error = 0;
    int all_back = 1;
    int made;
    int ended = 0;

    if (!qd_explorer_begin(1)) {
        return;
    }
    qd_area_get(&found);
    probe_start("found");
    probe_rect("wa", &found);
    probe_end();
    for (index = 0; index < sizeof(qd_area_cases) / sizeof(qd_area_cases[0]); index++) {
        if (!qd_area_case(&qd_area_cases[index], &found)) {
            all_back = 0;
        }
    }
    if (!qd_late("kid")) {
        qd_case("kid");
        probe_zero(&kid, sizeof(kid));
        made = probe_spawn_self(QD_KID_AREA, &kid);
        if (made) {
            ended = WaitForSingleObject(kid.hProcess, QD_KID_WAIT_MS) == WAIT_OBJECT_0;
            CloseHandle(kid.hThread);
            CloseHandle(kid.hProcess);
        }
        qd_pump(200);
        qd_area_get(&got);
        probe_start("wk2");
        probe_u32("made", (DWORD) made);
        probe_u32("ended", (DWORD) ended);
        probe_rect("got", &got);
        probe_end();
        qd_area_set(&found, &error);
    }
    qd_area_get(&got);
    probe_start("restore");
    probe_rect("wa", &got);
    probe_u32("cases", (DWORD) all_back);
    probe_u32("restored", (DWORD) EqualRect(&got, &found));
    probe_end();
}

/* ---- Q100NARW: cascades below W = 44 --------------------------------------------------- */

#define QD_NARROW_ROOT "C:\\WINDOWS\\Start Menu\\Programs\\Q100 narrow"

/*
 * Two chains under the root, each folder holding the next and the last empty;
 * in MS Sans Serif 8 'o' is 6 pixels, 'x' 5 and 'i' 2 (SHOTSS6's widef), so the
 * names are 41, 38, 35 ("(Empty)"'s own width), 30 and 23, 18, 12, 6. Names
 * sort with chain A first in the root's cascade.
 */
static const char *const qd_narrow[2][4] = {{"oooooox", "ooooooi", "ooooox", "ooooo"},
                                            {"xooo", "ooo", "oo", "o"}};

static void qd_narrow_path(DWORD chain, DWORD depth, char *path)
{
    DWORD level;

    lstrcpyA(path, QD_NARROW_ROOT);
    for (level = 0; level <= depth; level++) {
        lstrcatA(path, "\\");
        lstrcatA(path, qd_narrow[chain][level]);
    }
}

/* A text's width in the menus' font, as Explorer draws its rows. */
static DWORD qd_menu_width(const char *text)
{
    static QdMetrics metrics;
    HFONT made;
    HGDIOBJ old;
    HDC dc;
    SIZE size;

    size.cx = 0;
    probe_zero(&metrics, sizeof(metrics));
    metrics.cbSize = sizeof(metrics);
    if (!SystemParametersInfoA(QD_SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0)) {
        return 0;
    }
    made = CreateFontIndirectA(&metrics.lfMenuFont);
    if (made == NULL) {
        return 0;
    }
    dc = GetDC(NULL);
    old = SelectObject(dc, made);
    GetTextExtentPoint32A(dc, text, lstrlenA(text), &size);
    SelectObject(dc, old);
    ReleaseDC(NULL, dc);
    DeleteObject(made);
    return (DWORD) size.cx;
}

/* The chains made, parents first, each folder told of, or (make 0) removed, children first. */
static int qd_narrow_tree(int make)
{
    QdChangeNotify notify = qd_change_notify();
    char path[MAX_PATH];
    DWORD chain;
    DWORD depth;
    DWORD done = 0;
    int left;

    if (make) {
        /* A folder left by an earlier try counts as made: what matters is that it is there. */
        CreateDirectoryA(QD_NARROW_ROOT, NULL);
        if (qd_exists(QD_NARROW_ROOT)) {
            done++;
        }
        if (notify != NULL) {
            notify(QD_SHCNE_MKDIR, QD_SHCNF_PATH, QD_NARROW_ROOT, NULL);
        }
        for (chain = 0; chain < 2; chain++) {
            for (depth = 0; depth < 4; depth++) {
                qd_narrow_path(chain, depth, path);
                CreateDirectoryA(path, NULL);
                if (qd_exists(path)) {
                    done++;
                }
                if (notify != NULL) {
                    notify(QD_SHCNE_MKDIR, QD_SHCNF_PATH, path, NULL);
                }
                probe_start("narf");
                probe_u32("ch", chain);
                probe_u32("d", depth);
                probe_u32("w", qd_menu_width(qd_narrow[chain][depth]));
                probe_short_text("tx", qd_narrow[chain][depth]);
                probe_end();
            }
        }
        probe_start("nar");
        probe_u32("done", done);
        probe_u32("notify", (DWORD) (notify != NULL));
        probe_u32("empty_w", qd_menu_width("(Empty)"));
        probe_u32("root_w", qd_menu_width("Q100 narrow"));
        probe_end();
        return done == 9;
    }
    for (chain = 0; chain < 2; chain++) {
        for (depth = 4; depth > 0; depth--) {
            qd_narrow_path(chain, depth - 1, path);
            if (RemoveDirectoryA(path)) {
                done++;
                if (notify != NULL) {
                    notify(QD_SHCNE_RMDIR, QD_SHCNF_PATH, path, NULL);
                }
            }
        }
    }
    if (RemoveDirectoryA(QD_NARROW_ROOT)) {
        done++;
        if (notify != NULL) {
            notify(QD_SHCNE_RMDIR, QD_SHCNF_PATH, QD_NARROW_ROOT, NULL);
        }
    }
    left = qd_exists(QD_NARROW_ROOT);
    probe_start("narx");
    probe_u32("done", done);
    probe_u32("restored", (DWORD) !left);
    probe_end();
    return !left;
}

/* The open menus and a picture, the menus' items with their states (probe_shot2's lists). */
static void qd_menu_shot(const char *name, const char *what)
{
    probe_start("state");
    probe_str("f", name);
    probe_str("what", what);
    probe_u32("open", qd_menus_open());
    probe_end();
    probe_shot2(name, qd_tray_pid, 0, PROBE_SHOT_TOPS | PROBE_SHOT_MENUS);
}

/* One chain's levels opened by Right, waiting for each; answers how many came. */
static DWORD qd_rights(const char *tag, DWORD levels, DWORD first_count)
{
    DWORD index;

    for (index = 0; index < levels; index++) {
        if (!qd_key(tag, 0, VK_RIGHT)) {
            return index;
        }
        if (!qd_menus_wait(first_count + index + 1, QD_MENU_MS)) {
            probe_start("menumiss");
            probe_str("c", tag);
            probe_u32("level", index);
            probe_u32("open", qd_menus_open());
            probe_end();
            return index;
        }
    }
    return levels;
}

static void qd_narrow_menus(void)
{
    int made;

    if (!qd_explorer_begin(1)) {
        return;
    }
    qd_own_window();
    qd_case("make");
    made = qd_narrow_tree(1);
    qd_pump(3000);
    if (made && !qd_late("chain_a")) {
        qd_case("chain_a");
        SetForegroundWindow(qd_own);
        qd_pump(300);
        if (qd_key("a", VK_CONTROL, VK_ESCAPE) && qd_menus_wait(1, QD_MENU_MS) &&
            qd_key("a", 0, 'P') && qd_menus_wait(2, QD_MENU_MS) && qd_key("a", 0, 'Q') &&
            qd_menus_wait(3, QD_MENU_MS)) {
            qd_rights("a", 4, 3);
            qd_pump(500);
            qd_menu_shot("DK07", "narrow_a");
            if (!qd_late("chain_b")) {
                qd_case("chain_b");
                qd_key("b", 0, VK_LEFT);
                qd_key("b", 0, VK_LEFT);
                qd_key("b", 0, VK_LEFT);
                qd_key("b", 0, VK_LEFT);
                qd_key("b", 0, VK_DOWN);
                qd_rights("b", 4, 3);
                qd_pump(500);
                qd_menu_shot("DK08", "narrow_b");
            }
        } else {
            probe_start("menumiss");
            probe_str("c", "start");
            probe_u32("open", qd_menus_open());
            probe_end();
        }
        qd_menus_close("close");
        qd_pump(300);
    }
    qd_case("tidy");
    probe_start("menus");
    probe_u32("open", qd_menus_open());
    probe_end();
    /* The shell can still hold a folder it read a moment ago: a second try after a pause. */
    if (!qd_narrow_tree(0)) {
        qd_pump(1500);
        qd_narrow_tree(0);
    }
    qd_own_gone();
}

/* ---- Q100RCNT: Documents past 15 -------------------------------------------------------- */

#define QD_RECENT_DOCS "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\RecentDocs"
#define QD_RECENT_SCRATCH "C:\\W95T\\Q100RCNT"

static char qd_recent_dir[MAX_PATH];
static char qd_recent_kept[QD_RECENT_KEPT][64];
static DWORD qd_recent_kept_count;
static int qd_recent_over;

/* Recent's file names as found, so that only what this entry adds is deleted. */
static void qd_recent_save(void)
{
    static WIN32_FIND_DATAA found;
    char pattern[MAX_PATH];
    HANDLE search;

    qd_recent_dir[0] = '\0';
    GetWindowsDirectoryA(qd_recent_dir, MAX_PATH - 16);
    lstrcatA(qd_recent_dir, "\\Recent");
    lstrcpyA(pattern, qd_recent_dir);
    lstrcatA(pattern, "\\*.*");
    qd_recent_kept_count = 0;
    qd_recent_over = 0;
    search = FindFirstFileA(pattern, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                continue;
            }
            if (qd_recent_kept_count < QD_RECENT_KEPT && lstrlenA(found.cFileName) < 64) {
                lstrcpyA(qd_recent_kept[qd_recent_kept_count], found.cFileName);
                qd_recent_kept_count++;
            } else {
                qd_recent_over = 1;
            }
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    probe_start("reckeep");
    probe_u32("files", qd_recent_kept_count);
    probe_u32("over", (DWORD) qd_recent_over);
    probe_end();
}

static int qd_recent_known(const char *name)
{
    DWORD index;

    for (index = 0; index < qd_recent_kept_count; index++) {
        if (lstrcmpiA(qd_recent_kept[index], name) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Recent's files now: how many, how many this entry added. */
static void qd_recent_line(const char *when)
{
    static WIN32_FIND_DATAA found;
    char pattern[MAX_PATH];
    HANDLE search;
    DWORD count = 0;
    DWORD added = 0;

    lstrcpyA(pattern, qd_recent_dir);
    lstrcatA(pattern, "\\*.*");
    search = FindFirstFileA(pattern, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                continue;
            }
            count++;
            if (!qd_recent_known(found.cFileName)) {
                added++;
            }
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    probe_start("recentl");
    probe_str("when", when);
    probe_u32("n", count);
    probe_u32("new", added);
    probe_end();
}

/* Document number @p number's scratch file and its shortcut in Recent, by name. */
static void qd_recent_names(DWORD number, char *document, char *link)
{
    char digits[3];

    digits[0] = (char) ('0' + number / 10 % 10);
    digits[1] = (char) ('0' + number % 10);
    digits[2] = '\0';
    lstrcpyA(document, QD_RECENT_SCRATCH "\\R");
    lstrcatA(document, digits);
    lstrcatA(document, ".TXT");
    lstrcpyA(link, qd_recent_dir);
    lstrcatA(link, "\\R");
    lstrcatA(link, digits);
    lstrcatA(link, " doc.lnk");
}

/* Shortcuts @p from to @p to (inclusive) in Recent, each to a scratch file, each told of. */
static DWORD qd_recent_add(DWORD from, DWORD to)
{
    QdChangeNotify notify = qd_change_notify();
    char document[MAX_PATH];
    char link[MAX_PATH];
    DWORD number;
    DWORD made = 0;

    for (number = from; number <= to; number++) {
        HANDLE file;

        qd_recent_names(number, document, link);
        file = CreateFileA(document, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                           NULL);
        if (file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
        }
        if (qd_link_make(link, document, NULL, NULL, 0) == 0) {
            made++;
        }
        if (notify != NULL) {
            notify(QD_SHCNE_CREATE, QD_SHCNF_PATH, link, NULL);
        }
    }
    if (notify != NULL) {
        notify(QD_SHCNE_UPDATEDIR, QD_SHCNF_PATH | QD_SHCNF_FLUSH, qd_recent_dir, NULL);
    }
    probe_start("recentn");
    probe_u32("from", from);
    probe_u32("to", to);
    probe_u32("made", made);
    probe_u32("notify", (DWORD) (notify != NULL));
    probe_end();
    return made;
}

/* Every shortcut and scratch file this entry made gone, then Recent as found. */
static int qd_recent_back(void)
{
    static WIN32_FIND_DATAA found;
    QdChangeNotify notify = qd_change_notify();
    char document[MAX_PATH];
    char link[MAX_PATH];
    char pattern[MAX_PATH];
    HANDLE search;
    DWORD number;
    DWORD gone = 0;
    DWORD left = 0;

    for (number = 1; number <= QD_RECENT_LINKS; number++) {
        qd_recent_names(number, document, link);
        if (DeleteFileA(link)) {
            gone++;
            if (notify != NULL) {
                notify(QD_SHCNE_DELETE, QD_SHCNF_PATH, link, NULL);
            }
        }
        DeleteFileA(document);
    }
    RemoveDirectoryA(QD_RECENT_SCRATCH);
    if (notify != NULL) {
        notify(QD_SHCNE_UPDATEDIR, QD_SHCNF_PATH | QD_SHCNF_FLUSH, qd_recent_dir, NULL);
    }
    lstrcpyA(pattern, qd_recent_dir);
    lstrcatA(pattern, "\\*.*");
    search = FindFirstFileA(pattern, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 &&
                !qd_recent_known(found.cFileName)) {
                left++;
            }
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    probe_start("recback");
    probe_u32("gone", gone);
    probe_u32("left", left);
    probe_u32("scratch", (DWORD) qd_exists(QD_RECENT_SCRATCH));
    probe_end();
    return left == 0 && !qd_recent_over;
}

/* Start, then Documents by its letter; answers whether the cascade came. */
static int qd_documents_open(const char *tag)
{
    SetForegroundWindow(qd_own);
    qd_pump(300);
    if (!qd_key(tag, VK_CONTROL, VK_ESCAPE) || !qd_menus_wait(1, QD_MENU_MS) ||
        !qd_key(tag, 0, 'D') || !qd_menus_wait(2, QD_MENU_MS)) {
        probe_start("menumiss");
        probe_str("c", tag);
        probe_u32("open", qd_menus_open());
        probe_end();
        return 0;
    }
    qd_pump(700);
    return 1;
}

/* The Documents cascade's own count of rows, through MN_GETHMENU (probe_menu_handle). */
static void qd_documents_rows(const char *tag)
{
    HMENU menu = probe_menu_handle(1);
    RECT first;
    RECT last;
    int count = menu != NULL ? GetMenuItemCount(menu) : -1;

    SetRect(&first, 0, 0, 0, 0);
    SetRect(&last, 0, 0, 0, 0);
    if (count > 0) {
        probe_menu_item_rect(1, 0, &first);
        probe_menu_item_rect(1, (DWORD) (count - 1), &last);
    }
    probe_start("docs");
    probe_str("c", tag);
    probe_s32("n", (long) count);
    probe_rect("i0", &first);
    probe_rect("il", &last);
    probe_end();
}

static void qd_recent_menu(void)
{
    int back;
    int restored;

    if (!qd_explorer_begin(1)) {
        return;
    }
    qd_own_window();
    qd_recent_save();
    qd_key_save(QD_RECENT_DOCS);
    qd_ole_begin();
    CreateDirectoryA(QD_RECENT_SCRATCH, NULL);
    qd_case("r20");
    qd_recent_add(1, 20);
    qd_pump(2000);
    qd_recent_line("r20");
    if (qd_documents_open("r20")) {
        qd_documents_rows("r20");
        qd_menu_shot("DK09", "documents_20");
    }
    qd_menus_close("r20");
    qd_pump(300);
    if (!qd_late("r25")) {
        qd_case("r25");
        qd_recent_add(21, QD_RECENT_LINKS);
        qd_pump(2000);
        qd_recent_line("r25");
        if (qd_documents_open("r25")) {
            qd_documents_rows("r25");
            qd_menu_shot("DK10", "documents_25");
        }
        qd_menus_close("r25");
        qd_pump(300);
    }
    qd_ole_end();
    qd_case("back");
    back = qd_recent_back();
    restored = qd_key_restore();
    qd_recent_line("end");
    probe_start("restore");
    probe_u32("restored", (DWORD) (back && restored));
    probe_end();
    qd_own_gone();
}

/* ---- Q100LOGO: the Start button's picture ----------------------------------------------- */

#define QD_LOGO_SIDE 16
#define QD_COLORS 8

typedef struct QdTally
{
    DWORD color[QD_COLORS];
    DWORD count[QD_COLORS];
    DWORD used;
    DWORD other;
    DWORD total;
} QdTally;

static void qd_tally_zero(QdTally *tally)
{
    probe_zero(tally, sizeof(*tally));
}

static void qd_tally_add(QdTally *tally, DWORD color)
{
    DWORD index;

    tally->total++;
    for (index = 0; index < tally->used; index++) {
        if (tally->color[index] == color) {
            tally->count[index]++;
            return;
        }
    }
    if (tally->used < QD_COLORS) {
        tally->color[tally->used] = color;
        tally->count[tally->used] = 1;
        tally->used++;
        return;
    }
    tally->other++;
}

static DWORD qd_tally_of(const QdTally *tally, DWORD color)
{
    DWORD index;

    for (index = 0; index < tally->used; index++) {
        if (tally->color[index] == color) {
            return tally->count[index];
        }
    }
    return 0;
}

/* A tally's blues and each colour seen, as RRGGBB=count, four to a line. */
static void qd_tally_lines(const char *tag, const QdTally *tally)
{
    static const char table[] = "0123456789ABCDEF";
    char key[8];
    DWORD index;

    probe_start("tal");
    probe_str("c", tag);
    probe_u32("n", tally->total);
    probe_u32("bf", qd_tally_of(tally, 0x0000BFUL));
    probe_u32("ff", qd_tally_of(tally, 0x0000FFUL));
    probe_u32("80", qd_tally_of(tally, 0x000080UL));
    probe_u32("more", tally->other);
    probe_end();
    for (index = 0; index < tally->used; index++) {
        DWORD color = tally->color[index];
        DWORD digit;

        if (index % 4 == 0) {
            probe_start("talc");
            probe_str("c", tag);
        }
        for (digit = 0; digit < 6; digit++) {
            key[digit] = table[(color >> (20 - 4 * digit)) & 0xF];
        }
        key[6] = '\0';
        probe_u32(key, tally->count[index]);
        if (index % 4 == 3 || index + 1 == tally->used) {
            probe_end();
        }
    }
}

/* A 24-bit DIB section of @p width x @p height, its rows top-down; NULL when none. */
static HBITMAP qd_section(long width, long height, BYTE **bits)
{
    BITMAPINFO info;
    void *memory = NULL;
    HBITMAP section;

    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    section = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &memory, NULL, 0);
    *bits = (BYTE *) memory;
    return section;
}

/* A section's pixels (rows top-down, 24-bit) tallied over a rectangle. */
static void qd_tally_bits(QdTally *tally, const BYTE *bits, long width, const RECT *rect)
{
    DWORD stride = ((DWORD) width * 3 + 3) & ~3UL;
    long x;
    long y;

    for (y = rect->top; y < rect->bottom; y++) {
        for (x = rect->left; x < rect->right; x++) {
            const BYTE *pixel = bits + (DWORD) y * stride + (DWORD) x * 3;

            qd_tally_add(tally, ((DWORD) pixel[2] << 16) | ((DWORD) pixel[1] << 8) | pixel[0]);
        }
    }
}

/* Another process's bitmap read through GetDIBits at 24 bits; answers whether it could be. */
static int qd_bitmap_tally(const char *tag, HBITMAP bitmap, QdTally *tally, DWORD *crc)
{
    static BYTE rows[4 * 1024];
    BITMAP shape;
    BITMAPINFO info;
    HDC screen;
    int got_object;
    int lines = 0;
    RECT rect;

    probe_zero(&shape, sizeof(shape));
    got_object = bitmap != NULL && GetObjectA(bitmap, sizeof(shape), &shape) != 0;
    probe_start("bmp");
    probe_str("c", tag);
    probe_u32("obj", (DWORD) got_object);
    probe_s32("w", shape.bmWidth);
    probe_s32("h", shape.bmHeight);
    probe_u32("bpp", (DWORD) shape.bmBitsPixel);
    probe_u32("pl", (DWORD) shape.bmPlanes);
    probe_end();
    if (!got_object || shape.bmWidth <= 0 || shape.bmHeight <= 0 ||
        (((DWORD) shape.bmWidth * 3 + 3) & ~3UL) * (DWORD) shape.bmHeight > sizeof(rows)) {
        return 0;
    }
    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = shape.bmWidth;
    info.bmiHeader.biHeight = -shape.bmHeight;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    screen = GetDC(NULL);
    lines = GetDIBits(screen, bitmap, 0, (UINT) shape.bmHeight, rows, &info, DIB_RGB_COLORS);
    ReleaseDC(NULL, screen);
    probe_start("bmpd");
    probe_str("c", tag);
    probe_s32("lines", (long) lines);
    probe_end();
    if (lines <= 0) {
        return 0;
    }
    SetRect(&rect, 0, 0, shape.bmWidth, shape.bmHeight);
    qd_tally_bits(tally, rows, shape.bmWidth, &rect);
    *crc = probe_crc32(0, rows, (((DWORD) shape.bmWidth * 3 + 3) & ~3UL) * (DWORD) lines);
    return 1;
}

/*
 * A 16x16 4-bit icon image (BITMAPINFOHEADER, table, colour rows, mask rows)
 * whose table is not the VGA one: the indices the logo draws with (4, 9-12)
 * hold colours of their own, so a drawing tells whether the table is kept,
 * replaced by the VGA colour of each index, or matched to the nearest.
 */
static BYTE qd_icon_image[40 + 64 + 128 + 64];

static void qd_put32(BYTE *at, DWORD value)
{
    at[0] = (BYTE) value;
    at[1] = (BYTE) (value >> 8);
    at[2] = (BYTE) (value >> 16);
    at[3] = (BYTE) (value >> 24);
}

static void qd_icon_build(void)
{
    static const DWORD table[16] = {0x000000UL, 0x800000UL, 0x008000UL, 0x808000UL,
                                    0x0000BFUL, 0x800080UL, 0x008080UL, 0xC0C0C0UL,
                                    0x808080UL, 0x00FF00UL, 0xFF00FFUL, 0x00FFFFUL,
                                    0xFF8000UL, 0xFF00FFUL, 0x00FFFFUL, 0xFFFFFFUL};
    BYTE *at = qd_icon_image;
    DWORD index;
    DWORD row;

    probe_zero(qd_icon_image, sizeof(qd_icon_image));
    qd_put32(at, 40);
    qd_put32(at + 4, QD_LOGO_SIDE);
    qd_put32(at + 8, QD_LOGO_SIDE * 2);
    at[12] = 1;
    at[14] = 4;
    for (index = 0; index < 16; index++) {
        BYTE *quad = qd_icon_image + 40 + index * 4;

        quad[0] = (BYTE) table[index];
        quad[1] = (BYTE) (table[index] >> 8);
        quad[2] = (BYTE) (table[index] >> 16);
    }
    /* Colour rows, bottom-up, 8 bytes each: four bands of indices 4, 9, 10 and 12. */
    for (row = 0; row < QD_LOGO_SIDE; row++) {
        BYTE value = row < 4 ? 0x44 : row < 8 ? 0x99 : row < 12 ? 0xAA : 0xCC;

        for (index = 0; index < 8; index++) {
            qd_icon_image[40 + 64 + row * 8 + index] = value;
        }
    }
    /* The mask rows stay 0: every pixel is the colour's. */
}

static void qd_logo(void)
{
    QdDrawCaption draw_caption;
    QdIconFromResource from_resource;
    HMODULE user = GetModuleHandleA("USER32.DLL");
    HWND start;
    HBITMAP picture;
    HBITMAP section;
    HGDIOBJ old;
    HICON logo;
    HICON own_icon;
    ICONINFO icon_info;
    QdTally tally;
    BYTE *bits = NULL;
    HDC memory;
    HDC screen;
    RECT rect;
    RECT whole;
    DWORD crc_button = 0;
    DWORD crc_own = 0;
    int answered = 0;
    long x;
    long y;

    if (!qd_explorer_begin(0)) {
        return;
    }
    qd_own_window();
    draw_caption = user != NULL ? (QdDrawCaption) GetProcAddress(user, "DrawCaptionTempA") : NULL;
    from_resource =
        user != NULL ? (QdIconFromResource) GetProcAddress(user, "CreateIconFromResourceEx") : NULL;

    qd_case("button");
    start = qd_kid(qd_tray, "Button");
    picture = (HBITMAP) qd_send(start, BM_GETIMAGE, IMAGE_BITMAP, 0, &answered);
    qd_rect_of(start, &rect);
    probe_start("start");
    probe_u32("found", (DWORD) (start != NULL));
    probe_hex("st", qd_style_of(start));
    probe_rect("rc", &rect);
    probe_u32("ans", (DWORD) answered);
    probe_set("bm", picture);
    probe_end();
    qd_tally_zero(&tally);
    if (qd_bitmap_tally("button", picture, &tally, &crc_button)) {
        qd_tally_lines("button", &tally);
    }

    qd_case("screen");
    qd_tally_zero(&tally);
    screen = GetDC(NULL);
    for (y = rect.top; y < rect.bottom; y++) {
        for (x = rect.left; x < rect.right; x++) {
            COLORREF color = GetPixel(screen, (int) x, (int) y);

            qd_tally_add(&tally, ((DWORD) GetRValue(color) << 16) |
                                     ((DWORD) GetGValue(color) << 8) | GetBValue(color));
        }
    }
    ReleaseDC(NULL, screen);
    qd_tally_lines("screen", &tally);
    probe_px_screen("startpx", rect.left + 4, rect.top + 3, 20, 18);

    qd_case("icon105");
    logo = (HICON) LoadImageA(NULL, MAKEINTRESOURCE(QD_LOGO_ICON), IMAGE_ICON, QD_LOGO_SIDE,
                              QD_LOGO_SIDE, 0);
    probe_zero(&icon_info, sizeof(icon_info));
    probe_start("logo");
    probe_set("ic", logo);
    probe_u32("info", (DWORD) (logo != NULL && GetIconInfo(logo, &icon_info)));
    probe_end();
    if (icon_info.hbmColor != NULL) {
        qd_tally_zero(&tally);
        if (qd_bitmap_tally("iconbm", icon_info.hbmColor, &tally, &crc_own)) {
            qd_tally_lines("iconbm", &tally);
        }
        DeleteObject(icon_info.hbmColor);
    }
    if (icon_info.hbmMask != NULL) {
        DeleteObject(icon_info.hbmMask);
    }
    section = qd_section(QD_LOGO_SIDE, QD_LOGO_SIDE, &bits);
    memory = CreateCompatibleDC(NULL);
    if (logo != NULL && section != NULL && memory != NULL) {
        old = SelectObject(memory, section);
        SetRect(&whole, 0, 0, QD_LOGO_SIDE, QD_LOGO_SIDE);
        FillRect(memory, &whole, (HBRUSH) GetStockObject(WHITE_BRUSH));
        DrawIconEx(memory, 0, 0, logo, QD_LOGO_SIDE, QD_LOGO_SIDE, 0, NULL, DI_NORMAL);
        GdiFlush();
        qd_tally_zero(&tally);
        qd_tally_bits(&tally, bits, QD_LOGO_SIDE, &whole);
        qd_tally_lines("drawn", &tally);
        SelectObject(memory, old);
    }

    qd_case("caption");
    if (draw_caption != NULL && logo != NULL && memory != NULL) {
        static QdMetrics metrics;
        HFONT font = NULL;
        HGDIOBJ old_font = NULL;
        HBITMAP made;
        HDC screen_dc = GetDC(NULL);
        RECT caption;
        DWORD crc_made = 0;
        BOOL drawn;

        /* The caption font made bold. */
        probe_zero(&metrics, sizeof(metrics));
        metrics.cbSize = sizeof(metrics);
        if (SystemParametersInfoA(QD_SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0)) {
            metrics.lfCaptionFont.lfWeight = FW_BOLD;
            font = CreateFontIndirectA(&metrics.lfCaptionFont);
        }
        made = CreateCompatibleBitmap(screen_dc, 64, 20);
        ReleaseDC(NULL, screen_dc);
        if (made != NULL) {
            old = SelectObject(memory, made);
            if (font != NULL) {
                old_font = SelectObject(memory, font);
            }
            SetRect(&caption, 0, 0, 64, 20);
            drawn = draw_caption(qd_own, memory, &caption, font, logo, "Start", QD_START_CAPTION);
            if (old_font != NULL) {
                SelectObject(memory, old_font);
            }
            SelectObject(memory, old);
            probe_start("cap");
            probe_u32("fn", 1);
            probe_u32("r", (DWORD) drawn);
            probe_end();
            qd_tally_zero(&tally);
            if (qd_bitmap_tally("cap", made, &tally, &crc_made)) {
                qd_tally_lines("cap", &tally);
            }
            DeleteObject(made);
        }
        if (font != NULL) {
            DeleteObject(font);
        }
    } else {
        probe_start("cap");
        probe_u32("fn", (DWORD) (draw_caption != NULL));
        probe_end();
    }

    qd_case("table");
    qd_icon_build();
    own_icon = from_resource != NULL
                   ? from_resource(qd_icon_image, sizeof(qd_icon_image), TRUE, 0x00030000UL,
                                   QD_LOGO_SIDE, QD_LOGO_SIDE, 0)
                   : NULL;
    probe_start("own");
    probe_u32("fn", (DWORD) (from_resource != NULL));
    probe_set("ic", own_icon);
    probe_end();
    if (own_icon != NULL && section != NULL && memory != NULL) {
        old = SelectObject(memory, section);
        SetRect(&whole, 0, 0, QD_LOGO_SIDE, QD_LOGO_SIDE);
        FillRect(memory, &whole, (HBRUSH) GetStockObject(WHITE_BRUSH));
        DrawIconEx(memory, 0, 0, own_icon, QD_LOGO_SIDE, QD_LOGO_SIDE, 0, NULL, DI_NORMAL);
        GdiFlush();
        SelectObject(memory, old);
        for (y = 0; y < 4; y++) {
            RECT band;

            /* Rows are top-down in the section: index 12's band is the top one. */
            SetRect(&band, 0, y * 4, QD_LOGO_SIDE, y * 4 + 4);
            qd_tally_zero(&tally);
            qd_tally_bits(&tally, bits, QD_LOGO_SIDE, &band);
            qd_tally_lines(y == 0 ? "i12" : y == 1 ? "i10" : y == 2 ? "i9" : "i4", &tally);
        }
        DestroyIcon(own_icon);
    }
    if (memory != NULL) {
        DeleteDC(memory);
    }
    if (section != NULL) {
        DeleteObject(section);
    }
    if (logo != NULL) {
        DestroyIcon(logo);
    }
    probe_start("crcs");
    probe_hex("button", crc_button);
    probe_hex("icon", crc_own);
    probe_end();
    qd_own_gone();
}

/* ---- the children and the entry ------------------------------------------------------------ */

static void qd_child(void)
{
    if (probe_has_argument(QD_KID_WAIT)) {
        qd_kid_wait();
    }
    if (probe_has_argument(QD_KID_AREA)) {
        qd_kid_area();
    }
    ExitProcess(QD_CODE | 0xE0);
}

/* No mode word is a substring of another, so the order they are asked in does not matter. */
static const QdMode qd_modes[] = {
    {"/banpm", "Q100BANP", qd_banner_pm},
    {"/startlinks", "Q100STUP", qd_startup},
    {"/stuckread", "Q100STUK", qd_stuck_read},
    {"/workarea", "Q100WORK", qd_work_area},
    {"/narrow", "Q100NARW", qd_narrow_menus},
    {"/recent20", "Q100RCNT", qd_recent_menu},
    {"/logo", "Q100LOGO", qd_logo},
};

static void qd_finish(void)
{
    if (qd_menus_open() > 0 && qd_keys_allowed()) {
        qd_menus_close("finish");
    }
    probe_env("end");
    probe_finish();
}

void w95t_entry(void)
{
    char depth[8];
    DWORD index;

    probe_no_fault_box();
    qd_instance = GetModuleHandleA(NULL);
    if (probe_has_argument("/k-")) {
        qd_child();
    }
    if (probe_has_argument("/peer")) {
        qd_peer();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(QD_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(QD_CODE | 0xEE);
    }
    SetEnvironmentVariableA(QD_DEPTH, "1");
    for (index = 0; index < sizeof(qd_modes) / sizeof(qd_modes[0]); index++) {
        if (probe_has_argument(qd_modes[index].word)) {
            qd_id = qd_modes[index].id;
            qd_started = GetTickCount();
            probe_begin(qd_id);
            qd_modes[index].run();
            qd_finish();
        }
    }
    ExitProcess(QD_CODE | 0xEF);
}
