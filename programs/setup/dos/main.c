/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SETUP.EXE, the Setup CD's DOS stage (ADR-454). It copies Forever95's files
 * from the F95 folder beside it onto C:, as SETUP.INI's [Files] lists them,
 * keeping in C:\F95OLD whatever of the machine's own they replace; copies a
 * Windows 95 CD's cabinets to C:\WIN95 when DOS can read one; makes F95 the
 * machine's start; has Forever95's first start run what SETUP.INI names;
 * and starts F95, which starts Forever95. What it does goes on COM1 too, a
 * "SETUP: " line a step, where a test follows it.
 *
 * Real-mode DOS has no long names, so everything it writes has a short one:
 * the rest of Setup, which needs long ones, runs in Forever95 itself.
 */

#include <stdbool.h>
#include <stdint.h>

#include "dos16.h"
#include "screen.h"
#include "setup_ini.h"
#include "setup_paths.h"
#include "setup_start.h"
#include "setup_text.h"

#define PATH_SIZE 128
/* SETUP.INI, read whole: a few hundred bytes a dozen files. */
#define INI_SIZE 0x1000U
/* What a copy goes through; and a text Setup changes, read into one, rewritten into the other. */
#define COPY_SIZE 0x2000U
#define EDIT_SIZE 0x1800U
#define ENVIRONMENT_READ 0x1000U
#define DOS_VERSION_LOWEST 3U
#define DRIVE_C 3U
/* Room left on C: past what Setup copies, for Forever95's first start to write its own. */
#define ROOM_SPARE 0x100000U
#define ANY_FILE (DOS16_READ_ONLY | DOS16_HIDDEN | DOS16_SYSTEM)

#define F95_PATH "C:\\WINDOWS\\F95.COM"
#define WIN_COM "C:\\WINDOWS\\WIN.COM"
#define WINDOWS_USER "C:\\WINDOWS\\SYSTEM\\USER.EXE"
#define SYSTEM_INI "C:\\WINDOWS\\SYSTEM.INI"
#define MSDOS_SYS "C:\\MSDOS.SYS"
#define FDCONFIG_SYS "C:\\FDCONFIG.SYS"
#define CONFIG_SYS "C:\\CONFIG.SYS"
#define START_LIST "C:\\WINDOWS\\SYSTEM\\F95\\START.LST"
#define START_LIST_TWO_DISKS "C:\\WINDOWS\\SYSTEM\\F95\\START2.LST"
#define WIN95_FOLDER "C:\\WIN95\\"
#define WINDOWS_FOLDER "C:\\WINDOWS"

typedef struct Setup
{
    char folder[PATH_SIZE];
    char entry[PATH_SIZE];
    char source[PATH_SIZE];
    char target[PATH_SIZE];
    char aside[PATH_SIZE];
    char folder_path[PATH_SIZE];
    char first_start[PATH_SIZE];
    char batch[PATH_SIZE];
    char value[PATH_SIZE];
    char ini[INI_SIZE];
    uint32_t ini_length;
    uint32_t files;
    uint32_t bytes;
    bool windows;
    uint8_t copy[COPY_SIZE] __attribute__((aligned(4)));
    char edit_in[EDIT_SIZE];
    char edit_out[EDIT_SIZE];
} Setup;

/* In the zeroed data: a program of ours has one segment, and its stack is too small for this. */
static Setup setup;

static void say_path(const char *before, const char *path, const char *after)
{
    Dos16Text text;

    dos16_text_start(&text);
    dos16_text_add(&text, before);
    dos16_text_add(&text, path);
    dos16_text_add(&text, after);
    dos16_say(text.text);
}

/* What stops Setup: on the screen DOS's prompt comes back to, and on COM1. */
static bool fail(const char *what, const char *path)
{
    screen_end();
    say_path("SETUP: cannot ", what, path);

    return false;
}

static void say_number(const char *before, uint32_t number, const char *after)
{
    Dos16Text text;

    dos16_text_start(&text);
    dos16_text_add(&text, before);
    dos16_text_decimal(&text, number);
    dos16_text_add(&text, after);
    dos16_serial_line(text.text);
}

static bool join(char *out, const char *first, const char *second)
{
    return dos16_path_join(out, PATH_SIZE, first, second);
}

