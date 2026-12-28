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

It is a small network as well (ADR-701), 10.9.0.0/24: it lends the address
10.9.0.15, with a router, two name servers and a domain, and answers for the
names in NAMES. Before each answer about a name come two forged ones, as
somebody who can only guess would send them. The answers about HELD wait until
the guest asks for LET_GO, so that it says itself when they come.

Its router and its second name server, and the two of WEB beyond the router,
can be talked to (ADR-705): they answer a ping, have net_tcp.py's services, and
refuse a call to any other port and a datagram to any but 7, which they send
back. To UNREACHABLE the router says that there is no way, and that a datagram
has come too far when it has no more steps to go. At its port 8 the router takes
a datagram that names a group, a port and some bytes, and sends those bytes there
itself, so that a guest can hear a group's datagram from another machine. From
its port 86 come a datagram, and after a rest six at once, for one of any kind.
LATE answers a ping alone, and takes its time.
Every other frame is counted and left alone, so nobody else is there.

A busy one has other machines on it too, which look for each other all the
time: a broadcast every tenth of a second, from the moment QEMU comes.

  net_peer.py SOCKET [busy] [honest]
                             a peer for a run started by hand from a test's
                             .qemu file, its socket's path put right there; an
                             honest one has no forger on its network
"""

import socket
import struct
import sys
import threading
import time

import net_tcp

ETHERTYPE = 0x88B5
LENGTH = struct.Struct(">I")
ADDRESS_SIZE = 6
# Its two addresses, its EtherType, the copies it wants and a copy's number.
FRAME = struct.Struct(">6s6sHHI")

# The least a frame has on a wire, but for its CRC; a card takes a shorter one for garbage.
FRAME_MIN = 60
ETHERTYPE_IP = 0x0800
ETHERTYPE_ARP = 0x0806
BROADCAST = b"\xff" * ADDRESS_SIZE
# How long the others of a busy network are quiet at a time, and who they are.
QUIET_SECONDS = 0.1
OTHER_HARDWARE = bytes.fromhex("020000000014")
OTHER, SOUGHT = "10.9.0.20", "10.9.0.21"
# One that is far away, or slow: a tenth of a second passes before it answers.
LATE, LATE_SECONDS = "10.9.0.3", 0.1
HARDWARE = bytes.fromhex("020000000002")
ROUTER = "10.9.0.1"
SECOND_SERVER = "10.9.0.2"
CLIENT = "10.9.0.15"
FORGER = "10.9.0.66"
DOMAIN = "test.example"
LEASE_SECONDS = 3600
DHCP_SERVER_PORT, DHCP_CLIENT_PORT, NAMES_PORT = 67, 68, 53
ECHO_PORT, GROUP_PORT, BURST_PORT = 7, 8, 86
# What comes from the last: one, and after a rest these many at once.
BURST, REST_SECONDS = 6, 0.4
# Who can be talked to, and who the router says cannot be reached.
WEB = {"192.0.2.7", "192.0.2.8"}
UNREACHABLE = "192.0.2.66"
PROTOCOL_ICMP, PROTOCOL_TCP, PROTOCOL_UDP = 1, 6, 17
PING_REPLY, NO_WAY, PING, TOO_FAR = 0, 3, 8, 11
NO_HOST, NO_PORT = 1, 3
DHCP_MAGIC = bytes.fromhex("63825363")
DISCOVER, OFFER, REQUEST, ACK = 1, 2, 3, 5

# What each name has: records of a type and what it holds. One not here does not exist.
TYPE_A, TYPE_CNAME, TYPE_PTR = 1, 5, 12
NAMES = {
    "www.test.example": [(TYPE_CNAME, "host.test.example")],
    "host.test.example": [(TYPE_A, "192.0.2.7"), (TYPE_A, "192.0.2.8")],
    "printer.test.example": [(TYPE_A, "10.9.0.30")],
    "mail.test.example": [],
    "silent.test.example": [(TYPE_A, "192.0.2.9")],
    "broken.test.example": [(TYPE_A, "192.0.2.10")],
    "held.test.example": [(TYPE_A, "192.0.2.11")],
    "go.test.example": [(TYPE_A, "192.0.2.12")],
    "1.0.9.10.in-addr.arpa": [(TYPE_PTR, "router.test.example")],
}
# What the first server does not answer, or neither, and what it says that it cannot.
FIRST_SILENT = {"silent.test.example"}
MUTE = {"mute.test.example"}
FIRST_FAILS = {"broken.test.example"}
HELD, LET_GO = "held.test.example", "go.test.example"
# There is nothing under it, says a server that has the names of that place itself.
GONE = "gone."
FORGED = "192.0.2.66"
NO_SUCH_NAME, SERVER_FAILED = 3, 2
AUTHORITATIVE = 0x0400


def address(text):
    return socket.inet_aton(text)


def checksum(data):
    data += b"\0" * (len(data) % 2)
    total = sum(struct.unpack(f">{len(data) // 2}H", data))
    while total >> 16:
        total = (total & 0xFFFF) + (total >> 16)
    return ~total & 0xFFFF


def packet(to_hardware, sender, to, protocol, payload):
    """An IPv4 one as a whole frame from the peer."""
    head = struct.pack(">BBHHHBB", 0x45, 0, 20 + len(payload), 0, 0, 64, protocol)
    ends = address(sender) + address(to)
    ip = head + struct.pack(">H", checksum(head + b"\0\0" + ends)) + ends
    frame = to_hardware + HARDWARE + struct.pack(">H", ETHERTYPE_IP) + ip + payload
    return frame.ljust(FRAME_MIN, b"\0")


def datagram(to_hardware, sender, sender_port, to, to_port, payload):
    """A UDP datagram as a whole frame from the peer."""
    length = 8 + len(payload)
    pseudo = address(sender) + address(to) + struct.pack(">HH", PROTOCOL_UDP, length)
    ports = struct.pack(">HHH", sender_port, to_port, length)
    udp = ports + struct.pack(">H", checksum(pseudo + ports + b"\0\0" + payload) or 0xFFFF)
    return packet(to_hardware, sender, to, PROTOCOL_UDP, udp + payload)


def group_datagram(wish):
    """The router's own to the group and the port that the guest's datagram begins with."""
    group, port = wish[:4], int.from_bytes(wish[4:6], "big")
    # A group has no machine to ask: its hardware address holds the low 23 bits of its own.
    to_hardware = bytes.fromhex("01005e") + bytes([group[1] & 0x7F]) + group[2:]
    return datagram(to_hardware, ROUTER, GROUP_PORT, socket.inet_ntoa(group), port, wish[6:])


def segment(to_hardware, sender, sender_port, to, to_port, what):
    """A TCP segment of net_tcp.py's as a whole frame from the peer."""
    flags, sequence, acknowledged, options, data, urgent = what
    size = 20 + len(options)
    head = struct.pack(">HHIIBBH", sender_port, to_port, sequence, acknowledged, size // 4 << 4,
                       flags, net_tcp.WINDOW)
    pseudo = address(sender) + address(to) + struct.pack(">HH", PROTOCOL_TCP, size + len(data))
    told = checksum(pseudo + head + struct.pack(">HH", 0, urgent) + options + data)
    return packet(to_hardware, sender, to, PROTOCOL_TCP,
                  head + struct.pack(">HH", told, urgent) + options + data)


