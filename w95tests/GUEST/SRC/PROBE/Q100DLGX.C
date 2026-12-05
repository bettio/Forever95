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
 * The dialog item calls made on another process's dialog: what each
 * answers, what the dialog and its controls are told, and the text that gets
 * there. Our USER32 sends SetDlgItemTextA, CheckDlgButton and
 * SendDlgItemMessageA to another thread's dialog as SendMessageA would
 * (dialog.c), and reads another thread's control by its own copy of the text
 * (controls.c), by rules no probe measured across processes. One entry,
 * Q100DLGX (/dlgx):
 *
 *   this program makes a modeless dialog d from a template in memory (an
 *   edit, a check box, a static, a list box, a three-state box and a push
 *   button), subclasses d and every control so each message they are given
 *   is traced, and then has a child (/q100dkid), the caller, make one call a
 *   case on d: SetDlgItemTextA with a short text, 300 characters, an id d
 *   lacks and on the static; CheckDlgButton with 1 and 2 on the two-state and
 *   the three-state box and on a missing id, IsDlgButtonChecked after;
 *   SendDlgItemMessageA with WM_GETTEXTLENGTH, WM_GETTEXT, LB_ADDSTRING,
 *   EM_SETSEL, LB_GETTEXT and a missing id; SetDlgItemInt, GetDlgItemInt,
 *   GetDlgItemTextA (also for a missing id, its buffer read after),
 *   GetWindowTextA on d and on the edit, SetWindowTextA on d and on the edit.
 *
 * Every call that crosses to d comes from the child, since run 9's Q91SEND
 * died inside its own send to another process's edit. The child never writes
 * a line: it leaves each answer, its last error (sentinel 0xA1A1, "kept" when
 * untouched), and any text it got back in the shared block Q100DSHR, and this
 * program prints them as "kc" lines once the case is over, its own reading of
 * d's controls as "own" lines; the traced messages come between, as this
 * program's first thread takes them. The child makes one USER call before the
 * first case, since a thread's first USER call sets the last error to 0.
 */

#include "PROBEMS.H"
#include "PROBEPX.H"

#define DLGX_ID "Q100DLGX"
#define DLGX_W_MODE "/dlgx"
#define DLGX_W_KID "/q100dkid"
#define DLGX_DEPTH "Q100DLDEPTH"
#define DLGX_CODE 0xA2000000UL
#define DLGX_SHARE_NAME "Q100DSHR"
#define DLGX_SHARE_SIZE 4096
#define DLGX_SENTINEL 0xA1A1UL
#define DLGX_LATE_MS 27000
#define DLGX_KID_LIFE_MS 40000
#define DLGX_READY_MS 5000
#define DLGX_CALL_MS 3000
#define DLGX_SETTLE_MS 150
#define DLGX_LONG 300
#define DLGX_TEXT 80

#define DLGX_ID_EDIT 101
#define DLGX_ID_CHECK 102
#define DLGX_ID_STATIC 103
#define DLGX_ID_LIST 104
#define DLGX_ID_PUSH 105
#define DLGX_ID_THREE 106
#define DLGX_ID_NONE 999

#define DLGX_ATOM_BUTTON 0x0080
#define DLGX_ATOM_EDIT 0x0081
#define DLGX_ATOM_STATIC 0x0082
#define DLGX_ATOM_LISTBOX 0x0083
#define DLGX_TEMPLATE_WORDS 400

/* The 1994 headers predate these. */
#ifndef BST_CHECKED
#define BST_CHECKED 1
#endif
#ifndef BS_AUTO3STATE
#define BS_AUTO3STATE 0x00000006L
#endif

