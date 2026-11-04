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
 * SHOTSU: the window system's own elements, put in fixed states one after
 * another and photographed (PROBESH), so that the same program run here and
 * on Windows 95 can be compared pixel for pixel.
 *
 * With /auto it goes through every state and ends; with "/hold N" (N in hex)
 * it stops at state N and waits, so the state can be looked at or captured
 * from outside. States, a shot each (U01.BMP ...):
 *   01-05  a dialog in MS Sans Serif 8 holding every USER32 control: buttons,
 *          check boxes (one indeterminate), radio buttons, a group box, three
 *          kinds of static text, edits (normal, read-only, disabled,
 *          password), a list box, the three combo boxes, scroll bars, static
 *          frames, rectangles, an etched line and an icon; then the focus on
 *          the check box, on a radio button, on the list box, and the
 *          drop-down list open;
 *   06-09  window frames: active and inactive, a tool window, edges, a
 *          popup with a thin border, a long caption; one maximized; a menu
 *          bar's popup open; the system menu open;
 *   0A-0F  message boxes: each icon, a long text, three-button ones;
 *   10     text in every stock font and in faces and sizes by CreateFontA;
 *   11     pens, brushes, shapes and raster operations;
 *   12     a multi-line edit and a list box scrolled.
 * A menu is photographed from WM_ENTERIDLE, which every menu loop sends, and
 * a message box from this program's own timer, which its loop dispatches.
 * The trace holds the states, the shots' CRCs and the windows' rectangles.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"
#include "W95X.H"

#define SHOTSU_ID "SHOTSU"
#define SHOTSU_TIMER 1
#define SHOTSU_TICK_MS 500
#define SHOTSU_WINDOWS 6

typedef BOOL(WINAPI *ShotsuShape)(HDC dc, int left, int top, int right, int bottom, int x1,
                                  int y1, int x2, int y2);
typedef BOOL(WINAPI *ShotsuRoundRect)(HDC dc, int left, int top, int right, int bottom,
                                      int width, int height);
typedef BOOL(WINAPI *ShotsuPolygon)(HDC dc, const POINT *points, int count);
typedef int(WINAPI *ShotsuSetRop2)(HDC dc, int mode);

typedef struct ShotsuBox
{
    const char *text;
    UINT style;
    int answer;
} ShotsuBox;

static const ShotsuBox shotsu_boxes[] = {
    {"The operation stopped.", MB_OK | MB_ICONHAND, IDOK},
    {"Do you want to save the changes?", MB_YESNO | MB_ICONQUESTION, IDNO},
    {"The disk is almost full.", MB_OKCANCEL | MB_ICONEXCLAMATION, IDCANCEL},
    {"The search is finished.", MB_YESNOCANCEL | MB_ICONASTERISK, IDCANCEL},
    {"This message is long enough to be broken over several lines by the message box, "
     "which chooses where each line ends and how wide the box becomes.",
     MB_OK, IDOK},
    {"The drive is not ready.", MB_ABORTRETRYIGNORE | MB_DEFBUTTON2 | MB_ICONHAND, IDIGNORE},
};

typedef struct ShotsuFont
{
    const char *face;
    int height;
    int weight;
    BYTE italic;
    BYTE underline;
} ShotsuFont;

static const ShotsuFont shotsu_faces[] = {
    {"MS Sans Serif", -11, 400, 0, 0}, {"MS Sans Serif", -11, 700, 0, 0},
    {"MS Sans Serif", -11, 400, 1, 0}, {"MS Sans Serif", -11, 400, 0, 1},
    {"MS Sans Serif", -13, 400, 0, 0}, {"MS Sans Serif", -16, 400, 0, 0},
    {"MS Sans Serif", -16, 700, 0, 0}, {"MS Sans Serif", -19, 400, 0, 0},
    {"MS Sans Serif", -24, 400, 0, 0}, {"Courier", -13, 400, 0, 0},
    {"Courier", -16, 400, 0, 0},       {"Small Fonts", -9, 400, 0, 0},
    {"MS Serif", -13, 400, 0, 0},      {"Arial", -13, 400, 0, 0},
    {"Times New Roman", -16, 400, 0, 0},
};

