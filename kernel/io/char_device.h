/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _CHAR_DEVICE_H_
#define _CHAR_DEVICE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/*
 * How much of a line the device will hold before it has to say something. A
 * program that writes a megabyte without a newline must not lose any of it, so
 * reaching the end of the buffer emits what is there rather than dropping or
 * truncating it.
 */
#define CHAR_DEVICE_LINE_CAPACITY 128

typedef enum
{
    CharDeviceOk,
    CharDeviceNotWritable,
    CharDeviceNotReadable
} char_device_result_t;

typedef struct
{
    bool writable;
    bool readable;
    uint32_t pending;
    char line[CHAR_DEVICE_LINE_CAPACITY];
    const uint8_t *input;
    uint32_t input_length;
    uint32_t input_position;
} CharDevice;

/**
 * @brief Prepare a character device
 *
 * @param device Device to prepare
 * @param writable Whether the device accepts writes at all
 */
void char_device_init(CharDevice *device, bool writable);

/**
 * @brief Prepare an input device over bytes that are already in memory
 *
 * The device does not copy the bytes, so they have to outlive it. An input
 * device never accepts writes.
 *
 * @param device Device to prepare
 * @param bytes What the device will hand out, in order; may be NULL when
 *              length is zero
 * @param length How many bytes there are; zero is an input that has already
 *               ended
 */
void char_device_init_input(CharDevice *device, const uint8_t *bytes, uint32_t length);

/**
 * @brief Accept bytes from an application
 *
 * Every byte is passed through exactly as given: nothing is added, removed or
 * translated, so a CR or a NUL in the middle of a write reaches the log
 * unaltered. What the device adds is framing, and only around whole lines.
 *
 * @param device Device to write to
 * @param bytes Bytes to write, not required to be NUL terminated
 * @param count How many bytes to write; zero is a success that writes nothing
 * @param written_out Receives the number of bytes accepted
 * @return CharDeviceNotWritable if the device is not an output, CharDeviceOk
 *         otherwise
 */
char_device_result_t char_device_write(CharDevice *device, const uint8_t *bytes, uint32_t count,
                                       uint32_t *written_out);

/**
 * @brief Hand bytes to an application
 *
 * Bytes come out exactly as they went in, and reading them emits nothing: an
 * input that appeared in the log framed as output would look like something
 * the program wrote. Once the input is used up every read succeeds with zero
 * bytes, which is how the end of it is reported.
 *
 * @param device Device to read from
 * @param[out] bytes Receives up to count bytes
 * @param count Most bytes to hand out; zero is a success that consumes nothing
 * @param read_out Receives the number of bytes handed out
 * @return CharDeviceNotReadable if the device is not an input, CharDeviceOk
 *         otherwise
 */
char_device_result_t char_device_read(CharDevice *device, uint8_t *bytes, uint32_t count,
                                      uint32_t *read_out);

/**
 * @brief Make everything written so far durable, which for this device it is
 *
 * Nothing is emitted. A partial line pushed out here would reach the log as
 * two lines where the program wrote one, which is the per-call framing the
 * device exists to avoid (ADR-028, ADR-040); the next newline or the flush at
 * termination carries it.
 *
 * @return CharDeviceNotWritable if the device is not an output, CharDeviceOk
 *         otherwise
 */
char_device_result_t char_device_commit(const CharDevice *device);

/**
 * @brief Emit whatever the device is still holding
 *
 * A program that never finishes its last line has still written those bytes,
 * so they have to reach the log before the process is gone.
 */
void char_device_flush(CharDevice *device);

#ifdef __cplusplus
}
#endif

#endif /* _CHAR_DEVICE_H_ */
