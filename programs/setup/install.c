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
 * What the copying page does, on a thread of its own so that the wizard
 * keeps painting (ADR-455, ADR-456), after what Setup's own CD brings when
 * the PC started from it (media.c, ADR-603):
 *   1. the plan: the components chosen, as the source has them, each file
 *      once, and the shortcuts their programs get;
 *   2. the folders with long names that SETUP.EXE, in DOS, could not make:
 *      the Start menu's and the desktop's, where SHELL.EXE looks for them,
 *      and TEMP;
 *   3. the components' files, from the source;
 *   4. their shortcuts, under Windows 95's names.
 * The wizard hears of each step, and of the total once the plan has it.
 */

#include "f95setup.h"

#include "components.h"
#include "dos/setup_ini.h"
#include "windows_parts.h"

#define START_MENU_PROGRAMS "C:\\WINDOWS\\Start Menu\\Programs\\"
#define START_MENU "C:\\WINDOWS\\Start Menu"
/* Where a taken-over Windows' Start menu goes, by the path SETUP.EXE keeps its files at (ADR-457).
 */
#define START_MENU_ASIDE "C:\\F95OLD\\WINDOWS\\Start Menu"
/* Where the CD's files for Setup itself are, F95's among them (cmake/Setup.cmake). */
#define OWN_FOLDER "C:\\WINDOWS\\SYSTEM\\F95"
/* What runs commands and batch files, whoever's it is. */
#define COMMAND_COM "C:\\WINDOWS\\COMMAND.COM"
/* The files that come by short names, each with the name it is to have. */
#define LONG_NAMES OWN_FOLDER "\\NAMES.INI"

static const char *const folders[] = {
    "C:\\WINDOWS\\TEMP",
    "C:\\WINDOWS\\Start Menu",
    "C:\\WINDOWS\\Start Menu\\Programs",
    "C:\\WINDOWS\\Start Menu\\Programs\\StartUp",
    "C:\\WINDOWS\\Desktop",
    "C:\\WINDOWS\\Recent",
};

#define FOLDERS (sizeof(folders) / sizeof(folders[0]))
/* The wizard shows a file's name no longer than this before the next one's. */
#define TELL_MS 100UL

/* "PATH=NAME", a file of C: and the name it is to have, into both paths; FALSE for no such line. */
static BOOL name_paths(const char *line, char *from, char *to)
{
    DWORD name = 0;
    DWORD equals = 0;

    while (line[equals] != '\0' && line[equals] != '=') {
        if (line[equals++] == '\\') {
            name = equals;
        }
    }
    if (line[equals] == '\0') {
        return FALSE;
    }
    wsprintfA(from, "C:\\%s", line);
    from[3 + equals] = '\0';
    lstrcpyA(to, from);
    lstrcpyA(to + 3 + name, line + equals + 1);

    return TRUE;
}

BOOL setup_install_names(void)
{
    char line[SETUP_PATH_SIZE / 2];
    char from[SETUP_PATH_SIZE];
    char to[SETUP_PATH_SIZE];
    DWORD length = 0;
    uint32_t cursor = 0;
    BYTE *names = setup_file_read(LONG_NAMES, &length);
    BOOL done = names != 0;

    while (names != 0 && setup_ini_line((const char *) names, length, "LongNames", &cursor, line,
                                        sizeof(line)) == SetupIniOk) {
        if (!name_paths(line, from, to)) {
            done = FALSE;
        } else if (setup_file_exists(from)) {
            /* An earlier Setup's has the name already. */
            DeleteFileA(to);
            done = MoveFileA(from, to) && done;
        }
    }
    setup_file_release(names);

    return done;
}

/* Windows 95 or 98 in C:\WINDOWS, by the 16-bit system it starts from. */
BOOL setup_install_windows_found(void)
{
    return setup_file_exists("C:\\WINDOWS\\SYSTEM\\USER.EXE") &&
           setup_file_exists("C:\\WINDOWS\\SYSTEM\\KRNL386.EXE");
}

/* An old installation in D:\WINDOWS, a second disk's (ADR-458). */
BOOL setup_install_second_disk_found(void)
{
    return setup_file_exists("D:\\WINDOWS\\SYSTEM\\USER.EXE") &&
           setup_file_exists("D:\\WINDOWS\\SYSTEM\\KRNL386.EXE");
}

