/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What MCI and its sequencer answer (ADR-731), on a PC that has no FM chip. The
 * answers are meant to be Windows 95's (PROVISIONAL). What an open takes and
 * what it refuses, the devices' numbers and names, every item of a song's
 * status in every time format, its texts, seeks, settings and capabilities; and
 * the play, which finds no device. The program says each answer that is not the
 * one expected, and at the end how many it asked for.
 */

#include "app_answers.h"
#include "app_mci.h"

__declspec(dllimport) int __stdcall mciGetErrorStringA(unsigned long mcierr, char *pszText,
                                                       unsigned int cchText);

#define UNTOUCHED 0xEEEEEEEEUL

#define MCI_SPIN 0x080CU
#define MCI_STEP 0x080EU
#define MCI_RECORD 0x080FU
#define MCI_SAVE 0x0813U
#define MCI_CUE 0x0830U
#define MCI_LOAD 0x0850U
#define MCI_COPY 0x0852U
#define MCI_PASTE 0x0853U
#define MCI_DELETE 0x0856U

#define MCI_SEEK_TO_START 0x0100UL
#define MCI_SEEK_TO_END 0x0200UL
#define MCI_SET_DOOR_OPEN 0x0100UL
#define MCI_SET_DOOR_CLOSED 0x0200UL
#define MCI_SET_AUDIO 0x0800UL
#define MCI_SET_VIDEO 0x1000UL
#define MCI_SET_ON 0x2000UL
#define MCI_SEQ_SET_SLAVE 0x00040000UL
#define MCI_SEQ_SET_MASTER 0x00080000UL
#define MCI_SEQ_SET_OFFSET 0x01000000UL
#define MCI_SEQ_STATUS_SLAVE 0x4007UL
#define MCI_SEQ_STATUS_MASTER 0x4008UL
#define MCI_SEQ_FORMAT_SONGPTR 0x4001UL
#define MCI_INFO_PRODUCT 0x0100UL
#define MCI_INFO_FILE 0x0200UL
#define MCI_INFO_COPYRIGHT 0x1000UL
#define MCI_INFO_NAME 0x2000UL

/* A time of hours, minutes, seconds and frames, as the frames' formats have it. */
#define TIME(hours, minutes, seconds, frames)                                                      \
    ((hours) | (minutes) << 8 | (seconds) << 16 | (unsigned long) (frames) << 24)

/* A second and a half of nothing at 25 frames a second and 40 ticks a frame, in a RIFF file. */
static const unsigned char frames_song[] = {
    'R', 'I', 'F', 'F', 48, 0, 0, 0, 'R', 'M', 'I', 'D', 'd', 'a', 't', 'a', 35, 0, 0, 0,
    'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0xE7, 40,
    'M', 'T', 'r', 'k', 0, 0, 0, 13,
    0, 0x90, 60, 64, 0x8B, 0x5C, 0x80, 60, 64, 0, 0xFF, 0x2F, 0, 0,
};
/* A RIFF file of that form with no song in it. */
static const unsigned char no_data[] = {
    'R', 'I', 'F', 'F', 12, 0, 0, 0, 'R', 'M', 'I', 'D', 'd', 'i', 's', 'p', 0, 0, 0, 0,
};

/* One call, whose arguments the callee takes off the stack. */
static unsigned long mci(unsigned int device, unsigned int message, unsigned long flags,
                         void *parameters)
{
    unsigned long before = app_stack_pointer();
    unsigned long answer = mciSendCommandA(device, message, flags, (unsigned long) parameters);

    if (app_stack_pointer() != before) {
        others++;
    }

    return answer;
}

typedef struct
{
    const char *what;
    unsigned long flags;
    const char *type;
    const char *file;
    const char *alias;
    unsigned long answer;
    /* The device's number, or UNTOUCHED. */
    unsigned long device;
} Open;

