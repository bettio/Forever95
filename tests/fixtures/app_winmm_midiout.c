/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * midiOut (ADR-733), with answers meant to be Windows 95's (Q104DEV measured a
 * part, the rest is PROVISIONAL). What is refused, and which of two faults
 * first; what the device and the mapper say of themselves; short messages and
 * buffers, with a status and without, what is dropped of a buffer, headers in
 * every state; the volume, a reset, and how the program is told. What sounds is
 * the harness's to hear. With the argument "/none" the machine has no FM chip,
 * and every call finds no device.
 */

#include "app_answers.h"

#define MMSYSERR_BADDEVICEID 2U
#define MMSYSERR_ALLOCATED 4U
#define MMSYSERR_INVALHANDLE 5U
#define MMSYSERR_NOTSUPPORTED 8U
#define MMSYSERR_BADERRNUM 9U
#define MMSYSERR_INVALFLAG 10U
#define MMSYSERR_INVALPARAM 11U
#define MIDIERR_UNPREPARED 64U
#define MIDIERR_STILLPLAYING 65U

#define MIDI_MAPPER 0xFFFFFFFFU
/* No device and no handle. */
#define NO_DEVICE 9U
#define NO_HANDLE 0x12345U

#define CALLBACK_WINDOW 0x00010000UL
#define CALLBACK_THREAD 0x00020000UL
#define CALLBACK_FUNCTION 0x00030000UL
#define CALLBACK_WRONG 0x00040000UL
#define CALLBACK_EVENT 0x00050000UL

#define MM_MOM_OPEN 0x3C7U
#define MM_MOM_CLOSE 0x3C8U
#define MM_MOM_DONE 0x3C9U

#define MHDR_DONE 1UL
#define MHDR_PREPARED 2UL
#define MHDR_INQUEUE 4UL
/* A header without what streams have added to it. */
#define SHORT_HEADER 28U

#define INSTANCE 0x5A17UL
#define UNTOUCHED 0xEEEEEEEEUL

#define OCARINA 79U
#define A4 69U
#define B4 71U
#define C5 72U
#define E5 76U
#define F4 65U
#define LOUD 100U

#define NOTE_ON(key) (0x90U | (key) << 8 | LOUD << 16)
#define NOTE_OFF(key) (0x80U | (key) << 8)
/* The same without their status. */
#define KEY_DOWN(key) ((key) | LOUD << 8)
#define KEY_UP(key) (key)
#define PROGRAM(number) (0xC0U | (number) << 8)

/* How long each part sounds, and how long nothing does between two. */
#define PART 300UL

#define PM_REMOVE 1U

typedef struct
{
    unsigned short wMid;
    unsigned short wPid;
    unsigned int vDriverVersion;
    char szPname[32];
    unsigned short wTechnology;
    unsigned short wVoices;
    unsigned short wNotes;
    unsigned short wChannelMask;
    unsigned long dwSupport;
} MIDIOUTCAPSA;

typedef struct midihdr_tag
{
    char *lpData;
    unsigned long dwBufferLength;
    unsigned long dwBytesRecorded;
    unsigned long dwUser;
    unsigned long dwFlags;
    struct midihdr_tag *lpNext;
    unsigned long reserved;
    unsigned long dwOffset;
    unsigned long dwReserved[8];
} MIDIHDR;

typedef struct
{
    unsigned long hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

/* clang-format off: one call to a line, or as few as it takes. */
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpAttributes, int bManualReset, int bInitialState,
                                                   const char *lpName);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle, unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall CreateWindowExA(
    unsigned long dwExStyle, const char *lpClassName, const char *lpWindowName, unsigned long dwStyle, int x, int y,
    int nWidth, int nHeight, unsigned long hWndParent, unsigned long hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(unsigned long hWnd);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, unsigned long hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) unsigned int __stdcall midiOutGetNumDevs(void);
__declspec(dllimport) unsigned int __stdcall midiOutGetDevCapsA(unsigned long uDeviceID, MIDIOUTCAPSA *pmoc,
                                                                unsigned int cbmoc);
__declspec(dllimport) unsigned int __stdcall midiOutOpen(unsigned long *phmo, unsigned int uDeviceID,
                                                         unsigned long dwCallback, unsigned long dwInstance,
                                                         unsigned long fdwOpen);
