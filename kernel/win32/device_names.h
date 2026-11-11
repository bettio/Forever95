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
 * comes before them (Q69NAME dev). Pure, so the host holds it to the trace.
 */

typedef enum
{
    /* A name like any other, COM5 among them. */
    DeviceNameNone,
    DeviceNameCon,
    DeviceNameNul,
    DeviceNameAux,
    DeviceNamePrn,
    /* COM1 to COM4 (PROVISIONAL past COM1: this machine's ports). */
    DeviceNameCom,
    /* LPT1 to LPT3 (PROVISIONAL past LPT1). */
    DeviceNameLpt,
    DeviceNameClock,
    /* LPT4 to LPT9: no device, and a path not found for most forms. */
    DeviceNameLptPast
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

/* What Windows 95 answered a device's name with, when CreateFileA asked for no access. */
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
} DeviceAnswers;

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
 * @brief What Windows 95 answered the calls on a device's name (Q69NAME dv)
 */
DeviceAnswers device_name_answers(device_name_t device, device_form_t form);

/**
 * @brief Whether GetFileType calls the device a character device, as all but
 *        CLOCK$ are (Q69NAME dv ty)
 */
bool device_name_is_character(device_name_t device);

#ifdef __cplusplus
}
#endif

#endif /* _DEVICE_NAMES_H_ */
