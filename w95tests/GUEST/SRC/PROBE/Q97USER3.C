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
 * USER's odds that the desktop, winrar and taskman groups left to rules of
 * their own: message boxes, keys, picture buttons, an edit that scrolls,
 * WaitForInputIdle, the Run box after its error box and a log-off refused.
 * A windowed program; seven entries share it, each with its own trace:
 *
 *   Q97USER3 (/user3): VkKeyScanA over all 256 characters; a list box with
 *     LBS_WANTKEYBOARDINPUT whose parent answers WM_VKEYTOITEM through
 *     DefWindowProcA, with -1, -2, 0, the caret and an index, and one in a
 *     dialog whose procedure returns FALSE (what DefDlgProcA answers then):
 *     End, Up, Home and Down in each; MessageBoxA's owner when it is handed a
 *     top-level window, a child, another thread's window or none, and with
 *     MB_TASKMODAL and MB_SYSTEMMODAL: GW_OWNER, GetParent, the styles, who is
 *     disabled meanwhile and who is active after; the text control's
 *     WM_GETTEXTLENGTH and WM_GETTEXT for texts of 100 to 2000 characters,
 *     and the caption's for 63 to 2000, with the box's layout;
 *   Q97BUTN (/buttons): BS_BITMAP and BS_ICON push buttons smaller than, as
 *     large as and larger than their 32x32 pictures, at rest, pushed,
 *     focused and disabled, each picture's body and corners in colours no
 *     button's frame uses, so that where they land says where the picture
 *     went and how it was cut; BM_SETIMAGE of the wrong type to them, to a
 *     plain button and to a check box, with BM_GETIMAGE after each;
 *   Q97EDIT (/edit): a single-line edit with ES_AUTOHSCROLL in the dialog
 *     font, typed past its right edge a character at a time, then Home, End,
 *     Left and Right across both edges, Backspace, SetWindowTextA, EM_SETSEL
 *     and EM_SCROLLCARET: the first visible character, the caret and
 *     EM_POSFROMCHAR after each, and its pixels; and one without
 *     ES_AUTOHSCROLL typed past its edge;
 *   Q97IDLE (/idle): WaitForInputIdle with finite timeouts on a child at
 *     GetMessage, one that gets there after 2 s, one that only peeks, a busy
 *     one, one whose second thread alone gets there, a console program
 *     (Q97CUI.EXE, which imports KERNEL32 alone) and one that ends at once,
 *     and on a thread, two events, NULL, a closed handle and the caller
 *     itself; all but the first two from a child (/q97wait) with a
 *     watchdog, since they may never come back. And which thread a
 *     console window says it is: Q97CUI's, asked from this program while it
 *     runs and by Q97CUI itself after; and one AllocConsole made on a second
 *     thread of a child (/q97alloc), before and after that thread ends;
 *   Q97IDLE2 (/idle2): WaitForInputIdle INFINITE on children that end up at
 *     GetMessage: at once, after 2 s, after 1.5 s of peeking, of being busy
 *     and of a message box of their own, and one with no window: when the
 *     call answers against when each child got where;
 *   Q97RUN2 (/run2): SHELL32's Run box (#61) given nosuchprog,
 *     nosuchprog.exe, nosuch.txt and "notepad nosuch.txt" typed as keys and
 *     entered: the error box and the Run box meanwhile, the error box closed
 *     with Enter, then the Run box after it (visible, enabled, foreground,
 *     active, focus, the edit's selection and text); Notepad's own box,
 *     answered Cancel. RunMRU is put back as it was;
 *   Q97END2 (/end2): ExitWindowsEx(EWX_LOGOFF) called by a child (/q97call)
 *     that owns the topmost window, a third process's windows (/q97third)
 *     and this program's below it, this program's last window refusing: who
 *     is asked, in what order, and who is told. It runs last of all.
 *
 * Children never write a line, and only the first thread writes lines: other
 * threads and processes leave what they saw in the shared blocks Q97SHARE
 * and Q97CON. Every child ends itself, and none ends while it owns the active
 * window: Windows 95 would then hand the activation to the shell, and Program
 * Manager would leave its icon (Q83ACT). A process that finds Q97DEPTH but no
 * role word ends at once. Names this project's kernel lacks are taken with
 * GetProcAddress, the Run box by its ordinal.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"
#include "W95X.H"

#define Q97_USER_ID "Q97USER3"
#define Q97_BUTN_ID "Q97BUTN"
#define Q97_EDIT_ID "Q97EDIT"
#define Q97_IDLE_ID "Q97IDLE"
#define Q97_IDLE2_ID "Q97IDLE2"
#define Q97_RUN_ID "Q97RUN2"
#define Q97_END_ID "Q97END2"

/* Children's words; none holds a mode word, and none holds another. */
#define Q97_KID "/q97kid"
#define Q97_WAIT "/q97wait"
#define Q97_ALLOC "/q97alloc"
#define Q97_CALL "/q97call"
#define Q97_THIRD "/q97third"
#define Q97_CON "/q97con"

#define Q97_DEPTH "Q97DEPTH"
#define Q97_SHARE_NAME "Q97SHARE"
#define Q97_SHARE_SIZE 8192
#define Q97_CON_NAME "Q97CON"
#define Q97_CON_SIZE 4096
#define Q97_CUI "Q97CUI.EXE"
#define Q97_CODE 0x97000000UL
#define Q97_SENTINEL 0x9797UL
#define Q97_LATE_MS 30000
#define Q97_BIG 4096
#define Q97_TEXT 640
#define Q97_KEY_MS 60

#define Q97_MAIN_CLASS "W95T_Q97M"
#define Q97_HOME_CLASS "W95T_Q97H"
#define Q97_KID_CLASS "W95T_Q97K"
#define Q97_AGREE_CLASS "W95T_Q97E"
#define Q97_REFUSE_CLASS "W95T_Q97N"

/* The 1994 headers predate these. */
#ifndef BS_ICON
#define BS_ICON 0x00000040L
#endif
#ifndef BS_BITMAP
#define BS_BITMAP 0x00000080L
#endif
#ifndef DEFAULT_GUI_FONT
#define DEFAULT_GUI_FONT 17
#endif
#ifndef EM_GETMARGINS
#define EM_GETMARGINS 0x00D4
#endif
#ifndef EM_POSFROMCHAR
#define EM_POSFROMCHAR 0x00D6
#endif
#ifndef EM_CHARFROMPOS
#define EM_CHARFROMPOS 0x00D7
#endif
#ifndef ENDSESSION_LOGOFF
#define ENDSESSION_LOGOFF 0x80000000UL
#endif
#ifndef BM_CLICK
#define BM_CLICK 0x00F5
#endif

/* What a WaitForInputIdle target does: each ends up at GetMessage but PEEK, BUSY and EXIT. */
#define Q97_KID_GET 1
#define Q97_KID_LATE 2
#define Q97_KID_PEEK 3
#define Q97_KID_BUSY 4
#define Q97_KID_EXIT 5
#define Q97_KID_NOWIN 6
#define Q97_KID_PEEKGET 7
#define Q97_KID_BUSYGET 8
#define Q97_KID_BOXGET 9
#define Q97_KID_THREADGET 10
#define Q97_KID_LIFE_MS 12000
#define Q97_LATE_GET_MS 2000
#define Q97_THEN_GET_MS 1500

/* The waiting child's cases, and its limits. */
#define Q97_WAIT_CASES 16
#define Q97_WAIT_LIMIT_MS 22000
#define Q97_WAIT_MS 800
#define Q97_HANDLE_MS 300

/* /end2's windows, by label. */
#define Q97_E_CA 0
#define Q97_E_CB 1
#define Q97_E_XA 2
#define Q97_E_XB 3
#define Q97_E_PA 4
#define Q97_E_PL 5
#define Q97_E_WINDOWS 6
#define Q97_ARRIVALS 40
#define Q97_GO_EVENT "Q97GO"
#define Q97_BYE_EVENT "Q97BYE"

/* A target child's own moments, by GetTickCount. */
typedef struct Q97Kid
{
    volatile DWORD kind;
    volatile DWORD t_start;
    volatile DWORD t_get;
    volatile DWORD t_box;
    volatile DWORD t_boxed;
    volatile DWORD window;
} Q97Kid;

/* One WaitForInputIdle the waiting child made. */
typedef struct Q97Slot
{
    DWORD made;
    DWORD called;
    DWORD done;
    DWORD answer;
    DWORD error;
    DWORD elapsed;
    DWORD gone;
    DWORD after;
    DWORD code;
} Q97Slot;

/* One WM_QUERYENDSESSION or WM_ENDSESSION, as the window that got it saw it. */
typedef struct Q97Arrival
{
    DWORD seq;
    DWORD who;
    DWORD message;
    DWORD wparam;
    DWORD lparam;
    DWORD answer;
} Q97Arrival;

typedef struct Q97Share
{
    volatile LONG stop;
    Q97Kid kid;
    volatile DWORD wait_at;
    volatile DWORD wait_done;
    Q97Slot slots[Q97_WAIT_CASES];
    /* /q97alloc: relations 0 none, 1 the thread that made the console, 2 the first, 3 other. */
    volatile DWORD alloc_done;
    DWORD alloc_r;
    DWORD alloc_error;
    DWORD alloc_found;
    DWORD alloc_tid[3];
    DWORD alloc_pid[3];
    DWORD alloc_alive;
    DWORD alloc_free;
    DWORD alloc_gone;
    /* /end2 */
    volatile LONG seq;
    Q97Arrival arrivals[Q97_ARRIVALS];
    volatile DWORD windows[Q97_E_WINDOWS];
    volatile DWORD ready_call;
    volatile DWORD ready_third;
    volatile DWORD skip;
    volatile DWORD called;
    volatile DWORD call_done;
    DWORD answer;
    DWORD error;
    DWORD elapsed;
    DWORD seq_at_return;
} Q97Share;

/* The console program's block; Q97CUI.C holds the same layout. */
typedef struct Q97Con
{
    volatile LONG stop;
    volatile DWORD up[3];
    DWORD pid[3];
    DWORD tid[3];
    DWORD found[3];
    DWORD win_tid[3];
    DWORD win_pid[3];
    DWORD gave[3];
} Q97Con;

static const char *q97_id = Q97_USER_ID;
static HINSTANCE q97_instance;
static DWORD q97_started;
static char q97_self[MAX_PATH];
static char q97_bin[MAX_PATH];
static char q97_cwd[MAX_PATH];
static Q97Share *q97_share;
static Q97Con *q97_con;
static HWND q97_pump_dialog;
static HWND q97_home;
static HWND q97_m;
static char q97_text[Q97_TEXT];

/* ---- common ------------------------------------------------------------------ */

static void q97_arm(void)
{
    SetLastError(Q97_SENTINEL);
}

static void q97_error_value(DWORD error)
{
    if (error == Q97_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static void q97_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

/* Nothing new starts past 30 s, so that PROBEIN's 50 s never cuts a case short. */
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

static void q97_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (q97_pump_dialog != NULL && IsDialogMessageA(q97_pump_dialog, &message)) {
                continue;
            }
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

static int q97_ours(HWND window)
{
    DWORD pid = 0;

    if (window == NULL) {
        return 0;
    }
    GetWindowThreadProcessId(window, &pid);
    return pid == GetCurrentProcessId();
}

static int q97_class_is(HWND window, const char *name)
{
    char text[32];

    if (window == NULL) {
        return 0;
    }
    probe_zero(text, sizeof(text));
    GetClassNameA(window, text, sizeof(text) - 1);
    return lstrcmpiA(text, name) == 0;
}

/* A view of a block every process of this probe sees by name, kept for the process's life. */
static void *q97_map(const char *name, DWORD size)
{
    HANDLE mapping =
        CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, size, name);

    return mapping != NULL ? MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0) : NULL;
}

static DWORD q97_put_number(char *out, DWORD used, long value)
{
    char digits[12];
    DWORD count = 0;
    DWORD magnitude;

    if (value < 0) {
        out[used++] = '-';
        magnitude = (DWORD) 0 - (DWORD) value;
    } else {
        magnitude = (DWORD) value;
    }
    do {
        digits[count++] = (char) ('0' + magnitude % 10);
        magnitude /= 10;
    } while (magnitude != 0);
    while (count > 0) {
        out[used++] = digits[--count];
    }
    out[used] = '\0';
    return used;
}

/* A moment against @p base in milliseconds, or "-" when it never came. */
static void q97_moment(const char *key, DWORD at, DWORD base)
{
    if (at == 0) {
        probe_str(key, "-");
    } else {
        probe_s32(key, (long) (at - base));
    }
}

/* The foreground handed to this probe's home window, so that no child ends owning it. */
static void q97_give_back(void)
{
    HWND home = FindWindowA(Q97_HOME_CLASS, NULL);

    if (home != NULL) {
        SetForegroundWindow(home);
    }
}

static char q97_upper(char value)
{
    return value >= 'a' && value <= 'z' ? (char) (value - 'a' + 'A') : value;
}

static DWORD q97_match(const char *text, const char *prefix)
{
    DWORD length = 0;

    if (lstrlenA(prefix) <= 3) {
        return 0;
    }
    while (prefix[length] != '\0' && q97_upper(text[length]) == q97_upper(prefix[length])) {
        length++;
    }
    return prefix[length] == '\0' ? length : 0;
}

/* @p from into q97_text, this program's folder written "$" and the current one "%". */
static DWORD q97_subst(const char *from)
{
    DWORD used = 0;
    DWORD index = 0;
    DWORD bin;
    DWORD cwd;

    while (from[index] != '\0' && used + 1 < sizeof(q97_text)) {
        bin = q97_match(from + index, q97_bin);
        cwd = q97_match(from + index, q97_cwd);
        if (bin != 0 && bin >= cwd) {
            q97_text[used++] = '$';
            index += bin;
            continue;
        }
        if (cwd != 0) {
            q97_text[used++] = '%';
            index += cwd;
            continue;
        }
        q97_text[used++] = from[index++];
    }
    q97_text[used] = '\0';
    return used;
}

/* Up to two 24-character fields of a text, from field @p first on. */
static void q97_fields(const char *text, DWORD length, DWORD first)
{
    static const char *const keys[10] = {"t0", "t1", "t2", "t3", "t4",
                                         "t5", "t6", "t7", "t8", "t9"};
    char piece[25];
    DWORD field;
    DWORD at;

    for (field = first; field < first + 2 && field < 10; field++) {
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

/* A text on lines of its own, substituted: its length and CRC, then up to 240 characters. */
static void q97_text_lines(const char *tag, const char *label, const char *text)
{
    DWORD length = q97_subst(text);
    DWORD first;

    probe_start(tag);
    probe_str("c", label);
    probe_u32("len", length);
    probe_hex("crc", probe_crc32(0, q97_text, length));
    probe_end();
    for (first = 0; first < 10 && first * 24 < length; first += 2) {
        probe_start(tag);
        probe_str("c", label);
        probe_u32("at", first * 24);
        q97_fields(q97_text, length, first);
        probe_end();
    }
}

/* ---- windows ----------------------------------------------------------------- */

static LRESULT CALLBACK q97_main_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
static LRESULT CALLBACK q97_agree_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
static LRESULT CALLBACK q97_refuse_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

static void q97_register(const char *name, WNDPROC proc, int colour)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = q97_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (colour + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static void q97_register_all(void)
{
    q97_register(Q97_MAIN_CLASS, q97_main_proc, COLOR_BTNFACE);
    q97_register(Q97_HOME_CLASS, DefWindowProcA, COLOR_WINDOW);
    q97_register(Q97_KID_CLASS, DefWindowProcA, COLOR_WINDOW);
    q97_register(Q97_AGREE_CLASS, q97_agree_proc, COLOR_WINDOW);
    q97_register(Q97_REFUSE_CLASS, q97_refuse_proc, COLOR_WINDOW);
}

/* Where a child gives the foreground back to, out of the way of everything read. */
static void q97_home_make(void)
{
    q97_home =
        CreateWindowExA(0, Q97_HOME_CLASS, "Q97 home", WS_OVERLAPPED | WS_CAPTION | WS_VISIBLE, 470,
                        380, 160, 70, NULL, NULL, q97_instance, NULL);
    SetForegroundWindow(q97_home);
    q97_pump(100);
}

static void q97_home_drop(void)
{
    if (q97_home != NULL) {
        DestroyWindow(q97_home);
        q97_home = NULL;
    }
    q97_pump(100);
}

typedef struct Q97Find
{
    HWND skip;
    HWND found;
} Q97Find;

static BOOL CALLBACK q97_box_one(HWND window, LPARAM parameter)
{
    Q97Find *find = (Q97Find *) parameter;

    if (window != find->skip && IsWindowVisible(window) && q97_class_is(window, "#32770")) {
        find->found = window;
        return FALSE;
    }
    return TRUE;
}

/* A shown dialog of @p thread other than @p skip, or NULL. */
static HWND q97_thread_box(DWORD thread, HWND skip)
{
    Q97Find find;

    find.skip = skip;
    find.found = NULL;
    EnumThreadWindows(thread, (WNDENUMPROC) q97_box_one, (LPARAM) &find);
    return find.found;
}

/* ---- Q97USER3: the list box's keys, VkKeyScanA, message boxes -------------------- */

#define Q97_BOX_TIMER 0x97
#define Q97_BOX_TICK_MS 100
#define Q97_LIST_ID 100
#define Q97_DLG_LIST 100
#define Q97_ITEMS 20
#define Q97_VK_FAR_INDEX 15

#define Q97_VK_DEF 0
#define Q97_VK_M1 1
#define Q97_VK_M2 2
#define Q97_VK_ZERO 3
#define Q97_VK_CARET 4
#define Q97_VK_FAR 5
#define Q97_VK_DIALOG 6

typedef void (*Q97Reader)(HWND box);

static const char *const q97_vk_modes[7] = {"def", "m1", "m2", "zero", "caret", "far", "dlg"};

static HWND q97_c;
static volatile HWND q97_t;
static HANDLE q97_t_ready;
static HWND q97_lb;
static HWND q97_dlg;
static WNDPROC q97_dlg_original;
static const char *q97_case_name;
static Q97Reader q97_reader;
static int q97_box_seen;
static DWORD q97_box_ticks;
static int q97_in_tick;
static char q97_big[Q97_BIG + 4];
static char q97_read[Q97_BIG + 4];
static DWORD q97_big_length;
static DWORD q97_template[64];
static WORD *q97_at;

/* What the list box's parent answers, and what it was asked. */
static int q97_vk_mode;
static DWORD q97_vk_arrivals;
static DWORD q97_vk_last_vk;
static DWORD q97_vk_last_caret;
static LONG q97_vk_last_answer;
static DWORD q97_vk_from_list;
static DWORD q97_vk_dlgproc;
static DWORD q97_selchanges;

static void q97_vk_note(WPARAM wparam, LPARAM lparam, LRESULT answer)
{
    HWND list = (HWND) lparam;

    q97_vk_arrivals++;
    q97_vk_last_vk = LOWORD(wparam);
    q97_vk_last_caret = HIWORD(wparam);
    q97_vk_last_answer = (LONG) answer;
    q97_vk_from_list = (DWORD) (list == q97_lb ||
                                (q97_dlg != NULL && list == GetDlgItem(q97_dlg, Q97_DLG_LIST)));
}

static LRESULT q97_vkey(HWND window, WPARAM wparam, LPARAM lparam)
{
    LRESULT answer;

    switch (q97_vk_mode) {
    case Q97_VK_DEF:
        answer = DefWindowProcA(window, WM_VKEYTOITEM, wparam, lparam);
        break;
    case Q97_VK_M1:
        answer = -1;
        break;
    case Q97_VK_M2:
        answer = -2;
        break;
    case Q97_VK_ZERO:
        answer = 0;
        break;
    case Q97_VK_CARET:
        answer = (LRESULT) HIWORD(wparam);
        break;
    default:
        answer = Q97_VK_FAR_INDEX;
        break;
    }
    q97_vk_note(wparam, lparam, answer);
    return answer;
}

/*
 * One tick of the box timer, inside MessageBoxA's own loop, which dispatches
 * this thread's timers: the box is read once, then told IDCANCEL, its lone OK
 * button's number (Q21MBOX), and WM_CLOSE should it stay.
 */
static void q97_box_tick(void)
{
    HWND box;

    if (q97_in_tick) {
        return;
    }
    q97_in_tick = 1;
    q97_box_ticks++;
    box = q97_thread_box(GetCurrentThreadId(), q97_dlg);
    if (box != NULL && !q97_box_seen) {
        q97_box_seen = 1;
        if (q97_reader != NULL) {
            q97_reader(box);
        }
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
    } else if (box != NULL && (q97_box_ticks % 4) == 0) {
        PostMessageA(box, WM_CLOSE, 0, 0);
    }
    q97_in_tick = 0;
}

static LRESULT CALLBACK q97_main_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_TIMER && wparam == Q97_BOX_TIMER) {
        q97_box_tick();
        return 0;
    }
    if (message == WM_VKEYTOITEM) {
        return q97_vkey(window, wparam, lparam);
    }
    if (message == WM_COMMAND && HIWORD(wparam) == LBN_SELCHANGE && (HWND) lparam == q97_lb) {
        q97_selchanges++;
        return 0;
    }
    if (message == WM_DESTROY && window == q97_t) {
        PostQuitMessage(0);
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static DWORD WINAPI q97_t_thread(LPVOID parameter)
{
    MSG message;
    HWND window;

    (void) parameter;
    window = CreateWindowExA(0, Q97_MAIN_CLASS, "Q97 t", WS_OVERLAPPED | WS_CAPTION, 420, 20, 180,
                             100, NULL, NULL, q97_instance, NULL);
    if (window != NULL) {
        ShowWindow(window, SW_SHOWNOACTIVATE);
    }
    q97_t = window;
    SetEvent(q97_t_ready);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return 0;
}

static const char *q97_user_label(HWND window, HWND box)
{
    if (window == NULL) {
        return "null";
    }
    if (window == q97_m) {
        return "m";
    }
    if (window == q97_c) {
        return "c";
    }
    if (window == q97_t) {
        return "t";
    }
    if (box != NULL && window == box) {
        return "box";
    }
    if (box != NULL && GetParent(window) == box) {
        return "boxkid";
    }
    return q97_ours(window) ? "ours" : "other";
}

/* ---- VkKeyScanA ---- */

static DWORD q97_hex4(char *out, DWORD used, WORD value)
{
    static const char table[] = "0123456789ABCDEF";
    int shift;

    for (shift = 12; shift >= 0; shift -= 4) {
        out[used++] = table[(value >> shift) & 0xF];
    }
    return used;
}

static void q97_vkscan(void)
{
    static WORD answers[256];
    static const char *const keys[4] = {"v0", "v1", "v2", "v3"};
    char field[20];
    DWORD crc;
    DWORD base;
    DWORD group;
    DWORD index;
    DWORD used;

    q97_phase("vkscan");
    for (index = 0; index < 256; index++) {
        answers[index] = (WORD) VkKeyScanA((CHAR) index);
    }
    crc = probe_crc32(0, answers, sizeof(answers));
    for (base = 0; base < 256; base += 16) {
        probe_start("vk");
        probe_u32("at", base);
        for (group = 0; group < 4; group++) {
            used = 0;
            for (index = 0; index < 4; index++) {
                used = q97_hex4(field, used, answers[base + group * 4 + index]);
            }
            field[used] = '\0';
            probe_str(keys[group], field);
        }
        probe_end();
    }
    probe_start("vkcrc");
    probe_hex("crc", crc);
    probe_end();
}

/* ---- WM_VKEYTOITEM ---- */

static void q97_fill_list(HWND list)
{
    char item[8];
    DWORD index;

    for (index = 0; index < Q97_ITEMS; index++) {
        lstrcpyA(item, "item 00");
        item[5] = (char) ('0' + index / 10);
        item[6] = (char) ('0' + index % 10);
        SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) item);
    }
}

static void q97_word(WORD value)
{
    *q97_at++ = value;
}

static void q97_dword(DWORD value)
{
    q97_word(LOWORD(value));
    q97_word(HIWORD(value));
}

static void q97_wide(const char *text)
{
    while (*text != '\0') {
        q97_word((WORD) (BYTE) *text);
        text++;
    }
    q97_word(0);
}

/* A dialog holding one list box that asks for every key, as WinRAR's lists do. */
static LPCDLGTEMPLATE q97_list_template(void)
{
    probe_zero(q97_template, sizeof(q97_template));
    q97_at = (WORD *) q97_template;
    q97_dword(DS_SETFONT | DS_MODALFRAME | WS_POPUP | WS_CAPTION | WS_VISIBLE);
    q97_dword(0);
    q97_word(1);
    q97_word(140);
    q97_word(10);
    q97_word(120);
    q97_word(90);
    q97_word(0);
    q97_word(0);
    q97_wide("Q97 dlg");
    q97_word(8);
    q97_wide("MS Sans Serif");
    /* An item starts on a DWORD. */
    if (((DWORD) q97_at & 2) != 0) {
        q97_word(0);
    }
    q97_dword(WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | WS_TABSTOP | LBS_NOTIFY |
              LBS_WANTKEYBOARDINPUT);
    q97_dword(0);
    q97_word(5);
    q97_word(5);
    q97_word(100);
    q97_word(70);
    q97_word(Q97_DLG_LIST);
    q97_word(0xFFFF);
    q97_word(0x0083);
    q97_wide("");
    q97_word(0);
    return (LPCDLGTEMPLATE) q97_template;
}

/* The dialog's own procedure leaves every key to DefDlgProcA, as one that knows nothing of them. */
static BOOL CALLBACK q97_dlg_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) dialog;
    (void) lparam;
    if (message == WM_INITDIALOG) {
        return TRUE;
    }
    if (message == WM_VKEYTOITEM) {
        q97_vk_dlgproc++;
    }
    if (message == WM_COMMAND && HIWORD(wparam) == LBN_SELCHANGE) {
        q97_selchanges++;
    }
    return FALSE;
}

