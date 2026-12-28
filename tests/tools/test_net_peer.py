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
import zlib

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
    """The guest's side of a conversation, which has some room and says so.

    One made beside another is on the same network, at a port of its own, and waits to be called.
    """

    def __init__(self, to, port, window=4000, beside=None, own=5000):
        self.network = beside.network if beside else net_peer.Network()
        self.guest = beside.guest if beside else {}
        self.guest[own] = self
        self.to, self.port, self.window, self.own = to, port, window, own
        self.sequence, self.next_in, self.got, self.flags = 100, 0, b"", []
        self.sent, self.urgent = self.sequence, []

    def say(self, flags, data=b"", sequence=None):
        """Send a segment and take in what comes back, acknowledging it, until nothing does."""
        waiting = [(self, flags, data, self.sequence if sequence is None else sequence)]
        while waiting:
            caller, flags, data, sequence = waiting.pop(0)
            caller.sent = max(caller.sent, sequence + len(data)
                              + bool(flags & (net_tcp.SYN | net_tcp.FIN)))
            head = struct.pack(">HHIIBBHHH", caller.own, caller.port, sequence, caller.next_in,
                               5 << 4, flags, caller.window, 0, 0)
            for sent in answers(ip(6, head + data, caller.to), self.network):
                self.guest[struct.unpack_from(">H", sent, 36)[0]].take(sent, waiting)

    def hears(self, data):
        """What is answered to some bytes."""
        before = len(self.got)
        self.say(net_tcp.ACK, data)
        return self.got[before:]

    def take(self, sent, waiting):
        size = struct.unpack_from(">H", sent, 16)[0] - 20
        pseudo = sent[26:34] + struct.pack(">HH", 6, size)
        expect("a segment's checksum", net_peer.checksum(pseudo + sent[34:34 + size]) == 0)
        sequence, acknowledged, offset, flags = struct.unpack_from(">IIBB", sent, 38)
        data = sent[34 + (offset >> 4) * 4:34 + size]
        self.flags.append(flags)
        if flags & net_tcp.URG:
            self.urgent.append(data[:struct.unpack_from(">H", sent, 52)[0]])
        if flags & net_tcp.RST:
            return
        if flags == net_tcp.SYN:
            expect("a call from the port it is to come from",
                   sent[34:36] == struct.pack(">H", self.port))
            self.next_in = (sequence + 1) & 0xFFFFFFFF
            waiting.append((self, *self.answer_call()))
            return
        if flags & net_tcp.SYN:
            self.next_in = (sequence + 1) & 0xFFFFFFFF
        else:
            expect("each byte in its place", sequence == self.next_in)
            self.next_in = (sequence + len(data) + (flags & net_tcp.FIN)) & 0xFFFFFFFF
        self.got += data
        expect("all that was sent acknowledged", acknowledged == self.sent)
        self.sequence = acknowledged
        expect("no more at once than there is room for", len(data) <= min(self.window, 1460))
        if data or flags & (net_tcp.SYN | net_tcp.FIN):
            waiting.append((self, net_tcp.ACK, b"", self.sequence))

    def answer_call(self):
        return net_tcp.SYN | net_tcp.ACK, b"", self.sequence


class Refuser(Caller):
    """A port of the guest's where nobody waits."""

    def answer_call(self):
        return net_tcp.RST | net_tcp.ACK, b"", 0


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


