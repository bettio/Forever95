/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "start_list.h"

#include "libk.h"

#define HEADER_SIZE 52U
#define COMPONENT_SIZE (2U * COMPONENT_NAME_SIZE + 20U)
#define CHANNEL_SIZE 8U
#define REGION_SIZE 4U
#define MAP_SIZE 8U
#define IOPORT_SIZE 8U
#define IRQ_SIZE 4U
#define PADDR_SIZE 8U
#define PCI_IOPORT_SIZE 20U
#define PCI_IRQ_SIZE 8U
#define PATCH_SIZE 12U
#define PAGE_SIZE 0x1000U

/* Offsets in the header, a component and a patch. */
#define HEADER_VERSION 4U
#define HEADER_COMPONENTS 8U
#define HEADER_CHANNELS 12U
#define HEADER_REGIONS 16U
#define HEADER_MAPS 20U
#define HEADER_IOPORTS 24U
#define HEADER_IRQS 28U
#define HEADER_PADDRS 32U
#define HEADER_PCI_IOPORTS 36U
#define HEADER_PCI_IRQS 40U
#define HEADER_PATCHES 44U
#define HEADER_DATA 48U

#define COMPONENT_IMAGE COMPONENT_NAME_SIZE
#define COMPONENT_PRIORITY (2U * COMPONENT_NAME_SIZE)
#define COMPONENT_STACK (COMPONENT_PRIORITY + 4U)
#define COMPONENT_FIRST_PATCH (COMPONENT_PRIORITY + 8U)
#define COMPONENT_PATCHES (COMPONENT_PRIORITY + 12U)
#define COMPONENT_FLAGS (COMPONENT_PRIORITY + 16U)

#define CHANNEL_FIRST 0U
#define CHANNEL_FIRST_ID 1U
#define CHANNEL_SECOND 2U
#define CHANNEL_SECOND_ID 3U
#define CHANNEL_FLAGS 4U

#define MAP_COMPONENT 0U
#define MAP_FLAGS 1U
#define MAP_REGION 2U
#define MAP_ADDRESS 4U
#define MAP_WRITABLE 0x1U

#define IOPORT_COMPONENT 0U
#define IOPORT_ID 1U
#define IOPORT_BASE 2U
#define IOPORT_SIZE_AT 4U

#define IRQ_COMPONENT 0U
#define IRQ_ID 1U
#define IRQ_LINE 2U
#define IRQ_FLAGS 3U

#define PADDR_COMPONENT 0U
#define PADDR_LENGTH 1U
#define PADDR_REGION 2U
#define PADDR_ADDRESS 4U

#define PCI_IOPORT_COMPONENT 0U
#define PCI_IOPORT_ID 1U
#define PCI_IOPORT_BAR 2U
#define PCI_IOPORT_FLAGS 3U
#define PCI_IOPORT_CLASS 4U
#define PCI_IOPORT_SUBCLASS 5U
#define PCI_IOPORT_PROG_IF 6U
#define PCI_IOPORT_PROG_IF_MASK 7U
#define PCI_IOPORT_VENDOR 8U
#define PCI_IOPORT_DEVICE 10U
#define PCI_IOPORT_OFFSET 12U
#define PCI_IOPORT_SIZE_AT 14U
#define PCI_IOPORT_ADDRESS 16U

#define PCI_IRQ_COMPONENT 0U
#define PCI_IRQ_ID 1U
#define PCI_IRQ_PCI_IOPORT 2U
#define PCI_IRQ_FLAGS 3U
#define PCI_IRQ_ADDRESS 4U

#define PATCH_ADDRESS 0U
#define PATCH_DATA_OFFSET 4U
#define PATCH_LENGTH 8U

static uint32_t read_u32(const uint8_t *bytes, size_t offset)
{
    uint32_t value;

    memcpy(&value, bytes + offset, sizeof(value));

    return value;
}

static uint16_t read_u16(const uint8_t *bytes, size_t offset)
{
    uint16_t value;

    memcpy(&value, bytes + offset, sizeof(value));

    return value;
}

/*
 * A name the serial line can carry in one word: printable, no blank and no
 * comma, ended by a NUL inside its field, and nothing but NULs after it.
 */
