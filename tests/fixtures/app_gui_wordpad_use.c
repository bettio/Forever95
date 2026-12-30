/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Windows 95's WordPad used as a person uses it, with keys, its menus and its
 * boxes, over Windows 95's own RICHED32.DLL, MFC 3.0's DLLs, Windows 95's
 * OLEDLG.DLL and our OLE (ADR-256), and what it did read back from the files
 * it saved:
 *   /start   its frame up with an untitled document and its RICHEDIT view,
 *            then closed, its process ending with 0;
 *   /files   "Alpha Beta" typed with Beta bold and saved as RTF, a new
 *            document from New's box, the RTF opened again and saved as
 *            text, and C:\README.TXT opened;
 *   /insert  Insert's Date and Time: its list, today's short date first,
 *            and that date inserted;
 *   /format  bold, italic and underline, a left indent and a tab stop
 *            through WordPad's own boxes, and bullets, each kept in the RTF
 *            it saves;
 *   /edit    Select All and Copy, the text and its RTF on the clipboard,
 *            Paste and Undo, Find, Replace All, Cut;
 *   /drag    a line's word selected and dragged with the mouse before the
 *            line above it;
 *   /paste   Edit's Paste Special, Windows 95's OLEDLG box, after a Copy:
 *            the formats it offers, cancelled;
 *   /boxes   Page Setup, Print and Print Preview with no printer, Options,
 *            Insert Object, About and Help Topics, each answered, then Exit
 *            with a change made and its prompt;
 *   /fonts   the format bar's fonts, Windows 95's TrueType families, and
 *            Courier New at 24 points entered there and saved.
 * It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long pt_x;
    long pt_y;
} MSG;

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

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

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpClassName, int nMaxCount);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int min,
                                                 unsigned int max, unsigned int remove);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode,
                                                 void *lpSecurityAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long dwData,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass, const char *lpszWindow);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) int __stdcall OpenClipboard(void *hWndNewOwner);
__declspec(dllimport) int __stdcall CloseClipboard(void);
__declspec(dllimport) void *__stdcall GetClipboardData(unsigned int uFormat);
__declspec(dllimport) int __stdcall IsClipboardFormatAvailable(unsigned int format);
__declspec(dllimport) unsigned int __stdcall RegisterClipboardFormatA(const char *lpszFormat);
__declspec(dllimport) void *__stdcall GlobalLock(void *hMem);
__declspec(dllimport) int __stdcall GlobalUnlock(void *hMem);
__declspec(dllimport) int __stdcall GetDateFormatA(unsigned long Locale, unsigned long dwFlags,
                                                   const void *lpDate, const char *lpFormat,
                                                   char *lpDateStr, int cchDate);

#define WORDPAD_CLASS "WordPadClass"
#define WORDPAD_TITLE "Document - WordPad"
#define EDITOR_CLASS "RICHEDIT"
#define WM_CLOSE 0x0010
#define PM_REMOVE 0x0001

/* MFC's first pane: WordPad's view, a RICHEDIT window. */
#define PANE_VIEW 59648

#define WM_SETTEXT 0x000C
#define WM_GETTEXT 0x000D
#define WM_GETTEXTLENGTH 0x000E
#define WM_COMMAND 0x0111
#define KEYEVENTF_KEYUP 0x0002UL
#define VK_SHIFT 0x10
#define VK_RETURN 0x0D
#define VK_END 0x23
#define VK_HOME 0x24
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define BLACK 0x000000UL
#define IDOK 1
#define IDCANCEL 2
/* A message box numbers a lone OK so. */
#define LONE_OK IDCANCEL
#define IDNO 7
#define EDT1 0x0480
#define EDT2 0x0481
#define REPLACE_ALL 0x0401
#define CF_TEXT 1
#define CMB1 0x0470
#define CB_SETCURSEL 0x014E
#define CBN_SELENDOK 9
#define LB_GETCOUNT 0x018B
#define LB_GETTEXT 0x0189
#define LB_GETTEXTLEN 0x018A
#define CB_GETCOUNT 0x0146
#define LB_SETCURSEL 0x0186
#define GENERIC_READ 0x80000000UL
#define FILE_SHARE_READ 0x00000001UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define LOCALE_USER_DEFAULT 0x0400UL
#define DATE_SHORTDATE 0x00000001UL

