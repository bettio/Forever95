/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * SHELL32 #61 RunFileDlg, imported by its ordinal as TASKMAN imports it: the
 * Run box laid out as Windows 95's (Q80RISK run), OK enabled only once its
 * command box holds something, Cancel answering 0 with the last error 0, a
 * command run and kept in RunMRU, the kept command offered by the next box,
 * the flags that hide Browse..., the label and that command, and the same
 * command run again keeping the letter it had, and a command that cannot start
 * told so as Q92RUN measured it: the Run box hidden while a box captioned with
 * the file and owned by the owner says so, then the Run box again with the
 * command in it, a cancel leaving error 2 and nothing kept. A timer of the
 * owner's looks at each box and ends it, as Q80RISK's did. The command run is
 * this program again, which tells it so through an event and ends. It reports
 * what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    long x;
    long y;
} POINT;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                  int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) int __stdcall ResetEvent(void *hEvent);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) long __stdcall RegOpenKeyA(void *hKey, const char *lpSubKey,
                                                void **phkResult);
__declspec(dllimport) long __stdcall RegQueryValueExA(void *hKey, const char *lpValueName,
                                                     unsigned long *lpReserved,
                                                     unsigned long *lpType, unsigned char *lpData,
                                                     unsigned long *lpcbData);
__declspec(dllimport) long __stdcall RegCloseKey(void *hKey);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall IsWindowEnabled(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) void *__stdcall GetFocus(void);
__declspec(dllimport) int __stdcall GetDlgCtrlID(void *hWnd);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall SetWindowTextA(void *hWnd, const char *lpString);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
/* By ordinal: shell32_run_box.def numbers it and gives it no name, as Windows 95 does. */
__declspec(dllimport) unsigned long __stdcall RunFileDlg(void *hwndOwner, void *hIcon,
                                                        const char *lpszDir,
                                                        const char *lpszTitle,
                                                        const char *lpszDesc,
                                                        unsigned int uFlags);

#define WM_COMMAND 0x0111U
#define WM_CLOSE 0x0010U
#define WM_CHAR 0x0102U
#define DM_GETDEFID 0x0400U
#define CB_GETCOUNT 0x0146U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define GW_OWNER 4U
#define IDOK 1
#define IDCANCEL 2
#define COLOR_WINDOW 5
#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define SENTINEL 0x5A5AUL
#define LOOK_MS 400U
#define CHILD_WAIT_MS 5000UL
#define CHILD_END_MS 200UL
#define RFF_NOBROWSE 0x0001U
#define RFF_NODEFAULT 0x0002U
#define RFF_NOLABEL 0x0008U

#define ID_ICON 12297
#define ID_TEXT 12289
#define ID_LABEL 12305
#define ID_COMMAND 12298
#define ID_BROWSE 12288
#define ID_COMMAND_EDIT 1001
#define ID_MESSAGE_TEXT 0xFFFF

#define TITLE "Run Application"
#define DEFAULT_TITLE "Run"
#define COMMAND "APP.EXE child"
#define CHILD_EVENT "F95_RUN_BOX_CHILD"
#define MISSING "C:\\NOWHERE\\NOSUCH.EXE"
#define NOT_FOUND                                                                                  \
    "There is no file '" MISSING "'. Check how its name and its folder are spelt. If they are " \
    "right, a library it needs may be missing."
#define MRU_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\RunMRU"