static bool exists(const char *path, uint32_t *attributes)
{
    uint32_t ignored;

    return dos16_attributes(path, attributes != 0 ? attributes : &ignored);
}

/*
 * DOS puts a program's own path after its environment's last string and a
 * word: the Setup CD's files are in that path's folder, and below it.
 */
static bool find_folder(void)
{
    char *environment = (char *) setup.copy;
    uint32_t at = 0;
    uint32_t cut = 0;

    dos16_far_read(dos16_psp_word(DOS16_PSP_ENVIRONMENT) << 4, environment, ENVIRONMENT_READ);
    environment[ENVIRONMENT_READ - 1] = '\0';
    while (at + 4 < ENVIRONMENT_READ && environment[at] != '\0') {
        at += dos16_length(environment + at) + 1;
    }

    const char *program = environment + at + 3;

    if (at + 3 >= ENVIRONMENT_READ || dos16_length(program) >= PATH_SIZE) {
        return false;
    }
    for (uint32_t i = 0; program[i] != '\0'; i++) {
        if (program[i] == '\\') {
            cut = i + 1;
        }
    }
    for (uint32_t i = 0; i < cut; i++) {
        setup.folder[i] = program[i];
    }
    setup.folder[cut] = '\0';

    return cut != 0;
}

/* A whole small file into @p out; false, with nothing said, when it is not there. */
static bool read_text(const char *path, char *out, uint32_t size, uint32_t *length, bool *too_long)
{
    uint32_t handle;
    uint32_t done = 0;
    uint32_t more = 0;
    char extra;

    *too_long = false;
    if (!dos16_open(path, &handle)) {
        return false;
    }
    bool read = dos16_read(handle, out, size, &done) && dos16_read(handle, &extra, 1, &more);

    dos16_close(handle);
    *too_long = more != 0;
    *length = done;

    return read && !*too_long;
}

static bool write_text(const char *path, const char *text, uint32_t length)
{
    uint32_t handle;

    if (!dos16_create(path, &handle)) {
        return false;
    }
    bool written = dos16_write_file(handle, text, length);

    dos16_close(handle);

    return written;
}

static bool read_setup_ini(void)
{
    bool too_long;

    if (!join(setup.source, setup.folder, "SETUP.INI") ||
        !read_text(setup.source, setup.ini, INI_SIZE, &setup.ini_length, &too_long)) {
        return fail(too_long ? "read all of " : "read ", setup.source);
    }
    if (!setup_ini_get(setup.ini, setup.ini_length, "Setup", "FirstStart", setup.first_start,
                       PATH_SIZE)) {
        return fail("find [Setup] FirstStart= in ", setup.source);
    }

    return true;
}

/* The next file SETUP.INI lists, its place on the CD and on C:; false past the last. */
static bool next_entry(uint32_t *cursor, bool *bad)
{
    setup_ini_result_t result =
        setup_ini_line(setup.ini, setup.ini_length, "Files", cursor, setup.entry, PATH_SIZE);

    *bad = result == SetupIniTooLong ||
           (result == SetupIniOk &&
            (!setup_paths_entry(setup.entry) || !join(setup.source, setup.folder, "F95\\") ||
             !join(setup.source, setup.source, setup.entry) ||
             !join(setup.target, "C:\\", setup.entry)));

    return result == SetupIniOk && !*bad;
}

/* Every file there, and how much room they take. */
static bool size_files(void)
{
    static Dos16Find found;
    uint32_t cursor = 0;
    bool bad;

    while (next_entry(&cursor, &bad)) {
        if (!dos16_find_first(setup.source, ANY_FILE, &found)) {
            return fail("find ", setup.source);
        }
        setup.files++;
        setup.bytes += dos16_find_size(&found);
    }
    if (bad) {
        return fail("use the line of SETUP.INI's [Files] that says ", setup.entry);
    }
    if (setup.files == 0) {
        return fail("find a file to copy in [Files] of SETUP.INI", "");
    }

    return true;
}

