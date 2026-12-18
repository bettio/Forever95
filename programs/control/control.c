/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * CONTROL.EXE (ADR-408): opens a Control Panel applet, as Windows 95's
 * "CONTROL.EXE DESK.CPL" opened Display Properties (V1, SHOTSDP's launch).
 * The applet's file is loaded as a DLL and asked through its CPlApplet:
 * CPL_INIT, CPL_GETCOUNT and CPL_INQUIRE, then its first applet, or the one
 * numbered after a comma ("@1"), opened with CPL_DBLCLK, and CPL_STOP and
 * CPL_EXIT once it returns. A third field, the page, is handed over with
 * CPL_STARTWPARMS. The applet's windows are owned by a window of ours that
 * is never shown, as RUNDLL32's own window owns Windows 95's (SHOTSDP: the
 * sheet's owner is no window on the screen), so they have no taskbar button
 * of their own; it lies at the screen's top left (PROVISIONAL). With no
 * applet named it ends with 1 (PROVISIONAL: Windows 95's opens the Control
 * Panel's folder).
 */

#include "win32.h"

#define CPL_INIT 1U
#define CPL_GETCOUNT 2U
#define CPL_INQUIRE 3U
#define CPL_DBLCLK 5U
#define CPL_STOP 6U
#define CPL_EXIT 7U
#define CPL_STARTWPARMS 10U
#define NAME_SIZE 260
#define EXIT_NO_APPLET 1U

typedef LONG(WINAPI *CplProcedure)(HWND hwndCPl, UINT uMsg, LPARAM lParam1, LPARAM lParam2);

typedef struct
{
    int idIcon;
    int idName;
    int idInfo;
    LONG lData;
} CPLINFO;

/* The command line's first word after the program's own, up to the first comma or blank. */
static const char *after_program(const char *line)
{
    if (*line == '"') {
        line++;
        while (*line != '\0' && *line != '"') {
            line++;
        }
        if (*line == '"') {
            line++;
        }
    } else {
        while (*line != '\0' && *line != ' ') {
            line++;
        }
    }
    while (*line == ' ') {
        line++;
    }

    return line;
}

static int copy_field(const char *from, char *to, int size)
{
    int length = 0;

    while (from[length] != '\0' && from[length] != ',' && length < size - 1) {
        to[length] = from[length];
        length++;
    }
    to[length] = '\0';
    while (length > 0 && to[length - 1] == ' ') {
        to[--length] = '\0';
    }

    return length;
}

void mainCRTStartup(void)
{
    static char applet[NAME_SIZE];
    static char which[NAME_SIZE];
    static char page[NAME_SIZE];
    const char *arguments = after_program(GetCommandLineA());
    const char *field = arguments;
    HINSTANCE module;
    HWND owner;
    CplProcedure procedure;
    CPLINFO info;
    LONG count;
    LONG chosen = 0;

    if (copy_field(field, applet, sizeof(applet)) == 0) {
        ExitProcess(EXIT_NO_APPLET);
    }
    while (*field != '\0' && *field != ',') {
        field++;
    }
    if (*field == ',') {
        field++;
        copy_field(field, which, sizeof(which));
        while (*field != '\0' && *field != ',') {
            field++;
        }
        if (*field == ',') {
            copy_field(field + 1, page, sizeof(page));
        }
    }

    module = LoadLibraryA(applet);
    procedure = module != 0 ? (CplProcedure) GetProcAddress(module, "CPlApplet") : 0;
    owner = CreateWindowExA(0, "Static", "", WS_POPUP, 0, 0, 0, 0, 0, 0, GetModuleHandleA(0), 0);
    if (procedure == 0 || procedure(owner, CPL_INIT, 0, 0) == 0) {
        ExitProcess(EXIT_NO_APPLET);
    }
    count = procedure(owner, CPL_GETCOUNT, 0, 0);
    /* "@1" names the second applet, as Control_RunDLL's lines name it; a bare digit too. */
    {
        const char *digit = which[0] == '@' ? which + 1 : which;

        if (digit[0] >= '0' && digit[0] <= '9') {
            chosen = digit[0] - '0';
        }
    }
    if (chosen >= count) {
        chosen = 0;
    }
    procedure(owner, CPL_INQUIRE, chosen, (LPARAM) &info);
    if (page[0] != '\0') {
        procedure(owner, CPL_STARTWPARMS, chosen, (LPARAM) page);
    } else {
        procedure(owner, CPL_DBLCLK, chosen, info.lData);
    }
    for (LONG index = 0; index < count; index++) {
        procedure(owner, CPL_STOP, index, info.lData);
    }
    procedure(owner, CPL_EXIT, 0, 0);
    FreeLibrary(module);
    DestroyWindow(owner);
    ExitProcess(0);
}