/* The cases, in the order the child makes them. */
#define DLGX_C_ST 1
#define DLGX_C_STL 2
#define DLGX_C_STN 3
#define DLGX_C_STS 4
#define DLGX_C_CK1 5
#define DLGX_C_CK2 6
#define DLGX_C_CK3 7
#define DLGX_C_CKN 8
#define DLGX_C_SM1 9
#define DLGX_C_SM2 10
#define DLGX_C_SM3 11
#define DLGX_C_SM4 12
#define DLGX_C_SM5 13
#define DLGX_C_SMN 14
#define DLGX_C_SDI 15
#define DLGX_C_SDS 16
#define DLGX_C_GDI 17
#define DLGX_C_GDT 18
#define DLGX_C_GDN 19
#define DLGX_C_GWE 20
#define DLGX_C_GWD 21
#define DLGX_C_SWD 22
#define DLGX_C_SWE 23
#define DLGX_C_GWE2 24
#define DLGX_CASES 24

typedef struct DlgxShare
{
    volatile DWORD dialog;
    volatile DWORD ready;
    volatile DWORD order;
    volatile DWORD go;
    volatile DWORD done;
    volatile DWORD quit;
    DWORD answer;
    DWORD error;
    DWORD value;
    DWORD length;
    DWORD byte0;
    char text[DLGX_TEXT];
} DlgxShare;

typedef UINT(WINAPI *DlgxGetInt)(HWND dialog, int id, BOOL *translated, BOOL is_signed);
typedef BOOL(WINAPI *DlgxSetInt)(HWND dialog, int id, UINT value, BOOL is_signed);
typedef UINT(WINAPI *DlgxIsChecked)(HWND dialog, int id);

static const char *const dlgx_names[DLGX_CASES + 1] = {
    "-",   "st",  "stl", "stn", "sts", "ck1", "ck2", "ck3", "ckn", "sm1", "sm2", "sm3", "sm4",
    "sm5", "smn", "sdi", "sds", "gdi", "gdt", "gdn", "gwe", "gwd", "swd", "swe", "gwe2"};

static HINSTANCE dlgx_instance;
static DWORD dlgx_started;
static DlgxShare *dlgx_share;
static DWORD dlgx_template[DLGX_TEMPLATE_WORDS / 2 + 2];
static WORD *dlgx_at;
static HWND dlgx_dialog;
static char dlgx_long[DLGX_LONG + 1];
static char dlgx_read[512];
static HANDLE dlgx_kid_process;

/* ---- helpers ---------------------------------------------------------------------------- */

static void dlgx_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (dlgx_dialog != NULL && IsDialogMessageA(dlgx_dialog, &message)) {
                continue;
            }
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

static DlgxShare *dlgx_map(void)
{
    HANDLE mapping = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0,
                                        DLGX_SHARE_SIZE, DLGX_SHARE_NAME);

    if (mapping == NULL) {
        return NULL;
    }
    return (DlgxShare *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
}

static void dlgx_error(const char *key, DWORD error)
{
    if (error == DLGX_SENTINEL) {
        probe_str(key, "kept");
    } else {
        probe_u32(key, error);
    }
}

/* "Q100 LONG " and then digits that say where they stand: 300 characters. */
static void dlgx_long_make(void)
{
    DWORD index;

    lstrcpyA(dlgx_long, "Q100 LONG ");
    for (index = (DWORD) lstrlenA(dlgx_long); index < DLGX_LONG; index++) {
        dlgx_long[index] = (char) ('0' + index % 10);
    }
    dlgx_long[DLGX_LONG] = '\0';
}

/* ---- the template --------------------------------------------------------------------------- */

static void dlgx_word(WORD value)
{
    *dlgx_at++ = value;
}

static void dlgx_dword(DWORD value)
{
    dlgx_word(LOWORD(value));
    dlgx_word(HIWORD(value));
}

static void dlgx_text(const char *text)
{
    while (*text != '\0') {
        dlgx_word((WORD) (BYTE) *text);
        text++;
    }
    dlgx_word(0);
}

