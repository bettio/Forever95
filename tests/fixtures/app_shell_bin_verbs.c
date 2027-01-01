/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The Recycle Bin's verbs a shell reaches through SHELL32's private calls
 * (ADR-229): three files sent to the bin are listed with their paths, places
 * and own sizes; one is put back into a folder that has gone, which is made
 * again, another onto a name that is taken, after its replace box says Yes
 * (and when that one cannot be put back, being open, what has the name stays),
 * that box laid out as Windows 95 shows it for one file (run 11's SHOTSB4
 * B15): the headline for a plain file, the file there and the one coming each
 * with its size and time, Yes and No in the last two places, Yes to All and
 * Cancel hidden, centred on a work area left by a taskbar; one is deleted for
 * good after its box; and an Empty, after its box, leaves the bin with
 * nothing, desktop.ini kept, its icon the empty one, and the next file
 * numbered 0 again. A file that cannot go, being open, is not counted: the
 * next one is numbered as if it had not been tried, and an empty bin stays
 * empty, its icon too; an Empty of one file names it in its box. A read-only
 * file goes into the bin without its read-only bit and gains no archive bit
 * (run 11's SHOTSB5: DC4.TXT 0x00). Each box is answered with Enter from
 * another thread, which counts them. It reports what it found in its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} BOX_RECT;

#pragma pack(push, 1)
typedef struct
{
    void *hwnd;
    unsigned int wFunc;
    const char *pFrom;
    const char *pTo;
    unsigned short fFlags;
    int fAnyOperationsAborted;
    void *hNameMappings;
    const char *lpszProgressTitle;
} SHFILEOPSTRUCTA;
#pragma pack(pop)

/* What the list call gives for each file: 280 bytes. */
typedef struct
{
    char path[260];
    unsigned long drive;
    unsigned long index;
    unsigned long time_low;
    unsigned long time_high;
    unsigned long size;
} BinItem;

typedef struct
{
    unsigned long drive;
    unsigned long index;
} BinPick;

typedef struct
{
    void *owner;
    unsigned long count;
    BinPick picks[4];
} BinRequest;

__declspec(dllimport) int __stdcall GetDlgCtrlID(void *hWnd);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode, void *lpSecurity,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName, void *lpSecurity);
__declspec(dllimport) int __stdcall RemoveDirectoryA(const char *lpPathName);
__declspec(dllimport) int __stdcall SetFileAttributesA(const char *lpFileName,
                                                      unsigned long dwFileAttributes);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetFileSize(void *hFile, unsigned long *lpHigh);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
                                                  void *lpParameter, unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, BOX_RECT *lpRect);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                         unsigned int uiParam, void *pvParam,
                                                         unsigned int fWinIni);
__declspec(dllimport) unsigned int __stdcall GetDlgItemTextA(void *hDlg, int nIDDlgItem,
                                                             char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) int __stdcall SHFileOperationA(SHFILEOPSTRUCTA *lpFileOp);
__declspec(dllimport) long __stdcall RegOpenKeyA(void *hKey, const char *lpSubKey, void **phkResult);
__declspec(dllimport) long __stdcall RegQueryValueExA(void *hKey, const char *lpValueName,
                                                     unsigned long *lpReserved,
                                                     unsigned long *lpType, unsigned char *lpData,
                                                     unsigned long *lpcbData);
__declspec(dllimport) long __stdcall RegCloseKey(void *hKey);

#define GW_CHILD 5U
#define FILE_ATTRIBUTE_READONLY 0x01UL
#define FILE_ATTRIBUTE_ARCHIVE 0x20UL
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define NO_FILE 0xFFFFFFFFUL
#define FO_DELETE 3U
#define FOF_SILENT 0x0004U
#define FOF_NOCONFIRMATION 0x0010U
#define FOF_ALLOWUNDO 0x0040U
#define VK_RETURN 0x0D
#define KEYEVENTF_KEYUP 0x0002UL
#define HKEY_CLASSES_ROOT ((void *) 0x80000000UL)
#define ERROR_CANCELLED 1223UL

#define SHELL_BIN_LIST 0xF019UL
#define SHELL_BIN_RESTORE 0xF01AUL
#define SHELL_BIN_DELETE 0xF01BUL
#define SHELL_BIN_EMPTY 0xF01CUL
/* The static that holds a confirmation box's question. */
#define BOX_TEXT 12291
#define BOX_DELETE_TEXT 12295

