/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _COMPONENT_ABI_H_
#define _COMPONENT_ABI_H_

/*
 * What a native component and the kernel agree on (ADR-176). The kernel and
 * the components' runtime both build from this one header, so neither can
 * drift from the other.
 *
 * A component reaches the kernel through INT 0x30 like any program, with an ID
 * from a namespace of its own that only components may use. The arguments
 * travel in registers, as the private calls take theirs: nothing called the
 * gate through a thunk, so nothing pushed any.
 */

#define COMPONENT_CALL_NAMESPACE 0xEU

/*
 * Wait for the next event. In: ECX a deferred notification's channel, or
 * COMPONENT_NO_CHANNEL; EBX 1 when the protected call last delivered is
 * answered, with EDX its reply's message info and the reply's message
 * registers in the page. Out: EAX the event; for COMPONENT_EVENT_NOTIFIED,
 * ECX and EDX the low and high halves of the channels that notified; for
 * COMPONENT_EVENT_PROTECTED, ECX the channel and EDX the message info, with
 * the message registers in the page.
 */
#define COMPONENT_CALL_WAIT 0xE000U

/* Notify a channel. In: ECX the channel. */
#define COMPONENT_CALL_NOTIFY 0xE001U

/*
 * Call over a channel and wait for the answer. In: ECX the channel, EDX the
 * message info, the message registers in the page. Out: EAX the reply's
 * message info, its message registers in the page.
 */
#define COMPONENT_CALL_PPCALL 0xE002U

/* Write a debug line. In: ECX the text, EDX its length; a longer one is cut. */
#define COMPONENT_CALL_DEBUG 0xE003U

/*
 * Read a boot module (ADR-178). In: ECX its name, EDX the name's length,
 * EBX an offset into it, ESI where to put its bytes, EDI how many. Out: EAX
 * how many were copied, fewer only at the module's end; with EDI 0, the
 * module's size instead; COMPONENT_NO_MODULE when the boot has none of that
 * name. The name is found as any module's is, by its file name, ignoring
 * case.
 */
#define COMPONENT_CALL_MODULE_READ 0xE004U

#define COMPONENT_NO_MODULE 0xFFFFFFFFU

/* A module's name, as a component may ask for one, with room for a terminator. */
#define COMPONENT_MODULE_NAME_SIZE 64U

/*
 * Offer a drive to the kernel, as a file system's server (ADR-178). In: ECX
 * the drive's letter, EDX where a region of the component's own, laid out as
 * fs_protocol.h's FsRegion and mapped by it alone, starts, EBX a channel the
 * start list left unused, which becomes the component's channel to the
 * kernel. Out: EAX 1 when the drive is taken, 0 when it has a volume already.
 */
#define COMPONENT_CALL_OFFER_DRIVE 0xE005U

/*
 * Acknowledge an interrupt (ADR-380): its line, masked since it fired, is let
 * through again. In: ECX the interrupt's channel, one the start list gave the
 * component.
 */
#define COMPONENT_CALL_IRQ_ACK 0xE006U

/*
 * Offer a sound device to the kernel, as the audio server (ADR-386). In: ECX
 * where a region of the component's own, laid out as sound_server.h says and
 * mapped by it alone, starts, EDX where its data region starts, one of its
 * maps, EBX a channel the start list left unused, which becomes the
 * component's channel to the kernel. Out: EAX 1 when the device is taken, 0
 * when the kernel has one already.
 */
#define COMPONENT_CALL_OFFER_SOUND 0xE007U

/*
 * The BIOS's megabyte (ADR-401), for a component its start list gives it to
 * (<vm86 bios="true"/>): its linear 0 to 1 MiB becomes the machine's own first
 * megabyte, the real interrupt table, the BIOS's data, video memory and the
 * ROMs, which one component holds at a time. Out: EAX COMPONENT_BIOS_GIVEN, or
 * COMPONENT_BIOS_BUSY while another holds it. A component without the grant
 * is ended.
 */
#define COMPONENT_CALL_BIOS_MEGABYTE 0xE008U

