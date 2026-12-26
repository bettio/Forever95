/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef FOREVER95_WINMM_H
#define FOREVER95_WINMM_H

/*
 * WINMM.DLL's own declarations (ADR-387): what Windows 95's MMSYSTEM.H says
 * of the calls it serves, and the wave device's private call, which reaches
 * the kernel's end of the audio server (ADR-386).
 */

#include "win32.h"

typedef UINT MMRESULT;

#define MMSYSERR_NOERROR 0U
#define MMSYSERR_ERROR 1U
#define MMSYSERR_BADDEVICEID 2U
#define MMSYSERR_NOTENABLED 3U
#define MMSYSERR_ALLOCATED 4U
#define MMSYSERR_INVALHANDLE 5U
#define MMSYSERR_NODRIVER 6U
#define MMSYSERR_NOMEM 7U
#define MMSYSERR_NOTSUPPORTED 8U
#define MMSYSERR_BADERRNUM 9U
#define MMSYSERR_INVALFLAG 10U
#define MMSYSERR_INVALPARAM 11U
#define MMSYSERR_HANDLEBUSY 12U
#define WAVERR_BADFORMAT 32U
#define WAVERR_STILLPLAYING 33U
#define WAVERR_UNPREPARED 34U
#define WAVERR_SYNC 35U
#define MIDIERR_UNPREPARED 64U
#define MIDIERR_STILLPLAYING 65U
#define TIMERR_NOERROR 0U
#define TIMERR_NOCANDO 97U

#define WAVE_MAPPER 0xFFFFFFFFU
#define WAVE_FORMAT_QUERY 0x0001UL
#define WAVE_ALLOWSYNC 0x0002UL
#define WAVE_FORMAT_PCM 1U

#define CALLBACK_TYPEMASK 0x00070000UL
#define CALLBACK_NULL 0x00000000UL
#define CALLBACK_WINDOW 0x00010000UL
#define CALLBACK_THREAD 0x00020000UL
#define CALLBACK_FUNCTION 0x00030000UL
#define CALLBACK_EVENT 0x00050000UL

#define MM_WOM_OPEN 0x3BBU
#define MM_WOM_CLOSE 0x3BCU
#define MM_WOM_DONE 0x3BDU
#define MM_MOM_OPEN 0x3C7U
#define MM_MOM_CLOSE 0x3C8U
#define MM_MOM_DONE 0x3C9U

#define WHDR_DONE 0x00000001UL
#define WHDR_PREPARED 0x00000002UL
#define WHDR_BEGINLOOP 0x00000004UL
#define WHDR_ENDLOOP 0x00000008UL
#define WHDR_INQUEUE 0x00000010UL

#define MIDI_MAPPER 0xFFFFFFFFU

#define MHDR_DONE 0x00000001UL
#define MHDR_PREPARED 0x00000002UL
#define MHDR_INQUEUE 0x00000004UL

#define MOD_FMSYNTH 4U
#define MOD_MAPPER 5U
#define MIDICAPS_VOLUME 0x0001UL

/* MIDI_CACHE_ALL, MIDI_CACHE_BESTFIT, MIDI_CACHE_QUERY and MIDI_UNCACHE, together. */
#define MIDI_CACHE_LAST 7U

#define TIME_MS 0x0001U
#define TIME_SAMPLES 0x0002U
#define TIME_BYTES 0x0004U

#define MAXPNAMELEN 32

/* PCMWAVEFORMAT's fields, which every format begins with; cbSize follows for other tags. */
typedef struct
{
    WORD wFormatTag;
    WORD nChannels;
    DWORD nSamplesPerSec;
    DWORD nAvgBytesPerSec;
    WORD nBlockAlign;
    WORD wBitsPerSample;
} PCMWAVEFORMAT;

typedef struct wavehdr_tag
{
    char *lpData;
    DWORD dwBufferLength;
    DWORD dwBytesRecorded;
    DWORD dwUser;
    DWORD dwFlags;
    DWORD dwLoops;
    struct wavehdr_tag *lpNext;
    DWORD reserved;
} WAVEHDR;

