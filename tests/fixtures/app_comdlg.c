/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The common dialogs program: Notepad's six COMDLG32 calls and PrintDlgA.
 * Open and Save As, cancelled by a hook as their boxes come up, answer FALSE
 * with no error, which is what keeps Notepad from asking again; ended by
 * the hook itself they answer what it ended them with. One name typed where
 * several may be picked ends in two NULs, and wants room for both. Page Setup
 * and Print, told not to warn, answer that
 * there is no printer; an old-style Open box ended by its hook answers what
 * the hook said; a Find structure of another size or naming no owner
 * gets no box; and
 * GetFileTitleA reads a path as Windows 95 did. The Font box lists Terminal,
 * but not when CF_NOVECTORFONTS asks it to leave out the OEM_CHARSET
 * families, as WordPad's Font box asks. It reports what it found in its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) int __stdcall GetOpenFileNameA(void *lpofn);
__declspec(dllimport) int __stdcall GetSaveFileNameA(void *lpofn);
__declspec(dllimport) int __stdcall PageSetupDlgA(void *lppsd);
__declspec(dllimport) int __stdcall PrintDlgA(void *lppd);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void *__stdcall FindTextA(void *lpfr);
__declspec(dllimport) unsigned long __stdcall CommDlgExtendedError(void);
__declspec(dllimport) int __stdcall ChooseFontA(void *lpcf);
__declspec(dllimport) short __stdcall GetFileTitleA(const char *lpszFile, char *lpszTitle,
                                                    unsigned short cbBuf);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static unsigned long structure[32];

__declspec(dllimport) void *__stdcall GetParent(void *hWnd);
__declspec(dllimport) int __stdcall EndDialog(void *hDlg, int nResult);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, long *lpRect);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);

#define WM_NOTIFY 0x004EU
#define WM_COMMAND 0x0111U
#define IDCANCEL 2U
#define CDN_INITDONE ((unsigned long) -601L)
#define CDN_TYPECHANGE ((unsigned long) -607L)
#define WM_KEYDOWN 0x0100U
#define VK_END 0x23U
#define CMB1 0x0470
#define OFN_ENABLEHOOK 0x00000020UL
#define OFN_ALLOWMULTISELECT 0x00000200UL
#define OFN_EXPLORER 0x00080000UL

/* The hook cancels the box as soon as it is up: its parent is the box. */
static unsigned int __stdcall cancel_hook(void *child, unsigned int message, unsigned int wparam,
                                          long lparam)
{
    (void) wparam;

    if (message == WM_NOTIFY && ((const unsigned long *) lparam)[2] == CDN_INITDONE) {
        PostMessageA(GetParent(child), WM_COMMAND, IDCANCEL, 0);
    }

    return 0;
}

static int check_cancelled(void)
{
    int answer[2];
    unsigned long error[2];

    app_fill(structure, 0, sizeof(structure));
    structure[0] = 76;
    structure[13] = OFN_EXPLORER | OFN_ENABLEHOOK;
    structure[17] = (unsigned long) cancel_hook;
    CALL(answer[0] = GetOpenFileNameA(structure));
    CALL(error[0] = CommDlgExtendedError());
    CALL(answer[1] = GetSaveFileNameA(structure));
    CALL(error[1] = CommDlgExtendedError());

    return !answer[0] && !answer[1] && error[0] == 0 && error[1] == 0;
}

#define CDERR_DIALOGFAILURE 0xFFFFUL

/* What end_hook ends the box with. */
static int end_result;

static unsigned int __stdcall end_hook(void *child, unsigned int message, unsigned int wparam,
                                       long lparam)
{
    (void) wparam;

    if (message == WM_NOTIFY && ((const unsigned long *) lparam)[2] == CDN_INITDONE) {
        EndDialog(GetParent(child), end_result);
    }

    return 0;
}

/* A box the hook ends with @p result: what the call answers, its error, and the name left alone. */
static int ended_with(int result, int save, int wanted, unsigned long error)
{
    static char name[260] = "kept";
    int answer;
    unsigned long extended;

    end_result = result;
    app_fill(structure, 0, sizeof(structure));
    structure[0] = 76;
    structure[7] = (unsigned long) name;
    structure[8] = sizeof(name);
    structure[13] = OFN_EXPLORER | OFN_ENABLEHOOK;
    structure[17] = (unsigned long) end_hook;
    CALL(answer = save ? GetSaveFileNameA(structure) : GetOpenFileNameA(structure));
    CALL(extended = CommDlgExtendedError());

    return answer == wanted && extended == error && app_text_equal(name, "kept");
}

/*
 * A viewer's hook ends its box with 1 for its own button, which plays a
 * slideshow of names it keeps itself, and plays only when the call answers
 * TRUE. Any number but 0 and 1 is a failed box (PROVISIONAL).
 */
