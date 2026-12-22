/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "pci.h"

/*
 * A machine's configuration space as QEMU's pc machine lays it out (the
 * i440FX host bridge, the PIIX3's ISA bridge, IDE function and power
 * management, a VGA card), with what a real one adds: a PCI-to-PCI bridge
 * and a device behind it, a second bridge naming the same bus, an
 * unconfigured bridge, a 64-bit memory register, memory above 4 GiB, and a
 * function past 0 in a device that does not say it has more.
 */

#define FAKE_REGISTERS 16U

typedef struct
{
    uint32_t bus;
    uint32_t device;
    uint32_t function;
    uint32_t registers[FAKE_REGISTERS];
    /* Each register's size mask: the bits writing ones sets; 0 for one that decodes nothing. */
    uint32_t bar_masks[PCI_BARS];
} FakeFunction;

#define IDE_BAR4 0x0000C041U
#define VGA_BAR0 0xFD000008U
#define MEMORY64_BAR0 0xFE000004U

static FakeFunction fakes[] = {
    {0, 0, 0, {0x12378086U, 0x00000006U, 0x06000002U, 0}, {0}},
    {0, 1, 0, {0x70008086U, 0x00000007U, 0x06010000U, 0x00800000U}, {0}},
    {0,
     1,
     1,
     {0x70108086U, 0x00000005U, 0x01018000U, 0, 0, 0, 0, 0, IDE_BAR4},
     {0, 0, 0, 0, 0xFFFFFFF0U, 0}},
    {0, 1, 3, {0x71138086U, 0, 0x06800003U, 0}, {0}},
    {0, 2, 0, {0x11111234U, 0x00000003U, 0x03000002U, 0, VGA_BAR0}, {0xFF000000U, 0, 0, 0, 0, 0}},
    /* A function the device's header does not announce: not walked. */
    {0, 2, 1, {0x22221234U, 0, 0x03800000U, 0}, {0}},
    {0, 3, 0, {0x00011B36U, 0x00000007U, 0x06040000U, 0x00010000U, 0, 0, 0x00010100U}, {0}},
    {0,
     4,
     0,
     {0x10001AF4U, 0x00000003U, 0x02000000U, 0, MEMORY64_BAR0, 0, 0x0000C101U},
     {0xFFFFC000U, 0xFFFFFFFFU, 0xFFFFFFE0U, 0, 0, 0}},
    /* A 64-bit register the firmware put above 4 GiB. */
    {0, 5, 0, {0x33331234U, 0, 0x04000000U, 0, 0x0000000CU, 0x00000001U}, {0xFFF00000U}},
    /* A second bridge naming bus 1, which is walked once all the same. */
    {0, 6, 0, {0x00011B36U, 0, 0x06040000U, 0x00010000U, 0, 0, 0x00010100U}, {0}},
    /* A bridge the firmware left unconfigured: its secondary bus reads 0. */
    {0, 7, 0, {0x00011B36U, 0, 0x06040000U, 0x00010000U, 0, 0, 0x00000000U}, {0}},
    {1,
     0,
     0,
     {0x10011AF4U, 0x00000001U, 0x01000000U, 0, 0x0000D001U, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
      0x0000010BU},
     {0xFFFFFFC0U, 0, 0, 0, 0, 0}},
};

#define FAKES (sizeof(fakes) / sizeof(fakes[0]))

typedef struct
{
    /* A ones write to a register while the function still decoded. */
    bool sized_decoding;
    /* The status half of the last write to a command register. */
    uint32_t status_written;
    uint32_t writes;
} FakeLog;

static FakeLog fake_log;
static FakeFunction pristine[FAKES];

static FakeFunction *fake_at(uint32_t address)
{
    uint32_t bus = (address >> 16) & 0xFFU;
    uint32_t device = (address >> 11) & 0x1FU;
    uint32_t function = (address >> 8) & 0x7U;

    for (uint32_t i = 0; i < FAKES; i++) {
        if (fakes[i].bus == bus && fakes[i].device == device && fakes[i].function == function) {
            return &fakes[i];
        }
    }

    return NULL;
}

