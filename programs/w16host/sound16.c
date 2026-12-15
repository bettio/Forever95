/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SOUND, the 16-bit module of Windows 95's MMSOUND.DRV (SYSTEM.INI's
 * sound.drv): the voice calls of Windows 3.0, answered as on a PC with no
 * sound device (PROVISIONAL): OpenSound refuses, and every other call answers
 * 0 to a task that holds no device. The system has no sound at all, so neither
 * has W16HOST.
 *
 * PROVISIONAL: Windows 95 always has MMSYSTEM loaded, so there OpenSound
 * answers 1 voice and the notes are queued, unheard without a MIDI device.
 * WinMine turns its sound off when OpenSound refuses (B8 measures its sound
 * option on Windows 95).
 */

#include "w16_handlers.h"

/* S_SERDVNA, OpenSound's "device not available". */
#define DEVICE_NOT_AVAILABLE 0xFFFFU

cpu_next_t snd16_OpenSound(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_ax(regs, DEVICE_NOT_AVAILABLE);

    return CpuGoOn;
}

/* Every other voice call, and GetThresholdEvent's far pointer: 0. */
cpu_next_t snd16_NoDevice(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_dx_ax(regs, 0);

    return CpuGoOn;
}

cpu_next_t snd16_Wep(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_ax(regs, 1);

    return CpuGoOn;
}