/* WordPad's commands, as its menus send them. */
#define ID_FILE_NEW 57600
#define ID_FILE_OPEN 57601
#define ID_FILE_SAVE_AS 57604
#define ID_EDIT_SELECT_ALL 57642
#define ID_EDIT_UNDO 57643
#define ID_EDIT_CUT 57635
#define ID_EDIT_COPY 57634
#define ID_EDIT_PASTE 57637
#define ID_EDIT_FIND 57636
#define ID_EDIT_REPLACE 57641
#define ID_EDIT_PASTE_SPECIAL 57639
#define ID_FILE_PRINT 57607
#define ID_FILE_PRINT_PREVIEW 57608
#define ID_FILE_PAGE_SETUP 32771
#define ID_APP_EXIT 57665
#define ID_VIEW_OPTIONS 32776
#define ID_INSERT_OBJECT 57856
#define ID_HELP_TOPICS 57666
#define ID_APP_ABOUT 57664

/* MFC's top dock bar, WordPad's format bar docked there, and its font name and size boxes. */
#define DOCK_TOP 59419
#define FORMAT_BAR 59396
#define FONT_NAME 0x00A5
#define FONT_SIZE 0x00A6

/* The box our COMDLG32 answers a print with when no printer is the default, titled by its owner. */
#define NO_PRINTER "Document - WordPad"
#define ID_INSERT_DATE_TIME 32778
#define ID_FORMAT_BULLET 32777
#define ID_FORMAT_PARAGRAPH 32780
#define ID_FORMAT_TABS 32781
#define ID_CHAR_BOLD 32799
#define ID_CHAR_ITALIC 32800
#define ID_CHAR_UNDERLINE 32802

/* Controls of WordPad's own boxes: New's and Date and Time's list, Paragraph, Tabs. */
#define LIST_CHOICES 1018
#define PARAGRAPH_LEFT 1000
#define TABS_POSITION 1019
#define TABS_SET 1005

/* New's Rich Text Document, Save As' Text Document: the second of each list. */
#define NEW_RICH_TEXT 1
#define SAVE_TEXT 1

/* What WordPad saves of "Alpha Beta" as text: the characters alone, no line's end. */
#define SAVED_TEXT "Alpha Beta"

/* The fewest Date and Time lists: 4 short, 4 long and 2 time strings on a day where most agree. */
#define DATE_TIME_LEAST 10

#define WAIT_MS 120000UL
#define ASK_MS 10000UL

/*
 * How long a text or a title may take to show what was done: short, so that
 * a role's misses add up to less than the suite waits for its verdict.
 */
#define TEXT_MS 30000UL
#define STEP_MS 60UL
#define SETTLE_MS 1500UL

static void *wordpad;
static void *editor;
static unsigned long checks;

/* Its own queue answered while it waits, so nothing sent here waits on it. */
static void pump(unsigned long ms)
{
    unsigned long start = GetTickCount();
    MSG message;

    do {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            (void) DispatchMessageA(&message);
        }
        Sleep(20);
    } while (GetTickCount() - start < ms);
}

/* A top-level window of the class, visible, or 0 after a wait. */
static void *wait_window(const char *kind, const char *title, unsigned long ms)
{
    unsigned long start = GetTickCount();

    do {
        void *found = FindWindowA(kind, title);

        if (found != 0 && IsWindowVisible(found)) {
            return found;
        }
        pump(50);
    } while (GetTickCount() - start < ms);

    return 0;
}

static int same(const char *a, const char *b)
{
    for (; *a != 0 && *a == *b; a++, b++) {
    }

    return *a == *b;
}

/* Which role the command line names after the program's own name. */
static int role_is(const char *role)
{
    const char *line = GetCommandLineA();

    for (; *line != 0; line++) {
        const char *at = line;
        const char *want = role;

        while (*want != 0 && *at == *want) {
            at++;
            want++;
        }
        if (*want == 0 && (*at == 0 || *at == ' ')) {
            return 1;
        }
    }

    return 0;
}

static char file_bytes[4096];
static unsigned long file_length;
static char view_text[256];

/* Gone, or hidden: a box closed. */
static int gone(void *window)
{
    unsigned long start = GetTickCount();

    while (IsWindow(window) && IsWindowVisible(window)) {
        if (GetTickCount() - start > WAIT_MS) {
            return 0;
        }
        pump(STEP_MS);
    }

    return 1;
}

