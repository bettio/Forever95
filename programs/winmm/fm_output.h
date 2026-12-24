/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef FOREVER95_WINMM_FM_OUTPUT_H
#define FOREVER95_WINMM_FM_OUTPUT_H

#include "winmm.h"

/* The one lock of WINMM's MIDI side, held for every call below; DllMain makes it. */
extern CRITICAL_SECTION winmm_midi_lock;

/* Whether the machine has an FM chip. */
BOOL winmm_fm_present(void);

/* Take the chip, silent, every channel as at the start: MMSYSERR_ALLOCATED while another has it. */
MMRESULT winmm_fm_open(void);

/* One MIDI message, as midiOutShortMsg takes it; the chip has it at the next flush. */
void winmm_fm_message(DWORD message);
void winmm_fm_flush(void);

/* Every key up, the channels as they are. */
void winmm_fm_let_go(void);

/* Every key up and the chip free: its last notes die away. */
void winmm_fm_close(void);

#endif /* FOREVER95_WINMM_FM_OUTPUT_H */