static uint32_t fake_read(void *context, uint32_t address)
{
    (void) context;

    const FakeFunction *fake = fake_at(address);
    uint32_t index = (address & 0xFCU) / 4U;

    if (fake == NULL) {
        return 0xFFFFFFFFU;
    }

    return index < FAKE_REGISTERS ? fake->registers[index] : 0;
}

/* A register's low flag bits are read only; the rest takes what its mask lets through. */
static void fake_write(void *context, uint32_t address, uint32_t value)
{
    (void) context;

    FakeFunction *fake = fake_at(address);
    uint32_t index = (address & 0xFCU) / 4U;

    fake_log.writes++;
    if (fake == NULL || index >= FAKE_REGISTERS) {
        return;
    }
    if (index == PCI_COMMAND / 4U) {
        fake_log.status_written = value >> 16;
        fake->registers[index] = (fake->registers[index] & 0xFFFF0000U) | (value & 0xFFFFU);
        return;
    }
    if (index >= PCI_BAR0 / 4U && index < PCI_BAR0 / 4U + PCI_BARS) {
        uint32_t bar = index - PCI_BAR0 / 4U;
        uint32_t flags = (fake->registers[index] & 1U) != 0 ? 0x3U : 0xFU;

        if (value == 0xFFFFFFFFU &&
            (fake->registers[PCI_COMMAND / 4U] & (PCI_COMMAND_IO | PCI_COMMAND_MEMORY)) != 0) {
            fake_log.sized_decoding = true;
        }
        fake->registers[index] =
            (fake->registers[index] & flags) | (value & fake->bar_masks[bar] & ~flags);
        return;
    }
    fake->registers[index] = value;
}

static const PciConfig fake_config = {fake_read, fake_write, NULL};

#define SEEN_MAX 16U

typedef struct
{
    PciFunction seen[SEEN_MAX];
    uint32_t count;
} Seen;

static void remember(void *context, const PciFunction *function)
{
    Seen *seen = context;

    if (seen->count < SEEN_MAX) {
        seen->seen[seen->count] = *function;
    }
    seen->count++;
}

static const PciFunction *seen_at(const Seen *seen, uint32_t bus, uint32_t device,
                                  uint32_t function)
{
    for (uint32_t i = 0; i < seen->count && i < SEEN_MAX; i++) {
        if (seen->seen[i].bus == bus && seen->seen[i].device == device &&
            seen->seen[i].function == function) {
            return &seen->seen[i];
        }
    }

    return NULL;
}

static void check_walk(Seen *seen)
{
    uint32_t visited = pci_walk(&fake_config, remember, seen);

    /* Bus 0's ten functions (not 2.1), then bus 1's one, once. */
    host_expect_u32("pci_walk_count", visited, 11U);
    host_expect_u32("pci_walk_visits", seen->count, 11U);
    host_expect("pci_walk_bus1_last", seen->count == 11U && seen->seen[10].bus == 1U &&
                                          seen->seen[10].vendor == 0x1AF4U &&
                                          seen->seen[10].device_id == 0x1001U);
    host_expect("pci_walk_unannounced_function", seen_at(seen, 0, 2, 1) == NULL);
    host_expect("pci_walk_multifunction",
                seen_at(seen, 0, 1, 1) != NULL && seen_at(seen, 0, 1, 3) != NULL);

    const PciFunction *ide = seen_at(seen, 0, 1, 1);

    host_expect("pci_ide_identity", ide != NULL && ide->vendor == 0x8086U &&
                                        ide->device_id == 0x7010U && ide->class_code == 0x01U &&
                                        ide->subclass == 0x01U && ide->prog_if == 0x80U &&
                                        ide->header == PCI_HEADER_GENERAL);
    host_expect("pci_ide_bar4_raw", ide != NULL && ide->bars[4] == IDE_BAR4);

    const PciFunction *isa = seen_at(seen, 0, 1, 0);

    host_expect("pci_header_without_multifunction",
                isa != NULL && isa->header == PCI_HEADER_GENERAL);

    const PciFunction *bridge = seen_at(seen, 0, 3, 0);

    host_expect("pci_bridge_header", bridge != NULL && bridge->header == PCI_HEADER_BRIDGE &&
                                         bridge->bars[2] == 0 && bridge->bars[5] == 0);

    const PciFunction *disk = seen_at(seen, 1, 0, 0);

    host_expect("pci_interrupt",
                disk != NULL && disk->interrupt_line == 0x0BU && disk->interrupt_pin == 0x01U);
}