__declspec(dllimport) unsigned int __stdcall midiOutClose(unsigned long hmo);
__declspec(dllimport) unsigned int __stdcall midiOutShortMsg(unsigned long hmo, unsigned long dwMsg);
__declspec(dllimport) unsigned int __stdcall midiOutLongMsg(unsigned long hmo, MIDIHDR *pmh, unsigned int cbmh);
__declspec(dllimport) unsigned int __stdcall midiOutReset(unsigned long hmo);
__declspec(dllimport) unsigned int __stdcall midiOutPrepareHeader(unsigned long hmo, MIDIHDR *pmh, unsigned int cbmh);
__declspec(dllimport) unsigned int __stdcall midiOutUnprepareHeader(unsigned long hmo, MIDIHDR *pmh,
                                                                    unsigned int cbmh);
__declspec(dllimport) unsigned int __stdcall midiOutGetVolume(unsigned long hmo, unsigned long *pdwVolume);
__declspec(dllimport) unsigned int __stdcall midiOutSetVolume(unsigned long hmo, unsigned long dwVolume);
__declspec(dllimport) unsigned int __stdcall midiOutGetID(unsigned long hmo, unsigned int *puDeviceID);
__declspec(dllimport) unsigned int __stdcall midiOutMessage(unsigned long hmo, unsigned int uMsg, unsigned long dw1,
                                                            unsigned long dw2);
__declspec(dllimport) unsigned int __stdcall midiOutGetErrorTextA(unsigned int mmrError, char *pszText,
                                                                  unsigned int cchText);
__declspec(dllimport) unsigned int __stdcall midiOutCachePatches(unsigned long hmo, unsigned int uBank,
                                                                 unsigned short *pwpa, unsigned int fuCache);
__declspec(dllimport) unsigned int __stdcall midiOutCacheDrumPatches(unsigned long hmo, unsigned int uPatch,
                                                                     unsigned short *pwkya, unsigned int fuCache);
/* clang-format on */

/* One call's answer; the callee takes its arguments off the stack. */
#define ASK(what, wanted, call)                                                                    \
    do {                                                                                           \
        unsigned long before = app_stack_pointer();                                                \
        unsigned long answer = (unsigned long) (call);                                             \
                                                                                                   \
        others += app_stack_pointer() != before;                                                   \
        expect(what, answer, wanted);                                                              \
    } while (0)

#define COUNT(array) (sizeof(array) / sizeof((array)[0]))

#define NOTICES 8U

typedef struct
{
    unsigned int message;
    unsigned long handle;
    unsigned long header;
} Notice;

static Notice notices[NOTICES];
static unsigned long notices_len;
/* A chip in this machine, so a device; and what a call answers that needs one. */
static unsigned long there;
static unsigned long no_device;

static void note(unsigned int message, unsigned long handle, unsigned long header)
{
    if (notices_len < NOTICES) {
        Notice notice = {message, handle, header};

        notices[notices_len] = notice;
    }
    notices_len++;
}

/* The next notice is this one, and is gone. */
static void expect_notice(const char *what, unsigned int message, unsigned long handle,
                          unsigned long header)
{
    int right = notices_len != 0 && notices[0].message == message &&
                notices[0].handle == handle && notices[0].header == header;

    expect(what, (unsigned long) right, 1);
    if (notices_len != 0) {
        notices_len--;
        for (unsigned long i = 0; i < notices_len && i + 1 < NOTICES; i++) {
            notices[i] = notices[i + 1];
        }
    }
}

static void __stdcall callback(unsigned long handle, unsigned int message, unsigned long instance,
                               unsigned long first, unsigned long second)
{
    note(message, handle, first);
    if (instance != INSTANCE || second != 0) {
        others++;
    }
}

/* Take the notices of an open that tells a window, or this thread for a window of 0. */
static void take_notices(unsigned long window)
{
    MSG message;

    while (PeekMessageA(&message, 0, MM_MOM_OPEN, MM_MOM_DONE, PM_REMOVE)) {
        if (message.hwnd == window) {
            note(message.message, message.wParam, (unsigned long) message.lParam);
        }
    }
}

static int has_word(const char *line, const char *word)
{
    for (; *line != '\0'; line++) {
        unsigned long at = 0;

        while (word[at] != '\0' && line[at] == word[at]) {
            at++;
        }
        if (word[at] == '\0') {
            return 1;
        }
    }

    return 0;
}

