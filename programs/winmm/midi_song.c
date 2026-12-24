/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "midi_song.h"

#define CHUNK_HEAD 8U
#define HEADER_SIZE 6U

/* The bytes of a track's end, so no event has fewer left from its start on. */
#define EVENT_LEAST 3U

#define STATUS_FIRST 0x80U
#define SYSTEM_EXCLUSIVE 0xF0U
#define SYSTEM_PACKET 0xF7U
#define STATUS_META 0xFFU
#define META_COPYRIGHT 0x02U
#define META_NAME 0x03U
#define META_END 0x2FU
#define META_TEMPO 0x51U
#define META_OWN 0x7FU
#define TEMPO_SIZE 3U

#define BASE_DRUMS 15U
#define GENERAL_DRUMS 9U

#define MILLISECONDS 1000U
#define MICROSECONDS 1000000U

/* Song pointers a quarter note. */
#define SONG_POINTERS 4U

/* 29.97 frames a second, whose numbers leave out two a minute but for each tenth one. */
#define DROP_FRAMES 2997U
#define DROP_FRAMES_OVER 100U
#define DROP_FRAMES_A_MINUTE 1798U
#define DROP_FRAMES_TEN_MINUTES 17982U

/* What marks a file written for both of Windows' kinds of synthesizer. */
static const uint8_t windows_mark[] = {0x00, 0x00, 0x41};

/* The tracks of a file, up to its end. */
typedef struct
{
    const uint8_t *at;
    const uint8_t *end;
    uint32_t count;
    uint32_t division;
} Chunks;

/* One event as a track holds it. */
typedef struct
{
    /* The status, a meta event's as well, then its kind or a message's data. */
    uint8_t status;
    uint8_t first;
    uint8_t second;
    /* What a meta or a system exclusive event carries. */
    const uint8_t *bytes;
    uint32_t length;
} TrackEvent;

/* A stretch of a song at one tempo: where it begins. */
typedef struct
{
    uint32_t tick;
    uint32_t milliseconds;
    uint32_t tempo;
} Stretch;

static bool named(const uint8_t *at, const char *name)
{
    for (uint32_t i = 0; i < 4U; i++) {
        if (at[i] != (uint8_t) name[i]) {
            return false;
        }
    }

    return true;
}

/* The empty instruction keeps the compiler from making a BSWAP of it, which a 386 does not have. */
static uint32_t big_endian(const uint8_t *at, uint32_t bytes)
{
    uint32_t value = 0;

    for (uint32_t i = 0; i < bytes; i++) {
        value = value << 8 | at[i];
        __asm__("" : "+r"(value));
    }

    return value;
}

/* A chunk's head and all it holds are there: what follows it is at @p after. */
static bool whole_chunk(const uint8_t *at, const uint8_t *end, const char *name,
                        const uint8_t **after)
{
    uint32_t left = (uint32_t) (end - at);

    if (left < CHUNK_HEAD || !named(at, name)) {
        return false;
    }

    uint32_t length = big_endian(at + 4, 4);

    if (length > left - CHUNK_HEAD) {
        return false;
    }
    *after = at + CHUNK_HEAD + length;

    return true;
}

static bool read_header(const uint8_t *bytes, uint32_t size, Chunks *chunks)
{
    chunks->end = bytes + size;
    if (!whole_chunk(bytes, chunks->end, "MThd", &chunks->at) ||
        chunks->at < bytes + CHUNK_HEAD + HEADER_SIZE) {
        return false;
    }
    /* The format, before these two, is not looked at (PROVISIONAL). */
    chunks->count = big_endian(bytes + CHUNK_HEAD + 2U, 2);
    chunks->division = big_endian(bytes + CHUNK_HEAD + 4U, 2);

    return true;
}

/* The next chunk, which must be a track. */
static bool read_track(Chunks *chunks, MidiTrack *track)
{
    if (!whole_chunk(chunks->at, chunks->end, "MTrk", &track->end)) {
        return false;
    }
    track->start = chunks->at + CHUNK_HEAD;
    chunks->at = track->end;

    return true;
}

bool midi_song_tracks(const uint8_t *bytes, uint32_t size, uint32_t *count)
{
    Chunks chunks;
    MidiTrack track;

    if (!read_header(bytes, size, &chunks)) {
        return false;
    }
    for (uint32_t i = 0; i < chunks.count; i++) {
        if (!read_track(&chunks, &track)) {
            return false;
        }
    }
    *count = chunks.count;

    return true;
}

/* A number of seven bits a byte, the last one with its top bit clear; false past the track's end.
 */
static bool read_number(MidiTrack *track, uint32_t *number)
{
    uint8_t byte;

    *number = 0;
    do {
        if (track->at == track->end) {
            return false;
        }
        byte = *track->at++;
        *number = *number << 7 | (byte & 0x7FU);
    } while ((byte & 0x80U) != 0);

    return true;
}

