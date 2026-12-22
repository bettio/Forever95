/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The start files Setup writes when it puts FreeDOS on an empty disk
 * (ADR-603), laid out as FreeDOS 1.4's own installer lays out its (DOSDIR
 * C:\FREEDOS, FDCONFIG.SYS, FDAUTO.BAT): FDCONFIG.SYS offers a menu whose
 * first choice, the default after five seconds, starts Forever95, and whose
 * second leaves FreeDOS at its prompt; FDAUTO.BAT sets FreeDOS's
 * environment, then starts Forever95 through F95 unless the menu's second
 * choice was taken (the kernel's %CONFIG%). Each line ends in CR LF. No
 * Windows call, so the host tests hold it.
 */

#ifndef _FREEDOS_H_
#define _FREEDOS_H_

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief FDCONFIG.SYS for FreeDOS in @p dos_dir into @p out, with its ANSI
 *        driver at the prompt when @p ansi; false when @p size cannot hold it
 */
bool setup_freedos_config(const char *dos_dir, bool ansi, char *out, uint32_t size);

/**
 * @brief FDAUTO.BAT for FreeDOS in @p dos_dir, starting @p f95 into @p out;
 *        false when @p size cannot hold it
 */
bool setup_freedos_autoexec(const char *dos_dir, const char *f95, char *out, uint32_t size);

/**
 * @brief The batch file that starts @p program from any folder, in the
 *        program's own when @p in_its_folder, into @p out; false when
 *        @p size cannot hold it
 */
bool setup_freedos_command(const char *program, bool in_its_folder, char *out, uint32_t size);

#endif
