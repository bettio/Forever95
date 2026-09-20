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
    CharDeviceNotWritable
} char_device_result_t;

typedef struct
{
    bool writable;
    uint32_t pending;
    char line[CHAR_DEVICE_LINE_CAPACITY];
} CharDevice;

/**
 * @brief Prepare a character device
 *
 * @param device Device to prepare
 * @param writable Whether the device accepts writes at all
 */
void char_device_init(CharDevice *device, bool writable);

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
