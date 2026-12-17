/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * MCI with no device behind it (ADR-395). No MCI driver is built here, no
 * sequencer, waveaudio or CD audio, so an open of any device answers that
 * it is not installed, and any other command that its device, which no open
 * gave, is not one. A program that wants music, as NT 4.0's 3D Pinball opens
 * the sequencer for its MIDI songs, plays on without it, as on a Windows 95
 * machine with no MIDI device. PROVISIONAL until A1 measures Windows 95's
 * open of the sequencer with no card.
 */

#include "winmm.h"

#define MCI_OPEN 0x0803U
#define MCIERR_INVALID_DEVICE_ID 257U
#define MCIERR_DEVICE_NOT_INSTALLED 306U

DWORD WINAPI mciSendCommandA(UINT IDDevice, UINT uMsg, DWORD fdwCommand, DWORD dwParam)
{
    (void) IDDevice;
    (void) fdwCommand;
    (void) dwParam;

    return uMsg == MCI_OPEN ? MCIERR_DEVICE_NOT_INSTALLED : MCIERR_INVALID_DEVICE_ID;
}