/* Each item starts on a DWORD. */
static void dlgx_item(DWORD style, short x, short y, short cx, short cy, WORD id, WORD atom,
                      const char *title)
{
    if (((DWORD) dlgx_at & 2) != 0) {
        dlgx_word(0);
    }
    dlgx_dword(style | WS_CHILD | WS_VISIBLE);
    dlgx_dword(0);
    dlgx_word((WORD) x);
    dlgx_word((WORD) y);
    dlgx_word((WORD) cx);
    dlgx_word((WORD) cy);
    dlgx_word(id);
    dlgx_word(0xFFFF);
    dlgx_word(atom);
    dlgx_text(title);
    dlgx_word(0);
}

static void dlgx_template_make(void)
{
    probe_zero(dlgx_template, sizeof(dlgx_template));
    dlgx_at = (WORD *) &dlgx_template[0];
    dlgx_dword(DS_SETFONT | DS_MODALFRAME | WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE);
    dlgx_dword(0);
    dlgx_word(6);
    dlgx_word(20);
    dlgx_word(20);
    dlgx_word(200);
    dlgx_word(110);
    dlgx_word(0);
    dlgx_word(0);
    dlgx_text("Q100 dlg");
    dlgx_word(8);
    dlgx_text("MS Sans Serif");
    dlgx_item(WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 8, 8, 120, 12, DLGX_ID_EDIT, DLGX_ATOM_EDIT,
              "Q100 EDIT");
    dlgx_item(WS_TABSTOP | BS_AUTOCHECKBOX, 8, 26, 80, 10, DLGX_ID_CHECK, DLGX_ATOM_BUTTON,
              "Check");
    dlgx_item(SS_LEFT, 8, 40, 120, 10, DLGX_ID_STATIC, DLGX_ATOM_STATIC, "Static");
    dlgx_item(WS_BORDER | WS_VSCROLL | WS_TABSTOP | LBS_NOTIFY, 8, 54, 120, 40, DLGX_ID_LIST,
              DLGX_ATOM_LISTBOX, "");
    dlgx_item(WS_TABSTOP | BS_PUSHBUTTON, 140, 8, 50, 14, DLGX_ID_PUSH, DLGX_ATOM_BUTTON, "Push");
    dlgx_item(WS_TABSTOP | BS_AUTO3STATE, 140, 26, 50, 10, DLGX_ID_THREE, DLGX_ATOM_BUTTON,
              "Three");
}

static BOOL CALLBACK dlgx_dialog_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) window;
    (void) wparam;
    (void) lparam;
    return message == WM_INITDIALOG;
}

/* ---- d and its controls, subclassed -----------------------------------------------------------
 */

#define DLGX_SUBCLASSES 8

static HWND dlgx_sub_windows[DLGX_SUBCLASSES];
static WNDPROC dlgx_sub_originals[DLGX_SUBCLASSES];
static DWORD dlgx_sub_count;

/* Messages whose lParam points into the receiver's copy: an address, never printed. */
static int dlgx_pointer(UINT message)
{
    switch (message) {
    case LB_ADDSTRING:
    case LB_INSERTSTRING:
    case LB_GETTEXT:
    case LB_FINDSTRING:
    case LB_FINDSTRINGEXACT:
    case LB_SELECTSTRING:
    case EM_GETLINE:
    case EM_REPLACESEL:
    case EM_GETRECT:
    case EM_SETRECT:
    case EM_SETRECTNP:
        return 1;
    default:
        return 0;
    }
}

static WNDPROC dlgx_original(HWND window)
{
    DWORD index;

    for (index = 0; index < dlgx_sub_count; index++) {
        if (dlgx_sub_windows[index] == window) {
            return dlgx_sub_originals[index];
        }
    }
    return NULL;
}

/*
 * Every message d and its controls are given, traced as PROBEMS traces them,
 * a carried string's address as "1", and LB_ADDSTRING's string itself on a
 * "str" line of its own after the message's.
 */