static BOOL append(char *out, const char *more)
{
    DWORD length = lstrlenA(out);

    if (length + lstrlenA(more) + 1 > SETUP_PATH_SIZE) {
        return FALSE;
    }
    lstrcpyA(out + length, more);

    return TRUE;
}

/* Zeroed room for @p count things of @p size bytes; for none there is room all the same. */
static void *room_for(DWORD count, DWORD size)
{
    return VirtualAlloc(0, (count + 1) * size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
}

/* As much as every component together takes and makes. */
static BOOL make_room(SetupState *state)
{
    DWORD files = 0;
    DWORD links = 0;
    DWORD sounds = 0;

    for (uint32_t index = 0; index < setup_components_len; index++) {
        files += setup_components[index].files_len;
        links += setup_components[index].links_len;
        sounds += setup_components[index].sounds_len;
    }
    state->takes = room_for(files, sizeof(*state->takes));
    state->shortcuts = room_for(links, sizeof(*state->shortcuts));
    state->sounds = room_for(sounds, sizeof(*state->sounds));

    return state->takes != 0 && state->shortcuts != 0 && state->sounds != 0;
}

static BOOL add_take(SetupState *state, const SetupFile *file)
{
    char target[SETUP_PATH_SIZE];

    if (!setup_components_path(file, 'C', target, SETUP_PATH_SIZE)) {
        return FALSE;
    }
    /* Paint and WordPad share MFC's DLLs: each file is taken once. */
    for (DWORD i = 0; i < state->takes_len; i++) {
        if (lstrcmpiA(state->takes[i].target, target) == 0) {
            return TRUE;
        }
    }
    state->takes[state->takes_len].name = file->name;
    lstrcpyA(state->takes[state->takes_len].target, target);
    if (!setup_components_path(file, 'D', state->takes[state->takes_len].source, SETUP_PATH_SIZE)) {
        return FALSE;
    }
    state->takes_len++;

    return TRUE;
}

static BOOL add_shortcut(SetupState *state, const SetupComponent *component, const SetupLink *link)
{
    SetupShortcut *shortcut = &state->shortcuts[state->shortcuts_len];

    shortcut->path[0] = '\0';
    if (!append(shortcut->path, START_MENU_PROGRAMS) || !append(shortcut->path, link->folder) ||
        (link->folder[0] != '\0' && !append(shortcut->path, "\\")) ||
        !append(shortcut->path, link->title) || !append(shortcut->path, ".lnk") ||
        !setup_components_path(&component->files[link->file], 'C', shortcut->target,
                               SETUP_PATH_SIZE)) {
        return FALSE;
    }
    state->shortcuts_len++;

    return TRUE;
}

static BOOL add_shortcuts(SetupState *state, const SetupComponent *component)
{
    for (uint32_t link = 0; link < component->links_len; link++) {
        if (!add_shortcut(state, component, &component->links[link])) {
            return FALSE;
        }
    }

    return TRUE;
}

/*
 * The MS-DOS Prompt has its shortcut on every PC (ADR-712): where Windows'
 * commands are not taken it starts those there are, FreeDOS's or the PC's own.
 */
static BOOL is_there_anyway(const SetupComponent *component)
{
    return component->own != 0 && setup_file_exists(COMMAND_COM);
}

BOOL setup_install_plan(SetupState *state)
{
    state->takes_len = 0;
    state->shortcuts_len = 0;
    state->sounds_len = 0;
    if (!make_room(state)) {
        return FALSE;
    }
    /* The wizard may have looked before its CD was in the drive, and the CD may lack some. */
    if (!setup_windows_look(state)) {
        state->failure = "Setup could not read the Windows 95 cabinets. Forever95 is "
                         "installed; run Setup again to take Windows' programs.";
        return FALSE;
    }
    for (uint32_t index = 0; index < setup_components_len; index++) {
        const SetupComponent *component = &setup_components[index];

        if (!setup_packages_installs(&state->windows, index)) {
            if (is_there_anyway(component) && !add_shortcuts(state, component)) {
                return FALSE;
            }
            continue;
        }
        for (uint32_t file = 0; state->source != SetupSourceWindows && file < component->files_len;
             file++) {
            if (setup_components_optional(component, file) &&
                !setup_windows_has(state, &component->files[file])) {
                continue;
            }
            if (!add_take(state, &component->files[file])) {
                return FALSE;
            }
        }
        if (!add_shortcuts(state, component)) {
            return FALSE;
        }
        for (uint32_t sound = 0; sound < component->sounds_len; sound++) {
            SetupSchemeSound *scheme = &state->sounds[state->sounds_len];

            if (!setup_components_path(&component->files[component->sounds[sound].file], 'C',
                                       scheme->path, SETUP_PATH_SIZE)) {
                return FALSE;
            }
            scheme->event = component->sounds[sound].event;
            state->sounds_len++;
        }
    }

    return TRUE;
}

DWORD setup_install_steps(const SetupState *state)
{
    return 1 + FOLDERS + state->takes_len + state->shortcuts_len + (state->sounds_len > 0 ? 1 : 0);
}

/*
 * Windows 95's scheme for its sounds taken: each event's sound under the
 * user's AppEvents, its .Default and its .Current, as Windows 95's INFs write
 * them (MMOPT.INF, MOTOWN.INF); WINMM plays what .Current names.
 */
static BOOL set_scheme(const SetupState *state)
{
    static const char *const kinds[] = {"\\.Default", "\\.Current"};

    for (DWORD sound = 0; sound < state->sounds_len; sound++) {
        for (DWORD kind = 0; kind < 2; kind++) {
            char key_name[SETUP_PATH_SIZE] = "AppEvents\\Schemes\\Apps\\.Default\\";
            const char *path = state->sounds[sound].path;
            HKEY key;
            LONG set;

            if (lstrlenA(key_name) + lstrlenA(state->sounds[sound].event) + lstrlenA(kinds[kind]) +
                    1 >
                SETUP_PATH_SIZE) {
                return FALSE;
            }
            lstrcatA(key_name, state->sounds[sound].event);
            lstrcatA(key_name, kinds[kind]);
            if (RegCreateKeyA(HKEY_CURRENT_USER, key_name, &key) != ERROR_SUCCESS) {
                return FALSE;
            }
            set = RegSetValueExA(key, "", 0, REG_SZ, (const BYTE *) path, lstrlenA(path) + 1);
            RegCloseKey(key);
            if (set != ERROR_SUCCESS) {
                return FALSE;
            }
        }
    }

    return TRUE;
}

/* What Setup itself brings with a component it takes, where the PC has none yet. */
static BOOL bring_own(const SetupState *state)
{
    char from[SETUP_PATH_SIZE];
    char to[SETUP_PATH_SIZE];

    for (uint32_t index = 0; index < setup_components_len; index++) {
        const SetupFile *own = setup_components[index].own;

        if (own == 0 || !setup_packages_installs(&state->windows, index)) {
            continue;
        }
        wsprintfA(from, OWN_FOLDER "\\%s", own->name);
        if (!setup_components_path(own, 'C', to, SETUP_PATH_SIZE) ||
            (!setup_file_exists(to) && !CopyFileA(from, to, TRUE))) {
            return FALSE;
        }
    }

    return TRUE;
}

/* A folder made where it is not there yet. */
static BOOL make_folder(const char *path)
{
    DWORD attributes = GetFileAttributesA(path);

    if (attributes != INVALID_FILE_ATTRIBUTES) {
        return (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    }

    return CreateDirectoryA(path, 0);
}

static DWORD fail(SetupState *state, const char *failure)
{
    if (state->failure == 0) {
        state->failure = failure;
    }
    setup_say("failed");
    state->succeeded = FALSE;
    PostMessageA(state->wizard, SETUP_WM_DONE, FALSE, 0);

    return 1;
}

void setup_tell(SetupState *state, const char *path)
{
    DWORD now = GetTickCount();

    state->step++;
    if (now - state->told_at >= TELL_MS) {
        state->told_at = now;
        /* Not posted: the path is the caller's, and changes with the next step. */
        SendMessageA(state->wizard, SETUP_WM_STEP, state->step, (LPARAM) path);
    }
}

/*
 * From Setup's own CD, the disk and everything the CD brings come first; the
 * Windows 95 CD may then have to take its place in the drive.
 */
static BOOL install_from_cd(SetupState *state)
{
    const char *failure = setup_media_install(state);
    BOOL there = TRUE;

    if (failure != 0) {
        fail(state, failure);
        return FALSE;
    }
    state->installed = TRUE;
    if (state->source == SetupSourceCabinets) {
        SendMessageA(state->wizard, SETUP_WM_ASK_CABINETS, 0, (LPARAM) &there);
        if (!there) {
            state->source = SetupSourceNone;
        }
    }

    return TRUE;
}

DWORD WINAPI setup_install_thread(void *context)
{
    SetupState *state = context;
    DWORD step;

    if (state->cd_start && !install_from_cd(state)) {
        return 1;
    }
    step = state->step;
    if (!setup_install_plan(state)) {
        return fail(state, "Setup could not plan what to take.");
    }
    PostMessageA(state->wizard, SETUP_WM_TOTAL, step + setup_install_steps(state), 0);

    /*
     * A Windows taken over keeps its Start menu aside, whole, unless an
     * earlier Setup did: Setup's own, of what it took, takes its place
     * (ADR-457).
     */
    PostMessageA(state->wizard, SETUP_WM_STEP, step++, (LPARAM) START_MENU);
    if (setup_install_windows_found() && setup_file_exists(START_MENU) &&
        !setup_file_exists(START_MENU_ASIDE) &&
        (!make_folder("C:\\F95OLD") || !make_folder("C:\\F95OLD\\WINDOWS") ||
         !MoveFileA(START_MENU, START_MENU_ASIDE))) {
        return fail(state, "Setup could not keep Windows' Start menu aside in C:\\F95OLD.");
    }
    for (DWORD folder = 0; folder < FOLDERS; folder++) {
        PostMessageA(state->wizard, SETUP_WM_STEP, step++, (LPARAM) folders[folder]);
        if (!make_folder(folders[folder])) {
            return fail(state, "Setup could not make one of the Start menu's folders on drive "
                               "C:. Forever95 is installed; run Setup again to finish it.");
        }
    }
    if (state->takes_len > 0 && state->source == SetupSourceCabinets &&
        !setup_cabinets_take(state->takes, state->takes_len, state->wizard, step)) {
        return fail(state, "Setup could not take every file of Windows' programs from the "
                           "cabinets. Forever95 is installed; run Setup again to take them.");
    }
    for (DWORD take = 0; state->source == SetupSourceSecondDisk && take < state->takes_len;
         take++) {
        PostMessageA(state->wizard, SETUP_WM_STEP, step + take, (LPARAM) state->takes[take].target);
        if (!setup_file_make_folders(state->takes[take].target) ||
            !CopyFileA(state->takes[take].source, state->takes[take].target, FALSE)) {
            return fail(state, "Setup could not copy Windows' programs from the second disk. "
                               "Forever95 is installed; run Setup again to take them.");
        }
    }
    step += state->takes_len;
    if (!bring_own(state)) {
        return fail(state, "Setup could not copy a file of Forever95's own. Forever95 is "
                           "installed; run Setup again to finish it.");
    }
    for (DWORD shortcut = 0; shortcut < state->shortcuts_len; shortcut++) {
        PostMessageA(state->wizard, SETUP_WM_STEP, step++,
                     (LPARAM) state->shortcuts[shortcut].path);
    }
    if (state->shortcuts_len > 0 && !setup_links_make(state->shortcuts, state->shortcuts_len)) {
        return fail(state, "Setup could not make the Start menu's shortcuts. Forever95 is "
                           "installed; run Setup again to make them.");
    }
    if (state->sounds_len > 0) {
        PostMessageA(state->wizard, SETUP_WM_STEP, step++, (LPARAM) "AppEvents");
        if (!set_scheme(state)) {
            return fail(state, "Setup could not set Windows 95's sounds. Forever95 is installed; "
                               "run Setup again to set them.");
        }
    }
    setup_say("done");
    state->succeeded = TRUE;
    PostMessageA(state->wizard, SETUP_WM_DONE, TRUE, 0);

    return 0;
}