def control(to_hardware, sender, to, kind, code, rest):
    """An ICMP message as a whole frame from the peer."""
    head = struct.pack(">BB", kind, code)
    return packet(to_hardware, sender, to, PROTOCOL_ICMP,
                  head + struct.pack(">H", checksum(head + b"\0\0" + rest)) + rest)


def arp_answers(frame):
    """The peer's own three addresses have its hardware one."""
    operation, sender, sender_address, _, target = struct.unpack_from(">H6s4s6s4s", frame, 20)
    if operation == 1 and target in (address(ROUTER), address(SECOND_SERVER), address(LATE)):
        answer = (sender + HARDWARE
                  + struct.pack(">HHHBBH", ETHERTYPE_ARP, 1, ETHERTYPE_IP, 6, 4, 2)
                  + HARDWARE + target + sender + sender_address)
        yield answer.ljust(FRAME_MIN, b"\0")


def dhcp_answers(sender, message):
    options, at = {}, 240
    while at < len(message) and message[at] != 255:
        if message[at] == 0:
            at += 1
            continue
        options[message[at]] = message[at + 2:at + 2 + message[at + 1]]
        at += 2 + message[at + 1]
    kind = {DISCOVER: OFFER, REQUEST: ACK}.get(options.get(53, b"\0")[0])
    if kind is None:
        return
    given = [(53, bytes([kind])), (54, address(ROUTER)), (1, address("255.255.255.0")),
             (3, address(ROUTER)), (6, address(ROUTER) + address(SECOND_SERVER)),
             (15, DOMAIN.encode()), (51, struct.pack(">I", LEASE_SECONDS))]
    answer = (b"\x02\x01\x06\x00" + message[4:8] + b"\0" * 8 + address(CLIENT) + b"\0" * 8
              + message[28:44] + b"\0" * 192 + DHCP_MAGIC
              + b"".join(bytes([code, len(value)]) + value for code, value in given) + b"\xFF")
    if message[10] & 0x80:
        # It asks for a broadcast: it takes nothing at an address it has not got yet.
        yield datagram(BROADCAST, ROUTER, DHCP_SERVER_PORT, "255.255.255.255", DHCP_CLIENT_PORT,
                       answer)
    else:
        yield datagram(sender, ROUTER, DHCP_SERVER_PORT, CLIENT, DHCP_CLIENT_PORT, answer)


