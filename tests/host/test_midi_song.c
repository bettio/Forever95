/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The MIDI files' reader (ADR-731), over files written here byte by byte. The
 * rules are meant to be Windows 95's (PROVISIONAL): what it refuses, which
 * arrangement of a file marked for Windows it plays, where a song ends and how
 * its milliseconds are rounded.
 */

#include "../../programs/winmm/midi_song.h"
#include "host_test.h"

#include <stdlib.h>
#include <string.h>

#define FILE_MOST 1024U
#define TRACKS_MOST 4U

/* A quarter note of half a second has 100 ticks: 5 milliseconds each. */
#define DIVISION 100U

#define MARK "\xFF\x7F\x03\x00\x00\x41"

typedef struct
{
    uint8_t bytes[FILE_MOST];
    uint32_t size;
    uint32_t track_at;
} SongFile;

static MidiTrack tracks[TRACKS_MOST];

static void add(SongFile *file, const void *bytes, uint32_t count)
{
    memcpy(file->bytes + file->size, bytes, count);
    file->size += count;
}

#define ADD(file, bytes) add(file, bytes, sizeof(bytes) - 1U)

static void start_file(SongFile *file, uint32_t count, uint32_t division)
{
    ADD(file, "MThd\x00\x00\x00\x06\x00\x01\x00");
    add(file, &(uint8_t) {(uint8_t) count}, 1);
    add(file, &(uint8_t) {(uint8_t) (division >> 8)}, 1);
    add(file, &(uint8_t) {(uint8_t) division}, 1);
}

static void start_track(SongFile *file)
{
    ADD(file, "MTrk\x00\x00\x00\x00");
    file->track_at = file->size;
}

/* The chunk's length is what has been added since its start. */
static void close_track(SongFile *file)
{
    uint32_t length = file->size - file->track_at;

    file->bytes[file->track_at - 2] = (uint8_t) (length >> 8);
    file->bytes[file->track_at - 1] = (uint8_t) length;
}

static void end_track(SongFile *file)
{
    ADD(file, "\x00\xFF\x2F\x00");
    close_track(file);
}

/* A file of one track with the events given, and its end. */
static SongFile one_track(uint32_t division, const char *events, uint32_t count)
{
    SongFile file = {{0}, 0, 0};

    start_file(&file, 1, division);
    start_track(&file);
    add(&file, events, count);
    end_track(&file);

    return file;
}

#define ONE_TRACK(division, events) one_track(division, events, sizeof(events) - 1U)

static bool opens(MidiSong *song, const SongFile *file)
{
    uint32_t count = 0;

    return midi_song_tracks(file->bytes, file->size, &count) && count <= TRACKS_MOST &&
           midi_song_open(song, file->bytes, file->size, tracks);
}

static MidiSong opened(const SongFile *file)
{
    MidiSong song;

    memset(&song, 0, sizeof(song));
    host_expect("a song", opens(&song, file));

    return song;
}

static void expect_event(MidiSong *song, const char *what, midi_event_t kind, uint32_t tick,
                         uint32_t value)
{
    MidiEvent event;

    midi_song_next(song, &event);
    host_expect(what, event.kind == kind);
    host_expect_u32(what, event.tick, tick);
    host_expect_u32(what, event.value, value);
}

static void expect_message(MidiSong *song, const char *what, uint32_t tick, uint32_t value)
{
    expect_event(song, what, MidiEventMessage, tick, value);
}

static void expect_end(MidiSong *song, const char *what, uint32_t tick)
{
    expect_event(song, what, MidiEventEnd, tick, 0);
}

