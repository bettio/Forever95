/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * MMSYSTEM's built entries, as KERNEL's are listed (k16_registry.h), each with
 * the bytes its arguments take (ADR-392). The rest end the task as any entry
 * not built does.
 */
#ifndef _W16HOST_MM16_REGISTRY_H_
#define _W16HOST_MM16_REGISTRY_H_

#define W16_MMSYSTEM_ENTRIES(X)                                                                    \
    X(1, WEP, W16Pascal, 2, mm16_Wep)                                                              \
    X(2, SNDPLAYSOUND, W16Pascal, 6, mm16_sndPlaySound)                                            \
    X(3, PLAYSOUND, W16Pascal, 10, mm16_PlaySound)                                                 \
    X(5, MMSYSTEMGETVERSION, W16Pascal, 0, mm16_mmsystemGetVersion)                                \
    X(101, JOYGETNUMDEVS, W16Pascal, 0, mm16_NoDevices)                                            \
    X(201, MIDIOUTGETNUMDEVS, W16Pascal, 0, mm16_NoDevices)                                        \
    X(301, MIDIINGETNUMDEVS, W16Pascal, 0, mm16_NoDevices)                                         \
    X(350, AUXGETNUMDEVS, W16Pascal, 0, mm16_NoDevices)                                            \
    X(401, WAVEOUTGETNUMDEVS, W16Pascal, 0, mm16_waveOutGetNumDevs)                                \
    X(402, WAVEOUTGETDEVCAPS, W16Pascal, 8, mm16_waveOutGetDevCaps)                                \
    X(403, WAVEOUTGETERRORTEXT, W16Pascal, 8, mm16_waveOutGetErrorText)                            \
    X(501, WAVEINGETNUMDEVS, W16Pascal, 0, mm16_NoDevices)                                         \
    X(601, TIMEGETSYSTEMTIME, W16Pascal, 6, mm16_timeGetSystemTime)                                \
    X(602, TIMESETEVENT, W16Pascal, 14, mm16_timeSetEvent)                                         \
    X(603, TIMEKILLEVENT, W16Pascal, 2, mm16_timeKillEvent)                                        \
    X(604, TIMEGETDEVCAPS, W16Pascal, 6, mm16_timeGetDevCaps)                                      \
    X(605, TIMEBEGINPERIOD, W16Pascal, 2, mm16_timePeriod)                                         \
    X(606, TIMEENDPERIOD, W16Pascal, 2, mm16_timePeriod)                                           \
    X(607, TIMEGETTIME, W16Pascal, 0, mm16_timeGetTime)                                            \
    X(701, MCISENDCOMMAND, W16Pascal, 12, mm16_mciSendCommand)                                     \
    X(706, MCIGETERRORSTRING, W16Pascal, 10, mm16_mciGetErrorString)                               \
    X(800, MIXERGETNUMDEVS, W16Pascal, 0, mm16_NoDevices)                                          \
    X(1210, MMIOOPEN, W16Pascal, 12, mm16_mmioOpen)                                                \
    X(1211, MMIOCLOSE, W16Pascal, 4, mm16_mmioClose)                                               \
    X(1212, MMIOREAD, W16Pascal, 10, mm16_mmioRead)                                                \
    X(1214, MMIOSEEK, W16Pascal, 8, mm16_mmioSeek)                                                 \
    X(1223, MMIODESCEND, W16Pascal, 12, mm16_mmioDescend)                                          \
    X(1224, MMIOASCEND, W16Pascal, 8, mm16_mmioAscend)

#endif /* _W16HOST_MM16_REGISTRY_H_ */