#define DRIVE_C 2UL

static BinItem items[8];

static unsigned long private_call(unsigned long id, unsigned long first, unsigned long second)
{
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(first), "+d"(second) : : "memory");

    return id;
}

static int same(const char *left, const char *right)
{
    while (*left != '\0' && *left == *right) {
        left++;
        right++;
    }

    return *left == *right;
}

static int make_file(const char *path, unsigned long size)
{
    static const char bytes[32] = "abcdefghijklmnopqrstuvwxyz01234";
    unsigned long written = 0;
    void *file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);

    if (file == (void *) -1) {
        return 0;
    }
    WriteFile(file, bytes, size, &written, 0);
    CloseHandle(file);

    return written == size;
}

static unsigned long size_of(const char *path)
{
    void *file = CreateFileA(path, GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0);
    unsigned long size;

    if (file == (void *) -1) {
        return NO_FILE;
    }
    size = GetFileSize(file, 0);
    CloseHandle(file);

    return size;
}

/* Recycled with SHELL32's confirmations, which the answerer answers. */
static int recycle_asked(const char *path)
{
    SHFILEOPSTRUCTA operation = {0};

    operation.wFunc = FO_DELETE;
    operation.pFrom = path;
    operation.fFlags = FOF_ALLOWUNDO;

    return SHFileOperationA(&operation) == 0;
}

static int recycle(const char *path)
{
    SHFILEOPSTRUCTA operation = {0};

    operation.wFunc = FO_DELETE;
    operation.pFrom = path;
    operation.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT;

    return SHFileOperationA(&operation) == 0;
}

/* The bin's icon: the class's DefaultIcon's default value, ",31" empty and ",32" full. */
static int icon_is(char last)
{
    void *key = 0;
    unsigned char value[128];
    unsigned long size = sizeof(value);
    unsigned long type = 0;
    int right = 0;

    if (RegOpenKeyA(HKEY_CLASSES_ROOT,
                    "CLSID\\{645FF040-5081-101B-9F08-00AA002F954E}\\DefaultIcon",
                    &key) == 0) {
        if (RegQueryValueExA(key, 0, 0, &type, value, &size) == 0 && size >= 3) {
            right = value[size - 2] == (unsigned char) last;
        }
        RegCloseKey(key);
    }

    return right;
}

/*
 * Each box the calls ask is answered with Enter, its default Yes, as the
 * keyboard gives it; each is counted once, and its question kept.
 */
static volatile int answering = 1;
static volatile int answered;
static char answered_text[160];
static volatile int replace_seen;
static volatile int special_seen;
static volatile int special_right;
static volatile int replace_right;

#define SPI_SETWORKAREA 47U
#define REPLACE_HEIGHT 254L
#define WORK_HEIGHT 452L

static int shown(void *box, int id)
{
    void *control = GetDlgItem(box, id);

    return control != 0 && IsWindowVisible(control);
}

static int begins(const char *text, const char *start)
{
    while (*start != '\0' && *text == *start) {
        text++;
        start++;
    }

    return *start == '\0';
}

/* The boxes' words are SHELL32's in a build with its assets: they are held by parts. */
static int holds(const char *text, const char *part);

/*
 * The replace box for ONE.TXT, 3 bytes there and 10 coming, laid out as
 * Windows 95 shows one file, its headline naming the file.
 */
static int replace_laid_out(void *box)
{
    char there[96];
    char coming[96];
    char headline[160];
    BOX_RECT frame;
    BOX_RECT yes;
    BOX_RECT all;
    BOX_RECT no;
    BOX_RECT cancel;

    there[0] = '\0';
    coming[0] = '\0';
    headline[0] = '\0';
    GetDlgItemTextA(box, 12302, there, sizeof(there));
    GetDlgItemTextA(box, 12303, coming, sizeof(coming));
    GetDlgItemTextA(box, 12291, headline, sizeof(headline));

    return begins(there, "3 bytes\n") && begins(coming, "10 bytes\n") &&
           holds(headline, "'ONE'.") && shown(box, 12291) &&
           !shown(box, 12292) && !shown(box, 12293) && shown(box, 6) && !shown(box, 12807) &&
           shown(box, 7) && !shown(box, 2) && GetWindowRect(GetDlgItem(box, 6), &yes) &&
           GetWindowRect(GetDlgItem(box, 12807), &all) && GetWindowRect(GetDlgItem(box, 7), &no) &&
           GetWindowRect(GetDlgItem(box, 2), &cancel) && yes.left > all.left &&
           no.left == cancel.left && no.top == cancel.top && GetWindowRect(box, &frame) &&
           frame.bottom - frame.top == REPLACE_HEIGHT &&
           frame.top == (WORK_HEIGHT - REPLACE_HEIGHT) / 2;
}

