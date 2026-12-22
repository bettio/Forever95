# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""The other end of a test's network cable (ADR-693).

QEMU's stream back end carries Ethernet frames over a local socket, each
after its length in four bytes, the highest first. The peer listens there
before QEMU starts, and answers the frames of one EtherType, which IEEE 802
leaves to local experiments. Such a frame says how many times it wants to
come back, in the two bytes after its header; each copy has its two
addresses swapped and its own number, from 0, in the four bytes after those.
Every other frame is counted and left alone.

  net_peer.py SOCKET         a peer for a run started by hand from a test's
                             .qemu file, its socket's path put right there
"""

import socket
import struct
import sys
import threading

ETHERTYPE = 0x88B5
LENGTH = struct.Struct(">I")
ADDRESS_SIZE = 6
# Its two addresses, its EtherType, the copies it wants and a copy's number.
FRAME = struct.Struct(">6s6sHHI")


def answers(frame):
    """The frames the peer sends back for @p frame, in order."""
    if len(frame) < FRAME.size:
        return
    to, sender, ethertype, copies, _ = FRAME.unpack_from(frame)
    if ethertype != ETHERTYPE:
        return
    for number in range(copies):
        yield FRAME.pack(sender, to, ethertype, copies, number) + frame[FRAME.size:]


def read_frame(reader):
    """The next frame from QEMU, or None once it has closed its end."""
    length = reader.read(LENGTH.size)
    if len(length) < LENGTH.size:
        return None
    frame = reader.read(LENGTH.unpack(length)[0])
    return frame if len(frame) == LENGTH.unpack(length)[0] else None


class Peer:
    """Answers one QEMU's frames, on a thread of its own, until QEMU ends."""

    def __init__(self, path):
        self.taken = 0
        self.sent = 0
        self.listener = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.listener.bind(path)
        self.listener.listen(1)
        self.thread = threading.Thread(target=self.serve, daemon=True)
        self.thread.start()

    def serve(self):
        try:
            connection, _ = self.listener.accept()
            with connection, connection.makefile("rb") as reader:
                while (frame := read_frame(reader)) is not None:
                    self.taken += 1
                    for answer in answers(frame):
                        connection.sendall(LENGTH.pack(len(answer)) + answer)
                        self.sent += 1
        except OSError:
            # QEMU ended with a frame under way, or never came.
            pass

    def close(self):
        """Wait for the last frames, and say how many there were."""
        # What wakes a thread still waiting for a QEMU that never came.
        self.listener.shutdown(socket.SHUT_RDWR)
        self.thread.join(timeout=5)
        self.listener.close()
        return f"NET: the peer took {self.taken} frames and sent {self.sent}"


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__.strip())
    peer = Peer(sys.argv[1])
    try:
        peer.thread.join()
    except KeyboardInterrupt:
        pass
    print(peer.close())


if __name__ == "__main__":
    main()