static void ask_devices(void)
{
    /* The structure, and bytes behind it that are not its own. */
    struct
    {
        MIDIOUTCAPSA caps;
        unsigned char behind[8];
    } place;
    MIDIOUTCAPSA *caps = &place.caps;
    unsigned long volume = UNTOUCHED;
    unsigned long count = UNTOUCHED;

    ASK("the devices", there, midiOutGetNumDevs());
    app_fill(&place, 0xEE, sizeof(place));
    ASK("no room", 0, midiOutGetDevCapsA(NO_HANDLE, 0, 0));
    ASK("a handle that is none, and no place", MMSYSERR_INVALHANDLE,
        midiOutGetDevCapsA(NO_HANDLE, 0, sizeof(*caps)));
    ASK("no device, and no place", MMSYSERR_INVALPARAM,
        midiOutGetDevCapsA(NO_DEVICE, 0, sizeof(*caps)));
    ASK("no device", MMSYSERR_BADDEVICEID, midiOutGetDevCapsA(NO_DEVICE, caps, sizeof(*caps)));
    expect("nothing written", (unsigned long) app_all_bytes_are(&place, 0xEE, sizeof(place)), 1);
    ASK("a part of the card's", no_device, midiOutGetDevCapsA(0, caps, 4));
    expect("only that part", (unsigned long) app_all_bytes_are(&caps->vDriverVersion, 0xEE, 48), 1);
    ASK("the card's", no_device, midiOutGetDevCapsA(0, caps, sizeof(place)));
    expect("nothing behind it", (unsigned long) app_all_bytes_are(place.behind, 0xEE, 8), 1);
    if (there) {
        expect("its maker", caps->wMid, 2);
        expect("its product, a YM3812", caps->wPid, 301);
        expect("its version", caps->vDriverVersion, 0x0400);
        expect("its name", (unsigned long) app_text_equal(caps->szPname, "Sound Blaster 16 FM Synthesizer"),
               1);
        expect("its kind", caps->wTechnology, 4);
        expect("its instruments", caps->wVoices, 18);
        expect("its notes", caps->wNotes, 9);
        expect("its channels", caps->wChannelMask, 0xFFFF);
        expect("its volume", caps->dwSupport, 1);
    }
    ASK("the mapper's", no_device, midiOutGetDevCapsA(MIDI_MAPPER, caps, sizeof(*caps)));
    if (there) {
        expect("the mapper's maker", caps->wMid, 1);
        expect("the mapper's product", caps->wPid, 1);
        expect("the mapper's name", (unsigned long) app_text_equal(caps->szPname, "MIDI Mapper"), 1);
        expect("the mapper's kind", caps->wTechnology, 5);
        expect("the mapper's instruments", caps->wVoices, 0);
        expect("the mapper's notes", caps->wNotes, 0);
        expect("the mapper's channels", caps->wChannelMask, 0xFFFF);
        expect("the mapper's volume", caps->dwSupport, 1);
    }

    ASK("a volume of no handle", MMSYSERR_INVALHANDLE, midiOutGetVolume(NO_HANDLE, 0));
    ASK("a volume with no place", MMSYSERR_INVALPARAM, midiOutGetVolume(NO_DEVICE, 0));
    ASK("a volume of no device", MMSYSERR_BADDEVICEID, midiOutGetVolume(NO_DEVICE, &volume));
    expect("no volume written", volume, UNTOUCHED);
    ASK("the volume", no_device, midiOutGetVolume(0, &volume));
    expect("it is whole", volume, there ? 0xFFFFFFFFUL : UNTOUCHED);
    ASK("a volume for no handle", MMSYSERR_INVALHANDLE, midiOutSetVolume(NO_HANDLE, 0));
    ASK("a volume for no device", MMSYSERR_BADDEVICEID, midiOutSetVolume(NO_DEVICE, 0));
    ASK("a volume for the card", no_device, midiOutSetVolume(0, 0x12345678UL));
    ASK("the mapper's volume", no_device, midiOutGetVolume(MIDI_MAPPER, &volume));
    expect("it is the card's", volume, there ? 0x12345678UL : UNTOUCHED);
    ASK("the mapper's volume, whole", no_device, midiOutSetVolume(MIDI_MAPPER, 0xFFFFFFFFUL));

    ASK("a driver's devices", 0, midiOutMessage(0, 1, (unsigned long) &count, 0));
    expect("their number", count, there);
    ASK("a driver's devices, no place", MMSYSERR_INVALPARAM, midiOutMessage(0, 1, 0, 0));
    ASK("another message by a number", MMSYSERR_INVALPARAM,
        midiOutMessage(0, 2, (unsigned long) &count, 0));
    ASK("a device's node", MMSYSERR_NOTSUPPORTED, midiOutMessage(0, 0x801, 0, 0));
    ASK("the last of its kind", MMSYSERR_NOTSUPPORTED, midiOutMessage(MIDI_MAPPER, 0x805, 0, 0));
    ASK("one past it", MMSYSERR_INVALPARAM, midiOutMessage(0, 0x806, 0, 0));
}