/* A command that opens nothing: sent, so it is done when the send returns. */
static void done(unsigned int id)
{
    (void) SendMessageA(wordpad, WM_COMMAND, id, 0);
    pump(STEP_MS);
}

/* A command that opens a box: posted, so the box can be driven from here. */
static void command(unsigned int id)
{
    (void) PostMessageA(wordpad, WM_COMMAND, id, 0);
    pump(STEP_MS);
}

static void key(unsigned char vk)
{
    keybd_event(vk, 0, 0, 0);
    pump(STEP_MS);
    keybd_event(vk, 0, KEYEVENTF_KEYUP, 0);
    pump(STEP_MS);
}

/* Letters, digits and spaces typed as keys, capitals with Shift. */
static void type(const char *text)
{
    for (; *text != 0; text++) {
        char letter = *text;

        if (letter >= 'A' && letter <= 'Z') {
            keybd_event(VK_SHIFT, 0, 0, 0);
            key((unsigned char) letter);
            keybd_event(VK_SHIFT, 0, KEYEVENTF_KEYUP, 0);
        } else if (letter >= 'a' && letter <= 'z') {
            key((unsigned char) (letter - 'a' + 'A'));
        } else {
            key((unsigned char) letter);
        }
    }
}

/*
 * The view's first 255 characters: a send into another process carries at
 * most 256 bytes of text.
 */
static const char *text_now(void)
{
    view_text[0] = 0;
    (void) SendMessageA(editor, WM_GETTEXT, sizeof(view_text), (long) view_text);

    return view_text;
}

/* Until the view's text is @p wanted, whole: what was typed has been taken. */
static int text_is(const char *wanted, unsigned long ms)
{
    unsigned long start = GetTickCount();

    do {
        if (SendMessageA(editor, WM_GETTEXTLENGTH, 0, 0) < (long) sizeof(view_text) &&
            same(text_now(), wanted)) {
            return 1;
        }
        pump(STEP_MS);
    } while (GetTickCount() - start < ms);

    return 0;
}

static int starts(const char *text, const char *wanted)
{
    for (; *wanted != 0; text++, wanted++) {
        if (*text != *wanted) {
            return 0;
        }
    }

    return 1;
}

/* Until WordPad's title is @p wanted: a save or an open is done. */
static int title_is(const char *wanted, unsigned long ms)
{
    unsigned long start = GetTickCount();
    char title[96];

    do {
        if (GetWindowTextA(wordpad, title, sizeof(title)) > 0 && same(title, wanted)) {
            return 1;
        }
        pump(STEP_MS);
    } while (GetTickCount() - start < ms);

    return 0;
}

/* A box of ours or of WordPad's, up and visible, or 0. */
static void *box(const char *title)
{
    return wait_window("#32770", title, ASK_MS);
}

/* A box's button pressed, and the box gone. */
static int press(void *dialog, unsigned int button)
{
    if (dialog == 0) {
        return 0;
    }
    (void) PostMessageA(dialog, WM_COMMAND, button, 0);

    return gone(dialog);
}

/* The Explorer box's file name typed, and OK: the box goes. */
static int through_box(void *dialog, const char *name)
{
    void *edit = dialog != 0 ? GetDlgItem(dialog, EDT1) : 0;

    if (edit == 0) {
        return 0;
    }
    (void) SendMessageA(edit, WM_SETTEXT, 0, (long) name);

    return press(dialog, IDOK);
}

/*
 * Save As, its type picked first unless @p type is -1, as its keys pick one,
 * which tells the box CBN_SELENDOK; then the name typed.
 */
static int save_as(const char *name, int type)
{
    void *dialog;

    command(ID_FILE_SAVE_AS);
    dialog = box("Save As");
    if (dialog == 0) {
        return 0;
    }
    if (type >= 0) {
        void *types = GetDlgItem(dialog, CMB1);

        (void) SendMessageA(types, CB_SETCURSEL, (unsigned int) type, 0);
        (void) SendMessageA(dialog, WM_COMMAND, (CBN_SELENDOK << 16) | CMB1, (long) types);
    }

    return through_box(dialog, name);
}