/* The dialog's window procedure wrapped, to see what DefDlgProcA answered for the list. */
static LRESULT CALLBACK q97_dlg_sub(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT answer =
        CallWindowProcA((FARPROC) q97_dlg_original, window, message, wparam, lparam);

    if (message == WM_VKEYTOITEM) {
        q97_vk_note(wparam, lparam, answer);
    }
    return answer;
}

static void q97_vk_round(HWND list, int mode)
{
    static const BYTE keys[4] = {VK_END, VK_UP, VK_HOME, VK_DOWN};
    static const char *const names[4] = {"end", "up", "home", "down"};
    DWORD index;
    LRESULT caret;
    LRESULT selection;
    LRESULT top;

    q97_vk_mode = mode;
    SendMessageA(list, LB_SETCURSEL, 7, 0);
    SendMessageA(list, LB_SETTOPINDEX, 4, 0);
    SetFocus(list);
    q97_pump(80);
    caret = SendMessageA(list, LB_GETCARETINDEX, 0, 0);
    selection = SendMessageA(list, LB_GETCURSEL, 0, 0);
    top = SendMessageA(list, LB_GETTOPINDEX, 0, 0);
    probe_start("vk0");
    probe_str("m", q97_vk_modes[mode]);
    probe_s32("lc", (long) caret);
    probe_s32("ls", (long) selection);
    probe_s32("lt", (long) top);
    probe_u32("foc", (DWORD) (GetFocus() == list));
    probe_end();
    for (index = 0; index < 4; index++) {
        q97_vk_arrivals = 0;
        q97_vk_last_vk = 0;
        q97_vk_last_caret = 0;
        q97_vk_last_answer = 0;
        q97_vk_from_list = 0;
        q97_vk_dlgproc = 0;
        q97_selchanges = 0;
        probe_in_key(keys[index]);
        q97_pump(Q97_KEY_MS + 40);
        caret = SendMessageA(list, LB_GETCARETINDEX, 0, 0);
        selection = SendMessageA(list, LB_GETCURSEL, 0, 0);
        top = SendMessageA(list, LB_GETTOPINDEX, 0, 0);
        probe_start("vki");
        probe_str("m", q97_vk_modes[mode]);
        probe_str("k", names[index]);
        probe_u32("n", q97_vk_arrivals);
        probe_u32("vk", q97_vk_last_vk);
        probe_u32("car", q97_vk_last_caret);
        probe_s32("ans", q97_vk_last_answer);
        probe_u32("lb", q97_vk_from_list);
        probe_s32("lc", (long) caret);
        probe_s32("ls", (long) selection);
        probe_s32("lt", (long) top);
        probe_u32("sc", q97_selchanges);
        if (mode == Q97_VK_DIALOG) {
            probe_u32("dp", q97_vk_dlgproc);
        }
        probe_end();
    }
}

static void q97_listbox(void)
{
    HWND list;
    int mode;

    q97_phase("vkey");
    q97_lb = CreateWindowExA(WS_EX_CLIENTEDGE, "LISTBOX", "",
                             WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_TABSTOP | LBS_NOTIFY |
                                 LBS_WANTKEYBOARDINPUT,
                             10, 40, 150, 120, q97_m, (HMENU) Q97_LIST_ID, q97_instance, NULL);
    probe_start("list");
    probe_set("lb", q97_lb);
    probe_end();
    if (q97_lb != NULL) {
        q97_fill_list(q97_lb);
        SetForegroundWindow(q97_m);
        q97_pump(100);
        for (mode = Q97_VK_DEF; mode <= Q97_VK_FAR; mode++) {
            if (q97_late(q97_vk_modes[mode])) {
                break;
            }
            q97_vk_round(q97_lb, mode);
        }
        DestroyWindow(q97_lb);
        q97_lb = NULL;
        q97_pump(50);
    }
    if (q97_late("dlg")) {
        return;
    }
    q97_dlg = CreateDialogIndirectParamA(q97_instance, q97_list_template(), q97_m,
                                         (DLGPROC) q97_dlg_proc, 0);
    list = q97_dlg != NULL ? GetDlgItem(q97_dlg, Q97_DLG_LIST) : NULL;
    probe_start("dlg");
    probe_set("made", q97_dlg);
    probe_set("list", list);
    probe_end();
    if (q97_dlg == NULL || list == NULL) {
        if (q97_dlg != NULL) {
            DestroyWindow(q97_dlg);
            q97_dlg = NULL;
        }
        return;
    }
    q97_dlg_original = (WNDPROC) SetWindowLongA(q97_dlg, GWL_WNDPROC, (LONG) q97_dlg_sub);
    q97_fill_list(list);
    q97_pump_dialog = q97_dlg;
    SetForegroundWindow(q97_dlg);
    q97_pump(100);
    q97_vk_round(list, Q97_VK_DIALOG);
    q97_pump_dialog = NULL;
    SetWindowLongA(q97_dlg, GWL_WNDPROC, (LONG) q97_dlg_original);
    DestroyWindow(q97_dlg);
    q97_dlg = NULL;
    q97_pump(50);
}

/* ---- message boxes ---- */

static int q97_box_run(HWND owner, const char *text, const char *caption, UINT type,
                       Q97Reader reader)
{
    int answer;

    q97_reader = reader;
    q97_box_seen = 0;
    q97_box_ticks = 0;
    q97_in_tick = 0;
    SetTimer(q97_m, Q97_BOX_TIMER, Q97_BOX_TICK_MS, NULL);
    probe_in_watch(4000);
    answer = MessageBoxA(owner, text, caption, type);
    probe_in_watch_off();
    KillTimer(q97_m, Q97_BOX_TIMER);
    q97_reader = NULL;
    q97_pump(50);
    return answer;
}

static void q97_states(const char *tag, HWND box)
{
    DWORD m_enabled = (DWORD) (IsWindowEnabled(q97_m) != 0);
    DWORD c_enabled = (DWORD) (IsWindowEnabled(q97_c) != 0);
    DWORD t_enabled = (DWORD) (q97_t != NULL && IsWindowEnabled(q97_t) != 0);
    HWND active = GetActiveWindow();
    HWND front = GetForegroundWindow();
    HWND focus = GetFocus();

    probe_start(tag);
    probe_str("c", q97_case_name);
    probe_u32("m_en", m_enabled);
    probe_u32("c_en", c_enabled);
    probe_u32("t_en", t_enabled);
    probe_str("act", q97_user_label(active, box));
    probe_str("fg", q97_user_label(front, box));
    probe_str("foc", q97_user_label(focus, box));
    probe_end();
}

static void q97_read_owner(HWND box)
{
    HWND owner = GetWindow(box, GW_OWNER);
    HWND parent = GetParent(box);
    DWORD style = (DWORD) GetWindowLongA(box, GWL_STYLE);
    DWORD extended = (DWORD) GetWindowLongA(box, GWL_EXSTYLE);
    RECT rect;

    GetWindowRect(box, &rect);
    probe_start("own");
    probe_str("c", q97_case_name);
    probe_str("own", q97_user_label(owner, box));
    probe_str("par", q97_user_label(parent, box));
    probe_hex("st", style);
    probe_hex("ex", extended);
    probe_rect("rc", &rect);
    probe_end();
    q97_states("own2", box);
}

static void q97_owners(void)
{
    static const char *const names[6] = {"top", "child", "thread", "null", "task", "sys"};
    static const UINT types[6] = {MB_OK, MB_OK, MB_OK, MB_OK, MB_OK | MB_TASKMODAL,
                                  MB_OK | MB_SYSTEMMODAL};
    HWND owners[6];
    DWORD index;
    int answer;

    owners[0] = q97_m;
    owners[1] = q97_c;
    owners[2] = q97_t;
    owners[3] = NULL;
    owners[4] = NULL;
    owners[5] = q97_m;
    q97_phase("owner");
    for (index = 0; index < 6; index++) {
        if (q97_late(names[index])) {
            break;
        }
        SetForegroundWindow(q97_m);
        q97_pump(100);
        q97_case_name = names[index];
        answer = q97_box_run(owners[index], "Whose box is this?", "Q97", types[index],
                             q97_read_owner);
        probe_start("ownr");
        probe_str("c", names[index]);
        probe_s32("r", (long) answer);
        probe_u32("seen", (DWORD) q97_box_seen);
        probe_end();
        q97_states("ownr2", NULL);
        EnableWindow(q97_m, TRUE);
        EnableWindow(q97_c, TRUE);
        if (q97_t != NULL) {
            EnableWindow(q97_t, TRUE);
        }
    }
}

/* Words of nine letters and a space, each letter from its place's tens: a cut shows where. */
static void q97_pattern(DWORD length, char first)
{
    DWORD index;

    for (index = 0; index < length && index < Q97_BIG; index++) {
        q97_big[index] = (index % 10) == 9 ? ' ' : (char) (first + (index / 10) % 26);
    }
    q97_big[index] = '\0';
    q97_big_length = index;
}

/* What came back against what was given: its length, whether it is the start of it, its end. */
static void q97_read_back(const char *tag, LRESULT length, LRESULT got)
{
    char tail[9];
    DWORD same = 0;
    DWORD index;
    DWORD from;
    DWORD count;

    tail[0] = '\0';
    if (got >= 0 && (DWORD) got <= q97_big_length) {
        count = (DWORD) got;
        same = 1;
        for (index = 0; index < count; index++) {
            if (q97_read[index] != q97_big[index]) {
                same = 0;
                break;
            }
        }
        from = count > 8 ? count - 8 : 0;
        for (index = 0; from + index < count; index++) {
            tail[index] = q97_read[from + index];
        }
        tail[index] = '\0';
    }
    probe_start(tag);
    probe_u32("n", q97_big_length);
    probe_s32("gtl", (long) length);
    probe_s32("gt", (long) got);
    probe_u32("same", same);
    probe_short_text("tail", tail[0] != '\0' ? tail : "-");
    probe_end();
}

