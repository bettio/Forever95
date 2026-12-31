/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The common dialogs for 16-bit code. Each box is answered by its own hook,
 * so no key is needed: what the hook is shown, what comes back in each
 * structure and in the program's own buffers, what cancelling says, what the
 * modeless Find box tells its owner, and whether a file box's rows have their
 * names where the program put a procedure of its own before the list.
 */
#include "kit.h"

#include <commdlg.h>

const char w16_name[] = "W16CDLG";

/* The control the file's name is typed in, and the one the text to find is. */
#define NAME_EDIT 0x0480
/* The list of the folders. */
#define FOLDER_LIST 0x0461

static OPENFILENAME ofn;
static CHOOSECOLOR cc;
static CHOOSEFONT cf;
static LOGFONT lf;
static FINDREPLACE fr;
static COLORREF custom[16];
static char file[128];
static char title[32];
static char what[32];
static UINT name_ok;
static UINT find_message;
static UINT command;
static int asked;
static int same_structure;

UINT CALLBACK __export W16CDlgHook(HWND dialog, UINT msg, WPARAM wp, LPARAM lp)
{
    (void) wp;
    if (msg == WM_INITDIALOG) {
        w16_line("hook");
        w16_dec("ofn", lp == (LPARAM) (LPOPENFILENAME) &ofn);
        w16_dec("cc", lp == (LPARAM) (LPCHOOSECOLOR) &cc);
        w16_dec("cf", lp == (LPARAM) (LPCHOOSEFONT) &cf);
        w16_dec("dialog", IsWindow(dialog));
        w16_flush();
        PostMessage(dialog, WM_COMMAND, command, 0L);
        return TRUE;
    }
    if (msg == name_ok) {
        asked++;
        same_structure += lp == (LPARAM) (LPOPENFILENAME) &ofn && ofn.nFileOffset == 3;
    }

    return 0;
}

static FARPROC list_proc;
static int named;

LRESULT CALLBACK __export W16CDlgList(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    return CallWindowProc(list_proc, hwnd, msg, wp, lp);
}

/* Whether the second row, a folder in C:, has black in it where its name begins. */
static int row_named(HWND list)
{
    HDC dc = GetDC(list);
    RECT row;
    int black = 0;
    int x, y;

    SendMessage(list, LB_GETITEMRECT, 1, (LPARAM) (LPRECT) &row);
    for (y = row.top; y < row.bottom; y++) {
        for (x = 34; x < 64; x++) {
            black += GetPixel(dc, x, y) == RGB(0, 0, 0);
        }
    }
    ReleaseDC(list, dc);

    return black > 8;
}

UINT CALLBACK __export W16CDlgRows(HWND dialog, UINT msg, WPARAM wp, LPARAM lp)
{
    HWND list = GetDlgItem(dialog, FOLDER_LIST);

    (void) wp;
    (void) lp;
    if (msg == WM_INITDIALOG) {
        list_proc = (FARPROC) SetWindowLong(list, GWL_WNDPROC, (LONG) W16CDlgList);
        SetTimer(dialog, 1, 50, NULL);
        return TRUE;
    }
    /* The box shows once nothing waits for it. */
    if (msg == WM_TIMER && IsWindowVisible(list)) {
        KillTimer(dialog, 1);
        UpdateWindow(list);
        named = row_named(list);
        PostMessage(dialog, WM_COMMAND, IDCANCEL, 0L);
        return TRUE;
    }

    return 0;
}

LRESULT FAR PASCAL __export W16CDlgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == find_message) {
        LPFINDREPLACE told = (LPFINDREPLACE) lp;

        w16_line("find_told");
        w16_dec("same", told == (LPFINDREPLACE) &fr);
        w16_hex("flags", told->Flags, 8);
        w16_text("what", what);
        w16_dec("custom", told->lCustData);
        w16_flush();
        return 0;
    }

    return DefWindowProc(hwnd, msg, wp, lp);
}

