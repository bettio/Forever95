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
 * MCI's sequencer (ADR-731), which plays a MIDI file on the FM chip. Its
 * answers are meant to be Windows 95's (PROVISIONAL). A thread of its own
 * gives the synthesizer each event when its time has come, and sleeps between
 * them. winmm_midi_lock guards all of it.
 */

#include "sequencer.h"

#include "fm_output.h"
#include "midi_song.h"

#define SEEK_FROM_START 0
#define SEEK_FROM_END 2

#define MM_MCINOTIFY 0x3B9U
/* A flag that play takes and does nothing with (PROVISIONAL). */
#define MCI_PLAY_PASSED_OVER 0x01000000UL

#define MCI_SEEK_TO_START 0x00000100UL
#define MCI_SEEK_TO_END 0x00000200UL

#define MCI_STATUS_ITEM 0x00000100UL
#define MCI_STATUS_START 0x00000200UL
#define MCI_STATUS_LENGTH 1U
#define MCI_STATUS_POSITION 2U
#define MCI_STATUS_NUMBER_OF_TRACKS 3U
#define MCI_STATUS_MODE 4U
#define MCI_STATUS_MEDIA_PRESENT 5U
#define MCI_STATUS_TIME_FORMAT 6U
#define MCI_STATUS_READY 7U
#define MCI_SEQ_STATUS_TEMPO 0x4002U
#define MCI_SEQ_STATUS_PORT 0x4003U
#define MCI_SEQ_STATUS_OFFSET 0x4009U
#define MCI_SEQ_STATUS_DIVTYPE 0x400AU
#define MCI_MODE_STOP 525U
#define MCI_MODE_PLAY 526U
#define MCI_MODE_PAUSE 529U
#define MCI_SEQ_DIV_PPQN 1216U
#define MCI_SEQ_DIV_SMPTE_24 1217U
#define MCI_SEQ_DIV_SMPTE_25 1218U
#define MCI_SEQ_DIV_SMPTE_30DROP 1219U
#define MCI_SEQ_DIV_SMPTE_30 1220U
#define MCI_MAPPER 0xFFFFU
#define MCI_NO_PORT 0xFFFDU

#define MCI_SET_DOOR_OPEN 0x00000100UL
#define MCI_SET_DOOR_CLOSED 0x00000200UL
#define MCI_SET_TIME_FORMAT 0x00000400UL
#define MCI_SET_AUDIO 0x00000800UL
#define MCI_SET_VIDEO 0x00001000UL
#define MCI_SEQ_SET_TEMPO 0x00010000UL
#define MCI_SEQ_SET_PORT 0x00020000UL
#define MCI_SEQ_SET_SLAVE 0x00040000UL
#define MCI_SEQ_SET_MASTER 0x00080000UL
#define MCI_SEQ_SET_OFFSET 0x01000000UL
#define MCI_SET_KNOWN 0x010F1F00UL
/* An audio's and a video's on and off, looked at by nobody. */
#define MCI_SET_PASSED_OVER 0x00006000UL

#define MCI_GETDEVCAPS_ITEM 0x00000100UL
#define MCI_GETDEVCAPS_CAN_PLAY 8U
#define MCI_GETDEVCAPS_LAST 9U

#define MCI_INFO_PRODUCT 0x00000100UL
#define MCI_INFO_FILE 0x00000200UL
#define MCI_INFO_COPYRIGHT 0x00001000UL
#define MCI_INFO_NAME 0x00002000UL

#define MICROSECONDS_A_MINUTE 60000000U

/*
 * A tempo that a program set stays for this many events from the song's start;
 * after them the song's own changes of tempo are heard again (PROVISIONAL).
 */
#define SET_TEMPO_EVENTS 682U

typedef struct
{
    DWORD dwCallback;
    DWORD dwFrom;
    DWORD dwTo;
} MCI_PLAY_PARMS;

typedef struct
{
    DWORD dwCallback;
    DWORD dwTo;
} MCI_SEEK_PARMS;

