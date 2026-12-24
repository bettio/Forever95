/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The component calls (component_abi.h): INT 0x30 with the ID in EAX and the
 * arguments in registers. The "memory" clobber is what makes the message
 * registers in the page, which the kernel reads and writes during a call,
 * go out before it and come back after it.
 */

#include "runtime.h"

#include "forever95/bios_run.h"
#include "forever95/component_abi.h"
#include "forever95/display_server.h"
#include "forever95/fm_server.h"
#include "forever95/fs_server.h"
#include "forever95/leave.h"
#include "forever95/memory.h"
#include "forever95/module.h"
#include "forever95/net_server.h"
#include "forever95/random.h"
#include "forever95/sound_server.h"
#include "forever95/wait_channel.h"
#include "microkit.h"

RuntimeEvent runtime_wait(uint32_t signal, uint32_t reply_due, uint32_t reply)
{
    uint32_t kind = COMPONENT_CALL_WAIT;
    uint32_t first = signal;
    uint32_t second = reply;
    uint32_t due = reply_due;

    __asm__ __volatile__("int $0x30"
                         : "+a"(kind), "+c"(first), "+d"(second), "+b"(due)
                         :
                         : "memory");

    RuntimeEvent event = {kind, first, second};

    return event;
}

void runtime_notify(uint32_t channel)
{
    uint32_t id = COMPONENT_CALL_NOTIFY;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(channel) : : "edx", "memory");
}

void runtime_irq_ack(uint32_t channel)
{
    uint32_t id = COMPONENT_CALL_IRQ_ACK;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(channel) : : "edx", "memory");
}

bool forever95_wait_channel(unsigned int channel, uint32_t milliseconds)
{
    uint32_t id = COMPONENT_CALL_WAIT_CHANNEL;
    uint32_t number = channel;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(number), "+d"(milliseconds) : : "memory");

    return id != 0;
}

uint32_t runtime_ppcall(uint32_t channel, uint32_t msginfo)
{
    uint32_t id = COMPONENT_CALL_PPCALL;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(channel), "+d"(msginfo) : : "memory");

    return id;
}

void runtime_debug(const char *text, uint32_t length)
{
    uint32_t id = COMPONENT_CALL_DEBUG;
    uint32_t address = (uint32_t) text;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(address), "+d"(length) : : "memory");
}

void runtime_timeout(uint32_t channel, uint32_t milliseconds)
{
    uint32_t id = COMPONENT_CALL_TIMEOUT;

    __asm__ __volatile__("int $0x30" : "+a"(id) : "c"(channel), "d"(milliseconds) : "memory");
}

uint64_t runtime_time(void)
{
    uint32_t low = COMPONENT_CALL_TIME;
    uint32_t high;

    __asm__ __volatile__("int $0x30" : "+a"(low), "=d"(high) : : "memory");

    return (uint64_t) high << 32 | low;
}

static uint32_t memory_take(uint32_t size)
{
    uint32_t id = COMPONENT_CALL_MEMORY_TAKE;

    __asm__ __volatile__("int $0x30" : "+a"(id) : "c"(size) : "memory");

    return id;
}

uint32_t forever95_memory_of_machine(void)
{
    return memory_take(0);
}

void *forever95_memory_take(uint32_t size)
{
    return size != 0 ? (void *) memory_take(size) : (void *) 0;
}

void forever95_memory_give(void *memory)
{
    uint32_t id = COMPONENT_CALL_MEMORY_GIVE;

    __asm__ __volatile__("int $0x30" : "+a"(id) : "c"(memory) : "memory");
}

void forever95_random(void *into, uint32_t size)
{
    uint8_t *at = into;

    while (size != 0) {
        uint32_t id = COMPONENT_CALL_RANDOM;
        uint32_t part = size < COMPONENT_RANDOM_MAX ? size : COMPONENT_RANDOM_MAX;

        __asm__ __volatile__("int $0x30" : "+a"(id) : "c"(at), "d"(part) : "memory");
        at += part;
        size -= part;
    }
}

void forever95_leave(void)
{
    for (;;) {
        uint32_t id = COMPONENT_CALL_LEAVE;

        __asm__ __volatile__("int $0x30" : "+a"(id) : : "memory");
    }
}

static uint32_t module_call(const char *name, uint32_t offset, void *into, uint32_t size)
{
    uint32_t id = COMPONENT_CALL_MODULE_READ;
    uint32_t address = (uint32_t) name;
    uint32_t length = 0;
    uint32_t destination = (uint32_t) into;

    while (name[length] != '\0') {
        length++;
    }
    __asm__ __volatile__("int $0x30"
                         : "+a"(id), "+c"(address), "+d"(length), "+b"(offset), "+S"(destination),
                           "+D"(size)
                         :
                         : "memory");

    return id;
}

