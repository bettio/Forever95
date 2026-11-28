/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * SHELL.EXE's folder windows worked with the keys (ADR-227), as FILES.EXE's
 * user once worked that browser (ADR-190): it opens C:\SHELL's window and
 * reads what happened from the windows in front and from the disk:
 * Backspace brings up C:\'s window and again My Computer's, where Down and
 * Enter bring C:\'s to the front; File, New, Folder makes a folder in its
 * rename, typed and renamed again with F2, and Delete, answered Yes, deletes
 * it; the letters choose an item, and Enter on a text document opens it with
 * the command the registry names, which this program makes its own copy; up
 * again, into C:\TOOLS, Enter on FILESKID.EXE starts that program, a copy of
 * this one only the disk holds (ADR-200); in C:\'s window End chooses the
 * last item, Home the first, and Ctrl+A every one (SW6, SW8); File, Close
 * closes the window.
 * Started with /child, it is the registry's copy: a window titled with what
 * it was started with. Started from a drive, it is FILESKID.EXE: a window
 * titled with its own path. It reports in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void *hModule, char *lpFilename,
                                                                 unsigned long nSize);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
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
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode, void *lpSecurity,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                               unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                long lParam);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) unsigned long __stdcall WaitForInputIdle(void *hProcess,
                                                              unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) void *__stdcall ShellExecuteA(void *hwnd, const char *lpOperation,
                                                   const char *lpFile, const char *lpParameters,
                                                   const char *lpDirectory, int nShowCmd);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) long __stdcall RegSetValueA(void *hKey, const char *lpSubKey,
                                                 unsigned long dwType, const char *lpData,
                                                 unsigned long cbData);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WM_DESTROY 0x0002U
#define WM_CLOSE 0x0010U
#define KEYEVENTF_KEYUP 0x0002UL
#define VK_BACK 0x08
#define VK_RETURN 0x0D
#define VK_MENU 0x12
#define VK_DOWN 0x28
#define VK_DELETE 0x2E
#define VK_CONTROL 0x11
#define VK_END 0x23
#define VK_HOME 0x24
#define LVM_GETITEMCOUNT 0x1004U
#define LVM_GETITEMSTATE 0x102CU
#define LVM_GETSELECTEDCOUNT 0x1032U
#define LVIS_FOCUSED 0x0001UL
#define LVIS_SELECTED 0x0002UL
#define REG_SZ 1UL
#define HKEY_CLASSES_ROOT ((void *) 0x80000000UL)
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define FILE_ATTRIBUTE_DIRECTORY 0x00000010UL
#define WAIT_OBJECT_0 0UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define INVALID_HANDLE_VALUE ((void *) -1)

#define CABINET "CabinetWClass"
#define VK_F2 0x71
#define SW_SHOWNORMAL 1
#define TEXT_COMMAND "txtfile\\shell\\open\\command"
#define CHILD_COMMAND "APP.EXE /child %1"
#define OPENED_TITLE "/child C:\\SHELL\\START.TXT"
#define PROGRAM_TITLE "C:\\TOOLS\\FILESKID.EXE"

#define STEP_MS 20UL
#define FOUND_MS 5000UL
/* Room for a dialog or a message box to come up before the keys meant for it. */
#define SETTLE_MS 400UL

void mainCRTStartup(void);

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static const char *arguments(void)
{
    const char *line = GetCommandLineA();

    while (*line != '\0' && *line != ' ') {
        line++;
    }
    while (*line == ' ') {
        line++;
    }

    return line;
}

static void run_child(const char *title)
{
    MSG message;

    CreateWindowExA(0, "FilesUser", title, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 60, 60, 300, 100, 0,
                    0, GetModuleHandleA(0), 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    ExitProcess(0);
}

static void tap(unsigned char key)
{
    keybd_event(key, 0, 0, 0);
    keybd_event(key, 0, KEYEVENTF_KEYUP, 0);
}

static void type(const char *text)
{
    for (; *text != '\0'; text++) {
        tap((unsigned char) *text);
    }
}

/* Alt and a letter, as the menu bar takes a menu's mnemonic, then the item's. */
static void menu(unsigned char top, unsigned char item)
{
    keybd_event(VK_MENU, 0, 0, 0);
    tap(top);
    keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0);
    Sleep(SETTLE_MS);
    tap(item);
    Sleep(SETTLE_MS);
}