typedef struct
{
    DWORD dwCallback;
    DWORD dwReturn;
    DWORD dwItem;
    DWORD dwTrack;
} MCI_STATUS_PARMS;

typedef struct
{
    DWORD dwCallback;
    DWORD dwTimeFormat;
    DWORD dwAudio;
    DWORD dwTempo;
    DWORD dwPort;
    DWORD dwSlave;
    DWORD dwMaster;
    DWORD dwOffset;
} MCI_SEQ_SET_PARMS;

typedef struct
{
    DWORD dwCallback;
    DWORD dwReturn;
    DWORD dwItem;
} MCI_GETDEVCAPS_PARMS;

typedef struct
{
    DWORD dwCallback;
    char *lpstrReturn;
    DWORD dwRetSize;
} MCI_INFO_PARMSA;

typedef enum
{
    Stopped,
    Playing,
    Paused,
} State;

struct Sequencer
{
    /* What it was opened with; all NULL when that was no file. */
    char *file;
    BYTE *bytes;
    MidiTrack *tracks;
    /* The song as it plays, and again over tracks of its own, for the questions about it. */
    MidiSong song;
    MidiSong asked;
    DWORD format;
    DWORD port;
    /* A tempo set while it stood still, for every play from then on; 0 for the song's own. */
    DWORD tempo;

    State state;
    /* Where it stands while it does not play, and where this play ends, in ticks. */
    DWORD position;
    DWORD end;
    /* This play's time up to the last event given, how many there were, and the one after it. */
    MidiClock clock;
    DWORD given;
    MidiEvent next;
    /* The system's time at the play's start; while it is paused, how long it had played. */
    DWORD started;

    /* The notice a play owes, and to whom. */
    BOOL owes;
    HWND window;
    UINT id;

    HANDLE thread;
    /* The thread has something to look at, and no play goes on: both made with the thread. */
    HANDLE wake;
    HANDLE ended;
    BOOL closing;
};

void sequencer_tell(HWND window, UINT id, WPARAM how)
{
    if (window != 0) {
        PostMessageA(window, MM_MCINOTIFY, how, (LPARAM) id);
    }
}

char *sequencer_copy(const char *text)
{
    DWORD size = 0;
    char *copy;

    while (text[size++] != '\0') {
    }
    copy = HeapAlloc(GetProcessHeap(), 0, size);
    for (DWORD i = 0; copy != 0 && i < size; i++) {
        copy[i] = text[i];
    }

    return copy;
}

/* The notice the play owes, if it does, for how it went. */
static void settle(Sequencer *sequencer, WPARAM how)
{
    if (sequencer->owes) {
        sequencer->owes = FALSE;
        sequencer_tell(sequencer->window, sequencer->id, how);
    }
}

/* How long this play has run, in milliseconds. */
static DWORD played(const Sequencer *sequencer)
{
    return sequencer->state == Playing ? timeGetTime() - sequencer->started : sequencer->started;
}

/* The tick it stands at, or has played to by now: never past an event not given yet. */
static DWORD now_at(const Sequencer *sequencer)
{
    if (sequencer->state == Stopped) {
        return sequencer->position;
    }

    DWORD most = sequencer->next.tick < sequencer->end ? sequencer->next.tick : sequencer->end;
    DWORD tick = midi_clock_tick(&sequencer->clock, &sequencer->song, played(sequencer));

    return tick < most ? tick : most;
}

/* The play is over, at @p position: the chip is given back, and its last notes die away. */
static void finish(Sequencer *sequencer, DWORD position, WPARAM how)
{
    sequencer->state = Stopped;
    sequencer->position = position;
    winmm_fm_close();
    settle(sequencer, how);
    SetEvent(sequencer->ended);
}

static void stop(Sequencer *sequencer)
{
    if (sequencer->state != Stopped) {
        finish(sequencer, now_at(sequencer), MCI_NOTIFY_ABORTED);
    }
}

/* Whether the tempo that a program set still holds against the song's own. */
static BOOL set_tempo_holds(const Sequencer *sequencer)
{
    return sequencer->tempo != 0 && sequencer->given < SET_TEMPO_EVENTS;
}

