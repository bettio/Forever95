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
somebody who can only guess would send them. Every other frame is counted and
left alone.

A busy one has other machines on it too, which look for each other all the
time: a broadcast every tenth of a second, from the moment QEMU comes.

  net_peer.py SOCKET [busy]  a peer for a run started by hand from a test's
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

# The least a frame has on a wire, but for its CRC; a card takes a shorter one for garbage.
FRAME_MIN = 60
ETHERTYPE_IP = 0x0800
ETHERTYPE_ARP = 0x0806
BROADCAST = b"\xff" * ADDRESS_SIZE
# How long the others of a busy network are quiet at a time, and who they are.
QUIET_SECONDS = 0.1
OTHER_HARDWARE = bytes.fromhex("020000000014")
OTHER, SOUGHT = "10.9.0.20", "10.9.0.21"
HARDWARE = bytes.fromhex("020000000002")
ROUTER = "10.9.0.1"
SECOND_SERVER = "10.9.0.2"
CLIENT = "10.9.0.15"
FORGER = "10.9.0.66"
DOMAIN = "test.example"
LEASE_SECONDS = 3600
DHCP_SERVER_PORT, DHCP_CLIENT_PORT, NAMES_PORT = 67, 68, 53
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
    "1.0.9.10.in-addr.arpa": [(TYPE_PTR, "router.test.example")],
}
# What the first server does not answer, and what it says that it cannot.
FIRST_SILENT = {"silent.test.example"}
FIRST_FAILS = {"broken.test.example"}
FORGED = "192.0.2.66"
NO_SUCH_NAME, SERVER_FAILED = 3, 2


def address(text):
    return socket.inet_aton(text)


def checksum(data):
    data += b"\0" * (len(data) % 2)
    total = sum(struct.unpack(f">{len(data) // 2}H", data))
    while total >> 16:
        total = (total & 0xFFFF) + (total >> 16)
    return ~total & 0xFFFF


def datagram(to_hardware, sender, sender_port, to, to_port, payload):
    """A UDP datagram as a whole frame from the peer."""
    length = 8 + len(payload)
    pseudo = address(sender) + address(to) + struct.pack(">HH", 17, length)
    ports = struct.pack(">HHH", sender_port, to_port, length)
    udp = ports + struct.pack(">H", checksum(pseudo + ports + b"\0\0" + payload) or 0xFFFF)
    head = struct.pack(">BBHHHBB", 0x45, 0, 20 + length, 0, 0, 64, 17)
    ends = address(sender) + address(to)
    ip = head + struct.pack(">H", checksum(head + b"\0\0" + ends)) + ends
    frame = to_hardware + HARDWARE + struct.pack(">H", ETHERTYPE_IP) + ip + udp + payload
    return frame.ljust(FRAME_MIN, b"\0")


def arp_answers(frame):
    """The peer's own two addresses have its hardware one."""
    operation, sender, sender_address, _, target = struct.unpack_from(">H6s4s6s4s", frame, 20)
    if operation == 1 and target in (address(ROUTER), address(SECOND_SERVER)):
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
    yield datagram(sender, ROUTER, DHCP_SERVER_PORT, CLIENT, DHCP_CLIENT_PORT, answer)


def name_bytes(name):
    return b"".join(bytes([len(part)]) + part.encode() for part in name.split(".")) + b"\0"


def record(name, kind, value):
    held = address(value) if kind == TYPE_A else name_bytes(value)
    return name_bytes(name) + struct.pack(">HHIH", kind, 1, 300, len(held)) + held


