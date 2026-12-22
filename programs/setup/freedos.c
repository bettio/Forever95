/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "freedos.h"

typedef struct FreedosText
{
    char *out;
    uint32_t size;
    uint32_t length;
    bool overrun;
} FreedosText;

static void put(FreedosText *text, const char *part)
{
    while (*part != '\0') {
        if (text->length + 1 >= text->size) {
            text->overrun = true;
            return;
        }
        text->out[text->length++] = *part++;
    }
}

/* Each piece of a line, then its CR LF. */
static void line(FreedosText *text, const char *first, const char *second, const char *third)
{
    put(text, first);
    put(text, second);
    put(text, third);
    put(text, "\r\n");
}

static bool finish(FreedosText *text)
{
    if (text->size == 0) {
        return false;
    }
    text->out[text->overrun ? 0 : text->length] = '\0';

    return !text->overrun;
}

bool setup_freedos_config(const char *dos_dir, char *out, uint32_t size)
{
    FreedosText text = {out, size, 0, false};

    /* The stable kernel takes its US formats from itself, needing no COUNTRY.SYS. */
    line(&text, "!COUNTRY=001", "", "");
    line(&text, "!LASTDRIVE=Z", "", "");
    line(&text, "!BUFFERS=20", "", "");
    line(&text, "!FILES=40", "", "");
    line(&text, "!MENUCOLOR=7,0", "", "");
    line(&text, "MENUDEFAULT=1,5", "", "");
    line(&text, "MENU 1 - Start Forever95", "", "");
    line(&text, "MENU 2 - FreeDOS's command prompt", "", "");
    line(&text, "12?DOS=HIGH", "", "");
    /* No memory manager past XMS: F95 starts Forever95 from real mode, not from V86's. */
    line(&text, "12?DEVICE=", dos_dir, "\\BIN\\HIMEMX.EXE");
    /* COMMAND.COM, its own folder, its environment's size, and its start file, kept. */
    put(&text, "12?SHELL=");
    put(&text, dos_dir);
    put(&text, "\\BIN\\COMMAND.COM ");
    line(&text, dos_dir, "\\BIN /E:1024 /P=C:\\FDAUTO.BAT", "");

    return finish(&text);
}

bool setup_freedos_autoexec(const char *dos_dir, const char *f95, char *out, uint32_t size)
{
    FreedosText text = {out, size, 0, false};

    line(&text, "@ECHO OFF", "", "");
    line(&text, "SET DOSDIR=", dos_dir, "");
    line(&text, "SET LANG=EN", "", "");
    line(&text, "SET PATH=%DOSDIR%\\BIN", "", "");
    line(&text, "SET NLSPATH=%DOSDIR%\\NLS", "", "");
    line(&text, "SET HELPPATH=%DOSDIR%\\HELP", "", "");
    line(&text, "SET TEMP=%DOSDIR%\\TEMP", "", "");
    line(&text, "SET TMP=%TEMP%", "", "");
    line(&text, "IF \"%CONFIG%\"==\"2\" GOTO END", "", "");
    line(&text, f95, "", "");
    line(&text, ":END", "", "");

    return finish(&text);
}