static bool room_on_c(void)
{
    uint32_t free_bytes;
    Dos16Text text;

    if (!dos16_free_space(DRIVE_C, &free_bytes)) {
        return fail("find drive C:, which Setup installs Forever95 on", "");
    }
    if (free_bytes >= setup.bytes + ROOM_SPARE) {
        return true;
    }
    screen_end();
    dos16_text_start(&text);
    dos16_text_add(&text, "SETUP: cannot install: Forever95 needs ");
    dos16_text_decimal(&text, (setup.bytes + ROOM_SPARE + 1023U) / 1024U);
    dos16_text_add(&text, " KB free on drive C:");
    dos16_say(text.text);

    return false;
}

/* ENTER installs, F3 quits. */
static bool welcome(void)
{
    uint32_t row;

    screen_start("ENTER=Continue  F3=Exit");
    row = screen_text(4, "Welcome to Setup.\n\nSetup installs Forever95 on this computer, in "
                         "C:\\WINDOWS, and makes it start whenever the computer starts.");
    if (setup.windows) {
        row = screen_text(row + 1,
                          "This computer has Windows in C:\\WINDOWS. Forever95 takes over its "
                          "start, and keeps its programs. Windows' own files that Forever95 "
                          "replaces are kept in C:\\F95OLD.");
    }
    screen_text(row + 1, "To install Forever95, press ENTER.\n\nTo quit Setup without "
                         "installing Forever95, press F3.");
    dos16_serial_line(setup.windows ? "SETUP: Windows is in C:\\WINDOWS"
                                    : "SETUP: no Windows in C:\\WINDOWS");
    /* Dropped before the line says Setup waits: a key that answers the line is kept. */
    dos16_keys_drop();
    dos16_serial_line("SETUP: press ENTER to install Forever95");
    for (;;) {
        uint32_t key = dos16_key();

        if (key == DOS16_KEY_ENTER) {
            return true;
        }
        if ((key & 0xFF00U) == DOS16_KEY_F3) {
            return false;
        }
    }
}

/* Each folder a path needs, made where it is not there yet. */
static bool make_folders(const char *path)
{
    uint32_t attributes;

    for (uint32_t depth = 0; setup_paths_folder(path, depth, setup.folder_path, PATH_SIZE);
         depth++) {
        if (exists(setup.folder_path, &attributes)) {
            if ((attributes & DOS16_FOLDER) == 0) {
                return fail("make the folder ", setup.folder_path);
            }
        } else if (!dos16_mkdir(setup.folder_path)) {
            return fail("make the folder ", setup.folder_path);
        }
    }

    return true;
}

/* The bytes of one file into another, the first one's time kept. */
static bool copy_bytes(const char *from, const char *to)
{
    static Dos16Find found;
    uint32_t in;
    uint32_t out;
    bool copied = true;

    if (!dos16_find_first(from, ANY_FILE, &found) || !dos16_open(from, &in)) {
        return fail("read ", from);
    }
    if (!dos16_create(to, &out)) {
        dos16_close(in);
        return fail("write ", to);
    }
    for (;;) {
        uint32_t done = 0;

        if (!dos16_read(in, setup.copy, COPY_SIZE, &done)) {
            copied = fail("read ", from);
            break;
        }
        if (done == 0) {
            break;
        }
        if (!dos16_write_file(out, setup.copy, done)) {
            copied = fail("write all of ", to);
            break;
        }
    }
    (void) dos16_set_time(out, dos16_find_time(&found), dos16_find_date(&found));
    dos16_close(out);
    dos16_close(in);

    return copied;
}

/*
 * A file put in place of one the machine had: the machine's own moved to
 * C:\F95OLD first, unless an earlier Setup kept one there, which stays.
 */
static bool replace_file(const char *from, const char *to)
{
    uint32_t attributes;
    uint32_t aside_attributes;
    bool there = exists(to, &attributes);

    if (there && (attributes & DOS16_FOLDER) != 0) {
        return fail("write over the folder ", to);
    }
    if (there) {
        if (!setup_paths_aside(to, setup.aside, PATH_SIZE)) {
            return fail("keep a copy of ", to);
        }
        bool kept = exists(setup.aside, &aside_attributes);

        if ((attributes & DOS16_READ_ONLY) != 0) {
            (void) dos16_set_attributes(to, attributes & ~DOS16_READ_ONLY);
        }
        if (setup_paths_copy(true, kept) == SetupCopyAside) {
            if (!make_folders(setup.aside) || !dos16_rename(to, setup.aside)) {
                return fail("move aside ", to);
            }
            (void) dos16_set_attributes(setup.aside, attributes & ANY_FILE);
        }
    }

    return copy_bytes(from, to);
}