static void check_matches(const Seen *seen)
{
    const PciFunction *ide = seen_at(seen, 0, 1, 1);
    PciMatch primary = {PCI_ANY_ID, PCI_ANY_ID, 0x01U, 0x01U, 0x80U, 0x81U};
    PciMatch secondary = {PCI_ANY_ID, PCI_ANY_ID, 0x01U, 0x01U, 0x80U, 0x84U};
    PciMatch exact = {0x8086U, 0x7010U, 0x01U, 0x01U, 0, 0};
    PciMatch other_device = {0x8086U, 0x7111U, 0x01U, 0x01U, 0, 0};
    PciMatch other_class = {PCI_ANY_ID, PCI_ANY_ID, 0x01U, 0x00U, 0, 0};
    PciFunction native = *ide;

    host_expect("pci_match_primary", ide != NULL && pci_matches(ide, &primary));
    host_expect("pci_match_secondary", ide != NULL && pci_matches(ide, &secondary));
    host_expect("pci_match_exact", ide != NULL && pci_matches(ide, &exact));
    host_expect("pci_match_other_device", ide != NULL && !pci_matches(ide, &other_device));
    host_expect("pci_match_other_class", ide != NULL && !pci_matches(ide, &other_class));

    /* A controller whose primary channel is in native mode is not the legacy ports' owner. */
    native.prog_if = 0x85U;
    host_expect("pci_match_native_refused", !pci_matches(&native, &primary));
}

static void check_bars(const Seen *seen)
{
    const PciFunction *ide = seen_at(seen, 0, 1, 1);
    const PciFunction *vga = seen_at(seen, 0, 2, 0);
    const PciFunction *wide = seen_at(seen, 0, 4, 0);
    const PciFunction *high = seen_at(seen, 0, 5, 0);
    const PciFunction *bridge = seen_at(seen, 0, 3, 0);
    PciBar bar;

    memset(&fake_log, 0, sizeof(fake_log));
    host_expect("pci_bar_ide_read", ide != NULL && pci_bar_read(&fake_config, ide, 4, &bar));
    host_expect("pci_bar_ide_io", bar.present && bar.io && bar.base == 0xC040U && bar.size == 16U);
    host_expect("pci_bar_decode_off", !fake_log.sized_decoding);
    host_expect("pci_bar_restored", fake_at(pci_address(0, 1, 1, 0))->registers[8] == IDE_BAR4);
    host_expect("pci_bar_command_restored",
                (fake_at(pci_address(0, 1, 1, 0))->registers[1] & 0xFFFFU) == 0x0005U);

    host_expect("pci_bar_legacy_absent",
                ide != NULL && pci_bar_read(&fake_config, ide, 0, &bar) && !bar.present);
    host_expect("pci_bar_memory", vga != NULL && pci_bar_read(&fake_config, vga, 0, &bar) &&
                                      bar.present && !bar.io && bar.base == 0xFD000000U &&
                                      bar.size == 0x01000000U);
    host_expect("pci_bar_memory64", wide != NULL && pci_bar_read(&fake_config, wide, 0, &bar) &&
                                        bar.present && !bar.io && bar.base == 0xFE000000U &&
                                        bar.size == 0x4000U);
    host_expect("pci_bar_upper_half",
                wide != NULL && pci_bar_read(&fake_config, wide, 1, &bar) && !bar.present);
    host_expect("pci_bar_after_memory64",
                wide != NULL && pci_bar_read(&fake_config, wide, 2, &bar) && bar.present &&
                    bar.io && bar.base == 0xC100U && bar.size == 32U);
    host_expect("pci_bar_above_4g",
                high != NULL && pci_bar_read(&fake_config, high, 0, &bar) && !bar.present);
    host_expect("pci_bar_past_header",
                bridge != NULL && !pci_bar_read(&fake_config, bridge, 2, &bar) && !bar.present);
}