static void open_all(const Open *opens, unsigned long count)
{
    for (unsigned long i = 0; i < count; i++) {
        const Open *open = &opens[i];
        MCI_OPEN_PARMSA parameters = {0, UNTOUCHED, open->type, open->file, open->alias};

        expect(open->what, mci(0, MCI_OPEN, open->flags, &parameters), open->answer);
        expect(open->what, parameters.wDeviceID, open->device);
    }
}

typedef struct
{
    const char *what;
    unsigned int message;
    unsigned long flags;
    /* The parameters after the window to tell. */
    unsigned long parameters[4];
    unsigned long answer;
    /* What the first of them is then. */
    unsigned long given;
} Command;

static void command_all(unsigned int device, const Command *commands, unsigned long count)
{
    for (unsigned long i = 0; i < count; i++) {
        const Command *command = &commands[i];
        unsigned long parameters[8];

        app_fill(parameters, 0, sizeof(parameters));
        for (unsigned long j = 0; j < 4; j++) {
            parameters[1 + j] = command->parameters[j];
        }
        expect(command->what, mci(device, command->message, command->flags, parameters),
               command->answer);
        expect(command->what, parameters[1], command->given);
    }
}

#define COUNT(table) (sizeof(table) / sizeof((table)[0]))

#define STATUS(what, item, given)                                                                  \
    {what, MCI_STATUS, MCI_STATUS_ITEM, {UNTOUCHED, item, 0, 0}, 0, given}
#define STATUS_REFUSED(what, flags, item, track, answer)                                           \
    {what, MCI_STATUS, flags, {UNTOUCHED, item, track, 0}, answer, UNTOUCHED}
#define SET_FORMAT(what, format, answer)                                                           \
    {what, MCI_SET, MCI_SET_TIME_FORMAT, {format, 0, 0, 0}, answer, format}
#define SET_TEMPO(what, tempo, answer)                                                             \
    {what, MCI_SET, MCI_SEQ_SET_TEMPO, {0, 0, tempo, 0}, answer, 0}
#define SET_PORT(what, port, answer)                                                               \
    {what, MCI_SET, MCI_SEQ_SET_PORT, {0, 0, 0, port}, answer, 0}
#define PLAIN(what, message, flags, answer) {what, message, flags, {0, 0, 0, 0}, answer, 0}
#define CAPABILITY(what, item, given)                                                              \
    {what, MCI_GETDEVCAPS, MCI_GETDEVCAPS_ITEM, {UNTOUCHED, item, 0, 0}, 0, given}

#define BY_FILE MCI_OPEN_ELEMENT
#define BY_TYPE MCI_OPEN_TYPE
#define BY_NUMBER (MCI_OPEN_TYPE | MCI_OPEN_TYPE_ID)
#define BY_BOTH (MCI_OPEN_TYPE | MCI_OPEN_ELEMENT)

