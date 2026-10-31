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
 * The Find box Notepad opens, opened as NOTEPAD.EXE 4.00.950 opens it:
 * FindTextA with Flags FR_DOWN | FR_HIDEWHOLEWORD, a 32-byte buffer and
 * window p as the owner, and IsDialogMessageA on the box in the message loop
 * while it exists. p is a WS_OVERLAPPEDWINDOW at 40,40 320x240. Every message
 * p receives is traced, and every one GetMessageA returns. The number
 * RegisterWindowMessageA gives FINDMSGSTRING depends on the machine, so p's
 * trace shows that message as C000, and an "fr" line follows with the
 * structure as the box left it.
 *
 * Each tick of a timer does one step:
 *   - create: what FindTextA and CommDlgExtendedError answer; the box's
 *     rectangles, class, title, styles, owner, font, dialog units, default
 *     button, active window and focus; and every child's class, id, text,
 *     styles, rectangle in the box's client, visibility, state and check;
 *   - type: "ab" typed with keybd_event; the edit's text and whether Find
 *     Next is enabled;
 *   - findnext: Enter;
 *   - matchcase: Alt+C, then a click on Find Next;
 *   - up: Alt+U, then Enter;
 *   - owner: a click on p outside the box, then SetFocus on the box, as
 *     Notepad does when Find is chosen again;
 *   - cancel: Escape;
 *   - second: FindTextA again with "xyz" in the buffer and FR_MATCHCASE
 *     added, the edit's text and selection and the check boxes, then a click
 *     on Cancel.
 * Rectangles of children and the dialog units depend on the dialog font.
 */

#include "PROBE.H"

#define Q24_SCREEN_W 640
#define Q24_SCREEN_H 480
#define Q24_TICK_MS 400
#define Q24_TIMER 1

/*
 * COMMDLG.H declares the common dialogs without dllimport, so they are spelled
 * here and imported as every other probe imports its calls. The structure is
 * FINDREPLACEA, 40 bytes, as NOTEPAD.EXE fills it.
 */
typedef struct Q24FindReplace
{
    DWORD lStructSize;
    HWND hwndOwner;
    HINSTANCE hInstance;
    DWORD Flags;
    LPSTR lpstrFindWhat;
    LPSTR lpstrReplaceWith;
    WORD wFindWhatLen;
    WORD wReplaceWithLen;
    LPARAM lCustData;
    void *lpfnHook;
    LPCSTR lpTemplateName;
} Q24FindReplace;

__declspec(dllimport) HWND WINAPI FindTextA(Q24FindReplace *find);
__declspec(dllimport) DWORD WINAPI CommDlgExtendedError(void);

#define Q24_FINDMSGSTRING "commdlg_FindReplace"
#define Q24_FR_DOWN 0x00000001L
#define Q24_FR_MATCHCASE 0x00000004L
#define Q24_FR_DIALOGTERM 0x00000040L

/* Newer than the VC++ 2.0 headers, or spelled here to be sure. */
#define Q24_FR_HIDEWHOLEWORD 0x00010000L
#define Q24_DM_GETDEFID (WM_USER + 0)
#define Q24_BM_GETCHECK 0x00F0

/* How p's trace names the registered FINDMSGSTRING message. */
#define Q24_FINDMSG_TRACED 0xC000

#define Q24_SCAN_A 0x1E
#define Q24_SCAN_B 0x30
#define Q24_SCAN_C 0x2E
#define Q24_SCAN_U 0x16
#define Q24_SCAN_ALT 0x38
#define Q24_SCAN_RETURN 0x1C
#define Q24_SCAN_ESCAPE 0x01

/* The box's controls, as COMMDLG.H numbers them. */
#define Q24_ID_EDIT 0x0480
#define Q24_ID_WHOLEWORD 0x0410
#define Q24_ID_MATCHCASE 0x0411
#define Q24_ID_UP 0x0420
#define Q24_ID_DOWN 0x0421