/* A child's rectangle against its box's window. */
static void q97_rect_in(HWND box, HWND child, RECT *out)
{
    RECT outer;

    SetRect(out, 0, 0, 0, 0);
    if (child == NULL) {
        return;
    }
    GetWindowRect(box, &outer);
    GetWindowRect(child, out);
    out->left -= outer.left;
    out->right -= outer.left;
    out->top -= outer.top;
    out->bottom -= outer.top;
}

static void q97_read_text(HWND box)
{
    HWND text = GetDlgItem(box, 0xFFFF);
    HWND button = GetDlgItem(box, IDCANCEL);
    LRESULT length = -1;
    LRESULT got = -1;
    RECT outer;
    RECT inner;
    RECT knob;

    if (button == NULL) {
        button = GetDlgItem(box, IDOK);
    }
    probe_zero(q97_read, sizeof(q97_read));
    if (text != NULL) {
        length = SendMessageA(text, WM_GETTEXTLENGTH, 0, 0);
        got = SendMessageA(text, WM_GETTEXT, Q97_BIG, (LPARAM) q97_read);
    }
    GetWindowRect(box, &outer);
    q97_rect_in(box, text, &inner);
    q97_rect_in(box, button, &knob);
    q97_read_back("mbt", length, got);
    probe_start("mbr");
    probe_u32("n", q97_big_length);
    probe_rect("box", &outer);
    probe_rect("txt", &inner);
    probe_rect("btn", &knob);
    probe_end();
    if (q97_big_length == 2000) {
        probe_shot("Q97U1", 0);
    }
}

static void q97_read_caption(HWND box)
{
    LRESULT length = (LRESULT) GetWindowTextLengthA(box);
    LRESULT got;
    RECT outer;

    probe_zero(q97_read, sizeof(q97_read));
    got = (LRESULT) GetWindowTextA(box, q97_read, Q97_BIG);
    GetWindowRect(box, &outer);
    q97_read_back("mbc", length, got);
    probe_start("mbcr");
    probe_u32("n", q97_big_length);
    probe_rect("box", &outer);
    probe_end();
    if (q97_big_length == 2000) {
        probe_shot("Q97U2", 0);
    }
}

static void q97_texts(void)
{
    static const DWORD texts[12] = {100, 255, 256,  257,  511,  512,
                                    513, 1000, 1023, 1024, 1025, 2000};
    static const DWORD captions[12] = {63, 64, 65, 127, 128, 129, 255, 256, 257, 300, 1000, 2000};
    DWORD index;
    int answer;

    q97_phase("text");
    q97_case_name = "text";
    for (index = 0; index < 12; index++) {
        if (q97_late("text")) {
            break;
        }
        SetForegroundWindow(q97_m);
        q97_pump(50);
        q97_pattern(texts[index], 'a');
        answer = q97_box_run(q97_m, q97_big, "Q97", MB_OK, q97_read_text);
        probe_start("mba");
        probe_u32("n", texts[index]);
        probe_s32("r", (long) answer);
        probe_u32("seen", (DWORD) q97_box_seen);
        probe_end();
    }
    q97_phase("caption");
    q97_case_name = "caption";
    for (index = 0; index < 12; index++) {
        if (q97_late("caption")) {
            break;
        }
        SetForegroundWindow(q97_m);
        q97_pump(50);
        q97_pattern(captions[index], 'A');
        answer = q97_box_run(q97_m, "c", q97_big, MB_OK, q97_read_caption);
        probe_start("mbca");
        probe_u32("n", captions[index]);
        probe_s32("r", (long) answer);
        probe_u32("seen", (DWORD) q97_box_seen);
        probe_end();
    }
}

/* The cases most likely to upset USER come last: a fault there loses nothing else. */
static void q97_user(void)
{
    HANDLE thread;
    DWORD id;

    q97_m = CreateWindowExA(0, Q97_MAIN_CLASS, "Q97 m", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20,
                            360, 260, NULL, NULL, q97_instance, NULL);
    q97_c = q97_m != NULL ? CreateWindowExA(0, "STATIC", "child", WS_CHILD | WS_VISIBLE, 200, 10,
                                            80, 20, q97_m, (HMENU) 2, q97_instance, NULL)
                          : NULL;
    q97_t_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    thread = q97_t_ready != NULL ? CreateThread(NULL, 0, q97_t_thread, NULL, 0, &id) : NULL;
    if (thread != NULL) {
        WaitForSingleObject(q97_t_ready, 5000);
    }
    probe_check(q97_m != NULL && q97_c != NULL, "windows");
    probe_start("setup");
    probe_set("m", q97_m);
    probe_set("c", q97_c);
    probe_set("t", q97_t);
    probe_end();
    if (q97_m == NULL) {
        return;
    }
    SetForegroundWindow(q97_m);
    q97_pump(200);
    q97_vkscan();
    q97_listbox();
    q97_owners();
    q97_texts();
    if (q97_t != NULL) {
        PostMessageA(q97_t, WM_CLOSE, 0, 0);
    }
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
    DestroyWindow(q97_m);
    q97_pump(100);
}

/* ---- Q97BUTN: picture buttons ----------------------------------------------------- */

#define Q97_PICS 7

/*
 * Bodies and corners: no 3D colour, and none the inverse of another, so that a
 * focus frame's XOR over them counts as other.
 */
#define Q97_RED RGB(255, 0, 0)
#define Q97_BLUE RGB(0, 0, 255)
#define Q97_MAROON RGB(128, 0, 0)
#define Q97_DKGREEN RGB(0, 128, 0)
#define Q97_NAVY RGB(0, 0, 128)
#define Q97_OLIVE RGB(128, 128, 0)

typedef struct Q97Pic
{
    const char *name;
    DWORD style;
    long x;
    long y;
    long width;
    long height;
    int image;
} Q97Pic;

typedef struct Q97Tally
{
    DWORD count;
    RECT box;
} Q97Tally;

/* image: 1 the bitmap, 2 the icon, 0 none at all. */
static const Q97Pic q97_pics[Q97_PICS] = {
    {"bs", BS_BITMAP, 10, 10, 24, 24, 1}, {"bm", BS_BITMAP, 44, 10, 36, 36, 1},
    {"bl", BS_BITMAP, 90, 10, 64, 48, 1}, {"is", BS_ICON, 170, 10, 24, 24, 2},
    {"im", BS_ICON, 204, 10, 36, 36, 2},  {"il", BS_ICON, 250, 10, 64, 48, 2},
    {"bn", BS_BITMAP, 330, 10, 40, 30, 0},
};

static const COLORREF q97_markers[6] = {Q97_RED,     Q97_BLUE, Q97_MAROON,
                                        Q97_DKGREEN, Q97_NAVY, Q97_OLIVE};
static const char *const q97_marker_keys[6] = {"red", "blu", "mar", "dgr", "nav", "oli"};

static HWND q97_pic_windows[Q97_PICS];
static HWND q97_plain;
static HWND q97_check;
static HBITMAP q97_bmp;
static HICON q97_icon;

typedef DWORD(WINAPI *Q97ProcessVersion)(DWORD process);

static void q97_fill(HDC dc, long left, long top, long right, long bottom, COLORREF colour)
{
    RECT rect;
    HBRUSH brush = CreateSolidBrush(colour);

    SetRect(&rect, (int) left, (int) top, (int) right, (int) bottom);
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
}

/* A 32x32 picture in the screen's own format: its body, a 4x4 colour of its own at each corner. */
static HBITMAP q97_picture(COLORREF body)
{
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 32, 32);
    HGDIOBJ old;

    ReleaseDC(NULL, screen);
    if (dc == NULL || bitmap == NULL) {
        if (dc != NULL) {
            DeleteDC(dc);
        }
        return bitmap;
    }
    old = SelectObject(dc, bitmap);
    q97_fill(dc, 0, 0, 32, 32, body);
    q97_fill(dc, 0, 0, 4, 4, Q97_MAROON);
    q97_fill(dc, 28, 0, 32, 4, Q97_DKGREEN);
    q97_fill(dc, 0, 28, 4, 32, Q97_NAVY);
    q97_fill(dc, 28, 28, 32, 32, Q97_OLIVE);
    SelectObject(dc, old);
    DeleteDC(dc);
    return bitmap;
}

/* The icon: the blue picture, every pixel opaque. CreateIconIndirect copies both bitmaps. */
static HICON q97_make_icon(void)
{
    static BYTE mask_bits[128];
    ICONINFO info;
    HBITMAP colour = q97_picture(Q97_BLUE);
    HBITMAP mask = CreateBitmap(32, 32, 1, 1, mask_bits);
    HICON icon = NULL;

    if (colour != NULL && mask != NULL) {
        info.fIcon = TRUE;
        info.xHotspot = 0;
        info.yHotspot = 0;
        info.hbmMask = mask;
        info.hbmColor = colour;
        icon = CreateIconIndirect(&info);
    }
    if (colour != NULL) {
        DeleteObject(colour);
    }
    if (mask != NULL) {
        DeleteObject(mask);
    }
    return icon;
}

static const char *q97_image_label(LRESULT image)
{
    if (image == 0) {
        return "0";
    }
    if ((HANDLE) image == (HANDLE) q97_bmp) {
        return "bmp";
    }
    if ((HANDLE) image == (HANDLE) q97_icon) {
        return "icon";
    }
    return "other";
}

static void q97_set_image(const char *name, HWND button, WPARAM type, HANDLE image,
                          const char *op)
{
    LRESULT answer = SendMessageA(button, BM_SETIMAGE, type, (LPARAM) image);
    LRESULT as_bitmap = SendMessageA(button, BM_GETIMAGE, IMAGE_BITMAP, 0);
    LRESULT as_icon = SendMessageA(button, BM_GETIMAGE, IMAGE_ICON, 0);

    probe_start("img");
    probe_str("b", name);
    probe_str("op", op);
    probe_str("r", q97_image_label(answer));
    probe_str("gb", q97_image_label(as_bitmap));
    probe_str("gi", q97_image_label(as_icon));
    probe_end();
}

static void q97_tally_add(Q97Tally *tally, long x, long y)
{
    if (tally->count == 0) {
        SetRect(&tally->box, (int) x, (int) y, (int) x, (int) y);
    } else {
        if (x < tally->box.left) {
            tally->box.left = x;
        }
        if (x > tally->box.right) {
            tally->box.right = x;
        }
        if (y < tally->box.top) {
            tally->box.top = y;
        }
        if (y > tally->box.bottom) {
            tally->box.bottom = y;
        }
    }
    tally->count++;
}

/* "<count>@<left>,<top>,<right>,<bottom>", the last pixel included, or "0". */
static void q97_count_box(const char *key, const Q97Tally *tally)
{
    char text[48];
    DWORD used;

    if (tally->count == 0) {
        probe_str(key, "0");
        return;
    }
    used = q97_put_number(text, 0, (long) tally->count);
    text[used++] = '@';
    used = q97_put_number(text, used, tally->box.left);
    text[used++] = ',';
    used = q97_put_number(text, used, tally->box.top);
    text[used++] = ',';
    used = q97_put_number(text, used, tally->box.right);
    text[used++] = ',';
    used = q97_put_number(text, used, tally->box.bottom);
    probe_str(key, text);
}

/* A part of the screen in a 24-bit DIB section, as PROBESH's shots: one BitBlt, no GetPixel. */
typedef struct Q97Grab
{
    HDC screen;
    HDC memory;
    HBITMAP section;
    HGDIOBJ old;
    const BYTE *bits;
    RECT rect;
    long height;
    DWORD stride;
} Q97Grab;

