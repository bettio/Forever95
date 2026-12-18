/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * How Setup's DOS stage makes F95 a machine's start (ADR-454). MS-DOS 7, the
 * DOS of Windows 95 and 98, runs WIN.COM from its Windows folder when
 * MSDOS.SYS says BootGUI=1: F95 takes WIN.COM's place there, as on the
 * MS-DOS disks F95 boots from (ADR-450), and F8's menu still gives the
 * prompt. Any other DOS gets F95 at the end of the batch file its shell runs
 * at the start: the one CONFIG.SYS's shell line names with /P=, as FreeCOM
 * takes it, else AUTOEXEC.BAT.
 */

#ifndef _SETUP_START_H_
#define _SETUP_START_H_

#include <stdbool.h>
#include <stdint.h>

#include "setup_ini.h"

/* FreeDOS's OEM number, which INT 21h AX=3000h gives in BH. */
#define SETUP_START_OEM_FREEDOS 0xFDU

typedef enum
{
    SetupStartWinCom,
    SetupStartBatch
} setup_start_kind_t;

/* What DOS says of itself, and what its boot drive holds. */
typedef struct SetupStartFacts
{
    uint32_t major;
    uint32_t oem;
    /* C:\MSDOS.SYS is MS-DOS 7's text of settings, not an older DOS's system file. */
    bool msdos_sys_text;
} SetupStartFacts;

/**
 * @brief How F95 becomes this machine's start
 */
setup_start_kind_t setup_start_kind(const SetupStartFacts *facts);

/**
 * @brief Whether C:\MSDOS.SYS's bytes are MS-DOS 7's settings, a text with a
 *        [Paths] or [Options] section, rather than an older DOS's system
 *        file of the same name
 */
bool setup_start_settings_text(const char *text, uint32_t length);

/**
 * @brief The batch file the shell runs at the start, as CONFIG.SYS's text
 *        @p config names it (FDCONFIG.SYS's on FreeDOS), into @p out
 * @return false when the path does not fit
 */
bool setup_start_batch(const char *config, uint32_t length, char *out, uint32_t size);

/**
 * @brief Whether a batch file already starts F95: one of its commands is a
 *        program named F95, in any folder, with or without its .COM
 */
bool setup_start_runs_f95(const char *batch, uint32_t length);

/**
 * @brief The batch file with @p command on a line of its own at its end
 */
setup_ini_result_t setup_start_add(const char *batch, uint32_t length, const char *command,
                                   char *out, uint32_t out_size, uint32_t *out_length);

/**
 * @brief MS-DOS 7's settings for F95 started through WIN.COM, in @p out
 *
 * [Options] BootGUI=1, which has IO.SYS run WIN.COM, and [Paths] WinDir= and
 * WinBootDir= as C:\WINDOWS where MSDOS.SYS names no Windows folder, so
 * IO.SYS knows where that WIN.COM is (ADR-463). @p text, @p length bytes of
 * MSDOS.SYS, is also the room the edits are made in, and is overwritten;
 * @p out has as much. @p changed says whether there was anything to do: when
 * not, @p out holds nothing.
 */
setup_ini_result_t setup_start_win_com_settings(char *text, uint32_t length, char *out,
                                                uint32_t size, uint32_t *out_length, bool *changed);

#endif