static void give(Sequencer *sequencer, const MidiEvent *event)
{
    if (event->kind == MidiEventMessage) {
        winmm_fm_message(event->value);
    } else if (!set_tempo_holds(sequencer)) {
        sequencer->clock.tempo = event->value;
    }
    sequencer->given++;
}

/* Give every event whose time has come; how long the next one is off, in milliseconds. */
static DWORD play_due(Sequencer *sequencer)
{
    DWORD time = played(sequencer);

    for (;;) {
        const MidiEvent *next = &sequencer->next;
        MidiClock clock = sequencer->clock;
        DWORD due;

        if (next->kind == MidiEventEnd || next->tick > sequencer->end) {
            finish(sequencer, sequencer->end, MCI_NOTIFY_SUCCESSFUL);
            return INFINITE;
        }
        midi_clock_run(&clock, &sequencer->song, next->tick);
        due = midi_clock_time(&clock, &sequencer->song);
        if (due > time) {
            winmm_fm_flush();
            return due - time;
        }
        sequencer->clock = clock;
        give(sequencer, next);
        midi_song_next(&sequencer->song, &sequencer->next);
    }
}

static DWORD WINAPI player(void *parameter)
{
    Sequencer *sequencer = parameter;

    for (;;) {
        DWORD wait = INFINITE;
        BOOL closing;

        EnterCriticalSection(&winmm_midi_lock);
        if (sequencer->state == Playing) {
            wait = play_due(sequencer);
        }
        closing = sequencer->closing;
        LeaveCriticalSection(&winmm_midi_lock);
        if (closing) {
            return 0;
        }
        WaitForSingleObject(sequencer->wake, wait);
    }
}

static BOOL has_player(Sequencer *sequencer)
{
    DWORD thread;

    if (sequencer->wake == 0) {
        sequencer->wake = CreateEventA(0, FALSE, FALSE, 0);
    }
    if (sequencer->ended == 0) {
        sequencer->ended = CreateEventA(0, TRUE, TRUE, 0);
    }
    if (sequencer->thread == 0 && sequencer->wake != 0 && sequencer->ended != 0) {
        sequencer->thread = CreateThread(0, 0, player, sequencer, 0, &thread);
    }

    return sequencer->thread != 0;
}

/*
 * The song from @p from on. Of what comes before, the programs, the
 * controllers and the tempo are set at once (PROVISIONAL): no wheel, no
 * pressure and no note.
 */
static void stand_at(Sequencer *sequencer, DWORD from)
{
    MidiEvent *next = &sequencer->next;
    DWORD tempo = sequencer->tempo != 0 ? sequencer->tempo : MIDI_SONG_TEMPO;

    midi_song_rewind(&sequencer->song);
    for (;;) {
        midi_song_next(&sequencer->song, next);
        if (next->kind == MidiEventEnd || next->tick >= from) {
            break;
        }

        DWORD status = next->value & 0xF0U;

        if (next->kind == MidiEventTempo) {
            tempo = next->value;
        } else if (status == 0xC0U || (status == 0xB0U && (next->value >> 8 & 0xFFU) < 0x78U)) {
            winmm_fm_message(next->value);
        }
    }
    midi_clock_start(&sequencer->clock, from, tempo);
    sequencer->given = 0;
}