static void check_command(const Seen *seen)
{
    const PciFunction *ide = seen_at(seen, 0, 1, 1);
    FakeFunction *fake = fake_at(pci_address(0, 1, 1, 0));

    fake->registers[1] = 0x02800001U;
    memset(&fake_log, 0, sizeof(fake_log));
    pci_command_change(&fake_config, ide, PCI_COMMAND_BUS_MASTER, 0);
    host_expect("pci_command_set", fake->registers[1] == 0x02800005U);
    host_expect("pci_command_status_kept", fake_log.writes == 1U && fake_log.status_written == 0);
    pci_command_change(&fake_config, ide, 0, PCI_COMMAND_BUS_MASTER);
    host_expect("pci_command_clear", fake->registers[1] == 0x02800001U);
}

/*
 * The line a driver may have of a function's (ADR-690): the one the
 * firmware wrote, unless the function has no pin, no line, or one of those
 * refused, each by its own bit.
 */
static void check_interrupt_line(const Seen *seen)
{
    const PciFunction *disk = seen_at(seen, 1, 0, 0);

    host_expect("pci_line_disk", disk != NULL);
    if (disk == NULL) {
        return;
    }

    PciFunction card = *disk;

    host_expect_u32("pci_line", pci_interrupt_line(&card, 0x2107U), 11U);
    host_expect_u32("pci_line_refused", pci_interrupt_line(&card, 0x0800U), PCI_NO_LINE);
    host_expect_u32("pci_line_neighbours_refused", pci_interrupt_line(&card, 0xF7FFU), 11U);
    card.interrupt_line = 15U;
    host_expect_u32("pci_line_last", pci_interrupt_line(&card, 0), 15U);
    card.interrupt_line = 16U;
    host_expect_u32("pci_line_past_the_controllers", pci_interrupt_line(&card, 0), PCI_NO_LINE);
    card.interrupt_line = 0xFFU;
    host_expect_u32("pci_line_connected_to_none", pci_interrupt_line(&card, 0), PCI_NO_LINE);
    card = *disk;
    card.interrupt_pin = 0;
    host_expect_u32("pci_line_without_a_pin", pci_interrupt_line(&card, 0), PCI_NO_LINE);
}

/*
 * Which functions would raise a line if nobody stopped them (ADR-690): not
 * an IDE controller with a channel in compatibility mode, whose interrupts
 * are the ISA lines' the disks' driver waits on.
 */
static void check_raises_line(const Seen *seen)
{
    const PciFunction *disk = seen_at(seen, 1, 0, 0);

    if (disk == NULL) {
        return;
    }

    PciFunction function = *disk;

    host_expect("pci_raises", pci_raises_line(&function, 11U));
    host_expect("pci_raises_another", !pci_raises_line(&function, 10U));
    function.interrupt_pin = 0;
    host_expect("pci_raises_without_a_pin", !pci_raises_line(&function, 11U));

    function = *disk;
    function.subclass = 0x01U;
    function.prog_if = 0x80U;
    host_expect("pci_raises_ide_compatible", !pci_raises_line(&function, 11U));
    function.prog_if = 0x81U;
    host_expect("pci_raises_ide_primary_native", !pci_raises_line(&function, 11U));
    function.prog_if = 0x84U;
    host_expect("pci_raises_ide_secondary_native", !pci_raises_line(&function, 11U));
    function.prog_if = 0x85U;
    host_expect("pci_raises_ide_native", pci_raises_line(&function, 11U));

    /* The same numbers under another class are no IDE controller's. */
    function.class_code = 0x02U;
    function.prog_if = 0x00U;
    host_expect("pci_raises_other_class", pci_raises_line(&function, 11U));
}

void test_pci(void)
{
    Seen seen;

    memcpy(pristine, fakes, sizeof(fakes));
    memset(&seen, 0, sizeof(seen));

    host_expect_u32("pci_address", pci_address(1, 2, 3, 0x3E), 0x0001133CU);

    check_walk(&seen);
    check_matches(&seen);
    check_bars(&seen);
    check_command(&seen);
    check_interrupt_line(&seen);
    check_raises_line(&seen);

    memcpy(fakes, pristine, sizeof(fakes));
}
