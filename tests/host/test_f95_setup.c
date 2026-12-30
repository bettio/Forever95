/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>
#include <stdint.h>

#include "setup_ini.h"
#include "setup_paths.h"
#include "setup_start.h"
#include "setup_text.h"

/* A taken-over Windows 95's SYSTEM.INI, cut short: its shell is changed and nothing else. */
static const char system_ini[] = "[boot]\r\n"
                                 "oemfonts.fon=vgaoem.fon\r\n"
                                 "shell = Explorer.exe \r\n"
                                 "fonts.fon=vgasys.fon\r\n"
                                 "\r\n"
                                 "[386Enh]\r\n"
                                 "shell=never this one\r\n";

/* MS-DOS 7's MSDOS.SYS as Windows 95 writes it, BootGUI missing, a comment last in [Options]. */
static const char msdos_sys[] = "[Paths]\r\n"
                                "WinDir=C:\\WINDOWS\r\n"
                                "WinBootDir=C:\\WINDOWS\r\n"
                                "HostWinBootDrv=C\r\n"
                                "\r\n"
                                "[Options]\r\n"
                                "BootMulti=1\r\n"
                                ";The following lines are required for compatibility.\r\n"
                                "\r\n";

static char out[1024];

static setup_ini_result_t set(const char *text, const char *section, const char *key,
                              const char *value, uint32_t *length)
{
    return setup_ini_set(text, (uint32_t) strlen(text), section, key, value, out, sizeof(out),
                         length);
}

/* The text set produced, made a string. */
static const char *made(uint32_t length)
{
    out[length < sizeof(out) ? length : sizeof(out) - 1] = '\0';

    return out;
}

static void check_text_same(void)
{
    host_expect("text.same_case", setup_text_same("C:\\Windows", "c:\\WINDOWS"));
    host_expect("text.same_prefix", !setup_text_same("C:\\WINDOWS", "C:\\WINDOWS\\X"));
    host_expect("text.same_longer", !setup_text_same("C:\\WINDOWSX", "C:\\WINDOWS"));
}

static void check_ini_get(void)
{
    char value[32];

    host_expect("ini.get_shell", setup_ini_get(system_ini, sizeof(system_ini) - 1, "BOOT", "Shell",
                                               value, sizeof(value)));
    host_expect_string("ini.get_trimmed", value, "Explorer.exe");
    host_expect("ini.get_other_section", setup_ini_get(system_ini, sizeof(system_ini) - 1, "386enh",
                                                       "shell", value, sizeof(value)));
    host_expect_string("ini.get_its_own", value, "never this one");
    host_expect("ini.get_missing_key", !setup_ini_get(system_ini, sizeof(system_ini) - 1, "boot",
                                                      "drivers", value, sizeof(value)));
    host_expect("ini.get_missing_section", !setup_ini_get(system_ini, sizeof(system_ini) - 1,
                                                          "setup", "shell", value, sizeof(value)));
    host_expect("ini.get_too_long",
                !setup_ini_get(system_ini, sizeof(system_ini) - 1, "boot", "shell", value, 5));
}

static void check_ini_set(void)
{
    uint32_t length = 0;

    host_expect("ini.set_shell",
                set(system_ini, "boot", "shell", "F95SETUP.EXE", &length) == SetupIniOk);
    host_expect_string("ini.set_shell_text", made(length),
                       "[boot]\r\noemfonts.fon=vgaoem.fon\r\nshell = F95SETUP.EXE \r\n"
                       "fonts.fon=vgasys.fon\r\n\r\n[386Enh]\r\nshell=never this one\r\n");
    host_expect("ini.set_boot_gui",
                set(msdos_sys, "Options", "BootGUI", "1", &length) == SetupIniOk);
    host_expect_string("ini.set_added_after_comment", made(length),
                       "[Paths]\r\nWinDir=C:\\WINDOWS\r\nWinBootDir=C:\\WINDOWS\r\n"
                       "HostWinBootDrv=C\r\n\r\n[Options]\r\nBootMulti=1\r\n"
                       ";The following lines are required for compatibility.\r\nBootGUI=1\r\n"
                       "\r\n");
    host_expect("ini.set_new_section",
                set("[boot]\nshell=x\n", "Setup", "Done", "1", &length) == SetupIniOk);
    host_expect_string("ini.set_new_section_lf", made(length),
                       "[boot]\nshell=x\n[Setup]\nDone=1\n");
    set("[boot]\r\nshell=x", "boot", "drivers", "mmsystem.dll", &length);
    host_expect_string("ini.set_unended_last_line", made(length),
                       "[boot]\r\nshell=x\r\ndrivers=mmsystem.dll\r\n");
    set("", "boot", "shell", "F95SETUP.EXE", &length);
    host_expect_string("ini.set_empty", made(length), "[boot]\r\nshell=F95SETUP.EXE\r\n");
    set("[boot]\r\n", "boot", "shell", "S", &length);
    host_expect_string("ini.set_bare_section", made(length), "[boot]\r\nshell=S\r\n");
    host_expect("ini.set_too_long",
                setup_ini_set(system_ini, sizeof(system_ini) - 1, "boot", "shell", "F95SETUP.EXE",
                              out, 40, &length) == SetupIniTooLong);
}

