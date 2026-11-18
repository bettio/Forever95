/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <stddef.h>

#include "device_names.h"

typedef struct
{
    const char *name;
    device_name_t device;
} DeviceNameEntry;

/* COM5 is no device (Q69NAME dv COM5); LPT4 and past answer as no path. */
static const DeviceNameEntry device_names[] = {
    {"CON", DeviceNameCon},        {"NUL", DeviceNameNul},        {"AUX", DeviceNameAux},
    {"PRN", DeviceNamePrn},        {"COM1", DeviceNameCom},       {"COM2", DeviceNameComAbsent},
    {"COM3", DeviceNameComAbsent}, {"COM4", DeviceNameComAbsent}, {"LPT1", DeviceNameLpt},
    {"LPT2", DeviceNameLptAbsent}, {"LPT3", DeviceNameLptAbsent}, {"CLOCK$", DeviceNameClock},
    {"LPT4", DeviceNameLptPast},   {"LPT5", DeviceNameLptPast},   {"LPT6", DeviceNameLptPast},
    {"LPT7", DeviceNameLptPast},   {"LPT8", DeviceNameLptPast},   {"LPT9", DeviceNameLptPast},
};

static char capital(char c)
{
    return c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
}

static bool same_text(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

device_name_t device_name_of(const char *name, device_form_t *form_out,
                             char found_out[DEVICE_NAME_SIZE])
{
    const char *last = name;
    bool directory = false;

    for (const char *at = name; *at != '\0'; at++) {
        if (*at == '\\' || *at == '/') {
            last = at + 1;
            directory = true;
        } else if (*at == ':' && at == name + 1) {
            last = at + 1;
        }
    }

    size_t length = 0;

    while (last[length] != '\0' && last[length] != '.' && last[length] != ':') {
        length++;
    }
    if (length == 0 || length >= DEVICE_NAME_SIZE) {
        return DeviceNameNone;
    }
    for (size_t i = 0; i < length; i++) {
        found_out[i] = capital(last[i]);
    }
    found_out[length] = '\0';

    const char *rest = last + length;

    if (rest[0] == ':') {
        *form_out = DeviceFormColon;
    } else if (rest[0] == '.') {
        *form_out = rest[1] == '\0' ? DeviceFormDot : DeviceFormExtension;
    } else {
        *form_out = directory ? DeviceFormDirectory : DeviceFormBare;
    }

    for (size_t i = 0; i < sizeof(device_names) / sizeof(device_names[0]); i++) {
        if (same_text(found_out, device_names[i].name)) {
            return device_names[i].device;
        }
    }

    return DeviceNameNone;
}

/* The errors Windows 95 answers with, by their Windows names (abi.h is not built for the host). */
#define DEVICE_INVALID_FUNCTION 1U
#define DEVICE_FILE_NOT_FOUND 2U
#define DEVICE_PATH_NOT_FOUND 3U
#define DEVICE_INVALID_HANDLE 6U
#define DEVICE_NOT_SUPPORTED 50U
#define DEVICE_NOT_CONNECTED 2250U

/*
 * Q69NAME dv, CreateFileA asking for no access. GetFileAttributesA never
 * answers a device; a search finds one but by its colon form (and CLOCK$ by
 * its extension); NUL opens under every form, AUX, PRN and CLOCK$ under all
 * but the colon, CON, COM and LPT under their extension alone. LPT4 and past
 * are no path but by their colon form.
 *
 * Q75FIO2 dvo and port, asking for access: COM1 and LPT1 open bare, with a
 * colon and below a directory, LPT1 leaving 2250 (PROVISIONAL for their
 * other forms); a port the machine lacks opens under none (PROVISIONAL but
 * bare). The other devices answer as they do asked for no access.
 */
DeviceAnswers device_name_answers(device_name_t device, device_form_t form, bool access)
{
    DeviceAnswers answers = {DEVICE_FILE_NOT_FOUND, false, DEVICE_FILE_NOT_FOUND, false,
                             DEVICE_FILE_NOT_FOUND, 0};
    bool port = device == DeviceNameCom || device == DeviceNameLpt;

    if (device == DeviceNameNone) {
        return answers;
    }
    if (device == DeviceNameLptPast) {
        if (form != DeviceFormColon) {
            answers.attributes_error = DEVICE_PATH_NOT_FOUND;
            answers.find_error = DEVICE_PATH_NOT_FOUND;
            answers.open_error =
                form == DeviceFormExtension ? DEVICE_PATH_NOT_FOUND : DEVICE_FILE_NOT_FOUND;
        }
        return answers;
    }
    if (form == DeviceFormColon) {
        answers.opens = device == DeviceNameNul || (access && port);
    } else {
        answers.found = !(device == DeviceNameClock && form == DeviceFormExtension);
        answers.find_error = answers.found ? 0 : DEVICE_PATH_NOT_FOUND;
        switch (device) {
        case DeviceNameCon:
        case DeviceNameCom:
        case DeviceNameLpt:
        case DeviceNameComAbsent:
        case DeviceNameLptAbsent:
            answers.opens = form == DeviceFormExtension || (access && port);
            break;
        default:
            answers.opens = true;
            break;
        }
    }
    if (access && (device == DeviceNameComAbsent || device == DeviceNameLptAbsent)) {
        answers.opens = false;
    }
    if (access && device == DeviceNameLpt && answers.opens) {
        answers.opened_error = DEVICE_NOT_CONNECTED;
    }

    return answers;
}

/*
 * Q75FIO2 dop: NUL flushes, ends, and gets and sets times, doing nothing with
 * the last error kept, and has no locks (1); COM1 flushes alike and refuses
 * the rest as a handle it has no use for (6); neither has information (50).
 * Every other device answers as COM1 (PROVISIONAL).
 */
uint32_t device_name_call(device_name_t device, device_call_t call)
{
    if (call == DeviceCallInformation) {
        return DEVICE_NOT_SUPPORTED;
    }
    if (device == DeviceNameNul) {
        return call == DeviceCallLock ? DEVICE_INVALID_FUNCTION : 0;
    }

    return call == DeviceCallFlush ? 0 : DEVICE_INVALID_HANDLE;
}

bool device_name_is_character(device_name_t device)
{
    return device != DeviceNameClock;
}
