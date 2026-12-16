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
 * WINMM's exports that do nothing yet (ADR-251, ADR-387). Each says once per
 * process that it was reached, `DLL_STUB: WINMM!<name>` on the serial line,
 * and answers a failure: a call of a device class answers that there is no
 * driver, a timer call TIMERR_NOCANDO, mmio a null handle or -1, MCI that the
 * device is not installed, PlaySound and sndPlaySound FALSE, and the driver
 * calls 0. Nothing is written through the caller's pointers. A call leaves
 * this list when it is written.
 */

#include "dll_stub.h"
#include "winmm.h"

#define MCIERR_DEVICE_NOT_INSTALLED 306U
#define MCI_NO_COMMAND_TABLE 0xFFFFU

/* clang-format off: the list keeps one call to a line, in the order of the names. */
#define WINMM_STUBS(X)                                                                             \
    X(CloseDriver, 3, 0)                                                                           \
    X(DefDriverProc, 5, 0)                                                                         \
    X(DriverCallback, 7, 0)                                                                        \
    X(DrvClose, 3, 0)                                                                              \
    X(DrvDefDriverProc, 5, 0)                                                                      \
    X(DrvGetModuleHandle, 1, 0)                                                                    \
    X(DrvOpen, 3, 0)                                                                               \
    X(DrvOpenA, 3, 0)                                                                              \
    X(DrvSendMessage, 4, 0)                                                                        \
    X(GetDriverFlags, 1, 0)                                                                        \
    X(GetDriverModuleHandle, 1, 0)                                                                 \
    X(OpenDriver, 3, 0)                                                                            \
    X(OpenDriverA, 3, 0)                                                                           \
    X(PlaySound, 3, FALSE)                                                                         \
    X(PlaySoundA, 3, FALSE)                                                                        \
    X(PlaySoundW, 3, FALSE)                                                                        \
    X(SendDriverMessage, 4, 0)                                                                     \
    X(auxGetDevCapsA, 3, MMSYSERR_NODRIVER)                                                        \
    X(auxGetDevCapsW, 3, MMSYSERR_NODRIVER)                                                        \
    X(auxGetVolume, 2, MMSYSERR_NODRIVER)                                                          \
    X(auxOutMessage, 4, MMSYSERR_NODRIVER)                                                         \
    X(auxSetVolume, 2, MMSYSERR_NODRIVER)                                                          \
    X(joyConfigChanged, 1, MMSYSERR_NODRIVER)                                                      \
    X(joyGetDevCapsA, 3, MMSYSERR_NODRIVER)                                                        \
    X(joyGetDevCapsW, 3, MMSYSERR_NODRIVER)                                                        \
    X(joyGetPos, 2, MMSYSERR_NODRIVER)                                                             \
    X(joyGetPosEx, 2, MMSYSERR_NODRIVER)                                                           \
    X(joyGetThreshold, 2, MMSYSERR_NODRIVER)                                                       \
    X(joyReleaseCapture, 1, MMSYSERR_NODRIVER)                                                     \
    X(joySetCapture, 4, MMSYSERR_NODRIVER)                                                         \
    X(joySetThreshold, 2, MMSYSERR_NODRIVER)                                                       \
    X(mciDriverNotify, 3, 0)                                                                       \
    X(mciDriverYield, 1, 0)                                                                        \
    X(mciExecute, 1, 0)                                                                            \
    X(mciFreeCommandResource, 1, 0)                                                                \
    X(mciGetCreatorTask, 1, 0)                                                                     \
    X(mciGetDeviceIDA, 1, 0)                                                                       \
    X(mciGetDeviceIDFromElementIDW, 2, 0)                                                          \
    X(mciGetDeviceIDW, 1, 0)                                                                       \
    X(mciGetDriverData, 1, 0)                                                                      \
    X(mciGetErrorStringA, 3, 0)                                                                    \
    X(mciGetErrorStringW, 3, 0)                                                                    \
    X(mciGetYieldProc, 2, 0)                                                                       \
    X(mciLoadCommandResource, 3, MCI_NO_COMMAND_TABLE)                                             \
    X(mciSendCommandA, 4, MCIERR_DEVICE_NOT_INSTALLED)                                             \
    X(mciSendCommandW, 4, MCIERR_DEVICE_NOT_INSTALLED)                                             \
    X(mciSendStringA, 4, MCIERR_DEVICE_NOT_INSTALLED)                                              \
    X(mciSendStringW, 4, MCIERR_DEVICE_NOT_INSTALLED)                                              \
    X(mciSetDriverData, 2, 0)                                                                      \
    X(mciSetYieldProc, 3, 0)                                                                       \
    X(midiConnect, 3, MMSYSERR_NODRIVER)                                                           \
    X(midiDisconnect, 3, MMSYSERR_NODRIVER)                                                        \
    X(midiInAddBuffer, 3, MMSYSERR_NODRIVER)                                                       \
    X(midiInClose, 1, MMSYSERR_NODRIVER)                                                           \
    X(midiInGetDevCapsA, 3, MMSYSERR_NODRIVER)                                                     \
    X(midiInGetDevCapsW, 3, MMSYSERR_NODRIVER)                                                     \
    X(midiInGetErrorTextA, 3, MMSYSERR_NODRIVER)                                                   \
    X(midiInGetErrorTextW, 3, MMSYSERR_NODRIVER)                                                   \
    X(midiInGetID, 2, MMSYSERR_NODRIVER)                                                           \
    X(midiInMessage, 4, MMSYSERR_NODRIVER)                                                         \
    X(midiInOpen, 5, MMSYSERR_NODRIVER)                                                            \
    X(midiInPrepareHeader, 3, MMSYSERR_NODRIVER)                                                   \
    X(midiInReset, 1, MMSYSERR_NODRIVER)                                                           \
    X(midiInStart, 1, MMSYSERR_NODRIVER)                                                           \
    X(midiInStop, 1, MMSYSERR_NODRIVER)                                                            \
    X(midiInUnprepareHeader, 3, MMSYSERR_NODRIVER)                                                 \
    X(midiOutCacheDrumPatches, 4, MMSYSERR_NODRIVER)                                               \
    X(midiOutCachePatches, 4, MMSYSERR_NODRIVER)                                                   \
    X(midiOutClose, 1, MMSYSERR_NODRIVER)                                                          \
    X(midiOutGetDevCapsA, 3, MMSYSERR_NODRIVER)                                                    \
    X(midiOutGetDevCapsW, 3, MMSYSERR_NODRIVER)                                                    \
    X(midiOutGetErrorTextA, 3, MMSYSERR_NODRIVER)                                                  \
    X(midiOutGetErrorTextW, 3, MMSYSERR_NODRIVER)                                                  \
    X(midiOutGetID, 2, MMSYSERR_NODRIVER)                                                          \
    X(midiOutGetVolume, 2, MMSYSERR_NODRIVER)                                                      \
    X(midiOutLongMsg, 3, MMSYSERR_NODRIVER)                                                        \
    X(midiOutMessage, 4, MMSYSERR_NODRIVER)                                                        \
    X(midiOutOpen, 5, MMSYSERR_NODRIVER)                                                           \
    X(midiOutPrepareHeader, 3, MMSYSERR_NODRIVER)                                                  \
    X(midiOutReset, 1, MMSYSERR_NODRIVER)                                                          \
    X(midiOutSetVolume, 2, MMSYSERR_NODRIVER)                                                      \
    X(midiOutShortMsg, 2, MMSYSERR_NODRIVER)                                                       \
    X(midiOutUnprepareHeader, 3, MMSYSERR_NODRIVER)                                                \
    X(midiStreamClose, 1, MMSYSERR_NODRIVER)                                                       \
    X(midiStreamOpen, 6, MMSYSERR_NODRIVER)                                                        \
    X(midiStreamOut, 3, MMSYSERR_NODRIVER)                                                         \
    X(midiStreamPause, 1, MMSYSERR_NODRIVER)                                                       \
    X(midiStreamPosition, 3, MMSYSERR_NODRIVER)                                                    \
    X(midiStreamProperty, 3, MMSYSERR_NODRIVER)                                                    \
    X(midiStreamRestart, 1, MMSYSERR_NODRIVER)                                                     \
    X(midiStreamStop, 1, MMSYSERR_NODRIVER)                                                        \
    X(mixerClose, 1, MMSYSERR_NODRIVER)                                                            \
    X(mixerGetControlDetailsA, 3, MMSYSERR_NODRIVER)                                               \
    X(mixerGetControlDetailsW, 3, MMSYSERR_NODRIVER)                                               \
    X(mixerGetDevCapsA, 3, MMSYSERR_NODRIVER)                                                      \
    X(mixerGetDevCapsW, 3, MMSYSERR_NODRIVER)                                                      \
    X(mixerGetID, 3, MMSYSERR_NODRIVER)                                                            \
    X(mixerGetLineControlsA, 3, MMSYSERR_NODRIVER)                                                 \
    X(mixerGetLineControlsW, 3, MMSYSERR_NODRIVER)                                                 \
    X(mixerGetLineInfoA, 3, MMSYSERR_NODRIVER)                                                     \
    X(mixerGetLineInfoW, 3, MMSYSERR_NODRIVER)                                                     \
    X(mixerMessage, 4, MMSYSERR_NODRIVER)                                                          \
    X(mixerOpen, 5, MMSYSERR_NODRIVER)                                                             \
    X(mixerSetControlDetails, 3, MMSYSERR_NODRIVER)                                                \
    X(mmioAdvance, 3, MMSYSERR_NOTSUPPORTED)                                                       \
    X(mmioAscend, 3, MMSYSERR_NOTSUPPORTED)                                                        \
    X(mmioClose, 2, MMSYSERR_NOTSUPPORTED)                                                         \
    X(mmioCreateChunk, 3, MMSYSERR_NOTSUPPORTED)                                                   \
    X(mmioDescend, 4, MMSYSERR_NOTSUPPORTED)                                                       \
    X(mmioFlush, 2, MMSYSERR_NOTSUPPORTED)                                                         \
    X(mmioGetInfo, 3, MMSYSERR_NOTSUPPORTED)                                                       \
    X(mmioInstallIOProc16, 3, 0)                                                                   \
    X(mmioInstallIOProcA, 3, 0)                                                                    \
    X(mmioInstallIOProcW, 3, 0)                                                                    \
    X(mmioOpenA, 3, 0)                                                                             \
    X(mmioOpenW, 3, 0)                                                                             \
    X(mmioRead, 3, -1)                                                                             \
    X(mmioRenameA, 4, MMSYSERR_NOTSUPPORTED)                                                       \
    X(mmioRenameW, 4, MMSYSERR_NOTSUPPORTED)                                                       \
    X(mmioSeek, 3, -1)                                                                             \
    X(mmioSendMessage, 4, 0)                                                                       \
    X(mmioSetBuffer, 4, MMSYSERR_NOTSUPPORTED)                                                     \
    X(mmioSetInfo, 3, MMSYSERR_NOTSUPPORTED)                                                       \
    X(mmioStringToFOURCCA, 2, 0)                                                                   \
    X(mmioStringToFOURCCW, 2, 0)                                                                   \
    X(mmioWrite, 3, -1)                                                                            \
    X(sndPlaySoundA, 2, FALSE)                                                                     \
    X(sndPlaySoundW, 2, FALSE)                                                                     \
    X(timeGetSystemTime, 2, TIMERR_NOCANDO)                                                        \
    X(timeKillEvent, 1, TIMERR_NOCANDO)                                                            \
    X(timeSetEvent, 5, 0)                                                                          \
    X(waveInAddBuffer, 3, MMSYSERR_NODRIVER)                                                       \
    X(waveInClose, 1, MMSYSERR_NODRIVER)                                                           \
    X(waveInGetDevCapsA, 3, MMSYSERR_NODRIVER)                                                     \
    X(waveInGetDevCapsW, 3, MMSYSERR_NODRIVER)                                                     \
    X(waveInGetErrorTextA, 3, MMSYSERR_NODRIVER)                                                   \
    X(waveInGetErrorTextW, 3, MMSYSERR_NODRIVER)                                                   \
    X(waveInGetID, 2, MMSYSERR_NODRIVER)                                                           \
    X(waveInGetPosition, 3, MMSYSERR_NODRIVER)                                                     \
    X(waveInMessage, 4, MMSYSERR_NODRIVER)                                                         \
    X(waveInOpen, 6, MMSYSERR_NODRIVER)                                                            \
    X(waveInPrepareHeader, 3, MMSYSERR_NODRIVER)                                                   \
    X(waveInReset, 1, MMSYSERR_NODRIVER)                                                           \
    X(waveInStart, 1, MMSYSERR_NODRIVER)                                                           \
    X(waveInStop, 1, MMSYSERR_NODRIVER)                                                            \
    X(waveInUnprepareHeader, 3, MMSYSERR_NODRIVER)                                                 \
    X(waveOutBreakLoop, 1, MMSYSERR_NODRIVER)                                                      \
    X(waveOutGetDevCapsW, 3, MMSYSERR_NODRIVER)                                                    \
    X(waveOutGetErrorTextW, 3, MMSYSERR_NODRIVER)
/* clang-format on */

enum
{
#define X(name, dwords, answer) Stub##name,
    WINMM_STUBS(X)
#undef X
        StubCount
};

static unsigned char said[StubCount];

#define X(name, dwords, answer)                                                                    \
    DWORD WINAPI name(DLL_STUB_PARAMETERS_##dwords)                                                \
    {                                                                                              \
        dll_stub_said("WINMM!" #name, &said[Stub##name]);                                          \
        return (DWORD) (answer);                                                                   \
    }
WINMM_STUBS(X)
#undef X
