/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SOUND's voice calls from a 16-bit program, imported by name: OpenSound's
 * answer, then what a tune's calls answer, as WinMine makes them, and the
 * device given back.
 */
#include "kit.h"

const char w16_name[] = "W16SOUND";

int w16_main(void)
{
    w16_line("open");
    w16_dec("voices", OpenSound());
    w16_flush();
    w16_line("tune");
    w16_dec("queue", SetVoiceQueueSize(1, 192));
    w16_dec("accent", SetVoiceAccent(1, 120, 128, S_NORMAL, 0));
    w16_dec("note", SetVoiceNote(1, 48, 4, 0));
    w16_dec("notes", CountVoiceNotes(1));
    w16_dec("start", StartSound());
    w16_dec("stop", StopSound());
    w16_flush();
    CloseSound();
    w16_line("closed");
    w16_flush();
    return 9;
}
