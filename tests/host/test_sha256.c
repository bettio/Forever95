/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "sha256.h"

#include <string.h>

static void hex_of(const void *data, size_t size, char out[SHA256_HEX_SIZE])
{
    Sha256 hash;
    uint8_t digest[SHA256_DIGEST_SIZE];

    sha256_init(&hash);
    sha256_update(&hash, data, size);
    sha256_final(&hash, digest);
    sha256_to_hex(digest, out);
}

static void expect_hash(const char *what, const void *data, size_t size, const char *expected)
{
    char hex[SHA256_HEX_SIZE];

    hex_of(data, size, hex);
    host_expect_string(what, hex, expected);
}

static void test_fips_vectors(void)
{
    static const char two_blocks[] = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";

    expect_hash("empty", "", 0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    expect_hash("abc", "abc", 3,
                "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    expect_hash("448 bits", two_blocks, strlen(two_blocks),
                "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");

    static uint8_t million[1000000];
    memset(million, 'a', sizeof(million));
    expect_hash("a million a", million, sizeof(million),
                "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

/*
 * The lengths either side of where the padding and the 64-bit length stop
 * fitting in the last block. The digests are Python's hashlib over the same
 * bytes.
 */
static void test_padding_boundaries(void)
{
    static const struct
    {
        size_t size;
        const char *hex;
    } cases[] = {
        {55, "16fa57a0a3423a715d594516339f36189d6b5f93754a9714fef202616a9fabfe"},
        {56, "c37b44e5f1b18554b36966f4f8e08bfbf3164c4b6c10374d12d89850892073c5"},
        {63, "bbba992d2c85af960fb2987a1fd05e0aa82a3db3c740dd8982a9e273b75e36a3"},
        {64, "66bd4633ed6f71c4ecfa4763bf7ba1c8ec7612de9aa6c0578a7b675207c71e0b"},
        {65, "9f7dc47107b750a1f3d35db5d9547f24ef40da5b731b9540d4f43710a154f6c9"},
        {119, "a3ed307b730fa77c07531300c6e4a282330011d4d4caf6bb7b63ae05950f4b66"},
        {120, "8e3b15d9fea7472655aa069620b7f8c2e55ee1499f763200a7515fe826e99d20"},
    };
    uint8_t bytes[120];

    for (size_t i = 0; i < sizeof(bytes); i++) {
        bytes[i] = (uint8_t) (i * 7 + 1);
    }

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        expect_hash("padding boundary", bytes, cases[i].size, cases[i].hex);
    }
}

static void test_split_updates(void)
{
    uint8_t bytes[120];
    Sha256 hash;
    uint8_t digest[SHA256_DIGEST_SIZE];
    char hex[SHA256_HEX_SIZE];

    for (size_t i = 0; i < sizeof(bytes); i++) {
        bytes[i] = (uint8_t) (i * 7 + 1);
    }

    sha256_init(&hash);
    sha256_update(&hash, bytes, 1);
    sha256_update(&hash, bytes + 1, 0);
    sha256_update(&hash, bytes + 1, 70);
    sha256_update(&hash, bytes + 71, 49);
    sha256_final(&hash, digest);
    sha256_to_hex(digest, hex);

    host_expect_string("split updates hash as one", hex,
                       "8e3b15d9fea7472655aa069620b7f8c2e55ee1499f763200a7515fe826e99d20");
}

void test_sha256(void)
{
    test_fips_vectors();
    test_padding_boundaries();
    test_split_updates();
}
