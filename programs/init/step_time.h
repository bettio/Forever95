/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _STEP_TIME_H_
#define _STEP_TIME_H_

/*
 * How long the boot window stays at a step (ADR-800). A PC that starts in a
 * fraction of a second would only flash the window. Pure: no Windows call, so
 * the host tests hold it too.
 */

#include <stdint.h>

/**
 * @brief How many milliseconds more a step has to stay
 *
 * @param least How long a step stays at least
 * @param began When it began, by GetTickCount
 * @param now The same clock now, which begins again at 0 after 49 days
 * @return 0 for a step that has taken as long by itself
 */
uint32_t step_time_left(uint32_t least, uint32_t began, uint32_t now);

#endif
