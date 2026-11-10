/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "char_device.h"

/*
 * The device is the only thing that writes application bytes to the UART, so
 * here the UART is a buffer. These are the real serial entry points: the host
 * build does not compile the i386 driver, so defining them captures every byte
 * the device emits, in order, including the ones a string function would stop
 * at.
 */
#define CAPTURE_CAPACITY 1024

static char capture[CAPTURE_CAPACITY];
static size_t capture_length;

void serial_putc_unlogged(char ch)
{
    if (capture_length < CAPTURE_CAPACITY) {
        capture[capture_length] = ch;
        capture_length++;
    }
}

void serial_write_unlogged(const char *text)
{
    for (size_t index = 0; text[index] != '\0'; index++) {
        serial_putc_unlogged(text[index]);
    }
}

static void capture_reset(void)
{
    capture_length = 0;
    memset(capture, 0, sizeof(capture));
}

static void write_text(CharDevice *device, const char *text, uint32_t *written_out)
{
    char_device_write(device, (const uint8_t *) text, (uint32_t) strlen(text), written_out);
}

static void expect_capture(const char *what, const char *expected)
{
    bool same =
        capture_length == strlen(expected) && memcmp(capture, expected, capture_length) == 0;

    host_expect(what, same);

    if (!same) {
        host_expect_u32("captured length", (uint32_t) capture_length, (uint32_t) strlen(expected));
    }
}

static void test_one_line(void)
{
    CharDevice device;
    uint32_t written = 0;

    capture_reset();
    char_device_init(&device, true);

    write_text(&device, "A\n", &written);

    host_expect_u32("all bytes accepted", written, 2);
    expect_capture("one write, one line", "APP_STDOUT: A\n");
}

/*
 * The M8 property: a line built by more than one call is still one line, and
 * the CR the program wrote is still in it. A device that framed per call would
 * pass every other check here and fail this one.
 */
static void test_accumulates_across_calls(void)
{
    CharDevice device;
    uint32_t written = 0;

    capture_reset();
    char_device_init(&device, true);

    write_text(&device, "HELLO", &written);
    host_expect("nothing emitted before the newline", capture_length == 0);

    write_text(&device, "\r\n", &written);
    expect_capture("two calls, one line", "APP_STDOUT: HELLO\r\n");
}

static void test_tail_flushed(void)
{
    CharDevice device;
    uint32_t written = 0;

    capture_reset();
    char_device_init(&device, true);

    write_text(&device, "TAIL", &written);
    char_device_flush(&device);

    expect_capture("unterminated tail is flushed", "APP_STDOUT: TAIL\n");

    capture_reset();
    char_device_flush(&device);

    host_expect("a second flush emits nothing", capture_length == 0);
}

static void test_two_lines_in_one_write(void)
{
    CharDevice device;
    uint32_t written = 0;

    capture_reset();
    char_device_init(&device, true);

    write_text(&device, "ONE\nTWO\n", &written);

    expect_capture("two lines, two markers", "APP_STDOUT: ONE\nAPP_STDOUT: TWO\n");
}

/* Neither a NUL nor a high byte may be treated as anything but a byte. */
static void test_bytes_pass_through(void)
{
    CharDevice device;
    uint32_t written = 0;
    const uint8_t bytes[] = {'A', 0x00, 0x80, '\n'};

    capture_reset();
    char_device_init(&device, true);

    char_device_write(&device, bytes, sizeof(bytes), &written);

    host_expect("all four bytes accepted", written == 4);
    host_expect("nothing was dropped at the NUL", capture_length == strlen("APP_STDOUT: ") + 4);
    host_expect("the NUL survived", capture[strlen("APP_STDOUT: ") + 1] == 0x00);
    host_expect("the high byte survived", (uint8_t) capture[strlen("APP_STDOUT: ") + 2] == 0x80);
}

/*
 * A program that never writes a newline must not lose output, so the buffer
 * filling up is a break rather than a truncation: every byte still appears, in
 * order, across two markers.
 */
static void test_over_capacity(void)
{
    CharDevice device;
    uint32_t written = 0;
    uint8_t bytes[CHAR_DEVICE_LINE_CAPACITY + 10];
    size_t marker_length = strlen("APP_STDOUT: ");

    for (size_t index = 0; index < sizeof(bytes); index++) {
        bytes[index] = (uint8_t) ('a' + index % 26);
    }

    capture_reset();
    char_device_init(&device, true);

    char_device_write(&device, bytes, (uint32_t) sizeof(bytes), &written);
    char_device_flush(&device);

    host_expect("every byte accepted", written == sizeof(bytes));
    host_expect("broken into two markers", capture_length == 2 * marker_length + sizeof(bytes) + 2);
    host_expect("first chunk is the first capacity bytes",
                memcmp(capture + marker_length, bytes, CHAR_DEVICE_LINE_CAPACITY) == 0);
    host_expect("second chunk is the remainder",
                memcmp(capture + 2 * marker_length + CHAR_DEVICE_LINE_CAPACITY + 1,
                       bytes + CHAR_DEVICE_LINE_CAPACITY, 10) == 0);
}

static void test_zero_count(void)
{
    CharDevice device;
    uint32_t written = 0xFFFFFFFFU;

    capture_reset();
    char_device_init(&device, true);

    host_expect("zero bytes is a success",
                char_device_write(&device, (const uint8_t *) "", 0, &written) == CharDeviceOk);
    host_expect_u32("zero bytes written", written, 0);
    host_expect("zero bytes emits nothing", capture_length == 0);
}

