/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef FOREVER95_MIDI_SONG_H
#define FOREVER95_MIDI_SONG_H

/*
 * A standard MIDI file in memory, read as one stream of events in the order of
 * their time (ADR-731). What it takes, what it refuses and how it counts time
 * are meant to be Windows 95's (PROVISIONAL: no probe has asked). Pure: the
 * player gives it the file's bytes and room for its tracks, and keeps the
 * system's time itself.
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/* The channels a file marked for Windows plays: the general arrangement's, else the base one's. */
#define MIDI_SONG_ALL_CHANNELS 0xFFFFU
#define MIDI_SONG_GENERAL_CHANNELS 0x03FFU
#define MIDI_SONG_BASE_CHANNELS 0xFC00U

/* Microseconds a quarter note until a file says otherwise: 120 a minute. */
#define MIDI_SONG_TEMPO 500000U

typedef struct
{
    const uint8_t *start;
    const uint8_t *end;
    const uint8_t *at;
    /* The time of its next event, in ticks, and the status its next event may leave out. */
    uint32_t tick;
    uint8_t status;
    bool ended;
} MidiTrack;

/* A text a file carries, with no 0 at its end; one of no length where it has none. */
typedef struct
{
    const uint8_t *text;
    uint32_t length;
    uint32_t tick;
} MidiText;

typedef struct
{
    MidiTrack *tracks;
    uint32_t track_count;
    /* Ticks a quarter note; or a second, in a file of frames. */
    uint32_t division;
    /* The frames a second such a file names, 24, 25, 29 or 30; 0 for quarter notes. */
    uint32_t frames;
    /* The time of its last event, whatever the event, but for its tracks' ends. */
    uint32_t length;
    /* The last of each in the file: its tracks' names count as the song's. */
    MidiText copyright;
    MidiText name;
    /* The channels to play, a bit each. */
    uint32_t channels;
    /* The time of the last event that Windows 95 sends its synthesizer, so far. */
    uint32_t sent;
} MidiSong;

typedef enum
{
    /* A message for the synthesizer, its status in the lowest byte. */
    MidiEventMessage,
    /* A new tempo, in microseconds a quarter note. */
    MidiEventTempo,
    /* Nothing is left to send; its time is the last one's sent. */
    MidiEventEnd,
} midi_event_t;

typedef struct
{
    midi_event_t kind;
    uint32_t tick;
    uint32_t value;
} MidiEvent;

/* How long a song has run, from where it was started up to a tick. */
typedef struct
{
    /* In microseconds, each in as many parts as the song's division. */
    uint64_t run;
    uint32_t tick;
    uint32_t tempo;
} MidiClock;

/* How many tracks a file has, to make room for them; false for one that is no MIDI file. */
bool midi_song_tracks(const uint8_t *bytes, uint32_t size, uint32_t *count);

/* Read the file through once, over room for all its tracks; false with anything wrong in it. */
bool midi_song_open(MidiSong *song, const uint8_t *bytes, uint32_t size, MidiTrack *tracks);

/* Back to the song's start. */
void midi_song_rewind(MidiSong *song);

/* The next event of a channel that plays, or a tempo, or the end, again and again once there. */
void midi_song_next(MidiSong *song, MidiEvent *event);

/* A clock at 0 where the song stands at @p tick, going by @p tempo. */
void midi_clock_start(MidiClock *clock, uint32_t tick, uint32_t tempo);

/* Run the clock on to a later tick. */
void midi_clock_run(MidiClock *clock, const MidiSong *song, uint32_t tick);

/* The clock in whole milliseconds. */
uint32_t midi_clock_time(const MidiClock *clock, const MidiSong *song);

/* The tick the clock comes to by @p milliseconds; its own, if it is past them. */
uint32_t midi_clock_tick(const MidiClock *clock, const MidiSong *song, uint32_t milliseconds);

/*
 * The tempo at a tick, and from a tick to the milliseconds since the song's
 * start and back, as MCI tells them. Each rewinds the song it is given: a
 * player asks a second one, over tracks of its own.
 */
uint32_t midi_song_tempo(MidiSong *song, uint32_t tick);
uint32_t midi_song_time(MidiSong *song, uint32_t tick);
uint32_t midi_song_tick(MidiSong *song, uint32_t milliseconds);

/*
 * MCI's time formats by its own numbers: milliseconds; hours, minutes, seconds
 * and frames, a byte each from the lowest on, at 24, 25 or 30 frames a second
 * or at the 29.97 that leave some numbers out; and sixteenth notes, which a
 * file of frames has none of.
 */
#define MIDI_FORMAT_MILLISECONDS 0U
#define MIDI_FORMAT_FRAMES_24 4U
#define MIDI_FORMAT_FRAMES_25 5U
#define MIDI_FORMAT_FRAMES_30 6U
#define MIDI_FORMAT_FRAMES_DROP 7U
#define MIDI_FORMAT_SONG_POINTER 0x4001U

/* A tick as a format has it, and back; the song is rewound. */
uint32_t midi_song_to_format(MidiSong *song, uint32_t format, uint32_t tick);
uint32_t midi_song_from_format(MidiSong *song, uint32_t format, uint32_t value);

#endif /* FOREVER95_MIDI_SONG_H */