static const Open refused[] = {
    {"an open of nothing", 0, 0, 0, 0, 273, UNTOUCHED},
    {"an alias alone", MCI_OPEN_ALIAS, 0, 0, "tune", 273, UNTOUCHED},
    {"a type with no driver here", BY_TYPE, "cdaudio", 0, 0, 306, UNTOUCHED},
    {"its case", BY_TYPE, "WaveAudio", 0, 0, 306, UNTOUCHED},
    {"a type that is none", BY_TYPE, "gramophone", 0, 0, 263, UNTOUCHED},
    {"a type at 0", BY_TYPE, 0, 0, 0, 263, UNTOUCHED},
    {"the CD player by number", BY_NUMBER, (const char *) 516, 0, 0, 306, UNTOUCHED},
    {"the first number", BY_NUMBER, (const char *) 513, 0, 0, 306, UNTOUCHED},
    {"the number before it", BY_NUMBER, (const char *) 512, 0, 0, 281, UNTOUCHED},
    {"the number after the last", BY_NUMBER, (const char *) 524, 0, 0, 281, UNTOUCHED},
    {"a second sequencer", BY_NUMBER, (const char *) 0x1020B, 0, 0, 263, UNTOUCHED},
    {"another type's file", BY_FILE, 0, "C:\\TUNE.WAV", 0, 306, UNTOUCHED},
    {"nobody's file", BY_FILE, 0, "C:\\TUNE.TXT", 0, 281, UNTOUCHED},
    {"a file with no extension", BY_FILE, 0, "C:\\TUNE", 0, 281, UNTOUCHED},
    {"a folder's extension", BY_FILE, 0, "C:\\A.MID\\TUNE", 0, 281, UNTOUCHED},
    {"a file at 0", BY_FILE, 0, 0, 0, 263, UNTOUCHED},
    {"an alias at 0", BY_FILE | MCI_OPEN_ALIAS, 0, SONG_FILE, 0, 263, UNTOUCHED},
    {"a file of no name", BY_BOTH, "sequencer", "", 0, 304, UNTOUCHED},
    {"a file that is not there", BY_FILE, 0, "C:\\NONE.MID", 0, 275, UNTOUCHED},
    {"a file that is no song", BY_FILE, 0, "C:\\BAD.MID", 0, 296, UNTOUCHED},
    {"an empty file", BY_FILE, 0, "C:\\EMPTY.MID", 0, 296, UNTOUCHED},
    {"a song cut short", BY_FILE, 0, "C:\\CUT.MID", 0, 296, UNTOUCHED},
    {"a RIFF file with no song", BY_FILE, 0, "C:\\NODATA.RMI", 0, 296, UNTOUCHED},
    {"every device's name", BY_BOTH, "sequencer", "All", 0, 265, UNTOUCHED},
    {"it as an alias", BY_FILE | MCI_OPEN_ALIAS, 0, SONG_FILE, "all", 289, UNTOUCHED},
    {"a flag of nobody's", BY_FILE | 0x800, 0, SONG_FILE, 0, 274, UNTOUCHED},
    {"a file to share", BY_FILE | MCI_OPEN_SHAREABLE, 0, SONG_FILE, 0, 274, UNTOUCHED},
};

static const Open opened[] = {
    {"the song", BY_FILE, 0, SONG_FILE, 0, 0, 1},
    {"it again", BY_FILE, 0, "c:\\tune.mid", 0, 265, UNTOUCHED},
    {"it again, called otherwise", BY_FILE | MCI_OPEN_ALIAS, 0, SONG_FILE, "second", 0, 2},
    {"a name in use", BY_FILE | MCI_OPEN_ALIAS, 0, SONG_FILE, "SECOND", 289, UNTOUCHED},
    {"the sequencer alone, to share", BY_TYPE | MCI_OPEN_SHAREABLE, "Sequencer", 0, 0, 0, 3},
    {"it again, by number", BY_NUMBER, (const char *) 523, 0, 0, 265, UNTOUCHED},
    {"a RIFF song, by number", BY_NUMBER | BY_FILE, (const char *) 523, "C:\\FRAMES.RMI", 0, 0, 4},
};

static const Open lowest[] = {
    {"the lowest number free", BY_FILE | MCI_OPEN_ALIAS, 0, SONG_FILE, "third", 0, 2},
    {"then the next", BY_FILE | MCI_OPEN_ALIAS, 0, SONG_FILE, "fifth", 0, 5},
};