static LRESULT CALLBACK dlgx_sub_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    WNDPROC original = dlgx_original(window);
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result;

    if (traced) {
        if (message == EM_GETSEL) {
            probe_trace(kind, window, message, wparam != 0 ? 1 : 0, lparam != 0 ? 1 : 0);
        } else if (dlgx_pointer(message)) {
            probe_trace_ptr(kind, window, message, wparam, lparam);
            if (message == LB_ADDSTRING && lparam != 0 &&
                !IsBadStringPtrA((LPCSTR) lparam, DLGX_TEXT)) {
                probe_start("str");
                probe_str("t", (const char *) lparam);
                probe_end();
            }
        } else {
            probe_trace_x(kind, window, message, wparam, lparam);
        }
    }
    if (original != NULL) {
        result = CallWindowProcA((FARPROC) original, window, message, wparam, lparam);
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

static void dlgx_subclass(HWND window, const char *name)
{
    if (window == NULL || dlgx_sub_count >= DLGX_SUBCLASSES) {
        return;
    }
    probe_name_window(window, name);
    dlgx_sub_windows[dlgx_sub_count] = window;
    /* The table holds the old procedure before the new one can be called. */
    dlgx_sub_originals[dlgx_sub_count] = (WNDPROC) GetWindowLongA(window, GWL_WNDPROC);
    dlgx_sub_count++;
    SetWindowLongA(window, GWL_WNDPROC, (LONG) dlgx_sub_proc);
}

/* Every procedure given back, the controls' first, before d is destroyed. */
static void dlgx_unsubclass_all(void)
{
    DWORD index = dlgx_sub_count;

    while (index > 0) {
        index--;
        if (IsWindow(dlgx_sub_windows[index])) {
            SetWindowLongA(dlgx_sub_windows[index], GWL_WNDPROC, (LONG) dlgx_sub_originals[index]);
        }
    }
    dlgx_sub_count = 0;
}

/* ---- the child: the caller ------------------------------------------------------------- */

static FARPROC dlgx_user(const char *name)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");

    return user != NULL ? GetProcAddress(user, name) : NULL;
}

static void dlgx_kid_text(const char *text)
{
    DWORD index;

    for (index = 0; index + 1 < DLGX_TEXT && text[index] != '\0'; index++) {
        dlgx_share->text[index] = text[index];
    }
    dlgx_share->text[index] = '\0';
}

