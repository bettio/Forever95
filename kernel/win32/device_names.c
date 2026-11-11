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
    {"CON", DeviceNameCon},      {"NUL", DeviceNameNul},      {"AUX", DeviceNameAux},
    {"PRN", DeviceNamePrn},      {"COM1", DeviceNameCom},     {"COM2", DeviceNameCom},
    {"COM3", DeviceNameCom},     {"COM4", DeviceNameCom},     {"LPT1", DeviceNameLpt},
    {"LPT2", DeviceNameLpt},     {"LPT3", DeviceNameLpt},     {"CLOCK$", DeviceNameClock},
    {"LPT4", DeviceNameLptPast}, {"LPT5", DeviceNameLptPast}, {"LPT6", DeviceNameLptPast},
    {"LPT7", DeviceNameLptPast}, {"LPT8", DeviceNameLptPast}, {"LPT9", DeviceNameLptPast},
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

/*
 * Q69NAME dv, CreateFileA asking for no access. GetFileAttributesA never
 * answers a device; a search finds one but by its colon form (and CLOCK$ by
 * its extension); NUL opens under every form, AUX, PRN and CLOCK$ under all
 * but the colon, CON, COM and LPT under their extension alone. LPT4 and past
 * are no path but by their colon form.
 */
DeviceAnswers device_name_answers(device_name_t device, device_form_t form)
{
    DeviceAnswers answers = {2, false, 2, false, 2};

    if (device == DeviceNameNone) {
        return answers;
    }
    if (device == DeviceNameLptPast) {
        if (form != DeviceFormColon) {
            answers.attributes_error = 3;
            answers.find_error = 3;
            answers.open_error = form == DeviceFormExtension ? 3 : 2;
        }
        return answers;
    }
    if (form == DeviceFormColon) {
        answers.opens = device == DeviceNameNul;
        return answers;
    }
    answers.found = !(device == DeviceNameClock && form == DeviceFormExtension);
    answers.find_error = answers.found ? 0 : 3;
    switch (device) {
    case DeviceNameCon:
    case DeviceNameCom:
    case DeviceNameLpt:
        answers.opens = form == DeviceFormExtension;
        break;
    default:
        answers.opens = true;
        break;
    }

    return answers;
}

bool device_name_is_character(device_name_t device)
{
    return device != DeviceNameClock;
}