/*
 * Run real-mode code there in virtual-8086 mode (ADR-401), as DOSHOST's
 * timed run (ADR-303): ECX where a bios.h BiosRun of the component's starts,
 * which holds the registers and gets them back with what ended the run; EDX
 * how many milliseconds it may take, at most COMPONENT_BIOS_TIMEOUT_MAX.
 * Ports the component's map holds run as they are, other ports, INT n and
 * HLT end the run. Out: EAX the event, BIOS_EVENT_NOT_RUN with no megabyte.
 * A component without the grant is ended.
 */
#define COMPONENT_CALL_BIOS_RUN 0xE009U

/*
 * Offer the kernel a display, as a display server (ADR-402). In: ECX where a
 * region of the component's own, laid out as display_server.h says and mapped
 * by it alone, starts, EDX where its surface starts, another region of its
 * own that it alone maps, large enough for the desktop, EBX a channel the
 * start list left unused, which becomes the component's channel to the
 * kernel. The kernel draws the desktop there from then on. Out: EAX 1 when
 * the display is taken, 0 when the kernel has one already.
 */
#define COMPONENT_CALL_OFFER_DISPLAY 0xE00AU

/*
 * Map a framebuffer (ADR-402), for a component its start list gives one
 * (<framebuffer/>). In: ECX its physical address, page-aligned, or 0 for the
 * boot loader's, EDX its size in bytes (ignored for the boot loader's, which
 * is mapped whole), EBX where in the component, a free 64 KiB boundary, ESI
 * where a display_server.h DisplayFramebuffer receives the boot loader's
 * description, for ECX 0. A range with RAM in it by the boot loader's memory
 * map, or larger than COMPONENT_FRAMEBUFFER_MAX, is refused. Out: EAX 1 when
 * mapped, 0 when refused. A component without the grant is ended.
 */
#define COMPONENT_CALL_MAP_FRAMEBUFFER 0xE00BU
#define COMPONENT_FRAMEBUFFER_MAX 0x1000000U

/*
 * DirectSound's buffers, read by the audio server through the kernel
 * (ADR-493), for the wave device's server alone: another component is ended.
 * 0xE010, the next buffer: in, ECX the name of the buffer after which to look,
 * 0 for the first, EDX where a sound_server.h SoundServerBuffer goes with its
 * samples after it, EBX the most bytes of samples to copy (SOUND_SERVER_READ_MAX
 * at most). Out: EAX the playing buffer with the least name past ECX, 0 when
 * none plays; its head written and its samples copied from its read position,
 * up to its end.
 * 0xE011, a buffer mixed: in, ECX its name, EDX where the server's state for it
 * is (SOUND_SERVER_BUFFER_STATE bytes, the generation it mixed with first, kept
 * by the kernel for the next 0xE010), EBX the bytes of samples the mixer took.
 * Out: EAX 0, or 1 for a buffer gone meanwhile. The read position moves on, a
 * looping buffer wraps, one played once stops at its end, and its status area
 * is written; a buffer set meanwhile keeps the position it was set to.
 */
#define COMPONENT_CALL_SOUND_NEXT 0xE010U
#define COMPONENT_CALL_SOUND_DONE 0xE011U

/*
 * Wait for one channel inside an entry point (ADR-572), as a driver waits
 * for its device's interrupt while it answers a protected call, which
 * Microkit's loop cannot: in, ECX the channel, one of its interrupts or a
 * channel whose other end notifies it, EDX the most milliseconds to wait,
 * 1 to COMPONENT_WAIT_CHANNEL_MAX. Out: EAX 1 when that channel notified,
 * its notification taken, 0 when the time passed. Notifications on its
 * other channels stay for its next wait, and calls wait their turn. Any
 * other channel, or time, ends the component.
 */
#define COMPONENT_CALL_WAIT_CHANNEL 0xE018U
#define COMPONENT_WAIT_CHANNEL_MAX 60000U

/*
 * Time (ADR-694), behind sDDF's timer client (sddf/timer/client.h).
 * 0xE028, a timeout: in, ECX a channel the start list left unused, EDX how
 * many milliseconds from now it notifies the component, once, at most
 * COMPONENT_TIMEOUT_MAX: never early, and at most two of the kernel's ticks of
 * 10 ms late. Another takes the place of one still to come. No run waits for
 * one: a component that only looks around now and then keeps none going.
 * 0xE029, the time: out, EAX and EDX the low and the high half of the time
 * since the machine started, COMPONENT_TIME_HZ to the second.
 */
