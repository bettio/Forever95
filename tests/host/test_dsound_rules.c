/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "../../programs/dsound/dsound_rules.h"
#include "host_test.h"

/* A game's sound effects and its movies' stream (DSBCAPS_ flags). */
#define EFFECT_FLAGS 0x000100E8U
#define STREAM_FLAGS 0x00018000U
#define PROBE_FLAGS 0x00000012U
#define UNTOUCHED 0xA5A5A5A5U

static DsoundRulesRequest request(uint32_t flags, uint32_t bytes, uint32_t channels)
{
    DsoundRulesRequest made = {DSOUND_RULES_DESC_BYTES, flags, bytes, true, 1, channels, 22050, 16};

    return made;
}

static dsound_rules_answer_t answer(DsoundRulesRequest asked)
{
    DsoundRulesBuffer buffer = {false, UNTOUCHED, UNTOUCHED, UNTOUCHED};

    return dsound_rules_buffer(&asked, &buffer);
}

static void test_buffers(void)
{
    DsoundRulesBuffer buffer = {false, UNTOUCHED, UNTOUCHED, UNTOUCHED};
    DsoundRulesRequest asked = request(EFFECT_FLAGS, 1023, 1);

    host_expect("an effect", dsound_rules_buffer(&asked, &buffer) == DsoundRulesOk);
    host_expect_u32("in software", buffer.flags, EFFECT_FLAGS | DSOUND_RULES_SOFTWARE);
    host_expect_u32("rounded up to whole frames", buffer.bytes, 1024);
    host_expect_u32("mono 16-bit frames", buffer.block, 2);
    host_expect("not the primary", !buffer.primary);
    asked = request(STREAM_FLAGS, 45056, 2);
    host_expect("the stream", dsound_rules_buffer(&asked, &buffer) == DsoundRulesOk);
    host_expect_u32("its flags", buffer.flags, 0x00018008U);
    host_expect_u32("its size", buffer.bytes, 45056);
    host_expect_u32("stereo 16-bit frames", buffer.block, 4);
    asked = request(PROBE_FLAGS, 1024, 1);
    host_expect("DirectSound3D asked, as DirectX 6 takes it",
                dsound_rules_buffer(&asked, &buffer) == DsoundRulesOk);
    host_expect_u32("the probe's flags", buffer.flags, 0x0000001AU);
}

static void test_refusals(void)
{
    DsoundRulesRequest asked = request(0, 4096, 1);

    asked.size = 24;
    host_expect("a larger description", answer(asked) == DsoundRulesInvalid);
    asked.size = 0;
    host_expect("no size", answer(asked) == DsoundRulesInvalid);
    host_expect("a flag DirectX 6 lacks", answer(request(0x40000U, 4096, 1)) == DsoundRulesInvalid);
    host_expect("a bogus flag", answer(request(0x80000000U, 4096, 1)) == DsoundRulesInvalid);
    host_expect("DirectX 5's position notification",
                answer(request(0x100U, 4096, 1)) == DsoundRulesInvalid);
    host_expect("a hardware buffer",
                answer(request(DSOUND_RULES_HARDWARE, 4096, 1)) == DsoundRulesNoHardware);
    host_expect("no bytes", answer(request(0, 0, 1)) == DsoundRulesInvalid);
    host_expect("four bytes", answer(request(0, 4, 1)) == DsoundRulesInvalid);
    host_expect("five bytes", answer(request(0, 5, 1)) == DsoundRulesOk);
    host_expect("DirectSound's largest", answer(request(0, 0x0FFFFFFFU, 1)) == DsoundRulesOk);
    host_expect("past it", answer(request(0, 0x10000000U, 1)) == DsoundRulesInvalid);
    asked = request(0, 4096, 1);
    asked.tag = 2;
    host_expect("ADPCM", answer(asked) == DsoundRulesBadFormat);
    asked.tag = 0;
    host_expect("no tag", answer(asked) == DsoundRulesBadFormat);
    host_expect("no channels", answer(request(0, 4096, 0)) == DsoundRulesBadFormat);
    host_expect("three channels", answer(request(0, 4096, 3)) == DsoundRulesBadFormat);
    asked = request(0, 4096, 1);
    asked.bits = 12;
    host_expect("12 bits", answer(asked) == DsoundRulesBadFormat);
    asked.bits = 8;
    host_expect("8 bits", answer(asked) == DsoundRulesOk);
    asked.rate = 3999;
    host_expect("under the mixer's rates", answer(asked) == DsoundRulesBadFormat);
    asked.rate = 48001;
    host_expect("over them", answer(asked) == DsoundRulesBadFormat);
    asked.has_format = false;
    host_expect("no format", answer(asked) == DsoundRulesInvalid);
}