static DWORD play(Sequencer *sequencer, DWORD flags, const MCI_PLAY_PARMS *parameters)
{
    DWORD to = sequencer->song.length;
    DWORD from;
    MMRESULT opened;

    if ((flags & ~(MCI_NOTIFY | MCI_WAIT | MCI_FROM | MCI_TO | MCI_PLAY_PASSED_OVER)) != 0) {
        return MCIERR_UNRECOGNIZED_KEYWORD;
    }
    stop(sequencer);
    from = sequencer->position;
    if ((flags & MCI_TO) != 0) {
        to = midi_song_from_format(&sequencer->asked, sequencer->format, parameters->dwTo);
    }
    if ((flags & MCI_FROM) != 0) {
        from = midi_song_from_format(&sequencer->asked, sequencer->format, parameters->dwFrom);
    }
    if (to > sequencer->song.length || from > to) {
        return MCIERR_OUTOFRANGE;
    }
    if (!has_player(sequencer)) {
        return MCIERR_OUT_OF_MEMORY;
    }
    opened = winmm_fm_open();
    if (opened != MMSYSERR_NOERROR) {
        /* Any other error is answered as it is, on a PC without a chip too. */
        return opened == MMSYSERR_ALLOCATED ? MCIERR_SEQ_PORT_INUSE : opened;
    }
    sequencer->end = to;
    stand_at(sequencer, from);
    sequencer->started = timeGetTime();
    sequencer->state = Playing;
    ResetEvent(sequencer->ended);
    SetEvent(sequencer->wake);

    return 0;
}

static DWORD pause(Sequencer *sequencer)
{
    if (sequencer->state != Playing) {
        return MCIERR_NONAPPLICABLE_FUNCTION;
    }
    sequencer->started = played(sequencer);
    sequencer->state = Paused;
    winmm_fm_let_go();
    settle(sequencer, MCI_NOTIFY_ABORTED);

    return 0;
}

static DWORD resume(Sequencer *sequencer)
{
    if (sequencer->state != Paused) {
        return MCIERR_NONAPPLICABLE_FUNCTION;
    }
    sequencer->started = timeGetTime() - sequencer->started;
    sequencer->state = Playing;
    SetEvent(sequencer->wake);

    return 0;
}

static DWORD seek(Sequencer *sequencer, DWORD flags, const MCI_SEEK_PARMS *parameters)
{
    DWORD where = flags & ~(MCI_NOTIFY | MCI_WAIT);
    DWORD to = 0;

    if (where == 0) {
        return MCIERR_MISSING_PARAMETER;
    }
    if ((where & ~(MCI_TO | MCI_SEEK_TO_START | MCI_SEEK_TO_END)) != 0) {
        return MCIERR_UNRECOGNIZED_KEYWORD;
    }
    if ((where & (where - 1U)) != 0) {
        return MCIERR_FLAGS_NOT_COMPATIBLE;
    }
    if (where == MCI_SEEK_TO_END) {
        to = sequencer->song.length;
    } else if (where == MCI_TO) {
        to = midi_song_from_format(&sequencer->asked, sequencer->format, parameters->dwTo);
        if (to > sequencer->song.length) {
            return MCIERR_OUTOFRANGE;
        }
    }
    stop(sequencer);
    sequencer->position = to;

    return 0;
}

static DWORD division_type(const Sequencer *sequencer)
{
    switch (sequencer->song.frames) {
    case 24:
        return MCI_SEQ_DIV_SMPTE_24;
    case 25:
        return MCI_SEQ_DIV_SMPTE_25;
    case 29:
        return MCI_SEQ_DIV_SMPTE_30DROP;
    case 30:
        return MCI_SEQ_DIV_SMPTE_30;
    default:
        return MCI_SEQ_DIV_PPQN;
    }
}

/* The length, or the position, in the time format; or a track's, which only the first one has. */
static DWORD time_status(Sequencer *sequencer, DWORD flags, MCI_STATUS_PARMS *parameters)
{
    BOOL track = (flags & MCI_TRACK) != 0;
    DWORD tick = 0;

    if (track && parameters->dwTrack != 1) {
        return MCIERR_OUTOFRANGE;
    }
    if (parameters->dwItem == MCI_STATUS_LENGTH) {
        tick = sequencer->song.length;
    } else if (!track && (flags & MCI_STATUS_START) == 0) {
        tick = now_at(sequencer);
    }
    parameters->dwReturn = midi_song_to_format(&sequencer->asked, sequencer->format, tick);

    return 0;
}

