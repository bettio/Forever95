/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * SHFileOperationA copying a file onto its own folder, as run 12's Q100BINC
 * measured it: with FOF_RENAMEONCOLLISION, FOF_WANTMAPPINGHANDLE and
 * FOF_NOCONFIRMATION it answers 0, shows no box and makes "Copy of S.TXT",
 * the file left as it was, and hands back one mapping, the old path and the
 * new with their lengths, which SHFreeNameMappings takes back; with no flags
 * it answers 113 after one "Error Copying File" box naming the file, and the
 * file stays; again with FOF_RENAMEONCOLLISION, the next copy is "Copy (2) of
 * S.TXT". Each box is answered with Enter from another thread, which counts
 * them. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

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

/* What a name-mapping handle points at, as Q100BINC reads one. */
typedef struct
{
    const char *old_path;
    const char *new_path;
    int old_length;
    int new_length;
} NameMapping;

typedef struct
{
    unsigned long count;
    const NameMapping *mappings;
} NameMappings;

typedef void(__stdcall *FreeNameMappings)(void *hNameMappings);

__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode, void *lpSecurity,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName, void *lpSecurity);
__declspec(dllimport) int __stdcall RemoveDirectoryA(const char *lpPathName);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
                                                  void *lpParameter, unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall GetProcAddress(void *hModule, const char *lpProcName);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) unsigned int __stdcall GetDlgItemTextA(void *hDlg, int nIDDlgItem,
                                                             char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) int __stdcall SHFileOperationA(SHFILEOPSTRUCTA *lpFileOp);

#define NO_FILE 0xFFFFFFFFUL
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define FO_COPY 2U
#define FOF_RENAMEONCOLLISION 0x0008U
#define FOF_NOCONFIRMATION 0x0010U
#define FOF_WANTMAPPINGHANDLE 0x0020U
#define DE_SAMEFILE 113
#define VK_RETURN 0x0D
#define KEYEVENTF_KEYUP 0x0002UL
/* The static that holds a message box's text. */
#define BOX_TEXT 0xFFFF

#define FOLDER "C:\\SELF"
#define SOURCE "C:\\SELF\\S.TXT"
#define FIRST_COPY "C:\\SELF\\Copy of S.TXT"
#define SECOND_COPY "C:\\SELF\\Copy (2) of S.TXT"

/* Forty bytes, so a copy cut short or another file shows. */
static const char contents[40] = "forty bytes that a copy keeps, one by on";

static volatile int answering = 1;
static volatile int boxes;
static volatile int copy_errors;
static char box_text[128];

static int same(const char *left, const char *right)
{
    while (*left != '\0' && *left == *right) {
        left++;
        right++;
    }

    return *left == *right;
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

static int make_source(void)
{
    unsigned long written = 0;
    void *file = CreateFileA(SOURCE, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);

    if (file == (void *) -1) {
        return 0;
    }
    WriteFile(file, contents, sizeof(contents), &written, 0);
    CloseHandle(file);

    return written == sizeof(contents);
}

/* Whether @p path holds the forty bytes and no more. */
static int intact(const char *path)
{
    char read[sizeof(contents) + 8];
    unsigned long got = 0;
    void *file = CreateFileA(path, GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0);

    if (file == (void *) -1) {
        return 0;
    }
    ReadFile(file, read, sizeof(read), &got, 0);
    CloseHandle(file);

    return got == sizeof(contents) && app_bytes_equal(read, contents, sizeof(contents));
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
                GetWindowTextA(box, caption, sizeof(caption));
                if (same(caption, "Error Copying File")) {
                    copy_errors++;
                    box_text[0] = '\0';
                    GetDlgItemTextA(box, BOX_TEXT, box_text, sizeof(box_text));
                }
                boxes++;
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

static int copy_self(unsigned short flags, void **mappings)
{
    SHFILEOPSTRUCTA operation;

    operation.hwnd = 0;
    operation.wFunc = FO_COPY;
    operation.pFrom = SOURCE "\0";
    operation.pTo = FOLDER "\0";
    operation.fFlags = flags;
    operation.fAnyOperationsAborted = -1;
    operation.hNameMappings = (void *) 0x1234;
    operation.lpszProgressTitle = 0;

    int answer = SHFileOperationA(&operation);

    *mappings = operation.hNameMappings;

    return answer;
}

/* The one mapping a renamed copy hands back: S.TXT's path and its copy's, with their lengths. */
static int mapped_right(const void *handle)
{
    const NameMappings *head = (const NameMappings *) handle;

    return head != 0 && head->count == 1 && head->mappings != 0 &&
           same(head->mappings[0].old_path, SOURCE) &&
           same(head->mappings[0].new_path, FIRST_COPY) &&
           head->mappings[0].old_length == (int) app_strlen(SOURCE) &&
           head->mappings[0].new_length == (int) app_strlen(FIRST_COPY);
}

void mainCRTStartup(void)
{
    unsigned short checks = 0;
    unsigned long id = 0;
    void *thread;
    void *mappings = 0;
    FreeNameMappings free_mappings =
        (FreeNameMappings) GetProcAddress(GetModuleHandleA("SHELL32.DLL"), "SHFreeNameMappings");

    CreateDirectoryA(FOLDER, 0);
    DeleteFileA(FIRST_COPY);
    DeleteFileA(SECOND_COPY);
    thread = CreateThread(0, 0, answerer, 0, 0, &id);

    /* Renamed on collision, the mapping asked for: no box, "Copy of S.TXT", S.TXT as it was. */
    if (make_source() &&
        copy_self(FOF_RENAMEONCOLLISION | FOF_WANTMAPPINGHANDLE | FOF_NOCONFIRMATION,
                  &mappings) == 0 &&
        boxes == 0 && intact(SOURCE) && intact(FIRST_COPY) && mapped_right(mappings) &&
        free_mappings != 0) {
        checks |= APP_COPY_SELF_RENAMED;
    }
    if (free_mappings != 0 && mappings != 0 && mappings != (void *) 0x1234) {
        free_mappings(mappings);
    }

    /* No flags: DE_SAMEFILE after one error box naming the file, nothing copied, nothing lost. */
    if (intact(SOURCE) && copy_self(0, &mappings) == DE_SAMEFILE && copy_errors == 1 &&
        boxes == 1 && holds(box_text, "S") && holds(box_text, "cop") && intact(SOURCE) &&
        GetFileAttributesA(SECOND_COPY) == NO_FILE && mappings == 0) {
        checks |= APP_COPY_SELF_REFUSED;
    }

    /* Renamed again, no mapping asked: "Copy (2) of S.TXT", and the handle 0. */
    if (intact(SOURCE) &&
        copy_self(FOF_RENAMEONCOLLISION | FOF_NOCONFIRMATION, &mappings) == 0 && boxes == 1 &&
        intact(SOURCE) && intact(FIRST_COPY) && intact(SECOND_COPY) && mappings == 0) {
        checks |= APP_COPY_SELF_NUMBERED;
    }

    answering = 0;
    WaitForSingleObject(thread, 2000);
    CloseHandle(thread);
    DeleteFileA(SECOND_COPY);
    DeleteFileA(FIRST_COPY);
    DeleteFileA(SOURCE);
    RemoveDirectoryA(FOLDER);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
