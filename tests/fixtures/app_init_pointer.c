/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * INIT's shell on a disk whose kept registry holds a mouse setting, in force
 * by the time the shell starts, as Windows 95 takes it (ADR-630). Its
 * argument says which registry:
 *   /k  5, 9 and speed 1, which has no use for the second threshold: it is 0,
 *       and the registry still says 9, nothing having been written back;
 *   /s  speed 2 alone: the thresholds are Windows 95's 2 and 10;
 *   /n  a first threshold of -1, which no move passes; a setting below 0 is
 *       then saved with its sign.
 * The lines a notch of the wheel scrolls are in force too: 5 kept by /k, a
 * page by /n as -1, and Windows NT 4.0's 3 where /s keeps none.
 * The shell ends with 0 when all of it holds, else with a bit for each part
 * that does not (ADR-029).
 */

typedef struct
{
    long x;
    long y;
} POINT;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall lstrcmpA(const char *lpString1, const char *lpString2);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                          unsigned int uiParam, void *pvParam,
                                                          unsigned int fWinIni);
__declspec(dllimport) int __stdcall SetCursorPos(int X, int Y);
__declspec(dllimport) int __stdcall GetCursorPos(POINT *lpPoint);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long cButtons,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) long __stdcall RegOpenKeyExA(void *hKey, const char *lpSubKey,
                                                   unsigned long ulOptions,
                                                   unsigned long samDesired, void **phkResult);
__declspec(dllimport) long __stdcall RegQueryValueExA(void *hKey, const char *lpValueName,
                                                      unsigned long *lpReserved,
                                                      unsigned long *lpType, unsigned char *lpData,
                                                      unsigned long *lpcbData);
__declspec(dllimport) long __stdcall RegCloseKey(void *hKey);

#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define KEY_READ 0x20019UL
#define SPI_GETMOUSE 3U
#define SPI_SETMOUSE 4U
#define SPI_GETWHEELSCROLLLINES 104U
#define SPIF_UPDATEINIFILE 1U
#define MOUSEEVENTF_MOVE 0x0001UL

#define WRONG_SETTING 0x01U
#define WRONG_SLOW 0x02U
#define WRONG_QUICK 0x04U
#define WRONG_KEPT 0x08U
#define WRONG_ARGUMENT 0x10U
#define WRONG_WHEEL 0x20U

/* A registry's argument, its setting in force, and two moves each side of its last threshold. */
typedef struct
{
    char argument;
    int setting[3];
    unsigned long slow;
    long slow_distance;
    unsigned long quick;
    long quick_distance;
    int wheel_lines;
} Kept;

static const Kept registries[] = {
    {'k', {5, 0, 1}, 5, 5, 6, 12, 5},
    {'s', {2, 10, 2}, 10, 20, 11, 44, 3},
    {'n', {-1, 0, 1}, 3, 3, 200, 200, -1},
};

/* How far across @p counts take the pointer. */
static long moved(unsigned long counts)
{
    POINT at;

    SetCursorPos(100, 100);
    mouse_event(MOUSEEVENTF_MOVE, counts, 0, 0, 0);
    GetCursorPos(&at);

    return at.x - 100;
}

/* Whether the registry's Mouse key holds @p text by @p name. */
static int kept(const char *name, const char *text)
{
    char found[16] = "";
    unsigned long size = sizeof(found);
    unsigned long type;
    void *key;
    long read;

    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Control Panel\\Mouse", 0, KEY_READ, &key) != 0) {
        return 0;
    }
    read = RegQueryValueExA(key, name, 0, &type, (unsigned char *) found, &size);
    RegCloseKey(key);

    return read == 0 && lstrcmpA(found, text) == 0;
}

void mainCRTStartup(void)
{
    const char *line = GetCommandLineA();
    const Kept *expected = 0;
    int setting[3] = {-99, -99, -99};
    int wheel_lines = -99;
    unsigned int wrong = 0;
    unsigned int index;

    while (*line != '\0' && *line != '/') {
        line++;
    }
    for (index = 0; index < sizeof(registries) / sizeof(registries[0]); index++) {
        if (line[0] == '/' && line[1] == registries[index].argument) {
            expected = &registries[index];
        }
    }
    if (expected == 0) {
        ExitProcess(WRONG_ARGUMENT);
    }

    if (!SystemParametersInfoA(SPI_GETMOUSE, 0, setting, 0) ||
        setting[0] != expected->setting[0] || setting[1] != expected->setting[1] ||
        setting[2] != expected->setting[2]) {
        wrong |= WRONG_SETTING;
    }
    if (!SystemParametersInfoA(SPI_GETWHEELSCROLLLINES, 0, &wheel_lines, 0) ||
        wheel_lines != expected->wheel_lines) {
        wrong |= WRONG_WHEEL;
    }
    if (moved(expected->slow) != expected->slow_distance) {
        wrong |= WRONG_SLOW;
    }
    if (moved(expected->quick) != expected->quick_distance) {
        wrong |= WRONG_QUICK;
    }
    if (expected->argument == 'k' && !kept("MouseThreshold2", "9")) {
        wrong |= WRONG_KEPT;
    }
    if (expected->argument == 'n') {
        setting[0] = -2;
        if (!SystemParametersInfoA(SPI_SETMOUSE, 0, setting, SPIF_UPDATEINIFILE) ||
            !kept("MouseThreshold1", "-2")) {
            wrong |= WRONG_KEPT;
        }
    }
    ExitProcess(wrong);
}