static DWORD status(Sequencer *sequencer, DWORD flags, MCI_STATUS_PARMS *parameters)
{
    static const DWORD modes[] = {MCI_MODE_STOP, MCI_MODE_PLAY, MCI_MODE_PAUSE};
    DWORD tempo;

    if ((flags & MCI_STATUS_ITEM) == 0) {
        return MCIERR_MISSING_PARAMETER;
    }
    if ((flags & MCI_TRACK) != 0 && (parameters->dwItem & 3U) == 0) {
        return MCIERR_DUPLICATE_FLAGS;
    }
    switch (parameters->dwItem) {
    case MCI_STATUS_LENGTH:
    case MCI_STATUS_POSITION:
        return time_status(sequencer, flags, parameters);
    case MCI_STATUS_NUMBER_OF_TRACKS:
        parameters->dwReturn = sequencer->song.track_count;
        return 0;
    case MCI_STATUS_MODE:
        parameters->dwReturn = modes[sequencer->state];
        return 0;
    case MCI_STATUS_MEDIA_PRESENT:
    case MCI_STATUS_READY:
        parameters->dwReturn = TRUE;
        return 0;
    case MCI_STATUS_TIME_FORMAT:
        parameters->dwReturn = sequencer->format;
        return 0;
    case MCI_SEQ_STATUS_TEMPO:
        tempo = sequencer->state == Stopped
                    ? midi_song_tempo(&sequencer->asked, sequencer->position)
                    : sequencer->clock.tempo;
        parameters->dwReturn = MICROSECONDS_A_MINUTE / tempo;
        return 0;
    case MCI_SEQ_STATUS_PORT:
        parameters->dwReturn = sequencer->port;
        return 0;
    case MCI_SEQ_STATUS_OFFSET:
        parameters->dwReturn = 0;
        return 0;
    case MCI_SEQ_STATUS_DIVTYPE:
        parameters->dwReturn = division_type(sequencer);
        return 0;
    default:
        return MCIERR_UNSUPPORTED_FUNCTION;
    }
}

static DWORD set_format(Sequencer *sequencer, DWORD format)
{
    if (format == MIDI_FORMAT_SONG_POINTER) {
        if (sequencer->song.frames != 0) {
            return MCIERR_SEQ_DIV_INCOMPATIBLE;
        }
    } else if (format != MIDI_FORMAT_MILLISECONDS &&
               (format < MIDI_FORMAT_FRAMES_24 || format > MIDI_FORMAT_FRAMES_DROP)) {
        return MCIERR_BAD_TIME_FORMAT;
    }
    sequencer->format = format;

    return 0;
}

static DWORD set_tempo(Sequencer *sequencer, DWORD beats)
{
    DWORD tempo;

    if (beats == 0) {
        return MCIERR_OUTOFRANGE;
    }
    tempo = beats < MICROSECONDS_A_MINUTE ? MICROSECONDS_A_MINUTE / beats : 1U;
    if (sequencer->state == Stopped) {
        sequencer->tempo = tempo;
    } else {
        midi_clock_run(&sequencer->clock, &sequencer->song, now_at(sequencer));
        sequencer->clock.tempo = tempo;
        SetEvent(sequencer->wake);
    }

    return 0;
}

/* One FM chip is the only port, the mapper's too. */
static DWORD set_port(Sequencer *sequencer, DWORD port)
{
    if (port == MCI_NO_PORT) {
        return MCIERR_UNSUPPORTED_FUNCTION;
    }
    if (port != MCI_MAPPER && (port != 0 || winmm_fm_voices() == 0)) {
        return MCIERR_SEQ_PORT_NONEXISTENT;
    }
    sequencer->port = port;

    return 0;
}

