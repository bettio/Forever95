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
#define FILES(table) .files = (table), .files_len = COUNT(table)
#define LINKS(table) .links = (table), .links_len = COUNT(table)
#define SOUNDS(table) .sounds = (table), .sounds_len = COUNT(table)

const SetupComponentGroup setup_component_groups[] = {
    [SetupAccessories] = {"CALC", "Accessories", 0,
                          "Click the check box of each program you want."},
    [SetupGames] = {"GAMES", "Games", 0, "Click the check box of each program you want."},
    [SetupSounds] = {"SOUND", "Sounds", "Windows 95's own sounds, in place of Forever95's.",
                     "Click the check box of each sound you want."},
    [SetupWallpapers] = {"PICTURE", "Wallpapers", "Pictures and patterns for the desktop.",
                         "Click the check box of each wallpaper you want."},
    [SetupDosCommands] = {"PROMPT", "MS-DOS commands", "For MS-DOS programs and batch files.",
                          "Click the check box of each program you want."},
    [SetupSystemTools] = {"EXTRA", "System tools",
                          "Registry Editor, network programs, and files programs need.",
                          "Click the check box of each program you want."},
};

const uint32_t setup_component_groups_len = COUNT(setup_component_groups);

/* MFC 3.0 and the C runtime it is built on, which Paint and WordPad share. */
#define MFC_FILES                                                                                  \
    {"mfc30.dll", SYSTEM, 0, 322832}, {"mfco30.dll", SYSTEM, 0, 133392},                           \
        {"mfcans32.dll", SYSTEM, 0, 133904}, {"mfcuia32.dll", SYSTEM, 0, 5632},                    \
        {"msvcrt20.dll", SYSTEM, 0, 253952}, {"oledlg.dll", SYSTEM, 0, 112640}
/* The cards FreeCell and Solitaire draw. */
#define CARDS_FILE {"cards.dll", SYSTEM, 0, 148528}

static const SetupFile calculator_files[] = {{"calc.exe", WINDOWS, 0, 59392}};
static const SetupLink calculator_links[] = {{"Accessories", "Calculator", 0}};
static const SetupFile notepad_files[] = {{"notepad.exe", WINDOWS, 0, 34304}};
static const SetupLink notepad_links[] = {{"Accessories", "Notepad", 0}};
static const SetupFile paint_files[] = {{"mspaint.exe", ACCESSORIES, 0, 311808}, MFC_FILES};
static const SetupLink paint_links[] = {{"Accessories", "Paint", 0}};
static const SetupFile wordpad_files[] = {
    {"wordpad.exe", ACCESSORIES, 0, 183296},
    {"write32.wpc", ACCESSORIES, 0, 62464},
    {"write.exe", WINDOWS, 0, 5120},
    {"riched32.dll", SYSTEM, 0, 173536},
    MFC_FILES,
};
static const SetupLink wordpad_links[] = {{"Accessories", "WordPad", 0}};

static const SetupFile freecell_files[] = {{"freecell.exe", WINDOWS, 0, 28560}, CARDS_FILE};
static const SetupLink freecell_links[] = {{"Accessories\\Games", "FreeCell", 0}};
static const SetupFile minesweeper_files[] = {{"winmine.exe", WINDOWS, 0, 24176}};
static const SetupLink minesweeper_links[] = {{"Accessories\\Games", "Minesweeper", 0}};
static const SetupFile solitaire_files[] = {{"sol.exe", WINDOWS, 0, 171392}, CARDS_FILE};
static const SetupLink solitaire_links[] = {{"Accessories\\Games", "Solitaire", 0}};

/*
 * Windows 95's own scheme, as its MOTOWN.INF and MMOPT.INF set it: the
 * startup sound, which its cabinets keep as MSSOUND.WAV, and the four sounds
 * of the scheme's seven events that Forever95's WINMM plays. An event whose
 * sound is left out keeps Forever95's.
 */
static const SetupFile startup_files[] = {
    {"mssound.wav", MEDIA, "The Microsoft Sound.wav", 135876}};
static const SetupSound startup_sounds[] = {{"SystemStart", 0}};
static const SetupFile tada_files[] = {{"tada.wav", MEDIA, 0, 27516}};
static const SetupSound tada_sounds[] = {{"SystemExit", 0}};
static const SetupFile ding_files[] = {{"ding.wav", MEDIA, 0, 11586}};
static const SetupSound ding_sounds[] = {{".Default", 0}};
static const SetupFile chord_files[] = {{"chord.wav", MEDIA, 0, 24994}};
static const SetupSound chord_sounds[] = {
    {"SystemHand", 0}, {"SystemQuestion", 0}, {"SystemExclamation", 0}, {"SystemAsterisk", 0}};

