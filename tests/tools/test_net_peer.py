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
import net_tcp  # noqa: E402

CARD = bytes.fromhex("525400950001")
PEER = bytes.fromhex("020000000002")
SWAPPED = bytes.fromhex("525400950001" "020000000002")

failures = []


def expect(what, passed):
    if not passed:
        failures.append(what)


def answers(sent, network=None):
    return net_peer.answers(sent, network or net_peer.Network())


def frame(copies, body=b"body", ethertype=net_peer.ETHERTYPE):
    return net_peer.FRAME.pack(PEER, CARD, ethertype, copies, 0) + body


def on_the_wire(sent):
    return len(sent).to_bytes(4, "big") + sent


def check_answers():
    expect("one copy, its addresses swapped",
           list(answers(frame(1))) ==
           [SWAPPED + bytes.fromhex("88b5" "0001" "00000000") + b"body"])
    expect("each copy with its number",
           list(answers(frame(3))) ==
           [SWAPPED + bytes.fromhex("88b5" "0003") + number.to_bytes(4, "big") + b"body"
            for number in range(3)])
    expect("no copy asked for", list(answers(frame(0))) == [])
    expect("a broadcast of a busy network looks for a machine there",
           net_peer.others_question() ==
           bytes.fromhex("ffffffffffff" "020000000014" "0806" "0001080006040001" "020000000014")
           + socket.inet_aton("10.9.0.20") + bytes(6) + socket.inet_aton("10.9.0.21") + bytes(18))
    expect("another protocol left alone",
           list(answers(frame(1, ethertype=0x0800))) == [])
    expect("a frame too short to ask left alone",
           list(answers(frame(1, b"")[:-1])) == [])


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
    told = list(answers(ask + socket.inet_aton("10.9.0.2") + b"\0" * 18))
    expect("the peer has both its addresses",
           told == [CARD + net_peer.HARDWARE + bytes.fromhex("0806" "0001080006040002")
                    + net_peer.HARDWARE + socket.inet_aton("10.9.0.2") + CARD
                    + socket.inet_aton("10.9.0.15") + b"\0" * 18])
    expect("and no other",
           list(answers(ask + socket.inet_aton("10.9.0.15") + b"\0" * 18)) == [])

    message = bytearray(300)
    message[:8] = bytes.fromhex("01010600" "11223344")
    message[28:34] = CARD
    message[236:243] = bytes.fromhex("63825363" "350101")
    message[243] = 255
    offer, = answers(udp(bytes(message), "255.255.255.255", 67, "0.0.0.0", 68))
    expect("a DISCOVER is offered the address", offer[42 + 240:42 + 243] == b"\x35\x01\x02"
           and offer[42 + 16:42 + 20] == socket.inet_aton("10.9.0.15"))
    expect("in the same conversation, for the same card",
           offer[46:50] == bytes.fromhex("11223344") and offer[70:76] == CARD)
    expect("with a domain and both checksums", b"\x0f\x0ctest.example" in offer and
           sums_right(offer))
    message[242] = 3
    lent, = answers(udp(bytes(message), "255.255.255.255", 67, "0.0.0.0", 68))
    expect("and a REQUEST gets it", lent[42 + 240:42 + 243] == b"\x35\x01\x05")
    message[242] = 4
    expect("a DECLINE gets no answer",
           list(answers(udp(bytes(message), "255.255.255.255", 67, "0.0.0.0", 68))) == [])

    def look_up(name, server="10.9.0.1", kind=1, network=None):
        query = (struct.pack(">6H", 0xBEEF, 0x0100, 1, 0, 0, 0) + net_peer.name_bytes(name)
                 + struct.pack(">HH", kind, 1))
        return list(answers(udp(query, server, 53), network))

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
    expect("none, says a server that has the names of that place itself",
           look_up("gone.test.example")[2][44:46] == b"\x85\x83")
    expect("one without an address", look_up("mail.test.example")[2][44:50]
           == b"\x81\x80\x00\x01\x00\x00")
    expect("one the first server is silent about", len(look_up("silent.test.example")) == 2)
    expect("and the second is not", len(look_up("silent.test.example", "10.9.0.2")) == 3)
    expect("one the first server fails at",
           look_up("broken.test.example")[2][44:46] == b"\x81\x82")
    expect("the name of an address", look_up("1.0.9.10.in-addr.arpa", kind=12)[2]
           .endswith(b"\x06router\x04test\x07example\0"))
    expect("no server where there is none", look_up("www.test.example", "10.9.0.3") == [])
    expect("one that neither server answers",
           [len(look_up("mute.test.example", server)) for server in ("10.9.0.1", "10.9.0.2")]
           == [2, 2])
    network = net_peer.Network()
    expect("one that waits, from either server",
           [len(look_up("held.test.example", server, network=network))
            for server in ("10.9.0.1", "10.9.0.2")] == [2, 2])
    expect("both once the guest says so, before that name's own",
           [heard[-4:] for heard in look_up("go.test.example", network=network)[2:]]
           == [socket.inet_aton(where) for where in ("192.0.2.11", "192.0.2.11", "192.0.2.12")])
    expect("and none again", len(look_up("go.test.example", network=network)) == 3)

    message[242] = 1
    message[10] = 0x80
    offer, = answers(udp(bytes(message), "255.255.255.255", 67, "0.0.0.0", 68))
    expect("a broadcast for a guest that asks for one", offer[:6] == b"\xff" * 6
           and offer[30:34] == b"\xff" * 4 and sums_right(offer))
    query = (struct.pack(">6H", 7, 0x0100, 1, 0, 0, 0) + net_peer.name_bytes("www.test.example")
             + struct.pack(">HH", 1, 1))
    expect("no forger on an honest network",
           len(list(answers(udp(query, "10.9.0.1", 53), net_peer.Network(honest=True)))) == 1)


