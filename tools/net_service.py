# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""What a test's guest talks TCP to on QEMU's own network (ADR-699).

QEMU starts this once for each connection the guest makes to 10.0.2.100, port
7, the connection its input and output, so nothing listens on the host. The
guest says in a line what it wants:

  send COUNT SEED   COUNT bytes, then the end
  take COUNT SEED   the guest sends COUNT bytes, and is told in a line "right", or "wrong"
                    with the place of the first that is not
  both COUNT SEED   the first and then the second at the same time; the answer comes last

Each byte is worked out from its place and the seed (byte_at), so one lost,
doubled or out of its place shows.
"""

import sys
import threading

PIECE = 65536
# Every byte's rule comes round after this many places.
PERIOD = 253 * 256


def byte_at(place, seed):
    return (place * 13 + place // 253 + seed) & 0xFF


def pattern(count, seed):
    """COUNT bytes from the first place on."""
    period = bytes(byte_at(place, seed) for place in range(min(count, PERIOD)))
    return (period * (count // PERIOD + 1))[:count]


def take(reader, count, seed):
    """What the guest is told of the COUNT bytes it sends."""
    expected = pattern(count, seed)
    place = 0
    while place < count:
        data = reader.read1(min(PIECE, count - place))
        if not data:
            return f"wrong: the end after {place}"
        if data != expected[place:place + len(data)]:
            wrong = next(i for i, byte in enumerate(data) if byte != expected[place + i])
            return f"wrong at {place + wrong}"
        place += len(data)
    return "right"


def serve(reader, writer):
    words = reader.readline(64).decode("ascii", errors="replace").split()
    if len(words) != 3 or words[0] not in ("send", "take", "both") or \
            not all(word.isdigit() for word in words[1:]):
        writer.write(b"no such request\n")
        return
    count, seed = int(words[1]), int(words[2])
    answer = []
    taking = None
    if words[0] != "send":
        taking = threading.Thread(target=lambda: answer.append(take(reader, count, seed)))
        taking.start()
    if words[0] != "take":
        writer.write(pattern(count, seed))
        writer.flush()
    if taking:
        taking.join()
        writer.write(answer[0].encode() + b"\n")


if __name__ == "__main__":
    try:
        serve(sys.stdin.buffer, sys.stdout.buffer)
        sys.stdout.buffer.flush()
    except BrokenPipeError:
        # The guest has cut the connection, as it may.
        sys.stderr.close()