static DWORD set(Sequencer *sequencer, DWORD flags, const MCI_SEQ_SET_PARMS *parameters)
{
    DWORD what = flags & ~(MCI_NOTIFY | MCI_WAIT | MCI_SET_PASSED_OVER);

    if ((what & ~MCI_SET_KNOWN) != 0) {
        return MCIERR_UNRECOGNIZED_KEYWORD;
    }
    switch (what) {
    case MCI_SET_TIME_FORMAT:
        return set_format(sequencer, parameters->dwTimeFormat);
    case MCI_SEQ_SET_TEMPO:
        return set_tempo(sequencer, parameters->dwTempo);
    case MCI_SEQ_SET_PORT:
        return set_port(sequencer, parameters->dwPort & 0xFFFFU);
    case MCI_SEQ_SET_SLAVE:
    case MCI_SEQ_SET_MASTER:
    case MCI_SEQ_SET_OFFSET:
        return 0;
    case MCI_SET_DOOR_OPEN:
    case MCI_SET_DOOR_CLOSED:
    case MCI_SET_AUDIO:
    case MCI_SET_VIDEO:
        return MCIERR_UNSUPPORTED_FUNCTION;
    default:
        /* None of them, or several. */
        return MCIERR_MISSING_PARAMETER;
    }
}

static DWORD capabilities(DWORD flags, MCI_GETDEVCAPS_PARMS *parameters)
{
    /* Record, audio, video, the device's type, files, a compound device, eject, play and save. */
    static const DWORD answers[MCI_GETDEVCAPS_LAST] = {
        FALSE, TRUE, FALSE, MCI_DEVTYPE_SEQUENCER, TRUE, TRUE, FALSE, FALSE, FALSE,
    };

    if ((flags & MCI_GETDEVCAPS_ITEM) == 0 || parameters->dwItem - 1U >= MCI_GETDEVCAPS_LAST) {
        return MCIERR_MISSING_PARAMETER;
    }
    parameters->dwReturn = parameters->dwItem == MCI_GETDEVCAPS_CAN_PLAY
                               ? (DWORD) (winmm_fm_voices() != 0)
                               : answers[parameters->dwItem - 1U];

    return 0;
}

/* As strncpy: zeros after the text, and none where it fills the buffer; whether it left one. */
static BOOL copy_text(char *buffer, DWORD size, const char *text, DWORD length)
{
    DWORD at = 0;
    BOOL fits;

    while (at < size && at < length && text[at] != '\0') {
        buffer[at] = text[at];
        at++;
    }
    fits = at < size;
    while (at < size) {
        buffer[at++] = '\0';
    }

    return fits;
}

static DWORD info(const Sequencer *sequencer, DWORD flags, const MCI_INFO_PARMSA *parameters)
{
    static const char product[] = "MIDI Sequencer";
    DWORD what = flags & ~(MCI_NOTIFY | MCI_WAIT);
    char *buffer = parameters->lpstrReturn;
    DWORD size = parameters->dwRetSize;
    const MidiText *text;
    BOOL fits;

    if (buffer == 0 || size == 0) {
        return MCIERR_PARAM_OVERFLOW;
    }
    if ((what & ~(MCI_INFO_PRODUCT | MCI_INFO_FILE | MCI_INFO_COPYRIGHT | MCI_INFO_NAME)) != 0) {
        return MCIERR_UNRECOGNIZED_KEYWORD;
    }
    if (what == MCI_INFO_PRODUCT) {
        /* Cut to the buffer. */
        buffer[size - 1U] = '\0';
        copy_text(buffer, size - 1U, product, sizeof(product));
        return 0;
    }
    if (what == 0 || (what & (what - 1U)) != 0) {
        return MCIERR_MISSING_PARAMETER;
    }
    if (sequencer->file == 0) {
        return MCIERR_UNSUPPORTED_FUNCTION;
    }
    if (what == MCI_INFO_FILE) {
        fits = copy_text(buffer, size, sequencer->file, INFINITE);
    } else {
        text = what == MCI_INFO_NAME ? &sequencer->song.name : &sequencer->song.copyright;
        fits = copy_text(buffer, size, (const char *) text->text, text->length);
    }

    return fits ? 0 : MCIERR_PARAM_OVERFLOW;
}

/* A play that waits is over, one way or another: the lock is given up meanwhile. */
static void wait_for_end(Sequencer *sequencer)
{
    HANDLE ended = sequencer->ended;

    LeaveCriticalSection(&winmm_midi_lock);
    WaitForSingleObject(ended, INFINITE);
    EnterCriticalSection(&winmm_midi_lock);
}