/* A saved file's bytes, at most 4 KiB of them. */
static int read_file(const char *name)
{
    void *file = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);

    file_length = 0;
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    (void) ReadFile(file, file_bytes, sizeof(file_bytes) - 1, &file_length, 0);
    (void) CloseHandle(file);
    file_bytes[file_length] = 0;

    return file_length != 0;
}

/*
 * Whether the saved file holds @p wanted; when @p control, as a whole RTF
 * control word: not followed by a letter or a digit, so "\b" is not "\blue"
 * or "\b0", which turns bold off.
 */
static int file_holds(const char *wanted, int control)
{
    unsigned long at;

    for (at = 0; at < file_length; at++) {
        unsigned long index = 0;

        while (wanted[index] != 0 && at + index < file_length &&
               file_bytes[at + index] == wanted[index]) {
            index++;
        }
        if (wanted[index] == 0) {
            char next = file_bytes[at + index];

            if (!control || !((next >= 'a' && next <= 'z') || (next >= '0' && next <= '9'))) {
                return 1;
            }
        }
    }

    return 0;
}

/*
 * /files: "Alpha Beta" with Beta bold saved as RTF; a Rich Text Document
 * from New's box; the RTF opened again and saved as text, which WordPad does
 * without asking, its bold dropped; README.TXT opened as it is.
 */
static void use_files(void)
{
    void *dialog;

    type("Alpha ");
    done(ID_CHAR_BOLD);
    type("Beta");
    if (text_is("Alpha Beta", TEXT_MS) && save_as("C:\\TEST.RTF", -1) &&
        title_is("Test - WordPad", TEXT_MS) && read_file("C:\\TEST.RTF") &&
        starts(file_bytes, "{\\rtf1") && file_holds("Alpha ", 0) && file_holds("\\b Beta", 0)) {
        checks |= APP_WORDPAD_FILES_SAVED;
    }
    command(ID_FILE_NEW);
    dialog = box("New");
    if (dialog != 0) {
        (void) SendMessageA(GetDlgItem(dialog, LIST_CHOICES), LB_SETCURSEL, NEW_RICH_TEXT, 0);
        if (press(dialog, IDOK) && title_is(WORDPAD_TITLE, TEXT_MS) && text_is("", TEXT_MS)) {
            checks |= APP_WORDPAD_FILES_NEW;
        }
    }
    command(ID_FILE_OPEN);
    if (through_box(box("Open"), "C:\\TEST.RTF") && title_is("Test - WordPad", TEXT_MS) &&
        text_is("Alpha Beta", TEXT_MS)) {
        checks |= APP_WORDPAD_FILES_OPENED;
    }
    if (save_as("C:\\TEST.TXT", SAVE_TEXT) && title_is("Test - WordPad", TEXT_MS) &&
        read_file("C:\\TEST.TXT") && file_length == sizeof(SAVED_TEXT) - 1 &&
        same(file_bytes, SAVED_TEXT)) {
        checks |= APP_WORDPAD_FILES_TEXT;
    }
    command(ID_FILE_OPEN);
    if (through_box(box("Open"), "C:\\README.TXT") && title_is("Readme - WordPad", TEXT_MS) &&
        starts(text_now(), "Forever95, drive C:\r\n")) {
        checks |= APP_WORDPAD_FILES_README;
    }
}

/*
 * /insert: Insert's Date and Time lists today in the locale's 6 short, 4
 * long and 4 time formats, each string once (fewer on days where two agree),
 * the short date first and chosen; OK inserts it.
 */
static void use_insert(void)
{
    char today[32];
    char first[64];
    void *dialog;
    void *list;

    if (GetDateFormatA(LOCALE_USER_DEFAULT, DATE_SHORTDATE, 0, 0, today, sizeof(today)) == 0) {
        return;
    }
    command(ID_INSERT_DATE_TIME);
    dialog = box("Date and Time");
    list = dialog != 0 ? GetDlgItem(dialog, LIST_CHOICES) : 0;
    if (list != 0 && SendMessageA(list, LB_GETCOUNT, 0, 0) >= DATE_TIME_LEAST &&
        SendMessageA(list, LB_GETTEXTLEN, 0, 0) < (long) sizeof(first) &&
        SendMessageA(list, LB_GETTEXT, 0, (long) first) > 0 && same(first, today)) {
        checks |= APP_WORDPAD_INSERT_LISTED;
    }
    if (press(dialog, IDOK) && text_is(today, TEXT_MS)) {
        checks |= APP_WORDPAD_INSERT_INSERTED;
    }
}