def ip(protocol, payload, to, steps=64):
    head = struct.pack(">BBHHHBBH", 0x45, 0, 20 + len(payload), 0, 0, steps, protocol, 0)
    return (net_peer.HARDWARE + CARD + b"\x08\x00" + head + socket.inet_aton("10.9.0.15")
            + socket.inet_aton(to) + payload)


def check_control():
    """What comes back by ICMP, and a datagram's echo."""
    ping = bytes.fromhex("0800" "0000" "00010002") + b"abcdef"
    for to in ("10.9.0.1", "10.9.0.2", "192.0.2.7"):
        back, = answers(ip(1, ping, to))
        expect("a ping is answered by " + to, back[26:30] == socket.inet_aton(to)
               and back[34:36] == b"\0\0" and back[38:48] == ping[4:]
               and net_peer.checksum(back[34:48]) == 0 and net_peer.checksum(back[14:34]) == 0)
    expect("by nobody else", list(answers(ip(1, ping, "192.0.2.9"))) == []
           and list(answers(ip(1, ping, "10.9.0.99"))) == [])
    sent = ip(1, ping, "192.0.2.7", steps=1)
    back, = answers(sent)
    expect("one step is too few to get beyond the router",
           back[26:30] == socket.inet_aton("10.9.0.1") and back[34:36] == b"\x0b\0"
           and back[42:70] == sent[14:42])
    sent = udp(b"datagram", "10.9.0.1", 9)
    back, = answers(sent)
    expect("a port nobody has", back[34:36] == b"\x03\x03" and back[42:70] == sent[14:42])
    back, = answers(udp(b"datagram", "192.0.2.66", 9))
    expect("a place there is no way to", back[26:30] == socket.inet_aton("10.9.0.1")
           and back[34:36] == b"\x03\x01")
    back, = answers(udp(b"datagram", "10.9.0.2", 7))
    expect("a datagram that comes back", sums_right(back) and back[42:50] == b"datagram"
           and back[34:38] == struct.pack(">HH", 7, 4000))
    expect("a broadcast is nobody's", list(answers(udp(b"x", "10.9.0.255", 137))) == [])
    wish = socket.inet_aton("239.129.2.3") + struct.pack(">H", 4001) + b"to all of you"
    sent, = answers(udp(wish, "10.9.0.1", 8))
    expect("a datagram to a group, when the guest asks for it",
           sent[:14] == bytes.fromhex("01005e010203" "020000000002" "0800") and sums_right(sent)
           and sent[26:34] == socket.inet_aton("10.9.0.1") + socket.inet_aton("239.129.2.3")
           and sent[34:38] == struct.pack(">HH", 8, 4001)
           and sent[42:42 + 13] == b"to all of you")
    refused, = answers(udp(wish, "10.9.0.2", 8))
    expect("from the router alone", refused[34:36] == b"\x03\x03")
    expect("and one of the guest's own to a group is nobody's",
           list(answers(udp(b"x", "239.129.2.3", 4001))) == [])