/* A file Setup changes in place keeps its first copy in C:\F95OLD. */
static bool keep_copy(const char *path)
{
    uint32_t attributes;

    if (!exists(path, 0)) {
        return true;
    }
    if (!setup_paths_aside(path, setup.aside, PATH_SIZE)) {
        return fail("keep a copy of ", path);
    }
    if (exists(setup.aside, &attributes)) {
        return true;
    }

    return make_folders(setup.aside) && copy_bytes(path, setup.aside);
}

static bool copy_files(void)
{
    uint32_t cursor = 0;
    uint32_t copied = 0;
    bool bad;
    Dos16Text line;

    screen_start("Please wait");
    screen_text(4, "Setup is copying Forever95's files to drive C:.");
    say_number("SETUP: copying ", setup.files, " files to C:");
    while (next_entry(&cursor, &bad)) {
        dos16_text_start(&line);
        dos16_text_decimal(&line, ++copied);
        dos16_text_add(&line, " of ");
        dos16_text_decimal(&line, setup.files);
        dos16_text_add(&line, ": ");
        dos16_text_add(&line, setup.target);
        screen_line(6, line.text);
        if (!make_folders(setup.target) || !replace_file(setup.source, setup.target)) {
            return false;
        }
    }
    say_number("SETUP: copied ", copied, " files");

    /* With a second hard disk, the installed system mounts it as D: (ADR-458). */
    if (dos16_hard_disks() >= 2) {
        if (!copy_bytes(START_LIST_TWO_DISKS, START_LIST)) {
            return false;
        }
        dos16_serial_line("SETUP: the second hard disk will be D:");
    }

    return true;
}

/* Every cabinet of a Windows 95 CD's WIN95 folder into C:\WIN95, the source Forever95's Setup
 * reads. */
static bool copy_cabinets(char letter)
{
    static Dos16Find found;
    static char folder[] = "?:\\WIN95\\";
    uint32_t count = 0;

    folder[0] = letter;
    if (!join(setup.value, folder, "*.CAB")) {
        return false;
    }
    screen_start("Please wait");
    screen_text(4, "Setup is copying the Windows 95 CD's cabinets to C:\\WIN95.");
    say_path("SETUP: copying Windows 95's cabinets from ", folder, "");
    if (!join(setup.target, WIN95_FOLDER, "X") || !make_folders(setup.target)) {
        return false;
    }
    for (bool more = dos16_find_first(setup.value, ANY_FILE, &found); more;
         more = dos16_find_next(&found)) {
        if (!join(setup.source, folder, dos16_find_name(&found)) ||
            !join(setup.target, WIN95_FOLDER, dos16_find_name(&found))) {
            return fail("copy ", dos16_find_name(&found));
        }
        screen_line(6, setup.target);
        if (!copy_bytes(setup.source, setup.target)) {
            return false;
        }
        count++;
    }
    say_number("SETUP: copied ", count, " cabinets to C:\\WIN95");

    return true;
}

/*
 * A Windows 95 CD is any CD with cabinets in its WIN95 folder. With none in
 * its drives, Setup asks for one: the Setup CD can come out, since every
 * file of its own is on C: by now.
 */
static bool windows_cd(void)
{
    static Dos16Find found;
    static char pattern[] = "?:\\WIN95\\*.CAB";
    uint32_t count;
    uint32_t first;

    if (!dos16_cd_drives(&count, &first)) {
        dos16_serial_line("SETUP: no CD-ROM drive for a Windows 95 CD");
        return true;
    }
    for (;;) {
        for (uint32_t drive = first; drive < first + count; drive++) {
            pattern[0] = (char) ('A' + drive);
            if (dos16_find_first(pattern, ANY_FILE, &found)) {
                return copy_cabinets(pattern[0]);
            }
        }
        screen_start("ENTER=Continue  ESC=Skip");
        screen_text(4, "If you have a Windows 95 CD, Setup can copy its cabinets to "
                       "C:\\WIN95. Forever95's Setup then takes Windows 95's programs from "
                       "them.\n\nTo copy them, put the Windows 95 CD in a CD-ROM drive and press "
                       "ENTER.\n\nTo go on without them, press ESC.");
        dos16_keys_drop();
        dos16_serial_line("SETUP: put in a Windows 95 CD, or press ESC");

        uint32_t key;

        do {
            key = dos16_key();
        } while (key != DOS16_KEY_ENTER && key != DOS16_KEY_ESCAPE);
        if (key == DOS16_KEY_ESCAPE) {
            dos16_serial_line("SETUP: no Windows 95 CD");
            return true;
        }
    }
}