def name_bytes(name):
    return b"".join(bytes([len(part)]) + part.encode() for part in name.split(".")) + b"\0"


def record(name, kind, value):
    held = address(value) if kind == TYPE_A else name_bytes(value)
    return name_bytes(name) + struct.pack(">HHIH", kind, 1, 300, len(held)) + held


def names_answers(sender, sender_address, sender_port, server, query, held, honest=False):
    """What the name server at @p server says to a question, after what a forger does.

    @p held has the answers that wait, whoever they are for.
    """
    number = struct.unpack_from(">H", query)[0]
    parts, at = [], 12
    while query[at]:
        parts.append(query[at + 1:at + 1 + query[at]].decode("ascii", errors="replace"))
        at += 1 + query[at]
    question, wanted = query[12:at + 5], struct.unpack_from(">H", query, at + 1)[0]
    name = ".".join(parts)

    def message(marked, code, records, itself=0):
        return (struct.pack(">6H", marked, 0x8180 | itself | code, 1, len(records), 0, 0) + question
                + b"".join(records))

    def frame(come_from, payload):
        return datagram(sender, come_from, NAMES_PORT, socket.inet_ntoa(sender_address),
                        sender_port, payload)

    if not honest:
        forged = [record(name, TYPE_A, FORGED)]
        yield frame(server, message(number ^ 1, 0, forged))
        yield frame(FORGER, message(number, 0, forged))
    if name in MUTE or (server == ROUTER and name in FIRST_SILENT):
        return
    if server == ROUTER and name in FIRST_FAILS:
        yield frame(server, message(number, SERVER_FAILED, []))
        return
    if name not in NAMES:
        itself = AUTHORITATIVE if name.startswith(GONE) else 0
        yield frame(server, message(number, NO_SUCH_NAME, [], itself))
        return
    records, at = [], name
    while any(kind == TYPE_CNAME for kind, _ in NAMES[at]):
        records.append(record(at, *NAMES[at][0]))
        at = NAMES[at][0][1]
    records += [record(at, kind, value) for kind, value in NAMES[at] if kind == wanted]
    if name == HELD:
        held.append(frame(server, message(number, 0, records)))
        return
    if name == LET_GO:
        yield from held
        held.clear()
    yield frame(server, message(number, 0, records))


class Network:
    """The machines of the small network, and what they say to a frame with an IPv4 packet."""

    def __init__(self, honest=False):
        self.honest = honest
        self.held = []
        self.conversations = net_tcp.Conversations()

    def answers(self, frame):
        if len(frame) < 34 or frame[14] != 0x45:
            return
        sender, guest, server = frame[6:12], frame[26:30], socket.inet_ntoa(frame[30:34])
        size, = struct.unpack_from(">H", frame, 16)
        steps, protocol, payload = frame[22], frame[23], frame[34:14 + size]
        back = socket.inet_ntoa(guest)
        # What an ICMP message says of a packet: its head, and as much again.
        told = b"\0" * 4 + frame[14:42]
        if protocol == PROTOCOL_UDP and len(payload) >= 8:
            guest_port, port = struct.unpack_from(">HH", payload)
            if port == DHCP_SERVER_PORT:
                yield from dhcp_answers(sender, payload[8:])
                return
            if port == NAMES_PORT and server in (ROUTER, SECOND_SERVER):
                yield from names_answers(sender, guest, guest_port, server, payload[8:],
                                         self.held, self.honest)
                return
        if server == UNREACHABLE:
            yield control(sender, ROUTER, back, NO_WAY, NO_HOST, told)
        elif server == LATE:
            if protocol == PROTOCOL_ICMP and payload[0] == PING:
                time.sleep(LATE_SECONDS)
                yield control(sender, server, back, PING_REPLY, 0, payload[4:])
        elif server not in WEB and server not in (ROUTER, SECOND_SERVER):
            return
        elif server in WEB and steps <= 1:
            yield control(sender, ROUTER, back, TOO_FAR, 0, told)
        elif protocol == PROTOCOL_ICMP and payload[0] == PING:
            yield control(sender, server, back, PING_REPLY, 0, payload[4:])
        elif protocol == PROTOCOL_UDP and port == ECHO_PORT:
            yield datagram(sender, server, port, back, guest_port, payload[8:])
        elif protocol == PROTOCOL_UDP and (server, port) == (ROUTER, GROUP_PORT):
            yield group_datagram(payload[8:])
        elif protocol == PROTOCOL_UDP and (server, port) == (ROUTER, BURST_PORT):
            yield datagram(sender, server, port, back, guest_port, b"\0")
            time.sleep(REST_SECONDS)
            for number in range(1, BURST + 1):
                yield datagram(sender, server, port, back, guest_port, bytes([number]) * 1000)
        elif protocol == PROTOCOL_UDP:
            yield control(sender, server, back, NO_WAY, NO_PORT, told)
        elif protocol == PROTOCOL_TCP and len(payload) >= 20:
            guest_port, port = struct.unpack_from(">HH", payload)
            talks = self.conversations.answers((back, guest_port, server, port), payload)
            for (back, guest_port, server, port), what in talks:
                yield segment(sender, server, port, back, guest_port, what)