static int check_ended_by_hook(void)
{
    return ended_with(1, 0, 1, 0) && ended_with(1, 1, 1, 0) && ended_with(0, 0, 0, 0) &&
           ended_with(2, 0, 0, CDERR_DIALOGFAILURE) && ended_with(-1, 0, 0, CDERR_DIALOGFAILURE);
}

#define WM_SETTEXT 0x000CU
#define IDOK 1U
#define EDT1 0x0480
#define FNERR_BUFFERTOOSMALL 0x3003UL

/* The hook types a name, as a person would, and presses Open. */
static unsigned int __stdcall name_hook(void *child, unsigned int message, unsigned int wparam,
                                        long lparam)
{
    (void) wparam;

    if (message == WM_NOTIFY && ((const unsigned long *) lparam)[2] == CDN_INITDONE) {
        void *box = GetParent(child);

        SendMessageA(GetDlgItem(box, EDT1), WM_SETTEXT, 0, (long) "NEW.TXT");
        PostMessageA(box, WM_COMMAND, IDOK, 0);
    }

    return 0;
}

/* What the box answers in a buffer of @p room, full of an older name's letters. */
static int answer_in(char *name, unsigned long room, unsigned long flags)
{
    int answer;

    for (int index = 1; index < 260; index++) {
        name[index] = 'x';
    }
    name[0] = '\0';
    app_fill(structure, 0, sizeof(structure));
    structure[0] = 76;
    structure[7] = (unsigned long) name;
    structure[8] = room;
    structure[13] = OFN_EXPLORER | OFN_ENABLEHOOK | flags;
    structure[17] = (unsigned long) name_hook;
    CALL(answer = GetOpenFileNameA(structure));

    return answer;
}

static int check_second_nul(void)
{
    static char name[260];
    unsigned long length = 0;
    unsigned long error;

    if (!answer_in(name, sizeof(name), 0)) {
        return 0;
    }
    while (name[length] != '\0') {
        length++;
    }
    /* One file alone: its NUL, and room for no more. */
    if (length < 7 || name[length + 1] != 'x' || !answer_in(name, length + 1, 0) ||
        name[length + 1] != 'x') {
        return 0;
    }
    if (!answer_in(name, length + 2, OFN_ALLOWMULTISELECT) || name[length] != '\0' ||
        name[length + 1] != '\0' || name[length + 2] != 'x') {
        return 0;
    }
    if (answer_in(name, length + 1, OFN_ALLOWMULTISELECT)) {
        return 0;
    }
    CALL(error = CommDlgExtendedError());

    return error == FNERR_BUFFERTOOSMALL && *(const unsigned short *) name == length + 2;
}

/* nFilterIndex as CDN_TYPECHANGE told it, 0 while none came. */
static unsigned long type_told;

/*
 * End moves the box's closed type list to its last type (Down would open the
 * list: the box gives it the extended UI), then the box is cancelled: the box
 * takes the new type as chosen, as a person picking it with the keys expects
 * (Paint's Save As saved in the type shown before).
 */
static unsigned int __stdcall type_hook(void *child, unsigned int message, unsigned int wparam,
                                        long lparam)
{
    (void) wparam;

    if (message == WM_NOTIFY) {
        const unsigned long *notice = (const unsigned long *) lparam;
        void *box = GetParent(child);

        if (notice[2] == CDN_INITDONE) {
            SendMessageA(GetDlgItem(box, CMB1), WM_KEYDOWN, VK_END, 0);
            PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
        } else if (notice[2] == CDN_TYPECHANGE) {
            type_told = ((const unsigned long *) notice[3])[6];
        }
    }

    return 0;
}

static int check_type_keys(void)
{
    static char name[260];
    int answer;

    app_fill(structure, 0, sizeof(structure));
    structure[0] = 76;
    structure[3] = (unsigned long) "First\0*.bmp\0Second\0*.pcx\0";
    structure[6] = 1;
    structure[7] = (unsigned long) name;
    structure[8] = sizeof(name);
    structure[13] = OFN_EXPLORER | OFN_ENABLEHOOK;
    structure[17] = (unsigned long) type_hook;
    CALL(answer = GetSaveFileNameA(structure));

    return !answer && type_told == 2;
}

#define WM_INITDIALOG 0x0110U
#define CB_SETCURSEL 0x014EU
#define IDABORT 3U

/* How the hook below ends its box: the command it posts, and the answer it gives with it. */
static unsigned int end_command;
static long end_answer;