/* A play's notice is owed until its end; it takes the place of one still owed. */
static void owe(Sequencer *sequencer, UINT id, HWND window)
{
    sequencer->owes = window != 0;
    sequencer->window = window;
    sequencer->id = id;
}

/* The commands of a device with a file. */
static DWORD command(Sequencer *sequencer, UINT message, DWORD flags, DWORD parameter)
{
    switch (message) {
    case MCI_PLAY:
        return play(sequencer, flags, (const MCI_PLAY_PARMS *) parameter);
    case MCI_STOP:
        stop(sequencer);
        return 0;
    case MCI_PAUSE:
        return pause(sequencer);
    case MCI_RESUME:
        return resume(sequencer);
    case MCI_SEEK:
        return seek(sequencer, flags, (const MCI_SEEK_PARMS *) parameter);
    case MCI_STATUS:
        return status(sequencer, flags, (MCI_STATUS_PARMS *) parameter);
    default:
        return set(sequencer, flags, (const MCI_SEQ_SET_PARMS *) parameter);
    }
}

DWORD sequencer_command(Sequencer *sequencer, UINT id, UINT message, DWORD flags, DWORD parameter)
{
    BOOL needs_parameters = (flags & (MCI_FROM | MCI_TO)) != 0;
    DWORD error;

    switch (message) {
    case MCI_STATUS:
    case MCI_SET:
    case MCI_GETDEVCAPS:
    case MCI_INFO:
        needs_parameters = TRUE;
        break;
    case MCI_PLAY:
    case MCI_STOP:
    case MCI_PAUSE:
    case MCI_RESUME:
    case MCI_SEEK:
        break;
    case MCI_SAVE:
    case MCI_LOAD:
    case MCI_COPY:
    case MCI_PASTE:
    case MCI_DELETE:
        return MCIERR_UNSUPPORTED_FUNCTION;
    default:
        return MCIERR_UNRECOGNIZED_COMMAND;
    }
    /* PROVISIONAL: Windows 95's own answer is not known, for any command but the open. */
    if (parameter == 0 && needs_parameters) {
        return MCIERR_NULL_PARAMETER_BLOCK;
    }
    if (message == MCI_PLAY && flags == 0 && sequencer->state == Playing) {
        return 0;
    }
    if (message == MCI_GETDEVCAPS) {
        error = capabilities(flags, (MCI_GETDEVCAPS_PARMS *) parameter);
    } else if (message == MCI_INFO) {
        error = info(sequencer, flags, (const MCI_INFO_PARMSA *) parameter);
    } else if (sequencer->file == 0) {
        error = MCIERR_UNSUPPORTED_FUNCTION;
    } else {
        error = command(sequencer, message, flags, parameter);
    }
    if (error != 0) {
        return error;
    }

    /* Every command's parameters begin with the window to tell. */
    HWND window = (flags & MCI_NOTIFY) != 0 && parameter != 0 ? *(const HWND *) parameter : 0;

    if (message == MCI_PLAY) {
        owe(sequencer, id, window);
        if ((flags & MCI_WAIT) != 0) {
            wait_for_end(sequencer);
        }
    } else if (window != 0) {
        settle(sequencer, MCI_NOTIFY_SUPERSEDED);
        sequencer_tell(window, id, MCI_NOTIFY_SUCCESSFUL);
    }

    return 0;
}