static bool name_valid(const uint8_t *field)
{
    size_t length = 0;

    while (length < COMPONENT_NAME_SIZE && field[length] != '\0') {
        uint8_t c = field[length];

        if (c <= ' ' || c > '~' || c == ',') {
            return false;
        }
        length++;
    }
    if (length == 0 || length == COMPONENT_NAME_SIZE) {
        return false;
    }
    for (size_t i = length; i < COMPONENT_NAME_SIZE; i++) {
        if (field[i] != '\0') {
            return false;
        }
    }

    return true;
}

static start_list_error_t check_component(const StartList *list, uint32_t index,
                                          uint32_t *last_priority)
{
    StartListComponent component;
    const uint8_t *entry = list->bytes + list->components_at + index * COMPONENT_SIZE;

    if (!name_valid(entry) || !name_valid(entry + COMPONENT_IMAGE)) {
        return StartListBadName;
    }

    start_list_component(list, index, &component);
    if (component.priority > START_LIST_PRIORITY_MAX ||
        component.stack_size < START_LIST_STACK_MIN ||
        component.stack_size > START_LIST_STACK_MAX || component.stack_size % PAGE_SIZE != 0) {
        return StartListBadComponent;
    }
    if (component.priority > *last_priority) {
        return StartListBadOrder;
    }
    if (component.first_patch > list->patches ||
        component.patches > list->patches - component.first_patch) {
        return StartListBadPatch;
    }
    if ((component.flags &
         ~(START_LIST_BIOS | START_LIST_UNOWNED_PORTS | START_LIST_FRAMEBUFFER)) != 0 ||
        ((component.flags & START_LIST_UNOWNED_PORTS) != 0 &&
         (component.flags & START_LIST_BIOS) == 0)) {
        return StartListBadComponent;
    }

    *last_priority = component.priority;

    return StartListOk;
}

static uint32_t priority_of(const StartList *list, uint32_t index)
{
    return read_u32(list->bytes + list->components_at + index * COMPONENT_SIZE, COMPONENT_PRIORITY);
}

/*
 * Two different components, each end's id a channel id, and no id used twice
 * by one component: ids_seen holds every component's used ids, one bit each.
 * At most one end calls, and only a component of strictly higher priority,
 * Microkit's rule, which keeps calls from ever going round in a circle.
 */
static start_list_error_t check_channel(const StartList *list, uint32_t index, uint64_t *ids_seen)
{
    StartListChannel channel;

    start_list_channel(list, index, &channel);
    if (channel.first >= list->components || channel.second >= list->components ||
        channel.first == channel.second || channel.first_id >= COMPONENT_CHANNELS ||
        channel.second_id >= COMPONENT_CHANNELS ||
        (channel.flags & ~(START_LIST_FIRST_NOTIFIES | START_LIST_SECOND_NOTIFIES |
                           START_LIST_FIRST_CALLS | START_LIST_SECOND_CALLS)) != 0) {
        return StartListBadChannel;
    }

    uint32_t first_priority = priority_of(list, channel.first);
    uint32_t second_priority = priority_of(list, channel.second);
    bool first_calls = (channel.flags & START_LIST_FIRST_CALLS) != 0;
    bool second_calls = (channel.flags & START_LIST_SECOND_CALLS) != 0;

    if ((first_calls && second_calls) || (first_calls && first_priority >= second_priority) ||
        (second_calls && second_priority >= first_priority)) {
        return StartListBadChannel;
    }

    uint64_t first_bit = (uint64_t) 1 << channel.first_id;
    uint64_t second_bit = (uint64_t) 1 << channel.second_id;

    if ((ids_seen[channel.first] & first_bit) != 0 ||
        (ids_seen[channel.second] & second_bit) != 0) {
        return StartListBadChannel;
    }
    ids_seen[channel.first] |= first_bit;
    ids_seen[channel.second] |= second_bit;

    return StartListOk;
}

static start_list_error_t check_region(const StartList *list, uint32_t index)
{
    StartListRegion region;

    start_list_region(list, index, &region);

    return region.pages == 0 || region.pages > START_LIST_REGION_PAGES_MAX ? StartListBadRegion
                                                                           : StartListOk;
}

static uint32_t map_end(const StartList *list, const StartListMap *map)
{
    StartListRegion region;

    start_list_region(list, map->region, &region);

    return map->address + region.pages * PAGE_SIZE;
}

/*
 * A known component and region, on a reservation's boundary inside the
 * arena, and clear of the component's other maps; read-only or read-write.
 */