def check_ftp():
    talk = Caller("192.0.2.7", 21)
    talk.say(net_tcp.SYN)
    expect("an FTP server greets", talk.got == b"220 ftp.test.example FTP server ready.\r\n")
    for line, answer in ((b"USER somebody", b"331 Password required for somebody."),
                         (b"PASS nothing", b"230 User somebody logged in."),
                         (b"syst", b"215 UNIX Type: L8"),
                         (b"CWD pub", b"250 CWD command successful."),
                         (b"XPWD", b'257 "/pub" is current directory.'),
                         (b"CWD ..", b"250 CWD command successful."),
                         (b"PWD", b'257 "/" is current directory.'),
                         (b"CWD /nowhere", b"550 /nowhere: No such file or directory."),
                         (b"RETR nothing", b"550 nothing: No such file or directory."),
                         (b"DELE pub", b"550 pub: No such file or directory."),
                         (b"TYPE E", b"500 'TYPE': command not understood."),
                         (b"PASV", b"500 'PASV': command not understood.")):
        expect(f"{line.decode()} answered", talk.hears(line + b"\r\n") == answer + b"\r\n")
    expect("no answer to half a line", talk.hears(b"SY") == b"")
    expect("one to each of two at once", talk.hears(b"ST\r\nTYPE A\r\n")
           == b"215 UNIX Type: L8\r\n200 Type set to A.\r\n")

    ports = iter(range(1034, 2000))

    def transfer(line, sent=None, of=Caller, window=4000):
        """What comes at the port a PORT names, and is said meanwhile."""
        own = next(ports)
        data = of("192.0.2.7", 20, window, beside=talk, own=own)
        named = f"PORT 10,9,0,15,{own >> 8},{own & 255}\r\n".encode()
        expect("a port named", talk.hears(named) == b"200 PORT command successful.\r\n")
        said = talk.hears(line + b"\r\n")
        if sent is not None:
            before = len(talk.got)
            data.say(net_tcp.ACK, sent)
            data.say(net_tcp.FIN | net_tcp.ACK)
            said += talk.got[before:]
        expect("a file's end is the connection's", data.flags[-1] & (net_tcp.FIN | net_tcp.RST)
               or of is Refuser)
        return data.got, said

    def done(kind, name, size=None):
        whole = "" if size is None else f": {size[0]} bytes, CRC {size[1]:08X}"
        return (f"150 Opening {kind} mode data connection for {name}.\r\n"
                f"226 Transfer complete{whole}.\r\n").encode()

    text = net_tcp.FTP_FILES["/readme.txt"]
    binary = net_tcp.FTP_FILES["/pub/bytes.bin"]
    expect("a list", transfer(b"LIST") == (
        b"drwxr-xr-x   2 ftp      ftp           512 Dec 23 18:30 pub\r\n"
        b"-rw-r--r--   1 ftp      ftp      %8d Dec 23 18:30 readme.txt\r\n" % len(text),
        done("ASCII", "file list")))
    expect("a text's lines end as a text's do on the way",
           transfer(b"RETR readme.txt") == (text.replace(b"\n", b"\r\n"),
                                            done("ASCII", "readme.txt", (69, zlib.crc32(text)))))
    expect("and one that comes is kept with this end's",
           transfer(b"STOR new", b"one\r\ntwo\r\n")
           == (b"", done("ASCII", "new", (8, zlib.crc32(b"one\ntwo\n")))))
    expect("a binary type", talk.hears(b"TYPE I\r\n") == b"200 Type set to I.\r\n")
    expect("in which it comes back as it was kept",
           transfer(b"RETR new") == (b"one\ntwo\n", done("BINARY", "new",
                                                        (8, zlib.crc32(b"one\ntwo\n")))))
    expect("the bytes that end a line, together and apart",
           [binary.count(b"\r\n") > 0, binary.count(b"\r") - binary.count(b"\r\n"),
            binary.count(b"\n") - binary.count(b"\r\n"), len(set(binary))] == [True, 1, 1, 256])
    whole = (20000, zlib.crc32(binary))
    expect("every byte, also to a guest with little room",
           transfer(b"RETR /pub/bytes.bin", window=700)
           == (binary, done("BINARY", "/pub/bytes.bin", whole)))
    expect("and back", transfer(b"STOR pub/again", binary)
           == (b"", done("BINARY", "pub/again", whole)))
    expect("the names in a folder", transfer(b"NLST pub")[0] == b"again\nbytes.bin\n")
    expect("those of some files", transfer(b"NLST pub/b*")[0] == b"bytes.bin\n"
           and transfer(b"NLST n*")[0] == b"new\n")
    expect("one file's line alone", transfer(b"LIST new")[0]
           == b"-rw-r--r--   1 ftp      ftp             8 Dec 23 18:30 new\n")
    expect("no list of nothing", talk.hears(b"NLST *.exe\r\n")
           == b"550 *.exe: No such file or directory.\r\n")
    expect("nothing in an empty file", transfer(b"STOR nothing", b"")[1]
           == done("BINARY", "nothing", (0, 0)))
    expect("which comes back as empty", transfer(b"RETR nothing")
           == (b"", done("BINARY", "nothing", (0, 0))))
    expect("one taken away", talk.hears(b"DELE nothing\r\n") == b"250 DELE command successful.\r\n"
           and talk.hears(b"RETR nothing\r\n") == b"550 nothing: No such file or directory.\r\n")
    expect("a guest that refuses the call", transfer(b"LIST", of=Refuser)
           == (b"", b"150 Opening BINARY mode data connection for file list.\r\n"
                    b"426 Connection closed; transfer aborted.\r\n"))
    other = Caller("192.0.2.7", 21, beside=talk, own=5001)
    other.say(net_tcp.SYN)
    data = Caller("192.0.2.7", 20, beside=talk, own=1033)
    other.hears(b"PORT 10,9,0,15,4,9\r\nRETR new\r\n")
    expect("what was left is there for whoever comes next", data.got == b"one\r\ntwo\r\n")
    expect("goodbye", talk.hears(b"QUIT\r\n") == b"221 Goodbye.\r\n"
           and talk.flags[-1] & net_tcp.FIN)
    expect("another network begins with what this one did",
           sorted(net_tcp.FTP_FILES) == ["/pub/bytes.bin", "/readme.txt"])