static const int shotsu_stock_fonts[] = {SYSTEM_FONT,     SYSTEM_FIXED_FONT, OEM_FIXED_FONT,
                                         ANSI_VAR_FONT,   ANSI_FIXED_FONT,   17};

static HINSTANCE shotsu_instance;
static HWND shotsu_main;
static HWND shotsu_dialog;
static HWND shotsu_windows[SHOTSU_WINDOWS];
static DWORD shotsu_state;
static DWORD shotsu_step;
static DWORD shotsu_hold;
static int shotsu_holding;
static int shotsu_menu_shot;
static int shotsu_menu_done;
static int shotsu_in_box;
static DWORD shotsu_box_ticks;
static DWORD shotsu_box;
static int shotsu_box_answer;
static char shotsu_name[8];
static char shotsu_box_caption[16];

/* ---- helpers --------------------------------------------------------------- */

static FARPROC shotsu_proc_of(const char *name)
{
    HMODULE module = GetModuleHandleA("GDI32.DLL");

    return module != NULL ? GetProcAddress(module, name) : NULL;
}

/* Shot "Unn" of the next state; answers 0 when /hold stops here. */
static int shotsu_shot(const char *what)
{
    static const char digits[] = "0123456789ABCDEF";

    shotsu_state++;
    shotsu_name[0] = 'U';
    shotsu_name[1] = digits[(shotsu_state >> 4) & 15];
    shotsu_name[2] = digits[shotsu_state & 15];
    shotsu_name[3] = '\0';
    probe_start("state");
    probe_u32("n", shotsu_state);
    probe_str("f", shotsu_name);
    probe_str("what", what);
    probe_end();
    GdiFlush();
    probe_shot(shotsu_name, 0);
    if (shotsu_hold != 0 && shotsu_state == shotsu_hold) {
        shotsu_holding = 1;
        probe_start("hold");
        probe_u32("n", shotsu_state);
        probe_end();
        return 0;
    }
    return 1;
}

static void shotsu_settle(void)
{
    MSG message;
    DWORD index;

    for (index = 0; index < SHOTSU_WINDOWS; index++) {
        if (shotsu_windows[index] != NULL) {
            UpdateWindow(shotsu_windows[index]);
        }
    }
    if (shotsu_dialog != NULL) {
        UpdateWindow(shotsu_dialog);
    }
    while (PeekMessageA(&message, NULL, WM_PAINT, WM_PAINT, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
    probe_in_park();
}

static HWND shotsu_window(DWORD exstyle, const char *title, DWORD style, int x, int y, int cx,
                          int cy, HMENU menu)
{
    HWND window = CreateWindowExA(exstyle, "W95T_SHOTSUW", title, style, x, y, cx, cy, NULL, menu,
                                  shotsu_instance, NULL);

    if (window != NULL) {
        ShowWindow(window, SW_SHOWNOACTIVATE);
    }
    return window;
}

static void shotsu_close_windows(void)
{
    DWORD index;

    for (index = 0; index < SHOTSU_WINDOWS; index++) {
        if (shotsu_windows[index] != NULL) {
            DestroyWindow(shotsu_windows[index]);
            shotsu_windows[index] = NULL;
        }
    }
}

/* ---- the dialog ---------------------------------------------------------------- */

static BOOL CALLBACK shotsu_dialog_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) wparam;
    (void) lparam;
    if (message == WM_INITDIALOG) {
        static const char *const items[] = {"Apple", "Banana", "Cherry", "Date", "Elder",
                                            "Fig"};
        DWORD index;

        for (index = 0; index < sizeof(items) / sizeof(items[0]); index++) {
            SendDlgItemMessageA(dialog, 140, LB_ADDSTRING, 0, (LPARAM) items[index]);
            SendDlgItemMessageA(dialog, 150, CB_ADDSTRING, 0, (LPARAM) items[index]);
            SendDlgItemMessageA(dialog, 151, CB_ADDSTRING, 0, (LPARAM) items[index]);
            SendDlgItemMessageA(dialog, 152, CB_ADDSTRING, 0, (LPARAM) items[index]);
        }
        SendDlgItemMessageA(dialog, 140, LB_SETCURSEL, 2, 0);
        SendDlgItemMessageA(dialog, 150, CB_SETCURSEL, 1, 0);
        SetDlgItemTextA(dialog, 151, "Typed");
        SendDlgItemMessageA(dialog, 152, CB_SETCURSEL, 3, 0);
        CheckDlgButton(dialog, 111, 1);
        CheckDlgButton(dialog, 112, 2);
        CheckRadioButton(dialog, 120, 122, 120);
        SetDlgItemTextA(dialog, 130, "Edit text");
        SetDlgItemTextA(dialog, 131, "Read only");
        SetDlgItemTextA(dialog, 132, "Disabled");
        SetDlgItemTextA(dialog, 133, "secret");
        SetScrollRange(GetDlgItem(dialog, 160), SB_CTL, 0, 100, FALSE);
        SetScrollPos(GetDlgItem(dialog, 160), SB_CTL, 30, FALSE);
        SetScrollRange(GetDlgItem(dialog, 161), SB_CTL, 0, 100, FALSE);
        SetScrollPos(GetDlgItem(dialog, 161), SB_CTL, 70, FALSE);
        return TRUE;
    }
    return FALSE;
}