static void test_events(void)
{
    SongFile file =
        ONE_TRACK(DIVISION, "\x00\xFF\x51\x03\x03\x0D\x40" /* 200,000 microseconds a quarter. */
                            "\x00\xC3\x05"                 /* One byte of data, */
                            "\x00\xD3\x11"                 /* as here. */
                            "\x0A\x92\x3C\x64"             /* A note, */
                            "\x00\x40\x64"                 /* one that leaves its status out, */
                            "\x00\xFF\x01\x02hi"           /* a text, */
                            "\x00\xF0\x03\x7E\x7F\xF7"     /* the system's own, */
                            "\x00\x43\x64"                 /* and still that status. */
                            "\x81\x48\xB2\x07\x50"         /* 200 ticks on, in two bytes. */
                            "\x05\x82\x3C\x00"
                            "\x05\xE2\xFF\x80" /* Data is seven bits. */
                            "\x00\xA2\x3C\x01"
                            "\x00\x80\x3E\x40" /* The lowest status there is. */
                            "\x00\x40\x40");
    MidiSong song = opened(&file);

    host_expect_u32("its ticks", song.division, DIVISION);
    host_expect_u32("no frames", song.frames, 0);
    host_expect_u32("one track", song.track_count, 1);
    host_expect_u32("its length", song.length, 220);
    host_expect_u32("every channel", song.channels, MIDI_SONG_ALL_CHANNELS);
    for (uint32_t round = 0; round < 2U; round++) {
        expect_event(&song, "the tempo", MidiEventTempo, 0, 200000);
        expect_message(&song, "a program", 0, 0x05C3);
        expect_message(&song, "a pressure", 0, 0x11D3);
        expect_message(&song, "a note", 10, 0x643C92);
        expect_message(&song, "another", 10, 0x644092);
        expect_message(&song, "a third past a text", 10, 0x644392);
        expect_message(&song, "a volume", 210, 0x5007B2);
        expect_message(&song, "a note's end", 215, 0x3C82);
        expect_message(&song, "a wheel", 220, 0x007FE2);
        expect_message(&song, "a key's pressure", 220, 0x013CA2);
        expect_message(&song, "a note's end on channel 1", 220, 0x403E80);
        expect_message(&song, "and one that leaves that out", 220, 0x404080);
        expect_end(&song, "the end", 220);
        expect_end(&song, "and again", 220);
        midi_song_rewind(&song);
    }
}

static void test_numbers(void)
{
    SongFile file = ONE_TRACK(DIVISION, "\x80\x80\x80\x80\x80\x07\x90\x3C\x64"
                                        "\x00\xFF\x01\x80\x80\x80\x80\x80\x03"
                                        "abc\x01\x3C\x00");
    MidiSong song = opened(&file);

    expect_message(&song, "a wait of six bytes", 7, 0x643C90);
    expect_message(&song, "and past a length of six", 8, 0x003C90);
    file = ONE_TRACK(DIVISION, "\x8F\xFF\xFF\xFF\x7F\x90\x3C\x64");
    song = opened(&file);
    expect_message(&song, "a wait of 32 bits", 0xFFFFFFFF, 0x643C90);
}

/* Where a song ends: at the last event that is sent. Its length counts the others too. */
static void test_end(void)
{
    SongFile file = ONE_TRACK(DIVISION, "\x05\x90\x3C\x64\x07\xFF\x01\x01x");
    MidiSong song = opened(&file);

    host_expect_u32("a text counts in the length", song.length, 12);
    expect_message(&song, "the only note", 5, 0x643C90);
    expect_end(&song, "a text is not waited for", 5);

    file = ONE_TRACK(DIVISION, "\x05\x90\x3C\x64\x07\xF0\x01\xF7");
    song = opened(&file);
    expect_message(&song, "the only note", 5, 0x643C90);
    expect_end(&song, "a system exclusive event is", 12);

    file = ONE_TRACK(DIVISION, "\x00" MARK "\x05\x9A\x3C\x64\x07\xF0\x01\xF7");
    song = opened(&file);
    expect_message(&song, "the base arrangement's only note", 5, 0x643C9A);
    expect_end(&song, "whichever channels play", 12);

    file = ONE_TRACK(DIVISION, "\x05\x90\x3C\x64\x07\xF7\x01\x40");
    song = opened(&file);
    expect_message(&song, "the only note", 5, 0x643C90);
    expect_end(&song, "and so is a packet", 12);

    file = ONE_TRACK(DIVISION, "\x05\x90\x3C\x64\x07\xFF\x51\x03\x00\x00\x00");
    song = opened(&file);
    expect_message(&song, "the only note", 5, 0x643C90);
    expect_end(&song, "a tempo of nothing is none, but it is waited for", 12);

    file = (SongFile) {{0}, 0, 0};
    start_file(&file, 1, DIVISION);
    start_track(&file);
    ADD(&file, "\x05\x90\x3C\x64\x60\xFF\x2F\x00");
    close_track(&file);
    song = opened(&file);
    host_expect_u32("the wait before the end is not in the length", song.length, 5);
    expect_message(&song, "the only note", 5, 0x643C90);
    expect_end(&song, "nor waited for", 5);

    file = (SongFile) {{0}, 0, 0};
    start_file(&file, 1, DIVISION);
    start_track(&file);
    ADD(&file, "\x05\x90\x3C\x64\x00\xFF\x2F\x01x\x60\x90\x3E\x64\x00\xF4");
    close_track(&file);
    song = opened(&file);
    host_expect_u32("what a track holds past its end is not looked at", song.length, 5);
    expect_message(&song, "the only note", 5, 0x643C90);
    expect_end(&song, "and not played", 5);
}