/* A text file Setup changes, read whole; an absent one is empty. */
static bool read_for_edit(const char *path, uint32_t *length)
{
    bool too_long;

    *length = 0;
    if (!read_text(path, setup.edit_in, EDIT_SIZE, length, &too_long) && too_long) {
        return fail("read all of ", path);
    }

    return true;
}

static bool write_edited(const char *path, uint32_t length)
{
    uint32_t attributes = 0;
    bool there = exists(path, &attributes);

    if (there && (attributes & ANY_FILE) != 0) {
        (void) dos16_set_attributes(path, 0);
    }
    bool written = write_text(path, setup.edit_out, length);

    if (there && (attributes & ANY_FILE) != 0) {
        (void) dos16_set_attributes(path, attributes & ANY_FILE);
    }

    return written || fail("write ", path);
}

/*
 * MS-DOS 7 runs WIN.COM from its Windows folder: F95 takes its place, BootGUI=1
 * has it run, and [Paths] names C:\WINDOWS where MSDOS.SYS named no folder.
 */
static bool start_through_win_com(const char *msdos, uint32_t length)
{
    uint32_t edited;
    bool changed;

    if (setup_ini_get(msdos, length, "Paths", "WinDir", setup.value, PATH_SIZE) &&
        !setup_text_same(setup.value, WINDOWS_FOLDER)) {
        return fail("install Forever95 where this MS-DOS starts Windows from: ", setup.value);
    }
    if (!replace_file(F95_PATH, WIN_COM)) {
        return false;
    }
    if (setup_start_win_com_settings(setup.edit_in, length, setup.edit_out, EDIT_SIZE, &edited,
                                     &changed) != SetupIniOk) {
        return fail("change ", MSDOS_SYS);
    }
    if (changed && (!keep_copy(MSDOS_SYS) || !write_edited(MSDOS_SYS, edited))) {
        return false;
    }
    dos16_serial_line("SETUP: F95 starts this machine through C:\\WINDOWS\\WIN.COM");

    return true;
}

/* Any other DOS: F95 at the end of the batch file its shell runs at the start. */
static bool start_through_batch(void)
{
    uint32_t length;
    uint32_t edited;

    if (!read_for_edit(exists(FDCONFIG_SYS, 0) ? FDCONFIG_SYS : CONFIG_SYS, &length)) {
        return false;
    }
    if (!setup_start_batch(setup.edit_in, length, setup.batch, PATH_SIZE)) {
        return fail("find the batch file CONFIG.SYS's shell runs", "");
    }
    if (!read_for_edit(setup.batch, &length)) {
        return false;
    }
    if (!setup_start_runs_f95(setup.edit_in, length)) {
        if (!keep_copy(setup.batch)) {
            return false;
        }
        if (setup_start_add(setup.edit_in, length, F95_PATH, setup.edit_out, EDIT_SIZE, &edited) !=
            SetupIniOk) {
            return fail("change ", setup.batch);
        }
        if (!write_edited(setup.batch, edited)) {
            return false;
        }
    }
    say_path("SETUP: F95 starts this machine from ", setup.batch, "");

    return true;
}

static bool make_start(void)
{
    SetupStartFacts facts;
    uint32_t length;

    if (!read_for_edit(MSDOS_SYS, &length)) {
        return false;
    }
    facts.major = dos16_version() & 0xFFU;
    facts.oem = dos16_oem();
    facts.msdos_sys_text = setup_start_settings_text(setup.edit_in, length);
    if (setup_start_kind(&facts) == SetupStartWinCom) {
        return start_through_win_com(setup.edit_in, length);
    }

    return start_through_batch();
}