static int q97_grab(Q97Grab *grab, const RECT *rect)
{
    BITMAPINFO info;
    void *bits = NULL;
    long width = rect->right - rect->left;

    probe_zero(grab, sizeof(*grab));
    grab->rect = *rect;
    grab->height = rect->bottom - rect->top;
    grab->stride = ((DWORD) width * 3 + 3) & ~3UL;
    grab->screen = GetDC(NULL);
    grab->memory = CreateCompatibleDC(grab->screen);
    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = grab->height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    info.bmiHeader.biSizeImage = grab->stride * (DWORD) grab->height;
    if (width > 0 && grab->height > 0 && grab->memory != NULL) {
        grab->section =
            CreateDIBSection(grab->screen, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    }
    if (grab->section != NULL && bits != NULL) {
        grab->old = SelectObject(grab->memory, grab->section);
        BitBlt(grab->memory, 0, 0, (int) width, (int) grab->height, grab->screen,
               (int) rect->left, (int) rect->top, SRCCOPY);
        GdiFlush();
        grab->bits = (const BYTE *) bits;
    }
    return grab->bits != NULL;
}

static void q97_grab_free(Q97Grab *grab)
{
    if (grab->old != NULL) {
        SelectObject(grab->memory, grab->old);
    }
    if (grab->section != NULL) {
        DeleteObject(grab->section);
    }
    if (grab->memory != NULL) {
        DeleteDC(grab->memory);
    }
    ReleaseDC(NULL, grab->screen);
}

/* A screen pixel the grab holds, as GetPixel would answer it; rows are kept bottom up. */
static COLORREF q97_grab_pixel(const Q97Grab *grab, long x, long y)
{
    const BYTE *at = grab->bits +
                     (DWORD) (grab->height - 1 - (y - grab->rect.top)) * grab->stride +
                     (DWORD) (x - grab->rect.left) * 3;

    return RGB(at[2], at[1], at[0]);
}

/* Every pixel of a button, against its window's corner: a CRC, and where each colour is. */
static void q97_pic_read(const char *state, const char *name, HWND button, const Q97Grab *grab)
{
    Q97Tally tallies[8];
    Q97Grab own;
    RECT rect;
    COLORREF face = GetSysColor(COLOR_BTNFACE);
    DWORD crc = 0;
    long x;
    long y;
    int kind;
    int taken = 1;

    probe_zero(tallies, sizeof(tallies));
    GetWindowRect(button, &rect);
    if (grab == NULL) {
        taken = q97_grab(&own, &rect);
        grab = &own;
    }
    if (taken && rect.left >= grab->rect.left && rect.top >= grab->rect.top &&
        rect.right <= grab->rect.right && rect.bottom <= grab->rect.bottom) {
        for (y = rect.top; y < rect.bottom; y++) {
            for (x = rect.left; x < rect.right; x++) {
                COLORREF colour = q97_grab_pixel(grab, x, y);

                crc = probe_crc32(crc, &colour, sizeof(colour));
                for (kind = 0; kind < 6 && colour != q97_markers[kind]; kind++) {
                }
                if (kind == 6) {
                    kind = colour == face ? 6 : 7;
                }
                q97_tally_add(&tallies[kind], x - rect.left, y - rect.top);
            }
        }
    } else {
        taken = 0;
    }
    if (grab == &own) {
        q97_grab_free(&own);
    }
    probe_start("pic");
    probe_str("s", state);
    probe_str("b", name);
    probe_s32("w", rect.right - rect.left);
    probe_s32("h", rect.bottom - rect.top);
    if (!taken) {
        probe_str("crc", "none");
        probe_end();
        return;
    }
    probe_hex("crc", crc);
    probe_u32("face", tallies[6].count);
    q97_count_box("oth", &tallies[7]);
    probe_end();
    probe_start("pic2");
    probe_str("s", state);
    probe_str("b", name);
    for (kind = 0; kind < 3; kind++) {
        q97_count_box(q97_marker_keys[kind], &tallies[kind]);
    }
    probe_end();
    probe_start("pic3");
    probe_str("s", state);
    probe_str("b", name);
    for (kind = 3; kind < 6; kind++) {
        q97_count_box(q97_marker_keys[kind], &tallies[kind]);
    }
    probe_end();
}

/* Every picture button, from one grab of the window holding them. */
static void q97_pics_read(const char *state)
{
    Q97Grab grab;
    RECT rect;
    DWORD index;
    int taken;

    GetWindowRect(q97_m, &rect);
    taken = q97_grab(&grab, &rect);
    for (index = 0; index < Q97_PICS; index++) {
        if (q97_pic_windows[index] != NULL) {
            q97_pic_read(state, q97_pics[index].name, q97_pic_windows[index],
                         taken ? &grab : NULL);
        }
    }
    q97_grab_free(&grab);
}

static void q97_redraw_read(const char *op, const char *name, HWND button)
{
    InvalidateRect(button, NULL, TRUE);
    UpdateWindow(button);
    q97_pump(100);
    q97_pic_read(op, name, button, NULL);
}

/* The process's expected version as Windows 95 sees it, and as the header says. */
static void q97_version_line(void)
{
    HMODULE kernel = GetModuleHandleA("KERNEL32.DLL");
    Q97ProcessVersion version =
        kernel != NULL ? (Q97ProcessVersion) GetProcAddress(kernel, "GetProcessVersion") : NULL;
    const BYTE *image = (const BYTE *) q97_instance;
    const BYTE *header = image + *(const DWORD *) (image + 0x3C);
    WORD major = *(const WORD *) (header + 24 + 48);
    WORD minor = *(const WORD *) (header + 24 + 50);

    probe_start("ver");
    probe_u32("sub_major", major);
    probe_u32("sub_minor", minor);
    if (version != NULL) {
        probe_hex("pv", version(0));
    } else {
        probe_str("pv", "none");
    }
    probe_end();
}

static void q97_buttons(void)
{
    DWORD index;
    HWND button;

    q97_m = CreateWindowExA(0, Q97_MAIN_CLASS, "Q97 buttons", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20,
                            20, 440, 220, NULL, NULL, q97_instance, NULL);
    q97_bmp = q97_picture(Q97_RED);
    q97_icon = q97_make_icon();
    q97_version_line();
    probe_start("pics");
    probe_set("m", q97_m);
    probe_set("bmp", q97_bmp);
    probe_set("icon", q97_icon);
    probe_hex("face", GetSysColor(COLOR_BTNFACE));
    probe_end();
    probe_check(q97_m != NULL, "window");
    if (q97_m == NULL) {
        return;
    }
    q97_phase("made");
    for (index = 0; index < Q97_PICS; index++) {
        q97_pic_windows[index] = CreateWindowExA(
            0, "BUTTON", "Pic",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON | q97_pics[index].style,
            (int) q97_pics[index].x, (int) q97_pics[index].y, (int) q97_pics[index].width,
            (int) q97_pics[index].height, q97_m, (HMENU) (200 + index), q97_instance, NULL);
        button = q97_pic_windows[index];
        if (button == NULL) {
            continue;
        }
        if (q97_pics[index].image == 1) {
            q97_set_image(q97_pics[index].name, button, IMAGE_BITMAP, q97_bmp, "set");
        } else if (q97_pics[index].image == 2) {
            q97_set_image(q97_pics[index].name, button, IMAGE_ICON, q97_icon, "set");
        }
    }
    q97_plain =
        CreateWindowExA(0, "BUTTON", "Plain", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                        10, 90, 75, 23, q97_m, (HMENU) 300, q97_instance, NULL);
    q97_check =
        CreateWindowExA(0, "BUTTON", "Check", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                        100, 90, 100, 20, q97_m, (HMENU) 301, q97_instance, NULL);
    probe_start("made");
    probe_set("plain", q97_plain);
    probe_set("check", q97_check);
    probe_hex("st_bs", q97_pic_windows[0] != NULL
                           ? (DWORD) GetWindowLongA(q97_pic_windows[0], GWL_STYLE)
                           : 0);
    probe_hex("st_is", q97_pic_windows[3] != NULL
                           ? (DWORD) GetWindowLongA(q97_pic_windows[3], GWL_STYLE)
                           : 0);
    probe_end();
    SetForegroundWindow(q97_m);
    SetFocus(q97_m);
    probe_in_park();
    q97_pump(300);

    q97_phase("rest");
    q97_pics_read("rest");
    probe_shot("Q97B1", 0);

    q97_phase("push");
    for (index = 0; index < Q97_PICS; index++) {
        if (q97_pic_windows[index] != NULL) {
            SendMessageA(q97_pic_windows[index], BM_SETSTATE, TRUE, 0);
        }
    }
    q97_pump(200);
    q97_pics_read("push");
    probe_shot("Q97B2", 0);
    for (index = 0; index < Q97_PICS; index++) {
        if (q97_pic_windows[index] != NULL) {
            SendMessageA(q97_pic_windows[index], BM_SETSTATE, FALSE, 0);
        }
    }
    q97_pump(100);

    q97_phase("focus");
    for (index = 0; index < Q97_PICS; index++) {
        if (q97_pic_windows[index] != NULL) {
            SetFocus(q97_pic_windows[index]);
            q97_pump(150);
            q97_pic_read("focus", q97_pics[index].name, q97_pic_windows[index], NULL);
        }
    }
    SetFocus(q97_m);
    q97_pump(100);

    q97_phase("off");
    for (index = 0; index < Q97_PICS; index++) {
        if (q97_pic_windows[index] != NULL) {
            EnableWindow(q97_pic_windows[index], FALSE);
        }
    }
    q97_pump(200);
    q97_pics_read("off");
    if (q97_pic_windows[1] != NULL) {
        probe_px_window("bm_off", q97_pic_windows[1]);
    }
    if (q97_pic_windows[4] != NULL) {
        probe_px_window("im_off", q97_pic_windows[4]);
    }
    probe_shot("Q97B3", 0);
    for (index = 0; index < Q97_PICS; index++) {
        if (q97_pic_windows[index] != NULL) {
            EnableWindow(q97_pic_windows[index], TRUE);
        }
    }
    q97_pump(100);

    q97_phase("wrong");
    if (q97_pic_windows[2] != NULL) {
        q97_set_image("bl", q97_pic_windows[2], IMAGE_ICON, q97_icon, "icon");
        q97_redraw_read("bl_icon", "bl", q97_pic_windows[2]);
        q97_set_image("bl", q97_pic_windows[2], 3, q97_bmp, "type3");
        q97_set_image("bl", q97_pic_windows[2], IMAGE_BITMAP, NULL, "null");
        q97_redraw_read("bl_null", "bl", q97_pic_windows[2]);
    }
    if (q97_pic_windows[5] != NULL) {
        q97_set_image("il", q97_pic_windows[5], IMAGE_BITMAP, q97_bmp, "bitmap");
        q97_redraw_read("il_bmp", "il", q97_pic_windows[5]);
    }
    if (q97_plain != NULL) {
        q97_pic_read("pl_rest", "pl", q97_plain, NULL);
        q97_set_image("pl", q97_plain, IMAGE_BITMAP, q97_bmp, "bitmap");
        q97_redraw_read("pl_bmp", "pl", q97_plain);
        q97_set_image("pl", q97_plain, IMAGE_ICON, q97_icon, "icon");
        q97_redraw_read("pl_icon", "pl", q97_plain);
    }
    if (q97_check != NULL) {
        q97_pic_read("ck_rest", "ck", q97_check, NULL);
        q97_set_image("ck", q97_check, IMAGE_BITMAP, q97_bmp, "bitmap");
        q97_redraw_read("ck_bmp", "ck", q97_check);
        q97_set_image("ck", q97_check, IMAGE_ICON, q97_icon, "icon");
        q97_redraw_read("ck_icon", "ck", q97_check);
    }
    probe_shot("Q97B4", 0);
    DestroyWindow(q97_m);
    q97_pump(100);
    if (q97_bmp != NULL) {
        DeleteObject(q97_bmp);
    }
    if (q97_icon != NULL) {
        DestroyIcon(q97_icon);
    }
}

/* ---- Q97EDIT: an edit scrolled sideways ---------------------------------------------- */

static const char q97_typed[] = "abcdefghijklmnopqrstuvwxyz0123456789abcd";

static HWND q97_e1;
static HWND q97_e2;

static void q97_tag(char *out, const char *prefix, DWORD number)
{
    DWORD used = (DWORD) lstrlenA(prefix);

    lstrcpyA(out, prefix);
    q97_put_number(out, used, (long) number);
}

static void q97_pos(const char *key, DWORD answer)
{
    if (answer == 0xFFFFFFFFUL) {
        probe_str(key, "none");
    } else {
        probe_s32(key, (long) (short) LOWORD(answer));
    }
}

/*
 * Where the edit stands: its length, selection, first visible character
 * (EM_GETFIRSTVISIBLELINE answers that for a single line), the caret's x, the
 * x of the first character and of the one before the caret, and which
 * character is at the left edge.
 */
static void q97_edit_state(HWND edit, const char *tag)
{
    LRESULT length = SendMessageA(edit, WM_GETTEXTLENGTH, 0, 0);
    DWORD selection = (DWORD) SendMessageA(edit, EM_GETSEL, 0, 0);
    LRESULT first = SendMessageA(edit, EM_GETFIRSTVISIBLELINE, 0, 0);
    DWORD end = HIWORD(selection);
    DWORD at0 = (DWORD) SendMessageA(edit, EM_POSFROMCHAR, 0, 0);
    DWORD before = (DWORD) SendMessageA(edit, EM_POSFROMCHAR, end > 0 ? end - 1 : 0, 0);
    DWORD left = (DWORD) SendMessageA(edit, EM_CHARFROMPOS, 0, MAKELPARAM(2, 8));
    POINT caret;

    caret.x = -1;
    caret.y = -1;
    GetCaretPos(&caret);
    probe_start("es");
    probe_str("at", tag);
    probe_s32("len", (long) length);
    probe_u32("s", LOWORD(selection));
    probe_u32("e", end);
    probe_s32("fv", (long) first);
    probe_s32("cx", caret.x);
    q97_pos("p0", at0);
    q97_pos("pb", before);
    probe_s32("cf", (long) (short) LOWORD(left));
    probe_end();
}

static void q97_edit_key(BYTE vk, const char *tag)
{
    probe_in_key(vk);
    q97_pump(Q97_KEY_MS);
    q97_edit_state(q97_e1, tag);
}

static BYTE q97_vk_of(char value)
{
    return value >= 'a' && value <= 'z' ? (BYTE) (value - 'a' + 'A') : (BYTE) value;
}

/* The text's ink in the client, the caret hidden so that its blink is not read. */
static void q97_edit_ink(HWND edit, const char *name, int rows)
{
    RECT client;
    POINT origin;
    HDC screen;

    HideCaret(edit);
    q97_pump(50);
    GetClientRect(edit, &client);
    origin.x = 0;
    origin.y = 0;
    ClientToScreen(edit, &origin);
    client.left += origin.x;
    client.right += origin.x;
    client.top += origin.y;
    client.bottom += origin.y;
    screen = GetDC(NULL);
    probe_px_ink(name, screen, &client, GetSysColor(COLOR_WINDOW));
    ReleaseDC(NULL, screen);
    if (rows) {
        probe_px_client(name, edit, 0, 0, client.right - client.left, client.bottom - client.top);
    }
    ShowCaret(edit);
}

static void q97_edit(void)
{
    static char lengths[100];
    static const char *const keys[4] = {"v0", "v1", "v2", "v3"};
    HFONT font = (HFONT) GetStockObject(DEFAULT_GUI_FONT);
    RECT client;
    char tag[16];
    char field[24];
    DWORD index;
    DWORD length;

    q97_m = CreateWindowExA(0, Q97_MAIN_CLASS, "Q97 edit", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20,
                            300, 160, NULL, NULL, q97_instance, NULL);
    q97_e1 = q97_m != NULL
                 ? CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "",
                                   WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 10, 10, 120,
                                   21, q97_m, (HMENU) 101, q97_instance, NULL)
                 : NULL;
    q97_e2 = q97_m != NULL
                 ? CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                   10, 50, 120, 21, q97_m, (HMENU) 102, q97_instance, NULL)
                 : NULL;
    probe_check(q97_e1 != NULL && q97_e2 != NULL, "edits");
    if (q97_e1 == NULL || q97_e2 == NULL) {
        return;
    }
    if (font != NULL) {
        SendMessageA(q97_e1, WM_SETFONT, (WPARAM) font, TRUE);
        SendMessageA(q97_e2, WM_SETFONT, (WPARAM) font, TRUE);
    }
    GetClientRect(q97_e1, &client);
    probe_start("edit");
    probe_set("font", font);
    probe_hex("margins", (DWORD) SendMessageA(q97_e1, EM_GETMARGINS, 0, 0));
    probe_rect("client", &client);
    probe_hex("st", (DWORD) GetWindowLongA(q97_e1, GWL_STYLE));
    probe_end();
    SetForegroundWindow(q97_m);
    SetFocus(q97_e1);
    probe_in_park();
    q97_pump(150);

    q97_phase("type");
    q97_edit_state(q97_e1, "focus");
    for (index = 0; q97_typed[index] != '\0'; index++) {
        q97_tag(tag, "t", index + 1);
        q97_edit_key(q97_vk_of(q97_typed[index]), tag);
    }
    q97_edit_ink(q97_e1, "typed", 1);
    probe_shot("Q97E1", 0);

    q97_phase("ends");
    q97_edit_key(VK_HOME, "home");
    q97_edit_ink(q97_e1, "home", 0);
    probe_shot("Q97E2", 0);
    q97_edit_key(VK_END, "end");
    q97_edit_ink(q97_e1, "end", 0);

    q97_phase("left");
    for (index = 1; index <= 25 && !q97_late("left"); index++) {
        q97_tag(tag, "l", index);
        q97_edit_key(VK_LEFT, tag);
    }
    q97_phase("right");
    q97_edit_key(VK_HOME, "home2");
    for (index = 1; index <= 25 && !q97_late("right"); index++) {
        q97_tag(tag, "r", index);
        q97_edit_key(VK_RIGHT, tag);
    }
    q97_phase("back");
    q97_edit_key(VK_END, "end2");
    for (index = 1; index <= 10 && !q97_late("back"); index++) {
        q97_tag(tag, "b", index);
        q97_edit_key(VK_BACK, tag);
    }

    q97_phase("set");
    SetWindowTextA(q97_e1, q97_typed);
    q97_pump(50);
    q97_edit_state(q97_e1, "settext");
    SendMessageA(q97_e1, EM_SETSEL, 40, 40);
    q97_pump(50);
    q97_edit_state(q97_e1, "setsel");
    SendMessageA(q97_e1, EM_SCROLLCARET, 0, 0);
    q97_pump(50);
    q97_edit_state(q97_e1, "scroll");

    q97_phase("narrow");
    if (!q97_late("narrow")) {
        SetFocus(q97_e2);
        q97_pump(100);
        for (index = 0; q97_typed[index] != '\0'; index++) {
            probe_in_key(q97_vk_of(q97_typed[index]));
            q97_pump(Q97_KEY_MS);
            length = (DWORD) SendMessageA(q97_e2, WM_GETTEXTLENGTH, 0, 0);
            lengths[index * 2] = (char) ('0' + (length / 10) % 10);
            lengths[index * 2 + 1] = (char) ('0' + length % 10);
        }
        probe_start("e2");
        for (index = 0; index < 4; index++) {
            DWORD at;

            for (at = 0; at < 20; at++) {
                field[at] = lengths[index * 20 + at];
            }
            field[20] = '\0';
            probe_str(keys[index], field);
        }
        probe_end();
        q97_edit_state(q97_e2, "n40");
        q97_edit_ink(q97_e2, "narrow", 1);
        probe_shot("Q97E3", 0);
    }
    DestroyWindow(q97_m);
    q97_pump(100);
}

/* ---- the WaitForInputIdle children ------------------------------------------------- */

static DWORD q97_kid_kind;
static DWORD q97_kid_main;

/* THREADGET's second thread: the process's only USER calls, a hidden window, then GetMessage. */
static DWORD WINAPI q97_kid_thread(LPVOID parameter)
{
    MSG message;
    HWND window;

    (void) parameter;
    q97_register(Q97_KID_CLASS, DefWindowProcA, COLOR_WINDOW);
    window = CreateWindowExA(0, Q97_KID_CLASS, "Q97 kid 2", WS_OVERLAPPEDWINDOW, 0, 0, 120, 60,
                             NULL, NULL, q97_instance, NULL);
    q97_share->kid.window = (DWORD) window;
    q97_share->kid.t_get = GetTickCount();
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return 0;
}

static void q97_kid_arguments(char *out, DWORD kind)
{
    lstrcpyA(out, Q97_KID " 0");
    out[lstrlenA(out) - 1] = "0123456789ABCDEF"[kind & 0xF];
}

/* A message box of this child's, told IDCANCEL (its lone OK button) 1.5 s on. */
static int CALLBACK q97_kid_box_tick(HWND window, UINT message, UINT id, DWORD time)
{
    HWND box;

    (void) window;
    (void) message;
    (void) id;
    (void) time;
    box = q97_thread_box(GetCurrentThreadId(), NULL);
    if (box != NULL) {
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
    }
    return 0;
}

/* Ends the child when told or past its life; a box left up is closed, the foreground given. */
static DWORD WINAPI q97_kid_watch(LPVOID parameter)
{
    DWORD start = GetTickCount();
    HWND box;

    (void) parameter;
    for (;;) {
        Sleep(20);
        if (q97_share->stop != 0) {
            ExitProcess(Q97_CODE | 0x100 | q97_kid_kind);
        }
        if (q97_kid_kind == Q97_KID_BOXGET && q97_share->kid.t_boxed == 0 &&
            GetTickCount() - start >= 4000) {
            box = q97_thread_box(q97_kid_main, NULL);
            if (box != NULL) {
                PostMessageA(box, WM_CLOSE, 0, 0);
            }
        }
        if (GetTickCount() - start >= Q97_KID_LIFE_MS) {
            q97_give_back();
            Sleep(100);
            ExitProcess(Q97_CODE | 0x200 | q97_kid_kind);
        }
    }
}

static void q97_kid_peek(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    while (ms == 0 || GetTickCount() - start < ms) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        Sleep(10);
    }
}

/* Busy as a program that computes: in bursts, yielding a little, never asking for a message. */
static void q97_kid_busy(DWORD ms)
{
    volatile DWORD spin = 0;
    DWORD start = GetTickCount();
    DWORD burst;

    while (ms == 0 || GetTickCount() - start < ms) {
        burst = GetTickCount();
        while (GetTickCount() - burst < 15) {
            spin++;
        }
        Sleep(5);
    }
}

/*
 * A target: a hidden window (but NOWIN), what its kind does, then GetMessage
 * until it is ended; THREADGET leaves GetMessage to a second thread.
 */