static void test_tracks(void)
{
    SongFile file = {{0}, 0, 0};
    MidiSong song;
    uint32_t count = 9;

    start_file(&file, 2, DIVISION);
    start_track(&file);
    ADD(&file, "\x00\x90\x3C\x64\x14\x3C\x00");
    end_track(&file);
    start_track(&file);
    ADD(&file, "\x0A\x91\x30\x64\x0A\x30\x00\x0A\x31\x64");
    end_track(&file);
    ADD(&file, "XFIR\x00\x00\x01"); /* Past the last track nothing counts. */
    host_expect("the header's count", midi_song_tracks(file.bytes, file.size, &count));
    host_expect_u32("of two", count, 2);
    memset(tracks, 0xA5, sizeof(tracks));
    song = opened(&file);
    host_expect_u32("as long as its longest", song.length, 30);
    expect_message(&song, "the first track's", 0, 0x643C90);
    expect_message(&song, "the second's between", 10, 0x643091);
    expect_message(&song, "together, the first track's first", 20, 0x003C90);
    expect_message(&song, "then the second's", 20, 0x003091);
    expect_message(&song, "the second's last", 30, 0x643191);
    expect_end(&song, "the end", 30);
    host_expect("no more room taken than two tracks'",
                memcmp(&tracks[2], &tracks[3], sizeof(tracks[2])) == 0);

    file.bytes[11] = 0;
    host_expect("a file of no tracks", midi_song_tracks(file.bytes, file.size, &count));
    host_expect_u32("none", count, 0);
    song = opened(&file);
    host_expect_u32("has no length", song.length, 0);
    expect_end(&song, "and ends where it starts", 0);
}

/* What a file marked for Windows plays, and what makes it one. */
static void test_arrangements(void)
{
    static const struct
    {
        const char *what;
        const char *events;
        uint32_t size;
        uint32_t channels;
    } files[] = {
#define EVENTS(bytes) bytes, sizeof(bytes) - 1U
        {"a note on channel 1", EVENTS("\x00" MARK "\x00\x90\x3C\x64\x00\x9A\x3D\x64"),
         MIDI_SONG_GENERAL_CHANNELS},
        {"a note on channel 10 alone", EVENTS("\x00" MARK "\x00\x99\x23\x64\x00\x9A\x3D\x64"),
         MIDI_SONG_GENERAL_CHANNELS},
        {"a volume on channel 4 alone", EVENTS("\x00" MARK "\x00\xB3\x07\x64\x00\x9A\x3D\x64"),
         MIDI_SONG_GENERAL_CHANNELS},
        {"a mark past the start, and past the notes",
         EVENTS("\x00\x90\x3C\x64\x00\x9A\x3D\x64\x05" MARK), MIDI_SONG_GENERAL_CHANNELS},
        {"a system exclusive packet", EVENTS("\x00" MARK "\x00\x9A\x3D\x64\x00\xF7\x01\x40"),
         MIDI_SONG_GENERAL_CHANNELS},
        {"a system exclusive event", EVENTS("\x00" MARK "\x00\x9A\x3D\x64\x00\xF0\x01\x40"),
         MIDI_SONG_BASE_CHANNELS},
        {"channel 11 alone", EVENTS("\x00" MARK "\x00\x9A\x3D\x64"), MIDI_SONG_BASE_CHANNELS},
        {"channel 16 alone", EVENTS("\x00" MARK "\x00\x9F\x3D\x64"), MIDI_SONG_BASE_CHANNELS},
        {"a mark and no more", EVENTS("\x00" MARK), MIDI_SONG_BASE_CHANNELS},
        {"no mark", EVENTS("\x00\x9A\x3D\x64"), MIDI_SONG_ALL_CHANNELS},
        {"another first byte", EVENTS("\x00\xFF\x7F\x03\x01\x00\x41\x00\x9A\x3D\x64"),
         MIDI_SONG_ALL_CHANNELS},
        {"another second byte", EVENTS("\x00\xFF\x7F\x03\x00\x01\x41\x00\x9A\x3D\x64"),
         MIDI_SONG_ALL_CHANNELS},
        {"another third byte", EVENTS("\x00\xFF\x7F\x03\x00\x00\x42\x00\x9A\x3D\x64"),
         MIDI_SONG_ALL_CHANNELS},
        {"a longer one", EVENTS("\x00\xFF\x7F\x04\x00\x00\x41\x00\x00\x9A\x3D\x64"),
         MIDI_SONG_ALL_CHANNELS},
        {"another kind of event", EVENTS("\x00\xFF\x7E\x03\x00\x00\x41\x00\x9A\x3D\x64"),
         MIDI_SONG_ALL_CHANNELS},
        {"no meta event", EVENTS("\x00\xF0\x03\x00\x00\x41\x00\x9A\x3D\x64"),
         MIDI_SONG_ALL_CHANNELS},
#undef EVENTS
    };
    SongFile file;
    MidiSong song;

    for (uint32_t i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        file = one_track(DIVISION, files[i].events, files[i].size);
        song = opened(&file);
        host_expect_u32(files[i].what, song.channels, files[i].channels);
    }

    file = ONE_TRACK(DIVISION, "\x00" MARK "\x01\x90\x3C\x64\x01\x99\x23\x64"
                               "\x01\x9A\x3D\x64\x01\x9F\x24\x64");
    song = opened(&file);
    expect_message(&song, "channel 1", 1, 0x643C90);
    expect_message(&song, "channel 10", 2, 0x642399);
    expect_end(&song, "and none of the base one's, nor their time", 2);
    host_expect_u32("which is in the length", song.length, 4);

    file = ONE_TRACK(DIVISION, "\x00" MARK "\x01\x9A\x3D\x64\x01\x9F\x24\x64\x01\xCF\x05");
    song = opened(&file);
    expect_message(&song, "channel 11", 1, 0x643D9A);
    expect_message(&song, "channel 16's drums on channel 10", 2, 0x642499);
    expect_message(&song, "and all else of theirs", 3, 0x05C9);
    expect_end(&song, "and its end", 3);

    file = ONE_TRACK(DIVISION, "\x00\x9F\x24\x64");
    song = opened(&file);
    expect_message(&song, "an unmarked file's channel 16 is itself", 0, 0x64249F);
}