def check_telnet():
    offers = b"\xFF\xFB\x01\xFF\xFB\x03\xFF\xFD\x18"
    greeting = b"\r\nThe tests' computer, at a terminal of type VT100\r\n\r\nlogin: "
    talk = Caller("10.9.0.1", 23)
    talk.say(net_tcp.SYN)
    expect("a Telnet server begins with what it would do", talk.got == offers)
    expect("with no word about what it is granted", talk.hears(b"\xFF\xFD\x01\xFF\xFD\x03") == b"")
    expect("a window's size and a printer refused",
           talk.hears(b"\xFF\xFB\x1F\xFF\xFD\x05") == b"\xFF\xFE\x1F\xFF\xFC\x05")
    expect("what is typed too early kept", talk.hears(b"me\r\0") == b"")
    expect("the terminal's type asked for",
           talk.hears(b"\xFF\xFB\x18") == b"\xFF\xFA\x18\x01\xFF\xF0")
    expect("half an answer waited for", talk.hears(b"\xFF\xFA\x18\0VT1") == b"")
    expect("then the greeting, and what was typed", talk.hears(b"00\xFF\xF0")
           == greeting + b"me\r\nPassword: ")
    expect("no echo of a password", talk.hears(b"secret") == b"")
    expect("a word that tells whose it is", talk.hears(b"\r\n") == b"\r\nWelcome, me.\r\n$ ")
    expect("an echo", talk.hears(b"hel") == b"hel")
    expect("letters taken back, and no more than there are",
           talk.hears(b"\b\x7F\b\b") == b"\b \b" * 3)
    expect("another command passed over", talk.hears(b"\xFF\xF1") == b"")
    expect("a Ctrl+C", talk.hears(b"nothing\x03") == b"nothing\xFF\xF2^C\r\n$ ")
    expect("whose mark is urgent, and nothing after it", talk.urgent == [b"nothing\xFF\xF2"])
    expect("a word it knows", talk.hears(b"help\r\n")
           == b"help\r\nThe words are count, help, mark and quit.\r\n$ ")
    counted = talk.hears(b"count\r\n").split(b"\r\n")
    expect("many numbers to a guest with little room, ten to a line",
           b" ".join(counted[1:-1]).split() == [b"%d" % number for number in range(1, 3001)]
           and len(counted) == 302 and counted[-1] == b"$ ")
    expect("one it does not", talk.hears(b"halt\r\0") == b"halt\r\nhalt: not found\r\n$ ")
    expect("none at all", talk.hears(b"\r\n") == b"\r\n$ ")
    expect("the end", talk.hears(b"quit\r\n") == b"quit\r\nGoodbye.\r\n"
           and talk.flags[-1] & net_tcp.FIN)
    expect("and no word after it", talk.hears(b"help") == b"")
    expect("one mark, and nothing else was urgent", len(talk.urgent) == 1)

    talk = Caller("10.9.0.1", 23)
    talk.say(net_tcp.SYN)
    expect("a terminal that does not say what it is",
           talk.hears(b"\xFF\xFC\x18") == greeting.replace(b"VT100", b"unknown"))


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
    check_ftp()
    check_telnet()
    with tempfile.TemporaryDirectory(prefix="f95-net-") as folder:
        check_socket(folder)
    for failure in failures:
        print(f"FAIL {failure}")
    print("net_peer: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
