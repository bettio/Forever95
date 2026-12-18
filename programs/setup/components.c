/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "components.h"

#define WINDOWS "C:\\WINDOWS"
#define SYSTEM "C:\\WINDOWS\\SYSTEM"
#define COMMAND "C:\\WINDOWS\\COMMAND"
#define INF "C:\\WINDOWS\\INF"
#define ACCESSORIES "C:\\Program Files\\Accessories"
#define MEDIA "C:\\WINDOWS\\MEDIA"

#define COUNT(table) ((uint32_t) (sizeof(table) / sizeof((table)[0])))

/* MFC 3.0 and the C runtime it is built on, which Paint and WordPad share. */
#define MFC_FILES                                                                                  \
    {"mfc30.dll", SYSTEM, 0}, {"mfco30.dll", SYSTEM, 0}, {"mfcans32.dll", SYSTEM, 0},              \
        {"mfcuia32.dll", SYSTEM, 0}, {"msvcrt20.dll", SYSTEM, 0}, {"oledlg.dll", SYSTEM, 0}

static const SetupFile calculator_files[] = {{"calc.exe", WINDOWS, 0}};
static const SetupLink calculator_links[] = {{"Accessories", "Calculator", 0}};
static const SetupFile notepad_files[] = {{"notepad.exe", WINDOWS, 0}};
static const SetupLink notepad_links[] = {{"Accessories", "Notepad", 0}};
static const SetupFile controls_files[] = {{"comctl32.dll", SYSTEM, 0}};
static const SetupFile paint_files[] = {{"mspaint.exe", ACCESSORIES, 0}, MFC_FILES};
static const SetupLink paint_links[] = {{"Accessories", "Paint", 0}};
static const SetupFile wordpad_files[] = {
    {"wordpad.exe", ACCESSORIES, 0},
    {"write32.wpc", ACCESSORIES, 0},
    {"write.exe", WINDOWS, 0},
    {"riched32.dll", SYSTEM, 0},
    MFC_FILES,
};
static const SetupLink wordpad_links[] = {{"Accessories", "WordPad", 0}};
static const SetupFile freecell_files[] = {{"freecell.exe", WINDOWS, 0}, {"cards.dll", SYSTEM, 0}};
static const SetupLink freecell_links[] = {{"Accessories\\Games", "FreeCell", 0}};
static const SetupFile minesweeper_files[] = {{"winmine.exe", WINDOWS, 0}};
static const SetupLink minesweeper_links[] = {{"Accessories\\Games", "Minesweeper", 0}};
static const SetupFile solitaire_files[] = {{"sol.exe", WINDOWS, 0}, {"cards.dll", SYSTEM, 0}};
static const SetupLink solitaire_links[] = {{"Accessories\\Games", "Solitaire", 0}};
/* Windows 95 gives the Registry Editor and the Task List no shortcut of their own. */
static const SetupFile registry_files[] = {{"regedit.exe", WINDOWS, 0},
                                           {"comctl32.dll", SYSTEM, 0}};
static const SetupFile task_list_files[] = {{"taskman.exe", WINDOWS, 0}};
/*
 * MS-DOS Prompt's shortcut waits for COMMAND.COM to run in a DOS window; the
 * DOS programs Forever95 runs, and Windows 95's list of them, come now.
 */
static const SetupFile dos_files[] = {
    {"command.com", WINDOWS, 0}, {"edit.com", COMMAND, 0},   {"edit.hlp", COMMAND, 0},
    {"more.com", COMMAND, 0},    {"choice.com", COMMAND, 0}, {"attrib.exe", COMMAND, 0},
    {"apps.inf", INF, 0},
};

/*
 * Windows 95's own scheme, as its MOTOWN.INF and MMOPT.INF set it: the
 * startup sound, which its cabinets keep as MSSOUND.WAV, and the four sounds
 * of the scheme's seven events that Forever95's WINMM plays.
 */
static const SetupFile sounds_files[] = {
    {"mssound.wav", MEDIA, "The Microsoft Sound.wav"},
    {"tada.wav", MEDIA, 0},
    {"ding.wav", MEDIA, 0},
    {"chord.wav", MEDIA, 0},
};
static const SetupSound sounds_scheme[] = {
    {"SystemStart", 0},    {"SystemExit", 1},        {".Default", 2},       {"SystemHand", 3},
    {"SystemQuestion", 3}, {"SystemExclamation", 3}, {"SystemAsterisk", 3},
};

const SetupComponent setup_components[] = {
    {"Calculator", calculator_files, COUNT(calculator_files), calculator_links,
     COUNT(calculator_links), 0, 0},
    {"Notepad", notepad_files, COUNT(notepad_files), notepad_links, COUNT(notepad_links), 0, 0},
    {"Common controls", controls_files, COUNT(controls_files), 0, 0, 0, 0},
    {"Paint", paint_files, COUNT(paint_files), paint_links, COUNT(paint_links), 0, 0},
    {"WordPad", wordpad_files, COUNT(wordpad_files), wordpad_links, COUNT(wordpad_links), 0, 0},
    {"FreeCell", freecell_files, COUNT(freecell_files), freecell_links, COUNT(freecell_links), 0,
     0},
    {"Minesweeper", minesweeper_files, COUNT(minesweeper_files), minesweeper_links,
     COUNT(minesweeper_links), 0, 0},
    {"Solitaire", solitaire_files, COUNT(solitaire_files), solitaire_links, COUNT(solitaire_links),
     0, 0},
    {"Registry Editor", registry_files, COUNT(registry_files), 0, 0, 0, 0},
    {"Task List", task_list_files, COUNT(task_list_files), 0, 0, 0, 0},
    {"MS-DOS commands", dos_files, COUNT(dos_files), 0, 0, 0, 0},
    {"Sounds", sounds_files, COUNT(sounds_files), 0, 0, sounds_scheme, COUNT(sounds_scheme)},
};

const uint32_t setup_components_len = COUNT(setup_components);

uint32_t setup_components_found(setup_has_t has, void *context)
{
    uint32_t found = 0;

    for (uint32_t component = 0; component < setup_components_len; component++) {
        bool all = true;

        for (uint32_t file = 0; all && file < setup_components[component].files_len; file++) {
            all = has(context, &setup_components[component].files[file]);
        }
        if (all) {
            found |= 1U << component;
        }
    }

    return found;
}

bool setup_components_path(const SetupFile *file, char drive, char *out, uint32_t size)
{
    const char *parts[3] = {file->folder, "\\",
                            file->installed != 0 ? file->installed : file->name};
    uint32_t length = 0;

    /* A short name in capitals, as Windows 95 left its files; a long one as it is. */
    for (uint32_t part = 0; part < 3; part++) {
        for (const char *at = parts[part]; *at != '\0'; at++) {
            char c = *at;

            if (length + 1 >= size) {
                return false;
            }
            if (part == 2 && file->installed == 0 && c >= 'a' && c <= 'z') {
                c = (char) (c - 'a' + 'A');
            }
            out[length++] = c;
        }
    }
    out[length] = '\0';
    out[0] = drive;

    return true;
}