/* Milliseconds as Windows 95 tells them: each stretch of one tempo to the nearest. */
static void test_times(void)
{
    SongFile file = ONE_TRACK(DIVISION, "\x64\xFF\x51\x03\x03\x0D\x40\x81\x48\x90\x3C\x64");
    MidiSong song = opened(&file);

    host_expect_u32("120 a minute until the tempo", midi_song_tempo(&song, 99), MIDI_SONG_TEMPO);
    host_expect_u32("the new one from its tick on", midi_song_tempo(&song, 100), 200000);
    host_expect_u32("the start", midi_song_time(&song, 0), 0);
    host_expect_u32("before the change", midi_song_time(&song, 50), 250);
    host_expect_u32("at it", midi_song_time(&song, 100), 500);
    host_expect_u32("after it", midi_song_time(&song, 150), 600);
    host_expect_u32("the end", midi_song_time(&song, 300), 900);
    host_expect_u32("the first tick", midi_song_tick(&song, 0), 0);
    host_expect_u32("a tick's own time", midi_song_tick(&song, 250), 50);
    host_expect_u32("nearer to it than to the next", midi_song_tick(&song, 252), 50);
    host_expect_u32("nearer to the next", midi_song_tick(&song, 253), 51);
    host_expect_u32("at the change", midi_song_tick(&song, 500), 100);
    host_expect_u32("halfway is the next one's", midi_song_tick(&song, 601), 151);
    host_expect_u32("past the end", midi_song_tick(&song, 1000), 350);

    /* Seven ticks a quarter note, each a little under 43 milliseconds: 128.14 by the third. */
    file = ONE_TRACK(7, "\x00\xFF\x51\x03\x04\x93\xE0\x01\xFF\x51\x03\x04\x8F\xF8"
                        "\x01\xFF\x51\x03\x04\x8C\x10\x01\x90\x3C\x64");
    song = opened(&file);
    host_expect_u32("every change rounds", midi_song_time(&song, 3), 129);
    file = ONE_TRACK(7, "\x00\xFF\x51\x03\x07\xA1\x20\x01\xFF\x51\x03\x07\xA1\x20"
                        "\x01\xFF\x51\x03\x07\xA1\x20\x01\xFF\x51\x03\x07\xA1\x20");
    song = opened(&file);
    host_expect_u32("a tempo said again does not", midi_song_time(&song, 3), 214);
    file = ONE_TRACK(7, "\x01\xFF\x51\x03\x07\xA1\x20\x01\x90\x3C\x64");
    song = opened(&file);
    host_expect_u32("the first one does, whatever it says", midi_song_time(&song, 2), 142);

    /* Two ticks a millisecond: the change is at the first one's half, so by then it is one. */
    file = ONE_TRACK(1000, "\x01\xFF\x51\x03\x06\x1A\x80\x64\x90\x3C\x64");
    song = opened(&file);
    host_expect_u32("a time that two tempos share is the later one's", midi_song_tick(&song, 1), 1);
    file = ONE_TRACK(DIVISION, "\x00\xFF\x51\x03\x00\x00\x01");
    song = opened(&file);
    host_expect_u32("the shortest tempo there is", midi_song_tempo(&song, 0), 1);

    /* A tempo that only the second track has, and a time past 32 bits of microseconds. */
    file = (SongFile) {{0}, 0, 0};
    start_file(&file, 2, 1);
    start_track(&file);
    ADD(&file, "\x8C\x9A\x40\x90\x3C\x64");
    end_track(&file);
    start_track(&file);
    ADD(&file, "\x00\xFF\x51\x03\xFF\xFF\xFF");
    end_track(&file);
    song = opened(&file);
    host_expect_u32("39 days", midi_song_time(&song, 200000), 3355443000U);
    host_expect_u32("and back", midi_song_tick(&song, 3355443000U), 200000);
}