def names_answers(sender, sender_address, sender_port, server, query):
    """What the name server at @p server says to a question, after what a forger does."""
    number = struct.unpack_from(">H", query)[0]
    parts, at = [], 12
    while query[at]:
        parts.append(query[at + 1:at + 1 + query[at]].decode("ascii", errors="replace"))
        at += 1 + query[at]
    question, wanted = query[12:at + 5], struct.unpack_from(">H", query, at + 1)[0]
    name = ".".join(parts)

    def message(marked, code, records):
        return (struct.pack(">6H", marked, 0x8180 | code, 1, len(records), 0, 0) + question
                + b"".join(records))

    def frame(come_from, payload):
        return datagram(sender, come_from, NAMES_PORT, socket.inet_ntoa(sender_address),
                        sender_port, payload)

    forged = [record(name, TYPE_A, FORGED)]
    yield frame(server, message(number ^ 1, 0, forged))
    yield frame(FORGER, message(number, 0, forged))
    if server == ROUTER and name in FIRST_SILENT:
        return
    if server == ROUTER and name in FIRST_FAILS:
        yield frame(server, message(number, SERVER_FAILED, []))
        return
    if name not in NAMES:
        yield frame(server, message(number, NO_SUCH_NAME, []))
        return
    records, at = [], name
    while any(kind == TYPE_CNAME for kind, _ in NAMES[at]):
        records.append(record(at, *NAMES[at][0]))
        at = NAMES[at][0][1]
    records += [record(at, kind, value) for kind, value in NAMES[at] if kind == wanted]
    yield frame(server, message(number, 0, records))


def network_answers(frame):
    """What the small network says to a frame with an IPv4 datagram."""
    if len(frame) < 42 or frame[14] != 0x45 or frame[23] != 17:
        return
    sender, server = frame[6:12], frame[30:34]
    sender_port, port, length = struct.unpack_from(">HHH", frame, 34)
    payload = frame[42:34 + length]
    if port == DHCP_SERVER_PORT:
        yield from dhcp_answers(sender, payload)
    elif port == NAMES_PORT and server in (address(ROUTER), address(SECOND_SERVER)):
        yield from names_answers(sender, frame[26:30], sender_port, socket.inet_ntoa(server),
                                 payload)


def others_question():
    """What one of a busy network's machines asks everybody: who has another's address."""
    head = BROADCAST + OTHER_HARDWARE + ETHERTYPE_ARP.to_bytes(2, "big")
    question = struct.pack(">HHBBH", 1, ETHERTYPE_IP, ADDRESS_SIZE, 4, 1)
    question += OTHER_HARDWARE + address(OTHER) + bytes(ADDRESS_SIZE) + address(SOUGHT)
    return (head + question).ljust(FRAME_MIN, b"\0")


def answers(frame):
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
        yield from network_answers(frame)


def read_frame(reader):
    """The next frame from QEMU, or None once it has closed its end."""
    length = reader.read(LENGTH.size)
    if len(length) < LENGTH.size:
        return None
    frame = reader.read(LENGTH.unpack(length)[0])
    return frame if len(frame) == LENGTH.unpack(length)[0] else None


class Peer:
    """Answers one QEMU's frames, on a thread of its own, until QEMU ends."""

    def __init__(self, path, busy=False):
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

    def others_talk(self, connection):
        try:
            while not self.over.wait(QUIET_SECONDS):
                self.send(connection, others_question())
        except OSError:
            # QEMU ended.
            pass

    def serve(self):
        try:
            connection, _ = self.listener.accept()
            with connection, connection.makefile("rb") as reader:
                if self.busy:
                    threading.Thread(target=self.others_talk, args=(connection,),
                                     daemon=True).start()
                while (frame := read_frame(reader)) is not None:
                    self.taken += 1
                    for answer in answers(frame):
                        self.send(connection, answer)
        except OSError:
            # QEMU ended with a frame under way, or never came.
            pass
        finally:
            self.over.set()

    def close(self):
        """Wait for the last frames, and say how many there were."""
        # What wakes a thread still waiting for a QEMU that never came.
        self.listener.shutdown(socket.SHUT_RDWR)
        self.thread.join(timeout=5)
        self.listener.close()
        return f"NET: the peer took {self.taken} frames and sent {self.sent}"


def main():
    if len(sys.argv) < 2 or sys.argv[2:] not in ([], ["busy"]):
        sys.exit(__doc__.strip())
    peer = Peer(sys.argv[1], busy=len(sys.argv) > 2)
    try:
        peer.thread.join()
    except KeyboardInterrupt:
        pass
    print(peer.close())


if __name__ == "__main__":
    main()