static int shotsu_dialog_make(void)
{
    RECT rect;

    shotsu_dialog = CreateDialogParamA(shotsu_instance, "SHOTSUD", NULL,
                                       (DLGPROC) shotsu_dialog_proc, 0);
    if (shotsu_dialog != NULL) {
        SetWindowPos(shotsu_dialog, NULL, 20, 20, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        ShowWindow(shotsu_dialog, SW_SHOW);
        SetForegroundWindow(shotsu_dialog);
        SetFocus(GetDlgItem(shotsu_dialog, 130));
        HideCaret(GetDlgItem(shotsu_dialog, 130));
        rect.left = rect.top = rect.right = rect.bottom = 0;
        GetWindowRect(shotsu_dialog, &rect);
        probe_start("dialog");
        probe_rect("r", &rect);
        probe_end();
    }
    return 1;
}

static int shotsu_dialog_shot(void)
{
    shotsu_settle();
    return shotsu_shot("controls");
}

static int shotsu_focus(int id, const char *what)
{
    SetFocus(GetDlgItem(shotsu_dialog, id));
    shotsu_settle();
    return shotsu_shot(what);
}

static int shotsu_focus_check(void)
{
    return shotsu_focus(110, "focus_check");
}

static int shotsu_focus_radio(void)
{
    return shotsu_focus(120, "focus_radio");
}

static int shotsu_focus_list(void)
{
    return shotsu_focus(140, "focus_list");
}

static int shotsu_drop(void)
{
    SetFocus(GetDlgItem(shotsu_dialog, 150));
    SendDlgItemMessageA(shotsu_dialog, 150, CB_SHOWDROPDOWN, TRUE, 0);
    return 1;
}

static int shotsu_drop_shot(void)
{
    int result;

    shotsu_settle();
    result = shotsu_shot("dropped");
    SendDlgItemMessageA(shotsu_dialog, 150, CB_SHOWDROPDOWN, FALSE, 0);
    return result;
}

static int shotsu_dialog_end(void)
{
    DestroyWindow(shotsu_dialog);
    shotsu_dialog = NULL;
    return 1;
}

/* ---- window frames and menus ------------------------------------------------------ */

static int shotsu_frames(void)
{
    shotsu_windows[1] = shotsu_window(0, "Inactive", WS_OVERLAPPEDWINDOW, 340, 20, 280, 150,
                                      NULL);
    shotsu_windows[2] = shotsu_window(WS_EX_TOOLWINDOW, "Tool", WS_CAPTION | WS_SYSMENU |
                                          WS_THICKFRAME, 340, 190, 200, 100, NULL);
    shotsu_windows[3] = shotsu_window(WS_EX_DLGMODALFRAME | WS_EX_CLIENTEDGE,
                                      "A caption far too long to fit in the title bar of a "
                                      "window this narrow",
                                      WS_CAPTION | WS_SYSMENU, 20, 260, 300, 110, NULL);
    shotsu_windows[4] = shotsu_window(0, "", WS_POPUP | WS_BORDER, 340, 310, 200, 60, NULL);
    shotsu_windows[0] = shotsu_window(0, "Active", WS_OVERLAPPEDWINDOW | WS_VSCROLL | WS_HSCROLL,
                                      20, 20, 300, 220, LoadMenuA(shotsu_instance, "SHOTSUM"));
    if (shotsu_windows[0] != NULL) {
        SetScrollRange(shotsu_windows[0], SB_VERT, 0, 100, FALSE);
        SetScrollPos(shotsu_windows[0], SB_VERT, 40, TRUE);
        SetScrollRange(shotsu_windows[0], SB_HORZ, 0, 10, FALSE);
        SetScrollPos(shotsu_windows[0], SB_HORZ, 2, TRUE);
        SetForegroundWindow(shotsu_windows[0]);
    }
    return 1;
}

static int shotsu_frames_shot(void)
{
    shotsu_settle();
    return shotsu_shot("frames");
}

static int shotsu_maximize(void)
{
    ShowWindow(shotsu_windows[0], SW_MAXIMIZE);
    return 1;
}

static int shotsu_maximize_shot(void)
{
    int result;

    shotsu_settle();
    result = shotsu_shot("maximized");
    if (result) {
        ShowWindow(shotsu_windows[0], SW_RESTORE);
    }
    return result;
}

static int shotsu_menu_open(void)
{
    shotsu_settle();
    shotsu_menu_shot = 1;
    shotsu_menu_done = 0;
    probe_in_watch(4000);
    probe_in_chord(VK_MENU, 'F');
    return 1;
}

static int shotsu_menu_wait(void)
{
    if (!shotsu_menu_done) {
        return 0;
    }
    probe_in_watch_off();
    return 1;
}

static int shotsu_sysmenu_open(void)
{
    shotsu_menu_shot = 2;
    shotsu_menu_done = 0;
    probe_in_watch(4000);
    probe_in_chord(VK_MENU, VK_SPACE);
    return 1;
}

static int shotsu_frames_end(void)
{
    shotsu_close_windows();
    return 1;
}

/* ---- message boxes ---------------------------------------------------------------- */

static int shotsu_box_step(void)
{
    const ShotsuBox *box = &shotsu_boxes[shotsu_box];
    int answer;

    shotsu_box_caption[0] = 'B';
    shotsu_box_caption[1] = 'o';
    shotsu_box_caption[2] = 'x';
    shotsu_box_caption[3] = ' ';
    shotsu_box_caption[4] = (char) ('1' + shotsu_box);
    shotsu_box_caption[5] = '\0';
    shotsu_in_box = 1;
    shotsu_box_ticks = 0;
    shotsu_box_answer = box->answer;
    answer = MessageBoxA(shotsu_main, box->text, shotsu_box_caption, box->style);
    shotsu_in_box = 0;
    probe_start("box");
    probe_u32("i", shotsu_box);
    probe_s32("r", answer);
    probe_end();
    if (shotsu_holding) {
        return 0;
    }
    shotsu_box++;
    return shotsu_box >= sizeof(shotsu_boxes) / sizeof(shotsu_boxes[0]);
}

/*
 * Inside a message box's loop: the second tick photographs it, the third
 * presses Enter (its default button); should it still be up, Escape, then its
 * answer posted to it.
 */
static void shotsu_box_tick(void)
{
    HWND box = FindWindowA("#32770", shotsu_box_caption);

    shotsu_box_ticks++;
    if (shotsu_box_ticks == 2) {
        RECT rect;

        rect.left = rect.top = rect.right = rect.bottom = 0;
        if (box != NULL) {
            GetWindowRect(box, &rect);
        }
        probe_start("boxrc");
        probe_set("w", box);
        probe_rect("r", &rect);
        probe_end();
        probe_in_park();
        if (box != NULL) {
            UpdateWindow(box);
        }
        if (!shotsu_shot("box")) {
            return;
        }
    } else if (shotsu_box_ticks == 3 && box != NULL) {
        probe_in_key(VK_RETURN);
    } else if (shotsu_box_ticks == 5 && box != NULL) {
        probe_in_key(VK_ESCAPE);
    } else if (shotsu_box_ticks == 7 && box != NULL) {
        PostMessageA(box, WM_COMMAND, (WPARAM) shotsu_box_answer, 0);
    }
}

/* ---- fonts, drawing, scrolled controls ------------------------------------------------ */

static void shotsu_paint_fonts(HDC dc)
{
    static const char sample[] = "The quick brown fox jumps 0123456789";
    char line[96];
    int y = 4;
    DWORD index;

    SetBkMode(dc, TRANSPARENT);
    for (index = 0; index < sizeof(shotsu_stock_fonts) / sizeof(shotsu_stock_fonts[0]); index++) {
        HGDIOBJ old = SelectObject(dc, GetStockObject(shotsu_stock_fonts[index]));
        TEXTMETRIC metrics;

        line[0] = (char) ('0' + index);
        line[1] = ' ';
        lstrcpyA(line + 2, sample);
        TextOutA(dc, 4, y, line, lstrlenA(line));
        GetTextMetricsA(dc, &metrics);
        y += metrics.tmHeight + 2;
        SelectObject(dc, old);
    }
    for (index = 0; index < sizeof(shotsu_faces) / sizeof(shotsu_faces[0]); index++) {
        const ShotsuFont *font = &shotsu_faces[index];
        HFONT made = CreateFontA(font->height, 0, 0, 0, font->weight, font->italic,
                                 font->underline, 0, ANSI_CHARSET, OUT_DEFAULT_PRECIS,
                                 CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, font->face);
        HGDIOBJ old = SelectObject(dc, made);
        TEXTMETRIC metrics;

        lstrcpyA(line, font->face);
        lstrcatA(line, ": ");
        lstrcatA(line, sample);
        TextOutA(dc, 4, y, line, lstrlenA(line));
        GetTextMetricsA(dc, &metrics);
        y += metrics.tmHeight + 1;
        SelectObject(dc, old);
        DeleteObject(made);
    }
}

static void shotsu_paint_drawing(HDC dc)
{
    static const int styles[] = {PS_SOLID, PS_DASH, PS_DOT, PS_DASHDOT, PS_DASHDOTDOT};
    static const int hatches[] = {HS_HORIZONTAL, HS_VERTICAL, HS_FDIAGONAL, HS_BDIAGONAL, HS_CROSS,
                                  HS_DIAGCROSS};
    ShotsuShape pie = (ShotsuShape) shotsu_proc_of("Pie");
    ShotsuShape chord = (ShotsuShape) shotsu_proc_of("Chord");
    ShotsuShape arc = (ShotsuShape) shotsu_proc_of("Arc");
    ShotsuRoundRect round_rect = (ShotsuRoundRect) shotsu_proc_of("RoundRect");
    ShotsuPolygon polygon = (ShotsuPolygon) shotsu_proc_of("Polygon");
    ShotsuSetRop2 set_rop2 = (ShotsuSetRop2) shotsu_proc_of("SetROP2");
    DWORD index;
    POINT points[5];

    for (index = 0; index < 5; index++) {
        HPEN pen = CreatePen(styles[index], 1, RGB(0, 0, 128));
        HGDIOBJ old = SelectObject(dc, pen);

        MoveToEx(dc, 10, (int) (10 + 8 * index), NULL);
        LineTo(dc, 200, (int) (10 + 8 * index));
        SelectObject(dc, old);
        DeleteObject(pen);
    }
    for (index = 0; index < 3; index++) {
        HPEN pen = CreatePen(PS_SOLID, (int) (2 * index + 2), RGB(128, 0, 0));
        HGDIOBJ old = SelectObject(dc, pen);

        MoveToEx(dc, 220, (int) (10 + 14 * index), NULL);
        LineTo(dc, 380, (int) (40 + 14 * index));
        SelectObject(dc, old);
        DeleteObject(pen);
    }
    for (index = 0; index < 6; index++) {
        HBRUSH brush = CreateHatchBrush(hatches[index], RGB(0, 128, 0));
        HGDIOBJ old = SelectObject(dc, brush);

        Rectangle(dc, (int) (10 + 50 * index), 60, (int) (54 + 50 * index), 100);
        SelectObject(dc, old);
        DeleteObject(brush);
    }
    SelectObject(dc, GetStockObject(LTGRAY_BRUSH));
    Ellipse(dc, 10, 110, 90, 170);
    if (round_rect != NULL) {
        round_rect(dc, 100, 110, 180, 170, 20, 20);
    }
    if (pie != NULL) {
        pie(dc, 190, 110, 270, 170, 270, 140, 190, 110);
    }
    if (chord != NULL) {
        chord(dc, 280, 110, 360, 170, 360, 120, 280, 160);
    }
    if (arc != NULL) {
        arc(dc, 370, 110, 450, 170, 450, 140, 370, 140);
    }
    if (polygon != NULL) {
        points[0].x = 470;
        points[0].y = 170;
        points[1].x = 500;
        points[1].y = 110;
        points[2].x = 530;
        points[2].y = 170;
        points[3].x = 470;
        points[3].y = 130;
        points[4].x = 530;
        points[4].y = 130;
        polygon(dc, points, 5);
    }
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    SetBkMode(dc, OPAQUE);
    SetBkColor(dc, RGB(255, 255, 0));
    TextOutA(dc, 10, 180, "Opaque text", 11);
    SetBkMode(dc, TRANSPARENT);
    TextOutA(dc, 120, 180, "Transparent text", 16);
    if (set_rop2 != NULL) {
        set_rop2(dc, R2_XORPEN);
        SelectObject(dc, GetStockObject(WHITE_PEN));
        MoveToEx(dc, 10, 210, NULL);
        LineTo(dc, 300, 210);
        set_rop2(dc, R2_NOT);
        MoveToEx(dc, 10, 214, NULL);
        LineTo(dc, 300, 214);
        set_rop2(dc, R2_COPYPEN);
        SelectObject(dc, GetStockObject(BLACK_PEN));
    }
}

static int shotsu_fonts(void)
{
    shotsu_windows[0] = shotsu_window(0, "Fonts", WS_OVERLAPPEDWINDOW, 0, 0, 640, 470, NULL);
    SetWindowLongA(shotsu_windows[0], 0, 1);
    SetForegroundWindow(shotsu_windows[0]);
    return 1;
}

static int shotsu_fonts_shot(void)
{
    int result;

    shotsu_settle();
    result = shotsu_shot("fonts");
    if (result) {
        shotsu_close_windows();
    }
    return result;
}

static int shotsu_drawing(void)
{
    shotsu_windows[0] = shotsu_window(0, "Drawing", WS_OVERLAPPEDWINDOW, 20, 20, 560, 270, NULL);
    SetWindowLongA(shotsu_windows[0], 0, 2);
    SetForegroundWindow(shotsu_windows[0]);
    return 1;
}

static int shotsu_drawing_shot(void)
{
    int result;

    shotsu_settle();
    result = shotsu_shot("drawing");
    if (result) {
        shotsu_close_windows();
    }
    return result;
}

static int shotsu_scrolled(void)
{
    static const char text[] =
        "First line of a text longer than the box\r\nSecond line\r\nThird line\r\nFourth\r\n"
        "Fifth\r\nSixth\r\nSeventh\r\nEighth\r\nNinth\r\nTenth\r\nEleventh\r\nTwelfth";
    HWND edit;
    HWND list;
    DWORD index;

    shotsu_windows[0] = shotsu_window(0, "Scrolled", WS_OVERLAPPEDWINDOW, 20, 20, 420, 220, NULL);
    edit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", text,
                           WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE |
                               ES_AUTOVSCROLL | ES_AUTOHSCROLL,
                           8, 8, 200, 120, shotsu_windows[0], (HMENU) 1, shotsu_instance, NULL);
    list = CreateWindowExA(WS_EX_CLIENTEDGE, "LISTBOX", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL |
                           LBS_NOTIFY, 220, 8, 160, 120, shotsu_windows[0], (HMENU) 2,
                           shotsu_instance, NULL);
    for (index = 0; index < 20; index++) {
        char item[8];

        item[0] = 'I';
        item[1] = 't';
        item[2] = 'e';
        item[3] = 'm';
        item[4] = ' ';
        item[5] = (char) ('A' + index);
        item[6] = '\0';
        SendMessageA(list, LB_ADDSTRING, 0, (LPARAM) item);
    }
    SendMessageA(list, LB_SETTOPINDEX, 6, 0);
    SendMessageA(list, LB_SETCURSEL, 8, 0);
    SendMessageA(edit, EM_LINESCROLL, 0, 4);
    SetForegroundWindow(shotsu_windows[0]);
    SetFocus(list);
    return 1;
}