typedef struct
{
    WORD wMid;
    WORD wPid;
    UINT vDriverVersion;
    char szPname[MAXPNAMELEN];
    DWORD dwFormats;
    WORD wChannels;
    WORD wReserved1;
    DWORD dwSupport;
} WAVEOUTCAPSA;

typedef struct
{
    WORD wMid;
    WORD wPid;
    UINT vDriverVersion;
    char szPname[MAXPNAMELEN];
    WORD wTechnology;
    WORD wVoices;
    WORD wNotes;
    WORD wChannelMask;
    DWORD dwSupport;
} MIDIOUTCAPSA;

/* Up to `reserved` as before Windows 95; the rest is for streams. */
typedef struct midihdr_tag
{
    char *lpData;
    DWORD dwBufferLength;
    DWORD dwBytesRecorded;
    DWORD dwUser;
    DWORD dwFlags;
    struct midihdr_tag *lpNext;
    DWORD reserved;
    DWORD dwOffset;
    DWORD dwReserved[8];
} MIDIHDR;

typedef struct
{
    UINT wType;
    union
    {
        DWORD ms;
        DWORD sample;
        DWORD cb;
        DWORD ticks;
        BYTE smpte[8];
        DWORD songptrpos;
    } u;
} MMTIME;

typedef struct
{
    UINT wPeriodMin;
    UINT wPeriodMax;
} TIMECAPS;

typedef void(WINAPI *WAVECALLBACK)(HANDLE wave, UINT message, DWORD instance, DWORD first,
                                   DWORD second);

/* mmio (ADR-394). */
typedef DWORD FOURCC;
typedef HANDLE HMMIO;

#define MMIO_FOURCC(a, b, c, d)                                                                    \
    ((FOURCC) (BYTE) (a) | (FOURCC) (BYTE) (b) << 8 | (FOURCC) (BYTE) (c) << 16 |                  \
     (FOURCC) (BYTE) (d) << 24)
#define FOURCC_RIFF MMIO_FOURCC('R', 'I', 'F', 'F')
#define FOURCC_LIST MMIO_FOURCC('L', 'I', 'S', 'T')
#define FOURCC_DOS MMIO_FOURCC('D', 'O', 'S', ' ')

#define MMIO_READ 0x00000000UL
#define MMIO_WRITE 0x00000001UL
#define MMIO_SHAREMODE 0x00000070UL
#define MMIO_ALLOCBUF 0x00010000UL
#define MMIO_FINDCHUNK 0x0010U
#define MMIO_FINDRIFF 0x0020U
#define MMIO_FINDLIST 0x0040U
#define MMIO_DEFAULTBUFFER 8192L

#define MMIOERR_OUTOFMEMORY 258U
#define MMIOERR_CANNOTOPEN 259U
#define MMIOERR_CANNOTREAD 261U
#define MMIOERR_CANNOTWRITE 262U
#define MMIOERR_CANNOTSEEK 263U
#define MMIOERR_CHUNKNOTFOUND 265U
#define MMIOERR_UNBUFFERED 266U

typedef struct
{
    FOURCC ckid;
    DWORD cksize;
    FOURCC fccType;
    DWORD dwDataOffset;
    DWORD dwFlags;
} MMCKINFO;

typedef struct
{
    DWORD dwFlags;
    FOURCC fccIOProc;
    void *pIOProc;
    UINT wErrorRet;
    HANDLE htask;
    LONG cchBuffer;
    char *pchBuffer;
    char *pchNext;
    char *pchEndRead;
    char *pchEndWrite;
    LONG lBufOffset;
    LONG lDiskOffset;
    DWORD adwInfo[3];
    DWORD dwReserved1;
    DWORD dwReserved2;
    HMMIO hmmio;
} MMIOINFO;

#define HEAP_ZERO_MEMORY 0x00000008UL