/*
 * /format: bold, italic and underline, a left indent of an inch through
 * Paragraph, a tab stop at two through Tabs, then bullets, which hang the
 * first line a quarter inch out and push the indent in as far; each kept in
 * the RTF.
 */
static void use_format(void)
{
    void *dialog;

    done(ID_CHAR_BOLD);
    done(ID_CHAR_ITALIC);
    done(ID_CHAR_UNDERLINE);
    type("Styled");
    command(ID_FORMAT_PARAGRAPH);
    dialog = box("Paragraph");
    if (dialog != 0) {
        (void) SendMessageA(GetDlgItem(dialog, PARAGRAPH_LEFT), WM_SETTEXT, 0, (long) "1\"");
        (void) press(dialog, IDOK);
    }
    command(ID_FORMAT_TABS);
    dialog = box("Tabs");
    if (dialog != 0) {
        (void) SendMessageA(GetDlgItem(dialog, TABS_POSITION), WM_SETTEXT, 0, (long) "2\"");
        (void) SendMessageA(dialog, WM_COMMAND, TABS_SET, 0);
        (void) press(dialog, IDOK);
    }
    done(ID_FORMAT_BULLET);
    if (!text_is("Styled", TEXT_MS) || !save_as("C:\\FORMAT.RTF", -1) ||
        !title_is("Format - WordPad", TEXT_MS) || !read_file("C:\\FORMAT.RTF")) {
        return;
    }
    if (file_holds("\\b", 1) && file_holds("\\i", 1) && file_holds("\\ul", 1)) {
        checks |= APP_WORDPAD_FORMAT_STYLES;
    }
    if (file_holds("\\li1800\\fi-360", 1)) {
        checks |= APP_WORDPAD_FORMAT_INDENT;
    }
    if (file_holds("\\tx2880", 1)) {
        checks |= APP_WORDPAD_FORMAT_TAB;
    }
    if (file_holds("\\pnlvlblt", 1)) {
        checks |= APP_WORDPAD_FORMAT_BULLET;
    }
}

/* The clipboard's text as another process reads it starts with @p wanted. */
static int clipboard_starts(const char *wanted)
{
    int right = 0;

    if (OpenClipboard(0)) {
        void *block = GetClipboardData(CF_TEXT);
        const char *text = block != 0 ? (const char *) GlobalLock(block) : 0;

        right = text != 0 && starts(text, wanted);
        if (text != 0) {
            (void) GlobalUnlock(block);
        }
        (void) CloseClipboard();
    }

    return right;
}

/*
 * /edit: Select All and Copy put the text and its RTF on the clipboard, the
 * picture MFC draws of the selection recorded on the way (ADR-257); Select
 * All takes the last paragraph's mark too, so Paste at the line's end adds a
 * line; Undo; Find selects a word, which typing replaces; Replace All, and
 * WordPad's box saying it finished searching; Select All and Cut.
 */
static void use_edit(void)
{
    void *dialog;

    type("one two three");
    if (!text_is("one two three", TEXT_MS)) {
        return;
    }
    done(ID_EDIT_SELECT_ALL);
    done(ID_EDIT_COPY);
    if (clipboard_starts("one two three") &&
        IsClipboardFormatAvailable(RegisterClipboardFormatA("Rich Text Format"))) {
        checks |= APP_WORDPAD_EDIT_COPIED;
    }
    key(VK_END);
    done(ID_EDIT_PASTE);
    if (text_is("one two threeone two three\r\n", TEXT_MS)) {
        done(ID_EDIT_UNDO);
        if (text_is("one two three", TEXT_MS)) {
            checks |= APP_WORDPAD_EDIT_PASTED;
        }
    }
    command(ID_EDIT_FIND);
    dialog = box("Find");
    if (dialog != 0) {
        (void) SendMessageA(GetDlgItem(dialog, EDT1), WM_SETTEXT, 0, (long) "two");
        (void) SendMessageA(dialog, WM_COMMAND, IDOK, 0);
        if (press(dialog, IDCANCEL)) {
            type("2");
            if (text_is("one 2 three", TEXT_MS)) {
                checks |= APP_WORDPAD_EDIT_FOUND;
            }
        }
    }
    command(ID_EDIT_REPLACE);
    dialog = box("Replace");
    if (dialog != 0) {
        (void) SendMessageA(GetDlgItem(dialog, EDT1), WM_SETTEXT, 0, (long) "one");
        (void) SendMessageA(GetDlgItem(dialog, EDT2), WM_SETTEXT, 0, (long) "1");
        /*
         * Posted, since Replace All ends in WordPad's "finished searching" box,
         * which waits inside the command until it is answered.
         */
        (void) PostMessageA(dialog, WM_COMMAND, REPLACE_ALL, 0);
        if (press(box("WordPad"), LONE_OK) && press(dialog, IDCANCEL) &&
            text_is("1 2 three", TEXT_MS)) {
            checks |= APP_WORDPAD_EDIT_REPLACED;
        }
    }
    done(ID_EDIT_SELECT_ALL);
    done(ID_EDIT_CUT);
    if (text_is("", TEXT_MS) && clipboard_starts("1 2 three")) {
        checks |= APP_WORDPAD_EDIT_CUT;
    }
}