class Caller:
    """The guest's side of a conversation, which has some room and says so."""

    def __init__(self, to, port, window=4000):
        self.network, self.to, self.port, self.window = net_peer.Network(), to, port, window
        self.sequence, self.next_in, self.got, self.flags = 100, 0, b"", []

    def say(self, flags, data=b"", sequence=None):
        """Send a segment and take in what comes back, acknowledging it, until nothing does."""
        waiting = [(flags, data, self.sequence if sequence is None else sequence)]
        while waiting:
            flags, data, sequence = waiting.pop(0)
            head = struct.pack(">HHIIBBHHH", 5000, self.port, sequence, self.next_in, 5 << 4,
                               flags, self.window, 0, 0)
            for sent in answers(ip(6, head + data, self.to), self.network):
                self.take(sent, waiting)

    def take(self, sent, waiting):
        size = struct.unpack_from(">H", sent, 16)[0] - 20
        pseudo = sent[26:34] + struct.pack(">HH", 6, size)
        expect("a segment's checksum", net_peer.checksum(pseudo + sent[34:34 + size]) == 0)
        sequence, acknowledged, offset, flags = struct.unpack_from(">IIBB", sent, 38)
        data = sent[34 + (offset >> 4) * 4:34 + size]
        self.flags.append(flags)
        if flags & net_tcp.RST:
            return
        if flags & net_tcp.SYN:
            self.next_in = (sequence + 1) & 0xFFFFFFFF
        else:
            expect("each byte in its place", sequence == self.next_in)
            self.next_in = (sequence + len(data) + (flags & net_tcp.FIN)) & 0xFFFFFFFF
        self.got += data
        self.sequence = acknowledged
        expect("no more at once than there is room for", len(data) <= min(self.window, 1460))
        if data or flags & (net_tcp.SYN | net_tcp.FIN):
            waiting.append((net_tcp.ACK, b"", self.sequence))


def check_conversations():
    talk = Caller("10.9.0.1", 7)
    talk.say(net_tcp.SYN)
    talk.say(net_tcp.ACK, b"there and back")
    talk.say(net_tcp.ACK, b" again")
    expect("an echo", talk.got == b"there and back again")
    talk.say(net_tcp.ACK, b" again", talk.sequence - 6)
    expect("what came twice counts once", talk.got == b"there and back again")
    talk.say(net_tcp.FIN | net_tcp.ACK)
    expect("which ends when the guest does", talk.flags[-1] == net_tcp.FIN | net_tcp.ACK)

    for path, size in ((b"/", len(net_tcp.PAGE)), (b"/large", net_tcp.LARGE)):
        talk = Caller("192.0.2.7", 80)
        talk.say(net_tcp.SYN)
        talk.say(net_tcp.ACK, b"GET " + path + b" HTTP/1.0\r\n")
        expect("not before the whole request", talk.got == b"")
        talk.say(net_tcp.ACK, b"\r\n")
        head, body = talk.got.split(b"\r\n\r\n", 1)
        expect("a page", head.startswith(b"HTTP/1.0 200 OK") and len(body) == size)
        expect("and its end", talk.flags[-1] & net_tcp.FIN)

    talk = Caller("10.9.0.1", 81)
    talk.say(net_tcp.SYN)
    talk.say(net_tcp.ACK, b"x")
    expect("one that is cut", talk.flags[-1] & net_tcp.RST)
    talk = Caller("10.9.0.1", 9)
    talk.say(net_tcp.SYN)
    expect("a port nobody listens at", talk.flags == [net_tcp.RST | net_tcp.ACK])
    talk.say(net_tcp.ACK, b"x")
    expect("nor talks to", talk.flags[1:] == [net_tcp.RST])
    talk = Caller("10.9.0.1", 84)
    talk.say(net_tcp.SYN)
    expect("one that says nothing", talk.flags == [])


def check_socket(folder):
    """QEMU's end of the socket, played here."""
    path = os.path.join(folder, "net.sock")
    peer = net_peer.Peer(path)
    with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as qemu:
        qemu.settimeout(5)
        qemu.connect(path)
        qemu.sendall(on_the_wire(frame(1, ethertype=0x0800)) + on_the_wire(frame(2)))
        expected = b"".join(map(on_the_wire, answers(frame(2))))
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

    # A test that starts its machine again: each QEMU is answered in its turn.
    peer = net_peer.Peer(path)
    for start in ("the first start", "the second"):
        with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as qemu:
            qemu.settimeout(5)
            qemu.connect(path)
            qemu.sendall(on_the_wire(frame(2)))
            expected = b"".join(map(on_the_wire, answers(frame(2))))
            with qemu.makefile("rb") as reader:
                expect(start + " is answered", reader.read(len(expected)) == expected)
    expect("and both are counted", peer.close().startswith("NET: the peer took 2 frames"))
    os.unlink(path)

    peer = net_peer.Peer(path)
    expect("a QEMU that never came", peer.close() == "NET: the peer took 0 frames and sent 0")
    expect("does not hold the peer", not peer.thread.is_alive())


def main():
    check_answers()
    check_network()
    check_control()
    check_conversations()
    with tempfile.TemporaryDirectory(prefix="f95-net-") as folder:
        check_socket(folder)
    for failure in failures:
        print(f"FAIL {failure}")
    print("net_peer: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