/* One case on d, with the last error read right after the call. */
static void dlgx_kid_case(DWORD order, HWND dialog, HWND edit, DlgxGetInt get_int,
                          DlgxSetInt set_int, DlgxIsChecked is_checked)
{
    static char buffer[DLGX_TEXT];
    DWORD answer = 0;
    BOOL ok = FALSE;
    DWORD index;

    for (index = 0; index < DLGX_TEXT; index++) {
        buffer[index] = 'Q';
    }
    buffer[DLGX_TEXT - 1] = '\0';
    dlgx_share->value = 0xFFFFFFFFUL;
    dlgx_share->text[0] = '\0';
    SetLastError(DLGX_SENTINEL);
    switch (order) {
    case DLGX_C_ST:
        answer = (DWORD) SetDlgItemTextA(dialog, DLGX_ID_EDIT, "Q100 SENDER TEXT");
        break;
    case DLGX_C_STL:
        answer = (DWORD) SetDlgItemTextA(dialog, DLGX_ID_EDIT, dlgx_long);
        break;
    case DLGX_C_STN:
        answer = (DWORD) SetDlgItemTextA(dialog, DLGX_ID_NONE, "Q100 NONE");
        break;
    case DLGX_C_STS:
        answer = (DWORD) SetDlgItemTextA(dialog, DLGX_ID_STATIC, "Q100 STATIC TEXT");
        break;
    case DLGX_C_CK1:
        answer = (DWORD) CheckDlgButton(dialog, DLGX_ID_CHECK, BST_CHECKED);
        break;
    case DLGX_C_CK2:
        answer = (DWORD) CheckDlgButton(dialog, DLGX_ID_THREE, 2);
        break;
    case DLGX_C_CK3:
        answer = (DWORD) CheckDlgButton(dialog, DLGX_ID_CHECK, 2);
        break;
    case DLGX_C_CKN:
        answer = (DWORD) CheckDlgButton(dialog, DLGX_ID_NONE, BST_CHECKED);
        break;
    case DLGX_C_SM1:
        answer = (DWORD) SendDlgItemMessageA(dialog, DLGX_ID_EDIT, WM_GETTEXTLENGTH, 0, 0);
        break;
    case DLGX_C_SM2:
        answer = (DWORD) SendDlgItemMessageA(dialog, DLGX_ID_EDIT, WM_GETTEXT, 64, (LPARAM) buffer);
        break;
    case DLGX_C_SM3:
        answer = (DWORD) SendDlgItemMessageA(dialog, DLGX_ID_LIST, LB_ADDSTRING, 0,
                                             (LPARAM) "Q100 SENDER ITEM");
        break;
    case DLGX_C_SM4:
        answer = (DWORD) SendDlgItemMessageA(dialog, DLGX_ID_EDIT, EM_SETSEL, 2, 5);
        break;
    case DLGX_C_SM5:
        answer = (DWORD) SendDlgItemMessageA(dialog, DLGX_ID_LIST, LB_GETTEXT, 0, (LPARAM) buffer);
        break;
    case DLGX_C_SMN:
        answer = (DWORD) SendDlgItemMessageA(dialog, DLGX_ID_NONE, WM_GETTEXTLENGTH, 0, 0);
        break;
    case DLGX_C_SDI:
        answer =
            set_int != NULL ? (DWORD) set_int(dialog, DLGX_ID_EDIT, 4321, FALSE) : 0xFFFFFFFEUL;
        break;
    case DLGX_C_SDS:
        answer = set_int != NULL ? (DWORD) set_int(dialog, DLGX_ID_EDIT, (UINT) (-17), TRUE)
                                 : 0xFFFFFFFEUL;
        break;
    case DLGX_C_GDI:
        answer = get_int != NULL ? (DWORD) get_int(dialog, DLGX_ID_EDIT, &ok, TRUE) : 0xFFFFFFFEUL;
        dlgx_share->value = (DWORD) ok;
        break;
    case DLGX_C_GDT:
        answer = (DWORD) GetDlgItemTextA(dialog, DLGX_ID_EDIT, buffer, 64);
        break;
    case DLGX_C_GDN:
        answer = (DWORD) GetDlgItemTextA(dialog, DLGX_ID_NONE, buffer, 8);
        break;
    case DLGX_C_GWE:
    case DLGX_C_GWE2:
        answer = (DWORD) GetWindowTextA(edit, buffer, 64);
        break;
    case DLGX_C_GWD:
        answer = (DWORD) GetWindowTextA(dialog, buffer, 64);
        break;
    case DLGX_C_SWD:
        answer = (DWORD) SetWindowTextA(dialog, "Q100 RETITLED");
        break;
    case DLGX_C_SWE:
        answer = (DWORD) SetWindowTextA(edit, "Q100 VIA SWT");
        break;
    default:
        break;
    }
    dlgx_share->error = GetLastError();
    dlgx_share->answer = answer;
    if (order == DLGX_C_CK1 || order == DLGX_C_CK3) {
        dlgx_share->value = is_checked != NULL ? is_checked(dialog, DLGX_ID_CHECK) : 0xFFFFFFFEUL;
    } else if (order == DLGX_C_CK2) {
        dlgx_share->value = is_checked != NULL ? is_checked(dialog, DLGX_ID_THREE) : 0xFFFFFFFEUL;
    }
    /* What came back into the buffer, its first byte told apart from the fill. */
    dlgx_share->byte0 = (DWORD) (BYTE) buffer[0];
    if (buffer[0] != 'Q' || order == DLGX_C_SM2 || order == DLGX_C_SM5 || order == DLGX_C_GDT ||
        order == DLGX_C_GWE || order == DLGX_C_GWE2 || order == DLGX_C_GWD) {
        dlgx_kid_text(buffer);
    }
    dlgx_share->length = (DWORD) lstrlenA(buffer);
}