/* SYSTEM.INI's [boot] shell= is what INIT starts: at the first start, what SETUP.INI names. */
static bool make_first_start(void)
{
    uint32_t length;
    uint32_t edited;

    if (!read_for_edit(SYSTEM_INI, &length) || !keep_copy(SYSTEM_INI)) {
        return false;
    }
    if (setup_ini_set(setup.edit_in, length, "boot", "shell", setup.first_start, setup.edit_out,
                      EDIT_SIZE, &edited) != SetupIniOk) {
        return fail("change ", SYSTEM_INI);
    }
    if (!write_edited(SYSTEM_INI, edited)) {
        return false;
    }
    say_path("SETUP: the first start runs ", setup.first_start, "");

    return true;
}

/* F95, as DOS's prompt would start it; it returns only when it could not start Forever95. */
static void start_f95(void)
{
    static const char tail[2] = {0, '\r'};
    static uint8_t parameters[14];
    uint32_t segment = dos16_segment();

    dos16_commit_caches();
    dos16_flush();
    screen_end();
    dos16_screen_line("Setup is starting Forever95, which goes on with Setup.");
    dos16_serial_line("SETUP: starting F95");
    parameters[0] = 0;
    parameters[1] = 0;
    parameters[2] = (uint8_t) (uintptr_t) tail;
    parameters[3] = (uint8_t) ((uintptr_t) tail >> 8);
    parameters[4] = (uint8_t) segment;
    parameters[5] = (uint8_t) (segment >> 8);
    parameters[6] = (uint8_t) DOS16_PSP_FIRST_FCB;
    parameters[7] = 0;
    parameters[8] = (uint8_t) segment;
    parameters[9] = (uint8_t) (segment >> 8);
    parameters[10] = (uint8_t) DOS16_PSP_SECOND_FCB;
    parameters[11] = 0;
    parameters[12] = (uint8_t) segment;
    parameters[13] = (uint8_t) (segment >> 8);
    if (!dos16_resize(DOS16_SEGMENT_PARAGRAPHS) ||
        (dos16_exec(F95_PATH, parameters) & 0x80000000U) != 0) {
        dos16_say("SETUP: cannot start C:\\WINDOWS\\F95.COM");
    }
}

int dos16_main(void)
{
    /*
     * In virtual 8086 mode the ports belong to whatever runs DOS: these go
     * through DOS alone. Under a memory manager that offers VCPI, F95 starts
     * Forever95 through it, so Setup goes on.
     */
    if (dos16_virtual_8086()) {
        if (dos16_windows_runs()) {
            dos16_screen_line("Setup cannot run inside Windows. Restart the computer in MS-DOS "
                              "mode, then run Setup again.");
            return 1;
        }
        if (!dos16_vcpi()) {
            dos16_screen_line("Setup cannot run while a memory manager runs DOS in virtual 8086 "
                              "mode and offers no VCPI, which Forever95 needs to start. Restart "
                              "the computer without it, then run Setup again.");
            return 1;
        }
    }
    if ((dos16_version() & 0xFFU) < DOS_VERSION_LOWEST) {
        dos16_say("SETUP: Setup needs DOS 3 or later");
        return 1;
    }
    if (dos16_psp_word(DOS16_PSP_TOP_OF_MEMORY) < dos16_segment() + DOS16_SEGMENT_PARAGRAPHS) {
        dos16_say("SETUP: Setup needs 64 KB of conventional memory free");
        return 1;
    }
    dos16_serial_line("SETUP: Forever95 Setup");
    if (!find_folder()) {
        dos16_say("SETUP: cannot find the folder SETUP.EXE was started from");
        return 1;
    }
    if (!read_setup_ini() || !size_files() || !room_on_c()) {
        return 1;
    }
    setup.windows = exists(WIN_COM, 0) && exists(WINDOWS_USER, 0);
    if (!welcome()) {
        screen_end();
        dos16_say("SETUP: Forever95 was not installed");
        return 1;
    }
    if (!copy_files() || !windows_cd() || !make_start() || !make_first_start()) {
        return 1;
    }
    start_f95();

    return 1;
}