/* The folder window captioned @p title, once it is the one in front. */
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass, const char *lpszWindow);

static unsigned long state_of(void *list, unsigned long item)
{
    return (unsigned long) SendMessageA(list, LVM_GETITEMSTATE, item, LVIS_FOCUSED | LVIS_SELECTED);
}

/* End chooses the last item, Home the first, Ctrl+A every one, in the window titled so. */
static int choosing_right(const char *title)
{
    void *window = FindWindowA(CABINET, title);
    void *view = window != 0 ? FindWindowExA(window, 0, "SHELLDLL_DefView", 0) : 0;
    void *list = view != 0 ? FindWindowExA(view, 0, "SysListView32", 0) : 0;
    unsigned long count = list != 0 ? (unsigned long) SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) : 0;
    int right;

    if (count < 3) {
        return 0;
    }
    tap(VK_END);
    Sleep(SETTLE_MS);
    right = state_of(list, count - 1) == (LVIS_FOCUSED | LVIS_SELECTED) && state_of(list, 0) == 0;
    tap(VK_HOME);
    Sleep(SETTLE_MS);
    right = right && state_of(list, 0) == (LVIS_FOCUSED | LVIS_SELECTED) &&
            state_of(list, count - 1) == 0;
    keybd_event(VK_CONTROL, 0, 0, 0);
    tap('A');
    keybd_event(VK_CONTROL, 0, KEYEVENTF_KEYUP, 0);
    Sleep(SETTLE_MS);

    return right && (unsigned long) SendMessageA(list, LVM_GETSELECTEDCOUNT, 0, 0) == count;
}

static int titled(const char *title)
{
    for (unsigned long waited = 0; waited < FOUND_MS; waited += STEP_MS) {
        void *window = FindWindowA(CABINET, title);

        if (window != 0 && IsWindowVisible(window) && GetForegroundWindow() == window) {
            Sleep(SETTLE_MS);
            return 1;
        }
        Sleep(STEP_MS);
    }

    return 0;
}

static int closed(const char *title)
{
    for (unsigned long waited = 0; waited < FOUND_MS; waited += STEP_MS) {
        if (FindWindowA(CABINET, title) == 0) {
            return 1;
        }
        Sleep(STEP_MS);
    }

    return 0;
}