typedef struct
{
    unsigned int error;
    unsigned int answer;
    unsigned int written;
} ErrorText;

/* 64, 67 and 4 measured, the rest by the words' length: at most 124 bytes of the 128 are used. */
static void ask_texts(void)
{
    static const ErrorText texts[] = {
        {64, 0, 114}, {65, 0, 103}, {66, 0, 124}, {67, 0, 119}, {68, 9, 1}, {69, 0, 123},
        {70, 0, 119}, {71, 0, 64},  {72, 9, 1},   {32, 9, 1},   {4, 0, 95},
    };
    char text[128];

    for (unsigned long i = 0; i < COUNT(texts); i++) {
        unsigned long written = 0;

        app_fill(text, 0xEE, sizeof(text));
        ASK("an error's text", texts[i].answer,
            midiOutGetErrorTextA(texts[i].error, text, sizeof(text)));
        while (written < sizeof(text) && (unsigned char) text[written] != 0xEE) {
            written++;
        }
        expect("its length", written, texts[i].written);
    }
}

/* Of two or more faults in an open, which is told. */
static void ask_refusals(void)
{
    unsigned long handle = UNTOUCHED;

    ASK("an open with no place", MMSYSERR_INVALPARAM, midiOutOpen(0, NO_DEVICE, 0, 0, 1));
    ASK("a wrong kind of callback", MMSYSERR_INVALPARAM,
        midiOutOpen(&handle, NO_DEVICE, 0, 0, CALLBACK_WRONG | 1));
    ASK("no window", MMSYSERR_INVALPARAM,
        midiOutOpen(&handle, NO_DEVICE, 0x1234, 0, CALLBACK_WINDOW | 1));
    ASK("no function", MMSYSERR_INVALPARAM,
        midiOutOpen(&handle, NO_DEVICE, 0, 0, CALLBACK_FUNCTION | 1));
    ASK("a wrong flag", MMSYSERR_INVALFLAG, midiOutOpen(&handle, NO_DEVICE, 0, 0, 1));
    ASK("a device's flag for the mapper", MMSYSERR_INVALFLAG,
        midiOutOpen(&handle, MIDI_MAPPER, 0, 0, 0x8000));
    ASK("no such device", MMSYSERR_BADDEVICEID, midiOutOpen(&handle, NO_DEVICE, 0, 0, 0xC00C));
    expect("no handle written", handle, UNTOUCHED);
}

/* Every call that takes a handle and no number refuses this one, whatever else is wrong. */
static void ask_closed(const char *what, unsigned long handle)
{
    MIDIHDR header;

    app_fill(&header, 0, sizeof(header));
    ASK(what, MMSYSERR_INVALHANDLE, midiOutShortMsg(handle, NOTE_ON(A4)));
    ASK(what, MMSYSERR_INVALHANDLE, midiOutLongMsg(handle, 0, 0));
    ASK(what, MMSYSERR_INVALHANDLE, midiOutReset(handle));
    ASK(what, MMSYSERR_INVALHANDLE, midiOutPrepareHeader(handle, &header, sizeof(header)));
    ASK(what, MMSYSERR_INVALHANDLE, midiOutUnprepareHeader(handle, &header, sizeof(header)));
    ASK(what, MMSYSERR_INVALHANDLE, midiOutGetID(handle, 0));
    ASK(what, MMSYSERR_INVALHANDLE, midiOutCachePatches(handle, 0, 0, 8));
    ASK(what, MMSYSERR_INVALHANDLE, midiOutCacheDrumPatches(handle, 0, 0, 8));
    ASK(what, MMSYSERR_INVALHANDLE, midiOutClose(handle));
    /* 0 would be a device's number here. */
    if (handle != 0) {
        ASK(what, MMSYSERR_INVALHANDLE, midiOutMessage(handle, 0x2000, 0, 0));
    }
}

