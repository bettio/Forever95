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
 * Q97IDLE's console program: what WaitForInputIdle answers for a program of
 * the console subsystem, and which thread its console's window says it is.
 *
 * It imports KERNEL32 alone, as a plain console program does, so that nothing
 * of USER is set up for it while Q97USER3's waiting child (/q97wait) asks
 * WaitForInputIdle about it. It gives its console the title "Q97 con N" (N
 * from "/q97con N"), by which Q97USER3 finds the window meanwhile, and waits,
 * calling nothing, until the block Q97CON says stop or its 8 s are up. Only
 * then does it load USER32 itself: it asks its own window's thread and
 * process, hands the foreground to Q97USER3's home window, so that it never
 * ends owning the active window, and ends. It never writes a line.
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#define Q97_CON_NAME "Q97CON"
#define Q97_CON_SIZE 4096
#define Q97_CON_WORD "/q97con"
#define Q97_HOME_CLASS "W95T_Q97H"
#define Q97_CODE 0x97000000UL
#define Q97_LIFE_MS 8000

/* Q97USER3.C holds the same layout. */
typedef struct Q97Con
{
    volatile LONG stop;
    volatile DWORD up[3];
    DWORD pid[3];
    DWORD tid[3];
    DWORD found[3];
    DWORD win_tid[3];
    DWORD win_pid[3];
    DWORD gave[3];
} Q97Con;

typedef HWND(WINAPI *Q97FindWindow)(LPCSTR class_name, LPCSTR title);
typedef DWORD(WINAPI *Q97WindowOwner)(HWND window, LPDWORD process);
typedef BOOL(WINAPI *Q97Front)(HWND window);

/* The number after the word, 1 or 2; 0 when the word is not there. */
static DWORD q97_number(void)
{
    const char *command = GetCommandLineA();
    DWORD index;
    DWORD length;

    if (command == NULL) {
        return 0;
    }
    for (index = 0; command[index] != '\0'; index++) {
        for (length = 0; Q97_CON_WORD[length] != '\0' &&
                         command[index + length] == Q97_CON_WORD[length];
             length++) {
        }
        if (Q97_CON_WORD[length] == '\0') {
            index += length;
            while (command[index] == ' ') {
                index++;
            }
            return command[index] == '2' ? 2 : 1;
        }
    }
    return 0;
}

/* Asked only once the waiting is over: USER32 loaded, the window found by its title. */
static void q97_ask(Q97Con *con, DWORD number, const char *title)
{
    HMODULE user = LoadLibraryA("USER32.DLL");
    Q97FindWindow find_window;
    Q97WindowOwner window_owner;
    Q97Front front;
    HWND window = NULL;
    HWND home = NULL;
    DWORD pid = 0;

    if (user == NULL) {
        return;
    }
    find_window = (Q97FindWindow) GetProcAddress(user, "FindWindowA");
    window_owner = (Q97WindowOwner) GetProcAddress(user, "GetWindowThreadProcessId");
    front = (Q97Front) GetProcAddress(user, "SetForegroundWindow");
    if (find_window != NULL) {
        window = find_window(NULL, title);
        home = find_window(Q97_HOME_CLASS, NULL);
    }
    con->found[number] = (DWORD) (window != NULL);
    if (window != NULL && window_owner != NULL) {
        con->win_tid[number] = window_owner(window, &pid);
        con->win_pid[number] = pid;
    }
    if (home != NULL && front != NULL) {
        con->gave[number] = (DWORD) (front(home) != 0);
        Sleep(150);
    }
}

void w95t_entry(void)
{
    HANDLE mapping;
    Q97Con *con;
    DWORD number = q97_number();
    DWORD start = GetTickCount();
    char title[16];

    if (number == 0) {
        ExitProcess(Q97_CODE | 0xC0EE);
    }
    mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, Q97_CON_SIZE,
                                 Q97_CON_NAME);
    con = mapping != NULL ? (Q97Con *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0) : NULL;
    if (con == NULL) {
        ExitProcess(Q97_CODE | 0xC0EF);
    }
    con->pid[number] = GetCurrentProcessId();
    con->tid[number] = GetCurrentThreadId();
    lstrcpyA(title, "Q97 con 0");
    title[8] = (char) ('0' + number);
    SetConsoleTitleA(title);
    con->up[number] = 1;
    while (con->stop == 0 && GetTickCount() - start < Q97_LIFE_MS) {
        Sleep(20);
    }
    q97_ask(con, number, title);
    ExitProcess(Q97_CODE | 0xC000 | number);
}