static void test_clock(void)
{
    /* Three ticks a quarter note of a third of a second: nothing is lost to rounding. */
    SongFile file = ONE_TRACK(3, "\x00\xFF\x51\x03\x05\x16\x15\xBF\x40\x90\x3C\x64");
    MidiSong song = opened(&file);
    MidiClock clock;

    midi_clock_start(&clock, 10, 333333);
    host_expect_u32("a clock starts at 0", midi_clock_time(&clock, &song), 0);
    midi_clock_run(&clock, &song, 11);
    host_expect_u32("not yet 112 milliseconds", midi_clock_time(&clock, &song), 111);
    for (uint32_t tick = 12; tick <= 10U + 8128U; tick++) {
        midi_clock_run(&clock, &song, tick);
    }
    host_expect_u32("8128 ticks of 111,111 microseconds", midi_clock_time(&clock, &song), 903110);
    midi_clock_run(&clock, &song, 5);
    host_expect_u32("no clock runs back", midi_clock_time(&clock, &song), 903110);
    host_expect_u32("nor its tick", clock.tick, 8138);
    clock.tempo = 3000;
    midi_clock_run(&clock, &song, 8139);
    host_expect_u32("another tempo from here on", midi_clock_time(&clock, &song), 903111);

    midi_clock_start(&clock, 100, 300000);
    host_expect_u32("the tick by a time", midi_clock_tick(&clock, &song, 99), 100);
    host_expect_u32("the next one", midi_clock_tick(&clock, &song, 100), 101);
    midi_clock_run(&clock, &song, 104);
    host_expect_u32("a time gone by is this tick", midi_clock_tick(&clock, &song, 399), 104);
    host_expect_u32("as is its own", midi_clock_tick(&clock, &song, 400), 104);
    host_expect_u32("and a time to come", midi_clock_tick(&clock, &song, 4000), 140);

    midi_clock_start(&clock, 0, 0xFFFFFF);
    midi_clock_run(&clock, &song, 0x80000);
    host_expect_u32("34 days", midi_clock_time(&clock, &song), 2932030832U);
}

/* A file of frames counts its ticks by the second, whatever its tempo. */
static void test_film_time(void)
{
    static const struct
    {
        uint32_t division;
        uint32_t frames;
        uint32_t ticks;
    } files[] = {{0xE828U, 24, 960}, {0xE728U, 25, 1000}, {0xE304U, 29, 120}, {0xE204U, 30, 120}};
    static const char events[] = "\x0A\xFF\x51\x03\x03\x0D\x40\x00\x90\x3C\x64";

    for (uint32_t i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        SongFile file = one_track(files[i].division, events, sizeof(events) - 1U);
        MidiSong song = opened(&file);
        MidiClock clock;

        host_expect_u32("frames a second", song.frames, files[i].frames);
        host_expect_u32("ticks a second", song.division, files[i].ticks);
        host_expect_u32("a second's ticks", midi_song_time(&song, files[i].ticks), 1000);
        host_expect_u32("three seconds", midi_song_tick(&song, 3000), 3U * files[i].ticks);
        host_expect_u32("its tempo is told all the same", midi_song_tempo(&song, 10), 200000);
        midi_clock_start(&clock, 0, 200000);
        host_expect_u32("a clock's second", midi_clock_tick(&clock, &song, 1000), files[i].ticks);
        midi_clock_run(&clock, &song, files[i].ticks * 2U);
        host_expect_u32("two", midi_clock_time(&clock, &song), 2000);
    }
    for (uint32_t frames = 1; frames <= 128U; frames++) {
        SongFile file = one_track((0x100U - frames) << 8 | 4U, events, sizeof(events) - 1U);
        MidiSong song;

        host_expect("only the four rates of film and television",
                    opens(&song, &file) ==
                        (frames == 24U || frames == 25U || frames == 29U || frames == 30U));
    }
}