static void ask_header(unsigned long handle, MIDIHDR *header)
{
    ASK("a header too short", MMSYSERR_INVALPARAM,
        midiOutPrepareHeader(handle, header, SHORT_HEADER - 1));
    ASK("no header", MMSYSERR_INVALPARAM, midiOutPrepareHeader(handle, 0, sizeof(*header)));
    ASK("one not prepared", MIDIERR_UNPREPARED, midiOutLongMsg(handle, header, sizeof(*header)));
    header->dwFlags = MHDR_PREPARED;
    ASK("one that only says so", MMSYSERR_INVALPARAM,
        midiOutPrepareHeader(handle, header, sizeof(*header)));
    ASK("and sent", MIDIERR_UNPREPARED, midiOutLongMsg(handle, header, sizeof(*header)));
    header->dwFlags = 0;
    header->dwBufferLength = 0x7FFFFFFFUL;
    ASK("no such data", MMSYSERR_INVALPARAM,
        midiOutPrepareHeader(handle, header, sizeof(*header)));
    header->dwBufferLength = 0;
    ASK("a short one, with no data", 0, midiOutPrepareHeader(handle, header, SHORT_HEADER));
    expect("prepared", header->dwFlags, MHDR_PREPARED);
    ASK("again", 0, midiOutPrepareHeader(handle, header, sizeof(*header)));
    header->dwFlags |= MHDR_DONE;
    ASK("no data to send", MMSYSERR_INVALPARAM, midiOutLongMsg(handle, header, sizeof(*header)));
    expect("then it is not done", header->dwFlags, MHDR_PREPARED);
    header->dwFlags |= MHDR_INQUEUE;
    ASK("one in the queue", MIDIERR_STILLPLAYING, midiOutLongMsg(handle, header, sizeof(*header)));
    ASK("taken back from there", MIDIERR_STILLPLAYING,
        midiOutUnprepareHeader(handle, header, sizeof(*header)));
    header->dwFlags = MHDR_PREPARED;
    ASK("taken back too short", MMSYSERR_INVALPARAM,
        midiOutUnprepareHeader(handle, header, SHORT_HEADER - 1));
    ASK("taken back", 0, midiOutUnprepareHeader(handle, header, SHORT_HEADER));
    expect("no longer prepared", header->dwFlags, 0);
    ASK("taken back again", 0, midiOutUnprepareHeader(handle, header, sizeof(*header)));
    ASK("sent then", MIDIERR_UNPREPARED, midiOutLongMsg(handle, header, sizeof(*header)));
}

static void ask_open(unsigned long handle, unsigned int device)
{
    static unsigned short patches[128];
    unsigned long second = UNTOUCHED;
    unsigned long volume = 0;
    unsigned int number = 0xEEEEU;
    MIDIOUTCAPSA caps;

    ASK("a second open", MMSYSERR_ALLOCATED, midiOutOpen(&second, 0, 0, 0, 0));
    ASK("the mapper's too", MMSYSERR_ALLOCATED, midiOutOpen(&second, MIDI_MAPPER, 0, 0, 0));
    expect("no second handle", second, UNTOUCHED);
    ASK("its number, with no place", MMSYSERR_INVALPARAM, midiOutGetID(handle, 0));
    ASK("its number", 0, midiOutGetID(handle, &number));
    expect("as it was opened", number, device);
    ASK("what it is, by its handle", 0, midiOutGetDevCapsA(handle, &caps, sizeof(caps)));
    expect("the one opened", caps.wTechnology, device == 0 ? 4 : 5);
    ASK("its volume by its handle", 0, midiOutGetVolume(handle, &volume));
    expect("whole", volume, 0xFFFFFFFFUL);
    ASK("patches not to be read", MMSYSERR_INVALPARAM, midiOutCachePatches(handle, 0, 0, 8));
    ASK("a wrong flag for patches", MMSYSERR_INVALFLAG,
        midiOutCachePatches(handle, 0, patches, 8));
    ASK("patches", MMSYSERR_NOTSUPPORTED, midiOutCachePatches(handle, 0, patches, 7));
    ASK("drums", MMSYSERR_NOTSUPPORTED, midiOutCacheDrumPatches(handle, 0, patches, 1));
    ASK("the volume, by a message", 0, midiOutMessage(handle, 11, 0x80008000UL, 0));
    ASK("and back", 0, midiOutMessage(handle, 10, (unsigned long) &volume, 0));
    expect("as it was set", volume, 0x80008000UL);
    ASK("whole again", 0, midiOutMessage(handle, 11, 0xFFFFFFFFUL, 0));
    ASK("a message for MMSYSTEM alone", MMSYSERR_INVALPARAM, midiOutMessage(handle, 5, 0, 0));
    ASK("one for a mapper", MMSYSERR_NOTSUPPORTED, midiOutMessage(handle, 0x104, 0, 0));
    ASK("one past those", MMSYSERR_INVALPARAM, midiOutMessage(handle, 0x105, 0, 0));
    ASK("one below a driver's own", MMSYSERR_INVALPARAM, midiOutMessage(handle, 0x1FFF, 0, 0));
    ASK("a driver's own", MMSYSERR_NOTSUPPORTED, midiOutMessage(handle, 0x2000, 0, 0));
}

