/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DEVICE_NAMES_H_
#define _DEVICE_NAMES_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The names Windows 95 keeps for its devices, whatever drive or directory
 * comes before them (Q69NAME dev), and what an open device answers (Q75FIO2
 * dop, dvo, port). Pure, so the host holds it to the traces.
 */

typedef enum
{
    /* A name like any other, COM5 among them. */
    DeviceNameNone,
    DeviceNameCon,
    DeviceNameNul,
    DeviceNameAux,
    DeviceNamePrn,
    /* COM1, a port the reference machine has, as this one does. */
    DeviceNameCom,
    /* LPT1, likewise. */
    DeviceNameLpt,
    DeviceNameClock,
    /* LPT4 to LPT9: no device, and a path not found for most forms. */
    DeviceNameLptPast,
    /* COM2 to COM4: a device's name, for a port the machine lacks (Q75FIO2 port). */
    DeviceNameComAbsent,
    /* LPT2 and LPT3, likewise. */
    DeviceNameLptAbsent
} device_name_t;

/* How the device's name was written. */
typedef enum
{
    /* "CON" */
    DeviceFormBare,
    /* "CON.txt" */
    DeviceFormExtension,
    /* "CON:" */
    DeviceFormColon,
    /* "C:\\W95T\\CON", a directory before it */
    DeviceFormDirectory,
    /* "CON." */
    DeviceFormDot
} device_form_t;

/* What Windows 95 answered a device's name with. */
typedef struct
{
    /* GetFileAttributesA's error; it answers INVALID_FILE_ATTRIBUTES. */
    uint32_t attributes_error;
    /* FindFirstFileA finds the device, an entry of its name, or fails with find_error. */
    bool found;
    uint32_t find_error;
    /* CreateFileA opens it, or fails with open_error. */
    bool opens;
    uint32_t open_error;
    /* The last error an open leaves, 0 to keep it (LPT1's 2250, Q75FIO2 dvo). */
    uint32_t opened_error;
} DeviceAnswers;

/* The calls an open device answers without a file behind it (Q75FIO2 dop). */
typedef enum
{
    DeviceCallFlush,
    DeviceCallSetEnd,
    DeviceCallSize,
    /* LockFile and UnlockFile. */
    DeviceCallLock,
    DeviceCallTimes,
    DeviceCallSetTimes,
    DeviceCallInformation
} device_call_t;

/* A device's name, "CLOCK$" the longest, and its NUL. */
#define DEVICE_NAME_SIZE 8U

/**
 * @brief The device a name names, how it was written, and the device's name
 *        as a search finds it, in capitals ("CON", "COM1", "CLOCK$")
 *
 * The last name of the path counts, up to a '.' or ':' after it, in any case.
 */
device_name_t device_name_of(const char *name, device_form_t *form_out,
                             char found_out[DEVICE_NAME_SIZE]);

/**
 * @brief What Windows 95 answered the calls on a device's name, CreateFileA
 *        asking for no access (Q69NAME dv) or for some (Q75FIO2 dvo, port)
 */
DeviceAnswers device_name_answers(device_name_t device, device_form_t form, bool access);

/**
 * @brief The error a call on an open device fails with, or 0 when it is done
 *        with the last error kept: GetFileSize then answers 0
 */
uint32_t device_name_call(device_name_t device, device_call_t call);

/**
 * @brief Whether GetFileType calls the device a character device, as all but
 *        CLOCK$ are (Q69NAME dv ty)
 */
bool device_name_is_character(device_name_t device);

#ifdef __cplusplus
}
#endif

#endif /* _DEVICE_NAMES_H_ */