static start_list_error_t check_map(const StartList *list, uint32_t index)
{
    StartListMap map;
    const uint8_t *entry = list->bytes + list->maps_at + index * MAP_SIZE;

    start_list_map(list, index, &map);
    if (map.component >= list->components || map.region >= list->regions ||
        (entry[MAP_FLAGS] & ~MAP_WRITABLE) != 0 || map.address % START_LIST_MAP_GRANULARITY != 0 ||
        map.address < COMPONENT_ARENA_BASE || map.address >= COMPONENT_ARENA_END) {
        return StartListBadMap;
    }

    StartListRegion region;

    start_list_region(list, map.region, &region);
    if (region.pages * PAGE_SIZE > COMPONENT_ARENA_END - map.address) {
        return StartListBadMap;
    }

    for (uint32_t other = 0; other < index; other++) {
        StartListMap earlier;

        start_list_map(list, other, &earlier);
        if (earlier.component == map.component && earlier.address < map_end(list, &map) &&
            map.address < map_end(list, &earlier)) {
            return StartListBadMap;
        }
    }

    return StartListOk;
}

static start_list_error_t check_patch(const StartList *list, uint32_t index)
{
    StartListPatch patch;

    start_list_patch(list, index, &patch);
    if (patch.length == 0 || patch.length > START_LIST_PATCH_MAX ||
        patch.data_offset > list->data_size || patch.length > list->data_size - patch.data_offset ||
        patch.address < COMPONENT_ARENA_BASE || patch.address >= COMPONENT_ARENA_END ||
        patch.length > COMPONENT_ARENA_END - patch.address) {
        return StartListBadPatch;
    }

    return StartListOk;
}

/*
 * The ports a component may be given: those of the two ATA channels (ADR-193),
 * the Sound Blaster 16's at its usual 220h (ADR-380), and the 8237's channel 5
 * it plays through: its address and count, the second controller's mask, mode
 * and flip-flop, and its page (ADR-384); and an FM chip's (ADR-729).
 */
static const struct
{
    uint16_t base;
    uint16_t size;
} allowed_ports[] = {{0x1F0U, 8U}, {0x3F6U, 1U}, {0x170U, 8U}, {0x376U, 1U}, {0x220U, 16U},
                     {0xC4U, 3U},  {0xD4U, 5U},  {0x8BU, 1U},  {0x388U, 4U}};

bool start_list_ports_allowed(uint32_t base, uint32_t size)
{
    for (uint32_t i = 0; i < sizeof(allowed_ports) / sizeof(allowed_ports[0]); i++) {
        if (size != 0 && base >= allowed_ports[i].base &&
            base + size <= (uint32_t) allowed_ports[i].base + allowed_ports[i].size) {
            return true;
        }
    }

    return false;
}

/* Within the allowed ports, an id each component uses once, and no port given twice. */
static start_list_error_t check_ioport(const StartList *list, uint32_t index)
{
    const uint8_t *entry = list->bytes + list->ioports_at + index * IOPORT_SIZE;
    StartListIoport grant;

    start_list_ioport(list, index, &grant);
    if (grant.component >= list->components || grant.id >= COMPONENT_CHANNELS ||
        read_u16(entry, 6) != 0 || !start_list_ports_allowed(grant.base, grant.size)) {
        return StartListBadIoport;
    }
    for (uint32_t other = 0; other < index; other++) {
        StartListIoport earlier;

        start_list_ioport(list, other, &earlier);
        if ((earlier.component == grant.component && earlier.id == grant.id) ||
            (earlier.base < grant.base + grant.size && grant.base < earlier.base + earlier.size)) {
            return StartListBadIoport;
        }
    }

    return StartListOk;
}

/*
 * The ports the kernel keeps (ADR-401), which a component given the unowned
 * ones still never reaches: the DMA controllers and their page registers, the
 * interrupt controllers, the timer, the keyboard controller, the CMOS clock,
 * port A with its A20 gate and reset, the coprocessor's ports (QEMU's test
 * exit among them), COM1, the kernel's log, the interrupt controllers'
 * edge/level registers (ADR-690), and PCI's configuration ports (ADR-570).
 * Port B (61h) and the POST port (80h) stay open: BIOS code waits on them.
 */
static const struct
{
    uint16_t base;
    uint16_t size;
} kernel_ports[] = {{0x00U, 0x20U}, {0x20U, 2U},  {0x40U, 4U},  {0x60U, 1U}, {0x64U, 1U},
                    {0x70U, 2U},    {0x81U, 15U}, {0x92U, 1U},  {0xA0U, 2U}, {0xC0U, 32U},
                    {0xF0U, 16U},   {0x3F8U, 8U}, {0x4D0U, 2U}, {0xCF8U, 8U}};