/* The wait before the track's next event; false where no event can follow it. */
static bool read_wait(MidiTrack *track)
{
    uint32_t wait;

    if (!read_number(track, &wait) || (uint32_t) (track->end - track->at) < EVENT_LEAST) {
        return false;
    }
    track->tick += wait;

    return true;
}

static bool rewind_track(MidiTrack *track)
{
    track->at = track->start;
    track->tick = 0;
    track->status = 0;
    track->ended = false;

    return read_wait(track);
}

/*
 * The track's next event, and the wait after it. False for one that no file
 * may hold, or that goes on past the track, which must have its end in it.
 */
static bool read_event(MidiTrack *track, TrackEvent *event)
{
    uint8_t byte = *track->at++;

    event->status = byte;
    if (byte < STATUS_FIRST) {
        event->status = track->status;
        event->first = byte;
    } else if (byte < SYSTEM_EXCLUSIVE) {
        track->status = byte;
        event->first = *track->at++;
    } else if (byte == STATUS_META) {
        event->first = *track->at++;
    } else if (byte != SYSTEM_EXCLUSIVE && byte != SYSTEM_PACKET) {
        return false;
    }
    if (event->status < STATUS_FIRST) {
        return false;
    }
    if (event->status < SYSTEM_EXCLUSIVE) {
        uint32_t kind = event->status & 0xF0U;

        event->second = kind == 0xC0U || kind == 0xD0U ? 0 : *track->at++;
    } else {
        if (!read_number(track, &event->length) ||
            event->length > (uint32_t) (track->end - track->at)) {
            return false;
        }
        event->bytes = track->at;
        track->at += event->length;
    }
    track->ended = event->status == STATUS_META && event->first == META_END;

    return track->ended || read_wait(track);
}

static bool is_meta(const TrackEvent *event, uint8_t kind)
{
    return event->status == STATUS_META && event->first == kind;
}

static bool is_mark(const TrackEvent *event)
{
    return is_meta(event, META_OWN) && event->length == sizeof(windows_mark) &&
           event->bytes[0] == windows_mark[0] && event->bytes[1] == windows_mark[1] &&
           event->bytes[2] == windows_mark[2];
}

void midi_song_rewind(MidiSong *song)
{
    for (uint32_t i = 0; i < song->track_count; i++) {
        (void) rewind_track(&song->tracks[i]);
    }
    song->sent = 0;
}

/* The track whose next event comes first, of two at one time the earlier track; NULL at the end. */
static MidiTrack *next_track(const MidiSong *song)
{
    MidiTrack *next = NULL;

    for (uint32_t i = 0; i < song->track_count; i++) {
        MidiTrack *track = &song->tracks[i];

        if (!track->ended && (next == NULL || track->tick < next->tick)) {
            next = track;
        }
    }

    return next;
}

/* Whether the synthesizer is sent the event (PROVISIONAL): other meta events only pass the time. */
static bool is_sent(const MidiSong *song, const TrackEvent *event)
{
    if (event->status < SYSTEM_EXCLUSIVE) {
        return (song->channels >> (event->status & 0x0FU) & 1U) != 0;
    }

    return event->status != STATUS_META || event->first == META_TEMPO;
}

void midi_song_next(MidiSong *song, MidiEvent *event)
{
    MidiTrack *track;

    while ((track = next_track(song)) != NULL) {
        TrackEvent read;

        event->tick = track->tick;
        if (!read_event(track, &read)) {
            /* Only where the file's bytes have changed since it was opened. */
            track->ended = true;
            continue;
        }
        if (!is_sent(song, &read)) {
            continue;
        }
        song->sent = event->tick;
        if (is_meta(&read, META_TEMPO)) {
            event->kind = MidiEventTempo;
            event->value = big_endian(read.bytes, TEMPO_SIZE);
            /* No tempo at all leaves the one there was. */
            if (event->value != 0) {
                return;
            }
        } else if (read.status < SYSTEM_EXCLUSIVE) {
            event->kind = MidiEventMessage;
            event->value =
                read.status | (read.first & 0x7FU) << 8 | (uint32_t) (read.second & 0x7FU) << 16;
            /* The base arrangement has its drums on its last channel. */
            if (song->channels == MIDI_SONG_BASE_CHANNELS && (read.status & 0x0FU) == BASE_DRUMS) {
                event->value = (event->value & ~0x0FU) | GENERAL_DRUMS;
            }
            return;
        }
    }
    event->kind = MidiEventEnd;
    event->tick = song->sent;
    event->value = 0;
}