static void dlgx_kid(void)
{
    DWORD start = GetTickCount();
    DlgxGetInt get_int = (DlgxGetInt) dlgx_user("GetDlgItemInt");
    DlgxSetInt set_int = (DlgxSetInt) dlgx_user("SetDlgItemInt");
    DlgxIsChecked is_checked = (DlgxIsChecked) dlgx_user("IsDlgButtonChecked");
    HWND dialog;
    HWND edit;
    DWORD seen = 0;

    dlgx_share = dlgx_map();
    if (dlgx_share == NULL) {
        ExitProcess(DLGX_CODE | 0xEF);
    }
    dlgx_long_make();
    dialog = (HWND) dlgx_share->dialog;
    /* The thread's first USER calls, before any case reads a last error. */
    edit = IsWindow(dialog) ? GetDlgItem(dialog, DLGX_ID_EDIT) : NULL;
    dlgx_share->ready = 1;
    while (!dlgx_share->quit && GetTickCount() - start < DLGX_KID_LIFE_MS) {
        if (dlgx_share->go != seen) {
            seen = dlgx_share->go;
            dlgx_kid_case(dlgx_share->order, dialog, edit, get_int, set_int, is_checked);
            dlgx_share->done = seen;
        }
        Sleep(10);
    }
    ExitProcess(DLGX_CODE | 0x01);
}

/* ---- this program: d, and its own readings ----------------------------------------------------
 */

/* A control's text and length, read without tracing the reading itself. */
static void dlgx_own(const char *tag, const char *name, int id)
{
    HWND control = GetDlgItem(dlgx_dialog, id);
    DWORD length;

    dlgx_read[0] = '\0';
    probe_quiet++;
    length = (DWORD) SendMessageA(control, WM_GETTEXTLENGTH, 0, 0);
    GetWindowTextA(control, dlgx_read, sizeof(dlgx_read));
    probe_quiet--;
    probe_start("own");
    probe_str("c", tag);
    probe_str("w", name);
    probe_u32("n", length);
    probe_hex("crc", probe_crc32(0, dlgx_read, (DWORD) lstrlenA(dlgx_read)));
    probe_str("t", dlgx_read[0] != '\0' ? dlgx_read : "-");
    probe_end();
}

static void dlgx_own_title(const char *tag)
{
    dlgx_read[0] = '\0';
    probe_quiet++;
    GetWindowTextA(dlgx_dialog, dlgx_read, sizeof(dlgx_read));
    probe_quiet--;
    probe_start("own");
    probe_str("c", tag);
    probe_str("w", "d");
    probe_str("t", dlgx_read[0] != '\0' ? dlgx_read : "-");
    probe_end();
}

static void dlgx_own_list(const char *tag)
{
    HWND list = GetDlgItem(dlgx_dialog, DLGX_ID_LIST);
    long count;

    dlgx_read[0] = '\0';
    probe_quiet++;
    count = (long) SendMessageA(list, LB_GETCOUNT, 0, 0);
    if (count > 0) {
        SendMessageA(list, LB_GETTEXT, 0, (LPARAM) dlgx_read);
    }
    probe_quiet--;
    probe_start("own");
    probe_str("c", tag);
    probe_str("w", "lb");
    probe_s32("n", count);
    probe_str("t", dlgx_read[0] != '\0' ? dlgx_read : "-");
    probe_end();
}

