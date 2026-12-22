/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "freedos.h"

void test_setup_freedos(void)
{
    char text[1024];
    char small[64];

    host_expect("freedos.config", setup_freedos_config("C:\\FREEDOS", false, text, sizeof(text)));
    host_expect_string("freedos.config_text", text,
                       "!COUNTRY=001\r\n"
                       "!LASTDRIVE=Z\r\n"
                       "!BUFFERS=20\r\n"
                       "!FILES=40\r\n"
                       "!MENUCOLOR=7,0\r\n"
                       "MENUDEFAULT=1,5\r\n"
                       "MENU 1 - Start Forever95\r\n"
                       "MENU 2 - FreeDOS's command prompt\r\n"
                       "12?DOS=HIGH\r\n"
                       "12?DEVICE=C:\\FREEDOS\\BIN\\HIMEMX.EXE\r\n"
                       "12?SHELL=C:\\FREEDOS\\BIN\\COMMAND.COM C:\\FREEDOS\\BIN /E:1024 "
                       "/P=C:\\FDAUTO.BAT\r\n");
    host_expect("freedos.config_ansi",
                setup_freedos_config("C:\\FREEDOS", true, text, sizeof(text)));
    host_expect("freedos.config_ansi_at_the_prompt",
                strstr(text, "\\HIMEMX.EXE\r\n2?DEVICE=C:\\FREEDOS\\BIN\\NANSI.SYS\r\n12?SHELL=") !=
                    NULL);
    host_expect("freedos.autoexec",
                setup_freedos_autoexec("C:\\FREEDOS", "C:\\WINDOWS\\F95.COM", text, sizeof(text)));
    host_expect_string("freedos.autoexec_text", text,
                       "@ECHO OFF\r\n"
                       "SET DOSDRV=C:\r\n"
                       "SET DOSDIR=C:\\FREEDOS\r\n"
                       "SET LANG=EN\r\n"
                       "SET PATH=%DOSDIR%\\BIN;%DOSDIR%\\LINKS\r\n"
                       "SET NLSPATH=%DOSDIR%\\NLS\r\n"
                       "SET HELPPATH=%DOSDIR%\\HELP\r\n"
                       "SET TEMP=%DOSDIR%\\TEMP\r\n"
                       "SET TMP=%TEMP%\r\n"
                       "IF \"%CONFIG%\"==\"2\" GOTO END\r\n"
                       "C:\\WINDOWS\\F95.COM\r\n"
                       ":END\r\n");
    /* Too small a buffer gets nothing rather than half a file. */
    host_expect("freedos.command_folder",
                setup_freedos_command("C:\\GAMES\\ZMIY\\ZMIY.EXE", true, text, sizeof(text)));
    host_expect_string("freedos.command_folder_text", text,
                       "@ECHO OFF\r\n"
                       "PUSHD C:\\GAMES\\ZMIY\r\n"
                       "ZMIY.EXE %1 %2 %3 %4 %5 %6 %7 %8 %9\r\n"
                       "POPD\r\n");
    host_expect("freedos.command_here",
                setup_freedos_command("C:\\APPS\\UHEX\\UHEX.COM", false, text, sizeof(text)));
    host_expect_string("freedos.command_here_text", text,
                       "@C:\\APPS\\UHEX\\UHEX.COM %1 %2 %3 %4 %5 %6 %7 %8 %9\r\n");
    host_expect("freedos.command_small",
                !setup_freedos_command("C:\\GAMES\\ZMIY\\ZMIY.EXE", true, small, sizeof(small)));
    host_expect("freedos.config_small",
                !setup_freedos_config("C:\\FREEDOS", false, small, sizeof(small)));
    host_expect_string("freedos.config_small_text", small, "");
    host_expect("freedos.no_room", !setup_freedos_autoexec("C:\\FREEDOS", "F95", text, 0));
}