static const Command song_commands[] = {
    STATUS("its length in sixteenths", MCI_STATUS_LENGTH, 9),
    STATUS("its tracks", MCI_STATUS_NUMBER_OF_TRACKS, 3),
    STATUS("its mode", MCI_STATUS_MODE, MCI_MODE_STOP),
    STATUS("its medium", MCI_STATUS_MEDIA_PRESENT, 1),
    STATUS("ready", MCI_STATUS_READY, 1),
    STATUS("its format", MCI_STATUS_TIME_FORMAT, MCI_SEQ_FORMAT_SONGPTR),
    STATUS("its tempo", MCI_SEQ_STATUS_TEMPO, 60),
    STATUS("its port", MCI_SEQ_STATUS_PORT, 0xFFFF),
    STATUS("its offset", MCI_SEQ_STATUS_OFFSET, 0),
    STATUS("its division", MCI_SEQ_STATUS_DIVTYPE, 1216),
    STATUS_REFUSED("no item", 0, MCI_STATUS_LENGTH, 0, 273),
    STATUS_REFUSED("an item of nobody's", MCI_STATUS_ITEM, 9, 0, 274),
    STATUS_REFUSED("a slave", MCI_STATUS_ITEM, MCI_SEQ_STATUS_SLAVE, 0, 274),
    STATUS_REFUSED("a master", MCI_STATUS_ITEM, MCI_SEQ_STATUS_MASTER, 0, 274),
    STATUS_REFUSED("a track's mode", MCI_STATUS_ITEM | MCI_TRACK, MCI_STATUS_MODE, 1, 295),
    STATUS_REFUSED("track 0", MCI_STATUS_ITEM | MCI_TRACK, MCI_STATUS_LENGTH, 0, 282),
    STATUS_REFUSED("track 2", MCI_STATUS_ITEM | MCI_TRACK, MCI_STATUS_POSITION, 2, 282),

    SET_FORMAT("milliseconds", MCI_FORMAT_MILLISECONDS, 0),
    STATUS("its length in milliseconds", MCI_STATUS_LENGTH, 2400),
    STATUS("the format set", MCI_STATUS_TIME_FORMAT, MCI_FORMAT_MILLISECONDS),
    SET_FORMAT("24 frames", 4, 0),
    STATUS("its length in 24 frames", MCI_STATUS_LENGTH, TIME(0, 0, 2, 9)),
    SET_FORMAT("30 frames", 6, 0),
    STATUS("its length in 30 frames", MCI_STATUS_LENGTH, TIME(0, 0, 2, 12)),
    SET_FORMAT("frames dropped", 7, 0),
    STATUS("its length in frames dropped", MCI_STATUS_LENGTH, TIME(0, 0, 2, 11)),
    SET_FORMAT("a format before them", 3, 293),
    SET_FORMAT("a format after them", 8, 293),
    SET_FORMAT("sixteenths again", MCI_SEQ_FORMAT_SONGPTR, 0),
    STATUS("its length in them", MCI_STATUS_LENGTH, 9),
    SET_FORMAT("milliseconds again", MCI_FORMAT_MILLISECONDS, 0),

    PLAIN("a setting of nothing", MCI_SET, 0, 273),
    PLAIN("two settings", MCI_SET, MCI_SET_TIME_FORMAT | MCI_SEQ_SET_OFFSET, 273),
    PLAIN("a setting of nobody's", MCI_SET, MCI_SET_TIME_FORMAT | 0x00100000, 259),
    PLAIN("a door opened", MCI_SET, MCI_SET_DOOR_OPEN, 274),
    PLAIN("a door closed", MCI_SET, MCI_SET_DOOR_CLOSED, 274),
    PLAIN("audio on", MCI_SET, MCI_SET_AUDIO | MCI_SET_ON, 274),
    PLAIN("video", MCI_SET, MCI_SET_VIDEO, 274),
    PLAIN("a slave set", MCI_SET, MCI_SEQ_SET_SLAVE, 0),
    PLAIN("a master set", MCI_SET, MCI_SEQ_SET_MASTER, 0),
    PLAIN("an offset set", MCI_SET, MCI_SEQ_SET_OFFSET, 0),
    SET_TEMPO("no tempo", 0, 282),
    SET_PORT("no port", 0xFFFD, 274),
    SET_PORT("a port that is not there", 0, 338),
    SET_PORT("the mapper", 0xFFFF, 0),

    PLAIN("a seek to nowhere", MCI_SEEK, MCI_WAIT, 273),
    PLAIN("a seek from somewhere", MCI_SEEK, MCI_FROM, 259),
    PLAIN("a seek to both ends", MCI_SEEK, MCI_SEEK_TO_START | MCI_SEEK_TO_END, 284),
    {"a seek past the end", MCI_SEEK, MCI_TO, {2410, 0, 0, 0}, 282, 2410},
    STATUS("where they left it", MCI_STATUS_POSITION, 0),
    PLAIN("a seek to the end", MCI_SEEK, MCI_SEEK_TO_END, 0),
    STATUS("the end", MCI_STATUS_POSITION, 2400),
    {"a seek", MCI_SEEK, MCI_TO, {1230, 0, 0, 0}, 0, 1230},
    STATUS("where it went", MCI_STATUS_POSITION, 1230),
    {"where it starts", MCI_STATUS, MCI_STATUS_ITEM | MCI_STATUS_START,
     {UNTOUCHED, MCI_STATUS_POSITION, 0, 0}, 0, 0},
    {"where track 1 starts", MCI_STATUS, MCI_STATUS_ITEM | MCI_TRACK,
     {UNTOUCHED, MCI_STATUS_POSITION, 1, 0}, 0, 0},
    {"track 1's length", MCI_STATUS, MCI_STATUS_ITEM | MCI_TRACK,
     {UNTOUCHED, MCI_STATUS_LENGTH, 1, 0}, 0, 2400},

    PLAIN("a play with a flag of nobody's", MCI_PLAY, MCI_TRACK, 259),
    {"a play to before its start", MCI_PLAY, MCI_FROM | MCI_TO, {100, 50, 0, 0}, 282, 100},
    {"a play past the end", MCI_PLAY, MCI_FROM | MCI_TO, {0, 2410, 0, 0}, 282, 0},
    PLAIN("a play with no device", MCI_PLAY, 0, 2),
    {"a play with no device, waited for", MCI_PLAY, MCI_FROM | MCI_WAIT, {0, 0, 0, 0}, 2, 0},
    STATUS("no play", MCI_STATUS_MODE, MCI_MODE_STOP),
    STATUS("where it still is", MCI_STATUS_POSITION, 1230),
    PLAIN("a pause of nothing", MCI_PAUSE, 0, 302),
    PLAIN("nothing to resume", MCI_RESUME, 0, 302),
    PLAIN("a stop", MCI_STOP, 0, 0),
    PLAIN("a seek to the start", MCI_SEEK, MCI_SEEK_TO_START, 0),
    STATUS("the start", MCI_STATUS_POSITION, 0),

    CAPABILITY("it records", 1, 0),
    CAPABILITY("it has audio", 2, 1),
    CAPABILITY("it has video", 3, 0),
    CAPABILITY("its type", 4, 523),
    CAPABILITY("it uses files", 5, 1),
    CAPABILITY("it is a compound device", 6, 1),
    CAPABILITY("it ejects", 7, 0),
    CAPABILITY("it can play", MCI_GETDEVCAPS_CAN_PLAY, 0),
    CAPABILITY("it saves", 9, 0),
    {"no capability", MCI_GETDEVCAPS, 0, {UNTOUCHED, 1, 0, 0}, 273, UNTOUCHED},
    {"the one before the first", MCI_GETDEVCAPS, MCI_GETDEVCAPS_ITEM, {UNTOUCHED, 0, 0, 0}, 273,
     UNTOUCHED},
    {"the one after the last", MCI_GETDEVCAPS, MCI_GETDEVCAPS_ITEM, {UNTOUCHED, 10, 0, 0}, 273,
     UNTOUCHED},

    PLAIN("a save", MCI_SAVE, 0, 274),
    PLAIN("a load", MCI_LOAD, 0, 274),
    PLAIN("a copy", MCI_COPY, 0, 274),
    PLAIN("a paste", MCI_PASTE, 0, 274),
    PLAIN("a deletion", MCI_DELETE, 0, 274),
    PLAIN("a spin", MCI_SPIN, 0, 261),
    PLAIN("a step", MCI_STEP, 0, 261),
    PLAIN("a recording", MCI_RECORD, 0, 261),
    PLAIN("a cue", MCI_CUE, 0, 261),
};

