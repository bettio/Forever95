/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A shell for INIT.EXE that ends its session with ExitWindowsEx (ADR-203),
 * with a window of its own to be asked. With /logoff its first start logs
 * off and its second, once it has seen init's console window still there,
 * shuts down, or with /quit too ends by itself; with /restart it restarts.
 * It counts its starts in the
 * registry, which outlives it. Init's lines say what came of it; should the
 * console window be gone, or ExitWindowsEx answer FALSE, it ends with exit
 * code 1.
 */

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

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) long __stdcall RegCreateKeyA(void *hKey, const char *lpSubKey,
                                                  void **phkResult);
__declspec(dllimport) long __stdcall RegQueryValueExA(void *hKey, const char *lpValueName,
                                                     unsigned long *lpReserved,
                                                     unsigned long *lpType, unsigned char *lpData,
                                                     unsigned long *lpcbData);
__declspec(dllimport) long __stdcall RegSetValueExA(void *hKey, const char *lpValueName,
                                                   unsigned long Reserved, unsigned long dwType,
                                                   const unsigned char *lpData,
                                                   unsigned long cbData);
__declspec(dllimport) long __stdcall RegCloseKey(void *hKey);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall ExitWindowsEx(unsigned int uFlags, unsigned long dwReserved);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define COLOR_WINDOW 5
#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define REG_DWORD 4UL
#define EWX_LOGOFF 0U
#define EWX_SHUTDOWN 1U
#define EWX_REBOOT 2U
/* Init's console window's class, as Windows 95's console windows' (CONSOLE.EXE). */
#define CONSOLE_CLASS "tty"

static long __stdcall plain_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int has_word(const char *word)
{
    const char *line = GetCommandLineA();

    for (; *line != '\0'; line++) {
        const char *a = line;
        const char *b = word;

        while (*b != '\0' && *a == *b) {
            a++;
            b++;
        }
        if (*b == '\0') {
            return 1;
        }
    }
    return 0;
}

/* How many times this shell started before, now counted once more. */
static unsigned long starts_before(void)
{
    void *key = 0;
    unsigned long count = 0;
    unsigned long size = sizeof(count);
    unsigned long next;

    if (RegCreateKeyA(HKEY_CURRENT_USER, "Software\\Forever95\\SessionShell", &key) != 0) {
        return 0;
    }
    if (RegQueryValueExA(key, "Starts", 0, 0, (unsigned char *) &count, &size) != 0) {
        count = 0;
    }
    next = count + 1;
    RegSetValueExA(key, "Starts", 0, REG_DWORD, (const unsigned char *) &next, sizeof(next));
    RegCloseKey(key);
    return count;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned int flags = EWX_SHUTDOWN;

    window_class.style = 0;
    window_class.lpfnWndProc = plain_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_SESSION_SHELL";
    RegisterClassA(&window_class);
    CreateWindowExA(0, "F95_SESSION_SHELL", "session shell", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40,
                    40, 240, 120, 0, 0, GetModuleHandleA(0), 0);

    if (has_word("/restart")) {
        flags = EWX_REBOOT;
    } else if (has_word("/logoff") && starts_before() == 0) {
        flags = EWX_LOGOFF;
    } else if (has_word("/quit")) {
        ExitProcess(0);
    } else if (FindWindowA(CONSOLE_CLASS, 0) == 0) {
        ExitProcess(1);
    }
    ExitWindowsEx(flags, 0);
    ExitProcess(1);
}