/*
 * The MS-DOS prompt, with Windows 95's list of the DOS programs it knows, and
 * the PIF that Windows 95 writes for it at its first run, which closes its
 * window at EXIT.
 */
static const SetupFile prompt_files[] = {{"command.com", WINDOWS, 0, 93812},
                                         {"apps.inf", INF, 0, 62339}};
static const SetupLink prompt_links[] = {{"", "MS-DOS Prompt", 0}};
static const SetupFile prompt_pif = {"command.pif", WINDOWS, 0, 0};
static const SetupFile editor_files[] = {{"edit.com", COMMAND, 0, 69886},
                                         {"edit.hlp", COMMAND, 0, 10790}};
static const SetupFile attrib_files[] = {{"attrib.exe", COMMAND, 0, 15252}};
static const SetupFile choice_files[] = {{"choice.com", COMMAND, 0, 5175}};
static const SetupFile find_files[] = {{"find.exe", COMMAND, 0, 6658}};
static const SetupFile more_files[] = {{"more.com", COMMAND, 0, 10471}};
static const SetupFile sort_files[] = {{"sort.exe", COMMAND, 0, 25882}};

/* Windows 95 gives the Registry Editor and the Task List no shortcut of their own. */
static const SetupFile registry_files[] = {{"regedit.exe", WINDOWS, 0, 105984}};
static const SetupFile task_list_files[] = {{"taskman.exe", WINDOWS, 0, 28672}};
/* What Forever95 has none of its own for; its PING is there already. */
static const SetupFile telnet_files[] = {{"telnet.exe", WINDOWS, 0, 66672}};
/* The C library that Windows 95's programs for the prompt are built on. */
#define PROMPT_LIBRARY {"crtdll.dll", SYSTEM, 0, 161280}
static const SetupFile ftp_files[] = {{"ftp.exe", WINDOWS, 0, 37520}, PROMPT_LIBRARY};
static const SetupFile tracert_files[] = {{"tracert.exe", WINDOWS, 0, 9056}, PROMPT_LIBRARY};
static const SetupFile controls_files[] = {{"comctl32.dll", SYSTEM, 0, 379152}};
/* Both call COMCTL32 by numbers that only Windows 95's own has. */
#define CONTROLS "Common controls"
/*
 * What other people's programs take for granted on a Windows 95, the controls
 * among it, and Forever95 has none of: the box for text with fonts, which
 * installers show their licence in, and the Audio Compression Manager, which
 * players open a .WAV file through. The C library of Visual C++ 4.2 and later
 * came with the programs that need it, so a Windows 95 CD has none and a
 * Windows in use mostly does.
 */
static const SetupFile shared_files[] = {{"riched32.dll", SYSTEM, 0, 173536},
                                         {"msacm32.dll", SYSTEM, 0, 91648},
                                         {"msvcrt.dll", SYSTEM, 0, 280576}};

/* Windows 95's wallpapers, by the names its SHELL.INF and APPLETS.INF give them. */
#define WALLPAPER(cabinet_name, known_as, size)                                                    \
    {.key = "PICTURE",                                                                             \
     .title = (known_as),                                                                          \
     .group = SetupWallpapers,                                                                     \
     .files = &(const SetupFile) {(cabinet_name), WINDOWS, known_as ".bmp", (size)},               \
     .files_len = 1}