static void titles(void)
{
    static const char *const paths[4] = {"C:\\DIR\\NAME.TXT", "C:\\DIR\\", "PLAIN", "C:\\A*.TXT"};
    int index;

    w16_line("title");
    for (index = 0; index < 4; index++) {
        title[0] = 0;
        w16_dec("answer", GetFileTitle(paths[index], title, sizeof(title)));
        w16_text("title", title);
    }
    title[0] = 0;
    w16_dec("needs", GetFileTitle(paths[0], title, 4));
    w16_text("title", title);
    w16_flush();
}

static void prepare(HWND owner, LPCSTR name)
{
    LPSTR at = (LPSTR) &ofn;
    int index;

    for (index = 0; index < sizeof(ofn); index++) {
        at[index] = 0;
    }
    lstrcpy(file, name);
    lstrcpy(title, "untouched");
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = "Text (*.txt)\0*.txt\0All (*.*)\0*.*\0";
    ofn.nFilterIndex = 2;
    ofn.lpstrFile = file;
    ofn.nMaxFile = sizeof(file);
    ofn.lpstrFileTitle = title;
    ofn.nMaxFileTitle = sizeof(title);
    ofn.lpstrInitialDir = "C:\\";
    ofn.lCustData = 0x12345678L;
    ofn.Flags = OFN_ENABLEHOOK | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    ofn.lpfnHook = W16CDlgHook;
    asked = same_structure = 0;
}

static void outcome(const char *tag, BOOL answer)
{
    w16_line(tag);
    w16_dec("answer", answer);
    w16_hex("error", CommDlgExtendedError(), 4);
    w16_text("file", file);
    w16_text("title", title);
    w16_dec("offset", ofn.nFileOffset);
    w16_dec("extension", ofn.nFileExtension);
    w16_dec("filter", ofn.nFilterIndex);
    w16_flush();
    w16_line("flags");
    w16_hex("flags", ofn.Flags, 8);
    w16_dec("asked", asked);
    w16_dec("same", same_structure);
    w16_flush();
}

static void files(HWND owner)
{
    OFSTRUCT of;
    BOOL answer;

    _lclose(OpenFile("C:\\W16CDLG.TXT", &of, OF_CREATE));
    prepare(owner, "w16cdlg.txt");
    ofn.Flags |= OFN_FILEMUSTEXIST;
    command = IDOK;
    answer = GetOpenFileName(&ofn);
    outcome("open", answer);
    prepare(owner, "w16cdlg.txt");
    command = IDCANCEL;
    answer = GetOpenFileName(&ofn);
    outcome("cancel", answer);
    prepare(owner, "new");
    ofn.lpstrDefExt = "abc";
    command = IDOK;
    answer = GetSaveFileName(&ofn);
    outcome("save", answer);
    prepare(owner, "new");
    ofn.lStructSize = 70;
    answer = GetOpenFileName(&ofn);
    outcome("size", answer);
    prepare(owner, "w16cdlg.txt");
    ofn.nMaxFile = 8;
    command = IDOK;
    answer = GetOpenFileName(&ofn);
    w16_line("short");
    w16_dec("answer", answer);
    w16_hex("error", CommDlgExtendedError(), 4);
    w16_dec("needs", *(WORD *) file);
    w16_flush();
    prepare(owner, "w16cdlg.txt");
    ofn.lpfnHook = W16CDlgRows;
    w16_line("rows");
    w16_dec("answer", GetOpenFileName(&ofn));
    w16_dec("named", named);
    w16_flush();
    OpenFile("C:\\W16CDLG.TXT", &of, OF_DELETE);
}

static void colours(HWND owner)
{
    int index;
    BOOL answer;

    for (index = 0; index < 16; index++) {
        custom[index] = RGB(index, 0, 0);
    }
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = owner;
    cc.rgbResult = RGB(0, 128, 0);
    cc.lpCustColors = custom;
    cc.Flags = CC_RGBINIT | CC_ENABLEHOOK;
    cc.lpfnHook = W16CDlgHook;
    command = IDOK;
    answer = ChooseColor(&cc);
    w16_line("colour");
    w16_dec("answer", answer);
    w16_hex("error", CommDlgExtendedError(), 4);
    w16_hex("result", cc.rgbResult, 6);
    w16_hex("custom", custom[15], 6);
    w16_hex("flags", LOWORD(cc.Flags), 4);
    w16_flush();
    cc.rgbResult = RGB(1, 2, 3);
    command = IDCANCEL;
    answer = ChooseColor(&cc);
    w16_line("colour");
    w16_dec("cancel", answer);
    w16_hex("result", cc.rgbResult, 6);
    w16_flush();
}