/* Ticks a quarter note, or frames a second, negative, and ticks a frame. */
static bool read_division(MidiSong *song, uint32_t division)
{
    song->frames = 0;
    song->division = division;
    if ((division & 0x8000U) != 0) {
        uint32_t frames = 0x100U - (division >> 8);

        if (frames != 24U && frames != 25U && frames != 29U && frames != 30U) {
            return false;
        }
        song->frames = frames;
        song->division = (frames == 29U ? 30U : frames) * (division & 0xFFU);
    }

    return song->division != 0;
}

/* The last text of a kind in the order of time, and of two at one time the later track's. */
static void keep_text(MidiText *kept, const TrackEvent *event, uint8_t kind, uint32_t tick)
{
    if (is_meta(event, kind) && tick >= kept->tick) {
        kept->text = event->bytes;
        kept->length = event->length;
        kept->tick = tick;
    }
}

bool midi_song_open(MidiSong *song, const uint8_t *bytes, uint32_t size, MidiTrack *tracks)
{
    static const MidiText none = {NULL, 0, 0};
    Chunks chunks;
    uint32_t used = 0;
    bool marked = false;

    if (!read_header(bytes, size, &chunks) || !read_division(song, chunks.division)) {
        return false;
    }
    song->tracks = tracks;
    song->track_count = chunks.count;
    song->length = 0;
    song->copyright = none;
    song->name = none;
    for (uint32_t i = 0; i < chunks.count; i++) {
        MidiTrack *track = &tracks[i];

        if (!read_track(&chunks, track) || !rewind_track(track)) {
            return false;
        }
        while (!track->ended) {
            TrackEvent event;
            uint32_t tick = track->tick;

            if (!read_event(track, &event) ||
                (is_meta(&event, META_TEMPO) && event.length != TEMPO_SIZE)) {
                return false;
            }
            if (!track->ended && tick > song->length) {
                song->length = tick;
            }
            keep_text(&song->copyright, &event, META_COPYRIGHT, tick);
            keep_text(&song->name, &event, META_NAME, tick);
            marked = marked || is_mark(&event);
            /* F0h counts for no channel, F7h for the eighth (PROVISIONAL). */
            if (event.status != SYSTEM_EXCLUSIVE) {
                used |= 1U << (event.status & 0x0FU);
            }
        }
    }
    song->channels = MIDI_SONG_ALL_CHANNELS;
    if (marked) {
        song->channels = (used & MIDI_SONG_GENERAL_CHANNELS) != 0 ? MIDI_SONG_GENERAL_CHANNELS
                                                                  : MIDI_SONG_BASE_CHANNELS;
    }
    midi_song_rewind(song);

    return true;
}

/* A 64-bit division, bit by bit: the program is linked with no helper for one. */
static uint64_t divide(uint64_t number, uint32_t by)
{
    uint64_t answer = 0;
    uint64_t rest = 0;

    for (uint32_t bit = 0; bit < 64U; bit++) {
        rest = rest << 1 | number >> 63;
        number <<= 1;
        answer <<= 1;
        if (rest >= by) {
            rest -= by;
            answer |= 1U;
        }
    }

    return answer;
}

/* @p value times @p by over @p over, to the nearest. */
static uint32_t scale(uint32_t value, uint32_t by, uint32_t over)
{
    return (uint32_t) divide((uint64_t) value * by + over / 2U, over);
}

/* What the song's division divides, in microseconds. */
static uint32_t beat(const MidiSong *song, uint32_t tempo)
{
    return song->frames == 0 ? tempo : MICROSECONDS;
}

void midi_clock_start(MidiClock *clock, uint32_t tick, uint32_t tempo)
{
    clock->run = 0;
    clock->tick = tick;
    clock->tempo = tempo;
}

void midi_clock_run(MidiClock *clock, const MidiSong *song, uint32_t tick)
{
    if (tick > clock->tick) {
        clock->run += (uint64_t) (tick - clock->tick) * beat(song, clock->tempo);
        clock->tick = tick;
    }
}

uint32_t midi_clock_time(const MidiClock *clock, const MidiSong *song)
{
    return (uint32_t) divide(clock->run, song->division * MILLISECONDS);
}

uint32_t midi_clock_tick(const MidiClock *clock, const MidiSong *song, uint32_t milliseconds)
{
    uint64_t until = (uint64_t) milliseconds * (song->division * MILLISECONDS);

    if (until <= clock->run) {
        return clock->tick;
    }

    return clock->tick + (uint32_t) divide(until - clock->run, beat(song, clock->tempo));
}

static uint32_t time_in(const MidiSong *song, const Stretch *stretch, uint32_t tick)
{
    return stretch->milliseconds +
           scale(tick - stretch->tick, stretch->tempo, song->division * MILLISECONDS);
}