static void expect_refused(const char *what, const SongFile *file)
{
    MidiSong song;

    host_expect(what, !opens(&song, file));
}

/* Refused before any event is looked at. */
static void expect_no_song(const char *what, const SongFile *file)
{
    uint32_t count;

    host_expect(what, !midi_song_tracks(file->bytes, file->size, &count));
    expect_refused(what, file);
}

#define REFUSED(what, events)                                                                      \
    do {                                                                                           \
        SongFile refused = ONE_TRACK(DIVISION, events);                                            \
        expect_refused(what, &refused);                                                            \
    } while (0)

static void test_refused_events(void)
{
    static const char status[] = "\x07\x90\x3C\x64\x00\xF0\x00\x00\x3C\x00";

    for (uint32_t byte = 0xF1; byte < 0xFFU; byte++) {
        SongFile file = one_track(DIVISION, status, sizeof(status) - 1U);

        file.bytes[22U + 5U] = (uint8_t) byte;
        if (byte == 0xF7U) {
            (void) opened(&file);
        } else {
            expect_refused("a status no file has", &file);
        }
    }
    REFUSED("data with no status before it", "\x07\x3C\x64");
    REFUSED("nor one that a text gives", "\x00\xFF\x01\x01x\x07\x3C\x64");
    REFUSED("a tempo of two bytes", "\x00\xFF\x51\x02\x07\xA1");
    REFUSED("a tempo of four", "\x00\xFF\x51\x04\x07\xA1\x20\x00");
    REFUSED("a text longer than its track", "\x00\xFF\x01\x05x");
    REFUSED("though its first bytes could be events", "\x00\xFF\x01\x20\x90\x3C\x64");
    REFUSED("a text of 4 GB", "\x00\xFF\x01\x8F\xFF\xFF\xFF\x7Fx");
    REFUSED("a length that goes on past the track's end", "\x00\xFF\x01\x80\x80\x80");
}

static void test_refused_tracks(void)
{
    SongFile file = {{0}, 0, 0};

    start_file(&file, 1, DIVISION);
    start_track(&file);
    ADD(&file, "\x07\x90\x3C\x64");
    close_track(&file);
    ADD(&file, "\x00\xFF\x2F\x00");
    expect_refused("a track with no end, though one follows it", &file);
    file.size -= 4U;
    ADD(&file, "\x07");
    close_track(&file);
    expect_refused("nor after a wait", &file);
    ADD(&file, "\xFF\x2F");
    close_track(&file);
    expect_refused("nor with less than all of it", &file);
    ADD(&file, "\x80");
    close_track(&file);
    expect_refused("nor with a length that does not end", &file);
    file.bytes[file.size - 1U] = 0;
    (void) opened(&file);

    file = (SongFile) {{0}, 0, 0};
    start_file(&file, 1, DIVISION);
    start_track(&file);
    expect_refused("a track of nothing", &file);

    file = (SongFile) {{0}, 0, 0};
    start_file(&file, 2, DIVISION);
    start_track(&file);
    end_track(&file);
    expect_no_song("one track of two", &file);
    ADD(&file, "XFIR\x00\x00\x00\x00");
    start_track(&file);
    end_track(&file);
    expect_no_song("another chunk between them", &file);
}

static void test_refused_headers(void)
{
    static const char note[] = "\x07\x90\x3C\x64";
    SongFile file;
    MidiSong song;

    for (uint32_t at = 0; at < 4U; at++) {
        file = one_track(DIVISION, note, sizeof(note) - 1U);
        file.bytes[at]++;
        expect_no_song("not a MIDI file", &file);
        file = one_track(DIVISION, note, sizeof(note) - 1U);
        file.bytes[14U + at]++;
        expect_no_song("not a track", &file);
    }
    file = one_track(0, note, sizeof(note) - 1U);
    expect_refused("no ticks", &file);
    file = one_track(0xE700U, note, sizeof(note) - 1U);
    expect_refused("nor any a frame", &file);
    file = one_track(DIVISION, note, sizeof(note) - 1U);
    file.bytes[8] = 0x12;
    file.bytes[9] = 0x34;
    host_expect("any format", opens(&song, &file));
    file.bytes[10] = 1;
    expect_refused("256 tracks more than there are", &file);

    file = one_track(DIVISION, note, sizeof(note) - 1U);
    memmove(file.bytes + 16, file.bytes + 14, file.size - 14U);
    file.size += 2U;
    file.bytes[7] = 8;
    host_expect("a longer header", opens(&song, &file));
    file.bytes[6] = 1;
    expect_no_song("one longer than the file", &file);
    file.bytes[6] = 0;
    file.bytes[4] = 0xFF;
    expect_no_song("one of 4 GB", &file);

    file = one_track(DIVISION, note, sizeof(note) - 1U);
    memmove(file.bytes + 12, file.bytes + 14, file.size - 14U);
    file.size -= 2U;
    file.bytes[7] = 4;
    expect_no_song("a shorter one", &file);
}

