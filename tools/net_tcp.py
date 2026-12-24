# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""TCP as far as a test's guest meets it on the small network (net_peer.py).

The guest always calls, and the cable loses nothing: so a conversation here
takes what comes in its order, sends no more than the guest has room for, and
never sends anything twice. A service is a function that is given all the guest
has sent so far, and says what to send for it, whether that is the end, and
whether the conversation is cut instead.
"""

import struct
import time

FIN, SYN, RST, PSH, ACK = 0x01, 0x02, 0x04, 0x08, 0x10
MSS = 1460
WINDOW = 0x4000
FIRST_SEQUENCE = 0x10000000
PAGE = b"<html><head><title>A page</title></head>\r\n<body>Fetched by its name.</body></html>\r\n"
LARGE = 60000


def echo(taken, fresh):
    """Port 7: whatever comes goes back."""
    return fresh, False, False


def page(taken, fresh):
    """Port 80: one page, or a long one at /large, and the end."""
    if b"\r\n\r\n" not in taken:
        return b"", False, False
    words = taken.split(b"\r\n")[0].split()
    path = words[1] if len(words) > 1 else b"/"
    if path == b"/large":
        body = bytes((i * 7 + (i >> 8)) & 0xFF for i in range(LARGE))
    elif path == b"/":
        body = PAGE
    else:
        return b"HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n", True, False
    head = f"HTTP/1.0 200 OK\r\nContent-Type: text/html\r\nContent-Length: {len(body)}\r\n\r\n"
    return head.encode() + body, True, False


def cut(taken, fresh):
    """Port 81: the first words cut it."""
    return b"", False, bool(fresh)


def silent(taken, fresh):
    """Port 84: not even the call is answered."""
    raise AssertionError("nobody can talk to a port that does not answer")


SERVICES = {7: echo, 80: page, 81: cut, 84: silent}
# A port nobody is at whose refusal takes as long as one from far away.
FAR, FAR_SECONDS = 85, 0.05


class Conversation:
    def __init__(self, service, sequence):
        self.service = service
        self.next_in = (sequence + 1) & 0xFFFFFFFF
        self.taken = b""
        # What is still to be sent, and from where on it has not been acknowledged.
        self.out = b""
        self.next_out = (FIRST_SEQUENCE + 1) & 0xFFFFFFFF
        self.acknowledged = self.next_out
        self.window = 0
        self.ends = False
        self.ended = False


class Conversations:
    """Every one a guest has, by its two ends."""

    def __init__(self):
        self.open = {}

    def answers(self, ends, segment):
        """What is sent back for a segment, each (flags, sequence, acknowledged, options, bytes)."""
        sequence, acknowledged, offset, flags, window = struct.unpack_from(">IIBBH", segment, 4)
        data = segment[(offset >> 4) * 4:]
        if flags & SYN and not flags & ACK:
            yield from self.called(ends, sequence, window)
            return
        talk = self.open.get(ends)
        if flags & RST:
            self.open.pop(ends, None)
            return
        if talk is None:
            yield RST, acknowledged, 0, b"", b""
            return
        talk.acknowledged, talk.window = acknowledged, window
        if sequence != talk.next_in:
            # It had that already, or asks whether anybody is there.
            if data or flags & FIN or sequence == (talk.next_in - 1) & 0xFFFFFFFF:
                yield ACK, talk.next_out, talk.next_in, b"", b""
        elif data or flags & FIN:
            yield from self.took(ends, talk, data, bool(flags & FIN))
        if ends in self.open:
            yield from self.send(ends, talk)

    def called(self, ends, sequence, window):
        service = SERVICES.get(ends[3])
        if service is silent:
            return
        if service is None:
            if ends[3] == FAR:
                time.sleep(FAR_SECONDS)
            yield RST | ACK, 0, (sequence + 1) & 0xFFFFFFFF, b"", b""
            return
        talk = self.open[ends] = Conversation(service, sequence)
        talk.window = window
        yield SYN | ACK, FIRST_SEQUENCE, talk.next_in, struct.pack(">BBH", 2, 4, MSS), b""

    def took(self, ends, talk, data, last):
        talk.taken += data
        talk.next_in = (talk.next_in + len(data) + last) & 0xFFFFFFFF
        out, ends_now, cuts = talk.service(talk.taken, data) if data else (b"", False, False)
        if cuts:
            del self.open[ends]
            yield RST | ACK, talk.next_out, talk.next_in, b"", b""
            return
        talk.out += out
        talk.ends = talk.ends or ends_now or last
        yield ACK, talk.next_out, talk.next_in, b"", b""

    def send(self, ends, talk):
        while talk.out:
            room = talk.window - ((talk.next_out - talk.acknowledged) & 0xFFFFFFFF)
            part = talk.out[:min(MSS, room)] if room > 0 else b""
            if not part:
                return
            talk.out = talk.out[len(part):]
            yield PSH | ACK, talk.next_out, talk.next_in, b"", part
            talk.next_out = (talk.next_out + len(part)) & 0xFFFFFFFF
        if talk.ends and not talk.ended:
            talk.ended = True
            yield FIN | ACK, talk.next_out, talk.next_in, b"", b""
            talk.next_out = (talk.next_out + 1) & 0xFFFFFFFF