bool start_list_port_kernels(uint32_t port)
{
    for (uint32_t i = 0; i < sizeof(kernel_ports) / sizeof(kernel_ports[0]); i++) {
        if (port >= kernel_ports[i].base &&
            port < (uint32_t) kernel_ports[i].base + kernel_ports[i].size) {
            return true;
        }
    }

    return false;
}

static void open_port(uint8_t map[START_LIST_IO_MAP_BYTES], uint32_t port)
{
    map[port / 8U] &= (uint8_t) ~(1U << (port % 8U));
}

static void close_port(uint8_t map[START_LIST_IO_MAP_BYTES], uint32_t port)
{
    map[port / 8U] |= (uint8_t) (1U << (port % 8U));
}

bool start_list_port_map(const StartList *list, uint32_t index,
                         uint8_t map[START_LIST_IO_MAP_BYTES])
{
    StartListComponent component;
    bool any = false;

    start_list_component(list, index, &component);
    memset(map, 0xFF, START_LIST_IO_MAP_BYTES);
    if ((component.flags & START_LIST_UNOWNED_PORTS) != 0) {
        for (uint32_t port = 0; port < START_LIST_IO_PORTS; port++) {
            if (!start_list_port_kernels(port)) {
                open_port(map, port);
            }
        }
        any = true;
    }
    for (uint32_t i = 0; i < list->ioports; i++) {
        StartListIoport grant;

        start_list_ioport(list, i, &grant);
        for (uint32_t port = grant.base; port < grant.base + grant.size; port++) {
            if (grant.component == index) {
                open_port(map, port);
                any = true;
            } else {
                close_port(map, port);
            }
        }
    }

    return any;
}

/*
 * The lines a component may be given: the Sound Blaster 16's 5 (ADR-380),
 * and the IDE channels' 14 and 15, which a controller in compatibility mode
 * raises as an ISA device does (ADR-571).
 */
static const uint8_t allowed_irqs[] = {5U, 14U, 15U};

bool start_list_irq_allowed(uint32_t line)
{
    for (uint32_t i = 0; i < sizeof(allowed_irqs) / sizeof(allowed_irqs[0]); i++) {
        if (line == allowed_irqs[i]) {
            return true;
        }
    }

    return false;
}

/*
 * An allowed line, edge-triggered, given once in the list, on a channel id
 * its component uses for nothing else: an interrupt is a channel to Microkit,
 * so its id joins the ids the component's channels use.
 */
static start_list_error_t check_irq(const StartList *list, uint32_t index, uint64_t *ids_seen)
{
    StartListIrq grant;

    start_list_irq(list, index, &grant);
    if (grant.component >= list->components || grant.id >= COMPONENT_CHANNELS ||
        grant.line >= START_LIST_IRQ_LINES || !start_list_irq_allowed(grant.line) ||
        grant.flags != START_LIST_IRQ_EDGE) {
        return StartListBadIrq;
    }

    uint64_t bit = (uint64_t) 1 << grant.id;

    if ((ids_seen[grant.component] & bit) != 0) {
        return StartListBadIrq;
    }
    for (uint32_t other = 0; other < index; other++) {
        StartListIrq earlier;

        start_list_irq(list, other, &earlier);
        if (earlier.line == grant.line) {
            return StartListBadIrq;
        }
    }
    ids_seen[grant.component] |= bit;

    return StartListOk;
}

uint16_t start_list_irq_lines(const StartList *list)
{
    uint16_t lines = 0;

    for (uint32_t i = 0; i < list->irqs; i++) {
        StartListIrq grant;

        start_list_irq(list, i, &grant);
        lines |= (uint16_t) (1U << grant.line);
    }

    return lines;
}

/*
 * A known component and region, a word of four bytes or eight inside the
 * arena, and a region small enough to be taken where an ISA device reaches.
 */
static start_list_error_t check_paddr(const StartList *list, uint32_t index)
{
    StartListPaddr paddr;
    StartListRegion region;

    start_list_paddr(list, index, &paddr);
    if (paddr.component >= list->components || paddr.region >= list->regions ||
        (paddr.length != 4U && paddr.length != 8U) || paddr.address < COMPONENT_ARENA_BASE ||
        paddr.address >= COMPONENT_ARENA_END ||
        paddr.length > COMPONENT_ARENA_END - paddr.address) {
        return StartListBadPaddr;
    }
    start_list_region(list, paddr.region, &region);
    if (region.pages > START_LIST_PHYSICAL_PAGES_MAX) {
        return StartListBadPaddr;
    }

    return StartListOk;
}

