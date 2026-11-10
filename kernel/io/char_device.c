/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "char_device.h"

#include "serial.h"

/*
 * Specification text, not a message of ours (ADR-003), and the reason the
 * framing lives here: WriteFile must contain no knowledge of the log format and
 * no knowledge of the UART (architecture.md section 5.9).
 */
#define CHAR_DEVICE_OUTPUT_MARKER "APP_STDOUT: "

/*
 * Held bytes go out one at a time rather than through serial_write, which stops
 * at a NUL. An application is entitled to write one, and a line that vanished
 * from the log at its first zero byte would be a translation of the output.
 * They stay out of the kernel log, which is the kernel's own (ADR-173).
 *
 * A line the application finished itself already ends in the newline it wrote,
 * so framing adds nothing. The only newline this device ever adds is the one
 * that closes a line it had to break early, because the log needs the next
 * marker to start where it can be read.
 */
static void emit_line(CharDevice *device, bool terminated)
{
    serial_write_unlogged(CHAR_DEVICE_OUTPUT_MARKER);

    for (uint32_t index = 0; index < device->pending; index++) {
        serial_putc_unlogged(device->line[index]);
    }

    if (!terminated) {
        serial_putc_unlogged('\n');
    }

    device->pending = 0;
}

void char_device_init(CharDevice *device, bool writable)
{
    device->writable = writable;
    device->readable = false;
    device->pending = 0;
    device->input = NULL;
    device->input_length = 0;
    device->input_position = 0;
}

void char_device_init_input(CharDevice *device, const uint8_t *bytes, uint32_t length)
{
    char_device_init(device, false);

    device->readable = true;
    device->input = bytes;
    device->input_length = length;
}

char_device_result_t char_device_write(CharDevice *device, const uint8_t *bytes, uint32_t count,
                                       uint32_t *written_out)
{
    *written_out = 0;

    if (!device->writable) {
        return CharDeviceNotWritable;
    }

    for (uint32_t index = 0; index < count; index++) {
        char byte = (char) bytes[index];

        device->line[device->pending] = byte;
        device->pending++;

        if (byte == '\n') {
            emit_line(device, true);
        } else if (device->pending == CHAR_DEVICE_LINE_CAPACITY) {
            emit_line(device, false);
        }
    }

    *written_out = count;

    return CharDeviceOk;
}

char_device_result_t char_device_read(CharDevice *device, uint8_t *bytes, uint32_t count,
                                      uint32_t *read_out)
{
    *read_out = 0;

    if (!device->readable) {
        return CharDeviceNotReadable;
    }

    uint32_t remaining = device->input_length - device->input_position;
    uint32_t taken = count < remaining ? count : remaining;

    for (uint32_t index = 0; index < taken; index++) {
        bytes[index] = device->input[device->input_position + index];
    }

    device->input_position += taken;
    *read_out = taken;

    return CharDeviceOk;
}

char_device_result_t char_device_commit(const CharDevice *device)
{
    return device->writable ? CharDeviceOk : CharDeviceNotWritable;
}

void char_device_flush(CharDevice *device)
{
    if (device->pending == 0) {
        return;
    }

    emit_line(device, false);
}
