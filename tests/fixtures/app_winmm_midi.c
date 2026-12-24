/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A song played by MCI's sequencer on the FM chip (ADR-731), what sounds being
 * the harness's to hear: whole, with a notice at its end; again, from its end;
 * a part of it, waited for; paused and resumed; stopped and gone on with; at
 * another tempo, set before and while it plays; and closed while it plays. A
 * second sequencer finds the port in use meanwhile. Every notice that its
 * window gets is looked at, and when. The program reports what it found in its
 * exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

#include "app_mci.h"

typedef struct
{
    long x;
    long y;
} POINT;

typedef struct
{
    unsigned long hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    POINT pt;
} MSG;

typedef struct
{
    unsigned int style;
    long(__stdcall *lpfnWndProc)(unsigned long hWnd, unsigned int Msg, unsigned int wParam,
                                 long lParam);
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    unsigned long hIcon;
    unsigned long hCursor;
    unsigned long hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) unsigned long __stdcall CreateWindowExA(
    unsigned long dwExStyle, const char *lpClassName, const char *lpWindowName,
    unsigned long dwStyle, int x, int y, int nWidth, int nHeight, unsigned long hWndParent,
    unsigned long hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(unsigned long hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(unsigned long hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, unsigned long hWnd,
                                                 unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);

#define PM_REMOVE 1U

/* How far from its time a thing may be, in milliseconds. */
#define LATE 120UL
/* And a position, whose time is known to a turn of the clock at either end. */
#define TURNS 20UL
/* Long enough for the harness to hear that nothing sounds. */
#define SILENCE 300UL

#define NOTICES 8U

/* When a call to MCI was made: the clock before it and after it. */
typedef struct
{
    unsigned long before;
    unsigned long after;
} Moment;

typedef struct
{
    unsigned int how;
    unsigned int device;
    unsigned long time;
} Notice;

static unsigned long window;
static unsigned int device;
static Notice notices[NOTICES];
static unsigned int notices_len;
static int balanced = 1;
/* The last call to MCI. */
static Moment called;

static unsigned long mci(unsigned int to, unsigned int message, unsigned long flags,
                         void *parameters)
{
    unsigned long before = app_stack_pointer();
    unsigned long answer;

    called.before = GetTickCount();
    answer = mciSendCommandA(to, message, flags, (unsigned long) parameters);
    called.after = GetTickCount();
    balanced = balanced && app_stack_pointer() == before;

    return answer;
}

/* A command whose parameters are the window to tell and up to two more. */
static unsigned long command(unsigned int message, unsigned long flags, unsigned long first,
                             unsigned long second)
{
    unsigned long parameters[8] = {window, first, second, 0, 0, 0, 0, 0};

    return mci(device, message, flags, parameters);
}

static unsigned long status(unsigned long item)
{
    unsigned long parameters[4] = {0, 0xEEEEEEEEUL, item, 0};

    return mci(device, MCI_STATUS, MCI_STATUS_ITEM, parameters) == 0 ? parameters[1]
                                                                     : 0xEEEEEEEEUL;
}

static unsigned long set_tempo(unsigned long beats)
{
    unsigned long parameters[8] = {0, 0, 0, beats, 0, 0, 0, 0};

    return mci(device, MCI_SET, MCI_SEQ_SET_TEMPO, parameters);
}

/* Take the window's messages for @p milliseconds, noting each notice as it comes. */
static void wait(unsigned long milliseconds)
{
    unsigned long start = GetTickCount();
    MSG message;

    do {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            if (message.message == MM_MCINOTIFY && message.hwnd == window &&
                notices_len < NOTICES) {
                Notice notice = {message.wParam, (unsigned int) message.lParam, GetTickCount()};

                notices[notices_len++] = notice;
            }
        }
        Sleep(5);
    } while (GetTickCount() - start < milliseconds);
}

/* Whether the one notice since the last look says @p how of the device; none for 0. */
static int told(unsigned int how)
{
    int right = notices_len == (how != 0) &&
                (how == 0 || (notices[0].how == how && notices[0].device == device));

    notices_len = 0;

    return right;
}

static int near(unsigned long value, unsigned long wanted)
{
    return value + LATE >= wanted && value <= wanted + LATE;
}

/* Whether a position is as far past @p from as the time that ran between two calls. */
static int ran(unsigned long position, unsigned long from, Moment start, Moment end)
{
    return position + TURNS >= from + (end.before - start.after) &&
           position <= from + (end.after - start.before) + TURNS;
}

/* The whole song: its notice comes at its end, which is where it then stands. */
static int plays_whole(void)
{
    unsigned long start = GetTickCount();
    int right = command(MCI_PLAY, MCI_NOTIFY, 0, 0) == 0;
    Moment played = called;
    unsigned long position;

    right = status(MCI_STATUS_MODE) == MCI_MODE_PLAY && right;
    wait(500);
    position = status(MCI_STATUS_POSITION);
    right = ran(position, 0, played, called) && told(0) && right;
    /* A play without a word goes on with it. */
    right = mci(device, MCI_PLAY, 0, 0) == 0 && right;
    wait(2200);

    return near(notices[0].time - start, 2400) && told(MCI_NOTIFY_SUCCESSFUL) &&
           status(MCI_STATUS_MODE) == MCI_MODE_STOP && status(MCI_STATUS_POSITION) == 2400 && right;
}

/* From its end there is nothing left to play. */
static int ends_at_once(void)
{
    int right = command(MCI_PLAY, MCI_NOTIFY, 0, 0) == 0;

    wait(100);

    return told(MCI_NOTIFY_SUCCESSFUL) && status(MCI_STATUS_POSITION) == 2400 && right;
}

/*
 * The vibraphone alone. It was chosen, and the trumpet silenced, before the
 * start. A part in which nothing happens is over at once, with its end.
 */
static int plays_part(void)
{
    unsigned long start = GetTickCount();
    int right = command(MCI_PLAY, MCI_FROM | MCI_TO | MCI_WAIT | MCI_NOTIFY, 300, 590) == 0;

    right = near(GetTickCount() - start, 290) && status(MCI_STATUS_POSITION) == 590 && right;
    start = GetTickCount();
    right = command(MCI_PLAY, MCI_FROM | MCI_TO | MCI_WAIT, 310, 580) == 0 && right;
    right = near(GetTickCount() - start, 0) && status(MCI_STATUS_POSITION) == 580 && right;
    wait(SILENCE);

    return told(MCI_NOTIFY_SUCCESSFUL) && right;
}

/* C for 300 ms, silence, then E: the pause has told the end of the play, which then tells none. */
static int pauses(void)
{
    unsigned long stood;
    unsigned long position;
    int right = command(MCI_PLAY, MCI_FROM | MCI_TO | MCI_NOTIFY, 1200, 1990) == 0;
    Moment started = called;

    wait(300);
    right = command(MCI_PAUSE, 0, 0, 0) == 0 && right;

    Moment paused = called;

    right = status(MCI_STATUS_MODE) == MCI_MODE_PAUSE && right;
    stood = status(MCI_STATUS_POSITION);
    wait(200);
    right = ran(stood, 1200, started, paused) && status(MCI_STATUS_POSITION) == stood &&
            told(MCI_NOTIFY_ABORTED) && right;
    right = command(MCI_PAUSE, 0, 0, 0) != 0 && command(MCI_RESUME, MCI_NOTIFY, 0, 0) == 0 && right;

    Moment resumed = called;

    right = status(MCI_STATUS_MODE) == MCI_MODE_PLAY && right;
    wait(100);
    position = status(MCI_STATUS_POSITION);
    right = told(MCI_NOTIFY_SUCCESSFUL) && ran(position, stood, resumed, called) && right;
    wait(400 + SILENCE);

    return told(0) && status(MCI_STATUS_MODE) == MCI_MODE_STOP && right;
}

/* E for 300 ms; a play with no place goes on from the stop, whose E is not struck again. */
static int stops(void)
{
    int right = command(MCI_PLAY, MCI_FROM | MCI_NOTIFY, 1600, 0) == 0;
    Moment started = called;

    wait(300);
    right = command(MCI_STOP, 0, 0, 0) == 0 && right;

    Moment stopped = called;

    right = status(MCI_STATUS_MODE) == MCI_MODE_STOP &&
            ran(status(MCI_STATUS_POSITION), 1600, started, stopped) && right;
    wait(200);
    right = told(MCI_NOTIFY_ABORTED) && command(MCI_PLAY, MCI_NOTIFY, 0, 0) == 0 && right;
    wait(200);
    right = told(0) && right;
    /* A play over another one takes its place. */
    right = command(MCI_PLAY, MCI_FROM | MCI_NOTIFY, 2000, 0) == 0 && right;
    wait(100);
    right = told(MCI_NOTIFY_ABORTED) && right;
    wait(300 + SILENCE);

    return told(MCI_NOTIFY_SUCCESSFUL) && right;
}

/*
 * 40 beats a minute for the song's 60, set while it stands still. A play from
 * the middle takes the song's own tempo up all the same, until one set there,
 * from which on the rest lasts three times as long, and which that play alone
 * keeps: from the start, the ocarina's A lasts half as long again, at 40.
 */
static int plays_slower(void)
{
    unsigned long position;
    unsigned long start = GetTickCount();
    int right = set_tempo(40) == 0 && command(MCI_PLAY, MCI_FROM | MCI_TO, 1200, 1590) == 0;
    Moment started = called;

    right = status(MCI_SEQ_STATUS_TEMPO) == 60 && right;
    wait(200);
    right = set_tempo(20) == 0 && right;

    Moment slowed = called;

    position = status(MCI_STATUS_POSITION);
    right = ran(position, 1200, started, slowed) && status(MCI_SEQ_STATUS_TEMPO) == 20 && right;
    while (status(MCI_STATUS_MODE) == MCI_MODE_PLAY) {
        Sleep(5);
    }
    right = near(GetTickCount() - start, 770) && status(MCI_SEQ_STATUS_TEMPO) == 60 && right;
    wait(SILENCE);

    start = GetTickCount();
    right = command(MCI_PLAY, MCI_FROM | MCI_TO | MCI_WAIT, 0, 290) == 0 && right;
    right = near(GetTickCount() - start, 435) && right;
    wait(SILENCE);

    return right;
}

/* Another sequencer over the same song, while the first one has the chip and after. */
static int finds_port_in_use(void)
{
    MCI_OPEN_PARMSA second = {0, 0, 0, SONG_FILE, "second"};
    unsigned long from[3] = {0, 0, 0};
    int right = mci(0, MCI_OPEN, MCI_OPEN_ELEMENT | MCI_OPEN_ALIAS, &second) == 0 &&
                command(MCI_PLAY, MCI_FROM, 1210, 0) == 0;

    right = mci(second.wDeviceID, MCI_PLAY, MCI_FROM, from) == MCIERR_SEQ_PORT_INUSE && right;
    right = command(MCI_STOP, 0, 0, 0) == 0 && right;
    /* In the last sixteenth, its own format still. */
    from[1] = 9;
    right = mci(second.wDeviceID, MCI_PLAY, MCI_FROM, from) == 0 && right;

    return mci(second.wDeviceID, MCI_CLOSE, 0, 0) == 0 && right;
}

/* A status asked for a notice takes the place of the play's. */
static int supersedes(void)
{
    unsigned long parameters[4] = {window, 0, MCI_STATUS_MODE, 0};
    int right = command(MCI_PLAY, MCI_FROM | MCI_NOTIFY, 1210, 0) == 0 &&
                mci(device, MCI_STATUS, MCI_STATUS_ITEM | MCI_NOTIFY, parameters) == 0;

    wait(50);
    right = notices_len == 2 && notices[0].how == MCI_NOTIFY_SUPERSEDED &&
            notices[1].how == MCI_NOTIFY_SUCCESSFUL && right;
    notices_len = 0;
    right = command(MCI_STOP, 0, 0, 0) == 0 && right;
    wait(50);

    return told(0) && right;
}

static int has_port(void)
{
    unsigned long port[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    unsigned long can_play[3] = {0, 0, MCI_GETDEVCAPS_CAN_PLAY};
    int right = mci(device, MCI_GETDEVCAPS, MCI_GETDEVCAPS_ITEM, can_play) == 0 && can_play[1] == 1;

    right = mci(device, MCI_SET, MCI_SEQ_SET_PORT, port) == 0 &&
            status(MCI_SEQ_STATUS_PORT) == 0 && right;
    port[4] = 1;

    return mci(device, MCI_SET, MCI_SEQ_SET_PORT, port) == MCIERR_SEQ_PORT_NONEXISTENT && right;
}

/* E for 300 ms, and the device closed: the play's notice first, then the close's. */
static int closes(void)
{
    int right = command(MCI_PLAY, MCI_FROM | MCI_NOTIFY, 1600, 0) == 0;

    wait(300);
    right = command(MCI_CLOSE, MCI_NOTIFY, 0, 0) == 0 && right;
    wait(SILENCE);

    return notices_len == 2 && notices[0].how == MCI_NOTIFY_ABORTED &&
           notices[1].how == MCI_NOTIFY_SUCCESSFUL && notices[1].device == device &&
           command(MCI_STOP, 0, 0, 0) == MCIERR_INVALID_DEVICE_ID && right;
}

/* The device opened and its times in milliseconds, with a notice for each. */
static int opens(void)
{
    MCI_OPEN_PARMSA open = {window, 0, "sequencer", SONG_FILE, 0};
    unsigned long format[8] = {window, MCI_FORMAT_MILLISECONDS, 0, 0, 0, 0, 0, 0};
    int right = write_file(SONG_FILE, song, sizeof(song)) &&
                mci(0, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_ELEMENT | MCI_NOTIFY, &open) == 0;

    device = open.wDeviceID;
    wait(10);
    right = told(MCI_NOTIFY_SUCCESSFUL) &&
            mci(device, MCI_SET, MCI_SET_TIME_FORMAT | MCI_NOTIFY, format) == 0 && right;
    wait(10);

    return told(MCI_NOTIFY_SUCCESSFUL) && right;
}

void mainCRTStartup(void)
{
    WNDCLASSA class = {0, DefWindowProcA, 0, 0, 0, 0, 0, 0, 0, "Listener"};
    unsigned long checks = 0;

    RegisterClassA(&class);
    window = CreateWindowExA(0, "Listener", "", 0, 0, 0, 100, 100, 0, 0, 0, 0);

    checks |= opens() ? APP_MIDI_OPENED : 0;
    checks |= has_port() ? APP_MIDI_PORT : 0;
    checks |= plays_whole() ? APP_MIDI_WHOLE : 0;
    checks |= ends_at_once() ? APP_MIDI_AT_ITS_END : 0;
    checks |= plays_part() ? APP_MIDI_PART : 0;
    checks |= pauses() ? APP_MIDI_PAUSED : 0;
    checks |= stops() ? APP_MIDI_STOPPED : 0;
    checks |= plays_slower() ? APP_MIDI_SLOWER : 0;
    checks |= finds_port_in_use() ? APP_MIDI_IN_USE : 0;
    checks |= supersedes() ? APP_MIDI_SUPERSEDED : 0;
    checks |= closes() ? APP_MIDI_CLOSED : 0;

    DestroyWindow(window);
    checks |= balanced ? APP_MIDI_STACK_BALANCE : 0;
    ExitProcess(APP_CHECKS_STATUS(checks));
}