static int folder_is(const char *path, int there)
{
    for (unsigned long waited = 0; waited < FOUND_MS; waited += STEP_MS) {
        unsigned long attributes = GetFileAttributesA(path);
        int found = attributes != INVALID_FILE_ATTRIBUTES &&
                    (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;

        if (found == there) {
            return 1;
        }
        Sleep(STEP_MS);
    }

    return 0;
}

static unsigned long use_folders(void)
{
    unsigned long checks = 0;
    void *opened;

    /* Backspace: C:\'s window, then My Computer's; Down and Enter bring C:\'s back (SW20). */
    if (titled("Shell")) {
        tap(VK_BACK);
        if (titled(" (C:)")) {
            tap(VK_BACK);
            if (titled("My Computer")) {
                tap(VK_DOWN);
                tap(VK_RETURN);
                if (titled(" (C:)")) {
                    checks |= APP_FOLDER_KEYS_BROWSE;
                }
            }
        }
    }

    /* File, New, Folder: in its rename, typed; F2 and a new name; Delete, Yes (SW16:11, 66). */
    keybd_event(VK_MENU, 0, 0, 0);
    tap('F');
    keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0);
    Sleep(SETTLE_MS);
    tap('W');
    Sleep(SETTLE_MS);
    tap('F');
    Sleep(SETTLE_MS);
    type("NEW");
    tap(VK_RETURN);
    if (folder_is("C:\\NEW", 1)) {
        Sleep(SETTLE_MS);
        tap(VK_F2);
        Sleep(SETTLE_MS);
        type("OLD");
        tap(VK_RETURN);
        if (folder_is("C:\\OLD", 1) && folder_is("C:\\NEW", 0)) {
            checks |= APP_FOLDER_KEYS_MAKE;
            Sleep(SETTLE_MS);
            tap(VK_DELETE);
            Sleep(SETTLE_MS);
            tap('Y');
            if (folder_is("C:\\OLD", 0)) {
                checks |= APP_FOLDER_KEYS_DELETE;
            }
        }
    }

    /* S chooses Shell, whose window comes to the front; S there chooses Start, a document. */
    Sleep(SETTLE_MS);
    tap('S');
    tap(VK_RETURN);
    if (titled("Shell") &&
        RegSetValueA(HKEY_CLASSES_ROOT, TEXT_COMMAND, REG_SZ, CHILD_COMMAND,
                     sizeof(CHILD_COMMAND)) == 0) {
        tap('S');
        tap(VK_RETURN);
        for (unsigned long waited = 0; waited < FOUND_MS; waited += STEP_MS) {
            opened = FindWindowA("FilesUser", OPENED_TITLE);
            if (opened != 0 && IsWindowVisible(opened)) {
                checks |= APP_FOLDER_KEYS_OPEN;
                PostMessageA(opened, WM_CLOSE, 0, 0);
                break;
            }
            Sleep(STEP_MS);
        }
    }

    /* Up to C:\, T for Tools, and F there for its program, FILESKID.EXE (ADR-200). */
    Sleep(SETTLE_MS);
    tap(VK_BACK);
    if (titled(" (C:)")) {
        if (choosing_right(" (C:)")) {
            checks |= APP_FOLDER_KEYS_SELECT;
        }
        tap('T');
        tap(VK_RETURN);
        if (titled("Tools")) {
            tap('F');
            tap(VK_RETURN);
            for (unsigned long waited = 0; waited < FOUND_MS; waited += STEP_MS) {
                opened = FindWindowA("FilesUser", PROGRAM_TITLE);
                if (opened != 0 && IsWindowVisible(opened)) {
                    checks |= APP_FOLDER_KEYS_PROGRAM;
                    PostMessageA(opened, WM_CLOSE, 0, 0);
                    break;
                }
                Sleep(STEP_MS);
            }
        }
    }

    /* File, Close: Tools' window, in front again, goes. */
    Sleep(SETTLE_MS);
    if (titled("Tools")) {
        menu('F', 'C');
        if (closed("Tools")) {
            checks |= APP_FOLDER_KEYS_CLOSED;
        }
    }

    return checks;
}

void mainCRTStartup(void)
{
    static STARTUPINFOA startup;
    static char command[] = "SHELL.EXE";
    WNDCLASSA class_info = {0, (void *) procedure, 0, 0, 0, 0, 0, 0, 0, "FilesUser"};
    PROCESS_INFORMATION shell;
    unsigned long checks = 0;

    class_info.hInstance = GetModuleHandleA(0);
    RegisterClassA(&class_info);
    if (arguments()[0] == '/') {
        run_child(arguments());
    }

    static char self[260];

    GetModuleFileNameA(0, self, sizeof(self));
    if (!app_text_equal(self, "C:\\APP.EXE")) {
        run_child(self);
    }

    /* A file in C:'s root, named to come before its folders but for folders coming first. */
    void *early = CreateFileA("C:\\AAA.TXT", GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);

    if (early != INVALID_HANDLE_VALUE) {
        CloseHandle(early);
    }

    startup.cb = sizeof(startup);
    if (CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell)) {
        WaitForInputIdle(shell.hProcess, FOUND_MS);
        for (unsigned long waited = 0; waited < FOUND_MS && FindWindowA("Shell_TrayWnd", 0) == 0;
             waited += STEP_MS) {
            Sleep(STEP_MS);
        }
        ShellExecuteA(0, "open", "C:\\SHELL", 0, 0, SW_SHOWNORMAL);
        checks |= use_folders();
        TerminateProcess(shell.hProcess, 0);
        WaitForSingleObject(shell.hProcess, FOUND_MS);
        CloseHandle(shell.hThread);
        CloseHandle(shell.hProcess);
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