uint32_t forever95_module_size(const char *name)
{
    return module_call(name, 0, (void *) 0, 0);
}

uint32_t forever95_module_read(const char *name, uint32_t offset, void *into, uint32_t size)
{
    return size != 0 ? module_call(name, offset, into, size) : 0;
}

uint32_t forever95_offer_drive(char letter, FsRegion *region, uint32_t channel)
{
    uint32_t id = COMPONENT_CALL_OFFER_DRIVE;
    uint32_t drive = (uint32_t) (uint8_t) letter;
    uint32_t address = (uint32_t) region;
    uint32_t link = channel;

    __asm__ __volatile__("int $0x30"
                         : "+a"(id), "+c"(drive), "+d"(address), "+b"(link)
                         :
                         : "memory");
    /* The kernel's end is the server's to notify from now on. */
    if (id == 1) {
        microkit_notifications |= (uint64_t) 1 << channel;
    }

    return id;
}

uint32_t forever95_offer_sound(SoundServerHeader *region, void *data, uint32_t channel)
{
    uint32_t id = COMPONENT_CALL_OFFER_SOUND;
    uint32_t address = (uint32_t) region;
    uint32_t samples = (uint32_t) data;
    uint32_t link = channel;

    __asm__ __volatile__("int $0x30"
                         : "+a"(id), "+c"(address), "+d"(samples), "+b"(link)
                         :
                         : "memory");
    /* As a drive's server: the kernel's end is the server's to notify from now on. */
    if (id == 1) {
        microkit_notifications |= (uint64_t) 1 << channel;
    }

    return id;
}

uint32_t forever95_offer_network(NetRegion *region, uint32_t channel)
{
    uint32_t id = COMPONENT_CALL_OFFER_NETWORK;

    __asm__ __volatile__("int $0x30" : "+a"(id) : "c"(region), "b"(channel) : "memory");
    /* As a drive's server: the kernel's end is the process's to notify from now on. */
    if (id == 1) {
        microkit_notifications |= (uint64_t) 1 << channel;
    }

    return id;
}

uint32_t forever95_offer_fm(FmServer *region, uint32_t channel)
{
    uint32_t id = COMPONENT_CALL_OFFER_FM;
    uint32_t address = (uint32_t) region;
    uint32_t link = channel;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(address), "+d"(link) : : "memory");

    return id;
}

uint32_t forever95_sound_next(uint32_t after, SoundServerBuffer *into, uint32_t room)
{
    uint32_t id = COMPONENT_CALL_SOUND_NEXT;
    uint32_t name = after;
    uint32_t to = (uint32_t) into;
    uint32_t most = room;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(name), "+d"(to), "+b"(most) : : "memory");

    return id;
}

uint32_t forever95_sound_done(uint32_t name, const void *state, uint32_t used)
{
    uint32_t id = COMPONENT_CALL_SOUND_DONE;
    uint32_t which = name;
    uint32_t from = (uint32_t) state;
    uint32_t taken = used;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(which), "+d"(from), "+b"(taken) : : "memory");

    return id;
}

uint32_t forever95_bios_megabyte(void)
{
    uint32_t id = COMPONENT_CALL_BIOS_MEGABYTE;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "memory");

    return id;
}

uint32_t forever95_bios_run(BiosRun *run, uint32_t milliseconds)
{
    uint32_t id = COMPONENT_CALL_BIOS_RUN;
    uint32_t block = (uint32_t) run;
    uint32_t timeout = milliseconds;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(block), "+d"(timeout) : : "memory");

    return id;
}

uint32_t forever95_offer_display(DisplayServerHeader *header, void *surface, uint32_t channel)
{
    uint32_t id = COMPONENT_CALL_OFFER_DISPLAY;
    uint32_t address = (uint32_t) header;
    uint32_t pixels = (uint32_t) surface;
    uint32_t link = channel;

    __asm__ __volatile__("int $0x30"
                         : "+a"(id), "+c"(address), "+d"(pixels), "+b"(link)
                         :
                         : "memory");
    /* As a drive's server: the kernel's end is the server's to notify from now on. */
    if (id == 1) {
        microkit_notifications |= (uint64_t) 1 << channel;
    }

    return id;
}

uint32_t forever95_map_framebuffer(uint32_t address, uint32_t size, void *at,
                                   DisplayFramebuffer *described)
{
    uint32_t id = COMPONENT_CALL_MAP_FRAMEBUFFER;
    uint32_t physical = address;
    uint32_t bytes = size;
    uint32_t place = (uint32_t) at;
    uint32_t out = (uint32_t) described;

    __asm__ __volatile__("int $0x30"
                         : "+a"(id), "+c"(physical), "+d"(bytes), "+b"(place), "+S"(out)
                         :
                         : "memory");

    return id;
}