const SetupComponent setup_components[] = {
    {.key = "CALC",
     .title = "Calculator",
     .about = "Adds, subtracts, multiplies and divides, and has a scientific view.",
     .group = SetupAccessories,
     FILES(calculator_files),
     LINKS(calculator_links)},
    {.key = "NOTEPAD",
     .title = "Notepad",
     .about = "Writes and reads short texts.",
     .group = SetupAccessories,
     FILES(notepad_files),
     LINKS(notepad_links)},
    {.key = "PAINT",
     .title = "Paint",
     .about = "Draws pictures, and changes the ones you have.",
     .group = SetupAccessories,
     FILES(paint_files),
     LINKS(paint_links)},
    {.key = "WORDPAD",
     .title = "WordPad",
     .about = "Writes and reads letters with fonts and pictures.",
     .group = SetupAccessories,
     FILES(wordpad_files),
     LINKS(wordpad_links)},

    {.key = "FREECELL",
     .title = "FreeCell",
     .about = "A card game for one player, with every card face up.",
     .group = SetupGames,
     FILES(freecell_files),
     LINKS(freecell_links)},
    {.key = "MINES",
     .title = "Minesweeper",
     .about = "Find the mines without stepping on one.",
     .group = SetupGames,
     FILES(minesweeper_files),
     LINKS(minesweeper_links)},
    {.key = "SOLITAIR",
     .title = "Solitaire",
     .about = "The card game for one player.",
     .group = SetupGames,
     FILES(solitaire_files),
     LINKS(solitaire_links)},

    {.key = "SOUND",
     .title = "The Microsoft Sound",
     .about = "Plays when Forever95 starts.",
     .group = SetupSounds,
     FILES(startup_files),
     SOUNDS(startup_sounds)},
    {.key = "SOUND",
     .title = "Tada",
     .about = "Plays when Forever95 shuts down.",
     .group = SetupSounds,
     FILES(tada_files),
     SOUNDS(tada_sounds)},
    {.key = "SOUND",
     .title = "Ding",
     .about = "Plays when a program beeps.",
     .group = SetupSounds,
     FILES(ding_files),
     SOUNDS(ding_sounds)},
    {.key = "SOUND",
     .title = "Chord",
     .about = "Plays when a box asks you something, or tells you of a mistake.",
     .group = SetupSounds,
     FILES(chord_files),
     SOUNDS(chord_sounds)},

    WALLPAPER("thatch2.bmp", "Black Thatch", 182),
    WALLPAPER("rivets2.bmp", "Blue Rivets", 194),
    WALLPAPER("bubbles.bmp", "Bubbles", 2118),
    WALLPAPER("egypt.bmp", "Carved Stone", 582),
    WALLPAPER("circles.bmp", "Circles", 190),
    WALLPAPER("clouds.bmp", "Clouds", 307514),
    WALLPAPER("forest.bmp", "Forest", 66146),
    WALLPAPER("gator.bmp", "Gold Weave", 32850),
    WALLPAPER("hounds.bmp", "Houndstooth", 470),
    WALLPAPER("mesh.bmp", "Metal Links", 36182),
    WALLPAPER("pstripe.bmp", "Pinstripe", 578),
    WALLPAPER("3dblocks.bmp", "Red Blocks", 2754),
    WALLPAPER("sand.bmp", "Sandstone", 32854),
    WALLPAPER("setup.bmp", "Setup", 38462),
    WALLPAPER("weave2.bmp", "Stitches", 4678),
    WALLPAPER("bamboo.bmp", "Straw Mat", 590),
    WALLPAPER("redtile.bmp", "Tiles", 578),
    WALLPAPER("pyramid2.bmp", "Triangles", 198),
    WALLPAPER("halftone.bmp", "Waves", 190),

    {.key = "PROMPT",
     .title = "MS-DOS Prompt",
     .about = "Runs commands, MS-DOS programs and batch files in a window.",
     .group = SetupDosCommands,
     FILES(prompt_files),
     LINKS(prompt_links),
     .own = &prompt_pif},
    {.key = "EDITOR",
     .title = "MS-DOS Editor",
     .about = "Writes and reads texts at the MS-DOS prompt: type EDIT.",
     .group = SetupDosCommands,
     FILES(editor_files)},
    {.key = "COMMAND",
     .title = "Attrib",
     .about = "Shows and changes the attributes of files.",
     .group = SetupDosCommands,
     FILES(attrib_files)},
    {.key = "COMMAND",
     .title = "Choice",
     .about = "Lets a batch file ask for a key.",
     .group = SetupDosCommands,
     FILES(choice_files)},
    {.key = "COMMAND",
     .title = "Find",
     .about = "Shows the lines of a file that have a text in them.",
     .group = SetupDosCommands,
     FILES(find_files)},
    {.key = "COMMAND",
     .title = "More",
     .about = "Shows a long text one screen at a time.",
     .group = SetupDosCommands,
     FILES(more_files)},
    {.key = "COMMAND",
     .title = "Sort",
     .about = "Puts the lines of a text in order.",
     .group = SetupDosCommands,
     FILES(sort_files)},

    {.key = "REGEDIT",
     .title = "Registry Editor",
     .about = "Shows and changes the settings programs keep. To start it, type regedit in Run on "
              "the Start menu.",
     .group = SetupSystemTools,
     FILES(registry_files),
     .needs = CONTROLS},
    {.key = "TASKLIST",
     .title = "Task List",
     .about = "Shows the programs that run, and ends them. To start it, type taskman in Run on the "
              "Start menu.",
     .group = SetupSystemTools,
     FILES(task_list_files),
     .needs = CONTROLS},
    {.key = "NETWORK",
     .title = "Telnet",
     .about = "Works on another computer, at its own prompt. To start it, type telnet in Run on the "
              "Start menu.",
     .group = SetupSystemTools,
     FILES(telnet_files)},
    {.key = "NETWORK",
     .title = "FTP",
     .about = "Copies files from and to other computers. To start it, type ftp in Run on the Start "
              "menu.",
     .group = SetupSystemTools,
     FILES(ftp_files)},
    {.key = "NETWORK",
     .title = "Tracert",
     .about = "Shows the way to another computer: type tracert and its name at the MS-DOS prompt.",
     .group = SetupSystemTools,
     FILES(tracert_files)},
    {.key = "CONTROLS",
     .title = CONTROLS,
     .about = "Windows 95's own lists, bars and tabs, in place of Forever95's.",
     .group = SetupSystemTools,
     FILES(controls_files)},
    {.key = "SHARED",
     .title = "Files for other programs",
     .about = "Parts of Windows 95 that many programs you install ask for, and do not bring.",
     .group = SetupSystemTools,
     FILES(shared_files),
     .optional_len = 1,
     .needs = CONTROLS},
};