/* What goes behind @p text so that it has the section [Forever95] of a longer text. */
static const char *to_add(const char *text)
{
    static const char ours[] = "[boot]\r\nshell=SHELL.EXE\r\n\r\n"
                               "[Forever95]\r\n; Words.\r\n\r\nPopfRestoresInterrupts=1\r\n"
                               "[last]\r\nPopfRestoresInterrupts=2\r\n";
    uint32_t length = sizeof(out);

    host_expect("ini.to_add",
                setup_ini_to_add(text, (uint32_t) strlen(text), "Forever95", ours, sizeof(ours) - 1,
                                 out, sizeof(out), &length) == SetupIniOk);

    return made(length);
}

static void check_ini_to_add(void)
{
    uint32_t length = 0;

    host_expect_string("ini.to_add_section", to_add(system_ini),
                       "\r\n[Forever95]\r\n; Words.\r\n\r\nPopfRestoresInterrupts=1\r\n");
    host_expect_string("ini.to_add_unended_last_line", to_add("[boot]\r\nshell=x"),
                       "\r\n\r\n[Forever95]\r\n; Words.\r\n\r\nPopfRestoresInterrupts=1\r\n");
    host_expect_string("ini.to_add_lf", to_add("[boot]\nshell=x"),
                       "\n\n[Forever95]\r\n; Words.\r\n\r\nPopfRestoresInterrupts=1\r\n");
    host_expect_string("ini.to_add_to_nothing", to_add(""),
                       "[Forever95]\r\n; Words.\r\n\r\nPopfRestoresInterrupts=1\r\n");
    host_expect_string("ini.to_add_there_already",
                       to_add("[ forever95 ]\r\nPopfRestoresInterrupts=0\r\n[boot]\r\n"), "");
    host_expect_string("ini.to_add_there_and_empty", to_add("[boot]\r\n[FOREVER95]"), "");
    host_expect("ini.to_add_too_long",
                setup_ini_to_add("", 0, "boot", system_ini, sizeof(system_ini) - 1, out, 40,
                                 &length) == SetupIniTooLong);
}

static void check_ini_lines(void)
{
    static const char setup_ini[] = "[Setup]\r\n"
                                    "FirstStart=F95SETUP.EXE\r\n"
                                    "[Files]\r\n"
                                    "WINDOWS\\F95.COM\r\n"
                                    "; a comment\r\n"
                                    "\r\n"
                                    "  WINDOWS\\SYSTEM\\F95\\KERNEL.ELF  \r\n"
                                    "[Other]\r\n"
                                    "NOT.ME\r\n";
    char line[40];
    uint32_t cursor = 0;

    host_expect("ini.line_first", setup_ini_line(setup_ini, sizeof(setup_ini) - 1, "files", &cursor,
                                                 line, sizeof(line)) == SetupIniOk);
    host_expect_string("ini.line_first_text", line, "WINDOWS\\F95.COM");
    host_expect("ini.line_second", setup_ini_line(setup_ini, sizeof(setup_ini) - 1, "files",
                                                  &cursor, line, sizeof(line)) == SetupIniOk);
    host_expect_string("ini.line_second_trimmed", line, "WINDOWS\\SYSTEM\\F95\\KERNEL.ELF");
    host_expect("ini.line_end", setup_ini_line(setup_ini, sizeof(setup_ini) - 1, "files", &cursor,
                                               line, sizeof(line)) == SetupIniEnd);
    cursor = 0;
    host_expect("ini.line_no_section", setup_ini_line(setup_ini, sizeof(setup_ini) - 1, "gone",
                                                      &cursor, line, sizeof(line)) == SetupIniEnd);
    cursor = 0;
    host_expect("ini.line_too_long", setup_ini_line(setup_ini, sizeof(setup_ini) - 1, "files",
                                                    &cursor, line, 10) == SetupIniTooLong);

    host_expect("ini.has_line", setup_ini_has_line(setup_ini, sizeof(setup_ini) - 1, "Files",
                                                   "windows\\system\\f95\\kernel.elf"));
    host_expect("ini.has_line_whole",
                !setup_ini_has_line(setup_ini, sizeof(setup_ini) - 1, "Files", "WINDOWS\\F95"));
    host_expect("ini.has_line_other_section",
                !setup_ini_has_line(setup_ini, sizeof(setup_ini) - 1, "Files", "NOT.ME"));
    host_expect("ini.has_line_no_section",
                !setup_ini_has_line(setup_ini, sizeof(setup_ini) - 1, "gone", "WINDOWS\\F95.COM"));
    host_expect("ini.has_line_before_any_section",
                !setup_ini_has_line("A.TXT\r\n[Files]\r\n", 16, "gone", "A.TXT"));
}