static void q97_kid(void)
{
    DWORD kind = probe_argument_hex(Q97_KID);
    DWORD start = GetTickCount();
    HANDLE watch;
    HWND window = NULL;
    MSG message;
    UINT timer;
    DWORD id;

    if (kind == Q97_KID_EXIT) {
        ExitProcess(Q97_CODE | 0x500);
    }
    q97_share = (Q97Share *) q97_map(Q97_SHARE_NAME, Q97_SHARE_SIZE);
    if (q97_share == NULL) {
        ExitProcess(Q97_CODE | 0x5EF);
    }
    q97_kid_kind = kind;
    q97_kid_main = GetCurrentThreadId();
    q97_share->kid.kind = kind;
    q97_share->kid.t_start = start;
    watch = CreateThread(NULL, 0, q97_kid_watch, NULL, 0, &id);
    if (watch != NULL) {
        CloseHandle(watch);
    }
    if (kind == Q97_KID_THREADGET) {
        watch = CreateThread(NULL, 0, q97_kid_thread, NULL, 0, &id);
        if (watch != NULL) {
            CloseHandle(watch);
        }
        /* The first thread never calls USER at all; the watch ends the process. */
        for (;;) {
            Sleep(20);
        }
    }
    if (kind != Q97_KID_NOWIN) {
        q97_register(Q97_KID_CLASS, DefWindowProcA, COLOR_WINDOW);
    }
    if (kind != Q97_KID_NOWIN) {
        window = CreateWindowExA(0, Q97_KID_CLASS, "Q97 kid", WS_OVERLAPPEDWINDOW, 0, 0, 120, 60,
                                 NULL, NULL, q97_instance, NULL);
        q97_share->kid.window = (DWORD) window;
    }
    switch (kind) {
    case Q97_KID_LATE:
        Sleep(Q97_LATE_GET_MS);
        break;
    case Q97_KID_PEEK:
        q97_kid_peek(0);
        break;
    case Q97_KID_BUSY:
        q97_kid_busy(0);
        break;
    case Q97_KID_PEEKGET:
        q97_kid_peek(Q97_THEN_GET_MS);
        break;
    case Q97_KID_BUSYGET:
        q97_kid_busy(Q97_THEN_GET_MS);
        break;
    case Q97_KID_BOXGET:
        q97_share->kid.t_box = GetTickCount();
        timer = SetTimer(NULL, 0, Q97_THEN_GET_MS, (TIMERPROC) q97_kid_box_tick);
        MessageBoxA(NULL, "Q97 kid", "Q97 kid", MB_OK);
        if (timer != 0) {
            KillTimer(NULL, timer);
        }
        q97_share->kid.t_boxed = GetTickCount();
        break;
    default:
        break;
    }
    q97_share->kid.t_get = GetTickCount();
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    if (window != NULL) {
        DestroyWindow(window);
    }
    ExitProcess(Q97_CODE | 0x300 | kind);
}

/*
 * Tells a child to end and waits for it; past 3 s the foreground is given
 * back and it is killed. The waiting child never pumps: a PeekMessageA of its
 * own could count as its own idleness, which its last case asks about.
 */
static DWORD q97_kid_end(PROCESS_INFORMATION *process, volatile LONG *stop, int pump)
{
    DWORD code = 0;
    DWORD start = GetTickCount();

    *stop = 1;
    while (WaitForSingleObject(process->hProcess, 20) != WAIT_OBJECT_0) {
        if (pump) {
            q97_pump(0);
        }
        if (GetTickCount() - start >= 3000) {
            q97_give_back();
            Sleep(50);
            TerminateProcess(process->hProcess, 0xDEAD);
            WaitForSingleObject(process->hProcess, 2000);
            break;
        }
    }
    GetExitCodeProcess(process->hProcess, &code);
    CloseHandle(process->hThread);
    CloseHandle(process->hProcess);
    *stop = 0;
    return code;
}

/* ---- /q97wait: the cases that might not come back, made by a child ---- */

static HANDLE q97_sleeper_go;

static DWORD WINAPI q97_wait_guard(LPVOID parameter)
{
    (void) parameter;
    Sleep(Q97_WAIT_LIMIT_MS);
    q97_share->stop = 1;
    q97_con->stop = 1;
    Sleep(500);
    ExitProcess(Q97_CODE | 0xBDD);
    return 0;
}

static DWORD WINAPI q97_sleeper(LPVOID parameter)
{
    (void) parameter;
    WaitForSingleObject(q97_sleeper_go, 3000);
    return 0;
}

static void q97_wait_call(DWORD slot, HANDLE handle, DWORD timeout)
{
    Q97Slot *one = &q97_share->slots[slot];
    DWORD start;

    q97_share->wait_at = slot + 1;
    one->called = 1;
    q97_arm();
    start = GetTickCount();
    one->answer = WaitForInputIdle(handle, timeout);
    one->error = GetLastError();
    one->elapsed = GetTickCount() - start;
    one->done = 1;
}

static void q97_wait_kid(DWORD slot, DWORD kind)
{
    Q97Slot *one = &q97_share->slots[slot];
    PROCESS_INFORMATION process;
    char arguments[24];

    q97_share->stop = 0;
    probe_zero(&q97_share->kid, sizeof(q97_share->kid));
    q97_kid_arguments(arguments, kind);
    if (!probe_spawn_self(arguments, &process)) {
        return;
    }
    one->made = 1;
    one->gone = (DWORD) (WaitForSingleObject(process.hProcess, 0) == WAIT_OBJECT_0);
    q97_wait_call(slot, process.hProcess, Q97_WAIT_MS);
    one->after = (DWORD) (q97_share->kid.t_get != 0);
    one->code = q97_kid_end(&process, &q97_share->stop, 0);
}

/* Q97CUI.EXE, a console program of KERNEL32 alone; the parent looks for its window meanwhile. */
static void q97_wait_con(DWORD slot, DWORD number)
{
    static char path[MAX_PATH + 16];
    static char command[MAX_PATH + 48];
    Q97Slot *one = &q97_share->slots[slot];
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    DWORD used;
    DWORD start;

    lstrcpyA(path, q97_bin);
    lstrcatA(path, "\\" Q97_CUI);
    lstrcpyA(command, "\"");
    lstrcatA(command, path);
    lstrcatA(command, "\" " Q97_CON " 0");
    used = (DWORD) lstrlenA(command);
    command[used - 1] = (char) ('0' + number);
    q97_con->stop = 0;
    q97_con->up[number] = 0;
    probe_zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    probe_zero(&process, sizeof(process));
    q97_arm();
    if (!CreateProcessA(path, command, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process)) {
        one->error = GetLastError();
        return;
    }
    one->made = 1;
    one->gone = (DWORD) (WaitForSingleObject(process.hProcess, 0) == WAIT_OBJECT_0);
    q97_wait_call(slot, process.hProcess, Q97_WAIT_MS);
    one->after = q97_con->up[number];
    start = GetTickCount();
    while (GetTickCount() - start < 3000 && q97_con->up[number] == 0) {
        Sleep(20);
    }
    Sleep(600);
    one->code = q97_kid_end(&process, &q97_con->stop, 0);
}

static void q97_wait_thread(DWORD slot)
{
    Q97Slot *one = &q97_share->slots[slot];
    HANDLE thread;
    DWORD id;

    q97_sleeper_go = CreateEventA(NULL, TRUE, FALSE, NULL);
    thread = q97_sleeper_go != NULL ? CreateThread(NULL, 0, q97_sleeper, NULL, 0, &id) : NULL;
    if (thread == NULL) {
        return;
    }
    one->made = 1;
    q97_wait_call(slot, thread, Q97_HANDLE_MS);
    SetEvent(q97_sleeper_go);
    WaitForSingleObject(thread, 3000);
    CloseHandle(thread);
    CloseHandle(q97_sleeper_go);
}

static void q97_wait_event(DWORD slot, BOOL signalled)
{
    Q97Slot *one = &q97_share->slots[slot];
    HANDLE event = CreateEventA(NULL, TRUE, signalled, NULL);

    if (event == NULL) {
        return;
    }
    one->made = 1;
    q97_wait_call(slot, event, Q97_HANDLE_MS);
    one->after = (DWORD) (WaitForSingleObject(event, 0) == WAIT_OBJECT_0);
    CloseHandle(event);
}

static void q97_wait_handle(DWORD slot, HANDLE handle)
{
    q97_share->slots[slot].made = 1;
    q97_wait_call(slot, handle, Q97_HANDLE_MS);
}

/* A child at GetMessage whose handle was closed before the call; it is ended through the block. */
static void q97_wait_closed(DWORD slot)
{
    Q97Slot *one = &q97_share->slots[slot];
    PROCESS_INFORMATION process;
    char arguments[24];
    HANDLE closed;

    q97_share->stop = 0;
    probe_zero(&q97_share->kid, sizeof(q97_share->kid));
    q97_kid_arguments(arguments, Q97_KID_GET);
    if (!probe_spawn_self(arguments, &process)) {
        return;
    }
    one->made = 1;
    Sleep(300);
    closed = process.hProcess;
    CloseHandle(process.hProcess);
    q97_wait_call(slot, closed, Q97_HANDLE_MS);
    q97_share->stop = 1;
    one->after = (DWORD) (WaitForSingleObject(process.hThread, 3000) == WAIT_OBJECT_0);
    CloseHandle(process.hThread);
    q97_share->stop = 0;
}

static void q97_waiter(void)
{
    HANDLE guard;
    DWORD id;

    q97_share = (Q97Share *) q97_map(Q97_SHARE_NAME, Q97_SHARE_SIZE);
    q97_con = (Q97Con *) q97_map(Q97_CON_NAME, Q97_CON_SIZE);
    if (q97_share == NULL || q97_con == NULL) {
        ExitProcess(Q97_CODE | 0xBEF);
    }
    guard = CreateThread(NULL, 0, q97_wait_guard, NULL, 0, &id);
    if (guard != NULL) {
        CloseHandle(guard);
    }
    q97_wait_kid(0, Q97_KID_BUSY);
    q97_wait_kid(1, Q97_KID_BUSY);
    q97_wait_kid(2, Q97_KID_PEEK);
    q97_wait_kid(3, Q97_KID_PEEK);
    q97_wait_kid(4, Q97_KID_THREADGET);
    q97_wait_kid(5, Q97_KID_THREADGET);
    q97_wait_kid(6, Q97_KID_EXIT);
    q97_wait_kid(7, Q97_KID_EXIT);
    q97_wait_con(8, 1);
    q97_wait_con(9, 2);
    q97_wait_thread(10);
    q97_wait_event(11, FALSE);
    q97_wait_event(12, TRUE);
    q97_wait_handle(13, NULL);
    q97_wait_closed(14);
    q97_wait_handle(15, GetCurrentProcess());
    q97_share->wait_done = 1;
    ExitProcess(Q97_CODE | 0xB0);
}

/* ---- /q97alloc: a console made on a second thread ---- */

static HANDLE q97_alloc_made;
static HANDLE q97_alloc_go;
static HWND q97_alloc_window;
static volatile DWORD q97_alloc_second;
static DWORD q97_alloc_first;

static DWORD q97_alloc_relation(DWORD thread)
{
    if (thread == 0) {
        return 0;
    }
    if (thread == q97_alloc_second) {
        return 1;
    }
    if (thread == q97_alloc_first) {
        return 2;
    }
    return 3;
}

static void q97_alloc_ask(DWORD index)
{
    DWORD pid = 0;
    DWORD tid = q97_alloc_window != NULL ? GetWindowThreadProcessId(q97_alloc_window, &pid) : 0;

    q97_share->alloc_tid[index] = q97_alloc_relation(tid);
    q97_share->alloc_pid[index] = pid == 0 ? 0 : (pid == GetCurrentProcessId() ? 1 : 2);
}

static DWORD WINAPI q97_alloc_thread(LPVOID parameter)
{
    (void) parameter;
    q97_alloc_second = GetCurrentThreadId();
    q97_arm();
    q97_share->alloc_r = (DWORD) (AllocConsole() != 0);
    q97_share->alloc_error = GetLastError();
    SetConsoleTitleA("Q97 alloc");
    q97_alloc_window = FindWindowA(NULL, "Q97 alloc");
    q97_share->alloc_found = (DWORD) (q97_alloc_window != NULL);
    q97_alloc_ask(0);
    SetEvent(q97_alloc_made);
    WaitForSingleObject(q97_alloc_go, 5000);
    return 0;
}

static void q97_alloc_child(void)
{
    HANDLE thread;
    DWORD id;

    q97_share = (Q97Share *) q97_map(Q97_SHARE_NAME, Q97_SHARE_SIZE);
    q97_alloc_made = CreateEventA(NULL, TRUE, FALSE, NULL);
    q97_alloc_go = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (q97_share == NULL || q97_alloc_made == NULL || q97_alloc_go == NULL) {
        ExitProcess(Q97_CODE | 0xAEF);
    }
    q97_alloc_first = GetCurrentThreadId();
    thread = CreateThread(NULL, 0, q97_alloc_thread, NULL, 0, &id);
    if (thread == NULL) {
        ExitProcess(Q97_CODE | 0xAEE);
    }
    WaitForSingleObject(q97_alloc_made, 6000);
    q97_alloc_ask(1);
    SetEvent(q97_alloc_go);
    WaitForSingleObject(thread, 3000);
    CloseHandle(thread);
    Sleep(100);
    q97_share->alloc_alive = (DWORD) (q97_alloc_window != NULL && IsWindow(q97_alloc_window));
    q97_alloc_ask(2);
    q97_give_back();
    Sleep(150);
    q97_share->alloc_free = (DWORD) (FreeConsole() != 0);
    Sleep(300);
    q97_share->alloc_gone = (DWORD) (q97_alloc_window != NULL && !IsWindow(q97_alloc_window));
    q97_share->alloc_done = 1;
    ExitProcess(Q97_CODE | 0xA0);
}

/* ---- Q97IDLE ---------------------------------------------------------------------- */

static const char *const q97_wait_names[Q97_WAIT_CASES] = {
    "busy", "busy", "peek",   "peek",   "tget",   "tget", "exit",   "exit",
    "con",  "con",  "thread", "event0", "event1", "null", "closed", "self"};
static const DWORD q97_wait_runs[Q97_WAIT_CASES] = {1, 2, 1, 2, 1, 2, 1, 2,
                                                    1, 2, 1, 1, 1, 1, 1, 1};

/* What this program saw of each console's window: found, its class, its thread and process. */
static DWORD q97_con_seen[3];
static DWORD q97_con_tty[3];
static DWORD q97_con_tid[3];
static DWORD q97_con_pid[3];

static void q97_con_title(char *out, DWORD number)
{
    lstrcpyA(out, "Q97 con 0");
    out[8] = (char) ('0' + number);
}

static void q97_con_look(DWORD number)
{
    char title[16];
    HWND window;
    DWORD pid = 0;

    if (q97_con_seen[number]) {
        return;
    }
    q97_con_title(title, number);
    window = FindWindowA(NULL, title);
    if (window == NULL) {
        return;
    }
    q97_con_seen[number] = 1;
    q97_con_tty[number] = (DWORD) q97_class_is(window, "tty");
    q97_con_tid[number] = GetWindowThreadProcessId(window, &pid);
    q97_con_pid[number] = pid;
}

static const char *q97_thread_relation(DWORD tid, DWORD main)
{
    if (tid == 0) {
        return "zero";
    }
    return tid == main ? "main" : "other";
}

/* Children at GetMessage at once and after 2 s, asked from here with finite timeouts. */
static void q97_idle_direct(const char *name, DWORD kind, DWORD run)
{
    PROCESS_INFORMATION process;
    char arguments[24];
    DWORD spawn;
    DWORD start;
    DWORD answer;
    DWORD error;
    DWORD elapsed;
    DWORD code;

    q97_share->stop = 0;
    probe_zero(&q97_share->kid, sizeof(q97_share->kid));
    q97_kid_arguments(arguments, kind);
    spawn = GetTickCount();
    if (!probe_spawn_self(arguments, &process)) {
        probe_start("wfi");
        probe_str("c", name);
        probe_u32("n", run);
        probe_str("r", "nospawn");
        probe_end();
        return;
    }
    if (kind == Q97_KID_LATE) {
        q97_arm();
        start = GetTickCount();
        answer = WaitForInputIdle(process.hProcess, 500);
        error = GetLastError();
        elapsed = GetTickCount() - start;
        probe_start("wfi");
        probe_str("c", "late_500");
        probe_u32("n", run);
        probe_hex("r", answer);
        q97_error_value(error);
        probe_u32("el", elapsed);
        q97_moment("getat", q97_share->kid.t_get, spawn);
        probe_end();
    }
    q97_arm();
    start = GetTickCount();
    answer = WaitForInputIdle(process.hProcess, 5000);
    error = GetLastError();
    elapsed = GetTickCount() - start;
    probe_start("wfi");
    probe_str("c", name);
    probe_u32("n", run);
    probe_hex("r", answer);
    q97_error_value(error);
    probe_u32("el", elapsed);
    probe_u32("since", GetTickCount() - spawn);
    q97_moment("getat", q97_share->kid.t_get, spawn);
    probe_end();
    q97_arm();
    start = GetTickCount();
    answer = WaitForInputIdle(process.hProcess, 5000);
    error = GetLastError();
    elapsed = GetTickCount() - start;
    code = q97_kid_end(&process, &q97_share->stop, 1);
    probe_start("wfi");
    probe_str("c", "again");
    probe_u32("n", run);
    probe_hex("r", answer);
    q97_error_value(error);
    probe_u32("el", elapsed);
    probe_hex("code", code);
    probe_end();
}

