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
 * Windows 95's PrintDlgA and PageSetupDlgA on a machine with no printer, with
 * the flags Q86BARE left out, for a COMDLG32 of our own: Print Setup asked
 * for (PD_PRINTSETUP), with and without PD_NOWARNING; REGEDIT's Print box
 * (0x1908) with PD_NOWARNING; PageSetupDlgA with PSD_NOWARNING, with
 * PSD_RETURNDEFAULT and PSD_NOWARNING, with PSD_DISABLEPRINTER, and with both.
 * Each answer: the call's, the last error, CommDlgExtendedError, the
 * structure's handles and flags afterwards, and every box that came up.
 *
 * It is meant for run 11's copy B, whose printers SHOTSP /prune deleted. The
 * reference (copy A) has its Microsoft Fax printer, on which these calls show
 * their boxes instead, so without C:\W95T\COPYB.TXT the entry says
 * "skip|nocopyb" and passes, measuring nothing.
 *
 * As in Q86CDLG, each call runs in a child of this program ("/q99bkid N"),
 * which writes its own lines and never a verdict; a TIMERPROC on the child's
 * window "ow" reads each box that comes up, pictures it (Q99Pn) and answers
 * it safely (Cancel, else No, else OK); a guard thread posts IDCANCEL to any
 * box still up past its deadline, and the parent ends a child that outlives
 * its wait. Every COMDLG32 call is taken with GetProcAddress, so the program
 * also starts where COMDLG32 lacks them, and says what it missed. Nothing on
 * the machine is changed.
 *
 * Lines: bind dev (the default printer WIN.INI names), skip, kid kidgo kidend
 * (the children), dlg dlgc dlgo dlgk dlgf ctl cts tx (a box), ans kret kpd kps
 * kps2 kdn (each call's answer), missing, phase time.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"

#define Q99B_ID "Q99BARE2"
#define Q99B_KID_WORD "/q99bkid"
#define Q99B_COPYB "C:\\W95T\\COPYB.TXT"

#define Q99B_KID_CODE 0x99B00000UL
#define Q99B_SENTINEL 0x99B2
#define Q99B_CUSTOM 0x99B20000UL

#define Q99B_KID_TICK_MS 300
#define Q99B_KID_IDLE_TICKS 12
#define Q99B_KID_REREAD_TICKS 4
#define Q99B_KID_CAPTURES 4
#define Q99B_KID_GUARD_MS 9000
#define Q99B_KID_WAIT_MS 14000
#define Q99B_TIMER 0x9B

#define Q99B_OWNER_CLASS "W95T_Q99B"

/* ---- COMDLG32's names, as Windows 95's own headers spell them ---------------------------- */

#define Q99B_PD_NOPAGENUMS 0x00000008UL
#define Q99B_PD_PRINTSETUP 0x00000040UL
#define Q99B_PD_NOWARNING 0x00000080UL
#define Q99B_PD_RETURNDC 0x00000100UL
#define Q99B_PD_SHOWHELP 0x00000800UL
#define Q99B_PD_ENABLEPRINTHOOK 0x00001000UL

#define Q99B_PSD_MARGINS 0x00000002UL
#define Q99B_PSD_INTHOUSANDTHSOFINCHES 0x00000004UL
#define Q99B_PSD_DISABLEPRINTER 0x00000020UL
#define Q99B_PSD_NOWARNING 0x00000080UL
#define Q99B_PSD_RETURNDEFAULT 0x00000400UL

/* REGEDIT's Print flags, PD_ENABLEPRINTHOOK among them (Q86RISK's r5). */
#define Q99B_REGEDIT_PRINT                                                                         \
    (Q99B_PD_ENABLEPRINTHOOK | Q99B_PD_SHOWHELP | Q99B_PD_RETURNDC | Q99B_PD_NOPAGENUMS)
/* NOTEPAD.EXE's Page Setup units and margins. */
#define Q99B_NOTEPAD_SETUP (Q99B_PSD_MARGINS | Q99B_PSD_INTHOUSANDTHSOFINCHES)

/* ---- structures -------------------------------------------------------------------------- */

typedef UINT(CALLBACK *Q99BHook)(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam);

/* Byte-packed, as Windows 95's COMMDLG.H packs it: 66 bytes. */
#pragma pack(1)
typedef struct Q99BPrintDlg
{
    DWORD lStructSize;
    HWND hwndOwner;
    HGLOBAL hDevMode;
    HGLOBAL hDevNames;
    HDC hDC;
    DWORD Flags;
    WORD nFromPage;
    WORD nToPage;
    WORD nMinPage;
    WORD nMaxPage;
    WORD nCopies;
    HINSTANCE hInstance;
    LPARAM lCustData;
    Q99BHook lpfnPrintHook;
    Q99BHook lpfnSetupHook;
    LPCSTR lpPrintTemplateName;
    LPCSTR lpSetupTemplateName;
    HGLOBAL hPrintTemplate;
    HGLOBAL hSetupTemplate;
} Q99BPrintDlg;
#pragma pack()

typedef struct Q99BPageSetup
{
    DWORD lStructSize;
    HWND hwndOwner;
    HGLOBAL hDevMode;
    HGLOBAL hDevNames;
    DWORD Flags;
    POINT ptPaperSize;
    RECT rtMinMargin;
    RECT rtMargin;
    HINSTANCE hInstance;
    LPARAM lCustData;
    Q99BHook lpfnPageSetupHook;
    Q99BHook lpfnPagePaintHook;
    LPCSTR lpPageSetupTemplateName;
    HGLOBAL hPageSetupTemplate;
} Q99BPageSetup;

typedef struct Q99BDevNames
{
    WORD wDriverOffset;
    WORD wDeviceOffset;
    WORD wOutputOffset;
    WORD wDefault;
} Q99BDevNames;

typedef struct Q99BSeek
{
    HWND found;
} Q99BSeek;

typedef BOOL(WINAPI *Q99BPrintFn)(Q99BPrintDlg *print);
typedef BOOL(WINAPI *Q99BSetupFn)(Q99BPageSetup *setup);
typedef DWORD(WINAPI *Q99BErrorFn)(void);

/* ---- the calls --------------------------------------------------------------------------- */

#define Q99B_CALL_PRINT 0
#define Q99B_CALL_SETUP 1

typedef struct Q99BCase
{
    const char *tag;
    BYTE call;
    DWORD flags;
} Q99BCase;

/* The roles are the cases' places plus one: role 1 is "p1". */
static const Q99BCase q99b_cases[] = {
    {"p1", Q99B_CALL_PRINT, Q99B_PD_PRINTSETUP},
    {"p2", Q99B_CALL_PRINT, Q99B_PD_PRINTSETUP | Q99B_PD_NOWARNING},
    {"p3", Q99B_CALL_PRINT, Q99B_REGEDIT_PRINT | Q99B_PD_NOWARNING},
    {"s1", Q99B_CALL_SETUP, Q99B_NOTEPAD_SETUP | Q99B_PSD_NOWARNING},
    {"s2", Q99B_CALL_SETUP,
     Q99B_PSD_RETURNDEFAULT | Q99B_PSD_INTHOUSANDTHSOFINCHES | Q99B_PSD_NOWARNING},
    {"s3", Q99B_CALL_SETUP, Q99B_NOTEPAD_SETUP | Q99B_PSD_DISABLEPRINTER},
    {"s4", Q99B_CALL_SETUP, Q99B_NOTEPAD_SETUP | Q99B_PSD_DISABLEPRINTER | Q99B_PSD_NOWARNING},
};

/* ---- state ------------------------------------------------------------------------------- */

static HINSTANCE q99b_instance;
static HWND q99b_owner;
static HMODULE q99b_comdlg;
static Q99BPrintFn q99b_print_fn;
static Q99BSetupFn q99b_setup_fn;
static Q99BErrorFn q99b_error_fn;

static const char *q99b_phase_name;
static DWORD q99b_phase_start;

static const char *q99b_tag = "-";
static char q99b_shot[12];
static int q99b_in_tick;
static int q99b_done;
static DWORD q99b_ticks;
static DWORD q99b_proc_ticks;
static DWORD q99b_captures;
static DWORD q99b_idle;
static HWND q99b_last;
static DWORD q99b_last_tick;
static HWND q99b_top;

static volatile LONG q99b_guard_stop;
static volatile DWORD q99b_guard_until;
static volatile LONG q99b_guard_posts;

/* ---- small helpers ----------------------------------------------------------------------- */

static void q99b_arm(void)
{
    SetLastError(Q99B_SENTINEL);
}

static void q99b_error_value(DWORD error)
{
    if (error == Q99B_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static DWORD q99b_extended(void)
{
    return q99b_error_fn != NULL ? q99b_error_fn() : 0xFFFFFFFFUL;
}

static void q99b_missing(const char *tag, const char *name)
{
    probe_start("missing");
    probe_str("f", tag);
    probe_str("name", name);
    probe_end();
}

static void q99b_phase_end(void)
{
    if (q99b_phase_name == NULL) {
        return;
    }
    probe_start("time");
    probe_str("p", q99b_phase_name);
    probe_u32("ms", GetTickCount() - q99b_phase_start);
    probe_end();
    q99b_phase_name = NULL;
}

static void q99b_phase(const char *name)
{
    q99b_phase_end();
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    q99b_phase_name = name;
    q99b_phase_start = GetTickCount();
}

static void q99b_pump(DWORD ms)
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

static int q99b_ours(HWND window)
{
    DWORD pid = 0;

    if (window == NULL) {
        return 0;
    }
    GetWindowThreadProcessId(window, &pid);
    return pid == GetCurrentProcessId();
}

static int q99b_class_is(HWND window, const char *class_name)
{
    char name[32];

    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpiA(name, class_name) == 0;
}

static int q99b_is_dialog(HWND window)
{
    return IsWindowVisible(window) && q99b_ours(window) && q99b_class_is(window, "#32770");
}

static BOOL CALLBACK q99b_seek_one(HWND window, LPARAM parameter)
{
    Q99BSeek *seek = (Q99BSeek *) parameter;

    if (q99b_is_dialog(window)) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

/* The frontmost visible box of this process. */
static HWND q99b_find_dialog(void)
{
    Q99BSeek seek;

    seek.found = NULL;
    EnumWindows((WNDENUMPROC) q99b_seek_one, (LPARAM) &seek);
    return seek.found;
}

static void q99b_copy(char *to, const char *from, DWORD capacity)
{
    DWORD index;

    for (index = 0; index + 1 < capacity && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

/* "|n=<length>|t0=<first 24>". */
static void q99b_text_fields(const char *text)
{
    probe_u32("n", (DWORD) lstrlenA(text));
    probe_str("t0", text);
}

/* What lies past a text's first 24 characters, 72 to a line. */
static void q99b_text_rest(const char *tag, DWORD index, const char *text)
{
    DWORD length = (DWORD) lstrlenA(text);
    DWORD at = 24;
    DWORD part = 1;

    while (at < length && part < 12) {
        probe_start("tx");
        probe_str("f", tag);
        probe_u32("d", 0);
        probe_u32("i", index);
        probe_u32("p", part);
        probe_str("t1", text + at);
        if (at + 24 < length) {
            probe_str("t2", text + at + 24);
        }
        if (at + 48 < length) {
            probe_str("t3", text + at + 48);
        }
        probe_end();
        at += 72;
        part++;
    }
}

static void q99b_post_command(HWND window, WORD id)
{
    HWND control = GetDlgItem(window, id);

    PostMessageA(window, WM_COMMAND, (WPARAM) MAKELONG(id, BN_CLICKED), (LPARAM) control);
}

/* Cancel where there is a Cancel, No where there is a No, else OK; never Yes. */
static WORD q99b_safe_answer(HWND box)
{
    if (GetDlgItem(box, IDCANCEL) != NULL) {
        return IDCANCEL;
    }
    if (GetDlgItem(box, IDNO) != NULL) {
        return IDNO;
    }
    return IDOK;
}

/* A box's tag: the case's and the box's number. */
static const char *q99b_sub(char suffix)
{
    static char text[8];

    text[0] = q99b_tag[0];
    text[1] = q99b_tag[1];
    text[2] = suffix;
    text[3] = '\0';
    return text;
}

/* ---- binding ----------------------------------------------------------------------------- */

static void q99b_bind(void)
{
    q99b_comdlg = LoadLibraryA("COMDLG32.DLL");
    if (q99b_comdlg != NULL) {
        q99b_print_fn = (Q99BPrintFn) GetProcAddress(q99b_comdlg, "PrintDlgA");
        q99b_setup_fn = (Q99BSetupFn) GetProcAddress(q99b_comdlg, "PageSetupDlgA");
        q99b_error_fn = (Q99BErrorFn) GetProcAddress(q99b_comdlg, "CommDlgExtendedError");
    }
}

static void q99b_bind_lines(void)
{
    static char device[96];

    probe_start("bind");
    probe_set("cd", q99b_comdlg);
    probe_u32("print", q99b_print_fn != NULL);
    probe_u32("setup", q99b_setup_fn != NULL);
    probe_u32("ext", q99b_error_fn != NULL);
    probe_end();
    /* The default printer as WIN.INI names it: empty when there is none. */
    device[0] = '\0';
    GetProfileStringA("windows", "device", "", device, sizeof(device));
    probe_start("dev");
    probe_u32("n", (DWORD) lstrlenA(device));
    probe_str("t0", device);
    probe_end();
}

/* ---- reading a box ----------------------------------------------------------------------- */

static void q99b_dialog_head(const char *tag, HWND dialog)
{
    static char title[64];
    char focus_class[32];
    char owner_class[32];
    RECT rect;
    RECT client;
    RECT owner_rect;
    RECT units;
    LOGFONTA font;
    HWND owner = GetWindow(dialog, GW_OWNER);
    HWND focus = GetFocus();
    HWND front = GetForegroundWindow();
    HWND active = GetActiveWindow();
    LRESULT defid = SendMessageA(dialog, DM_GETDEFID, 0, 0);
    HFONT handle = (HFONT) SendMessageA(dialog, WM_GETFONT, 0, 0);
    int have_font;

    title[0] = '\0';
    GetWindowTextA(dialog, title, sizeof(title));
    GetWindowRect(dialog, &rect);
    GetClientRect(dialog, &client);
    probe_zero(&owner_rect, sizeof(owner_rect));
    owner_class[0] = '\0';
    if (owner != NULL) {
        GetWindowRect(owner, &owner_rect);
        GetClassNameA(owner, owner_class, sizeof(owner_class));
    }
    focus_class[0] = '\0';
    if (focus != NULL) {
        GetClassNameA(focus, focus_class, sizeof(focus_class));
    }
    units.left = 0;
    units.top = 0;
    units.right = 4;
    units.bottom = 8;
    MapDialogRect(dialog, &units);
    probe_zero(&font, sizeof(font));
    have_font = handle != NULL && GetObjectA(handle, sizeof(font), &font) != 0;

    probe_start("dlg");
    probe_str("f", tag);
    probe_str("t", title);
    probe_rect("rc", &rect);
    probe_hex("st", (DWORD) GetWindowLongA(dialog, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(dialog, GWL_EXSTYLE));
    probe_end();
    probe_start("dlgc");
    probe_str("f", tag);
    probe_rect("cl", &client);
    if (owner != NULL) {
        probe_point("off", rect.left - owner_rect.left, rect.top - owner_rect.top);
    } else {
        probe_str("off", "-");
    }
    probe_point("u", units.right, units.bottom);
    probe_end();
    probe_start("dlgo");
    probe_str("f", tag);
    probe_window("own", owner);
    probe_str("oc", owner != NULL ? owner_class : "-");
    probe_str("fg", front == dialog    ? "dlg"
                    : front == NULL  ? "null"
                    : q99b_ours(front) ? "ours"
                                       : "other");
    probe_str("act", active == dialog ? "dlg" : active == NULL ? "null" : "else");
    probe_end();
    probe_start("dlgk");
    probe_str("f", tag);
    probe_s32("foc", focus != NULL ? (long) GetDlgCtrlID(focus) : -1);
    probe_str("fc", focus != NULL ? focus_class : "-");
    probe_hex("def", (DWORD) defid);
    probe_end();
    probe_start("dlgf");
    probe_str("f", tag);
    probe_set("font", handle);
    if (have_font) {
        probe_str("face", font.lfFaceName);
        probe_s32("h", font.lfHeight);
        probe_s32("w", font.lfWeight);
    }
    probe_end();
}

static void q99b_control(const char *tag, HWND child, DWORD index)
{
    static char text[264];
    char name[32];
    RECT rect;
    DWORD style = (DWORD) GetWindowLongA(child, GWL_STYLE);
    DWORD ex = (DWORD) GetWindowLongA(child, GWL_EXSTYLE);
    long id = (long) GetDlgCtrlID(child);
    DWORD visible = (DWORD) (IsWindowVisible(child) != 0);
    DWORD enabled = (DWORD) (IsWindowEnabled(child) != 0);
    long check = -1;

    name[0] = '\0';
    GetClassNameA(child, name, sizeof(name));
    text[0] = '\0';
    GetWindowTextA(child, text, sizeof(text));
    GetWindowRect(child, &rect);
    MapWindowPoints(NULL, q99b_top, (POINT *) &rect, 2);
    if (lstrcmpiA(name, "Button") == 0) {
        check = (long) SendMessageA(child, BM_GETCHECK, 0, 0);
    }
    probe_start("ctl");
    probe_str("f", tag);
    probe_u32("d", 0);
    probe_u32("i", index);
    probe_str("c", name);
    probe_s32("id", id);
    probe_hex("st", style);
    probe_rect("rc", &rect);
    probe_end();
    probe_start("cts");
    probe_str("f", tag);
    probe_u32("d", 0);
    probe_u32("i", index);
    probe_hex("ex", ex);
    probe_u32("v", visible);
    probe_u32("e", enabled);
    if (check >= 0) {
        probe_s32("k", check);
    }
    q99b_text_fields(text);
    probe_end();
    q99b_text_rest(tag, index, text);
}

/* Every control of a box, in the box's client. */
static void q99b_capture(const char *tag, HWND dialog)
{
    HWND child;
    DWORD index = 0;

    q99b_top = dialog;
    q99b_dialog_head(tag, dialog);
    for (child = GetWindow(dialog, GW_CHILD); child != NULL && index < 40;
         child = GetWindow(child, GW_HWNDNEXT)) {
        q99b_control(tag, child, index);
        index++;
    }
}

/* ---- the owner window and the guard ------------------------------------------------------ */

static LRESULT CALLBACK q99b_owner_proc(HWND window, UINT message, WPARAM wparam,
                                        LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q99b_owner_make(void)
{
    WNDCLASSA window_class;

    probe_zero(&window_class, sizeof(window_class));
    window_class.lpfnWndProc = q99b_owner_proc;
    window_class.hInstance = q99b_instance;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszClassName = Q99B_OWNER_CLASS;
    RegisterClassA(&window_class);
    q99b_owner = CreateWindowExA(0, Q99B_OWNER_CLASS, "Q99 owner",
                                 WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 200, 120, NULL, NULL,
                                 q99b_instance, NULL);
    probe_name_window(q99b_owner, "ow");
    probe_start("owner");
    probe_set("w", q99b_owner);
    probe_end();
    q99b_pump(100);
}

static BOOL CALLBACK q99b_guard_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q99b_is_dialog(window)) {
        PostMessageA(window, WM_COMMAND, IDCANCEL, 0);
        q99b_guard_posts++;
    }
    return TRUE;
}

/* Past its deadline, IDCANCEL to each box of this process, twice a second. */
static DWORD WINAPI q99b_guard(LPVOID parameter)
{
    (void) parameter;
    while (!q99b_guard_stop) {
        Sleep(250);
        if (!q99b_guard_stop && (long) (GetTickCount() - q99b_guard_until) >= 0) {
            EnumWindows((WNDENUMPROC) q99b_guard_one, 0);
            Sleep(250);
        }
    }
    return 0;
}

static HANDLE q99b_guard_start(DWORD ms)
{
    DWORD id;

    q99b_guard_stop = 0;
    q99b_guard_posts = 0;
    q99b_guard_until = GetTickCount() + ms;
    return CreateThread(NULL, 0, q99b_guard, NULL, 0, &id);
}

static void q99b_guard_end(HANDLE thread)
{
    q99b_guard_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
}

/* ---- the children ------------------------------------------------------------------------ */

/* Reads each box that comes up, pictures it and answers it safely: up to four. */
static void q99b_kid_tick(void)
{
    HWND dialog;

    if (q99b_in_tick || q99b_done) {
        return;
    }
    q99b_in_tick = 1;
    q99b_ticks++;
    dialog = q99b_find_dialog();
    if (dialog != NULL) {
        q99b_idle = 0;
        if ((dialog != q99b_last || q99b_ticks - q99b_last_tick >= Q99B_KID_REREAD_TICKS) &&
            q99b_captures < Q99B_KID_CAPTURES) {
            static char shot[12];
            WORD answer = q99b_safe_answer(dialog);
            DWORD length = (DWORD) lstrlenA(q99b_shot);

            q99b_copy(shot, q99b_shot, sizeof(shot));
            if (q99b_captures != 0 && length < 8) {
                shot[length] = (char) ('A' + q99b_captures);
                shot[length + 1] = '\0';
            }
            q99b_capture(q99b_sub((char) ('0' + q99b_captures)), dialog);
            probe_shot(shot, 0);
            probe_start("ans");
            probe_str("f", q99b_tag);
            probe_u32("n", q99b_captures);
            probe_u32("id", answer);
            probe_end();
            q99b_post_command(dialog, answer);
            q99b_last = dialog;
            q99b_last_tick = q99b_ticks;
            q99b_captures++;
        }
    } else {
        q99b_idle++;
        if (q99b_idle > Q99B_KID_IDLE_TICKS) {
            q99b_done = 1;
        }
    }
    q99b_in_tick = 0;
}

/* It answers an int, as the 1994 headers' TIMERPROC has it; nothing reads it. */
static int CALLBACK q99b_kid_tick_proc(HWND window, UINT message, UINT id, DWORD time)
{
    (void) window;
    (void) message;
    (void) id;
    (void) time;
    q99b_proc_ticks++;
    q99b_kid_tick();
    return 0;
}

/* REGEDIT's Print flags ask for a hook: one that leaves every message to the box. */
static UINT CALLBACK q99b_hook(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) dialog;
    (void) wparam;
    (void) lparam;
    return message == WM_INITDIALOG ? TRUE : FALSE;
}

/* The guard's thread is made before the error is armed, so it cannot touch it. */
static HANDLE q99b_kid_start(void)
{
    HANDLE guard;

    SetForegroundWindow(q99b_owner);
    q99b_pump(50);
    guard = q99b_guard_start(Q99B_KID_GUARD_MS);
    SetTimer(q99b_owner, Q99B_TIMER, Q99B_KID_TICK_MS, (TIMERPROC) q99b_kid_tick_proc);
    q99b_arm();
    return guard;
}

static void q99b_kid_stop(HANDLE guard, DWORD answer, DWORD error, DWORD extended)
{
    DWORD left;

    KillTimer(q99b_owner, Q99B_TIMER);
    q99b_guard_end(guard);
    left = q99b_find_dialog() != NULL;
    probe_start("kret");
    probe_str("f", q99b_tag);
    probe_u32("r", answer);
    q99b_error_value(error);
    probe_hex("ext", extended);
    probe_u32("cap", q99b_captures);
    probe_u32("pt", q99b_proc_ticks);
    probe_u32("gd", (DWORD) q99b_guard_posts);
    probe_u32("left", left);
    probe_end();
}

static void q99b_dev_names(HGLOBAL handle)
{
    const Q99BDevNames *names;

    if (handle == NULL) {
        return;
    }
    names = (const Q99BDevNames *) GlobalLock(handle);
    if (names != NULL) {
        const char *base = (const char *) names;

        probe_start("kdn");
        probe_str("f", q99b_tag);
        probe_u32("def", names->wDefault);
        probe_str("drv", base + names->wDriverOffset);
        probe_str("dev", base + names->wDeviceOffset);
        probe_str("port", base + names->wOutputOffset);
        probe_end();
        GlobalUnlock(handle);
    }
}

static void q99b_kid_print(const Q99BCase *c)
{
    Q99BPrintDlg print;
    HANDLE guard;
    BOOL answer;
    DWORD error;
    DWORD extended;

    if (q99b_print_fn == NULL) {
        q99b_missing(q99b_tag, "PrintDlgA");
        return;
    }
    probe_zero(&print, sizeof(print));
    print.lStructSize = sizeof(print);
    print.hwndOwner = q99b_owner;
    print.Flags = c->flags;
    print.lCustData = (LPARAM) Q99B_CUSTOM;
    if ((c->flags & Q99B_PD_ENABLEPRINTHOOK) != 0) {
        print.lpfnPrintHook = q99b_hook;
    }
    guard = q99b_kid_start();
    answer = q99b_print_fn(&print);
    error = GetLastError();
    extended = q99b_extended();
    q99b_kid_stop(guard, (DWORD) answer, error, extended);
    probe_start("kpd");
    probe_str("f", q99b_tag);
    probe_u32("sz", sizeof(print));
    probe_hex("fl", print.Flags);
    probe_set("dm", print.hDevMode);
    probe_set("dn", print.hDevNames);
    probe_set("dc", print.hDC);
    probe_u32("from", print.nFromPage);
    probe_u32("to", print.nToPage);
    probe_u32("cp", print.nCopies);
    probe_end();
    q99b_dev_names(print.hDevNames);
    if (print.hDevNames != NULL) {
        GlobalFree(print.hDevNames);
    }
    if (print.hDevMode != NULL) {
        GlobalFree(print.hDevMode);
    }
    if (print.hDC != NULL) {
        DeleteDC(print.hDC);
    }
}

static void q99b_kid_setup(const Q99BCase *c)
{
    Q99BPageSetup setup;
    HANDLE guard;
    BOOL answer;
    DWORD error;
    DWORD extended;

    if (q99b_setup_fn == NULL) {
        q99b_missing(q99b_tag, "PageSetupDlgA");
        return;
    }
    probe_zero(&setup, sizeof(setup));
    setup.lStructSize = sizeof(setup);
    setup.hwndOwner = q99b_owner;
    setup.Flags = c->flags;
    setup.lCustData = (LPARAM) Q99B_CUSTOM;
    setup.rtMargin.left = 750;
    setup.rtMargin.top = 1000;
    setup.rtMargin.right = 750;
    setup.rtMargin.bottom = 1000;
    guard = q99b_kid_start();
    answer = q99b_setup_fn(&setup);
    error = GetLastError();
    extended = q99b_extended();
    q99b_kid_stop(guard, (DWORD) answer, error, extended);
    probe_start("kps");
    probe_str("f", q99b_tag);
    probe_u32("sz", sizeof(setup));
    probe_hex("fl", setup.Flags);
    probe_set("dm", setup.hDevMode);
    probe_set("dn", setup.hDevNames);
    probe_point("pp", setup.ptPaperSize.x, setup.ptPaperSize.y);
    probe_end();
    probe_start("kps2");
    probe_str("f", q99b_tag);
    probe_rect("mg", &setup.rtMargin);
    probe_rect("mm", &setup.rtMinMargin);
    probe_end();
    q99b_dev_names(setup.hDevNames);
    if (setup.hDevNames != NULL) {
        GlobalFree(setup.hDevNames);
    }
    if (setup.hDevMode != NULL) {
        GlobalFree(setup.hDevMode);
    }
}

static void q99b_kid_main(DWORD role)
{
    const Q99BCase *c;

    if (role < 1 || role > sizeof(q99b_cases) / sizeof(q99b_cases[0])) {
        q99b_missing("kid", "role");
        ExitProcess(Q99B_KID_CODE);
    }
    c = &q99b_cases[role - 1];
    q99b_tag = c->tag;
    q99b_copy(q99b_shot, "Q99P", sizeof(q99b_shot));
    q99b_shot[4] = (char) ('0' + role);
    q99b_shot[5] = '\0';
    q99b_owner_make();
    probe_start("kidgo");
    probe_str("f", q99b_tag);
    probe_u32("role", role);
    probe_hex("fl", c->flags);
    probe_end();
    if (c->call == Q99B_CALL_PRINT) {
        q99b_kid_print(c);
    } else {
        q99b_kid_setup(c);
    }
    DestroyWindow(q99b_owner);
    q99b_pump(100);
    ExitProcess(Q99B_KID_CODE | role);
}

/* Starts this program as a child for one call, and waits for it, pumping messages. */
static void q99b_kid_spawn(DWORD role)
{
    const char *tag = q99b_cases[role - 1].tag;
    char arguments[32];
    PROCESS_INFORMATION process;
    DWORD length;
    DWORD start;
    DWORD code = 0xFFFFFFFFUL;
    DWORD waited = WAIT_TIMEOUT;
    int stopped = 0;

    q99b_phase(tag);
    lstrcpyA(arguments, Q99B_KID_WORD " ");
    length = (DWORD) lstrlenA(arguments);
    arguments[length++] = (char) ('0' + role);
    arguments[length] = '\0';
    probe_start("kid");
    probe_str("f", tag);
    probe_end();
    q99b_arm();
    if (!probe_spawn_self(arguments, &process)) {
        DWORD error = GetLastError();

        probe_start("kidend");
        probe_str("f", tag);
        probe_u32("spawned", 0);
        q99b_error_value(error);
        probe_end();
        return;
    }
    start = GetTickCount();
    while (GetTickCount() - start < Q99B_KID_WAIT_MS) {
        waited = WaitForSingleObject(process.hProcess, 50);
        if (waited == WAIT_OBJECT_0) {
            break;
        }
        q99b_pump(0);
    }
    if (waited != WAIT_OBJECT_0) {
        stopped = 1;
        TerminateProcess(process.hProcess, 0xDEAD);
        WaitForSingleObject(process.hProcess, 5000);
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    probe_start("kidend");
    probe_str("f", tag);
    probe_u32("stopped", (DWORD) stopped);
    probe_hex("code", code);
    probe_end();
    q99b_pump(200);
}

/* ---- the entry --------------------------------------------------------------------------- */

void w95t_entry(void)
{
    DWORD role;

    probe_no_fault_box();
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q99b_instance = GetModuleHandleA(NULL);
    probe_begin(Q99B_ID);
    q99b_bind();
    if (probe_has_argument(Q99B_KID_WORD)) {
        q99b_kid_main(probe_argument_hex(Q99B_KID_WORD));
    }
    probe_in_init(Q99B_ID);
    probe_env("start");
    probe_in_move(639, 240);
    q99b_bind_lines();
    probe_check(q99b_comdlg != NULL, "comdlg");
    if (GetFileAttributesA(Q99B_COPYB) == 0xFFFFFFFFUL) {
        /* The reference has a printer: these calls would show their boxes, measuring nothing. */
        probe_start("skip|nocopyb");
        probe_end();
        probe_env("end");
        probe_finish();
    }
    q99b_owner_make();
    ShowWindow(q99b_owner, SW_HIDE);
    for (role = 1; role <= sizeof(q99b_cases) / sizeof(q99b_cases[0]); role++) {
        q99b_kid_spawn(role);
    }
    q99b_phase("end");
    DestroyWindow(q99b_owner);
    q99b_pump(100);
    q99b_phase_end();
    probe_env("end");
    probe_finish();
}