static void check_start_kind(void)
{
    SetupStartFacts msdos = {7, 0xFF, true};
    SetupStartFacts freedos = {7, SETUP_START_OEM_FREEDOS, true};
    SetupStartFacts msdos6 = {6, 0xFF, false};
    SetupStartFacts binary_msdos_sys = {7, 0xFF, false};

    host_expect("start.kind_msdos7", setup_start_kind(&msdos) == SetupStartWinCom);
    host_expect("start.kind_freedos", setup_start_kind(&freedos) == SetupStartBatch);
    host_expect("start.kind_msdos6", setup_start_kind(&msdos6) == SetupStartBatch);
    host_expect("start.kind_no_text", setup_start_kind(&binary_msdos_sys) == SetupStartBatch);
}

static const char *batch_of(const char *config)
{
    static char path[64];

    if (!setup_start_batch(config, (uint32_t) strlen(config), path, sizeof(path))) {
        return "(too long)";
    }

    return path;
}

static void check_settings_text(void)
{
    static const char binary[] = "IO\0\x01\x02SYS";

    host_expect("start.settings_msdos7",
                setup_start_settings_text(msdos_sys, sizeof(msdos_sys) - 1));
    host_expect("start.settings_options_only",
                setup_start_settings_text("[Options]\r\nBootGUI=1\r\n", 22));
    host_expect("start.settings_binary", !setup_start_settings_text(binary, sizeof(binary) - 1));
    host_expect("start.settings_other_text",
                !setup_start_settings_text("[boot]\r\nshell=x\r\n", 17));
    host_expect("start.settings_empty", !setup_start_settings_text("", 0));
    /* Windows 95's own SYS, measured: MSDOS.SYS holds ";SYS" alone (ADR-463). */
    host_expect("start.settings_sys", !setup_start_settings_text(";SYS\r\n", 6));
}

static void check_start_batch(void)
{
    host_expect_string("start.batch_default", batch_of("FILES=20\r\n"), "C:\\AUTOEXEC.BAT");
    host_expect_string("start.batch_no_config", batch_of(""), "C:\\AUTOEXEC.BAT");
    host_expect_string("start.batch_msdos_p", batch_of("SHELL=C:\\COMMAND.COM C:\\ /E:1024 /P\r\n"),
                       "C:\\AUTOEXEC.BAT");
    host_expect_string("start.batch_freecom",
                       batch_of("SHELL=C:\\COMMAND.COM C:\\ /E:1024 /P=C:\\AUTOEXEC.BAT\r\n"),
                       "C:\\AUTOEXEC.BAT");
    host_expect_string("start.batch_fdauto",
                       batch_of("12?SHELLHIGH = C:\\FDOS\\BIN\\COMMAND.COM C:\\FDOS\\BIN "
                                "/E:1024 /p=C:\\FDAUTO.BAT\r\n"),
                       "C:\\FDAUTO.BAT");
    host_expect_string("start.batch_last_wins",
                       batch_of("SHELL=A.COM /P=C:\\ONE.BAT\r\n!SHELL=B.COM /P=C:\\TWO.BAT\r\n"),
                       "C:\\TWO.BAT");
    host_expect_string("start.batch_root", batch_of("SHELL=C:\\COMMAND.COM /P=\\START.BAT"),
                       "C:\\START.BAT");
    host_expect_string("start.batch_bare", batch_of("SHELL=C:\\COMMAND.COM /P=START.BAT"),
                       "C:\\START.BAT");
    host_expect_string("start.batch_not_a_word", batch_of("SHELL=C:\\X/P=C:\\NO.BAT\r\n"),
                       "C:\\AUTOEXEC.BAT");
}

static bool runs_f95(const char *batch)
{
    return setup_start_runs_f95(batch, (uint32_t) strlen(batch));
}