/* A sequencer with no song. */
static const Command empty_commands[] = {
    PLAIN("nothing to play", MCI_PLAY, 0, 274),
    PLAIN("nothing to stop", MCI_STOP, 0, 274),
    PLAIN("nothing to pause", MCI_PAUSE, 0, 274),
    PLAIN("nothing to resume in it", MCI_RESUME, 0, 274),
    PLAIN("nowhere to seek", MCI_SEEK, MCI_SEEK_TO_START, 274),
    SET_FORMAT("no format of nothing", MCI_FORMAT_MILLISECONDS, 274),
    STATUS_REFUSED("no status of nothing", MCI_STATUS_ITEM, MCI_STATUS_READY, 0, 274),
    CAPABILITY("its type all the same", 4, 523),
};

/* A song counted by frames. */
static const Command frames_commands[] = {
    STATUS("the frames' own format", MCI_STATUS_TIME_FORMAT, 5),
    STATUS("their division", MCI_SEQ_STATUS_DIVTYPE, 1218),
    STATUS("their length", MCI_STATUS_LENGTH, TIME(0, 0, 1, 12)),
    STATUS("their tempo", MCI_SEQ_STATUS_TEMPO, 120),
    SET_FORMAT("sixteenths of frames", MCI_SEQ_FORMAT_SONGPTR, 336),
    SET_FORMAT("milliseconds of frames", MCI_FORMAT_MILLISECONDS, 0),
    STATUS("their length in milliseconds", MCI_STATUS_LENGTH, 1500),
};

