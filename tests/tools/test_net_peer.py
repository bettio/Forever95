# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""The tests' network peer (ADR-693): what it sends back, and how it reads QEMU's socket.

  test_net_peer.py TOOLS_DIR
"""

import os
import socket
import sys
import tempfile

sys.dont_write_bytecode = True
sys.path.insert(0, sys.argv[1])

import net_peer  # noqa: E402

CARD = bytes.fromhex("525400950001")
PEER = bytes.fromhex("020000000002")
SWAPPED = bytes.fromhex("525400950001" "020000000002")

failures = []


def expect(what, passed):
    if not passed:
        failures.append(what)


def frame(copies, body=b"body", ethertype=net_peer.ETHERTYPE):
    return net_peer.FRAME.pack(PEER, CARD, ethertype, copies, 0) + body


def on_the_wire(sent):
    return len(sent).to_bytes(4, "big") + sent


def check_answers():
    expect("one copy, its addresses swapped",
           list(net_peer.answers(frame(1))) ==
           [SWAPPED + bytes.fromhex("88b5" "0001" "00000000") + b"body"])
    expect("each copy with its number",
           list(net_peer.answers(frame(3))) ==
           [SWAPPED + bytes.fromhex("88b5" "0003") + number.to_bytes(4, "big") + b"body"
            for number in range(3)])
    expect("no copy asked for", list(net_peer.answers(frame(0))) == [])
    expect("another protocol left alone",
           list(net_peer.answers(frame(1, ethertype=0x0800))) == [])
    expect("a frame too short to ask left alone",
           list(net_peer.answers(frame(1, b"")[:-1])) == [])


def check_socket(folder):
    """QEMU's end of the socket, played here."""
    path = os.path.join(folder, "net.sock")
    peer = net_peer.Peer(path)
    with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as qemu:
        qemu.settimeout(5)
        qemu.connect(path)
        qemu.sendall(on_the_wire(frame(1, ethertype=0x0800)) + on_the_wire(frame(2)))
        expected = b"".join(map(on_the_wire, net_peer.answers(frame(2))))
        with qemu.makefile("rb") as reader:
            expect("the answers, each after its length", reader.read(len(expected)) == expected)
        # A frame cut short by the end of QEMU is none.
        qemu.sendall(on_the_wire(frame(1))[:-1])
    expect("every whole frame counted",
           peer.close() == "NET: the peer took 2 frames and sent 2")
    os.unlink(path)

    peer = net_peer.Peer(path)
    expect("a QEMU that never came", peer.close() == "NET: the peer took 0 frames and sent 0")
    expect("does not hold the peer", not peer.thread.is_alive())


def main():
    check_answers()
    with tempfile.TemporaryDirectory(prefix="f95-net-") as folder:
        check_socket(folder)
    for failure in failures:
        print(f"FAIL {failure}")
    print("net_peer: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