/*
 * One part after another, each for its time: notes by short messages, with a
 * status and without; by a buffer; under a volume; and what a reset leaves.
 */
static void play_card(void)
{
    /*
     * Two messages of the system's own, each with a C5 behind it that is no note;
     * then a B4 and, by its status, its end and an E5, the clock's byte inside.
     */
    static unsigned char buffer[] = {0x90, 0xF0, 0x7E, 0xF7, C5, LOUD, 0xF2, C5,   LOUD,
                                     0x90, B4,   LOUD, B4,   0,  E5,   0xF8, LOUD};
    unsigned long volume = 0;
    unsigned long handle = 0;
    MIDIHDR header;

    app_fill(&header, 0, sizeof(header));
    ASK("the card's open", 0,
        midiOutOpen(&handle, 0, (unsigned long) callback, INSTANCE, CALLBACK_FUNCTION));
    expect_notice("told of the open", MM_MOM_OPEN, handle, 0);
    ask_open(handle, 0);
    ask_header(handle, &header);

    ASK("data before any status", 0, midiOutShortMsg(handle, KEY_DOWN(C5)));
    ASK("a program", 0, midiOutShortMsg(handle, PROGRAM(OCARINA)));
    ASK("a note", 0, midiOutShortMsg(handle, NOTE_ON(A4)));
    Sleep(PART);
    ASK("its end, without a status", 0, midiOutShortMsg(handle, KEY_UP(A4)));
    ASK("another, without a status", 0, midiOutShortMsg(handle, KEY_DOWN(F4)));
    Sleep(PART);
    ASK("its end", 0, midiOutShortMsg(handle, NOTE_OFF(F4)));
    Sleep(PART);

    header.lpData = (char *) buffer;
    header.dwBufferLength = sizeof(buffer);
    ASK("a buffer prepared", 0, midiOutPrepareHeader(handle, &header, sizeof(header)));
    ASK("sent too short", MMSYSERR_INVALPARAM, midiOutLongMsg(handle, &header, SHORT_HEADER - 1));
    header.dwFlags = 0;
    ASK("sent, its flags cleared", 0, midiOutLongMsg(handle, &header, sizeof(header)));
    expect("done", header.dwFlags, MHDR_DONE | MHDR_PREPARED);
    expect_notice("told of the buffer", MM_MOM_DONE, handle, (unsigned long) &header);
    Sleep(PART);
    ASK("its note's end, by its status", 0, midiOutShortMsg(handle, KEY_UP(E5)));
    ASK("a note by its status", 0, midiOutShortMsg(handle, KEY_DOWN(C5)));
    Sleep(PART);
    ASK("the end of that", 0, midiOutShortMsg(handle, KEY_UP(C5)));
    ASK("taken back", 0, midiOutUnprepareHeader(handle, &header, sizeof(header)));
    Sleep(PART);

    ASK("a note held", 0, midiOutShortMsg(handle, NOTE_ON(A4)));
    Sleep(PART);
    ASK("no volume", 0, midiOutSetVolume(handle, 0));
    Sleep(PART);
    ASK("the right side's alone", 0, midiOutSetVolume(handle, 0xFFFF0000UL));
    Sleep(PART);
    ASK("the left side's alone", 0, midiOutSetVolume(0, 0x0000FFFFUL));
    ASK("the wheel at its top", 0, midiOutShortMsg(handle, 0x7F7FE0UL));
    Sleep(PART);
    ASK("a reset", 0, midiOutReset(handle));
    Sleep(PART);
    ASK("a note after the reset", 0, midiOutShortMsg(handle, NOTE_ON(A4)));
    Sleep(PART);
    ASK("closed under it", 0, midiOutClose(handle));
    expect_notice("told of the close", MM_MOM_CLOSE, handle, 0);
    expect("nothing else", notices_len, 0);
    ask_closed("after the close", handle);
    ASK("the volume then", 0, midiOutGetVolume(0, &volume));
    expect("as it was left", volume, 0x0000FFFFUL);
    Sleep(PART);
}

