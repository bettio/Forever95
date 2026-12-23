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
 * Setup's wizard as a PC started from its CD shows it (ADR-603), for pictures
 * of FreeDOS's page: Setup's own sources, over a CD's list, a disk and sizes
 * that are made up here, and so stay as they are whatever FreeDOS's packages
 * and Forever95's files become. Nothing is installed: the tests quit it.
 */

#include "f95setup.h"

#include "target.h"

#define PACKAGES_MOST 16
/* What Forever95's own files take, as media.c would count them. */
#define FILES_BYTES 12000000UL
#define FILES_COUNT 60UL

void WinMainCRTStartup(void);

static const char listing[] =
    "[Groups]\r\nDISK=Disk tools\r\nFILES=File and text commands\r\n"
    "MEMORY=Memory and drivers\r\nKEYBOARD=Keyboards and languages\r\n"
    "EDITORS=Editors and programming\r\nHELP=Help and examples\r\n"
    "[Packages]\r\nKERNEL=ALWAYS 260000 20 1500000 300\r\n"
    "CHKDSK=DISK 1900000 40 900000 60 Chkdsk\r\nFDISK=DISK 1200000 30 800000 90 Fdisk\r\n"
    "FIND=FILES 2100000 50 700000 40 Find\r\nXCOPY=FILES 3200000 60 500000 30 Xcopy\r\n"
    "MEM=MEMORY 2400000 40 600000 50 Mem\r\n"
    "MKEYB=KEYBOARD 1700000 14 90000 8 MKEYB\r\n"
    "KEYB_LAY=KEYBOARD 310000 9 0 0 Keyboard layouts\r\n"
    "KEYB=KEYBOARD 240000 12 400000 20 Keyb\r\n"
    "EDIT=EDITORS 1600000 20 900000 70 Edit\r\nHTMLHELP=HELP 9000000 90 300000 10 Help\r\n"
    "[Needs]\r\nKEYB=KEYB_LAY\r\n"
    "[About]\r\nDISK=Programs that check, repair, copy and format disks.\r\n"
    "FILES=Commands that copy, find, compare and sort files.\r\n"
    "KEYBOARD=Keyboard layouts and characters of other languages.\r\n"
    "KEYB_LAY=The layouts of other countries, which Keyb gives the keyboard, and what each "
    "key is.\r\n";

static SetupState state;
static SetupPackage packages[PACKAGES_MOST];

void setup_say(const char *text)
{
    (void) text;
}

DWORD setup_media_room(const SetupMedia *media, BOOL sources, DWORD cluster_bytes)
{
    SetupPackageSize size = setup_packages_installed_size(&media->packages, sources);

    size.bytes += FILES_BYTES;
    size.count += FILES_COUNT;

    return setup_packages_room(size, cluster_bytes);
}

/* There is no Windows 95 to take anything from. */
BOOL setup_cabinets_open(const char *folder)
{
    (void) folder;

    return FALSE;
}

BOOL setup_cabinets_has(const char *name)
{
    (void) name;

    return FALSE;
}

BOOL setup_file_exists(const char *path)
{
    (void) path;

    return FALSE;
}

/* What the pages past FreeDOS's ask for, which no test here goes to. */
DWORD setup_media_steps(const SetupState *unused)
{
    (void) unused;

    return 0;
}

BOOL setup_install_windows_found(void)
{
    return FALSE;
}

BOOL setup_install_second_disk_found(void)
{
    return FALSE;
}

DWORD setup_install_steps(const SetupState *unused)
{
    (void) unused;

    return 0;
}

DWORD WINAPI setup_install_thread(void *context)
{
    (void) context;

    return 0;
}

void WinMainCRTStartup(void)
{
    SetupMedia *media = &state.media;
    HWND backdrop;

    state.instance = GetModuleHandleA(0);
    state.cd_start = TRUE;
    state.first_start = TRUE;
    lstrcpyA(media->root, "D:\\");
    media->freedos = listing;
    media->freedos_length = sizeof(listing) - 1;
    media->packages.packages = packages;
    media->packages.count = setup_packages_count(listing, sizeof(listing) - 1);
    state.disk.target = SetupTargetEmpty;
    state.disk.sectors = 1048576;
    state.disk.cluster_bytes = 4096;
    state.disk.free_kb = 523264;
    backdrop = setup_background_create(state.instance, TRUE);
    if (media->packages.count > PACKAGES_MOST ||
        !setup_packages_read(listing, sizeof(listing) - 1, &media->packages) || backdrop == 0 ||
        !setup_progress_register(state.instance)) {
        ExitProcess(2);
    }
    ExitProcess(setup_wizard_run(&state, backdrop) == SETUP_ID_NEXT ? 0 : 1);
}