def others_question():
    """What one of a busy network's machines asks everybody: who has another's address."""
    head = BROADCAST + OTHER_HARDWARE + ETHERTYPE_ARP.to_bytes(2, "big")
    question = struct.pack(">HHBBH", 1, ETHERTYPE_IP, ADDRESS_SIZE, 4, 1)
    question += OTHER_HARDWARE + address(OTHER) + bytes(ADDRESS_SIZE) + address(SOUGHT)
    return (head + question).ljust(FRAME_MIN, b"\0")


def answers(frame, network):
    """The frames the peer sends back for @p frame, in order."""
    if len(frame) < FRAME.size:
        return
    to, sender, ethertype, copies, _ = FRAME.unpack_from(frame)
    if ethertype == ETHERTYPE:
        for number in range(copies):
            yield FRAME.pack(sender, to, ethertype, copies, number) + frame[FRAME.size:]
    elif ethertype == ETHERTYPE_ARP and len(frame) >= 42:
        yield from arp_answers(frame)
    elif ethertype == ETHERTYPE_IP:
        yield from network.answers(frame)


def read_frame(reader):
    """The next frame from QEMU, or None once it has closed its end."""
    length = reader.read(LENGTH.size)
    if len(length) < LENGTH.size:
        return None
    frame = reader.read(LENGTH.unpack(length)[0])
    return frame if len(frame) == LENGTH.unpack(length)[0] else None


class Peer:
    """Answers QEMU's frames, on a thread of its own: one QEMU's until it ends, then the next's."""

    def __init__(self, path, busy=False, honest=False):
        self.network = Network(honest)
        self.taken = 0
        self.sent = 0
        self.busy = busy
        self.sending = threading.Lock()
        self.over = threading.Event()
        self.listener = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.listener.bind(path)
        self.listener.listen(1)
        self.thread = threading.Thread(target=self.serve, daemon=True)
        self.thread.start()

    def send(self, connection, frame):
        with self.sending:
            connection.sendall(LENGTH.pack(len(frame)) + frame)
            self.sent += 1

    def others_talk(self, connection, over):
        try:
            while not over.wait(QUIET_SECONDS):
                self.send(connection, others_question())
        except OSError:
            # QEMU ended.
            pass

    def serve(self):
        try:
            while True:
                connection, _ = self.listener.accept()
                self.serve_one(connection)
        except OSError:
            # Closed: no other QEMU comes, or none ever did.
            self.over.set()

    def serve_one(self, connection):
        over = threading.Event()
        try:
            with connection, connection.makefile("rb") as reader:
                if self.busy:
                    threading.Thread(target=self.others_talk, args=(connection, over),
                                     daemon=True).start()
                while (frame := read_frame(reader)) is not None:
                    self.taken += 1
                    for answer in answers(frame, self.network):
                        self.send(connection, answer)
        except OSError:
            # QEMU ended with a frame under way.
            pass
        finally:
            over.set()

    def close(self):
        """Wait for the last frames, and say how many there were."""
        # What wakes a thread still waiting for a QEMU that never came.
        self.listener.shutdown(socket.SHUT_RDWR)
        self.thread.join(timeout=5)
        self.listener.close()
        return f"NET: the peer took {self.taken} frames and sent {self.sent}"


def main():
    if len(sys.argv) < 2 or not set(sys.argv[2:]) <= {"busy", "honest"}:
        sys.exit(__doc__.strip())
    peer = Peer(sys.argv[1], busy="busy" in sys.argv, honest="honest" in sys.argv)
    try:
        peer.thread.join()
    except KeyboardInterrupt:
        pass
    print(peer.close())


if __name__ == "__main__":
    main()