/* The song's bytes, in memory of their own: a RIFF file's of the form RMID, or the whole file. */
static DWORD read_song(HMMIO file, BYTE **bytes, DWORD *size)
{
    MMCKINFO form;
    MMCKINFO data;
    LONG count;

    form.fccType = MMIO_FOURCC('R', 'M', 'I', 'D');
    if (mmioDescend(file, &form, 0, MMIO_FINDRIFF) == MMSYSERR_NOERROR) {
        data.ckid = MMIO_FOURCC('d', 'a', 't', 'a');
        if (mmioDescend(file, &data, &form, MMIO_FINDCHUNK) != MMSYSERR_NOERROR) {
            return MCIERR_INVALID_FILE;
        }
        count = (LONG) data.cksize;
    } else {
        count = mmioSeek(file, 0, SEEK_FROM_END);
        mmioSeek(file, 0, SEEK_FROM_START);
    }
    if (count <= 0) {
        return MCIERR_INVALID_FILE;
    }
    *size = (DWORD) count;
    *bytes = HeapAlloc(GetProcessHeap(), 0, *size);
    if (*bytes == 0) {
        return MCIERR_OUT_OF_MEMORY;
    }

    return mmioRead(file, (char *) *bytes, count) == count ? 0 : MCIERR_INVALID_FILE;
}

static DWORD start_format(const MidiSong *song)
{
    switch (song->frames) {
    case 24:
        return MIDI_FORMAT_FRAMES_24;
    case 25:
        return MIDI_FORMAT_FRAMES_25;
    case 29:
        return MIDI_FORMAT_FRAMES_DROP;
    case 30:
        return MIDI_FORMAT_FRAMES_30;
    default:
        return MIDI_FORMAT_SONG_POINTER;
    }
}

static DWORD load(Sequencer *sequencer, char *name)
{
    HMMIO file = mmioOpenA(name, 0, MMIO_READ | MMIO_ALLOCBUF);
    DWORD size = 0;
    uint32_t count = 0;
    DWORD error;

    if (file == 0) {
        return MCIERR_FILE_NOT_FOUND;
    }
    error = read_song(file, &sequencer->bytes, &size);
    mmioClose(file, 0);
    if (error != 0) {
        return error;
    }
    if (!midi_song_tracks(sequencer->bytes, size, &count)) {
        return MCIERR_INVALID_FILE;
    }
    sequencer->file = sequencer_copy(name);
    sequencer->tracks = HeapAlloc(GetProcessHeap(), 0, 2U * count * sizeof(MidiTrack));
    if (sequencer->file == 0 || sequencer->tracks == 0) {
        return MCIERR_OUT_OF_MEMORY;
    }
    if (!midi_song_open(&sequencer->song, sequencer->bytes, size, sequencer->tracks)) {
        return MCIERR_INVALID_FILE;
    }
    (void) midi_song_open(&sequencer->asked, sequencer->bytes, size, sequencer->tracks + count);
    sequencer->format = start_format(&sequencer->song);
    sequencer->port = MCI_MAPPER;

    return 0;
}

static void give_back(Sequencer *sequencer)
{
    if (sequencer->file != 0) {
        HeapFree(GetProcessHeap(), 0, sequencer->file);
    }
    if (sequencer->bytes != 0) {
        HeapFree(GetProcessHeap(), 0, sequencer->bytes);
    }
    if (sequencer->tracks != 0) {
        HeapFree(GetProcessHeap(), 0, sequencer->tracks);
    }
    HeapFree(GetProcessHeap(), 0, sequencer);
}

DWORD sequencer_open(Sequencer **made, char *file)
{
    Sequencer *sequencer = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(Sequencer));
    DWORD error = 0;

    if (sequencer == 0) {
        return MCIERR_OUT_OF_MEMORY;
    }
    if (file != 0) {
        error = load(sequencer, file);
    }
    if (error != 0) {
        give_back(sequencer);
        return error;
    }
    *made = sequencer;

    return 0;
}

void sequencer_close(Sequencer *sequencer)
{
    stop(sequencer);
    if (sequencer->thread != 0) {
        sequencer->closing = TRUE;
        SetEvent(sequencer->wake);
        LeaveCriticalSection(&winmm_midi_lock);
        WaitForSingleObject(sequencer->thread, INFINITE);
        EnterCriticalSection(&winmm_midi_lock);
        CloseHandle(sequencer->thread);
    }
    if (sequencer->wake != 0) {
        CloseHandle(sequencer->wake);
    }
    if (sequencer->ended != 0) {
        CloseHandle(sequencer->ended);
    }
    give_back(sequencer);
}
