/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * F95SETUP.EXE, the part of Setup that runs in Forever95 (ADR-455). At
 * Forever95's first start INIT runs it as the shell, as SETUP.EXE left
 * SYSTEM.INI's [boot] shell=: it covers the screen with Setup's backdrop,
 * takes Windows' programs from a source the user picks in its wizard, makes
 * SHELL.EXE the shell from then on, and restarts the machine into F95. Run
 * again later, from the Run box, it does the same work and just closes.
 */

#include "f95setup.h"

#define DESKTOP_SHELL "SHELL.EXE"

void WinMainCRTStartup(void);

static SetupState state;

/* Forever95's first start: SYSTEM.INI's shell is still what SETUP.EXE set, not the desktop. */
static BOOL is_first_start(void)
{
    char shell[SETUP_PATH_SIZE];

    GetPrivateProfileStringA("boot", "shell", "", shell, sizeof(shell), "SYSTEM.INI");

    return lstrcmpiA(shell, DESKTOP_SHELL) != 0;
}

void WinMainCRTStartup(void)
{
    HWND backdrop;
    int result;

    state.instance = GetModuleHandleA(0);
    state.first_start = is_first_start();
    backdrop = setup_background_create(state.instance, state.first_start);
    if (backdrop == 0 || !setup_progress_register(state.instance)) {
        ExitProcess(1);
    }
    result = setup_wizard_run(&state, backdrop);

    /*
     * The first start ends with the desktop as the shell, whether Setup
     * finished or was quit: Forever95 is installed either way, and Setup
     * can be run again. The write reaches the disk before the restart.
     */
    if (state.first_start) {
        setup_background_step(SetupStepRestarting);
        WritePrivateProfileStringA("boot", "shell", DESKTOP_SHELL, "SYSTEM.INI");
        WritePrivateProfileStringA(0, 0, 0, "SYSTEM.INI");
        ExitWindowsEx(EWX_REBOOT, 0);
    }
    ExitProcess(result == SETUP_ID_NEXT ? 0 : 1);
}
