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

    host_expect("freedos.config", setup_freedos_config("C:\\FREEDOS", text, sizeof(text)));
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
    host_expect("freedos.autoexec",
                setup_freedos_autoexec("C:\\FREEDOS", "C:\\WINDOWS\\F95.COM", text, sizeof(text)));
    host_expect_string("freedos.autoexec_text", text,
                       "@ECHO OFF\r\n"
                       "SET DOSDIR=C:\\FREEDOS\r\n"
                       "SET LANG=EN\r\n"
                       "SET PATH=%DOSDIR%\\BIN\r\n"
                       "SET NLSPATH=%DOSDIR%\\NLS\r\n"
                       "SET HELPPATH=%DOSDIR%\\HELP\r\n"
                       "SET TEMP=%DOSDIR%\\TEMP\r\n"
                       "SET TMP=%TEMP%\r\n"
                       "IF \"%CONFIG%\"==\"2\" GOTO END\r\n"
                       "C:\\WINDOWS\\F95.COM\r\n"
                       ":END\r\n");
    /* Too small a buffer gets nothing rather than half a file. */
    host_expect("freedos.config_small", !setup_freedos_config("C:\\FREEDOS", small, sizeof(small)));
    host_expect_string("freedos.config_small_text", small, "");
    host_expect("freedos.no_room", !setup_freedos_autoexec("C:\\FREEDOS", "F95", text, 0));
}