static const Command closed_commands[] = {
    STATUS_REFUSED("the status of one that is closed", MCI_STATUS_ITEM, MCI_STATUS_READY, 0, 257),
    PLAIN("the close of one that is closed", MCI_CLOSE, 0, 257),
};

/* A text of @p device, into @p size bytes: zeros after it, and nothing written past them. */
static void info(const char *what, unsigned int device, unsigned long flags, unsigned long size,
                 const char *text, unsigned long answer)
{
    char buffer[32];
    struct
    {
        unsigned long dwCallback;
        char *lpstrReturn;
        unsigned long dwRetSize;
    } parameters = {0, buffer, size};
    int as_said = 1;

    app_fill(buffer, 0xEE, sizeof(buffer));
    expect(what, mci(device, MCI_INFO, flags, &parameters), answer);
    if (text != 0) {
        for (unsigned long i = 0; i < size; i++) {
            as_said = as_said && buffer[i] == *text;
            text += *text != '\0';
        }
    } else {
        size = 0;
    }
    expect(what, as_said && app_all_bytes_are(buffer + size, 0xEE, sizeof(buffer) - size), 1);
}

static void ask_texts(void)
{
    struct
    {
        unsigned long dwCallback;
        char *lpstrReturn;
        unsigned long dwRetSize;
    } none = {0, 0, 16};

    info("the product", 1, MCI_INFO_PRODUCT, 20, "MIDI Sequencer", 0);
    info("the product, cut", 1, MCI_INFO_PRODUCT, 5, "MIDI", 0);
    info("the file", 1, MCI_INFO_FILE, 20, SONG_FILE, 0);
    info("the name", 1, MCI_INFO_NAME, 5, "Tune", 0);
    info("the name in too few bytes", 1, MCI_INFO_NAME, 4, "Tune", 268);
    info("the copyright", 1, MCI_INFO_COPYRIGHT, 20, "Mine", 0);
    info("no name", 4, MCI_INFO_NAME, 20, "", 0);
    info("no text", 1, 0, 20, 0, 273);
    info("two texts", 1, MCI_INFO_NAME | MCI_INFO_COPYRIGHT, 20, 0, 273);
    info("a text of nobody's", 1, 0x0800, 20, 0, 259);
    info("no room", 1, MCI_INFO_NAME, 0, 0, 268);
    expect("no buffer", mci(1, MCI_INFO, MCI_INFO_NAME, &none), 268);
    info("the product of nothing", 3, MCI_INFO_PRODUCT, 20, "MIDI Sequencer", 0);
    info("the file of nothing", 3, MCI_INFO_FILE, 20, 0, 274);
}

