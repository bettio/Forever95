/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * The names Windows 95 keeps for its devices, against every "dv" line of
 * Q69NAME, read from its trace at run time: each device's name written five
 * ways, as the probe wrote them (Q69NAME.C, q69_device_name), and what
 * GetFileAttributesA, FindFirstFileA and CreateFileA asking for no access
 * answered; then Q75FIO2's opens asking for access and the calls an open
 * device answers.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "device_names.h"

#define DEVICES_STRINGIFY_INNER(x) #x
#define DEVICES_STRINGIFY(x) DEVICES_STRINGIFY_INNER(x)
#define DEVICES_RESULTS DEVICES_STRINGIFY(FOREVER95_W95T_RESULTS)

/* The probe's work directory, which its fourth form puts before the name. */
#define DEVICES_WORK "C:\\W95T\\TMP\\Q69"

/* A field's value after its "|key=", into out; NULL when the line has none. */
static const char *devices_field(const char *line, const char *key, char *out, size_t size)
{
    const char *at = strstr(line, key);
    size_t length = 0;

    if (at == NULL) {
        return NULL;
    }
    at += strlen(key);
    while (at[length] != '\0' && at[length] != '|' && at[length] != '\n' && at[length] != '\r' &&
           length + 1 < size) {
        length++;
    }
    memcpy(out, at, length);
    out[length] = '\0';

    return out;
}

/* An error field: "keep" for none set. */
static uint32_t devices_error(const char *line, const char *key)
{
    char value[16];

    if (devices_field(line, key, value, sizeof(value)) == NULL || strcmp(value, "keep") == 0) {
        return 0;
    }

    return (uint32_t) strtoul(value, NULL, 10);
}

static void devices_name(char *out, size_t size, const char *device, const char *form)
{
    snprintf(out, size, "%s%s%s", strcmp(form, "dir") == 0 ? DEVICES_WORK "\\" : "", device,
             strcmp(form, "txt") == 0     ? ".txt"
             : strcmp(form, "colon") == 0 ? ":"
             : strcmp(form, "dot") == 0   ? "."
                                          : "");
}

static void test_q69(void)
{
    FILE *file = fopen(DEVICES_RESULTS "/Q69NAME.TXT", "rb");
    char line[256];
    uint32_t checked = 0;

    host_expect("the Q69NAME trace can be read", file != NULL);
    if (file == NULL) {
        return;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        char device[16];
        char form[16];
        char value[16];
        char name[64];
        char found[DEVICE_NAME_SIZE];
        device_form_t shape;

        if (strncmp(line, "Q69NAME|dv|", 11) != 0) {
            continue;
        }
        devices_field(line, "|d=", device, sizeof(device));
        devices_field(line, "|f=", form, sizeof(form));
        devices_name(name, sizeof(name), device, form);

        device_name_t kind = device_name_of(name, &shape, found);
        DeviceAnswers answers = device_name_answers(kind, shape, false);
        bool found_expected =
            devices_field(line, "|fo=", value, sizeof(value)) != NULL && strcmp(value, "1") == 0;
        bool opens_expected =
            devices_field(line, "|co=", value, sizeof(value)) != NULL && strcmp(value, "1") == 0;

        line[strcspn(line, "\r\n")] = '\0';
        host_expect(line,
                    answers.attributes_error == devices_error(line, "|ae=") &&
                        answers.found == found_expected &&
                        (found_expected || answers.find_error == devices_error(line, "|fe=")) &&
                        answers.opens == opens_expected &&
                        (opens_expected || answers.open_error == devices_error(line, "|ce=")));
        if (kind != DeviceNameNone) {
            host_expect("the device's name, in capitals", strcmp(found, device) == 0);
        }
        if (opens_expected && devices_field(line, "|ty=", value, sizeof(value)) != NULL) {
            host_expect("the device's type",
                        device_name_is_character(kind) == (strcmp(value, "2") == 0));
        }
        checked++;
    }
    fclose(file);
    host_expect_u32("Q69NAME's dv lines", checked, 45);
}

/* One access of a dvo line ("r", "w" or "rw"): opened or refused as Windows 95 did, or not asked.
 */
static void test_q75_access(const char *line, device_name_t kind, device_form_t shape,
                            const char *access)
{
    char key[8];
    char value[16];
    DeviceAnswers answers = device_name_answers(kind, shape, true);

    snprintf(key, sizeof(key), "|%s=", access);
    if (devices_field(line, key, value, sizeof(value)) == NULL || strcmp(value, "x") == 0) {
        return;
    }

    bool opens = strcmp(value, "1") == 0;

    snprintf(key, sizeof(key), "|%se=", access);
    host_expect(line,
                answers.opens == opens && (opens ? answers.opened_error : answers.open_error) ==
                                              devices_error(line, key));
}

