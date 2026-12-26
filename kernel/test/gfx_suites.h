/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GFX_SUITES_H_
#define _GFX_SUITES_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

#include "suites.h"
#include "surface.h"

/**
 * @brief Run the named graphics suite, if it is one
 *
 * Only a GUI build links these (ADR-068).
 *
 * @return false when no graphics suite has that name
 */
bool gfx_suites_run(const char *name, const SuiteContext *context);

/**
 * @brief Print the line the build holds a frame to: GUI_FRAME_HASH (ADR-070)
 */
void gfx_suites_report_frame(const char *scene, const GfxSurface *surface);

/* An exclusive program's buffer the screen shows, hashed as the screen shows it (ADR-415). */
void gfx_suites_report_shown(const char *scene);

/**
 * @brief Say the frame is ready, and hold it until the host has captured it
 */
void gfx_suites_wait_for_capture(const char *scene);

/**
 * @brief The same without sending the frame again: the screen has what the drawings sent alone
 */
void gfx_suites_wait_for_capture_as_sent(const char *scene);

#ifdef __cplusplus
}
#endif

#endif /* _GFX_SUITES_H_ */