/* An error's words into @p size bytes, and nothing written past them. */
static void words(const char *what, unsigned long error, unsigned long size, const char *text)
{
    static char buffer[128];
    unsigned long length = 0;
    int as_said = 1;

    app_fill(buffer, 0xEE, sizeof(buffer));
    expect(what, (unsigned long) mciGetErrorStringA(error, buffer, size), text[0] != '\0');
    while (size != 0 && text[length] != '\0') {
        as_said = as_said && buffer[length] == text[length];
        length++;
    }
    if (size != 0) {
        as_said = as_said && buffer[length] == '\0';
        length++;
    }
    expect(what, as_said && app_all_bytes_are(buffer + length, 0xEE, sizeof(buffer) - length), 1);
}

static void ask_errors(void)
{
    words("the first error", 257, 128,
          "Invalid MCI device ID. Use the ID returned when opening the MCI device.");
    words("one from a device of its own", 0x00030101UL, 128,
          "Invalid MCI device ID. Use the ID returned when opening the MCI device.");
    words("the last", 350, 128, "This CD disc does not contain a universal product code.");
    words("one cut", 304, 13, "The filename");
    words("one with no words", 283, 128, "");
    words("the one before the first", 256, 128, "");
    words("the one after the last", 351, 128, "");
    words("one in no room", 257, 0, "");
}

void mainCRTStartup(void)
{
    MCI_OPEN_PARMSA every = {0, UNTOUCHED, 0, SONG_FILE, 0};

    expect("the files", write_file(SONG_FILE, song, sizeof(song)) &&
                            write_file("C:\\CUT.MID", song, sizeof(song) - 1) &&
                            write_file("C:\\BAD.MID", song + 1, sizeof(song) - 1) &&
                            write_file("C:\\EMPTY.MID", song, 0) &&
                            write_file("C:\\FRAMES.RMI", frames_song, sizeof(frames_song)) &&
                            write_file("C:\\NODATA.RMI", no_data, sizeof(no_data)), 1);

    ask_errors();
    expect("an open with no parameters", mci(0, MCI_OPEN, BY_FILE, 0), 297);
    open_all(refused, COUNT(refused));
    command_all(1, closed_commands, COUNT(closed_commands));
    command_all(0, closed_commands, COUNT(closed_commands));

    open_all(opened, COUNT(opened));
    command_all(1, song_commands, COUNT(song_commands));
    command_all(3, empty_commands, COUNT(empty_commands));
    command_all(4, frames_commands, COUNT(frames_commands));
    ask_texts();

    expect("the second closed", mci(2, MCI_CLOSE, 0, 0), 0);
    command_all(2, closed_commands, COUNT(closed_commands));
    open_all(lowest, COUNT(lowest));

    expect("an open of every device", mci(MCI_ALL_DEVICE_ID, MCI_OPEN, BY_FILE, &every), 279);
    expect("a command one of all refuses", mci(MCI_ALL_DEVICE_ID, MCI_STOP, 0, 0), 274);
    expect("a command they all refuse", mci(0xFFFF, MCI_PAUSE, 0, 0), 280);
    expect("all closed", mci(MCI_ALL_DEVICE_ID, MCI_CLOSE, 0, 0), 0);
    for (unsigned int device = 1; device <= 5; device++) {
        command_all(device, closed_commands, 1);
    }

    answers_end();
}
