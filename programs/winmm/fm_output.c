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
 * WINMM's one MIDI output device: the sound card's FM chip (ADR-730), played
 * by the synthesizer of fm_synth.c with the instruments that tools/fm_bank.py
 * puts into fm_bank.h. One of the process's players holds it at a time, and the
 * kernel gives the chip to one process at a time. Every call here is made with
 * winmm_midi_lock held.
 */

#include "fm_output.h"

#include "fm_bank.h"
#include "fm_synth.h"
#include "winmm.h"

/* The chip's private call (kernel/win32/user_startup.h, ADR-729). */
#define FM_CALL 0xF0F0UL
#define FM_VOICES 0UL
#define FM_OPEN 1UL
#define FM_WRITE 2UL
#define FM_CLOSE 3UL
#define FM_OK 0UL
#define FM_BUSY 2UL

/* Writes gathered before a call: a chord's, with a voice's fourteen at the most each. */
#define GATHERED 256

CRITICAL_SECTION winmm_midi_lock;

/* Both sides whole at the start. */
#define VOLUME_AT_START 0xFFFFFFFFUL

static FmSynth synth;
/*
 * This process's own (PROVISIONAL): Windows 95 may keep one for the machine,
 * which outlives the program that set it.
 */
static DWORD volume = VOLUME_AT_START;
static DWORD gathered[GATHERED];
static DWORD gathered_count;

static DWORD fm_call(DWORD operation, DWORD first, DWORD second, DWORD *value)
{
    DWORD id = FM_CALL;
    DWORD op = operation;
    DWORD out = first;
    DWORD other = second;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(op), "+d"(out), "+b"(other) : : "memory");
    *value = out;

    return id;
}

void winmm_fm_flush(void)
{
    DWORD sent = 0;

    while (sent < gathered_count) {
        DWORD taken;

        if (fm_call(FM_WRITE, (DWORD) (gathered + sent), gathered_count - sent, &taken) != FM_OK) {
            break;
        }
        sent += taken;
        /* A full ring: some milliseconds of the oldest chip's time. */
        if (sent < gathered_count) {
            Sleep(1);
        }
    }
    gathered_count = 0;
}

static void gather(void *context, uint32_t number, uint8_t value)
{
    (void) context;
    if (gathered_count == GATHERED) {
        winmm_fm_flush();
    }
    gathered[gathered_count++] = number << 8 | value;
}

DWORD winmm_fm_voices(void)
{
    DWORD voices;

    return fm_call(FM_VOICES, 0, 0, &voices) == FM_OK ? voices : 0;
}

/*
 * The chip has one level for both of a voice's sides, so the louder side's
 * volume is every voice's.
 */
static void apply_volume(void)
{
    DWORD left = volume & 0xFFFFUL;
    DWORD right = volume >> 16;

    fm_synth_set_volume(&synth, left > right ? left : right);
}

MMRESULT winmm_fm_open(void)
{
    DWORD voices = winmm_fm_voices();
    DWORD none;

    /* With no chip, Windows 95's answer for a PC that has no MIDI device. */
    if (voices == 0) {
        return MMSYSERR_BADDEVICEID;
    }

    DWORD result = fm_call(FM_OPEN, 0, 0, &none);

    if (result != FM_OK) {
        return result == FM_BUSY ? MMSYSERR_ALLOCATED : MMSYSERR_BADDEVICEID;
    }
    fm_synth_start(&synth, fm_bank, voices, gather, 0);
    apply_volume();

    return MMSYSERR_NOERROR;
}

/* Where no player of this process holds the chip, the kernel takes no write. */
void winmm_fm_set_volume(DWORD new_volume)
{
    volume = new_volume;
    apply_volume();
    winmm_fm_flush();
}

DWORD winmm_fm_volume(void)
{
    return volume;
}

void winmm_fm_message(DWORD message)
{
    fm_synth_message(&synth, message);
}

void winmm_fm_let_go(void)
{
    fm_synth_let_go(&synth);
    winmm_fm_flush();
}

void winmm_fm_reset(void)
{
    fm_synth_reset(&synth);
    winmm_fm_flush();
}

void winmm_fm_close(void)
{
    DWORD none;

    winmm_fm_let_go();
    fm_call(FM_CLOSE, 0, 0, &none);
}