static void check_start_add(void)
{
    uint32_t length = 0;

    host_expect("start.runs_path", runs_f95("@ECHO OFF\r\nC:\\WINDOWS\\F95.COM\r\n"));
    host_expect("start.runs_bare", runs_f95("  @f95 /x\r\n"));
    host_expect("start.runs_not_rem", !runs_f95("REM C:\\WINDOWS\\F95.COM\r\n"));
    host_expect("start.runs_not_label", !runs_f95(":F95\r\n"));
    host_expect("start.runs_not_other", !runs_f95("C:\\WINDOWS\\F95X.COM\r\nWIN\r\n"));

    static const char unended[] = "@ECHO OFF\r\nPATH C:\\";

    setup_start_add(unended, sizeof(unended) - 1, "C:\\WINDOWS\\F95.COM", out, sizeof(out),
                    &length);
    host_expect_string("start.add_unended", made(length),
                       "@ECHO OFF\r\nPATH C:\\\r\nC:\\WINDOWS\\F95.COM\r\n");
    setup_start_add("ECHO\n\x1A", 6, "F95", out, sizeof(out), &length);
    host_expect_string("start.add_before_end_of_file", made(length), "ECHO\nF95\n");
    setup_start_add("", 0, "C:\\WINDOWS\\F95.COM", out, sizeof(out), &length);
    host_expect_string("start.add_empty", made(length), "C:\\WINDOWS\\F95.COM\r\n");
    host_expect("start.add_too_long", setup_start_add("ECHO\r\n", 6, "C:\\WINDOWS\\F95.COM", out,
                                                      10, &length) == SetupIniTooLong);
}

static const char *win_com_settings(const char *msdos, bool *changed)
{
    static char text[1024];
    static char made[1024];
    uint32_t length = (uint32_t) strlen(msdos);
    uint32_t made_length = 0;

    memcpy(text, msdos, length);
    if (setup_start_win_com_settings(text, length, made, sizeof(made) - 1, &made_length, changed) !=
        SetupIniOk) {
        return "(failed)";
    }
    made[made_length] = '\0';

    return made;
}

static void check_win_com_settings(void)
{
    bool changed = false;
    const char *made = win_com_settings("[Options]\r\nBootGUI=0\r\n", &changed);

    host_expect("start.win_com_options_only",
                changed && strstr(made, "BootGUI=1\r\n") != NULL &&
                    strstr(made, "BootGUI=0") == NULL && strstr(made, "[Paths]") != NULL &&
                    strstr(made, "WinDir=C:\\WINDOWS\r\n") != NULL &&
                    strstr(made, "WinBootDir=C:\\WINDOWS\r\n") != NULL);
    made = win_com_settings(msdos_sys, &changed);
    host_expect(
        "start.win_com_windows_kept",
        changed && strstr(made, "BootGUI=1\r\n") != NULL &&
            strstr(made, "WinDir=C:\\WINDOWS\r\nWinBootDir=C:\\WINDOWS\r\nHostWinBootDrv=C") !=
                NULL);
    made = win_com_settings("[Paths]\r\nWinDir=C:\\WIN95\r\n[Options]\r\nBootGUI=1\r\n", &changed);
    host_expect("start.win_com_folder_kept",
                changed && strstr(made, "WinDir=C:\\WIN95\r\n") != NULL &&
                    strstr(made, "WinBootDir=C:\\WINDOWS\r\n") != NULL);
    (void) win_com_settings("[Paths]\r\nWinDir=C:\\WINDOWS\r\nWinBootDir=C:\\WINDOWS\r\n"
                            "[Options]\r\nBootGUI=1\r\n",
                            &changed);
    host_expect("start.win_com_nothing_to_do", !changed);
}

