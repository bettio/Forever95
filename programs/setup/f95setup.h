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
 * F95SETUP.EXE, Setup's part that runs in Forever95 (ADR-455): the blue
 * backdrop, the Setup Wizard over it, and the work its copying page does on
 * a thread of its own.
 */

#ifndef _F95SETUP_H_
#define _F95SETUP_H_

#include "win32.h"

#include "disk.h"
#include "files.h"
#include "media.h"

/* What win32.h does not name yet, as Windows 95's headers do. */
typedef HGDIOBJ HFONT;
typedef HGDIOBJ HPEN;
typedef HGDIOBJ HBITMAP;

#define WM_ERASEBKGND 0x0014
#define WM_USER 0x0400
#define WS_GROUP 0x00020000UL
#define WS_TABSTOP 0x00010000UL
#define DS_MODALFRAME 0x00000080UL
#define DS_CENTER 0x00000800UL
#define BS_DEFPUSHBUTTON 0x00000001UL
#define BS_GROUPBOX 0x00000007UL
#define BS_AUTORADIOBUTTON 0x00000009UL
#define SS_OWNERDRAW 0x0000000DUL
#define SS_ETCHEDHORZ 0x00000010UL
#define SS_NOPREFIX 0x00000080UL
#define WS_CAPTION 0x00C00000UL
#define SS_LEFT 0x00000000UL
#define SS_RIGHT 0x00000002UL
#define BS_PUSHBUTTON 0x00000000UL
#define COLOR_BTNFACE 15
#define SM_CXSCREEN 0
#define WS_BORDER 0x00800000UL
#define ES_MULTILINE 0x00000004UL
#define ES_AUTOHSCROLL 0x00000080UL
#define ES_READONLY 0x00000800UL
#define SM_CYSCREEN 1
#define EWX_REBOOT 0x00000002UL
#define WM_NEXTDLGCTL 0x0028
#define WM_LBUTTONDBLCLK 0x0203
#define LBS_SORT 0x00000002UL
#define LBS_DISABLENOSCROLL 0x00001000UL
#define LB_SETITEMDATA 0x019A
#define LR_SHARED 0x00008000U
#define DT_WORDBREAK 0x00000010U
#define DT_NOPREFIX 0x00000800U
#define PS_SOLID 0
#define FW_NORMAL 400

__declspec(dllimport) BOOL WINAPI ExitWindowsEx(UINT uFlags, DWORD dwReserved);
__declspec(dllimport) BOOL WINAPI CopyFileA(const char *lpExistingFileName,
                                            const char *lpNewFileName, BOOL bFailIfExists);

/* The wizard's buttons: Next is the default, as Enter answers it; Escape is Cancel. */
#define SETUP_ID_NEXT 1
#define SETUP_ID_CANCEL 2
#define SETUP_ID_BACK 3
/* The page's heading: a watcher reads it to tell one page from the next. */
#define SETUP_ID_HEADING 101
#define SETUP_ID_TEXT 102
#define SETUP_ID_LINE 103
#define SETUP_ID_SOURCE_FIRST 120
#define SETUP_ID_SOURCE_NONE (SETUP_ID_SOURCE_FIRST + SetupSourceNone)
#define SETUP_ID_CABINET_PATH 130
#define SETUP_ID_PROGRESS 140
#define SETUP_ID_FILE 141
/* FreeDOS's page: its list, the room, and what the list's selected row is. */
#define SETUP_ID_PARTS_TEXT 149
#define SETUP_ID_PARTS 150
#define SETUP_ID_NEEDED 151
#define SETUP_ID_FREE 152
#define SETUP_ID_ABOUT 153
#define SETUP_ID_COUNT 154
#define SETUP_ID_DETAILS 155
#define SETUP_ID_NEEDED_LABEL 160
#define SETUP_ID_FREE_LABEL 161
#define SETUP_ID_ABOUT_FRAME 162
/* The text of a page with nothing below it. */
#define SETUP_ID_LONG_TEXT 171
/* The license's page: what it says, and the box with the license. */
#define SETUP_ID_LICENSE_TEXT 172
#define SETUP_ID_LICENSE 173

/* The wizard's work tells it how far it has got, and when it has ended. */
#define SETUP_WM_STEP (WM_USER + 100)
#define SETUP_WM_DONE (WM_USER + 101)
/* wParam: every step the work takes, once its plan has it. */
#define SETUP_WM_TOTAL (WM_USER + 102)
/* lParam: a BOOL set to whether the folder of cabinets is there, the user asked for its CD. */
#define SETUP_WM_ASK_CABINETS (WM_USER + 103)

/* The sidebar's steps, in their order (background.c, ADR-600). */
typedef enum
{
    SetupStepPreparing,
    SetupStepCollecting,
    SetupStepCopying,
    SetupStepFinishing,
    SetupStepRestarting,
    SetupStepCount
} setup_step_t;