/* The pointer moved to (x, y) on the screen, the buttons' changes with it. */
static void pointer_to(long x, long y, unsigned long buttons)
{
    unsigned long dx = ((unsigned long) x * 65536UL + 639UL) / 640UL;
    unsigned long dy = ((unsigned long) y * 65536UL + 479UL) / 480UL;

    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | buttons, dx, dy, 0, 0);
    pump(STEP_MS);
}

/*
 * The first and last rows of the view's client, on the screen, that hold
 * black, and the leftmost black of the first: the text's ink, and the
 * selection, which RichEdit inverts. The client alone, since the view's
 * sunken edge is black inside.
 */
static int ink_rows(long *first_out, long *last_out, long *left_out)
{
    void *screen = GetDC(0);
    RECT view = {0, 0, 0, 0};
    POINT corner = {0, 0};
    long x;
    long y;

    *first_out = -1;
    *last_out = -1;
    (void) GetClientRect(editor, &view);
    (void) ClientToScreen(editor, &corner);
    view.left += corner.x;
    view.right += corner.x;
    view.top += corner.y;
    view.bottom += corner.y;
    *left_out = view.right;
    for (y = view.top; y < view.bottom; y++) {
        for (x = view.left; x < view.right; x++) {
            if (GetPixel(screen, x, y) == BLACK) {
                if (*first_out < 0) {
                    *first_out = y;
                }
                if (*first_out == y && x < *left_out) {
                    *left_out = x;
                }
                *last_out = y;
                break;
            }
        }
    }
    (void) ReleaseDC(0, screen);

    return *first_out >= 0;
}

/*
 * /drag: "Alpha" and "Beta" on two lines, Beta selected with Shift+Home,
 * pressed on and dragged with the left button held to the start of the
 * first line, where RichEdit's own drop target takes it: OLE's DoDragDrop
 * within WordPad's process (ADR-258) moves it there.
 */
static void use_drag(void)
{
    long first;
    long last;
    long left;
    long step;

    type("Alpha");
    key(VK_RETURN);
    type("Beta");
    if (!text_is("Alpha\r\nBeta", WAIT_MS)) {
        return;
    }
    keybd_event(VK_SHIFT, 0, 0, 0);
    key(VK_HOME);
    keybd_event(VK_SHIFT, 0, KEYEVENTF_KEYUP, 0);
    pump(SETTLE_MS);
    if (!ink_rows(&first, &last, &left) || last - first < 12) {
        return;
    }
    checks |= APP_WORDPAD_DRAG_SELECTED;
    pointer_to(left + 6, last - 4, 0);
    pointer_to(left + 6, last - 4, MOUSEEVENTF_LEFTDOWN);
    for (step = 1; step <= 8; step++) {
        pointer_to(left + 6 - step, last - 4 - step * (last - first - 7) / 8, 0);
    }
    pointer_to(left - 1, first + 3, 0);
    pointer_to(left - 1, first + 3, MOUSEEVENTF_LEFTUP);
    if (text_is("BetaAlpha\r\n", WAIT_MS)) {
        checks |= APP_WORDPAD_DRAG_MOVED;
    }
}