/*
 * Cut anywhere, a file is refused, by its own size alone: the bytes cut off
 * still follow it in memory. Then the same with nothing after it.
 */
static void test_cut(void)
{
    SongFile file = {{0}, 0, 0};
    MidiSong song;

    start_file(&file, 2, DIVISION);
    start_track(&file);
    ADD(&file, "\x00\xFF\x51\x03\x03\x0D\x40\x81\x48\x90\x3C\x64\x07\xF0\x02\x01\x02");
    for (uint32_t i = 0; i < 100U; i++) {
        ADD(&file, "\x01\x3C\x64"); /* So that lengths take both of their low bytes. */
    }
    end_track(&file);
    start_track(&file);
    ADD(&file, "\x05" MARK "\x05\xC1\x07\x05\x91\x3C\x64");
    end_track(&file);
    host_expect("whole, it opens", opens(&song, &file));
    for (uint32_t size = 0; size < file.size; size++) {
        SongFile cut = file;
        uint8_t *bytes = malloc(size + 1U);
        uint32_t count = 0;

        cut.size = size;
        expect_refused("cut, it does not", &cut);
        if (bytes == NULL) {
            abort();
        }
        memcpy(bytes, file.bytes, size);
        host_expect("nor does it from memory of that size",
                    !midi_song_tracks(bytes, size, &count) ||
                        !midi_song_open(&song, bytes, size, tracks));
        free(bytes);
    }
}

/* A program can write over what WINMM read: the song goes wrong, and still ends. */
static void test_overwritten(void)
{
    SongFile file = ONE_TRACK(DIVISION, "\x05\x90\x3C\x64\x05\x3C\x00\x05\x3E\x64");
    MidiSong song = opened(&file);

    expect_message(&song, "a note", 5, 0x643C90);
    memset(file.bytes, 0xF4, sizeof(file.bytes));
    expect_end(&song, "the end, at the last one", 5);
}

#define TIME(hours, minutes, seconds, frames)                                                      \
    ((uint32_t) (hours) | (uint32_t) (minutes) << 8 | (uint32_t) (seconds) << 16 |                 \
     (uint32_t) (frames) << 24)