__declspec(dllimport) BOOL WINAPI ResetEvent(HANDLE hEvent);
__declspec(dllimport) void WINAPI DeleteCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) BOOL WINAPI PostThreadMessageA(DWORD idThread, UINT Msg, WPARAM wParam,
                                                     LPARAM lParam);

__declspec(dllimport) DWORD WINAPI SizeofResource(HINSTANCE hModule, HANDLE hResInfo);

/* waveOut's calls, which PlaySound makes too (waveout.c). */
MMRESULT WINAPI waveOutOpen(HANDLE *handle, UINT device, const PCMWAVEFORMAT *format, DWORD callback,
                            DWORD instance, DWORD flags);
MMRESULT WINAPI waveOutPrepareHeader(HANDLE handle, WAVEHDR *header, UINT size);
MMRESULT WINAPI waveOutUnprepareHeader(HANDLE handle, WAVEHDR *header, UINT size);
MMRESULT WINAPI waveOutWrite(HANDLE handle, WAVEHDR *header, UINT size);
MMRESULT WINAPI waveOutReset(HANDLE handle);
MMRESULT WINAPI waveOutClose(HANDLE handle);

DWORD WINAPI timeGetTime(void);

/*
 * Tells the program that opened a device of @p message, as it asked to be told
 * (@p kind, one of CALLBACK_*): a window or a thread by a message, an event by
 * being set, its function by a call. @p first is the header it is about, or 0.
 */
void winmm_tell(DWORD kind, DWORD callback, HANDLE handle, UINT message, DWORD instance,
                DWORD first);

HMMIO WINAPI mmioOpenA(char *szFilename, MMIOINFO *lpmmioinfo, DWORD dwOpenFlags);
LONG WINAPI mmioSeek(HMMIO hmmio, LONG lOffset, int iOrigin);
LONG WINAPI mmioRead(HMMIO hmmio, char *pch, LONG cch);
MMRESULT WINAPI mmioDescend(HMMIO hmmio, MMCKINFO *lpck, const MMCKINFO *lpckParent, UINT wFlags);
MMRESULT WINAPI mmioClose(HMMIO hmmio, UINT wFlags);
MMRESULT WINAPI mmioSetBuffer(HMMIO hmmio, char *pchBuffer, LONG cchBuffer, UINT wFlags);

/* The wave device's private call (kernel/win32/user_startup.h, ADR-386). */
#define WINMM_WAVE_CALL 0xF041UL
#define WINMM_WAVE_DEVICES 0UL
#define WINMM_WAVE_OPEN 1UL
#define WINMM_WAVE_WRITE 2UL
#define WINMM_WAVE_WAIT 3UL
#define WINMM_WAVE_RESET 4UL
#define WINMM_WAVE_CLOSE 5UL
#define WINMM_WAVE_PAUSE 6UL
#define WINMM_WAVE_RESTART 7UL
#define WINMM_WAVE_POSITION 8UL
#define WINMM_WAVE_CAPS 9UL

/* The kernel's milliseconds, exact to the millisecond (ADR-389). */
#define WINMM_TIME_CALL 0xF042UL
#define WINMM_WAVE_OK 0UL
#define WINMM_WAVE_NO_DEVICE 1UL
#define WINMM_WAVE_BUSY 2UL
#define WINMM_WAVE_BAD_FORMAT 3UL

/* Make the wave device's call: its result, and the operation's value through @p value. */
static inline DWORD winmm_wave(DWORD operation, DWORD first, DWORD second, DWORD *value)
{
    DWORD id = WINMM_WAVE_CALL;
    DWORD out = first;
    DWORD op = operation;
    DWORD other = second;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+d"(out), "+c"(op), "+b"(other) : : "memory");
    if (value != 0) {
        *value = out;
    }

    return id;
}

/* The lock every waveOut call takes for the handles' table; DllMain makes it. */
extern CRITICAL_SECTION winmm_lock;

#endif /* FOREVER95_WINMM_H */
