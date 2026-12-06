/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A dialog of another process told through the dialog item calls and
 * SetWindowTextA, as Windows 95 tells one (Q100DLGX): the program starts
 * itself with "/child", which shows a dialog with an empty edit and a check
 * box and waits on it. Setting the edit's text, its number or the dialog's
 * title from here changes only the text USER keeps for the window, sending
 * nothing: the edit still holds its own, while the kept text reads back from
 * here, and the title from the dialog's own procedure too. CheckDlgButton,
 * IsDlgButtonChecked and SendDlgItemMessageA are sent there, WM_SETTEXT's
 * text carried. It reports through its exit status (ADR-029).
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
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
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
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void *__stdcall CreateDialogIndirectParamA(void *hInstance,
                                                                const void *lpTemplate,
                                                                void *hWndParent,
                                                                void *lpDialogFunc,
                                                                long dwInitParam);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int min,
                                                unsigned int max);
__declspec(dllimport) int __stdcall IsDialogMessageA(void *hDlg, MSG *lpMsg);
__declspec(dllimport) int __stdcall TranslateMessage(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall SetDlgItemTextA(void *hDlg, int nIDDlgItem,
                                                    const char *lpString);
__declspec(dllimport) int __stdcall CheckDlgButton(void *hDlg, int nIDButton,
                                                   unsigned int uCheck);
__declspec(dllimport) long __stdcall SendDlgItemMessageA(void *hDlg, int nIDDlgItem,
                                                        unsigned int Msg, unsigned int wParam,
                                                        long lParam);
__declspec(dllimport) int __stdcall SetWindowTextA(void *hWnd, const char *lpString);
__declspec(dllimport) int __stdcall GetDlgItemTextA(void *hDlg, int nIDDlgItem, char *lpString,
                                                    int nMaxCount);
__declspec(dllimport) int __stdcall SetDlgItemInt(void *hDlg, int nIDDlgItem, unsigned int uValue,
                                                  int bSigned);
__declspec(dllimport) unsigned int __stdcall GetDlgItemInt(void *hDlg, int nIDDlgItem,
                                                           int *lpTranslated, int bSigned);
__declspec(dllimport) unsigned int __stdcall IsDlgButtonChecked(void *hDlg, int nIDButton);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);

#define WM_INITDIALOG 0x0110U
#define WM_COMMAND 0x0111U
#define WM_GETTEXT 0x000DU
#define WM_GETTEXTLENGTH 0x000EU
#define WM_SETTEXT 0x000CU
#define BM_GETCHECK 0x00F0U
#define IDCANCEL 2
#define BST_CHECKED 1
#define ID_EDIT 100
#define ID_CHECK 101
#define WAIT_MS 30000UL

static unsigned long checks;

/*
 * A dialog titled "Items", shown as it is made, with an edit (ES_AUTOHSCROLL,
 * WS_BORDER, id 100) and an automatic check box (BS_AUTOCHECKBOX, id 101).
 * Every item starts on a DWORD: the header's title takes six WCHARs and a
 * seventh pads it, and each item ends with a pad after its creation data.
 */
/* clang-format off: one line for the header, one for each item. */
__attribute__((aligned(4))) static const unsigned short items_dialog[] = {
    0x0000, 0x90C0, 0x0000, 0x0000, 2, 20, 20, 160, 60, 0, 0, 'I', 't', 'e', 'm', 's', 0, 0,
    0x0080, 0x5080, 0x0000, 0x0000, 10, 10, 100, 12, ID_EDIT, 0xFFFF, 0x0081, 0, 0, 0,
    0x0003, 0x5001, 0x0000, 0x0000, 10, 30, 100, 10, ID_CHECK, 0xFFFF, 0x0080, 0, 0, 0,
};
/* clang-format on */

static int has_word(const char *word)
{
    const char *line = GetCommandLineA();

    for (; *line != 0; line++) {
        int index = 0;

        while (word[index] != 0 && line[index] == word[index]) {
            index++;
        }
        if (word[index] == 0) {
            return 1;
        }
    }

    return 0;
}