#define COMPONENT_CALL_TIMEOUT 0xE028U
#define COMPONENT_CALL_TIME 0xE029U
#define COMPONENT_TIMEOUT_MAX 0x3FFFFFFFU
#define COMPONENT_TIME_HZ 1193182U

/*
 * Memory as it is needed (ADR-694). 0xE02A: in, ECX how many bytes; out, EAX
 * where they are, zeroed, in whole pages on a 64 KiB boundary, or 0 when the
 * machine has not so many left; with ECX 0, EAX how much memory the machine
 * has in all. 0xE02B gives back what 0xE02A gave, whole: in, ECX where it is.
 * Any other address ends the component. What it keeps goes back as it ends.
 */
#define COMPONENT_CALL_MEMORY_TAKE 0xE02AU
#define COMPONENT_CALL_MEMORY_GIVE 0xE02BU

/*
 * Random bytes (ADR-694): in, ECX where they go, EDX how many, 1 to
 * COMPONENT_RANDOM_MAX.
 */
#define COMPONENT_CALL_RANDOM 0xE02CU
#define COMPONENT_RANDOM_MAX 256U

/*
 * Leave (ADR-694): the component ends, as one does that has nothing to do on
 * this machine, a driver with no card. Its memory and its place among the
 * processes go back. It is no failure: a boot goes on with the next
 * component, and init is not told.
 */
#define COMPONENT_CALL_LEAVE 0xE02DU

/*
 * Offer the kernel the network, as the network process (ADR-702). In: ECX
 * where a region of the component's own, laid out as net_protocol.h's
 * NetRegion and mapped by it alone, starts, EBX a channel the start list left
 * unused, which becomes the component's channel to the kernel. The region need
 * not be served yet: its magic says from when on it is, and a notification
 * has the kernel look. Out: EAX 1 when the network is taken, 0 when the kernel
 * has one already.
 */
#define COMPONENT_CALL_OFFER_NETWORK 0xE02EU

/*
 * Offer an FM chip to the kernel, as its driver (ADR-729). In: ECX where a
 * region of the component's own, laid out as fm_server.h says and mapped by it
 * alone, starts, EDX a channel the start list left unused, on which the kernel
 * tells of new register writes. Out: EAX 1 when the chip is taken, 0 when the
 * kernel has one already.
 */
#define COMPONENT_CALL_OFFER_FM 0xE030U

#define COMPONENT_BIOS_GIVEN 0U
#define COMPONENT_BIOS_BUSY 1U
#define COMPONENT_BIOS_NO_MEMORY 2U
#define COMPONENT_BIOS_TIMEOUT_MAX 10000U

#define COMPONENT_EVENT_NOTIFIED 1U
#define COMPONENT_EVENT_PROTECTED 2U

/* How many message registers a call carries: the length in its message info, a 32-bit seL4's. */
#define COMPONENT_MSGINFO_LENGTH 0x7FU

#define COMPONENT_NO_CHANNEL 0xFFFFFFFFU

/*
 * Channels are numbered 0 to 61 at each end, as Microkit numbers them, and a
 * component hears from all of its channels at once through 64 bits.
 */
#define COMPONENT_CHANNELS 62U

#define COMPONENT_NAME_SIZE 64U

#define COMPONENT_DEBUG_LINE_MAX 128U

/*
 * The component's own page, seL4's IPC buffer in all but name: the message
 * registers a call carries. Each is 64 bits wide, since sDDF's OS layer
 * passes uint64_t values through them; a 32-bit seL4 word reaches the low
 * half. A Win32 process keeps its parameters at the same address, which a
 * component has no use for.
 */
#define COMPONENT_PAGE_ADDRESS 0x7FFD0000U
#define COMPONENT_MESSAGE_REGISTERS 120U

/*
 * Where a component's ELF segments and maps may lie: the private arena, below
 * its page.
 */
#define COMPONENT_ARENA_BASE 0x00400000U
#define COMPONENT_ARENA_END COMPONENT_PAGE_ADDRESS

#endif /* _COMPONENT_ABI_H_ */