/*
 * /paste: Select All and Copy, then Edit's Paste Special, Windows 95's OLEDLG
 * box over our OLE32: the copy's formatted and plain text offered, the
 * formatted first; cancelled, nothing pasted. Our clipboard holds what can be
 * rendered into a block, so WordPad's embedded document is not offered.
 */
static void use_paste(void)
{
    char first[64];
    void *dialog;
    void *list;

    type("Alpha Beta");
    if (!text_is("Alpha Beta", TEXT_MS)) {
        return;
    }
    done(ID_EDIT_SELECT_ALL);
    done(ID_EDIT_COPY);
    key(VK_END);
    command(ID_EDIT_PASTE_SPECIAL);
    dialog = box("Paste Special");
    list = dialog != 0 ? FindWindowExA(dialog, 0, "ListBox", 0) : 0;
    if (list != 0 && SendMessageA(list, LB_GETCOUNT, 0, 0) == 2 &&
        SendMessageA(list, LB_GETTEXTLEN, 0, 0) < (long) sizeof(first) &&
        SendMessageA(list, LB_GETTEXT, 0, (long) first) > 0 &&
        starts(first, "Formatted Text (RTF)")) {
        checks |= APP_WORDPAD_PASTE_LISTED;
    }
    if (press(dialog, IDCANCEL) && text_is("Alpha Beta", TEXT_MS)) {
        checks |= APP_WORDPAD_PASTE_CANCELLED;
    }
}

/* A box a command opens, there, answered with @p button, and WordPad still up after it. */
static int answers(unsigned int id, const char *title, unsigned int button)
{
    command(id);

    return press(box(title), button) && IsWindowVisible(wordpad);
}

/*
 * /boxes: the boxes that only answer. With no printer, Page Setup says so
 * first and then shows WordPad's own margins; Print and Print Preview say so
 * and do nothing more. Options is MFC 3.0's own property sheet, a window of
 * its own class, Insert Object Windows 95's OLEDLG box, About and Help
 * Topics our SHELL32's and USER32's.
 * Last, Exit with a change made asks to save it, answered No.
 */
static void use_boxes(void)
{
    if (answers(ID_FILE_PAGE_SETUP, NO_PRINTER, LONE_OK) && press(box("Page Setup"), IDCANCEL)) {
        checks |= APP_WORDPAD_BOXES_PAGE_SETUP;
    }
    if (answers(ID_FILE_PRINT, NO_PRINTER, LONE_OK) &&
        answers(ID_FILE_PRINT_PREVIEW, NO_PRINTER, LONE_OK)) {
        checks |= APP_WORDPAD_BOXES_PRINT;
    }
    command(ID_VIEW_OPTIONS);
    if (press(wait_window(0, "Options", ASK_MS), IDCANCEL) && IsWindowVisible(wordpad)) {
        checks |= APP_WORDPAD_BOXES_OPTIONS;
    }
    if (answers(ID_INSERT_OBJECT, "Insert Object", IDCANCEL)) {
        checks |= APP_WORDPAD_BOXES_INSERT_OBJECT;
    }
    if (answers(ID_APP_ABOUT, "About WordPad", IDOK) && answers(ID_HELP_TOPICS, "Help", LONE_OK)) {
        checks |= APP_WORDPAD_BOXES_ABOUT_HELP;
    }
    type("x");
    if (text_is("x", TEXT_MS)) {
        command(ID_APP_EXIT);
        if (press(box("WordPad"), IDNO)) {
            checks |= APP_WORDPAD_BOXES_EXIT;
            wordpad = 0;
        }
    }
}

/*
 * A format bar's box clicked, its text selected and replaced by typing @p
 * text, and Enter, as a person enters a face or a size: typed, the edit's
 * change clears the list's selection, so WordPad takes the text and not the
 * face selected.
 */
static void enter_in(void *combo, const char *text)
{
    RECT area = {0, 0, 0, 0};
    long x;
    long y;

    (void) GetWindowRect(combo, &area);
    x = area.left + 8;
    y = (area.top + area.bottom) / 2;
    pointer_to(x, y, 0);
    pointer_to(x, y, MOUSEEVENTF_LEFTDOWN);
    pointer_to(x, y, MOUSEEVENTF_LEFTUP);
    key(VK_HOME);
    keybd_event(VK_SHIFT, 0, 0, 0);
    key(VK_END);
    keybd_event(VK_SHIFT, 0, KEYEVENTF_KEYUP, 0);
    type(text);
    key(VK_RETURN);
    pump(SETTLE_MS);
}