/*
 * A read-only file's box as Windows 95 lays it out (SHOTSB5 B17): its buttons
 * first, then the icon 12304 and five headlines, the read-only one shown, its
 * question about the Recycle Bin filled in, and the others with their places
 * unfilled; the buttons 12 below it and the box 87 higher than it.
 */
static int special_laid_out(void *box)
{
    void *first = GetWindow(box, GW_CHILD);
    char shown_text[200];
    char hidden_text[200];
    BOX_RECT line;
    BOX_RECT yes;
    BOX_RECT frame;

    shown_text[0] = '\0';
    hidden_text[0] = '\0';
    GetDlgItemTextA(box, 12292, shown_text, sizeof(shown_text));
    GetDlgItemTextA(box, 12295, hidden_text, sizeof(hidden_text));

    return holds(shown_text, "Recycle Bin") && !holds(shown_text, "%") &&
           holds(hidden_text, "%1") && first != 0 && GetDlgCtrlID(first) == 6 &&
           GetDlgItem(box, 12304) != 0 &&
           GetDlgItem(box, 12291) != 0 && !shown(box, 12291) && shown(box, 12292) &&
           GetDlgItem(box, 12293) != 0 && !shown(box, 12293) && GetDlgItem(box, 12294) != 0 &&
           !shown(box, 12294) && GetDlgItem(box, 12295) != 0 && !shown(box, 12295) &&
           GetWindowRect(GetDlgItem(box, 12292), &line) &&
           GetWindowRect(GetDlgItem(box, 6), &yes) && GetWindowRect(box, &frame) &&
           yes.top == line.bottom + 12 && frame.bottom - frame.top == line.bottom - line.top + 87;
}

static unsigned long __stdcall answerer(void *parameter)
{
    void *last = 0;

    (void) parameter;
    while (answering) {
        void *box = FindWindowA("#32770", 0);

        if (box != 0 && IsWindowVisible(box)) {
            if (box != last) {
                char caption[32];

                caption[0] = '\0';
                last = box;
                /* A file deleted for good is named by its box's last headline. */
                GetDlgItemTextA(box, shown(box, BOX_DELETE_TEXT) ? BOX_DELETE_TEXT : BOX_TEXT,
                                answered_text, sizeof(answered_text));
                GetWindowTextA(box, caption, sizeof(caption));
                if (begins(caption, "Confirm File Replace")) {
                    replace_seen++;
                    replace_right = replace_laid_out(box);
                }
                if (begins(caption, "Confirm File Delete") && shown(box, 12292)) {
                    special_seen++;
                    special_right = special_laid_out(box);
                }
                answered++;
            }
            SetForegroundWindow(box);
            Sleep(100);
            keybd_event(VK_RETURN, 0, 0, 0);
            keybd_event(VK_RETURN, 0, KEYEVENTF_KEYUP, 0);
            Sleep(300);
        }
        Sleep(20);
    }

    return 0;
}

static unsigned long list(void)
{
    return private_call(SHELL_BIN_LIST, (unsigned long) items, sizeof(items));
}

static const BinItem *item_named(unsigned long count, const char *path)
{
    for (unsigned long index = 0; index < count && index < 8; index++) {
        if (same(items[index].path, path)) {
            return &items[index];
        }
    }

    return 0;
}

/* Whether @p text holds @p part. */
static int holds(const char *text, const char *part)
{
    for (; *text != '\0'; text++) {
        int at = 0;

        while (part[at] != '\0' && text[at] == part[at]) {
            at++;
        }
        if (part[at] == '\0') {
            return 1;
        }
    }

    return 0;
}

static unsigned long pick(unsigned long id, const BinItem *item)
{
    BinRequest request = {0, 1, {{0, 0}}};

    request.picks[0].drive = item->drive;
    request.picks[0].index = item->index;

    return private_call(id, (unsigned long) &request, 0);
}