const uint32_t setup_components_len = COUNT(setup_components);

static bool same(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

/* A text of the table's into @p to from @p at on, cut where that ends; where it ended. */
static uint32_t add(const char *from, char *to, uint32_t at, uint32_t size)
{
    while (*from != '\0' && at + 1 < size) {
        to[at++] = *from++;
    }
    to[at] = '\0';

    return at;
}

/* The component called @p title; SETUP_PACKAGE_NONE for none. */
static uint32_t place_of(const char *title)
{
    for (uint32_t i = 0; title != 0 && i < setup_components_len; i++) {
        if (same(setup_components[i].title, title)) {
            return i;
        }
    }

    return SETUP_PACKAGE_NONE;
}

bool setup_components_optional(const SetupComponent *component, uint32_t file)
{
    return file >= component->files_len - component->optional_len;
}

static bool whole(setup_has_t has, void *context, const SetupComponent *component)
{
    for (uint32_t file = 0; has != 0 && file < component->files_len; file++) {
        if (!setup_components_optional(component, file) && !has(context, &component->files[file])) {
            return false;
        }
    }

    return true;
}

void setup_components_offer(setup_has_t has, void *context, bool in_place, SetupPackageList *parts)
{
    for (uint32_t i = 0; i < parts->count; i++) {
        const SetupComponent *component = &setup_components[i];
        SetupPackage *part = &parts->packages[i];
        uint32_t needs = place_of(component->needs);

        add(component->key, part->name, 0, sizeof(part->name));
        add(component->title, part->title, 0, sizeof(part->title));
        part->files = (SetupPackageSize) {0, 0};
        part->sources = (SetupPackageSize) {0, 0};
        part->group = SETUP_GROUP_ABSENT;
        part->needs = SETUP_PACKAGE_NONE;
        if (!whole(has, context, component) ||
            (needs != SETUP_PACKAGE_NONE && !whole(has, context, &setup_components[needs])) ||
            (in_place && component->links_len == 0 && component->sounds_len == 0)) {
            continue;
        }
        part->group = component->group;
        if (in_place) {
            continue;
        }
        part->needs = needs;
        for (uint32_t file = 0; file < component->files_len; file++) {
            part->files.bytes += component->files[file].bytes;
            part->files.count++;
        }
    }
}

/* Whether the component at @p index counts: one of the group's that Setup takes, or any of them. */
static bool counts(const SetupPackageList *parts, uint32_t group, bool all, uint32_t index)
{
    const SetupPackage *part = &parts->packages[index];

    return part->files.count > 0 && (group == SETUP_EVERY_GROUP || part->group == group) &&
           (all || setup_packages_installs(parts, index));
}

/* Whether one of the first @p before components that counts has the file too. */
static bool counted_before(const SetupPackageList *parts, uint32_t group, bool all, uint32_t before,
                           const SetupFile *file)
{
    for (uint32_t i = 0; i < before; i++) {
        const SetupComponent *component = &setup_components[i];

        for (uint32_t other = 0; counts(parts, group, all, i) && other < component->files_len;
             other++) {
            if (same(component->files[other].name, file->name)) {
                return true;
            }
        }
    }

    return false;
}

SetupPackageSize setup_components_size(const SetupPackageList *parts, uint32_t group)
{
    bool all = group != SETUP_EVERY_GROUP && setup_packages_choice(parts, group) == SetupChoiceNone;
    SetupPackageSize size = {0, 0};

    for (uint32_t i = 0; i < parts->count; i++) {
        const SetupComponent *component = &setup_components[i];

        for (uint32_t file = 0; counts(parts, group, all, i) && file < component->files_len;
             file++) {
            if (!counted_before(parts, group, all, i, &component->files[file])) {
                size.bytes += component->files[file].bytes;
                size.count++;
            }
        }
    }

    return size;
}

void setup_components_titles(const SetupPackageList *parts, uint32_t group, char *out,
                             uint32_t size)
{
    uint32_t left;
    uint32_t at = 0;

    setup_packages_installed(parts, group, &left);
    for (uint32_t i = 0; i < parts->count; i++) {
        if (parts->packages[i].group != group) {
            continue;
        }
        left--;
        at = add(parts->packages[i].title, out, at, size);
        at = add(left > 1 ? ", " : left == 1 ? " and " : ".", out, at, size);
    }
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