static void dlgx_own_checks(const char *tag)
{
    DWORD two;
    DWORD three;

    probe_quiet++;
    two = (DWORD) SendMessageA(GetDlgItem(dlgx_dialog, DLGX_ID_CHECK), BM_GETCHECK, 0, 0);
    three = (DWORD) SendMessageA(GetDlgItem(dlgx_dialog, DLGX_ID_THREE), BM_GETCHECK, 0, 0);
    probe_quiet--;
    probe_start("own");
    probe_str("c", tag);
    probe_str("w", "ck");
    probe_u32("ck", two);
    probe_u32("t3", three);
    probe_end();
}

static void dlgx_own_selection(const char *tag)
{
    DWORD first = 0;
    DWORD last = 0;

    probe_quiet++;
    SendMessageA(GetDlgItem(dlgx_dialog, DLGX_ID_EDIT), EM_GETSEL, (WPARAM) &first, (LPARAM) &last);
    probe_quiet--;
    probe_start("own");
    probe_str("c", tag);
    probe_str("w", "sel");
    probe_u32("from", first);
    probe_u32("to", last);
    probe_end();
}

/* What this program reads of d itself after a case: the part that case could have changed. */
static void dlgx_after(DWORD order, const char *tag)
{
    switch (order) {
    case DLGX_C_ST:
    case DLGX_C_STL:
    case DLGX_C_STN:
    case DLGX_C_SDI:
    case DLGX_C_SDS:
    case DLGX_C_SWE:
        dlgx_own(tag, "ed", DLGX_ID_EDIT);
        break;
    case DLGX_C_STS:
        dlgx_own(tag, "st", DLGX_ID_STATIC);
        break;
    case DLGX_C_CK1:
    case DLGX_C_CK2:
    case DLGX_C_CK3:
    case DLGX_C_CKN:
        dlgx_own_checks(tag);
        break;
    case DLGX_C_SM3:
        dlgx_own_list(tag);
        break;
    case DLGX_C_SM4:
        dlgx_own_selection(tag);
        break;
    case DLGX_C_SWD:
        dlgx_own_title(tag);
        break;
    default:
        break;
    }
}

/* One case: the child is told, this thread takes what d is sent meanwhile, then the answers. */
static void dlgx_case(DWORD order)
{
    const char *tag = dlgx_names[order];
    DWORD start;
    int done;

    if (GetTickCount() - dlgx_started >= DLGX_LATE_MS) {
        probe_start("late");
        probe_str("skipped", tag);
        probe_end();
        return;
    }
    probe_phase(tag);
    dlgx_share->order = order;
    dlgx_share->go = order;
    start = GetTickCount();
    while (dlgx_share->done != order && GetTickCount() - start < DLGX_CALL_MS) {
        dlgx_pump(10);
    }
    done = dlgx_share->done == order;
    dlgx_pump(DLGX_SETTLE_MS);
    probe_phase("idle");
    probe_start("kc");
    probe_str("c", tag);
    probe_u32("done", (DWORD) done);
    if (done) {
        probe_hex("r", dlgx_share->answer);
        dlgx_error("err", dlgx_share->error);
        if (dlgx_share->value != 0xFFFFFFFFUL) {
            probe_hex("v", dlgx_share->value);
        }
        probe_hex("b0", dlgx_share->byte0);
        probe_u32("n", dlgx_share->length);
        if (dlgx_share->text[0] != '\0') {
            probe_str("t", dlgx_share->text);
        }
    }
    probe_end();
    dlgx_after(order, tag);
}

static void dlgx_kid_start(void)
{
    PROCESS_INFORMATION process;
    DWORD start;
    BOOL spawned;

    dlgx_share->ready = 0;
    dlgx_share->quit = 0;
    dlgx_share->go = 0;
    dlgx_share->done = 0;
    dlgx_share->dialog = (DWORD) dlgx_dialog;
    spawned = probe_spawn_self(DLGX_W_KID, &process);
    start = GetTickCount();
    while (spawned && !dlgx_share->ready && GetTickCount() - start < DLGX_READY_MS) {
        dlgx_pump(20);
    }
    if (spawned) {
        dlgx_kid_process = process.hProcess;
        CloseHandle(process.hThread);
    }
    probe_start("kid");
    probe_u32("spawned", (DWORD) (spawned != 0));
    probe_u32("ready", (DWORD) dlgx_share->ready);
    probe_end();
}

