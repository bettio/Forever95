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
 *
 * Setup's own CD starts it as "F95SETUP.EXE /CD" on a PC that may have
 * nothing on its disk (ADR-603): the wizard then prepares the disk and puts
 * FreeDOS and Forever95 on it first, and the restart is into them.
 */

#include "f95setup.h"

#include "dos/setup_ini.h"

#define DESKTOP_SHELL "SHELL.EXE"
#define SYSTEM_INI "C:\\WINDOWS\\SYSTEM.INI"
#define SYSTEM_INI_RESOURCE "SYSTEMINI"
#define CLASSIC_SECTION "Forever95"
#define CLASSIC_SECTION_SIZE 1024
#define CD_ARGUMENT "/CD"
#define SAY_SIZE 160

void WinMainCRTStartup(void);

static SetupState state;

/* Forever95's first start: SYSTEM.INI's shell is still what SETUP.EXE set, not the desktop. */
static BOOL is_first_start(void)
{
    char shell[SETUP_PATH_SIZE];

    GetPrivateProfileStringA("boot", "shell", "", shell, sizeof(shell), "SYSTEM.INI");

    return lstrcmpiA(shell, DESKTOP_SHELL) != 0;
}

/* Setup's one argument, the last word of its command line. */
static BOOL is_cd_start(void)
{
    const char *line = GetCommandLineA();
    DWORD length = lstrlenA(line);
    DWORD word = sizeof(CD_ARGUMENT) - 1;

    return length > word && lstrcmpiA(line + length - word, CD_ARGUMENT) == 0;
}

void setup_say(const char *text)
{
    char line[SAY_SIZE];
    DWORD written;

    if (lstrlenA(text) + sizeof("SETUP: \r\n") <= SAY_SIZE) {
        wsprintfA(line, "SETUP: %s\r\n", text);
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, lstrlenA(line), &written, 0);
    }
}

/* What the wizard tells and asks of, when the CD started the PC: the CD's lists, and the disk. */
static BOOL read_cd(HWND backdrop)
{
    while (!setup_media_open(&state.media)) {
        if (MessageBoxA(backdrop,
                        "Setup cannot read its CD in any CD-ROM drive. Put the CD in the drive "
                        "again, then click OK.\n\nForever95 works with IDE CD-ROM drives. Where "
                        "the drive is on a SATA controller, the computer's BIOS setup may have a "
                        "setting that shows it as an IDE drive.\n\nTo restart the computer, click "
                        "Cancel.",
                        "Forever95 Setup", MB_OKCANCEL | MB_ICONEXCLAMATION) != IDOK) {
            return FALSE;
        }
    }
    setup_disk_look(&state.disk);

    return TRUE;
}

/*
 * SYSTEM.INI itself tells how to have all as on Windows 95 where Forever95
 * does more (ADR-719). The section goes behind what the file has: a Windows
 * taken over keeps every line, and a section that is there already its answer.
 */
static void add_classic_section(void)
{
    static char added[CLASSIC_SECTION_SIZE];
    HANDLE found = FindResourceA(state.instance, SYSTEM_INI_RESOURCE, RT_RCDATA);
    const char *ours = LockResource(LoadResource(state.instance, found));
    DWORD length = 0;
    BYTE *text = setup_file_read(SYSTEM_INI, &length);
    uint32_t more = 0;

    if (text == 0 ||
        setup_ini_to_add((const char *) text, length, CLASSIC_SECTION, ours,
                         SizeofResource(state.instance, found), added, sizeof(added),
                         &more) != SetupIniOk ||
        (more != 0 && !setup_file_append(SYSTEM_INI, added, more))) {
        setup_say("SYSTEM.INI is without its section " CLASSIC_SECTION);
    }
    setup_file_release(text);
}

void WinMainCRTStartup(void)
{
    HWND backdrop;
    int result;

    state.instance = GetModuleHandleA(0);
    state.cd_start = is_cd_start();
    state.first_start = state.cd_start || is_first_start();
    backdrop = setup_background_create(state.instance, state.first_start);
    if (backdrop == 0 || !setup_progress_register(state.instance)) {
        ExitProcess(1);
    }
    /* SETUP.EXE's copies, whatever the user asks of the wizard. */
    if (state.first_start && !state.cd_start && !setup_install_names()) {
        setup_say("a file kept its short name");
    }
    result =
        state.cd_start && !read_cd(backdrop) ? SETUP_ID_CANCEL : setup_wizard_run(&state, backdrop);

    /*
     * The first start ends with the desktop as the shell, whether Setup
     * finished or was quit: Forever95 is installed either way, and Setup
     * can be run again. From the CD it is installed only once Setup has done
     * it, and the CD's own SYSTEM.INI, which starts Setup, stands in for the
     * disk's until the disk has one: what it says of Setup stays behind. The
     * write reaches the disk before the restart.
     */
    if (state.first_start) {
        setup_background_step(SetupStepRestarting);
        if (!state.cd_start || state.installed) {
            WritePrivateProfileStringA("boot", "setup", 0, "SYSTEM.INI");
            WritePrivateProfileStringA("boot", "shell", DESKTOP_SHELL, "SYSTEM.INI");
            WritePrivateProfileStringA(0, 0, 0, "SYSTEM.INI");
            add_classic_section();
        }
        ExitWindowsEx(EWX_REBOOT, 0);
    }
    ExitProcess(result == SETUP_ID_NEXT ? 0 : 1);
}