static int __stdcall dialog_proc(void *dialog, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    (void) lparam;
    if (message == WM_INITDIALOG) {
        return 1;
    }
    if (message == WM_COMMAND && (wparam & 0xFFFFU) == IDCANCEL) {
        DestroyWindow(dialog);
        PostQuitMessage(0);
        return 1;
    }

    return 0;
}

/* The child: the dialog, until it is cancelled. */
static void run_child(void)
{
    MSG message;
    void *dialog = CreateDialogIndirectParamA(GetModuleHandleA(0), items_dialog, 0,
                                              (void *) dialog_proc, 0);

    while (dialog != 0 && GetMessageA(&message, 0, 0, 0) > 0) {
        if (!IsWindow(dialog) || !IsDialogMessageA(dialog, &message)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
    }
    ExitProcess(dialog != 0 ? 0 : 1);
}

static void *wait_dialog(void)
{
    unsigned long start = GetTickCount();

    do {
        void *dialog = FindWindowA("#32770", "Items");

        if (dialog != 0 && IsWindowVisible(dialog)) {
            return dialog;
        }
        Sleep(50);
    } while (GetTickCount() - start < WAIT_MS);

    return 0;
}

static int same_text(const char *a, const char *b)
{
    while (*a != 0 && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

/* The other process's dialog told each thing, and each read back from here and from there. */
static void drive(void *dialog)
{
    char text[32];
    void *edit = GetDlgItem(dialog, ID_EDIT);
    int translated = 0;

    text[0] = 0;
    if (SetDlgItemTextA(dialog, ID_EDIT, "across") &&
        SendMessageA(edit, WM_GETTEXTLENGTH, 0, 0) == 0 &&
        GetDlgItemTextA(dialog, ID_EDIT, text, sizeof(text)) == 6 && same_text(text, "across")) {
        checks |= APP_GUI_ITEMS_TEXT;
    }
    if (SetDlgItemInt(dialog, ID_EDIT, (unsigned int) -17, 1) &&
        SendMessageA(edit, WM_GETTEXTLENGTH, 0, 0) == 0 &&
        (int) GetDlgItemInt(dialog, ID_EDIT, &translated, 1) == -17 && translated) {
        checks |= APP_GUI_ITEMS_INT;
    }
    if (CheckDlgButton(dialog, ID_CHECK, BST_CHECKED) &&
        SendMessageA(GetDlgItem(dialog, ID_CHECK), BM_GETCHECK, 0, 0) == BST_CHECKED &&
        IsDlgButtonChecked(dialog, ID_CHECK) == BST_CHECKED) {
        checks |= APP_GUI_ITEMS_CHECK;
    }
    if (SendDlgItemMessageA(dialog, ID_EDIT, WM_SETTEXT, 0, (long) "sent") &&
        SendDlgItemMessageA(dialog, ID_EDIT, WM_GETTEXTLENGTH, 0, 0) == 4) {
        checks |= APP_GUI_ITEMS_SEND;
    }
    text[0] = 0;
    if (SetWindowTextA(dialog, "Renamed") && GetWindowTextA(dialog, text, sizeof(text)) == 7 &&
        same_text(text, "Renamed") && SendMessageA(dialog, WM_GETTEXTLENGTH, 0, 0) == 7) {
        checks |= APP_GUI_ITEMS_TITLE;
    }
}

void mainCRTStartup(void)
{
    char command[] = "APP.EXE /child";
    STARTUPINFOA startup = {sizeof(startup)};
    PROCESS_INFORMATION started;
    void *dialog;

    if (has_word("/child")) {
        run_child();
    }
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started)) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    dialog = wait_dialog();
    if (dialog != 0) {
        drive(dialog);
        PostMessageA(dialog, WM_COMMAND, IDCANCEL, 0);
    }
    if (WaitForSingleObject(started.hProcess, WAIT_MS) == 0) {
        checks |= APP_GUI_ITEMS_CLOSED;
    }
    CloseHandle(started.hThread);
    CloseHandle(started.hProcess);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