static int shotsu_scrolled_shot(void)
{
    int result;

    shotsu_settle();
    result = shotsu_shot("scrolled");
    if (result) {
        shotsu_close_windows();
    }
    return result;
}

static int shotsu_end(void)
{
    KillTimer(shotsu_main, SHOTSU_TIMER);
    probe_env("end");
    DestroyWindow(shotsu_main);
    return 1;
}

typedef int (*ShotsuStep)(void);

static const ShotsuStep shotsu_steps[] = {
    shotsu_dialog_make, shotsu_dialog_shot,  shotsu_focus_check,  shotsu_focus_radio,
    shotsu_focus_list,  shotsu_drop,         shotsu_drop_shot,    shotsu_dialog_end,
    shotsu_frames,      shotsu_frames_shot,  shotsu_maximize,     shotsu_maximize_shot,
    shotsu_menu_open,   shotsu_menu_wait,    shotsu_sysmenu_open, shotsu_menu_wait,
    shotsu_frames_end,  shotsu_box_step,     shotsu_fonts,        shotsu_fonts_shot,
    shotsu_drawing,     shotsu_drawing_shot, shotsu_scrolled,     shotsu_scrolled_shot,
    shotsu_end,
};

static void shotsu_tick(void)
{
    if (shotsu_in_box) {
        if (!shotsu_holding) {
            shotsu_box_tick();
        }
        return;
    }
    if (shotsu_holding) {
        return;
    }
    if (shotsu_step < sizeof(shotsu_steps) / sizeof(shotsu_steps[0]) &&
        shotsu_steps[shotsu_step]()) {
        shotsu_step++;
    }
}