/*
 * A known component and register, a slice of at most a register's ports
 * inside the I/O space, flags it knows, a symbol inside the arena or none,
 * and an id no port grant of its component uses: a PCI grant's id is one of
 * Microkit's I/O port ids, as a fixed grant's is. Where its ports are, and
 * whether they collide with others, is the kernel's to find when it starts
 * the list (ADR-571).
 */
static start_list_error_t check_pci_ioport(const StartList *list, uint32_t index)
{
    StartListPciIoport grant;
    uint32_t length;

    start_list_pci_ioport(list, index, &grant);
    length = (grant.flags & START_LIST_PCI_WIDE_SYMBOL) != 0 ? 8U : 4U;
    if (grant.component >= list->components || grant.id >= COMPONENT_CHANNELS ||
        grant.bar >= START_LIST_PCI_BARS || grant.size == 0 ||
        grant.size > START_LIST_PCI_PORTS_MAX ||
        grant.offset + grant.size > START_LIST_PCI_IO_SPACE ||
        (grant.flags & ~(START_LIST_PCI_BUS_MASTER | START_LIST_PCI_WIDE_SYMBOL)) != 0 ||
        (grant.address != 0 &&
         (grant.address < COMPONENT_ARENA_BASE || grant.address >= COMPONENT_ARENA_END ||
          length > COMPONENT_ARENA_END - grant.address))) {
        return StartListBadPciIoport;
    }
    for (uint32_t i = 0; i < list->ioports; i++) {
        StartListIoport fixed;

        start_list_ioport(list, i, &fixed);
        if (fixed.component == grant.component && fixed.id == grant.id) {
            return StartListBadPciIoport;
        }
    }
    for (uint32_t other = 0; other < index; other++) {
        StartListPciIoport earlier;

        start_list_pci_ioport(list, other, &earlier);
        if (earlier.component == grant.component && earlier.id == grant.id) {
            return StartListBadPciIoport;
        }
    }

    return StartListOk;
}

/*
 * A port grant of its own component's, named by no other interrupt, on a
 * channel id its component uses for nothing else, with flags it knows and a
 * symbol inside the arena or none. Which line it is, and whether it can be
 * given, is the kernel's to find when it starts the list (ADR-690).
 */
static start_list_error_t check_pci_irq(const StartList *list, uint32_t index, uint64_t *ids_seen)
{
    StartListPciIrq grant;
    StartListPciIoport ports;
    uint32_t length;

    start_list_pci_irq(list, index, &grant);
    length = (grant.flags & START_LIST_PCI_IRQ_WIDE_SYMBOL) != 0 ? 8U : 4U;
    if (grant.component >= list->components || grant.id >= COMPONENT_CHANNELS ||
        grant.pci_ioport >= list->pci_ioports ||
        (grant.flags & ~START_LIST_PCI_IRQ_WIDE_SYMBOL) != 0 ||
        (grant.address != 0 &&
         (grant.address < COMPONENT_ARENA_BASE || grant.address >= COMPONENT_ARENA_END ||
          length > COMPONENT_ARENA_END - grant.address))) {
        return StartListBadPciIrq;
    }
    start_list_pci_ioport(list, grant.pci_ioport, &ports);
    if (ports.component != grant.component) {
        return StartListBadPciIrq;
    }
    for (uint32_t other = 0; other < index; other++) {
        StartListPciIrq earlier;

        start_list_pci_irq(list, other, &earlier);
        if (earlier.pci_ioport == grant.pci_ioport) {
            return StartListBadPciIrq;
        }
    }

    uint64_t bit = (uint64_t) 1 << grant.id;

    if ((ids_seen[grant.component] & bit) != 0) {
        return StartListBadPciIrq;
    }
    ids_seen[grant.component] |= bit;

    return StartListOk;
}