static void q97_idle_waiter(void)
{
    PROCESS_INFORMATION process;
    DWORD start;
    DWORD code = 0;
    DWORD index;
    DWORD killed = 0;
    const Q97Slot *one;

    probe_zero(q97_share->slots, sizeof(q97_share->slots));
    q97_share->wait_at = 0;
    q97_share->wait_done = 0;
    probe_zero(q97_con, sizeof(*q97_con));
    if (!probe_spawn_self(Q97_WAIT, &process)) {
        probe_start("waiter");
        probe_str("r", "nospawn");
        probe_end();
        return;
    }
    start = GetTickCount();
    while (WaitForSingleObject(process.hProcess, 20) != WAIT_OBJECT_0) {
        q97_pump(0);
        q97_con_look(1);
        q97_con_look(2);
        if (GetTickCount() - start >= Q97_WAIT_LIMIT_MS + 3000) {
            q97_share->stop = 1;
            q97_con->stop = 1;
            q97_give_back();
            q97_pump(100);
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, 3000);
            killed = 1;
            break;
        }
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    q97_pump(300);
    probe_start("waiter");
    probe_hex("code", code);
    probe_u32("killed", killed);
    probe_u32("at", q97_share->wait_at);
    probe_u32("done", q97_share->wait_done);
    probe_end();
    for (index = 0; index < Q97_WAIT_CASES; index++) {
        one = &q97_share->slots[index];
        probe_start("wfw");
        probe_str("c", q97_wait_names[index]);
        probe_u32("n", q97_wait_runs[index]);
        probe_u32("made", one->made);
        probe_u32("done", one->done);
        if (one->done) {
            probe_hex("r", one->answer);
            q97_error_value(one->error);
            probe_u32("el", one->elapsed);
        } else if (!one->made && one->error != 0) {
            q97_error_value(one->error);
        }
        probe_u32("gone", one->gone);
        probe_u32("after", one->after);
        probe_hex("code", one->code);
        probe_end();
    }
    for (index = 1; index <= 2; index++) {
        probe_start("con");
        probe_u32("n", index);
        probe_u32("up", q97_con->up[index]);
        probe_u32("seen", q97_con_seen[index]);
        probe_u32("tty", q97_con_tty[index]);
        probe_str("tid", q97_con_seen[index] ? q97_thread_relation(q97_con_tid[index],
                                                                    q97_con->tid[index])
                                             : "-");
        probe_str("pid", !q97_con_seen[index]                        ? "-"
                         : q97_con_pid[index] == q97_con->pid[index] ? "self"
                                                                     : "other");
        probe_end();
        probe_start("con2");
        probe_u32("n", index);
        probe_u32("found", q97_con->found[index]);
        probe_str("tid", q97_con->found[index] ? q97_thread_relation(q97_con->win_tid[index],
                                                                      q97_con->tid[index])
                                               : "-");
        probe_str("pid", !q97_con->found[index]                          ? "-"
                         : q97_con->win_pid[index] == q97_con->pid[index] ? "self"
                                                                          : "other");
        probe_u32("same", (DWORD) (q97_con_seen[index] && q97_con->found[index] &&
                                   q97_con_tid[index] == q97_con->win_tid[index]));
        probe_u32("gave", q97_con->gave[index]);
        probe_end();
    }
}

static void q97_idle_alloc(void)
{
    static const char *const relations[4] = {"none", "maker", "first", "other"};
    PROCESS_INFORMATION process;
    DWORD start;
    DWORD code = 0;
    DWORD index;

    probe_zero((void *) &q97_share->alloc_done,
               (DWORD) ((BYTE *) &q97_share->seq - (BYTE *) &q97_share->alloc_done));
    if (!probe_spawn_self(Q97_ALLOC, &process)) {
        probe_start("acon");
        probe_str("r", "nospawn");
        probe_end();
        return;
    }
    start = GetTickCount();
    while (WaitForSingleObject(process.hProcess, 20) != WAIT_OBJECT_0) {
        q97_pump(0);
        if (GetTickCount() - start >= 10000) {
            q97_give_back();
            q97_pump(100);
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, 3000);
            break;
        }
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    q97_pump(200);
    probe_start("acon");
    probe_u32("done", q97_share->alloc_done);
    probe_u32("r", q97_share->alloc_r);
    q97_error_value(q97_share->alloc_error);
    probe_u32("found", q97_share->alloc_found);
    probe_u32("alive", q97_share->alloc_alive);
    probe_u32("free", q97_share->alloc_free);
    probe_u32("gone", q97_share->alloc_gone);
    probe_hex("code", code);
    probe_end();
    probe_start("acon2");
    for (index = 0; index < 3; index++) {
        static const char *const tids[3] = {"t_maker", "t_first", "t_after"};
        static const char *const pids[3] = {"p_maker", "p_first", "p_after"};

        probe_str(tids[index], relations[q97_share->alloc_tid[index] & 3]);
        probe_u32(pids[index], q97_share->alloc_pid[index]);
    }
    probe_end();
}

static void q97_idle(void)
{
    DWORD run;

    q97_home_make();
    q97_phase("direct");
    for (run = 1; run <= 2; run++) {
        if (!q97_late("get")) {
            q97_idle_direct("get", Q97_KID_GET, run);
        }
    }
    for (run = 1; run <= 2; run++) {
        if (!q97_late("late")) {
            q97_idle_direct("late", Q97_KID_LATE, run);
        }
    }
    q97_phase("waiter");
    if (!q97_late("waiter")) {
        q97_idle_waiter();
    }
    q97_phase("alloc");
    if (!q97_late("alloc")) {
        q97_idle_alloc();
    }
    q97_home_drop();
}

/* ---- Q97IDLE2: INFINITE, on children that end up at GetMessage ---------------------- */

static void q97_idle2_case(const char *name, DWORD kind, DWORD run)
{
    PROCESS_INFORMATION process;
    char arguments[24];
    DWORD spawn;
    DWORD answer;
    DWORD error;
    DWORD elapsed;
    DWORD t_get;
    DWORD t_box;
    DWORD t_boxed;
    DWORD start;
    DWORD code;

    q97_share->stop = 0;
    probe_zero(&q97_share->kid, sizeof(q97_share->kid));
    q97_kid_arguments(arguments, kind);
    spawn = GetTickCount();
    if (!probe_spawn_self(arguments, &process)) {
        probe_start("wfi2");
        probe_str("c", name);
        probe_u32("n", run);
        probe_str("r", "nospawn");
        probe_end();
        return;
    }
    probe_in_watch(15000);
    q97_arm();
    answer = WaitForInputIdle(process.hProcess, INFINITE);
    error = GetLastError();
    elapsed = GetTickCount() - spawn;
    probe_in_watch_off();
    t_get = q97_share->kid.t_get;
    t_box = q97_share->kid.t_box;
    if (kind == Q97_KID_BOXGET) {
        start = GetTickCount();
        while (q97_share->kid.t_boxed == 0 && GetTickCount() - start < 5000) {
            q97_pump(20);
        }
    }
    t_boxed = q97_share->kid.t_boxed;
    q97_give_back();
    q97_pump(50);
    code = q97_kid_end(&process, &q97_share->stop, 1);
    probe_start("wfi2");
    probe_str("c", name);
    probe_u32("n", run);
    probe_hex("r", answer);
    q97_error_value(error);
    probe_u32("el", elapsed);
    q97_moment("get", t_get, spawn);
    q97_moment("box", t_box, spawn);
    q97_moment("boxend", t_boxed, spawn);
    probe_hex("code", code);
    probe_end();
}

static void q97_idle2(void)
{
    static const char *const names[6] = {"get", "late", "peekget", "busyget", "boxget", "nowin"};
    static const DWORD kinds[6] = {Q97_KID_GET,     Q97_KID_LATE,   Q97_KID_PEEKGET,
                                   Q97_KID_BUSYGET, Q97_KID_BOXGET, Q97_KID_NOWIN};
    DWORD run;
    DWORD index;

    q97_home_make();
    for (run = 1; run <= 2; run++) {
        q97_phase(run == 1 ? "first" : "second");
        for (index = 0; index < 6; index++) {
            if (!q97_late(names[index])) {
                q97_idle2_case(names[index], kinds[index], run);
            }
        }
    }
    q97_home_drop();
}

/* ---- the guard: boxes closed with Cancel, Close or No, never OK or Yes ------------------- */

#define Q97_BOXES 8
#define Q97_SEEN 48
#define Q97_STATICS 4
#define Q97_STATIC_TEXT 200

typedef struct Q97Box
{
    char title[64];
    char texts[Q97_STATICS][Q97_STATIC_TEXT];
    char buttons[64];
    DWORD statics;
    DWORD whose;
    DWORD round;
} Q97Box;

static HWND q97_seen[Q97_SEEN];
static DWORD q97_seen_count;
static Q97Box q97_boxes[Q97_BOXES];
static HWND q97_box_windows[Q97_BOXES];
static volatile DWORD q97_box_count;
static volatile LONG q97_guard_stop;
static volatile DWORD q97_guard_until;
static volatile DWORD q97_guard_posts;
static volatile LONG q97_guard_any;
static DWORD q97_other_pid;

static int q97_is_box(HWND window)
{
    return IsWindowVisible(window) && q97_class_is(window, "#32770");
}

/* Another process's text is asked with WM_GETTEXT, which is carried between processes. */
static void q97_window_text(HWND window, char *out, DWORD size)
{
    DWORD result = 0;

    probe_zero(out, size);
    if (q97_ours(window)) {
        GetWindowTextA(window, out, (int) size);
    } else {
        SendMessageTimeoutA(window, WM_GETTEXT, size, (LPARAM) out, SMTO_ABORTIFHUNG, 1000,
                            &result);
    }
    out[size - 1] = '\0';
}

static BOOL CALLBACK q97_snapshot_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q97_is_box(window) && q97_seen_count < Q97_SEEN) {
        q97_seen[q97_seen_count++] = window;
    }
    return TRUE;
}