/* The path of an item's file in the bin; its number is below ten and its name ends in .TXT. */
static void bin_file(const BinItem *item, char out[32])
{
    static const char start[] = "C:\\RECYCLED\\DC";
    static const char end[] = ".TXT";
    unsigned long at = 0;

    while (start[at] != '\0') {
        out[at] = start[at];
        at++;
    }
    out[at++] = (char) ('0' + item->index);
    for (unsigned long letter = 0; letter < sizeof(end); letter++) {
        out[at++] = end[letter];
    }
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long id = 0;
    unsigned long count;
    void *thread;

    CreateDirectoryA("C:\\BIN", 0);
    CreateDirectoryA("C:\\BIN\\SUB", 0);
    make_file("C:\\BIN\\ONE.TXT", 10);
    make_file("C:\\BIN\\SUB\\TWO.TXT", 20);
    make_file("C:\\BIN\\THREE", 5);
    thread = CreateThread(0, 0, answerer, 0, 0, &id);

    /* Three files into the bin: each listed with its path, its place and its own size. */
    recycle("C:\\BIN\\ONE.TXT\0");
    recycle("C:\\BIN\\SUB\\TWO.TXT\0");
    recycle("C:\\BIN\\THREE\0");
    count = list();

    const BinItem *one = item_named(count, "C:\\BIN\\ONE.TXT");
    const BinItem *two = item_named(count, "C:\\BIN\\SUB\\TWO.TXT");
    const BinItem *three = item_named(count, "C:\\BIN\\THREE");

    if (count == 3 && one != 0 && two != 0 && three != 0 && one->drive == DRIVE_C &&
        one->index == 0 && two->index == 1 && three->index == 2 && one->size == 10 &&
        two->size == 20 && three->size == 5 && (one->time_low != 0 || one->time_high != 0) &&
        icon_is('2')) {
        checks |= APP_BIN_VERBS_LIST;
    }

    /* Back into a folder that has gone, made again; and onto a name taken, after the box. */
    BinItem kept_one = *one;
    BinItem kept_two = *two;
    BinItem kept_three = *three;

    RemoveDirectoryA("C:\\BIN\\SUB");
    make_file("C:\\BIN\\ONE.TXT", 3);

    int boxes_before = answered;
    BOX_RECT work = {0, 0, 640, WORK_HEIGHT};
    BOX_RECT whole = {0, 0, 640, 480};

    SystemParametersInfoA(SPI_SETWORKAREA, 0, &work, 0);

    if (pick(SHELL_BIN_RESTORE, &kept_two) == 0 && size_of("C:\\BIN\\SUB\\TWO.TXT") == 20 &&
        pick(SHELL_BIN_RESTORE, &kept_one) == 0 && size_of("C:\\BIN\\ONE.TXT") == 10 &&
        list() == 1 && answered == boxes_before + 1) {
        checks |= APP_BIN_VERBS_RESTORE;
    }
    SystemParametersInfoA(SPI_SETWORKAREA, 0, &whole, 0);
    if (replace_seen == 1 && replace_right) {
        checks |= APP_BIN_VERBS_REPLACE_BOX;
    }

    /* For good, after its box: the bin is empty again, and so is its icon. */
    if (pick(SHELL_BIN_DELETE, &kept_three) == 0 && list() == 0 &&
        GetFileAttributesA("C:\\RECYCLED\\DC2") == NO_FILE && icon_is('1')) {
        checks |= APP_BIN_VERBS_DELETE;
    }

    /* Empty: everything goes after one box, desktop.ini stays, and numbering starts again. */
    recycle("C:\\BIN\\ONE.TXT\0");
    recycle("C:\\BIN\\SUB\\TWO.TXT\0");
    if (list() == 2 && icon_is('2') &&
        private_call(SHELL_BIN_EMPTY, 0, 0) == 0 && list() == 0 && icon_is('1') &&
        GetFileAttributesA("C:\\RECYCLED\\INFO") == NO_FILE &&
        GetFileAttributesA("C:\\RECYCLED\\desktop.ini") != NO_FILE &&
        make_file("C:\\BIN\\FOUR.TXT", 4) && recycle("C:\\BIN\\FOUR.TXT\0") &&
        GetFileAttributesA("C:\\RECYCLED\\DC0.TXT") != NO_FILE) {
        checks |= APP_BIN_VERBS_EMPTY;
    }

    /* An open file cannot move: nothing is counted, and the next file is numbered on. */
    void *held = 0;

    if (make_file("C:\\BIN\\FIVE.TXT", 5)) {
        held = CreateFileA("C:\\BIN\\FIVE.TXT", GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0);
    }

    int refused = held != 0 && held != (void *) -1 && !recycle("C:\\BIN\\FIVE.TXT\0") &&
                  list() == 1 && icon_is('2');

    if (held != 0 && held != (void *) -1) {
        CloseHandle(held);
    }
    if (refused && recycle("C:\\BIN\\FIVE.TXT\0") && list() == 2 &&
        GetFileAttributesA("C:\\RECYCLED\\DC1.TXT") != NO_FILE) {
        checks |= APP_BIN_VERBS_REFUSED;
    }

    /* FIVE for good, then an Empty of FOUR alone: its box names it. */
    const BinItem *five = item_named(list(), "C:\\BIN\\FIVE.TXT");

    if (five != 0 && pick(SHELL_BIN_DELETE, five) == 0 && list() == 1) {
        answered_text[0] = '\0';
        if (private_call(SHELL_BIN_EMPTY, 0, 0) == 0 && list() == 0 && icon_is('1') &&
            holds(answered_text, "FOUR")) {
            checks |= APP_BIN_VERBS_ONE;
        }
    }

    /* Then an open file that cannot move: the bin and its icon stay empty. */
    void *open = 0;

    if (list() == 0 && make_file("C:\\BIN\\SIX.TXT", 6)) {
        open = CreateFileA("C:\\BIN\\SIX.TXT", GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0);
    }
    if (open != 0 && open != (void *) -1 && !recycle("C:\\BIN\\SIX.TXT\0") && list() == 0 &&
        icon_is('1') && GetFileAttributesA("C:\\BIN\\SIX.TXT") != NO_FILE) {
        checks |= APP_BIN_VERBS_KEPT_EMPTY;
    }
    if (open != 0 && open != (void *) -1) {
        CloseHandle(open);
    }

    /* A read-only file: its copy in the bin neither read-only nor marked for archiving. */
    if (make_file("C:\\BIN\\SEVEN.TXT", 7) &&
        SetFileAttributesA("C:\\BIN\\SEVEN.TXT", FILE_ATTRIBUTE_READONLY) &&
        recycle("C:\\BIN\\SEVEN.TXT\0")) {
        const BinItem *seven = item_named(list(), "C:\\BIN\\SEVEN.TXT");
        char copy[32];

        if (seven != 0 && seven->index < 10) {
            bin_file(seven, copy);

            unsigned long attributes = GetFileAttributesA(copy);

            if (attributes != NO_FILE &&
                (attributes & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_ARCHIVE)) == 0) {
                checks |= APP_BIN_VERBS_READ_ONLY;
            }
        }
    }

    /* Back onto a name that is taken, but it cannot go, being open: what has the name stays. */
    if (make_file("C:\\BIN\\NINE.TXT", 9) && recycle("C:\\BIN\\NINE.TXT\0") &&
        make_file("C:\\BIN\\NINE.TXT", 3)) {
        const BinItem *nine = item_named(list(), "C:\\BIN\\NINE.TXT");
        char copy[32];

        if (nine != 0 && nine->index < 10) {
            BinItem kept_nine = *nine;
            void *kept;

            bin_file(nine, copy);
            kept = CreateFileA(copy, GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0);

            int stays = kept != (void *) -1 && pick(SHELL_BIN_RESTORE, &kept_nine) != 0 &&
                        size_of("C:\\BIN\\NINE.TXT") == 3;

            if (kept != (void *) -1) {
                CloseHandle(kept);
            }
            if (stays && pick(SHELL_BIN_RESTORE, &kept_nine) == 0 &&
                size_of("C:\\BIN\\NINE.TXT") == 9) {
                checks |= APP_BIN_VERBS_REPLACE_HELD;
            }
        }
    }

    /* A read-only file recycled with the confirmations: its box laid out as Windows 95's. */
    if (make_file("C:\\BIN\\EIGHT.TXT", 8) &&
        SetFileAttributesA("C:\\BIN\\EIGHT.TXT", FILE_ATTRIBUTE_READONLY) &&
        recycle_asked("C:\\BIN\\EIGHT.TXT\0") && special_seen == 1 && special_right) {
        checks |= APP_BIN_VERBS_SPECIAL_BOX;
    }

    answering = 0;
    WaitForSingleObject(thread, 2000);
    CloseHandle(thread);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