start_list_error_t start_list_read(const uint8_t *bytes, size_t size, StartList *out)
{
    StartList list;

    if (size < HEADER_SIZE) {
        return StartListTruncated;
    }
    if (bytes[0] != 'F' || bytes[1] != '9' || bytes[2] != '5' || bytes[3] != 'S') {
        return StartListBadMagic;
    }
    if (read_u32(bytes, HEADER_VERSION) != START_LIST_VERSION) {
        return StartListBadVersion;
    }

    list.bytes = bytes;
    list.components = read_u32(bytes, HEADER_COMPONENTS);
    list.channels = read_u32(bytes, HEADER_CHANNELS);
    list.regions = read_u32(bytes, HEADER_REGIONS);
    list.maps = read_u32(bytes, HEADER_MAPS);
    list.ioports = read_u32(bytes, HEADER_IOPORTS);
    list.irqs = read_u32(bytes, HEADER_IRQS);
    list.paddrs = read_u32(bytes, HEADER_PADDRS);
    list.pci_ioports = read_u32(bytes, HEADER_PCI_IOPORTS);
    list.pci_irqs = read_u32(bytes, HEADER_PCI_IRQS);
    list.patches = read_u32(bytes, HEADER_PATCHES);
    list.data_size = read_u32(bytes, HEADER_DATA);
    if (list.components == 0 || list.components > START_LIST_COMPONENTS_MAX ||
        list.channels > START_LIST_CHANNELS_MAX || list.regions > START_LIST_REGIONS_MAX ||
        list.maps > START_LIST_MAPS_MAX || list.ioports > START_LIST_IOPORTS_MAX ||
        list.irqs > START_LIST_IRQS_MAX || list.paddrs > START_LIST_PADDRS_MAX ||
        list.pci_ioports > START_LIST_PCI_IOPORTS_MAX || list.pci_irqs > START_LIST_PCI_IRQS_MAX ||
        list.patches > START_LIST_PATCHES_MAX || list.data_size > size) {
        return StartListBadCounts;
    }

    list.components_at = HEADER_SIZE;
    list.channels_at = list.components_at + (size_t) list.components * COMPONENT_SIZE;
    list.regions_at = list.channels_at + (size_t) list.channels * CHANNEL_SIZE;
    list.maps_at = list.regions_at + (size_t) list.regions * REGION_SIZE;
    list.ioports_at = list.maps_at + (size_t) list.maps * MAP_SIZE;
    list.irqs_at = list.ioports_at + (size_t) list.ioports * IOPORT_SIZE;
    list.paddrs_at = list.irqs_at + (size_t) list.irqs * IRQ_SIZE;
    list.pci_ioports_at = list.paddrs_at + (size_t) list.paddrs * PADDR_SIZE;
    list.pci_irqs_at = list.pci_ioports_at + (size_t) list.pci_ioports * PCI_IOPORT_SIZE;
    list.patches_at = list.pci_irqs_at + (size_t) list.pci_irqs * PCI_IRQ_SIZE;
    list.data_at = list.patches_at + (size_t) list.patches * PATCH_SIZE;
    if (list.data_at > size || list.data_size != size - list.data_at) {
        return StartListTruncated;
    }

    uint32_t last_priority = START_LIST_PRIORITY_MAX;
    uint32_t bios_holders = 0;

    for (uint32_t i = 0; i < list.components; i++) {
        start_list_error_t error = check_component(&list, i, &last_priority);

        if (error != StartListOk) {
            return error;
        }
        if ((read_u32(list.bytes + list.components_at + i * COMPONENT_SIZE, COMPONENT_FLAGS) &
             START_LIST_BIOS) != 0) {
            bios_holders++;
        }
    }
    /* The BIOS's megabyte is the machine's: one component works there. */
    if (bios_holders > 1) {
        return StartListBadComponent;
    }
    uint64_t ids_seen[START_LIST_COMPONENTS_MAX] = {0};

    for (uint32_t i = 0; i < list.channels; i++) {
        start_list_error_t error = check_channel(&list, i, ids_seen);

        if (error != StartListOk) {
            return error;
        }
    }
    for (uint32_t i = 0; i < list.regions; i++) {
        start_list_error_t error = check_region(&list, i);

        if (error != StartListOk) {
            return error;
        }
    }
    for (uint32_t i = 0; i < list.maps; i++) {
        start_list_error_t error = check_map(&list, i);

        if (error != StartListOk) {
            return error;
        }
    }
    for (uint32_t i = 0; i < list.ioports; i++) {
        start_list_error_t error = check_ioport(&list, i);

        if (error != StartListOk) {
            return error;
        }
    }
    for (uint32_t i = 0; i < list.irqs; i++) {
        start_list_error_t error = check_irq(&list, i, ids_seen);

        if (error != StartListOk) {
            return error;
        }
    }
    for (uint32_t i = 0; i < list.paddrs; i++) {
        start_list_error_t error = check_paddr(&list, i);

        if (error != StartListOk) {
            return error;
        }
    }
    for (uint32_t i = 0; i < list.pci_ioports; i++) {
        start_list_error_t error = check_pci_ioport(&list, i);

        if (error != StartListOk) {
            return error;
        }
    }
    for (uint32_t i = 0; i < list.pci_irqs; i++) {
        start_list_error_t error = check_pci_irq(&list, i, ids_seen);

        if (error != StartListOk) {
            return error;
        }
    }
    for (uint32_t i = 0; i < list.patches; i++) {
        start_list_error_t error = check_patch(&list, i);

        if (error != StartListOk) {
            return error;
        }
    }

    *out = list;

    return StartListOk;
}