/* A hook of the old-style box chooses the second type, then ends the box itself. */
static unsigned int __stdcall ending_hook(void *box, unsigned int message, unsigned int wparam,
                                          long lparam)
{
    (void) wparam;
    (void) lparam;

    if (message == WM_INITDIALOG) {
        SendMessageA(GetDlgItem(box, CMB1), CB_SETCURSEL, 1, 0);
        PostMessageA(box, WM_COMMAND, end_command, end_answer);
    }

    return 0;
}

/* Whether a box ended so answers that, having told which type was chosen last. */
static int ends_with(unsigned int command, long told, int expected)
{
    static char name[260];
    int answer;

    app_fill(structure, 0, sizeof(structure));
    structure[0] = 76;
    structure[3] = (unsigned long) "First\0*.bmp\0Second\0*.pcx\0";
    structure[6] = 1;
    structure[7] = (unsigned long) name;
    structure[8] = sizeof(name);
    structure[13] = OFN_ENABLEHOOK;
    structure[17] = (unsigned long) ending_hook;
    end_command = command;
    end_answer = told;
    CALL(answer = GetOpenFileNameA(structure));

    return answer == expected && structure[6] == 2;
}

/* The hook's answer is the box's when it is TRUE and nothing else (PROVISIONAL). */
static int check_hook_ends(void)
{
    return ends_with(IDABORT, 1, 1) && ends_with(IDABORT, 0, 0) && ends_with(IDABORT, 2, 0) &&
           ends_with(IDCANCEL, 0, 0);
}

#define PD_NOWARNING 0x00000080UL
#define PD_RETURNDEFAULT 0x00000400UL
#define PSD_NOWARNING 0x00000080UL
#define PSD_RETURNDEFAULT 0x00000400UL
#define PDERR_NODEFAULTPRN 0x1008UL
#define CDERR_STRUCTSIZE 0x0001UL

/* One no-printer call: FALSE, PDERR_NODEFAULTPRN and the last error it leaves. */
static int no_printer(int print, unsigned long flags, unsigned long left)
{
    int answer;
    unsigned long error;
    unsigned long extended;

    app_fill(structure, 0, sizeof(structure));
    structure[0] = print ? 66 : 84;
    structure[print ? 5 : 4] = flags;
    SetLastError(0x1234);
    CALL(answer = print ? PrintDlgA(structure) : PageSetupDlgA(structure));
    CALL(error = GetLastError());
    CALL(extended = CommDlgExtendedError());

    return !answer && error == left && extended == PDERR_NODEFAULTPRN;
}

/*
 * No printer (86B, 99B): PrintDlgA asking for the default's handles alone
 * keeps the last error; every other call, here told not to warn, leaves 0,
 * PSD_RETURNDEFAULT included; a structure of another size is refused.
 */
static int check_no_printer(void)
{
    int answer;
    unsigned long extended;

    app_fill(structure, 0, sizeof(structure));
    CALL(answer = PageSetupDlgA(structure));
    CALL(extended = CommDlgExtendedError());

    return no_printer(1, PD_RETURNDEFAULT, 0x1234) && no_printer(1, PD_NOWARNING, 0) &&
           no_printer(0, PSD_NOWARNING, 0) &&
           no_printer(0, PSD_NOWARNING | PSD_RETURNDEFAULT, 0) && !answer &&
           extended == CDERR_STRUCTSIZE;
}

/* A Find structure of another size, or naming no owner, gets no box (86F:266-277). */
static int check_find(void)
{
    void *box[2];
    unsigned long error[2];

    app_fill(structure, 0, sizeof(structure));
    CALL(box[0] = FindTextA(structure));
    CALL(error[0] = CommDlgExtendedError());
    structure[0] = 40;
    CALL(box[1] = FindTextA(structure));
    CALL(error[1] = CommDlgExtendedError());

    return box[0] == 0 && error[0] == CDERR_STRUCTSIZE && box[1] == 0 &&
           error[1] == CDERR_DIALOGFAILURE;
}

/*
 * This program is a 4.0 one, so its titles are the names the shell shows:
 * FILE.TXT is "File", its extension registered (86F:11-29); a folder's path
 * has none, and the 3.x parse refuses it.
 */
static int check_title(void)
{
    char title[16];
    short answer[4];

    app_fill(title, 'X', sizeof(title));
    CALL(answer[0] = GetFileTitleA("C:\\DIR\\FILE.TXT", title, sizeof(title)));
    int copied = answer[0] == 0 && app_text_equal(title, "File");

    app_fill(title, 'X', sizeof(title));
    CALL(answer[1] = GetFileTitleA("C:\\DIR\\FILE.TXT", title, 4));
    CALL(answer[2] = GetFileTitleA("C:\\DIR\\", title, sizeof(title)));
    CALL(answer[3] = GetFileTitleA("C:\\DIR\\FILE.TXT", 0, 0));

    return copied && answer[1] == 5 && title[0] == 'X' && answer[2] == -1 && answer[3] == 5;
}