/*
 * The stretch that a tick is in, or a time if that comes first. Where each
 * begins is kept in whole milliseconds, so the rounding of each adds to those
 * after it; a tempo said again begins none.
 */
static Stretch stretch_at(MidiSong *song, uint32_t tick, uint32_t milliseconds)
{
    Stretch stretch = {0, 0, MIDI_SONG_TEMPO};
    uint32_t said = 0;
    MidiEvent event;

    midi_song_rewind(song);
    for (;;) {
        midi_song_next(song, &event);
        if (event.kind == MidiEventEnd || event.tick > tick) {
            return stretch;
        }
        if (event.kind == MidiEventTempo && event.value != said) {
            uint32_t begins = time_in(song, &stretch, event.tick);

            if (begins > milliseconds) {
                return stretch;
            }
            stretch.tick = event.tick;
            stretch.milliseconds = begins;
            stretch.tempo = event.value;
            said = event.value;
        }
    }
}

uint32_t midi_song_tempo(MidiSong *song, uint32_t tick)
{
    return stretch_at(song, tick, UINT32_MAX).tempo;
}

uint32_t midi_song_time(MidiSong *song, uint32_t tick)
{
    if (song->frames != 0) {
        return scale(tick, MILLISECONDS, song->division);
    }

    Stretch stretch = stretch_at(song, tick, UINT32_MAX);

    return time_in(song, &stretch, tick);
}

uint32_t midi_song_tick(MidiSong *song, uint32_t milliseconds)
{
    if (song->frames != 0) {
        return scale(milliseconds, song->division, MILLISECONDS);
    }

    Stretch stretch = stretch_at(song, UINT32_MAX, milliseconds);

    return stretch.tick +
           scale(milliseconds - stretch.milliseconds, song->division * MILLISECONDS, stretch.tempo);
}

/* @p value times @p by over @p over, cut. */
static uint32_t part_of(uint32_t value, uint32_t by, uint32_t over)
{
    return (uint32_t) divide((uint64_t) value * by, over);
}

static uint32_t frames_a_second(uint32_t format)
{
    return format == MIDI_FORMAT_FRAMES_24 ? 24U : format == MIDI_FORMAT_FRAMES_25 ? 25U : 30U;
}

static uint32_t to_frames(uint32_t milliseconds, uint32_t format)
{
    uint32_t rate = frames_a_second(format);
    uint32_t frame;

    if (format == MIDI_FORMAT_FRAMES_DROP) {
        frame = part_of(milliseconds, DROP_FRAMES, DROP_FRAMES_OVER * MILLISECONDS);

        uint32_t tens = frame / DROP_FRAMES_TEN_MINUTES;
        uint32_t rest = frame % DROP_FRAMES_TEN_MINUTES;

        frame += tens * 18U + (rest < 2U ? 0 : (rest - 2U) / DROP_FRAMES_A_MINUTE * 2U);
    } else {
        frame = part_of(milliseconds, rate, MILLISECONDS);
    }

    uint32_t seconds = frame / rate;

    return (seconds / 3600U & 0xFFU) | seconds / 60U % 60U << 8 | seconds % 60U << 16 |
           frame % rate << 24;
}

static uint32_t from_frames(uint32_t value, uint32_t format)
{
    uint32_t rate = frames_a_second(format);
    uint32_t minutes = (value & 0xFFU) * 60U + (value >> 8 & 0xFFU);
    uint32_t frames = (minutes * 60U + (value >> 16 & 0xFFU)) * rate + (value >> 24);

    if (format != MIDI_FORMAT_FRAMES_DROP) {
        return part_of(frames, MILLISECONDS, rate);
    }
    /* A number left out counts as the one before it. */
    if (minutes % 10U != 0 && (value >> 16 & 0xFFU) == 0 && value >> 24 < 2U) {
        frames = minutes * 60U * rate + 1U;
    }

    return part_of(frames - (minutes - minutes / 10U) * 2U, DROP_FRAMES_OVER * MILLISECONDS,
                   DROP_FRAMES);
}

uint32_t midi_song_to_format(MidiSong *song, uint32_t format, uint32_t tick)
{
    if (format == MIDI_FORMAT_SONG_POINTER) {
        return part_of(tick, SONG_POINTERS, song->division);
    }

    uint32_t milliseconds = midi_song_time(song, tick);

    return format == MIDI_FORMAT_MILLISECONDS ? milliseconds : to_frames(milliseconds, format);
}

uint32_t midi_song_from_format(MidiSong *song, uint32_t format, uint32_t value)
{
    if (format == MIDI_FORMAT_SONG_POINTER) {
        return part_of(value, song->division, SONG_POINTERS);
    }

    return midi_song_tick(song,
                          format == MIDI_FORMAT_MILLISECONDS ? value : from_frames(value, format));
}