static BOOL CALLBACK q97_box_child(HWND window, LPARAM parameter)
{
    Q97Box *box = (Q97Box *) parameter;
    char text[32];
    DWORD used;

    if (q97_class_is(window, "Static") && box->statics < Q97_STATICS) {
        q97_window_text(window, box->texts[box->statics], Q97_STATIC_TEXT);
        if (box->texts[box->statics][0] != '\0') {
            box->statics++;
        }
    } else if (q97_class_is(window, "Button")) {
        q97_window_text(window, text, sizeof(text));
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

static void q97_box_read(Q97Box *box, HWND window)
{
    DWORD pid = 0;

    probe_zero(box, sizeof(*box));
    q97_window_text(window, box->title, sizeof(box->title));
    GetWindowThreadProcessId(window, &pid);
    box->whose = pid == GetCurrentProcessId() ? 1 : (pid != 0 && pid == q97_other_pid ? 2 : 3);
    EnumChildWindows(window, (WNDENUMPROC) q97_box_child, (LPARAM) box);
}

static BOOL CALLBACK q97_find_no(HWND window, LPARAM parameter)
{
    HWND *found = (HWND *) parameter;
    char text[16];

    if (!q97_class_is(window, "Button")) {
        return TRUE;
    }
    q97_window_text(window, text, sizeof(text));
    if (lstrcmpiA(text, "No") == 0 || lstrcmpiA(text, "&No") == 0 ||
        lstrcmpiA(text, "Cancel") == 0 || lstrcmpiA(text, "&Cancel") == 0) {
        *found = window;
        return FALSE;
    }
    return TRUE;
}

static BOOL CALLBACK q97_watch_one(HWND window, LPARAM parameter)
{
    DWORD index;

    (void) parameter;
    if (!q97_is_box(window)) {
        return TRUE;
    }
    for (index = 0; index < q97_seen_count; index++) {
        if (q97_seen[index] == window) {
            return TRUE;
        }
    }
    for (index = 0; index < q97_box_count; index++) {
        if (q97_box_windows[index] == window) {
            return TRUE;
        }
    }
    if (q97_box_count >= Q97_BOXES) {
        return TRUE;
    }
    q97_box_read(&q97_boxes[q97_box_count], window);
    q97_box_windows[q97_box_count] = window;
    q97_box_count++;
    return TRUE;
}

/*
 * Any new box, of any program: IDCANCEL, WM_CLOSE, IDNO, then a click on its
 * No or Cancel button, a round of 250 ms each. With q97_guard_any clear, only
 * this process's boxes, and only past q97_guard_until.
 */
static DWORD WINAPI q97_guard(LPVOID parameter)
{
    DWORD index;
    HWND window;
    HWND button;

    (void) parameter;
    while (!q97_guard_stop) {
        Sleep(250);
        if (q97_guard_stop) {
            break;
        }
        if ((long) (GetTickCount() - q97_guard_until) < 0) {
            continue;
        }
        EnumWindows((WNDENUMPROC) q97_watch_one, 0);
        for (index = 0; index < q97_box_count; index++) {
            window = q97_box_windows[index];
            if (window == NULL) {
                continue;
            }
            if (!IsWindow(window)) {
                q97_box_windows[index] = NULL;
                continue;
            }
            if (!q97_guard_any && !q97_ours(window)) {
                continue;
            }
            q97_boxes[index].round++;
            q97_guard_posts++;
            switch (q97_boxes[index].round) {
            case 1:
                PostMessageA(window, WM_COMMAND, IDCANCEL, 0);
                break;
            case 2:
                PostMessageA(window, WM_CLOSE, 0, 0);
                break;
            case 3:
                PostMessageA(window, WM_COMMAND, IDNO, 0);
                break;
            default:
                button = NULL;
                EnumChildWindows(window, (WNDENUMPROC) q97_find_no, (LPARAM) &button);
                if (button != NULL) {
                    PostMessageA(button, BM_CLICK, 0, 0);
                }
                break;
            }
        }
    }
    return 0;
}

static HANDLE q97_guard_start(int any, DWORD ms)
{
    DWORD id;

    q97_seen_count = 0;
    q97_box_count = 0;
    q97_guard_posts = 0;
    EnumWindows((WNDENUMPROC) q97_snapshot_one, 0);
    q97_guard_any = any;
    q97_guard_until = GetTickCount() + ms;
    q97_guard_stop = 0;
    return CreateThread(NULL, 0, q97_guard, NULL, 0, &id);
}

static void q97_box_lines(const char *tag, const Q97Box *box, DWORD index, int gone)
{
    DWORD text;

    probe_start(tag);
    probe_u32("n", index);
    probe_u32("whose", box->whose);
    probe_u32("closes", box->round);
    probe_u32("gone", (DWORD) gone);
    probe_short_text("t", box->title);
    probe_end();
    probe_start("boxb");
    probe_u32("n", index);
    probe_u32("statics", box->statics);
    probe_short_text("b", box->buttons[0] != '\0' ? box->buttons : "-");
    probe_end();
    for (text = 0; text < box->statics; text++) {
        q97_text_lines("boxs", "text", box->texts[text]);
    }
}

static void q97_guard_end(HANDLE thread)
{
    DWORD index;

    q97_guard_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
    for (index = 0; index < q97_box_count; index++) {
        q97_box_lines("guardbox", &q97_boxes[index], index, q97_box_windows[index] == NULL);
    }
    probe_start("guard");
    probe_u32("boxes", q97_box_count);
    probe_u32("posts", q97_guard_posts);
    probe_end();
}

/* ---- Q97RUN2: the Run box after its error box ---------------------------------------- */

#define Q97_COMBO 12298
#define Q97_MRU "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\RunMRU"
#define Q97_VALUES 32
#define Q97_DATA 512
#define Q97_RUN_TIMER 0x98
#define Q97_RUN_TICK_MS 250
#define Q97_RUN_TICKS_MAX 48
#define Q97_GUARD_MS 12000

typedef DWORD(WINAPI *Q97RunDialog)(HWND owner, HICON icon, LPCSTR directory, LPCSTR title,
                                    LPCSTR description, UINT flags);

typedef struct Q97Value
{
    char name[64];
    DWORD type;
    DWORD size;
    BYTE data[Q97_DATA];
} Q97Value;

static Q97RunDialog q97_run_dialog;
static HWND q97_owner;
static HWND q97_run_box;
static HWND q97_error_box;
static const char *q97_case;
static const char *q97_command;
static char q97_digit;
static DWORD q97_ticks;
static DWORD q97_stage;
static DWORD q97_after_ticks;
static DWORD q97_close_ticks;
static DWORD q97_errors;
static int q97_run_in_tick;
static Q97Box q97_read_box;
static Q97Value q97_saved[Q97_VALUES];
static DWORD q97_saved_count;
static LONG q97_saved_opened;
static char q97_name[64];
static BYTE q97_data[Q97_DATA];
static char q97_show[Q97_DATA];

static void q97_value_lines(const char *tag, DWORD index, const char *name, DWORD type,
                            const BYTE *data, DWORD size)
{
    DWORD end = size;
    DWORD length = 0;

    probe_start("rv");
    probe_str("k", tag);
    probe_u32("i", index);
    probe_short_text("n", name[0] != '\0' ? name : "(default)");
    probe_u32("t", type);
    probe_u32("sz", size);
    probe_hex("crc", probe_crc32(0, data, size));
    /* RunMRU ends each command with \1, before the terminator. */
    while (end > 0 && data[end - 1] == 0) {
        end--;
    }
    if (end != 0) {
        probe_hex("last", data[end - 1]);
    }
    probe_end();
    if ((type == REG_SZ || type == REG_EXPAND_SZ) && size != 0) {
        while (length < size && length < sizeof(q97_show) - 1 && data[length] != 0) {
            q97_show[length] = (char) data[length];
            length++;
        }
        q97_show[length] = '\0';
        q97_text_lines("rvs", name, q97_show);
    }
}

/*
 * RunMRU's values: printed, kept (@p mode 1) or held to the kept ones (@p
 * mode 2, answering 1 when every value and its order are as kept).
 */
static DWORD q97_mru(const char *tag, int mode)
{
    HKEY key = NULL;
    LONG opened = RegOpenKeyExA(HKEY_CURRENT_USER, Q97_MRU, 0, KEY_READ, &key);
    DWORD index;
    DWORD count = 0;
    DWORD same = 1;
    DWORD at;

    if (mode == 1) {
        q97_saved_opened = opened;
        q97_saved_count = 0;
    }
    if (opened == ERROR_SUCCESS) {
        for (index = 0; index < Q97_VALUES; index++) {
            DWORD name_size = sizeof(q97_name);
            DWORD data_size = Q97_DATA;
            DWORD type = 0;

            probe_zero(q97_data, Q97_DATA);
            q97_name[0] = '\0';
            if (RegEnumValueA(key, index, q97_name, &name_size, NULL, &type, q97_data,
                              &data_size) != ERROR_SUCCESS) {
                break;
            }
            count++;
            if (mode == 1 && q97_saved_count < Q97_VALUES) {
                Q97Value *value = &q97_saved[q97_saved_count++];

                lstrcpyA(value->name, q97_name);
                value->type = type;
                value->size = data_size;
                for (at = 0; at < data_size && at < Q97_DATA; at++) {
                    value->data[at] = q97_data[at];
                }
            }
            if (mode == 2) {
                const Q97Value *value = &q97_saved[index];

                if (index >= q97_saved_count || lstrcmpiA(value->name, q97_name) != 0 ||
                    value->type != type || value->size != data_size) {
                    same = 0;
                } else {
                    for (at = 0; at < data_size && at < Q97_DATA; at++) {
                        if (value->data[at] != q97_data[at]) {
                            same = 0;
                        }
                    }
                }
            } else {
                q97_value_lines(tag, index, q97_name, type, q97_data, data_size);
            }
        }
        RegCloseKey(key);
    }
    if (mode == 2) {
        return same && count == q97_saved_count &&
               (opened == ERROR_SUCCESS) == (q97_saved_opened == ERROR_SUCCESS);
    }
    probe_start("mru");
    probe_str("k", tag);
    probe_s32("r", opened);
    probe_u32("n", count);
    probe_end();
    return 0;
}

/* RunMRU as it was: its values now gone, the kept ones written back in order, or the key gone. */
static void q97_mru_restore(void)
{
    HKEY key = NULL;
    DWORD index;
    DWORD removed = 0;
    DWORD written = 0;
    LONG opened;

    opened = RegOpenKeyExA(HKEY_CURRENT_USER, Q97_MRU, 0, KEY_ALL_ACCESS, &key);
    if (opened == ERROR_SUCCESS) {
        for (index = 0; index < 64; index++) {
            DWORD name_size = sizeof(q97_name);

            q97_name[0] = '\0';
            if (RegEnumValueA(key, 0, q97_name, &name_size, NULL, NULL, NULL, NULL) !=
                ERROR_SUCCESS) {
                break;
            }
            if (RegDeleteValueA(key, q97_name) != ERROR_SUCCESS) {
                break;
            }
            removed++;
        }
        for (index = 0; index < q97_saved_count; index++) {
            if (RegSetValueExA(key, q97_saved[index].name, 0, q97_saved[index].type,
                               q97_saved[index].data, q97_saved[index].size) == ERROR_SUCCESS) {
                written++;
            }
        }
        RegCloseKey(key);
    }
    if (q97_saved_opened != ERROR_SUCCESS) {
        RegDeleteKeyA(HKEY_CURRENT_USER, Q97_MRU);
    }
    probe_start("restore");
    probe_str("what", "runmru");
    probe_s32("r", opened);
    probe_u32("removed", removed);
    probe_u32("written", written);
    probe_u32("of", q97_saved_count);
    probe_u32("restored", q97_mru("check", 2));
    probe_end();
}

/* A shown dialog of this process other than @p skip. */
static BOOL CALLBACK q97_own_box_one(HWND window, LPARAM parameter)
{
    Q97Find *find = (Q97Find *) parameter;

    if (window != find->skip && q97_is_box(window) && q97_ours(window)) {
        find->found = window;
        return FALSE;
    }
    return TRUE;
}

static HWND q97_own_box(HWND skip)
{
    Q97Find find;

    find.skip = skip;
    find.found = NULL;
    EnumWindows((WNDENUMPROC) q97_own_box_one, (LPARAM) &find);
    return find.found;
}

static const char *q97_run_label(HWND window)
{
    HWND combo;

    if (window == NULL) {
        return "null";
    }
    if (window == q97_run_box) {
        return "run";
    }
    if (q97_error_box != NULL && window == q97_error_box) {
        return "err";
    }
    if (window == q97_owner) {
        return "ow";
    }
    if (q97_run_box != NULL && IsWindow(q97_run_box)) {
        combo = GetDlgItem(q97_run_box, Q97_COMBO);
        if (combo != NULL && window == combo) {
            return "combo";
        }
        if (combo != NULL && GetParent(window) == combo) {
            return "edit";
        }
        if (GetParent(window) == q97_run_box) {
            return "runkid";
        }
    }
    if (q97_error_box != NULL && GetParent(window) == q97_error_box) {
        return "errkid";
    }
    return q97_ours(window) ? "ours" : "other";
}

static void q97_shot_name(char *out, const char *head)
{
    DWORD used = (DWORD) lstrlenA(head);

    lstrcpyA(out, head);
    out[used] = q97_digit;
    out[used + 1] = '\0';
}

static void q97_runbox_line(HWND box)
{
    RECT rect;
    HWND owner = GetWindow(box, GW_OWNER);
    char title[32];

    probe_zero(title, sizeof(title));
    GetWindowTextA(box, title, sizeof(title) - 1);
    GetWindowRect(box, &rect);
    probe_start("runbox");
    probe_str("c", q97_case);
    probe_short_text("t", title);
    probe_rect("rc", &rect);
    probe_str("own", q97_run_label(owner));
    probe_end();
}

/* The command box emptied, then the command typed as keys and entered, as a person would. */
static void q97_run_type(HWND box)
{
    HWND combo = GetDlgItem(box, Q97_COMBO);
    HWND edit = combo != NULL ? GetWindow(combo, GW_CHILD) : NULL;
    HWND focus = GetFocus();
    DWORD selection;
    LRESULT length;

    if (combo == NULL || edit == NULL) {
        probe_start("bef");
        probe_str("c", q97_case);
        probe_set("combo", combo);
        probe_set("edit", edit);
        probe_end();
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
        q97_stage = 4;
        return;
    }
    length = SendMessageA(combo, WM_GETTEXTLENGTH, 0, 0);
    selection = (DWORD) SendMessageA(edit, EM_GETSEL, 0, 0);
    probe_start("bef");
    probe_str("c", q97_case);
    probe_s32("len", (long) length);
    probe_u32("s", LOWORD(selection));
    probe_u32("e", HIWORD(selection));
    probe_str("foc", q97_run_label(focus));
    probe_u32("ok_en", (DWORD) (IsWindowEnabled(GetDlgItem(box, IDOK)) != 0));
    probe_end();
    SendMessageA(combo, WM_SETTEXT, 0, (LPARAM) "");
    if (focus != edit) {
        SetFocus(edit);
    }
    probe_in_type(q97_command);
    probe_in_key(VK_RETURN);
    q97_stage = 1;
}

static void q97_during(HWND box, HWND error)
{
    HWND owner = GetWindow(error, GW_OWNER);
    HWND front = GetForegroundWindow();
    HWND active = GetActiveWindow();
    HWND focus = GetFocus();
    DWORD visible = (DWORD) (IsWindowVisible(box) != 0);
    DWORD enabled = (DWORD) (IsWindowEnabled(box) != 0);
    DWORD owner_enabled = (DWORD) (IsWindowEnabled(q97_owner) != 0);
    RECT rect;
    char shot[12];

    GetWindowRect(error, &rect);
    probe_start("dur");
    probe_str("c", q97_case);
    probe_u32("vis", visible);
    probe_u32("en", enabled);
    probe_u32("ow_en", owner_enabled);
    probe_str("own", q97_run_label(owner));
    probe_str("fg", q97_run_label(front));
    probe_str("act", q97_run_label(active));
    probe_str("foc", q97_run_label(focus));
    probe_end();
    probe_start("durr");
    probe_str("c", q97_case);
    probe_rect("rc", &rect);
    probe_s32("focid", focus != NULL ? (long) GetDlgCtrlID(focus) : -1);
    probe_end();
    q97_box_read(&q97_read_box, error);
    q97_box_lines("errt", &q97_read_box, q97_errors, 0);
    q97_shot_name(shot, "Q97RD");
    probe_shot(shot, 0);
}

/* The Run box once its error box has gone: shown, enabled, in front, its focus and selection. */
static void q97_after(const char *tag, HWND box, int full)
{
    HWND combo = GetDlgItem(box, Q97_COMBO);
    HWND edit = combo != NULL ? GetWindow(combo, GW_CHILD) : NULL;
    DWORD selection = edit != NULL ? (DWORD) SendMessageA(edit, EM_GETSEL, 0, 0) : 0;
    DWORD combo_selection = combo != NULL ? (DWORD) SendMessageA(combo, CB_GETEDITSEL, 0, 0) : 0;
    LRESULT length = combo != NULL ? SendMessageA(combo, WM_GETTEXTLENGTH, 0, 0) : -1;
    HWND front = GetForegroundWindow();
    HWND active = GetActiveWindow();
    HWND focus = GetFocus();
    DWORD visible = (DWORD) (IsWindowVisible(box) != 0);
    DWORD enabled = (DWORD) (IsWindowEnabled(box) != 0);
    POINT caret;
    RECT rect;
    char shot[12];

    caret.x = -1;
    caret.y = -1;
    GetCaretPos(&caret);
    GetWindowRect(box, &rect);
    probe_start(tag);
    probe_str("c", q97_case);
    probe_u32("vis", visible);
    probe_u32("en", enabled);
    probe_str("fg", q97_run_label(front));
    probe_str("act", q97_run_label(active));
    probe_str("foc", q97_run_label(focus));
    probe_s32("focid", focus != NULL ? (long) GetDlgCtrlID(focus) : -1);
    probe_end();
    probe_start("aftr");
    probe_str("c", q97_case);
    probe_rect("rc", &rect);
    probe_end();
    probe_start("afts");
    probe_str("c", q97_case);
    probe_u32("s", LOWORD(selection));
    probe_u32("e", HIWORD(selection));
    probe_u32("cs", LOWORD(combo_selection));
    probe_u32("ce", HIWORD(combo_selection));
    probe_s32("len", (long) length);
    probe_s32("cx", caret.x);
    probe_end();
    if (!full) {
        return;
    }
    q97_text[0] = '\0';
    if (combo != NULL) {
        static char typed[Q97_TEXT];

        GetWindowTextA(combo, typed, sizeof(typed));
        q97_text_lines("aftt", q97_case, typed);
    }
    q97_shot_name(shot, "Q97RA");
    probe_shot(shot, 0);
}

/*
 * The owner's timer, which the Run box's loop and its error box's loop both
 * dispatch: stage 0 types the command, 1 waits for the error box and closes
 * it with Enter, 2 reads the Run box after it and presses Esc, 3 and 4 make
 * sure the box goes. It answers an int, as the 1994 headers' TIMERPROC has it.
 */
static int CALLBACK q97_run_tick(HWND window, UINT message, UINT id, DWORD time)
{
    HWND box;
    HWND other;

    (void) window;
    (void) message;
    (void) id;
    (void) time;
    if (q97_run_in_tick) {
        return 0;
    }
    q97_run_in_tick = 1;
    q97_ticks++;
    box = q97_run_box != NULL && IsWindow(q97_run_box) ? q97_run_box : q97_own_box(NULL);
    other = box != NULL ? q97_own_box(box) : NULL;
    if (q97_ticks >= Q97_RUN_TICKS_MAX) {
        if (other != NULL) {
            PostMessageA(other, WM_COMMAND, IDCANCEL, 0);
        }
        if (box != NULL) {
            PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
        }
    } else if (q97_stage == 0 && box != NULL) {
        q97_run_box = box;
        q97_runbox_line(box);
        q97_run_type(box);
    } else if (q97_stage == 1 && other != NULL) {
        q97_error_box = other;
        q97_errors++;
        q97_during(box, other);
        if (!probe_in_key(VK_RETURN)) {
            PostMessageA(other, WM_COMMAND, IDOK, 0);
        }
        q97_stage = 2;
        q97_after_ticks = 0;
        q97_close_ticks = 0;
    } else if (q97_stage == 1 && box != NULL && q97_ticks > 20) {
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
        q97_stage = 4;
    } else if (q97_stage == 2 && other != NULL) {
        q97_close_ticks++;
        if (q97_close_ticks > 4) {
            PostMessageA(other, WM_COMMAND, IDOK, 0);
        }
    } else if (q97_stage == 2 && box != NULL) {
        q97_after_ticks++;
        if (q97_after_ticks == 1) {
            q97_after("aft", box, 1);
        } else {
            q97_after("aft2", box, 0);
            if (!probe_in_key(VK_ESCAPE)) {
                PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
            }
            q97_stage = 3;
            q97_after_ticks = 0;
        }
    } else if (q97_stage >= 3 && box != NULL) {
        q97_after_ticks++;
        if (q97_after_ticks > 3) {
            PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
            q97_stage = 4;
        }
    }
    q97_run_in_tick = 0;
    return 0;
}

static void q97_run_case(const char *label, const char *command, char digit)
{
    HANDLE guard;
    DWORD answer;
    DWORD error;

    q97_case = label;
    q97_command = command;
    q97_digit = digit;
    q97_run_box = NULL;
    q97_error_box = NULL;
    q97_ticks = 0;
    q97_stage = 0;
    q97_after_ticks = 0;
    q97_close_ticks = 0;
    q97_errors = 0;
    q97_run_in_tick = 0;
    SetForegroundWindow(q97_owner);
    q97_pump(100);
    guard = q97_guard_start(0, Q97_GUARD_MS);
    SetTimer(q97_owner, Q97_RUN_TIMER, Q97_RUN_TICK_MS, (TIMERPROC) q97_run_tick);
    probe_in_watch(14000);
    q97_arm();
    answer = q97_run_dialog(q97_owner, NULL, NULL, NULL, NULL, 0);
    error = GetLastError();
    probe_in_watch_off();
    KillTimer(q97_owner, Q97_RUN_TIMER);
    q97_guard_end(guard);
    probe_start("run");
    probe_str("c", label);
    probe_hex("r", answer);
    q97_error_value(error);
    probe_u32("stage", q97_stage);
    probe_u32("errors", q97_errors);
    probe_u32("ticks", q97_ticks);
    probe_u32("left", (DWORD) (q97_own_box(NULL) != NULL));
    probe_end();
    q97_mru(label, 0);
}

typedef struct Q97ForeignFind
{
    DWORD pid;
    HWND found;
} Q97ForeignFind;

static BOOL CALLBACK q97_foreign_one(HWND window, LPARAM parameter)
{
    Q97ForeignFind *find = (Q97ForeignFind *) parameter;
    DWORD pid = 0;

    if (!q97_is_box(window)) {
        return TRUE;
    }
    GetWindowThreadProcessId(window, &pid);
    if (pid == find->pid) {
        find->found = window;
        return FALSE;
    }
    return TRUE;
}

/* Notepad, started by the Run box with a file that is not there: its box read and cancelled. */
static void q97_notepad(void)
{
    Q97ForeignFind find;
    HANDLE guard;
    HANDLE process;
    HWND notepad = NULL;
    HWND box = NULL;
    DWORD start = GetTickCount();
    DWORD pid = 0;
    DWORD waited = 0;
    DWORD closed_by = 0;
    char title[48];

    guard = q97_guard_start(1, 6000);
    while (GetTickCount() - start < 6000) {
        q97_pump(50);
        notepad = FindWindowA("Notepad", NULL);
        pid = 0;
        if (notepad != NULL) {
            GetWindowThreadProcessId(notepad, &pid);
        }
        box = NULL;
        if (pid != 0) {
            find.pid = pid;
            find.found = NULL;
            EnumWindows((WNDENUMPROC) q97_foreign_one, (LPARAM) &find);
            box = find.found;
        }
        if (box != NULL) {
            break;
        }
        if (notepad != NULL && IsWindowVisible(notepad) && GetTickCount() - start >= 3000) {
            break;
        }
    }
    waited = GetTickCount() - start;
    q97_other_pid = pid;
    probe_start("np");
    probe_set("win", notepad);
    probe_u32("vis", (DWORD) (notepad != NULL && IsWindowVisible(notepad)));
    probe_set("box", box);
    probe_u32("ms", waited);
    probe_end();
    if (box != NULL) {
        q97_box_read(&q97_read_box, box);
        q97_box_lines("npb", &q97_read_box, 0, 0);
        probe_shot("Q97RNP", pid);
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
        closed_by = 1;
        for (start = GetTickCount(); GetTickCount() - start < 3000 && IsWindow(box);) {
            q97_pump(50);
        }
    }
    q97_pump(500);
    if (notepad != NULL && IsWindow(notepad)) {
        q97_window_text(notepad, title, sizeof(title));
        probe_start("npw");
        probe_short_text("t", title);
        probe_u32("vis", (DWORD) (IsWindowVisible(notepad) != 0));
        probe_end();
        SetForegroundWindow(q97_owner);
        q97_pump(100);
        PostMessageA(notepad, WM_CLOSE, 0, 0);
        closed_by = 2;
        for (start = GetTickCount(); GetTickCount() - start < 3000 && IsWindow(notepad);) {
            q97_pump(50);
        }
        if (IsWindow(notepad) && pid != 0) {
            process = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
            if (process != NULL) {
                TerminateProcess(process, 0xDEAD);
                WaitForSingleObject(process, 3000);
                CloseHandle(process);
            }
            closed_by = 3;
        }
    }
    q97_guard_end(guard);
    probe_start("npend");
    probe_u32("closed_by", closed_by);
    probe_u32("left", (DWORD) (FindWindowA("Notepad", NULL) != NULL));
    probe_end();
}

static void q97_run(void)
{
    HMODULE shell = LoadLibraryA("SHELL32.DLL");

    q97_run_dialog = shell != NULL ? (Q97RunDialog) GetProcAddress(shell, (LPCSTR) 61) : NULL;
    probe_start("bind");
    probe_set("shell", shell);
    probe_set("run", (const void *) q97_run_dialog);
    probe_u32("cwd_bin", (DWORD) (lstrcmpiA(q97_cwd, q97_bin) == 0));
    probe_end();
    q97_mru("before", 1);
    if (q97_run_dialog != NULL) {
        q97_owner =
            CreateWindowExA(0, Q97_MAIN_CLASS, "Q97 owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 200,
                            150, 240, 120, NULL, NULL, q97_instance, NULL);
        if (!q97_late("prog")) {
            q97_run_case("prog", "nosuchprog", '1');
        }
        if (!q97_late("exe")) {
            q97_run_case("exe", "nosuchprog.exe", '2');
        }
        if (!q97_late("txt")) {
            q97_run_case("txt", "nosuch.txt", '3');
        }
        if (!q97_late("np")) {
            q97_run_case("np", "notepad nosuch.txt", '4');
            q97_notepad();
        }
        DestroyWindow(q97_owner);
        q97_pump(100);
    }
    q97_mru_restore();
    q97_mru("restored", 0);
    if (shell != NULL) {
        FreeLibrary(shell);
    }
}

/* ---- Q97END2: a log-off refused, the caller owning the topmost window --------------------- */

static const char *const q97_end_labels[Q97_E_WINDOWS] = {"ca", "cb", "xa", "xb", "pa", "pl"};
static HWND q97_end_windows[Q97_E_WINDOWS];

static LRESULT q97_session(HWND window, UINT message, WPARAM wparam, LPARAM lparam, BOOL agree)
{
    DWORD who = (DWORD) GetWindowLongA(window, GWL_USERDATA);
    LRESULT answer = message == WM_QUERYENDSESSION ? (LRESULT) agree : 0;
    LONG seq;

    if (q97_share != NULL) {
        /*
         * The sends come one at a time, so a plain count will do; and Windows
         * 95's InterlockedIncrement answers only the sign of the result.
         */
        seq = q97_share->seq + 1;
        q97_share->seq = seq;
        if (seq >= 1 && seq <= Q97_ARRIVALS) {
            Q97Arrival *arrival = &q97_share->arrivals[seq - 1];

            arrival->seq = (DWORD) seq;
            arrival->who = who;
            arrival->message = message;
            arrival->wparam = (DWORD) wparam;
            arrival->lparam = (DWORD) lparam;
            arrival->answer = (DWORD) answer;
        }
    }
    return answer;
}

static LRESULT CALLBACK q97_agree_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_QUERYENDSESSION || message == WM_ENDSESSION) {
        return q97_session(window, message, wparam, lparam, TRUE);
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* This program's last window: FALSE to every WM_QUERYENDSESSION, so the session goes on. */
static LRESULT CALLBACK q97_refuse_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_QUERYENDSESSION) {
        q97_session(window, message, wparam, lparam, FALSE);
        return FALSE;
    }
    if (message == WM_ENDSESSION) {
        return q97_session(window, message, wparam, lparam, FALSE);
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* A labelled topmost window, shown without taking the activation. */
static HWND q97_end_make(DWORD label, const char *kind, long x, long y)
{
    HWND window = CreateWindowExA(WS_EX_TOPMOST, kind, q97_end_labels[label],
                                  WS_OVERLAPPED | WS_CAPTION, (int) x, (int) y, 140, 70, NULL, NULL,
                                  q97_instance, NULL);

    if (window != NULL) {
        SetWindowLongA(window, GWL_USERDATA, (LONG) label);
        ShowWindow(window, SW_SHOWNOACTIVATE);
    }
    q97_end_windows[label] = window;
    if (q97_share != NULL) {
        q97_share->windows[label] = (DWORD) window;
    }
    return window;
}

static void q97_child_wait(HANDLE until, DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    while (GetTickCount() - start < ms) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        if (WaitForSingleObject(until, 20) == WAIT_OBJECT_0) {
            return;
        }
    }
}

/* The caller: its two windows, then ExitWindowsEx once it is told it may. */
static void q97_caller(void)
{
    HANDLE go = CreateEventA(NULL, TRUE, FALSE, Q97_GO_EVENT);
    HANDLE bye = CreateEventA(NULL, TRUE, FALSE, Q97_BYE_EVENT);
    DWORD start;

    q97_share = (Q97Share *) q97_map(Q97_SHARE_NAME, Q97_SHARE_SIZE);
    if (q97_share == NULL || go == NULL || bye == NULL) {
        ExitProcess(Q97_CODE | 0xCEF);
    }
    q97_register_all();
    q97_end_make(Q97_E_CA, Q97_AGREE_CLASS, 460, 20);
    q97_end_make(Q97_E_CB, Q97_AGREE_CLASS, 460, 300);
    q97_share->ready_call = 1;
    q97_child_wait(go, 15000);
    if (WaitForSingleObject(go, 0) == WAIT_OBJECT_0 && q97_share->skip == 0) {
        q97_share->called = 1;
        q97_arm();
        start = GetTickCount();
        q97_share->answer = (DWORD) ExitWindowsEx(EWX_LOGOFF, 0);
        q97_share->error = GetLastError();
        q97_share->elapsed = GetTickCount() - start;
        q97_share->seq_at_return = (DWORD) q97_share->seq;
    }
    q97_share->call_done = 1;
    q97_child_wait(bye, 30000);
    DestroyWindow(q97_end_windows[Q97_E_CB]);
    DestroyWindow(q97_end_windows[Q97_E_CA]);
    ExitProcess(Q97_CODE | 0xC1);
}

/* The third process: two windows that agree, between the caller's and this program's. */
static void q97_third(void)
{
    HANDLE bye = CreateEventA(NULL, TRUE, FALSE, Q97_BYE_EVENT);

    q97_share = (Q97Share *) q97_map(Q97_SHARE_NAME, Q97_SHARE_SIZE);
    if (q97_share == NULL || bye == NULL) {
        ExitProcess(Q97_CODE | 0xDEF);
    }
    q97_register_all();
    q97_end_make(Q97_E_XA, Q97_AGREE_CLASS, 240, 20);
    q97_end_make(Q97_E_XB, Q97_AGREE_CLASS, 240, 300);
    q97_share->ready_third = 1;
    q97_child_wait(bye, 40000);
    DestroyWindow(q97_end_windows[Q97_E_XB]);
    DestroyWindow(q97_end_windows[Q97_E_XA]);
    ExitProcess(Q97_CODE | 0xD1);
}

static const char *q97_end_label(HWND window)
{
    DWORD index;

    if (window == NULL) {
        return "null";
    }
    for (index = 0; index < Q97_E_WINDOWS; index++) {
        if (q97_end_windows[index] == window) {
            return q97_end_labels[index];
        }
    }
    return q97_ours(window) ? "ours" : "x";
}

/* The top-level windows from the top: the refuser's place, 0 if none; foreign ones above it. */
static DWORD q97_zorder(const char *tag, DWORD *foreign_above, const char **top)
{
    HWND window = GetTopWindow(NULL);
    DWORD place = 0;
    DWORD refuser = 0;
    DWORD foreign = 0;
    const char *label;
    char name[32];

    *top = "none";
    while (window != NULL && place < 16) {
        place++;
        label = q97_end_label(window);
        if (place == 1) {
            *top = label;
        }
        name[0] = '\0';
        if (label[0] == 'x' && label[1] == '\0') {
            GetClassNameA(window, name, sizeof(name));
        }
        probe_start("z");
        probe_str("k", tag);
        probe_u32("i", place);
        probe_str("w", label);
        if (name[0] != '\0') {
            probe_short_text("cls", name);
        }
        probe_u32("vis", (DWORD) (IsWindowVisible(window) != 0));
        probe_u32("top", (DWORD) ((GetWindowLongA(window, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0));
        probe_end();
        if (window == q97_end_windows[Q97_E_PL] && refuser == 0) {
            refuser = place;
        }
        if (refuser == 0 && label[0] == 'x' && label[1] == '\0') {
            foreign++;
        }
        window = GetWindow(window, GW_HWNDNEXT);
    }
    *foreign_above = foreign;
    return refuser;
}

/* From the top: ca, xa, pa, cb, xb, pl; each made topmost in turn from the bottom up. */
static void q97_end_stack(void)
{
    static const DWORD order[Q97_E_WINDOWS] = {Q97_E_PL, Q97_E_XB, Q97_E_CB,
                                               Q97_E_PA, Q97_E_XA, Q97_E_CA};
    DWORD index;

    for (index = 0; index < Q97_E_WINDOWS; index++) {
        if (q97_end_windows[order[index]] != NULL) {
            SetWindowPos(q97_end_windows[order[index]], HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
    }
}

static DWORD q97_end_child(PROCESS_INFORMATION *process, int started)
{
    DWORD code = 0;
    DWORD start = GetTickCount();

    if (!started) {
        return 0;
    }
    while (WaitForSingleObject(process->hProcess, 20) != WAIT_OBJECT_0) {
        q97_pump(0);
        if (GetTickCount() - start >= 6000) {
            SetForegroundWindow(q97_end_windows[Q97_E_PA]);
            q97_pump(100);
            TerminateProcess(process->hProcess, 0xDEAD);
            WaitForSingleObject(process->hProcess, 3000);
            break;
        }
    }
    GetExitCodeProcess(process->hProcess, &code);
    CloseHandle(process->hThread);
    CloseHandle(process->hProcess);
    return code;
}

static void q97_end(void)
{
    HANDLE go = CreateEventA(NULL, TRUE, FALSE, Q97_GO_EVENT);
    HANDLE bye = CreateEventA(NULL, TRUE, FALSE, Q97_BYE_EVENT);
    PROCESS_INFORMATION third;
    PROCESS_INFORMATION caller;
    HANDLE guard;
    HWND tty;
    HWND progman;
    const char *top = "none";
    DWORD index;
    DWORD refuser;
    DWORD foreign = 0;
    DWORD start;
    DWORD alive = 0;
    DWORD refused = 0;
    DWORD told = 0;
    DWORD third_code;
    DWORD caller_code;
    int third_up;
    int caller_up = 0;
    int safe;

    q97_phase("end");
    if (go == NULL || bye == NULL) {
        probe_start("endset");
        probe_str("missing", "events");
        probe_end();
        return;
    }
    ResetEvent(go);
    ResetEvent(bye);
    q97_share->seq = 0;
    probe_zero(q97_share->arrivals, sizeof(q97_share->arrivals));
    q97_share->ready_call = 0;
    q97_share->ready_third = 0;
    q97_share->skip = 0;
    q97_share->called = 0;
    q97_share->call_done = 0;
    q97_end_make(Q97_E_PA, Q97_AGREE_CLASS, 20, 20);
    q97_end_make(Q97_E_PL, Q97_REFUSE_CLASS, 20, 300);
    tty = FindWindowA("tty", NULL);
    progman = FindWindowA("Progman", NULL);
    third_up = probe_spawn_self(Q97_THIRD, &third);
    for (start = GetTickCount(); third_up && !q97_share->ready_third &&
                                 GetTickCount() - start < 8000;) {
        q97_pump(20);
    }
    if (third_up && q97_share->ready_third) {
        caller_up = probe_spawn_self(Q97_CALL, &caller);
    }
    for (start = GetTickCount(); caller_up && !q97_share->ready_call &&
                                 GetTickCount() - start < 8000;) {
        q97_pump(20);
    }
    for (index = Q97_E_CA; index <= Q97_E_XB; index++) {
        q97_end_windows[index] = (HWND) q97_share->windows[index];
    }
    probe_start("endset");
    probe_u32("third", (DWORD) third_up);
    probe_u32("caller", (DWORD) caller_up);
    probe_u32("ready", (DWORD) (q97_share->ready_third + q97_share->ready_call));
    probe_set("tty", tty);
    probe_set("pm", progman);
    probe_end();
    SetForegroundWindow(q97_end_windows[Q97_E_PA]);
    q97_pump(200);
    q97_end_stack();
    q97_pump(300);
    refuser = q97_zorder("before", &foreign, &top);
    safe = caller_up && q97_share->ready_call && q97_share->ready_third && refuser != 0 &&
           foreign == 0 && lstrcmpA(top, "ca") == 0;
    for (index = 0; index < Q97_E_WINDOWS; index++) {
        if (q97_end_windows[index] == NULL || !IsWindow(q97_end_windows[index])) {
            safe = 0;
        }
    }
    probe_start("safe");
    probe_u32("r", (DWORD) safe);
    probe_u32("rplace", refuser);
    probe_u32("foreign", foreign);
    probe_str("top", top);
    probe_str("fg", q97_end_label(GetForegroundWindow()));
    probe_end();
    q97_share->skip = safe ? 0 : 1;
    guard = q97_guard_start(1, 0);
    SetEvent(go);
    for (start = GetTickCount(); caller_up && !q97_share->call_done &&
                                 GetTickCount() - start < 25000;) {
        q97_pump(20);
    }
    q97_pump(800);
    q97_guard_end(guard);
    for (index = 0; index < Q97_ARRIVALS && index < (DWORD) q97_share->seq; index++) {
        const Q97Arrival *arrival = &q97_share->arrivals[index];

        probe_start("qe");
        probe_u32("n", arrival->seq);
        probe_str("w", arrival->who < Q97_E_WINDOWS ? q97_end_labels[arrival->who] : "?");
        probe_str("m", arrival->message == WM_QUERYENDSESSION ? "query"
                       : arrival->message == WM_ENDSESSION    ? "end"
                                                              : "?");
        probe_hex("wp", arrival->wparam);
        probe_hex("lp", arrival->lparam);
        probe_u32("r", arrival->answer);
        probe_end();
        if (arrival->who == Q97_E_PL && arrival->message == WM_QUERYENDSESSION) {
            refused++;
        }
        if (arrival->message == WM_ENDSESSION) {
            told++;
        }
    }
    for (index = 0; index < Q97_E_WINDOWS; index++) {
        if (q97_end_windows[index] != NULL && IsWindow(q97_end_windows[index])) {
            alive++;
        }
    }
    probe_start("ewx");
    probe_u32("called", q97_share->called);
    probe_hex("r", q97_share->answer);
    q97_error_value(q97_share->called ? q97_share->error : Q97_SENTINEL);
    probe_u32("el", q97_share->elapsed);
    probe_u32("before", q97_share->seq_at_return);
    probe_u32("n", (DWORD) q97_share->seq);
    probe_end();
    probe_start("ewx2");
    probe_u32("refused", refused);
    probe_u32("told", told);
    probe_u32("alive", alive);
    probe_str("fg", q97_end_label(GetForegroundWindow()));
    probe_end();
    SetForegroundWindow(q97_end_windows[Q97_E_PA]);
    q97_pump(100);
    SetEvent(bye);
    caller_code = q97_end_child(&caller, caller_up);
    third_code = q97_end_child(&third, third_up);
    probe_start("after");
    probe_u32("tty", (DWORD) (tty != NULL && IsWindow(tty)));
    probe_u32("pm", (DWORD) (progman != NULL && IsWindow(progman)));
    probe_hex("ccode", caller_code);
    probe_hex("xcode", third_code);
    probe_end();
    DestroyWindow(q97_end_windows[Q97_E_PL]);
    DestroyWindow(q97_end_windows[Q97_E_PA]);
    q97_pump(200);
    CloseHandle(go);
    CloseHandle(bye);
}

/* ---- the entry ---------------------------------------------------------------- */

typedef struct Q97Mode
{
    const char *word;
    const char *id;
    void (*run)(void);
} Q97Mode;

/* A mode whose word holds another's is asked first. */
static const Q97Mode q97_modes[] = {
    {"/buttons", Q97_BUTN_ID, q97_buttons}, {"/edit", Q97_EDIT_ID, q97_edit},
    {"/idle2", Q97_IDLE2_ID, q97_idle2},    {"/idle", Q97_IDLE_ID, q97_idle},
    {"/run2", Q97_RUN_ID, q97_run},         {"/end2", Q97_END_ID, q97_end},
    {"/user3", Q97_USER_ID, q97_user},
};

void w95t_entry(void)
{
    char depth[8];
    void (*run)(void) = q97_user;
    DWORD length;
    DWORD last = 0;
    DWORD index;

    probe_no_fault_box();
    q97_instance = GetModuleHandleA(NULL);
    length = GetModuleFileNameA(NULL, q97_self, MAX_PATH);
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
    q97_cwd[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, q97_cwd);
    if (probe_has_argument(Q97_KID)) {
        q97_kid();
    }
    if (probe_has_argument(Q97_WAIT)) {
        q97_waiter();
    }
    if (probe_has_argument(Q97_ALLOC)) {
        q97_alloc_child();
    }
    if (probe_has_argument(Q97_CALL)) {
        q97_caller();
    }
    if (probe_has_argument(Q97_THIRD)) {
        q97_third();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q97_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(Q97_CODE | 0xEE);
    }
    SetEnvironmentVariableA(Q97_DEPTH, "1");
    for (index = 0; index < sizeof(q97_modes) / sizeof(q97_modes[0]); index++) {
        if (probe_has_argument(q97_modes[index].word)) {
            run = q97_modes[index].run;
            q97_id = q97_modes[index].id;
            break;
        }
    }
    probe_begin(q97_id);
    probe_in_init(q97_id);
    probe_env("start");
    q97_started = GetTickCount();
    q97_share = (Q97Share *) q97_map(Q97_SHARE_NAME, Q97_SHARE_SIZE);
    q97_con = (Q97Con *) q97_map(Q97_CON_NAME, Q97_CON_SIZE);
    probe_check(q97_share != NULL && q97_con != NULL, "shared blocks");
    q97_register_all();
    if (q97_share != NULL && q97_con != NULL) {
        run();
    }
    probe_env("end");
    probe_finish();
}