static void dlgx_kid_end(void)
{
    DWORD start = GetTickCount();
    DWORD code = 0;
    int killed = 0;

    dlgx_share->quit = 1;
    if (dlgx_kid_process == NULL) {
        return;
    }
    while (WaitForSingleObject(dlgx_kid_process, 20) != WAIT_OBJECT_0) {
        dlgx_pump(0);
        if (GetTickCount() - start >= 3000) {
            TerminateProcess(dlgx_kid_process, 0xDEAD);
            WaitForSingleObject(dlgx_kid_process, 2000);
            killed = 1;
            break;
        }
    }
    GetExitCodeProcess(dlgx_kid_process, &code);
    CloseHandle(dlgx_kid_process);
    dlgx_kid_process = NULL;
    probe_start("kidend");
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
}

static void dlgx_entry(void)
{
    static const int ids[6] = {DLGX_ID_EDIT, DLGX_ID_CHECK, DLGX_ID_STATIC,
                               DLGX_ID_LIST, DLGX_ID_THREE, DLGX_ID_PUSH};
    static const char *const names[6] = {"ed", "ck", "st", "lb", "t3", "pb"};
    DWORD order;
    int index;

    dlgx_share = dlgx_map();
    if (dlgx_share == NULL) {
        probe_start("share");
        probe_str("r", "none");
        probe_end();
        probe_check(0, "share");
        return;
    }
    dlgx_template_make();
    probe_quiet++;
    dlgx_dialog = CreateDialogIndirectParamA(dlgx_instance, (LPCDLGTEMPLATE) &dlgx_template[0],
                                             NULL, (DLGPROC) dlgx_dialog_proc, 0);
    probe_quiet--;
    probe_start("made");
    probe_set("d", dlgx_dialog);
    probe_end();
    if (dlgx_dialog == NULL) {
        probe_check(0, "dialog");
        return;
    }
    SetForegroundWindow(dlgx_dialog);
    dlgx_pump(DLGX_SETTLE_MS);
    dlgx_subclass(dlgx_dialog, "d");
    for (index = 0; index < 6; index++) {
        HWND control = GetDlgItem(dlgx_dialog, ids[index]);

        probe_start("item");
        probe_u32("id", (DWORD) ids[index]);
        probe_set("w", control);
        probe_end();
        /* The controls' 6 names and d's: PROBE.C keeps 8. */
        dlgx_subclass(control, names[index]);
    }
    dlgx_own("start", "ed", DLGX_ID_EDIT);
    dlgx_kid_start();
    if (dlgx_share->ready) {
        for (order = 1; order <= DLGX_CASES; order++) {
            dlgx_case(order);
        }
    }
    dlgx_kid_end();
    dlgx_unsubclass_all();
    DestroyWindow(dlgx_dialog);
    dlgx_dialog = NULL;
    dlgx_pump(DLGX_SETTLE_MS);
}

void w95t_entry(void)
{
    char depth[8];

    probe_no_fault_box();
    dlgx_instance = GetModuleHandleA(NULL);
    dlgx_started = GetTickCount();
    if (probe_has_argument(DLGX_W_KID)) {
        dlgx_kid();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(DLGX_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(DLGX_CODE | 0xED);
    }
    SetEnvironmentVariableA(DLGX_DEPTH, "1");
    probe_begin(DLGX_ID);
    probe_in_init(DLGX_ID);
    probe_env("start");
    if (probe_has_argument(DLGX_W_MODE)) {
        dlgx_entry();
    } else {
        probe_start("mode");
        probe_str("r", "none");
        probe_end();
        probe_check(0, "mode");
    }
    probe_env("end");
    probe_finish();
}
