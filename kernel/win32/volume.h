/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VOLUME_H_
#define _VOLUME_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "component.h"
#include "fs_protocol.h"
#include "volume_lock.h"

/*
 * The drives file systems' servers offer the kernel (ADR-178): one volume a
 * letter, each a server's region of request slots (fs_protocol.h) and its
 * channel to the kernel. A Win32 thread takes a slot, writes its request,
 * asks, and waits until the server answers or ends; a server that ends fails
 * every request it had not answered, and its drive stays, not ready, until
 * the last slot in use is given back.
 */

#define VOLUME_DRIVES 26U

/*
 * The requests told and not yet in a slot, every volume's together: a close
 * for every file object, and an access dated for as many handles again
 * (PROVISIONAL: a program closing more duplicates while every slot is taken);
 * and each drive mounted again, once, for a lock its program ended with.
 */
#define VOLUME_TOLD_MAX (256U + VOLUME_DRIVES)

typedef enum
{
    /* The server answered: the slot holds its answer. */
    VolumeAnswered,
    /* No server offered the drive. */
    VolumeNone,
    /* The drive's server has ended. */
    VolumeNotReady
} volume_result_t;

/**
 * @brief Take a drive's offer from its server, through 0xE005
 *
 * @param server The component offering it
 * @param letter The drive, 'A' to 'Z'
 * @param region Its request region, which the volume holds a reference to
 * @param channel The server's channel to the kernel
 * @return false when the drive has a volume already, ready or not
 */
bool volume_offer(Component *server, uint32_t letter, ComponentRegion *region, uint32_t channel);

/**
 * @brief Whether the kernel mounts each drive as its server offers it (ADR-183)
 *
 * A boot with init leaves the mounting to init; any other has the kernel tell
 * the server to mount as it takes the offer. On until turned off.
 */
void volume_set_automount(bool mount);

/**
 * @brief A server notified the kernel: wake the threads whose requests it answered
 *
 * @param drive The volume's index, 0 for A:
 */
void volume_notified(uint32_t drive);

/**
 * @brief A server ended: fail what it had not answered, and wake whoever waits
 */
void volume_server_ended(const Component *server);

/**
 * @brief Take a free slot of the drive's volume for the current thread, waiting for one
 *
 * @param letter The drive, either case
 * @param[out] result Why there is no slot, when there is none
 * @return The slot, its request fields zeroed, or NULL
 */
FsSlot *volume_begin(uint32_t letter, volume_result_t *result);

/**
 * @brief Ask the request written into a slot, and wait for the answer
 *
 * @return VolumeAnswered, or VolumeNotReady when the server ended first
 */
volume_result_t volume_ask(FsSlot *slot);

/**
 * @brief A count the server answered in a slot, read once
 *
 * The server's code may run between two of the kernel's reads of its answer,
 * so the count that is checked must be the one that is used (ADR-353).
 *
 * @param field The slot's field
 */
static inline uint32_t volume_read_once(const uint32_t *field)
{
    return *(const volatile uint32_t *) field;
}

/**
 * @brief Give a slot back, answered or not
 */
void volume_end(FsSlot *slot);

/**
 * @brief Tell the drive's server something without waiting for its answer
 *
 * For what must reach the server wherever the kernel is, a file's last
 * close above all, even where no thread can wait. The request goes into a
 * free slot at once, or into the first slot given back, before any thread
 * waiting for one, so it keeps its place among the requests asked after it.
 * Its slot is given back when the server answers.
 *
 * @param argument The request's arguments[0], its only one
 * @return false when the drive has no server, or VOLUME_TOLD_MAX requests wait already
 */
bool volume_tell(uint32_t letter, uint32_t op, uint32_t argument);

/**
 * @brief A thread holding a slot was destroyed: give the slot back once it can be
 */
void volume_slot_abandon(FsSlot *slot);

/**
 * @brief Whether a drive has a volume whose server lives
 */
bool volume_ready(uint32_t letter);

/**
 * @brief Whether a drive a server offered under one reservation has still not gone
 *
 * A server that ended keeps its drive until the last slot in use is given
 * back; a restart waits for that (ADR-184).
 */
bool volume_served_by(const Component *server, uint32_t generation);

/**
 * @brief The drive's epoch, which every offer and every unmount moves (ADR-183)
 *
 * An open or a search made under one epoch is closed under the next, and the
 * server's name for it may name another one since; so nothing more is asked
 * of it, and its close tells the server nothing.
 */
uint32_t volume_epoch(uint32_t letter);

/**
 * @brief Ask the drive's server to mount its volume, and wait for the answer
 *
 * @return 0 when it is mounted, ERROR_INVALID_DRIVE when no server offers the
 * drive, ERROR_NOT_READY when its server has ended, or the server's own
 * error for a mount that failed
 */
uint32_t volume_mount(uint32_t letter);

/**
 * @brief Ask the drive's server to close everything and unmount, and wait for the answer
 *
 * @return As volume_mount's
 */
uint32_t volume_unmount(uint32_t letter);

/**
 * @brief The drive's lock, for its level, its permissions and its flag (ADR-602)
 *
 * @param letter 'A' to 'Z'
 */
const VolumeLock *volume_lock_of(uint32_t letter);

/**
 * @brief A lock of the drive's volume for the current program
 *
 * Level 0 is refused while any file of the volume is open or asked for.
 *
 * @param watched Whether something else of the volume is held open: a folder watched
 */
bool volume_take_lock(uint32_t letter, uint32_t level, uint32_t permissions, bool watched);

/**
 * @brief The current program gives its last lock of the volume back
 *
 * The volume is mounted again first, waiting for its server, when its sectors
 * were written past its files and the lock that goes is the formatting lock
 * or the last: whatever was made of it is what everyone finds then.
 *
 * @return false when the program holds none
 */
bool volume_give_lock(uint32_t letter);

/**
 * @brief Whether the current program holds the drive at level 0, alone on its volume
 */
bool volume_held_alone(uint32_t letter);

/**
 * @brief The lock's flag, asked by the current program, which forgets it
 *
 * @return false when the program holds no lock of the volume
 */
bool volume_ask_lock_flag(uint32_t letter, uint32_t *changed_out);

/**
 * @brief Whether the current program may map a file of the volume, waiting while a lock holds it
 */
bool volume_map_allowed(uint32_t letter);

/**
 * @brief A program ended: the locks it still holds go, from wherever the kernel is
 *
 * To be called once its files are closed. A volume whose sectors it wrote is
 * mounted again without waiting.
 *
 * @param program Its process ID
 */
void volume_drop_locks(uint32_t program);

/**
 * @brief Whether a drive has a volume, its server living or not
 */
bool volume_exists(uint32_t letter);

/**
 * @brief Whether a drive's server offered it as a CD-ROM drive (ADR-467)
 */
bool volume_is_cd_rom(uint32_t letter);

/**
 * @brief How many volumes exist, ready or not
 */
uint32_t volumes_live(void);

#ifdef __cplusplus
}
#endif

#endif /* _VOLUME_H_ */