#define CB_FINDSTRINGEXACT 0x0158U
#define CB_ERR (-1L)
#define CF_SCREENFONTS 0x00000001UL
#define CF_ENABLEHOOK 0x00000008UL
#define CF_NOVECTORFONTS 0x00000800UL

/* Where the Font box's face list held Terminal as it came up: CB_ERR for nowhere, -2 untold. */
static long terminal_at;

static unsigned int __stdcall font_hook(void *box, unsigned int message, unsigned int wparam,
                                        long lparam)
{
    (void) wparam;
    (void) lparam;

    if (message == WM_INITDIALOG) {
        terminal_at = SendMessageA(GetDlgItem(box, CMB1), CB_FINDSTRINGEXACT, (unsigned int) -1,
                                   (long) "Terminal");
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
    }

    return 0;
}

#define WM_TIMER 0x0113U
#define SAMPLE_TIMER 9U
#define STC5 1092
#define SHADOW 0x00808080UL
#define BLACK 0x00000000UL

/* The sample's frame on the screen, its outer and inner left columns, once the box has painted. */
static unsigned long sample_outer;
static unsigned long sample_inner;

static unsigned int __stdcall sample_hook(void *box, unsigned int message, unsigned int wparam,
                                          long lparam)
{
    (void) lparam;
    if (message == WM_INITDIALOG) {
        SetTimer(box, SAMPLE_TIMER, 100, 0);
    } else if (message == WM_TIMER && wparam == SAMPLE_TIMER) {
        long place[4];
        void *screen = GetDC(0);

        KillTimer(box, SAMPLE_TIMER);
        GetWindowRect(GetDlgItem(box, STC5), place);
        sample_outer = GetPixel(screen, place[0], place[1] + 5);
        sample_inner = GetPixel(screen, place[0] + 1, place[1] + 5);
        ReleaseDC(0, screen);
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
        return 1;
    }

    return 0;
}

/*
 * The sample drawn in a sunken frame round the sample's place, as Windows 95
 * framed it under WordPad's Format > Font (run 12's WP12).
 */
static int sample_framed(void)
{
    static unsigned char face[60];

    sample_outer = 0xFFFFFFFFUL;
    sample_inner = 0xFFFFFFFFUL;
    app_fill(structure, 0, sizeof(structure));
    structure[0] = 60;
    structure[3] = (unsigned long) face;
    structure[5] = CF_SCREENFONTS | CF_ENABLEHOOK;
    structure[8] = (unsigned long) sample_hook;
    CALL(ChooseFontA(structure));

    return sample_outer == SHADOW && sample_inner == BLACK;
}

/* The Font box made with @p flags and cancelled; where its face list held Terminal. */
static long terminal_in_box(unsigned long flags)
{
    static unsigned char face[60];

    terminal_at = -2;
    app_fill(structure, 0, sizeof(structure));
    structure[0] = 60;
    structure[3] = (unsigned long) face;
    structure[5] = flags | CF_ENABLEHOOK;
    structure[8] = (unsigned long) font_hook;
    CALL(ChooseFontA(structure));

    return terminal_at;
}

/*
 * Terminal is an OEM_CHARSET family: listed for the screen's fonts, left out
 * under CF_NOVECTORFONTS (WordPad's Font box, SHOTSWP2's WP12).
 */
static int check_font_faces(void)
{
    return terminal_in_box(CF_SCREENFONTS) >= 0 &&
           terminal_in_box(CF_SCREENFONTS | CF_NOVECTORFONTS) == CB_ERR;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;

    if (check_cancelled()) {
        bits |= APP_COMDLG_CANCELLED;
    }
    if (check_no_printer()) {
        bits |= APP_COMDLG_NO_PRINTER;
    }
    if (check_find()) {
        bits |= APP_COMDLG_FIND;
    }
    if (check_title()) {
        bits |= APP_COMDLG_TITLE;
    }
    if (check_type_keys()) {
        bits |= APP_COMDLG_TYPE_KEYS;
    }
    if (check_hook_ends()) {
        bits |= APP_COMDLG_HOOK_ENDS;
    }
    if (check_font_faces()) {
        bits |= APP_COMDLG_FONT_FACES;
    }
    if (sample_framed()) {
        bits |= APP_COMDLG_SAMPLE_FRAMED;
    }
    if (check_ended_by_hook()) {
        bits |= APP_COMDLG_ENDED_BY_HOOK;
    }
    if (check_second_nul()) {
        bits |= APP_COMDLG_SECOND_NUL;
    }
    if (stack_balanced) {
        bits |= APP_COMDLG_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