static void check_paths(void)
{
    char path[32];

    host_expect("paths.aside",
                setup_paths_aside("C:\\WINDOWS\\SYSTEM\\OLE32.DLL", out, sizeof(out)));
    host_expect_string("paths.aside_text", out, "C:\\F95OLD\\WINDOWS\\SYSTEM\\OLE32.DLL");
    host_expect("paths.aside_lower", setup_paths_aside("c:\\win.com", out, sizeof(out)));
    host_expect_string("paths.aside_lower_text", out, "C:\\F95OLD\\win.com");
    host_expect("paths.aside_other_drive", !setup_paths_aside("D:\\X", out, sizeof(out)));
    host_expect("paths.aside_too_long", !setup_paths_aside("C:\\WINDOWS\\WIN.COM", out, 12));

    host_expect("paths.folder0",
                setup_paths_folder("C:\\WINDOWS\\SYSTEM\\F95\\KERNEL.ELF", 0, path, sizeof(path)));
    host_expect_string("paths.folder0_text", path, "C:\\WINDOWS");
    host_expect("paths.folder2",
                setup_paths_folder("C:\\WINDOWS\\SYSTEM\\F95\\KERNEL.ELF", 2, path, sizeof(path)));
    host_expect_string("paths.folder2_text", path, "C:\\WINDOWS\\SYSTEM\\F95");
    host_expect("paths.folder_past",
                !setup_paths_folder("C:\\WINDOWS\\SYSTEM\\F95\\KERNEL.ELF", 3, path, sizeof(path)));
    host_expect("paths.folder_root_file",
                !setup_paths_folder("C:\\README.TXT", 0, path, sizeof(path)));

    host_expect("paths.entry", setup_paths_entry("WINDOWS\\SYSTEM\\F95\\KERNEL.ELF"));
    host_expect("paths.entry_bare", setup_paths_entry("SETUP.INI"));
    host_expect("paths.entry_no_extension", setup_paths_entry("WINDOWS\\COMMAND\\README"));
    host_expect("paths.entry_drive", !setup_paths_entry("C:\\WINDOWS\\F95.COM"));
    host_expect("paths.entry_root", !setup_paths_entry("\\WINDOWS\\F95.COM"));
    host_expect("paths.entry_up", !setup_paths_entry("WINDOWS\\..\\F95.COM"));
    host_expect("paths.entry_long", !setup_paths_entry("WINDOWS\\F95SETUPX.EXE"));
    host_expect("paths.entry_long_extension", !setup_paths_entry("WINDOWS\\F95.COMM"));
    host_expect("paths.entry_empty_folder", !setup_paths_entry("WINDOWS\\\\F95.COM"));
    host_expect("paths.entry_trailing", !setup_paths_entry("WINDOWS\\"));
    host_expect("paths.entry_space", !setup_paths_entry("PROGRAM FILES\\X.EXE"));
    host_expect("paths.entry_dot_end", !setup_paths_entry("WINDOWS\\F95."));

    host_expect("paths.copy_new", setup_paths_copy(false, false) == SetupCopyNew);
    host_expect("paths.copy_new_aside_kept", setup_paths_copy(false, true) == SetupCopyNew);
    host_expect("paths.copy_aside", setup_paths_copy(true, false) == SetupCopyAside);
    host_expect("paths.copy_over", setup_paths_copy(true, true) == SetupCopyOver);
}

/* What setup_text_bar writes: @p filled cells done of @p width, then @p percent. */
static void expected_bar(char *out, uint32_t width, uint32_t filled, const char *percent)
{
    uint32_t at = 0;

    for (uint32_t i = 0; i < width; i++) {
        out[at++] = i < filled ? SETUP_TEXT_BAR_DONE : SETUP_TEXT_BAR_TO_GO;
    }
    strcpy(out + at, percent);
}

static void check_text_bar(void)
{
    char bar[10 + SETUP_TEXT_BAR_EXTRA + 1];
    char expected[10 + SETUP_TEXT_BAR_EXTRA + 1];

    setup_text_bar(bar, 10, 0, 4);
    expected_bar(expected, 10, 0, "    0%");
    host_expect_string("text.bar_empty", bar, expected);
    setup_text_bar(bar, 10, 1, 3);
    expected_bar(expected, 10, 3, "   33%");
    host_expect_string("text.bar_third", bar, expected);
    setup_text_bar(bar, 10, 2, 4);
    expected_bar(expected, 10, 5, "   50%");
    host_expect_string("text.bar_half", bar, expected);
    setup_text_bar(bar, 10, 4, 4);
    expected_bar(expected, 10, 10, "  100%");
    host_expect_string("text.bar_full", bar, expected);
    setup_text_bar(bar, 10, 5, 4);
    host_expect_string("text.bar_past", bar, expected);
    setup_text_bar(bar, 10, 0, 0);
    expected_bar(expected, 10, 0, "    0%");
    host_expect_string("text.bar_no_work", bar, expected);
    /* Counts past 16 bits, whose products would pass 32 bits unscaled. */
    setup_text_bar(bar, 10, 0x18000, 0x30000);
    expected_bar(expected, 10, 5, "   50%");
    host_expect_string("text.bar_big", bar, expected);
    setup_text_bar(bar, 10, 1, 100);
    expected_bar(expected, 10, 0, "    1%");
    host_expect_string("text.bar_one", bar, expected);
}

void test_f95_setup(void)
{
    check_text_same();
    check_ini_get();
    check_ini_set();
    check_ini_to_add();
    check_ini_lines();
    check_start_kind();
    check_settings_text();
    check_start_batch();
    check_start_add();
    check_win_com_settings();
    check_paths();
    check_text_bar();
}