static void test_primary(void)
{
    DsoundRulesBuffer buffer = {false, UNTOUCHED, UNTOUCHED, UNTOUCHED};
    DsoundRulesRequest asked = request(DSOUND_RULES_PRIMARY | DSOUND_RULES_3D, 0, 1);

    asked.has_format = false;
    host_expect("the game's primary", dsound_rules_buffer(&asked, &buffer) == DsoundRulesOk);
    host_expect("the primary", buffer.primary);
    host_expect_u32("its flags", buffer.flags, 0x00000015U);
    asked.bytes = 4096;
    host_expect("a primary with a size", answer(asked) == DsoundRulesInvalid);
    asked.bytes = 0;
    asked.has_format = true;
    host_expect("a primary with a format", answer(asked) == DsoundRulesInvalid);
}

static void test_lock(void)
{
    DsoundRulesLock lock = {UNTOUCHED, UNTOUCHED, UNTOUCHED};

    host_expect("the whole buffer",
                dsound_rules_lock(45056, 0, 45056, 0, 0, true, &lock) == DsoundRulesOk);
    host_expect_u32("from its start", lock.offset, 0);
    host_expect_u32("all of it", lock.first, 45056);
    host_expect_u32("nothing wrapped", lock.second, 0);
    host_expect("across the end",
                dsound_rules_lock(45056, 40000, 10000, 0, 0, true, &lock) == DsoundRulesOk);
    host_expect_u32("to the end", lock.first, 5056);
    host_expect_u32("the rest from the start", lock.second, 4944);
    host_expect("across the end, no second piece",
                dsound_rules_lock(45056, 40000, 10000, 0, 0, false, &lock) == DsoundRulesOk);
    host_expect_u32("to the end alone", lock.first, 5056);
    host_expect_u32("no rest", lock.second, 0);
    host_expect("from the write cursor",
                dsound_rules_lock(45056, 7, 100, DSOUND_RULES_LOCK_FROM_WRITE, 2000, true, &lock) ==
                    DsoundRulesOk);
    host_expect_u32("at the write cursor", lock.offset, 2000);
    host_expect("nothing", dsound_rules_lock(4096, 0, 0, 0, 0, true, &lock) == DsoundRulesInvalid);
    host_expect("more than the buffer",
                dsound_rules_lock(4096, 0, 4097, 0, 0, true, &lock) == DsoundRulesInvalid);
    host_expect("past the end",
                dsound_rules_lock(4096, 4096, 4, 0, 0, true, &lock) == DsoundRulesInvalid);
    host_expect("DirectX 5's whole-buffer flag",
                dsound_rules_lock(4096, 0, 4, 2, 0, true, &lock) == DsoundRulesInvalid);
}

static void test_cursors(void)
{
    uint32_t lead = dsound_rules_lead(22050, 4, 45056);

    host_expect_u32("a piece and DirectX 6's lead, stereo", lead, (1026 + 429) * 4);
    host_expect_u32("at 11,025 Hz, mono 8-bit", dsound_rules_lead(11025, 1, 45056), 513 + 214);
    host_expect_u32("short of a small buffer", dsound_rules_lead(22050, 2, 1024), 1022);
    host_expect_u32("none for a frame", dsound_rules_lead(22050, 2, 2), 0);
    host_expect_u32("playing", dsound_rules_write_cursor(100, lead, 45056, true), 100 + lead);
    host_expect_u32("wrapped", dsound_rules_write_cursor(45000, lead, 45056, true),
                    45000 + lead - 45056);
    host_expect_u32("stopped", dsound_rules_write_cursor(100, lead, 45056, false), 100);
    host_expect_u32("a frequency kept", dsound_rules_mixer_frequency(13800), 13800);
    host_expect_u32("the format's", dsound_rules_mixer_frequency(0), 0);
    host_expect_u32("under the mixer's rates", dsound_rules_mixer_frequency(100), 4000);
    host_expect_u32("over them", dsound_rules_mixer_frequency(100000), 48000);
}

void test_dsound_rules(void)
{
    test_buffers();
    test_refusals();
    test_primary();
    test_lock();
    test_cursors();
}