static void fonts(HWND owner)
{
    BOOL answer;

    lf.lfHeight = -13;
    lf.lfWeight = FW_BOLD;
    lf.lfItalic = 1;
    lstrcpy(lf.lfFaceName, "MS Sans Serif");
    cf.lStructSize = sizeof(cf);
    cf.hwndOwner = owner;
    cf.lpLogFont = &lf;
    cf.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_EFFECTS | CF_ENABLEHOOK;
    cf.rgbColors = RGB(255, 0, 0);
    cf.lpfnHook = W16CDlgHook;
    command = IDOK;
    answer = ChooseFont(&cf);
    w16_line("font");
    w16_dec("answer", answer);
    w16_hex("error", CommDlgExtendedError(), 4);
    w16_dec("height", lf.lfHeight);
    w16_dec("weight", lf.lfWeight);
    w16_dec("italic", lf.lfItalic != 0);
    w16_text("face", lf.lfFaceName);
    w16_dec("points", cf.iPointSize);
    w16_flush();
    w16_line("font2");
    w16_dec("screen", (cf.nFontType & SCREEN_FONTTYPE) != 0);
    w16_hex("style", cf.nFontType & (BOLD_FONTTYPE | ITALIC_FONTTYPE), 4);
    w16_hex("colour", cf.rgbColors, 6);
    w16_hex("flags", LOWORD(cf.Flags), 4);
    w16_flush();
}

static void printer(HWND owner)
{
    PRINTDLG pd;
    LPSTR at = (LPSTR) &pd;
    BOOL answer;
    int index;

    for (index = 0; index < sizeof(pd); index++) {
        at[index] = 0;
    }
    pd.lStructSize = sizeof(pd);
    pd.hwndOwner = owner;
    pd.Flags = PD_RETURNDEFAULT;
    answer = PrintDlg(&pd);
    w16_line("printer");
    w16_dec("answer", answer);
    w16_hex("error", CommDlgExtendedError(), 4);
    w16_dec("mode", pd.hDevMode != NULL);
    w16_dec("names", pd.hDevNames != NULL);
    w16_dec("dc", pd.hDC != NULL);
    w16_flush();
}

static void finding(HWND owner)
{
    HWND box;

    lstrcpy(what, "first");
    fr.lStructSize = sizeof(fr);
    fr.hwndOwner = owner;
    fr.Flags = FR_DOWN;
    fr.lpstrFindWhat = what;
    fr.wFindWhatLen = sizeof(what);
    fr.lCustData = 77;
    box = FindText(&fr);
    w16_line("find");
    w16_dec("box", IsWindow(box));
    w16_hex("error", CommDlgExtendedError(), 4);
    w16_dec("text", GetDlgItemText(box, NAME_EDIT, title, sizeof(title)));
    w16_text("shown", title);
    w16_flush();
    SetDlgItemText(box, NAME_EDIT, "second");
    SendMessage(box, WM_COMMAND, IDOK, 0L);
    SendMessage(box, WM_COMMAND, IDCANCEL, 0L);
    w16_line("found");
    w16_dec("box", IsWindow(box));
    w16_flush();
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    WNDCLASS wc = {0};
    HWND owner;

    name_ok = RegisterWindowMessage("commdlg_FileNameOK");
    find_message = RegisterWindowMessage("commdlg_FindReplace");
    wc.lpfnWndProc = W16CDlgProc;
    wc.hInstance = instance;
    wc.hbrBackground = GetStockObject(WHITE_BRUSH);
    wc.lpszClassName = "W16CDlg";
    RegisterClass(&wc);
    owner = CreateWindow("W16CDlg", "Owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 300, 200, NULL,
                         NULL, instance, NULL);
    w16_line("start");
    w16_hex("error", CommDlgExtendedError(), 4);
    w16_flush();
    titles();
    files(owner);
    colours(owner);
    fonts(owner);
    printer(owner);
    finding(owner);
    DestroyWindow(owner);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 30;
}