/*
 * /fonts: the format bar lists the faces that are not raster fonts, here
 * Windows 95's three TrueType families, drawn with raster faces standing in
 * for them (ADR-256, STAND-IN until TrueType); Courier New at 24 points
 * entered there is the face and the size the RTF keeps.
 */
static void use_fonts(void)
{
    void *bar = GetDlgItem(GetDlgItem(wordpad, DOCK_TOP), FORMAT_BAR);
    void *names = bar != 0 ? GetDlgItem(bar, FONT_NAME) : 0;
    void *sizes = bar != 0 ? GetDlgItem(bar, FONT_SIZE) : 0;

    if (names != 0 && SendMessageA(names, CB_GETCOUNT, 0, 0) == 3) {
        checks |= APP_WORDPAD_FONTS_LISTED;
    }
    if (names == 0 || sizes == 0) {
        return;
    }
    enter_in(names, "Courier New");
    enter_in(sizes, "24");
    type("Mono");
    if (text_is("Mono", TEXT_MS) && save_as("C:\\FONTS.RTF", -1) &&
        title_is("Fonts - WordPad", TEXT_MS) && read_file("C:\\FONTS.RTF") &&
        file_holds("Courier New;", 0) && file_holds("\\fs48", 1)) {
        checks |= APP_WORDPAD_FONTS_SAVED;
    }
}

/* WordPad up from its folder on C:, untitled, its view a RICHEDIT window. */
static int start(PROCESS_INFORMATION *started)
{
    static char command[] = "\"C:\\Program Files\\Accessories\\WORDPAD.EXE\"";
    STARTUPINFOA startup = {sizeof(startup)};
    char text[64];

    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, started)) {
        return 0;
    }
    wordpad = wait_window(WORDPAD_CLASS, 0, WAIT_MS);
    if (wordpad == 0) {
        return 0;
    }
    checks |= APP_WORDPAD_STARTED;
    pump(SETTLE_MS);
    if (GetWindowTextA(wordpad, text, sizeof(text)) > 0 && same(text, WORDPAD_TITLE)) {
        checks |= APP_WORDPAD_UNTITLED;
    }
    editor = GetDlgItem(wordpad, PANE_VIEW);
    if (editor != 0 && GetClassNameA(editor, text, sizeof(text)) > 0 && same(text, EDITOR_CLASS)) {
        checks |= APP_WORDPAD_EDITOR;
    }

    return 1;
}

/* Closed, its prompt to save answered No, and the process ends with 0. */
static void close_wordpad(PROCESS_INFORMATION *started)
{
    unsigned long begin = GetTickCount();
    unsigned long code = 1;

    if (wordpad != 0) {
        (void) PostMessageA(wordpad, WM_CLOSE, 0, 0);
    }
    while (WaitForSingleObject(started->hProcess, 0) != 0 && GetTickCount() - begin < WAIT_MS) {
        void *asked = FindWindowA("#32770", "WordPad");

        if (asked != 0 && IsWindowVisible(asked)) {
            (void) PostMessageA(asked, WM_COMMAND, IDNO, 0);
        }
        pump(STEP_MS);
    }
    if (WaitForSingleObject(started->hProcess, WAIT_MS) == 0 &&
        GetExitCodeProcess(started->hProcess, &code) && code == 0) {
        checks |= APP_WORDPAD_CLOSED;
    }
    (void) CloseHandle(started->hThread);
    (void) CloseHandle(started->hProcess);
}

void mainCRTStartup(void)
{
    PROCESS_INFORMATION started;

    if (!start(&started)) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    if (role_is("/files")) {
        use_files();
    } else if (role_is("/insert")) {
        use_insert();
    } else if (role_is("/format")) {
        use_format();
    } else if (role_is("/edit")) {
        use_edit();
    } else if (role_is("/drag")) {
        use_drag();
    } else if (role_is("/paste")) {
        use_paste();
    } else if (role_is("/boxes")) {
        use_boxes();
    } else if (role_is("/fonts")) {
        use_fonts();
    } else {
        pump(SETTLE_MS);
    }
    close_wordpad(&started);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