static void *owner;
static const char *sought;
static int looked;
static int shaped;
static int enabled;
static int offered;
static int flagged;
static int told;
static int returned;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static long __stdcall plain_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int equal(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static int text_of(void *control, const char *want)
{
    char text[200];

    text[0] = 'x';
    text[1] = '\0';
    GetWindowTextA(control, text, sizeof(text));
    return equal(text, want);
}

static int command_text(void *box, const char *want)
{
    return text_of(GetDlgItem(box, ID_COMMAND), want);
}

/*
 * The box a command that cannot start brings up, found by its caption, the
 * file: owned by the Run box's owner, saying so, while the Run box is hidden
 * (92R:21-33).
 */
static int told_right(void *message_box)
{
    void *run_box = FindWindowA("#32770", TITLE);

    return GetWindow(message_box, GW_OWNER) == owner &&
           text_of(GetDlgItem(message_box, ID_MESSAGE_TEXT), NOT_FOUND) && run_box != 0 &&
           !IsWindowVisible(run_box);
}

/* At @p x, @p y, 347x163, with Windows 95's styles (80R:10, 54). */
static int placed(void *box, long x, long y)
{
    RECT rect;

    GetWindowRect(box, &rect);
    return rect.left == x && rect.top == y && rect.right - rect.left == 347 &&
           rect.bottom - rect.top == 163 &&
           (unsigned long) GetWindowLongA(box, GWL_STYLE) == 0x94C821C4UL &&
           (unsigned long) GetWindowLongA(box, GWL_EXSTYLE) == 0x00010501UL;
}

/*
 * At the owner's client's corner, its controls there, OK disabled and the
 * default, the focus in the command box's edit, the icon's control named
 * by its number as Windows 95 names it (80R:10-27).
 */
static int shaped_right(void *box)
{
    POINT corner = {0, 0};
    void *focus = GetFocus();
    char icon_title[8];

    ClientToScreen(owner, &corner);
    icon_title[0] = '\0';
    GetWindowTextA(GetDlgItem(box, ID_ICON), icon_title, sizeof(icon_title));
    return placed(box, corner.x, corner.y) && GetDlgItem(box, ID_TEXT) != 0 &&
           IsWindowVisible(GetDlgItem(box, ID_LABEL)) && GetDlgItem(box, IDCANCEL) != 0 &&
           IsWindowVisible(GetDlgItem(box, ID_BROWSE)) && !IsWindowEnabled(GetDlgItem(box, IDOK)) &&
           command_text(box, "") && focus != 0 && GetDlgCtrlID(focus) == ID_COMMAND_EDIT &&
           (unsigned long) SendMessageA(box, DM_GETDEFID, 0, 0) == 0x534B0001UL &&
           icon_title[0] == '\xFF' && icon_title[1] == '\xA0' && icon_title[2] == '\0';
}

/*
 * Each box is looked at once. The first is cancelled after a character
 * typed has enabled OK; the second is given the command and run; the third
 * offers the command kept; the fourth, with no owner, title or command, is
 * at the screen's corner without Browse... or the label; the fifth runs the
 * command again; the sixth is given a file that is nowhere, whose box is
 * looked at seventh and closed, and the Run box shown again is cancelled.
 */
static void __stdcall look(void *hwnd, unsigned int message, unsigned int id, unsigned long time)
{
    void *box = FindWindowA("#32770", sought);

    (void) hwnd;
    (void) message;
    (void) time;
    if (box == 0) {
        return;
    }
    KillTimer(owner, id);
    looked++;
    if (looked == 1) {
        shaped = shaped_right(box);
        SendMessageA(GetFocus(), WM_CHAR, 'x', 1);
        enabled = IsWindowEnabled(GetDlgItem(box, IDOK)) && command_text(box, "x");
    } else if (looked == 2) {
        SetWindowTextA(GetDlgItem(box, ID_COMMAND), COMMAND);
        PostMessageA(box, WM_COMMAND, ID_BROWSE, 0);
        PostMessageA(box, WM_COMMAND, IDOK, 0);
        return;
    } else if (looked == 3) {
        offered = command_text(box, COMMAND) && IsWindowEnabled(GetDlgItem(box, IDOK)) &&
                  SendMessageA(GetDlgItem(box, ID_COMMAND), CB_GETCOUNT, 0, 0) == 1;
    } else if (looked == 5) {
        SetWindowTextA(GetDlgItem(box, ID_COMMAND), COMMAND);
        PostMessageA(box, WM_COMMAND, IDOK, 0);
        return;
    } else if (looked == 6) {
        SetWindowTextA(GetDlgItem(box, ID_COMMAND), MISSING);
        sought = MISSING;
        SetTimer(owner, 1, LOOK_MS, (void *) look);
        PostMessageA(box, WM_COMMAND, IDOK, 0);
        return;
    } else if (looked == 7) {
        /* Closed as its title bar's button closes it: its lone OK is not numbered IDOK. */
        told = told_right(box);
        sought = TITLE;
        SetTimer(owner, 1, LOOK_MS, (void *) look);
        PostMessageA(box, WM_CLOSE, 0, 0);
        return;
    } else if (looked == 8) {
        returned = IsWindowVisible(box) && command_text(box, MISSING);
    } else {
        flagged = placed(box, 0, 0) && command_text(box, "") &&
                  !IsWindowEnabled(GetDlgItem(box, IDOK)) &&
                  SendMessageA(GetDlgItem(box, ID_COMMAND), CB_GETCOUNT, 0, 0) == 1 &&
                  !IsWindowVisible(GetDlgItem(box, ID_BROWSE)) &&
                  !IsWindowVisible(GetDlgItem(box, ID_LABEL));
    }
    PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
}

/* What one of RunMRU's values holds. */
static int kept(const char *name, const char *want)
{
    void *key = 0;
    unsigned char data[64];
    unsigned long size = sizeof(data);
    long found;

    if (RegOpenKeyA(HKEY_CURRENT_USER, MRU_KEY, &key) != 0) {
        return 0;
    }
    found = RegQueryValueExA(key, name, 0, 0, data, &size);
    RegCloseKey(key);
    return found == 0 && equal((const char *) data, want);
}

static int is_child(void)
{
    const char *line = GetCommandLineA();

    for (; *line != '\0'; line++) {
        if (equal(line, "child")) {
            return 1;
        }
    }
    return 0;
}

static unsigned long box(void *box_owner, const char *title, unsigned int flags)
{
    unsigned long answer;

    sought = title != 0 ? title : DEFAULT_TITLE;
    SetTimer(owner, 1, LOOK_MS, (void *) look);
    SetLastError(SENTINEL);
    CALL(answer = RunFileDlg(box_owner, 0, 0, title, 0, flags));
    return answer;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    WNDCLASSA window_class;
    void *child_done;
    unsigned long answer;

    if (is_child()) {
        child_done = CreateEventA(0, 1, 0, CHILD_EVENT);
        SetEvent(child_done);
        CloseHandle(child_done);
        ExitProcess(0);
    }

    child_done = CreateEventA(0, 1, 0, CHILD_EVENT);
    window_class.style = 0;
    window_class.lpfnWndProc = plain_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_RUN_OWNER";
    RegisterClassA(&window_class);
    owner = CreateWindowExA(0, "F95_RUN_OWNER", "owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 200,
                            150, 240, 120, 0, 0, GetModuleHandleA(0), 0);

    answer = box(owner, TITLE, 0);
    if (shaped) {
        checks |= APP_RUN_BOX_SHAPE;
    }
    if (enabled) {
        checks |= APP_RUN_BOX_ENABLE;
    }
    if (looked == 1 && answer == 0 && GetLastError() == 0) {
        checks |= APP_RUN_BOX_CANCEL;
    }

    /* A run answers 0 and leaves error 0; RunMRU's value ends in the characters \1 (92R:6-18). */
    answer = box(owner, TITLE, 0);
    if (looked == 2 && answer == 0 && GetLastError() == 0 &&
        WaitForSingleObject(child_done, CHILD_WAIT_MS) == 0 && kept("a", COMMAND "\\1") &&
        kept("MRUList", "a")) {
        checks |= APP_RUN_BOX_RUN;
    }
    /* The child has said so and ends at once; it is gone before the end is checked. */
    Sleep(CHILD_END_MS);

    answer = box(owner, TITLE, 0);
    if (looked == 3 && answer == 0 && offered) {
        checks |= APP_RUN_BOX_OFFERED;
    }

    answer = box(0, 0, RFF_NOBROWSE | RFF_NODEFAULT | RFF_NOLABEL);
    if (looked == 4 && answer == 0 && flagged) {
        checks |= APP_RUN_BOX_FLAGS;
    }

    /* The same command run again keeps its letter: nothing new is kept. */
    ResetEvent(child_done);
    answer = box(owner, TITLE, 0);
    if (looked == 5 && answer == 0 && WaitForSingleObject(child_done, CHILD_WAIT_MS) == 0 &&
        kept("MRUList", "a") && kept("a", COMMAND "\\1") && !kept("b", COMMAND "\\1")) {
        checks |= APP_RUN_BOX_AGAIN;
    }
    Sleep(CHILD_END_MS);

    /* A file that is nowhere: told, the box again, and a cancel then leaves error 2 (92R:19-52). */
    answer = box(owner, TITLE, 0);
    if (looked == 8 && answer == 0 && GetLastError() == 2 && told && returned &&
        kept("MRUList", "a") && !kept("b", MISSING "\\1")) {
        checks |= APP_RUN_BOX_MISSING;
    }

    CloseHandle(child_done);
    DestroyWindow(owner);
    if (stack_balanced) {
        checks |= APP_RUN_BOX_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