/* The wizard's pages; the disk's and FreeDOS's are the CD start's alone. */
typedef enum
{
    SetupPageWelcome,
    /* To read, not to agree to: using Forever95 asks for nothing. */
    SetupPageLicense,
    SetupPageDisk,
    SetupPageFreedos,
    SetupPageSource,
    /* What to take from that source, where there is one. */
    SetupPageWindows,
    SetupPageCopying,
    SetupPageFinishing
} setup_page_t;

/* Where Windows' programs come from (ADR-456): the richest found is the default. */
typedef enum
{
    SetupSourceNone,
    SetupSourceWindows,
    SetupSourceCabinets,
    SetupSourceSecondDisk,
    SetupSourceCount
} setup_source_t;

struct CabIndexEntry;

/* A file Setup takes: its name in the source, and the path it goes to. */
typedef struct SetupTake
{
    const char *name;
    /* Where the cabinets have it, once they are asked to give it. */
    const struct CabIndexEntry *entry;
    /* Its path in a source that keeps files whole: an old installation's. */
    char source[SETUP_PATH_SIZE];
    char target[SETUP_PATH_SIZE];
} SetupTake;

/* A sound of the scheme Setup sets: its event, and the file it plays. */
typedef struct SetupSchemeSound
{
    const char *event;
    char path[SETUP_PATH_SIZE];
} SetupSchemeSound;

/* A shortcut Setup makes in the Start menu: its file, and the program it starts. */
typedef struct SetupShortcut
{
    char path[SETUP_PATH_SIZE];
    char target[SETUP_PATH_SIZE];
} SetupShortcut;

typedef struct SetupState
{
    HINSTANCE instance;
    /* Forever95's first start: SYSTEM.INI's shell is not yet the desktop's. */
    BOOL first_start;
    /* Started from Setup's own CD, which prepares the PC's disk itself (ADR-603). */
    BOOL cd_start;
    SetupMedia media;
    SetupDisk disk;
    /* The sources of FreeDOS's packages chosen (media) are too. */
    BOOL sources;
    /* What the CD brings is on the disk, which starts Forever95. */
    BOOL installed;
    setup_page_t page;
    setup_source_t source;
    BOOL found[SetupSourceCount];
    char cabinets[SETUP_PATH_SIZE];
    /* Windows' components, those the source has and those chosen (windows_parts.h). */
    SetupPackageList windows;
    HWND wizard;
    /* What the copying page takes and makes, planned when it starts (setup_install_plan). */
    SetupTake *takes;
    DWORD takes_len;
    SetupShortcut *shortcuts;
    DWORD shortcuts_len;
    SetupSchemeSound *sounds;
    DWORD sounds_len;
    HFONT heading_font;
    /* What the copying page's work does, set before it starts. */
    DWORD steps_total;
    /* The step under way, and when the wizard was last told of one. */
    DWORD step;
    DWORD told_at;
    /* When the copying began, for the time it has left. */
    DWORD copy_started;
    BOOL succeeded;
    const char *failure;
} SetupState;

/* f95setup.c */
/* What Setup does, a line on the console it has none of: the serial line, where a test follows. */
void setup_say(const char *text);

/* background.c */
HWND setup_background_create(HINSTANCE instance, BOOL first_start);
void setup_background_step(setup_step_t step);
/* SETUP_LOOK_TIME_UNKNOWN until the pace is known (look.h). */
void setup_background_time(DWORD minutes);

/* wizard.c */
int setup_wizard_run(SetupState *state, HWND backdrop);

/* progress.c */
#define SETUP_PROGRESS_CLASS "F95SetupProgress"
/* wParam the steps done, lParam all of them. */
#define SETUP_PROGRESS_SET (WM_USER + 1)
BOOL setup_progress_register(HINSTANCE instance);

/* install.c */
/* Our files with long names, which the CD and DOS have by short ones, given their own. */
BOOL setup_install_names(void);
BOOL setup_install_windows_found(void);
BOOL setup_install_second_disk_found(void);
BOOL setup_install_plan(SetupState *state);
DWORD setup_install_steps(const SetupState *state);
DWORD WINAPI setup_install_thread(void *context);
/* The next step under way, its file at @p path: the wizard is told a few times a second. */
void setup_tell(SetupState *state, const char *path);

/* cabinets.c */
BOOL setup_cabinets_open(const char *folder);
BOOL setup_cabinets_has(const char *name);
BOOL setup_cabinets_take(SetupTake *takes, DWORD count, HWND wizard, DWORD first_step);

/* links.c */
BOOL setup_links_make(const SetupShortcut *shortcuts, DWORD count);

#endif