void start_list_component(const StartList *list, uint32_t index, StartListComponent *out)
{
    const uint8_t *entry = list->bytes + list->components_at + index * COMPONENT_SIZE;

    memcpy(out->name, entry, COMPONENT_NAME_SIZE);
    memcpy(out->image, entry + COMPONENT_IMAGE, COMPONENT_NAME_SIZE);
    out->name[COMPONENT_NAME_SIZE - 1] = '\0';
    out->image[COMPONENT_NAME_SIZE - 1] = '\0';
    out->priority = read_u32(entry, COMPONENT_PRIORITY);
    out->stack_size = read_u32(entry, COMPONENT_STACK);
    out->first_patch = read_u32(entry, COMPONENT_FIRST_PATCH);
    out->patches = read_u32(entry, COMPONENT_PATCHES);
    out->flags = read_u32(entry, COMPONENT_FLAGS);
}

void start_list_channel(const StartList *list, uint32_t index, StartListChannel *out)
{
    const uint8_t *entry = list->bytes + list->channels_at + index * CHANNEL_SIZE;

    out->first = entry[CHANNEL_FIRST];
    out->first_id = entry[CHANNEL_FIRST_ID];
    out->second = entry[CHANNEL_SECOND];
    out->second_id = entry[CHANNEL_SECOND_ID];
    out->flags = entry[CHANNEL_FLAGS];
}

void start_list_region(const StartList *list, uint32_t index, StartListRegion *out)
{
    out->pages = read_u32(list->bytes + list->regions_at + index * REGION_SIZE, 0);
}

void start_list_map(const StartList *list, uint32_t index, StartListMap *out)
{
    const uint8_t *entry = list->bytes + list->maps_at + index * MAP_SIZE;

    out->component = entry[MAP_COMPONENT];
    out->region = read_u16(entry, MAP_REGION);
    out->address = read_u32(entry, MAP_ADDRESS);
    out->writable = (entry[MAP_FLAGS] & MAP_WRITABLE) != 0;
}

void start_list_ioport(const StartList *list, uint32_t index, StartListIoport *out)
{
    const uint8_t *entry = list->bytes + list->ioports_at + index * IOPORT_SIZE;

    out->component = entry[IOPORT_COMPONENT];
    out->id = entry[IOPORT_ID];
    out->base = read_u16(entry, IOPORT_BASE);
    out->size = read_u16(entry, IOPORT_SIZE_AT);
}

void start_list_irq(const StartList *list, uint32_t index, StartListIrq *out)
{
    const uint8_t *entry = list->bytes + list->irqs_at + index * IRQ_SIZE;

    out->component = entry[IRQ_COMPONENT];
    out->id = entry[IRQ_ID];
    out->line = entry[IRQ_LINE];
    out->flags = entry[IRQ_FLAGS];
}

void start_list_paddr(const StartList *list, uint32_t index, StartListPaddr *out)
{
    const uint8_t *entry = list->bytes + list->paddrs_at + index * PADDR_SIZE;

    out->component = entry[PADDR_COMPONENT];
    out->length = entry[PADDR_LENGTH];
    out->region = read_u16(entry, PADDR_REGION);
    out->address = read_u32(entry, PADDR_ADDRESS);
}