static void test_not_writable(void)
{
    CharDevice device;
    uint32_t written = 0xFFFFFFFFU;

    capture_reset();
    char_device_init_input(&device, (const uint8_t *) "IN", 2);

    host_expect("an input device refuses", char_device_write(&device, (const uint8_t *) "X\n", 2,
                                                             &written) == CharDeviceNotWritable);
    host_expect_u32("a refused write wrote nothing", written, 0);
    host_expect("a refused write emits nothing", capture_length == 0);
}

/*
 * The M16 echo reads with a buffer smaller than its input, so the device has
 * to resume where the last read stopped rather than start over or skip ahead.
 */
static void test_read_in_pieces(void)
{
    CharDevice device;
    uint8_t buffer[4] = {0};
    uint32_t read = 0xFFFFFFFFU;

    capture_reset();
    char_device_init_input(&device, (const uint8_t *) "abc", 3);

    host_expect("first read succeeds", char_device_read(&device, buffer, 2, &read) == CharDeviceOk);
    host_expect_u32("first read is two bytes", read, 2);
    host_expect("first read is the start", buffer[0] == 'a' && buffer[1] == 'b');

    host_expect("second read succeeds",
                char_device_read(&device, buffer, 2, &read) == CharDeviceOk);
    host_expect_u32("second read is what was left", read, 1);
    host_expect("second read resumes", buffer[0] == 'c');

    host_expect("reading emits nothing", capture_length == 0);
}

/* The end of the input is a success with no bytes, and it stays that way. */
static void test_read_end_is_sticky(void)
{
    CharDevice device;
    uint8_t buffer[4] = {0x5A, 0x5A, 0x5A, 0x5A};
    uint32_t read = 0xFFFFFFFFU;

    char_device_init_input(&device, (const uint8_t *) "x", 1);
    char_device_read(&device, buffer, sizeof(buffer), &read);
    buffer[0] = 0x5A;

    for (int attempt = 0; attempt < 2; attempt++) {
        read = 0xFFFFFFFFU;
        host_expect("a read at the end succeeds",
                    char_device_read(&device, buffer, sizeof(buffer), &read) == CharDeviceOk);
        host_expect_u32("a read at the end hands out nothing", read, 0);
    }

    host_expect("a read at the end writes nothing", buffer[0] == 0x5A);
}

static void test_read_empty_input(void)
{
    CharDevice device;
    uint8_t buffer[1] = {0x5A};
    uint32_t read = 0xFFFFFFFFU;

    char_device_init_input(&device, NULL, 0);

    host_expect("an empty input reads",
                char_device_read(&device, buffer, 1, &read) == CharDeviceOk);
    host_expect_u32("an empty input has ended", read, 0);
    host_expect("an empty input writes nothing", buffer[0] == 0x5A);
}

static void test_read_zero_count(void)
{
    CharDevice device;
    uint8_t buffer[2] = {0};
    uint32_t read = 0xFFFFFFFFU;

    char_device_init_input(&device, (const uint8_t *) "ab", 2);

    host_expect("zero bytes is a success",
                char_device_read(&device, buffer, 0, &read) == CharDeviceOk);
    host_expect_u32("zero bytes read", read, 0);

    char_device_read(&device, buffer, 2, &read);
    host_expect("zero bytes consumed nothing", read == 2 && buffer[0] == 'a');
}

static void test_not_readable(void)
{
    CharDevice device;
    uint8_t buffer[1] = {0x5A};
    uint32_t read = 0xFFFFFFFFU;

    capture_reset();
    char_device_init(&device, true);

    host_expect("an output device refuses",
                char_device_read(&device, buffer, 1, &read) == CharDeviceNotReadable);
    host_expect_u32("a refused read read nothing", read, 0);
    host_expect("a refused read writes nothing", buffer[0] == 0x5A);
}

/*
 * A commit in the middle of a line must leave it one line. Emitting the partial
 * line here is exactly what a device that framed per call would do, and the
 * log would then show two lines where the program wrote one.
 */
static void test_commit_keeps_the_line(void)
{
    CharDevice device;
    uint32_t written = 0;

    capture_reset();
    char_device_init(&device, true);

    write_text(&device, "AB", &written);

    host_expect("an output device commits", char_device_commit(&device) == CharDeviceOk);
    expect_capture("a commit emits nothing", "");

    write_text(&device, "C\n", &written);

    expect_capture("the line survives a commit whole", "APP_STDOUT: ABC\n");
}

static void test_commit_input(void)
{
    CharDevice device;
    const uint8_t input[] = {'x'};

    capture_reset();
    char_device_init_input(&device, input, sizeof(input));

    host_expect("an input device refuses a commit",
                char_device_commit(&device) == CharDeviceNotWritable);
    expect_capture("a refused commit emits nothing", "");
}

void test_char_device(void)
{
    test_one_line();
    test_accumulates_across_calls();
    test_tail_flushed();
    test_two_lines_in_one_write();
    test_bytes_pass_through();
    test_over_capacity();
    test_zero_count();
    test_not_writable();
    test_read_in_pieces();
    test_read_end_is_sticky();
    test_read_empty_input();
    test_read_zero_count();
    test_not_readable();
    test_commit_keeps_the_line();
    test_commit_input();
}
