/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SOUND's built entries, as KERNEL's are listed (k16_registry.h): every one of
 * MMSOUND.DRV's, each with the bytes its arguments take.
 */
#ifndef _W16HOST_SND16_REGISTRY_H_
#define _W16HOST_SND16_REGISTRY_H_

#define W16_SOUND_ENTRIES(X)                                                                       \
    X(1, OPENSOUND, W16Pascal, 0, snd16_OpenSound)                                                 \
    X(2, CLOSESOUND, W16Pascal, 0, snd16_NoDevice)                                                 \
    X(3, SETVOICEQUEUESIZE, W16Pascal, 4, snd16_NoDevice)                                          \
    X(4, SETVOICENOTE, W16Pascal, 8, snd16_NoDevice)                                               \
    X(5, SETVOICEACCENT, W16Pascal, 10, snd16_NoDevice)                                            \
    X(6, SETVOICEENVELOPE, W16Pascal, 6, snd16_NoDevice)                                           \
    X(7, SETSOUNDNOISE, W16Pascal, 4, snd16_NoDevice)                                              \
    X(8, SETVOICESOUND, W16Pascal, 8, snd16_NoDevice)                                              \
    X(9, STARTSOUND, W16Pascal, 0, snd16_NoDevice)                                                 \
    X(10, STOPSOUND, W16Pascal, 0, snd16_NoDevice)                                                 \
    X(11, WAITSOUNDSTATE, W16Pascal, 2, snd16_NoDevice)                                            \
    X(12, SYNCALLVOICES, W16Pascal, 0, snd16_NoDevice)                                             \
    X(13, COUNTVOICENOTES, W16Pascal, 2, snd16_NoDevice)                                           \
    X(14, GETTHRESHOLDEVENT, W16Pascal, 0, snd16_NoDevice)                                         \
    X(15, GETTHRESHOLDSTATUS, W16Pascal, 0, snd16_NoDevice)                                        \
    X(16, SETVOICETHRESHOLD, W16Pascal, 4, snd16_NoDevice)                                         \
    X(17, DOBEEP, W16Pascal, 2, snd16_NoDevice)                                                    \
    X(18, WEP, W16Pascal, 2, snd16_Wep)

#endif /* _W16HOST_SND16_REGISTRY_H_ */