void start_list_pci_ioport(const StartList *list, uint32_t index, StartListPciIoport *out)
{
    const uint8_t *entry = list->bytes + list->pci_ioports_at + index * PCI_IOPORT_SIZE;

    out->component = entry[PCI_IOPORT_COMPONENT];
    out->id = entry[PCI_IOPORT_ID];
    out->bar = entry[PCI_IOPORT_BAR];
    out->flags = entry[PCI_IOPORT_FLAGS];
    out->class_code = entry[PCI_IOPORT_CLASS];
    out->subclass = entry[PCI_IOPORT_SUBCLASS];
    out->prog_if = entry[PCI_IOPORT_PROG_IF];
    out->prog_if_mask = entry[PCI_IOPORT_PROG_IF_MASK];
    out->vendor = read_u16(entry, PCI_IOPORT_VENDOR);
    out->device_id = read_u16(entry, PCI_IOPORT_DEVICE);
    out->offset = read_u16(entry, PCI_IOPORT_OFFSET);
    out->size = read_u16(entry, PCI_IOPORT_SIZE_AT);
    out->address = read_u32(entry, PCI_IOPORT_ADDRESS);
}

void start_list_pci_irq(const StartList *list, uint32_t index, StartListPciIrq *out)
{
    const uint8_t *entry = list->bytes + list->pci_irqs_at + index * PCI_IRQ_SIZE;

    out->component = entry[PCI_IRQ_COMPONENT];
    out->id = entry[PCI_IRQ_ID];
    out->pci_ioport = entry[PCI_IRQ_PCI_IOPORT];
    out->flags = entry[PCI_IRQ_FLAGS];
    out->address = read_u32(entry, PCI_IRQ_ADDRESS);
}

bool start_list_region_physical(const StartList *list, uint32_t region)
{
    for (uint32_t i = 0; i < list->paddrs; i++) {
        StartListPaddr paddr;

        start_list_paddr(list, i, &paddr);
        if (paddr.region == region) {
            return true;
        }
    }

    return false;
}

void start_list_patch(const StartList *list, uint32_t index, StartListPatch *out)
{
    const uint8_t *entry = list->bytes + list->patches_at + index * PATCH_SIZE;

    out->address = read_u32(entry, PATCH_ADDRESS);
    out->data_offset = read_u32(entry, PATCH_DATA_OFFSET);
    out->length = read_u32(entry, PATCH_LENGTH);
}

const uint8_t *start_list_patch_data(const StartList *list, const StartListPatch *patch)
{
    return list->bytes + list->data_at + patch->data_offset;
}

/*
 * A component that calls another waits in that call for good once the other
 * ends (ADR-176), so whatever starts a component again starts its callers
 * again too, and theirs, after it.
 */
void start_list_callers(const StartList *list, uint32_t index,
                        bool members[START_LIST_COMPONENTS_MAX])
{
    bool grew = true;

    for (uint32_t i = 0; i < START_LIST_COMPONENTS_MAX; i++) {
        members[i] = i == index;
    }
    while (grew) {
        grew = false;
        for (uint32_t i = 0; i < list->channels; i++) {
            StartListChannel channel;

            start_list_channel(list, i, &channel);
            if ((channel.flags & START_LIST_FIRST_CALLS) != 0 && members[channel.second] &&
                !members[channel.first]) {
                members[channel.first] = true;
                grew = true;
            }
            if ((channel.flags & START_LIST_SECOND_CALLS) != 0 && members[channel.first] &&
                !members[channel.second]) {
                members[channel.second] = true;
                grew = true;
            }
        }
    }
}

const char *start_list_error_text(start_list_error_t error)
{
    switch (error) {
    case StartListOk:
        return "ok";
    case StartListTruncated:
        return "truncated";
    case StartListBadMagic:
        return "not a start list";
    case StartListBadVersion:
        return "another version";
    case StartListBadCounts:
        return "bad counts";
    case StartListBadName:
        return "a bad name";
    case StartListBadComponent:
        return "a bad component";
    case StartListBadOrder:
        return "out of priority order";
    case StartListBadChannel:
        return "a bad channel";
    case StartListBadRegion:
        return "a bad memory region";
    case StartListBadMap:
        return "a bad map";
    case StartListBadIoport:
        return "ports it may not be given";
    case StartListBadIrq:
        return "an interrupt it may not be given";
    case StartListBadPaddr:
        return "a bad physical address";
    case StartListBadPciIoport:
        return "a PCI grant it may not be given";
    case StartListBadPciIrq:
        return "a PCI interrupt it may not be given";
    case StartListBadPatch:
        return "a bad patch";
    }

    return "unknown";
}
