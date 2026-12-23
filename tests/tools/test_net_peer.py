# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""The tests' network peer (ADR-693): what it sends back, and how it reads QEMU's socket.

  test_net_peer.py TOOLS_DIR
"""

import os
import socket
import struct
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
    expect("a broadcast of a busy network looks for a machine there",
           net_peer.others_question() ==
           bytes.fromhex("ffffffffffff" "020000000014" "0806" "0001080006040001" "020000000014")
           + socket.inet_aton("10.9.0.20") + bytes(6) + socket.inet_aton("10.9.0.21") + bytes(18))
    expect("another protocol left alone",
           list(net_peer.answers(frame(1, ethertype=0x0800))) == [])
    expect("a frame too short to ask left alone",
           list(net_peer.answers(frame(1, b"")[:-1])) == [])


def udp(payload, to, port, sender="10.9.0.15", sender_port=4000):
    """A datagram from the card, as the guest sends one."""
    head = struct.pack(">BBHHHBBH", 0x45, 0, 28 + len(payload), 0, 0, 64, 17, 0)
    return (net_peer.HARDWARE + CARD + b"\x08\x00" + head + socket.inet_aton(sender)
            + socket.inet_aton(to) + struct.pack(">HHHH", sender_port, port, 8 + len(payload), 0)
            + payload)


def sums_right(sent):
    length = struct.unpack_from(">H", sent, 38)[0]
    pseudo = sent[26:34] + struct.pack(">HH", 17, length)
    return (net_peer.checksum(sent[14:34]) == 0
            and net_peer.checksum(pseudo + sent[34:34 + length]) == 0)


def check_network():
    """The small network: whose hardware address, the lease, and the names."""
    ask = bytes.fromhex("ffffffffffff" "525400950001" "0806" "0001080006040001" "525400950001"
                        "0a09000f" "000000000000")
    told = list(net_peer.answers(ask + socket.inet_aton("10.9.0.2") + b"\0" * 18))
    expect("the peer has both its addresses",
           told == [CARD + net_peer.HARDWARE + bytes.fromhex("0806" "0001080006040002")
                    + net_peer.HARDWARE + socket.inet_aton("10.9.0.2") + CARD
                    + socket.inet_aton("10.9.0.15") + b"\0" * 18])
    expect("and no other",
           list(net_peer.answers(ask + socket.inet_aton("10.9.0.15") + b"\0" * 18)) == [])

    message = bytearray(300)
    message[:8] = bytes.fromhex("01010600" "11223344")
    message[28:34] = CARD
    message[236:243] = bytes.fromhex("63825363" "350101")
    message[243] = 255
    offer, = net_peer.answers(udp(bytes(message), "255.255.255.255", 67, "0.0.0.0", 68))
    expect("a DISCOVER is offered the address", offer[42 + 240:42 + 243] == b"\x35\x01\x02"
           and offer[42 + 16:42 + 20] == socket.inet_aton("10.9.0.15"))
    expect("in the same conversation, for the same card",
           offer[46:50] == bytes.fromhex("11223344") and offer[70:76] == CARD)
    expect("with a domain and both checksums", b"\x0f\x0ctest.example" in offer and
           sums_right(offer))
    message[242] = 3
    lent, = net_peer.answers(udp(bytes(message), "255.255.255.255", 67, "0.0.0.0", 68))
    expect("and a REQUEST gets it", lent[42 + 240:42 + 243] == b"\x35\x01\x05")
    message[242] = 4
    expect("a DECLINE gets no answer",
           list(net_peer.answers(udp(bytes(message), "255.255.255.255", 67, "0.0.0.0", 68))) == [])

    def look_up(name, server="10.9.0.1", kind=1):
        query = (struct.pack(">6H", 0xBEEF, 0x0100, 1, 0, 0, 0) + net_peer.name_bytes(name)
                 + struct.pack(">HH", kind, 1))
        return list(net_peer.answers(udp(query, server, 53)))

    sent = look_up("www.test.example")
    expect("two forged answers come first", len(sent) == 3 and all(map(sums_right, sent)))
    expect("one with another number", sent[0][42:44] == b"\xBE\xEE"
           and sent[0][26:30] == socket.inet_aton("10.9.0.1"))
    expect("one from another address", sent[1][42:44] == b"\xBE\xEF"
           and sent[1][26:30] == socket.inet_aton("10.9.0.66"))
    expect("both with a wrong address", all(socket.inet_aton("192.0.2.66") in f for f in sent[:2]))
    expect("then the right one, to the port that asked",
           sent[2][34:38] == struct.pack(">HH", 53, 4000) and sent[2][42:44] == b"\xBE\xEF")
    expect("the name it stands for, and that one's addresses", sent[2][48:50] == b"\x00\x03"
           and sent[2].endswith(b"\x00\x04" + socket.inet_aton("192.0.2.8")))
    expect("a name that is none", look_up("nobody.test.example")[2][44:46] == b"\x81\x83")
    expect("one without an address", look_up("mail.test.example")[2][44:50]
           == b"\x81\x80\x00\x01\x00\x00")
    expect("one the first server is silent about", len(look_up("silent.test.example")) == 2)
    expect("and the second is not", len(look_up("silent.test.example", "10.9.0.2")) == 3)
    expect("one the first server fails at",
           look_up("broken.test.example")[2][44:46] == b"\x81\x82")
    expect("the name of an address",
           look_up("1.0.9.10.in-addr.arpa", kind=12)[2].endswith(b"\x06router\x04test\x07example\0"))
    expect("no server where there is none", look_up("www.test.example", "10.9.0.3") == [])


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

    # The others of a busy one, who say the same again and again, whole.
    peer = net_peer.Peer(path, busy=True)
    with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as qemu:
        qemu.settimeout(5)
        qemu.connect(path)
        with qemu.makefile("rb") as reader:
            expected = on_the_wire(net_peer.others_question())
            expect("a busy network is never quiet", reader.read(3 * len(expected)) == 3 * expected)
    expect("until QEMU ends", peer.close().startswith("NET: the peer took 0 frames and sent "))
    expect("which ends the others too", peer.over.is_set())
    os.unlink(path)

    peer = net_peer.Peer(path)
    expect("a QEMU that never came", peer.close() == "NET: the peer took 0 frames and sent 0")
    expect("does not hold the peer", not peer.thread.is_alive())


def main():
    check_answers()
    check_network()
    with tempfile.TemporaryDirectory(prefix="f95-net-") as folder:
        check_socket(folder)
    for failure in failures:
        print(f"FAIL {failure}")
    print("net_peer: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