/* A dop line: the call answered on an open NUL or COM1, done or refused with an error. */
static void test_q75_call(const char *line)
{
    static const struct
    {
        const char *op;
        device_call_t call;
    } calls[] = {
        {"flush", DeviceCallFlush},      {"end", DeviceCallSetEnd},
        {"size", DeviceCallSize},        {"lock", DeviceCallLock},
        {"unlock", DeviceCallLock},      {"gettime", DeviceCallTimes},
        {"settime", DeviceCallSetTimes}, {"info", DeviceCallInformation},
    };
    char device[16];
    char op[16];

    devices_field(line, "|d=", device, sizeof(device));
    devices_field(line, "|op=", op, sizeof(op));
    if (strcmp(op, "type") == 0) {
        return;
    }
    for (size_t i = 0; i < sizeof(calls) / sizeof(calls[0]); i++) {
        if (strcmp(calls[i].op, op) == 0) {
            device_name_t kind = strcmp(device, "nul") == 0 ? DeviceNameNul : DeviceNameCom;

            host_expect(line,
                        device_name_call(kind, calls[i].call) == devices_error(line, "|err="));
            return;
        }
    }
    host_expect("a dop line's call is known", false);
}

/*
 * Q75FIO2: NUL, COM1, AUX, LPT1 and PRN opened for reading, writing or both
 * (dvo), the ports the machine lacks opened with no access and with both
 * (port), and the calls an open NUL and COM1 answer (dop).
 */
static void test_q75(void)
{
    FILE *file = fopen(DEVICES_RESULTS "/Q75FIO2.TXT", "rb");
    char line[256];
    uint32_t opens = 0;
    uint32_t ports = 0;
    uint32_t calls = 0;

    host_expect("the Q75FIO2 trace can be read", file != NULL);
    if (file == NULL) {
        return;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        char device[16];
        char form[16];
        char value[16];
        char name[64];
        char found[DEVICE_NAME_SIZE];
        device_form_t shape;

        line[strcspn(line, "\r\n")] = '\0';
        if (strncmp(line, "Q75FIO2|dvo|", 12) == 0) {
            devices_field(line, "|d=", device, sizeof(device));
            devices_field(line, "|f=", form, sizeof(form));
            snprintf(name, sizeof(name), "%s%s%s",
                     strcmp(form, "dir") == 0 ? "C:\\W95T\\TMP\\Q75\\" : "", device,
                     strcmp(form, "colon") == 0 ? ":" : "");

            device_name_t kind = device_name_of(name, &shape, found);

            test_q75_access(line, kind, shape, "r");
            test_q75_access(line, kind, shape, "w");
            test_q75_access(line, kind, shape, "rw");
            opens++;
        } else if (strncmp(line, "Q75FIO2|port|", 13) == 0) {
            devices_field(line, "|d=", device, sizeof(device));

            device_name_t kind = device_name_of(device, &shape, found);
            DeviceAnswers asked_none = device_name_answers(kind, shape, false);
            DeviceAnswers asked_both = device_name_answers(kind, shape, true);

            host_expect(line, asked_none.attributes_error == devices_error(line, "|ae=") &&
                                  asked_none.found &&
                                  devices_field(line, "|fo=", value, sizeof(value)) != NULL &&
                                  strcmp(value, "1") == 0 && !asked_none.opens &&
                                  asked_none.open_error == devices_error(line, "|ce=") &&
                                  !asked_both.opens &&
                                  asked_both.open_error == devices_error(line, "|rwe="));
            ports++;
        } else if (strncmp(line, "Q75FIO2|dop|", 12) == 0) {
            test_q75_call(line);
            calls++;
        }
    }
    fclose(file);
    host_expect_u32("Q75FIO2's dvo lines", opens, 15);
    host_expect_u32("Q75FIO2's port lines", ports, 5);
    host_expect_u32("Q75FIO2's dop lines", calls, 18);
}

void test_device_names(void)
{
    char found[DEVICE_NAME_SIZE];
    device_form_t form;

    test_q69();
    test_q75();
    host_expect("COM5 is a name", device_name_of("COM5", &form, found) == DeviceNameNone);
    host_expect("a longer name is a name",
                device_name_of("CONSOLE.TXT", &form, found) == DeviceNameNone);
    host_expect("in small letters", device_name_of("c:nul", &form, found) == DeviceNameNul &&
                                        form == DeviceFormBare && strcmp(found, "NUL") == 0);
    host_expect("after a forward slash", device_name_of("a/prn.x", &form, found) == DeviceNamePrn &&
                                             form == DeviceFormExtension);
}
