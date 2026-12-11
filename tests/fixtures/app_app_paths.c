/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * ShellExecuteA finding a program by App Paths (PROVISIONAL, as Windows 95's
 * WRITE.EXE starts "wordpad.exe"): a name with .EXE and a bare one, the
 * program App Paths names started from its folder with App Paths' Path
 * before its PATH; a name App Paths gives a missing file is still not found,
 * or is found among the boot's modules when one has its name, as
 * hand.wordpad's WORDPAD.EXE is; and Windows 95's own entries for WordPad and
 * Paint are there. It reports
 * through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) long __stdcall RegCreateKeyA(void *hKey, const char *lpSubKey,
                                                   void **phkResult);
__declspec(dllimport) long __stdcall RegSetValueExA(void *hKey, const char *lpValueName,
                                                    unsigned long Reserved, unsigned long dwType,
                                                    const void *lpData, unsigned long cbData);
__declspec(dllimport) long __stdcall RegQueryValueA(void *hKey, const char *lpSubKey,
                                                    char *lpValue, long *lpcbValue);
__declspec(dllimport) long __stdcall RegCloseKey(void *hKey);
__declspec(dllimport) void *__stdcall ShellExecuteA(void *hwnd, const char *lpOperation,
                                                    const char *lpFile,
                                                    const char *lpParameters,
                                                    const char *lpDirectory, int nShowCmd);
__declspec(dllimport) void *__stdcall CreateFileA(const char *name, unsigned long access,
                                                  unsigned long share, void *security,
                                                  unsigned long disposition,
                                                  unsigned long attributes, void *template_file);
__declspec(dllimport) int __stdcall ReadFile(void *file, void *buffer, unsigned long size,
                                             unsigned long *read, void *overlapped);
__declspec(dllimport) int __stdcall CloseHandle(void *handle);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);

#define HKEY_LOCAL_MACHINE ((void *) 0x80000002UL)
#define REG_SZ 1UL
#define GENERIC_READ 0x80000000UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define SE_ERR_FNF 2UL
#define APP_PATHS "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\"

static char text[256];

static int registered(const char *program, const char *file, const char *path)
{
    char key_name[128];
    unsigned long at = 0;
    void *key = 0;
    int right;

    for (const char *from = APP_PATHS; *from != '\0'; from++) {
        key_name[at++] = *from;
    }
    for (const char *from = program; *from != '\0'; from++) {
        key_name[at++] = *from;
    }
    key_name[at] = '\0';
    if (RegCreateKeyA(HKEY_LOCAL_MACHINE, key_name, &key) != 0) {
        return 0;
    }
    right = RegSetValueExA(key, 0, 0, REG_SZ, file, app_strlen(file) + 1) == 0 &&
            (path == 0 || RegSetValueExA(key, "Path", 0, REG_SZ, path, app_strlen(path) + 1) == 0);
    (void) RegCloseKey(key);

    return right;
}

/* What the started program wrote, when it has: its PATH, waited for up to 5 s. */
static int written(const char *name)
{
    for (int tries = 0; tries < 100; tries++) {
        void *file = CreateFileA(name, GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0);
        unsigned long read = 0;

        if (file != INVALID_HANDLE_VALUE) {
            app_fill(text, 0, sizeof(text));
            (void) ReadFile(file, text, sizeof(text) - 1, &read, 0);
            (void) CloseHandle(file);
            return 1;
        }
        Sleep(50);
    }

    return 0;
}

static int path_first(void)
{
    const char *want = "C:\\APPS\\LIB;";

    for (unsigned long at = 0; want[at] != '\0'; at++) {
        if (text[at] != want[at]) {
            return 0;
        }
    }

    return 1;
}

static int default_is(const char *program, const char *file)
{
    char key_name[128];
    long size = sizeof(text);
    unsigned long at = 0;

    for (const char *from = APP_PATHS; *from != '\0'; from++) {
        key_name[at++] = *from;
    }
    for (const char *from = program; *from != '\0'; from++) {
        key_name[at++] = *from;
    }
    key_name[at] = '\0';

    return RegQueryValueA(HKEY_LOCAL_MACHINE, key_name, text, &size) == 0 &&
           app_text_equal(text, file);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    int path_right = 1;

    if (!registered("APPKID.EXE", "C:\\APPS\\SUB\\APPKID.EXE", "C:\\APPS\\LIB") ||
        !registered("GONE.EXE", "C:\\APPS\\GONE.EXE", 0) ||
        !registered("APP_APP_PATHS_KID.EXE", "C:\\APPS\\NOWHERE.EXE", 0)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    if ((unsigned long) ShellExecuteA(0, "open", "appkid.exe", "C:\\APPS\\ONE.TXT", 0, 1) > 32 &&
        written("C:\\APPS\\ONE.TXT")) {
        checks |= APP_APPPATHS_EXE;
        path_right = path_first();
    } else {
        path_right = 0;
    }
    if ((unsigned long) ShellExecuteA(0, "open", "appkid", "C:\\APPS\\TWO.TXT", 0, 1) > 32 &&
        written("C:\\APPS\\TWO.TXT")) {
        checks |= APP_APPPATHS_BARE;
        path_right = path_right && path_first();
    } else {
        path_right = 0;
    }
    if (path_right) {
        checks |= APP_APPPATHS_PATH;
    }
    if ((unsigned long) ShellExecuteA(0, "open", "gone.exe", 0, 0, 1) == SE_ERR_FNF &&
        (unsigned long) ShellExecuteA(0, "open", "app_app_paths_kid.exe", "C:\\APPS\\THREE.TXT", 0,
                                      1) > 32 &&
        written("C:\\APPS\\THREE.TXT")) {
        checks |= APP_APPPATHS_GONE;
    }
    if (default_is("WORDPAD.EXE", "C:\\Program Files\\Accessories\\WORDPAD.EXE") &&
        default_is("MSPAINT.EXE", "C:\\Program Files\\Accessories\\MSPAINT.EXE")) {
        checks |= APP_APPPATHS_DEFAULTS;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