/* ---- procedures and program ------------------------------------------------------------ */

static LRESULT CALLBACK shotsu_main_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_TIMER && wparam == SHOTSU_TIMER) {
        shotsu_tick();
        return 0;
    }
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static LRESULT CALLBACK shotsu_window_proc(HWND window, UINT message, WPARAM wparam,
                                           LPARAM lparam)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(window, &paint);
        LONG kind = GetWindowLongA(window, 0);

        if (kind == 1) {
            shotsu_paint_fonts(dc);
        } else if (kind == 2) {
            shotsu_paint_drawing(dc);
        }
        EndPaint(window, &paint);
        return 0;
    }
    if (message == WM_ENTERIDLE && shotsu_menu_shot != 0 && !shotsu_menu_done) {
        /* The menu is drawn and the loop has nothing to do: photograph it, then close it. */
        int kept = shotsu_shot(shotsu_menu_shot == 1 ? "menu" : "sysmenu");

        shotsu_menu_shot = 0;
        if (kept) {
            shotsu_menu_done = 1;
            probe_in_key(VK_ESCAPE);
            probe_in_key(VK_ESCAPE);
        }
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void shotsu_register(const char *name, WNDPROC proc, int extra, int background)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.cbWndExtra = extra;
    wc.hInstance = shotsu_instance;
    wc.hIcon = LoadIconA(shotsu_instance, "SHOTSUI");
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (background + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

void w95t_entry(void)
{
    MSG message;

    probe_no_fault_box();
    probe_begin(SHOTSU_ID);
    probe_in_init(SHOTSU_ID);
    shotsu_instance = GetModuleHandleA(NULL);
    shotsu_hold = probe_argument_hex("/hold");
    probe_env("start");
    probe_in_park();
    shotsu_register("W95T_SHOTSU", shotsu_main_proc, 0, COLOR_WINDOW);
    shotsu_register("W95T_SHOTSUW", shotsu_window_proc, 4, COLOR_WINDOW);
    shotsu_main = CreateWindowExA(0, "W95T_SHOTSU", "SHOTSU", WS_POPUP, 0, 0, 1, 1, NULL, NULL,
                                  shotsu_instance, NULL);
    probe_name_window(shotsu_main, "s");
    SetTimer(shotsu_main, SHOTSU_TIMER, SHOTSU_TICK_MS, NULL);
    while (GetMessageA(&message, NULL, 0, 0)) {
        if (shotsu_dialog == NULL || !IsDialogMessageA(shotsu_dialog, &message)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
    }
    probe_check(!IsWindow(shotsu_main), "closed");
    probe_finish();
}