static void test_formats(void)
{
    static const struct
    {
        uint32_t format;
        uint32_t milliseconds;
        uint32_t value;
        /* What the value stands for: its frame's start, cut to a millisecond. */
        uint32_t back;
    } known[] = {
        {MIDI_FORMAT_MILLISECONDS, 1234, 1234, 1234},
        {MIDI_FORMAT_FRAMES_24, 3723500, TIME(1, 2, 3, 12), 3723500},
        {MIDI_FORMAT_FRAMES_25, 3723539, TIME(1, 2, 3, 13), 3723520},
        {MIDI_FORMAT_FRAMES_30, 3723999, TIME(1, 2, 3, 29), 3723966},
        {MIDI_FORMAT_FRAMES_24, 90000000, TIME(25, 0, 0, 0), 90000000},
        /* 1,800 frames have gone by after 60,060 milliseconds, and two numbers are left out. */
        {MIDI_FORMAT_FRAMES_DROP, 0, TIME(0, 0, 0, 0), 0},
        {MIDI_FORMAT_FRAMES_DROP, 34, TIME(0, 0, 0, 1), 33},
        {MIDI_FORMAT_FRAMES_DROP, 60060, TIME(0, 0, 59, 29), 60026},
        {MIDI_FORMAT_FRAMES_DROP, 60061, TIME(0, 1, 0, 2), 60060},
        {MIDI_FORMAT_FRAMES_DROP, 120053, TIME(0, 1, 59, 29), 120020},
        {MIDI_FORMAT_FRAMES_DROP, 120054, TIME(0, 2, 0, 2), 120053},
        /* The tenth minute leaves none out. */
        {MIDI_FORMAT_FRAMES_DROP, 599999, TIME(0, 9, 59, 29), 599966},
        {MIDI_FORMAT_FRAMES_DROP, 600000, TIME(0, 10, 0, 0), 600000},
        {MIDI_FORMAT_FRAMES_DROP, 660061, TIME(0, 11, 0, 2), 660060},
        {MIDI_FORMAT_FRAMES_DROP, 3600000, TIME(1, 0, 0, 0), 3600000},
    };
    SongFile file = ONE_TRACK(500, "\x01\x90\x3C\x64"); /* A tick a millisecond. */
    MidiSong song = opened(&file);

    for (uint32_t i = 0; i < sizeof(known) / sizeof(known[0]); i++) {
        host_expect_u32("a time in its format",
                        midi_song_to_format(&song, known[i].format, known[i].milliseconds),
                        known[i].value);
        host_expect_u32("and back", midi_song_from_format(&song, known[i].format, known[i].value),
                        known[i].back);
    }
    host_expect_u32("a number left out is the one before",
                    midi_song_from_format(&song, MIDI_FORMAT_FRAMES_DROP, TIME(0, 1, 0, 0)), 60026);
    host_expect_u32("the other too",
                    midi_song_from_format(&song, MIDI_FORMAT_FRAMES_DROP, TIME(0, 1, 0, 1)), 60026);
    host_expect_u32("none is in the tenth minute",
                    midi_song_from_format(&song, MIDI_FORMAT_FRAMES_DROP, TIME(0, 10, 0, 1)),
                    600033);
    host_expect_u32("nor in a minute's second one",
                    midi_song_from_format(&song, MIDI_FORMAT_FRAMES_DROP, TIME(0, 1, 1, 0)), 60994);
    host_expect_u32("nor in a minute's other seconds",
                    midi_song_from_format(&song, MIDI_FORMAT_FRAMES_DROP, TIME(0, 1, 1, 1)), 61027);

    file = ONE_TRACK(DIVISION, "\x01\x90\x3C\x64");
    song = opened(&file);
    host_expect_u32("sixteenth notes", midi_song_to_format(&song, MIDI_FORMAT_SONG_POINTER, 124),
                    4);
    host_expect_u32("the fifth", midi_song_to_format(&song, MIDI_FORMAT_SONG_POINTER, 125), 5);
    host_expect_u32("and back", midi_song_from_format(&song, MIDI_FORMAT_SONG_POINTER, 5), 125);
    file = ONE_TRACK(3, "\x01\x90\x3C\x64");
    song = opened(&file);
    host_expect_u32("a part of a tick is cut",
                    midi_song_from_format(&song, MIDI_FORMAT_SONG_POINTER, 3), 2);
}

static void expect_text(const char *what, const MidiText *text, const char *expected)
{
    host_expect_u32(what, text->length, (uint32_t) strlen(expected));
    host_expect(what, text->length == strlen(expected) &&
                          (text->length == 0 || memcmp(text->text, expected, text->length) == 0));
}

/* Every track's name is a text of the same kind, so the last one in time is the song's. */
static void test_texts(void)
{
    SongFile file = {{0}, 0, 0};
    MidiSong song;

    start_file(&file, 2, DIVISION);
    start_track(&file);
    ADD(&file, "\x00\xFF\x02\x04"
               "ours"
               "\x00\xFF\x03\x05"
               "first"
               "\x05\xFF\x03\x04"
               "late");
    end_track(&file);
    start_track(&file);
    ADD(&file, "\x04\xFF\x03\x06"
               "second"
               "\x00\xFF\x01\x04"
               "text");
    end_track(&file);
    song = opened(&file);
    expect_text("a copyright", &song.copyright, "ours");
    expect_text("the latest name", &song.name, "late");

    file = (SongFile) {{0}, 0, 0};
    start_file(&file, 2, DIVISION);
    start_track(&file);
    ADD(&file, "\x00\xFF\x03\x05"
               "first");
    end_track(&file);
    start_track(&file);
    ADD(&file, "\x00\xFF\x03\x06"
               "second");
    end_track(&file);
    song = opened(&file);
    expect_text("of two at one time the later track's", &song.name, "second");
    expect_text("and no copyright", &song.copyright, "");
}

void test_midi_song(void)
{
    test_events();
    test_numbers();
    test_end();
    test_tracks();
    test_arrangements();
    test_times();
    test_clock();
    test_film_time();
    test_refused_events();
    test_refused_tracks();
    test_refused_headers();
    test_cut();
    test_overwritten();
    test_formats();
    test_texts();
}