static HWND q24_p;
static HWND q24_box;
static UINT q24_findmsg;
static Q24FindReplace q24_fr;
static char q24_what[32];
static int q24_depth;
static int q24_dispatching;
static DWORD q24_step;

static DWORD q24_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

static void q24_click(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q24_absolute(x, Q24_SCREEN_W),
                q24_absolute(y, Q24_SCREEN_H), 0, 0);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

static void q24_key(BYTE vk, BYTE scan, int up)
{
    keybd_event(vk, scan, (DWORD) (up ? KEYEVENTF_KEYUP : 0), 0);
}

static void q24_tap(BYTE vk, BYTE scan)
{
    q24_key(vk, scan, 0);
    q24_key(vk, scan, 1);
}

static void q24_alt(BYTE vk, BYTE scan)
{
    q24_key(VK_MENU, Q24_SCAN_ALT, 0);
    q24_tap(vk, scan);
    q24_key(VK_MENU, Q24_SCAN_ALT, 1);
}

static void q24_copy(char *to, const char *from, DWORD capacity)
{
    DWORD index;

    for (index = 0; index + 1 < capacity && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

/* A child's place in the box's client, from its window rectangle. */
static void q24_child_rect(HWND child, RECT *rect)
{
    POINT corner;

    GetWindowRect(child, rect);
    corner.x = rect->left;
    corner.y = rect->top;
    ScreenToClient(q24_box, &corner);
    rect->right += corner.x - rect->left;
    rect->bottom += corner.y - rect->top;
    rect->left = corner.x;
    rect->top = corner.y;
}

static void q24_children(const char *at)
{
    HWND child;
    DWORD number = 0;

    for (child = GetWindow(q24_box, GW_CHILD); child != NULL && number < 16;
         child = GetWindow(child, GW_HWNDNEXT)) {
        char text[32];
        char class_name[32];
        RECT rect;

        class_name[0] = '\0';
        GetClassNameA(child, class_name, sizeof(class_name));
        text[0] = '\0';
        GetWindowTextA(child, text, sizeof(text));
        probe_start("child");
        probe_str("at", at);
        probe_u32("n", number);
        probe_str("class", class_name);
        probe_hex("id", (DWORD) GetDlgCtrlID(child));
        probe_str("t", text);
        probe_end();
        q24_child_rect(child, &rect);
        probe_start("child_rc");
        probe_str("at", at);
        probe_u32("n", number);
        probe_rect("rc", &rect);
        probe_hex("style", (DWORD) GetWindowLongA(child, GWL_STYLE));
        probe_hex("ex", (DWORD) GetWindowLongA(child, GWL_EXSTYLE));
        probe_u32("vis", (DWORD) IsWindowVisible(child));
        probe_u32("en", (DWORD) IsWindowEnabled(child));
        if (lstrcmpiA(class_name, "Button") == 0) {
            probe_u32("check", (DWORD) SendMessageA(child, Q24_BM_GETCHECK, 0, 0));
        }
        probe_end();
        number++;
    }
}

/*
 * The trace writer keeps eight names. The first box takes four and the
 * second three, so the check boxes and radio buttons stay "other".
 */
static void q24_name_children(int second)
{
    probe_name_window(q24_box, "box");
    probe_name_window(GetDlgItem(q24_box, Q24_ID_EDIT), "edit");
    probe_name_window(GetDlgItem(q24_box, IDCANCEL), "cancel");
    if (!second) {
        probe_name_window(GetDlgItem(q24_box, IDOK), "findnext");
    }
}

static void q24_describe(const char *at)
{
    char text[32];
    RECT rect;
    RECT owner;
    RECT units;
    LOGFONTA font;
    HFONT handle;

    GetWindowRect(q24_box, &rect);
    GetWindowRect(q24_p, &owner);
    probe_start("box");
    probe_str("at", at);
    probe_rect("rc", &rect);
    probe_point("from_p", rect.left - owner.left, rect.top - owner.top);
    probe_end();
    GetClientRect(q24_box, &rect);
    probe_start("box_client");
    probe_str("at", at);
    probe_rect("rc", &rect);
    probe_end();
    text[0] = '\0';
    GetClassNameA(q24_box, text, sizeof(text));
    probe_start("box_class");
    probe_str("at", at);
    probe_str("class", text);
    text[0] = '\0';
    GetWindowTextA(q24_box, text, sizeof(text));
    probe_str("title", text);
    probe_end();
    probe_start("box_state");
    probe_str("at", at);
    probe_hex("style", (DWORD) GetWindowLongA(q24_box, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(q24_box, GWL_EXSTYLE));
    probe_window("owner", GetWindow(q24_box, GW_OWNER));
    probe_u32("vis", (DWORD) IsWindowVisible(q24_box));
    probe_u32("en", (DWORD) IsWindowEnabled(q24_box));
    probe_end();
    probe_start("box_focus");
    probe_str("at", at);
    probe_window("active", GetActiveWindow());
    probe_window("focus", GetFocus());
    probe_hex("defid", (DWORD) SendMessageA(q24_box, Q24_DM_GETDEFID, 0, 0));
    probe_end();
    handle = (HFONT) SendMessageA(q24_box, WM_GETFONT, 0, 0);
    probe_zero(&font, sizeof(font));
    probe_start("box_font");
    probe_str("at", at);
    probe_set("font", handle);
    if (handle != NULL && GetObjectA(handle, sizeof(font), &font) != 0) {
        probe_s32("height", font.lfHeight);
        probe_s32("weight", font.lfWeight);
        probe_str("face", font.lfFaceName);
    }
    probe_end();
    units.left = 0;
    units.top = 0;
    units.right = 4;
    units.bottom = 8;
    MapDialogRect(q24_box, &units);
    probe_start("box_units");
    probe_str("at", at);
    probe_point("x4y8", units.right, units.bottom);
    probe_end();
}

/* The edit's text and selection, and whether Find Next can be pressed. */
static void q24_fields(const char *at)
{
    HWND edit = GetDlgItem(q24_box, Q24_ID_EDIT);
    char text[32];
    DWORD start = 0;
    DWORD end = 0;

    text[0] = '\0';
    GetWindowTextA(edit, text, sizeof(text));
    SendMessageA(edit, EM_GETSEL, (WPARAM) &start, (LPARAM) &end);
    probe_start("fields");
    probe_str("at", at);
    probe_str("t", text);
    probe_point("sel", (long) start, (long) end);
    probe_u32("findnext", (DWORD) IsWindowEnabled(GetDlgItem(q24_box, IDOK)));
    probe_u32("case", (DWORD) SendMessageA(GetDlgItem(q24_box, Q24_ID_MATCHCASE), Q24_BM_GETCHECK,
                                           0, 0));
    probe_u32("up", (DWORD) SendMessageA(GetDlgItem(q24_box, Q24_ID_UP), Q24_BM_GETCHECK, 0, 0));
    probe_u32("down",
              (DWORD) SendMessageA(GetDlgItem(q24_box, Q24_ID_DOWN), Q24_BM_GETCHECK, 0, 0));
    probe_window("focus", GetFocus());
    probe_end();
}

static void q24_open(const char *at, const char *what, DWORD flags, int second)
{
    probe_zero(&q24_fr, sizeof(q24_fr));
    q24_copy(q24_what, what, sizeof(q24_what));
    q24_fr.lStructSize = sizeof(q24_fr);
    q24_fr.hwndOwner = q24_p;
    q24_fr.Flags = flags;
    q24_fr.lpstrFindWhat = q24_what;
    q24_fr.wFindWhatLen = sizeof(q24_what);
    q24_box = FindTextA(&q24_fr);
    probe_start("findtext");
    probe_str("at", at);
    probe_set("box", q24_box);
    probe_hex("error", CommDlgExtendedError());
    probe_hex("flags", q24_fr.Flags);
    probe_end();
    if (q24_box != NULL) {
        q24_name_children(second);
        q24_describe(at);
        q24_children(at);
        q24_fields(at);
    }
}

static void q24_click_item(int id)
{
    RECT rect;

    if (q24_box == NULL) {
        return;
    }
    GetWindowRect(GetDlgItem(q24_box, id), &rect);
    q24_click((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
}

/* A point on p that the box does not cover. */
static void q24_click_owner(void)
{
    RECT owner;
    RECT box;
    POINT spots[4];
    DWORD index;

    GetWindowRect(q24_p, &owner);
    GetWindowRect(q24_box, &box);
    spots[0].x = owner.left + 20;
    spots[0].y = owner.top + 40;
    spots[1].x = owner.right - 20;
    spots[1].y = owner.top + 40;
    spots[2].x = owner.left + 20;
    spots[2].y = owner.bottom - 20;
    spots[3].x = owner.right - 20;
    spots[3].y = owner.bottom - 20;
    for (index = 0; index < 4; index++) {
        if (!PtInRect(&box, spots[index])) {
            probe_start("owner_click");
            probe_u32("spot", index);
            probe_end();
            q24_click(spots[index].x, spots[index].y);
            return;
        }
    }
    probe_start("owner_click");
    probe_str("spot", "none");
    probe_end();
}

static void q24_tick(void)
{
    q24_step++;
    switch (q24_step) {
        case 1:
            probe_phase("create");
            q24_open("create", "", Q24_FR_DOWN | Q24_FR_HIDEWHOLEWORD, 0);
            break;

        case 2:
            probe_phase("type");
            q24_tap('A', Q24_SCAN_A);
            q24_tap('B', Q24_SCAN_B);
            break;

        case 3:
            q24_fields("type");
            probe_phase("findnext");
            q24_tap(VK_RETURN, Q24_SCAN_RETURN);
            break;

        case 4:
            q24_fields("findnext");
            probe_phase("matchcase");
            q24_alt('C', Q24_SCAN_C);
            break;

        case 5:
            q24_fields("matchcase");
            probe_phase("click_findnext");
            q24_click_item(IDOK);
            break;

        case 6:
            q24_fields("click_findnext");
            probe_phase("up");
            q24_alt('U', Q24_SCAN_U);
            break;

        case 7:
            q24_fields("up");
            probe_phase("up_enter");
            q24_tap(VK_RETURN, Q24_SCAN_RETURN);
            break;

        case 8:
            q24_fields("up_enter");
            probe_phase("owner");
            q24_click_owner();
            break;

        case 9:
            probe_start("after_owner");
            probe_window("active", GetActiveWindow());
            probe_window("focus", GetFocus());
            probe_u32("box_vis", (DWORD) IsWindowVisible(q24_box));
            probe_end();
            probe_phase("refocus");
            if (q24_box != NULL) {
                SetFocus(q24_box);
            }
            q24_fields("refocus");
            probe_start("after_refocus");
            probe_window("active", GetActiveWindow());
            probe_end();
            break;

        case 10:
            probe_phase("cancel");
            q24_tap(VK_ESCAPE, Q24_SCAN_ESCAPE);
            break;

        case 11:
            probe_start("after_cancel");
            probe_set("box", q24_box);
            probe_window("active", GetActiveWindow());
            probe_window("focus", GetFocus());
            probe_end();
            probe_phase("second");
            q24_open("second", "xyz", Q24_FR_DOWN | Q24_FR_MATCHCASE | Q24_FR_HIDEWHOLEWORD, 1);
            break;

        case 12:
            probe_phase("second_cancel");
            q24_click_item(IDCANCEL);
            break;

        case 13:
            probe_start("after_second");
            probe_set("box", q24_box);
            probe_window("active", GetActiveWindow());
            probe_end();
            break;

        default:
            probe_phase("destroy");
            KillTimer(q24_p, Q24_TIMER);
            DestroyWindow(q24_p);
            break;
    }
}

static void q24_found(void)
{
    probe_start("fr");
    probe_hex("flags", q24_fr.Flags);
    probe_str("what", q24_fr.lpstrFindWhat != NULL ? q24_fr.lpstrFindWhat : "null");
    probe_u32("len", (DWORD) q24_fr.wFindWhatLen);
    probe_end();
    if ((q24_fr.Flags & Q24_FR_DIALOGTERM) != 0) {
        q24_box = NULL;
    }
}

static LRESULT CALLBACK q24_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result = 0;

    q24_depth++;
    if (message == q24_findmsg && q24_findmsg != 0) {
        probe_trace(q24_dispatching && q24_depth == 1 ? 'D' : 'S', window, Q24_FINDMSG_TRACED,
                    wparam, lparam);
        probe_start("fr_at");
        probe_str("l", (Q24FindReplace *) lparam == &q24_fr ? "same" : "other");
        probe_end();
        q24_found();
    } else {
        probe_trace(q24_dispatching && q24_depth == 1 ? 'D' : 'S', window, message, wparam,
                    lparam);
        if (message == WM_TIMER && wparam == Q24_TIMER) {
            q24_tick();
        } else if (message == WM_PAINT) {
            PAINTSTRUCT paint;

            BeginPaint(window, &paint);
            EndPaint(window, &paint);
        } else {
            if (message == WM_DESTROY) {
                PostQuitMessage(0);
            }
            result = DefWindowProcA(window, message, wparam, lparam);
        }
    }
    probe_result(q24_findmsg != 0 && message == q24_findmsg ? Q24_FINDMSG_TRACED : message, result);
    q24_depth--;
    return result;
}

void w95t_entry(void)
{
    WNDCLASSA window_class;
    HINSTANCE instance = GetModuleHandleA(NULL);
    MSG message;
    BOOL got;

    probe_begin("Q24FIND");
    probe_trace_mouse(1);
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, q24_absolute(Q24_SCREEN_W - 1, Q24_SCREEN_W),
                q24_absolute(Q24_SCREEN_H - 1, Q24_SCREEN_H), 0, 0);
    q24_findmsg = RegisterWindowMessageA(Q24_FINDMSGSTRING);
    probe_check(q24_findmsg != 0, "findmsg");
    probe_start("raw");
    probe_hex("findmsg", (DWORD) q24_findmsg);
    probe_end();
    probe_start("findmsg");
    probe_str("range", q24_findmsg >= 0xC000 && q24_findmsg <= 0xFFFF ? "C000-FFFF" : "other");
    probe_str("again", RegisterWindowMessageA(Q24_FINDMSGSTRING) == q24_findmsg ? "same" : "other");
    probe_str("upper",
              RegisterWindowMessageA("COMMDLG_FINDREPLACE") == q24_findmsg ? "same" : "other");
    probe_end();

    window_class.style = 0;
    window_class.lpfnWndProc = q24_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = instance;
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q24";
    RegisterClassA(&window_class);

    probe_phase("create_p");
    q24_p = CreateWindowExA(0, "W95T_Q24", "Q24", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, NULL,
                            NULL, instance, NULL);
    probe_check(q24_p != NULL, "created");
    if (q24_p == NULL) {
        probe_finish();
    }
    probe_name_window(q24_p, "p");
    probe_phase("show");
    ShowWindow(q24_p, SW_SHOW);
    UpdateWindow(q24_p);
    SetTimer(q24_p, Q24_TIMER, Q24_TICK_MS, NULL);

    probe_phase("settle");
    for (;;) {
        got = GetMessageA(&message, NULL, 0, 0);
        if (got <= 0) {
            break;
        }
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        if (q24_box != NULL && IsDialogMessageA(q24_box, &message)) {
            probe_start("idm");
            probe_str("r", "1");
            probe_end();
            continue;
        }
        TranslateMessage(&message);
        q24_dispatching = 1;
        DispatchMessageA(&message);
        q24_dispatching = 0;
    }
    probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
    probe_finish();
}