/* The volume set while nothing is open holds for the next; a window is told. */
static void play_mapper(void)
{
    /* Its last message leaves no status to the short one after it. */
    static unsigned char buffer[] = {0xC0, OCARINA, 0x90, C5, LOUD, 0xF0, 0x7E, 0xF7};
    unsigned long window =
        CreateWindowExA(0, "STATIC", "", 0, 0, 0, 10, 10, 0, 0, 0, 0);
    unsigned long handle = 0;
    MIDIHDR header;

    app_fill(&header, 0, sizeof(header));
    header.lpData = (char *) buffer;
    header.dwBufferLength = sizeof(buffer);
    ASK("no volume, nothing open", 0, midiOutSetVolume(0, 0));
    ASK("the mapper's open", 0, midiOutOpen(&handle, MIDI_MAPPER, window, INSTANCE, CALLBACK_WINDOW));
    ASK("prepared for the mapper", 0, midiOutPrepareHeader(handle, &header, sizeof(header)));
    ASK("sent to the mapper", 0, midiOutLongMsg(handle, &header, SHORT_HEADER));
    ASK("data after the system's message", 0, midiOutShortMsg(handle, KEY_DOWN(E5)));
    Sleep(PART);
    ASK("whole", 0, midiOutSetVolume(MIDI_MAPPER, 0xFFFFFFFFUL));
    Sleep(PART);
    ask_open(handle, MIDI_MAPPER);
    ASK("the mapper's close", 0, midiOutClose(handle));
    take_notices(window);
    expect_notice("the window told of the open", MM_MOM_OPEN, handle, 0);
    expect_notice("of the buffer", MM_MOM_DONE, handle, (unsigned long) &header);
    expect_notice("of the close", MM_MOM_CLOSE, handle, 0);
    DestroyWindow(window);
}

/* A thread is told by messages of its own, an event by being set each time. */
static void tell_others(void)
{
    void *event = CreateEventA(0, 0, 0, 0);
    unsigned long handle = 0;

    ASK("an open that tells a thread", 0,
        midiOutOpen(&handle, 0, GetCurrentThreadId(), INSTANCE, CALLBACK_THREAD));
    ASK("its close", 0, midiOutClose(handle));
    take_notices(0);
    expect_notice("the thread told of the open", MM_MOM_OPEN, handle, 0);
    expect_notice("the thread told of the close", MM_MOM_CLOSE, handle, 0);
    ASK("an open that sets an event", 0,
        midiOutOpen(&handle, 0, (unsigned long) event, INSTANCE, CALLBACK_EVENT));
    expect("set by the open", WaitForSingleObject(event, 0), 0);
    ASK("the event's close", 0, midiOutClose(handle));
    expect("set by the close", WaitForSingleObject(event, 0), 0);
    expect("no more", WaitForSingleObject(event, 0), 258);
    expect("nobody else told", notices_len, 0);
}

void mainCRTStartup(void)
{
    unsigned long handle = UNTOUCHED;

    there = !has_word(GetCommandLineA(), "/none");
    no_device = there ? 0 : MMSYSERR_BADDEVICEID;
    ask_devices();
    ask_texts();
    ask_refusals();
    ask_closed("no handle", 0);
    ask_closed("a number for a handle", NO_HANDLE);
    if (there) {
        play_card();
        play_mapper();
        tell_others();
    } else {
        ASK("an open of the card", MMSYSERR_BADDEVICEID, midiOutOpen(&handle, 0, 0, 0, 0));
        ASK("an open of the mapper", MMSYSERR_BADDEVICEID,
            midiOutOpen(&handle, MIDI_MAPPER, 0, 0, 0));
        expect("no handle", handle, UNTOUCHED);
    }
    answers_end();
}
