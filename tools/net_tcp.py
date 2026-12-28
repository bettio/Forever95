# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""TCP as far as a test's guest meets it on the small network (net_peer.py).

The cable loses nothing: so a conversation here takes what comes in its order,
sends no more than the guest has room for, and never sends anything twice. The
guest makes every call but one kind: an FTP server calls it for each file.

A service is a function that is given the conversation, with all that the guest
has sent so far, and the bytes that have just come. It adds what there is to
send to the conversation's out, and sets there whether that is the end, or the
conversation is cut. One that has to remember what was said is a class, of which
every conversation makes itself an object as it begins.
"""

import collections
import fnmatch
import posixpath
import re
import struct
import time
import zlib

FIN, SYN, RST, PSH, ACK, URG = 0x01, 0x02, 0x04, 0x08, 0x10, 0x20
# A segment's own fields; the last is how many of its bytes, and of the next ones', are urgent.
Segment = collections.namedtuple("Segment", "flags sequence acknowledged options data urgent",
                                 defaults=(b"", b"", 0))
MSS = 1460
MSS_OPTION = struct.pack(">BBH", 2, 4, MSS)
WINDOW = 0x4000
FIRST_SEQUENCE = 0x10000000
PAGE = b"<html><head><title>A page</title></head>\r\n<body>Fetched by its name.</body></html>\r\n"
LARGE = 60000


def echo(talk, fresh):
    """Port 7: whatever comes goes back."""
    talk.out += fresh


def page(talk, fresh):
    """Port 80: one page, or a long one at /large, and the end."""
    if b"\r\n\r\n" not in talk.taken:
        return
    words = talk.taken.split(b"\r\n")[0].split()
    path = words[1] if len(words) > 1 else b"/"
    talk.ends = True
    if path == b"/large":
        body = bytes((i * 7 + (i >> 8)) & 0xFF for i in range(LARGE))
    elif path == b"/":
        body = PAGE
    else:
        talk.out += b"HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n"
        return
    head = f"HTTP/1.0 200 OK\r\nContent-Type: text/html\r\nContent-Length: {len(body)}\r\n\r\n"
    talk.out += head.encode() + body


def cut(talk, fresh):
    """Port 81: the first words cut it."""
    talk.cut = True


def silent(talk, fresh):
    """Port 84: not even the call is answered."""
    raise AssertionError("nobody can talk to a port that does not answer")


def listen(talk, fresh):
    """A call to the guest: all there is to say was there when it was made."""


# The files there are at first. The binary one has every value, and the two that end a line both
# together and each alone, so that whoever takes it for a text is found out.
FTP_FILES = {
    "/pub/bytes.bin": bytes((i * 253 + (i >> 8)) & 0xFF for i in range(20000)),
    "/readme.txt": b"Take what you like, and leave what others may.\nThere is more in pub.\n",
}
FTP_DATA_PORT = 20


class Ftp:
    """Port 21: anybody may log in, and whatever is left there stays.

    The server calls the guest for each file and list, which is RFC 959's active mode and the only
    one of Windows 95's FTP. At a file's end it says the CRC of the copy it has itself: a guest that
    shows what the server says shows with it whether every byte came.
    """

    def __init__(self, talk):
        self.talk, self.files = talk, talk.network.files
        self.read = 0
        self.user, self.folder, self.text = "", "/", True
        # A file goes to this connection's own port, until a PORT names another.
        self.where = talk.between[:2]
        self.say("220 ftp.test.example FTP server ready.")

    def __call__(self, talk, fresh):
        while (end := talk.taken.find(b"\r\n", self.read)) >= 0:
            word, _, rest = talk.taken[self.read:end].decode("latin-1").partition(" ")
            self.read = end + 2
            self.say(self.answer(word.upper(), rest))

    def say(self, line):
        self.talk.out += line.encode("latin-1") + b"\r\n"

    def answer(self, word, rest):
        path = posixpath.normpath(posixpath.join(self.folder, rest))
        if word == "USER":
            self.user = rest
            return f"331 Password required for {rest}."
        if word == "PASS":
            return f"230 User {self.user} logged in."
        if word == "SYST":
            return "215 UNIX Type: L8"
        if word in ("PWD", "XPWD"):
            return f'257 "{self.folder}" is current directory.'
        if word == "TYPE" and rest in ("A", "I"):
            self.text = rest == "A"
            return f"200 Type set to {rest}."
        if word == "PORT":
            *host, high, low = rest.split(",")
            self.where = ".".join(host), int(high) * 256 + int(low)
            return "200 PORT command successful."
        if word in ("LIST", "NLST") and self.listed(path):
            return self.transfer("file list", self.listing(path, word == "LIST"))
        if word == "STOR":
            return self.transfer(rest, None, path)
        if word == "QUIT":
            self.talk.ends = True
            return "221 Goodbye."
        if word not in ("CWD", "DELE", "LIST", "NLST", "RETR"):
            return f"500 '{word}': command not understood."
        if word == "CWD" and self.inside(path):
            self.folder = path
        elif word == "DELE" and path in self.files:
            del self.files[path]
        elif word == "RETR" and path in self.files:
            return self.transfer(rest, self.files[path], path)
        else:
            return f"550 {rest}: No such file or directory."
        return f"250 {word} command successful."

    def inside(self, folder):
        """The names in a folder, each with its file's size, or None where it is a folder."""
        start, sizes = folder.rstrip("/") + "/", {}
        for path in sorted(self.files):
            if path.startswith(start):
                name, _, deeper = path[len(start):].partition("/")
                sizes[name] = None if deeper else len(self.files[path])
        return sizes

    def listed(self, path):
        """What a list of a path has: a folder's names, or those that fit its last part."""
        folder, pattern = posixpath.split(path)
        return self.inside(path) or {name: size for name, size in self.inside(folder).items()
                                     if fnmatch.fnmatchcase(name, pattern)}

    def listing(self, path, long):
        lines = self.listed(path)
        if long:
            lines = [("drwxr-xr-x   2" if size is None else "-rw-r--r--   1")
                     + f" ftp      ftp      {512 if size is None else size:8} Dec 23 18:30 {name}"
                     for name, size in lines.items()]
        return "".join(line + "\n" for line in lines).encode("latin-1")

    def transfer(self, name, data, path=None):
        """Send DATA to the guest or, when it is None, keep what comes as the file PATH."""
        text = self.text

        def over(taken):
            if taken is None:
                self.say("426 Connection closed; transfer aborted.")
                return
            if data is None:
                self.files[path] = taken.replace(b"\r\n", b"\n") if text else taken
            whole = ""
            if path is not None:
                file = self.files[path]
                whole = f": {len(file)} bytes, CRC {zlib.crc32(file):08X}"
            self.say(f"226 Transfer complete{whole}.")

        sent = data.replace(b"\n", b"\r\n") if data and text else data
        self.talk.network.call((*self.where, self.talk.between[2], FTP_DATA_PORT), sent, over)
        return f"150 Opening {'ASCII' if text else 'BINARY'} mode data connection for {name}."


# Telnet's commands (RFC 854), and the options there is something to say about.
SUBNEGOTIATION_END, SUBNEGOTIATION, WILL, WONT, DO, DONT, IAC = 240, 250, 251, 252, 253, 254, 255
DATA_MARK = 242
ECHO, NO_GO_AHEAD, TERMINAL_TYPE, SEND = 1, 3, 24, 1
# A word about an option, one within an option, another command, or a character.
SPOKEN = re.compile(rb"\xFF([\xFB-\xFE])(.)|\xFF\xFA(.*?)\xFF\xF0|\xFF[^\xFA-\xFE]|([^\xFF])", re.S)
LOGIN, PASSWORD, READY = "login: ", "Password: ", "$ "
TELNET_WORDS = {
    "": "",
    # Three thousand numbers, ten to a line.
    "count": "".join(" ".join(map(str, range(first, first + 10))) + "\r\n"
                     for first in range(1, 3001, 10)),
    "help": "The words are count, help, mark and quit.\r\n",
    # By a VT100's ways: the cursor's place kept, a word at another in reverse, and back.
    "mark": "\x1B7\x1B[18;9H\x1B[7mhere\x1B[m\x1B8",
}


class Telnet:
    """Port 23: a computer to log in to, which asks and answers as a Unix one does.

    It says that it echoes what is typed (RFC 857) and that it never tells whose turn it is (RFC
    858), and asks which terminal is there (RFC 1091). It greets once it knows.
    """

    def __init__(self, talk):
        self.talk = talk
        self.read = 0
        self.typed, self.line, self.user, self.asks = b"", "", "", ""
        talk.out += bytes([IAC, WILL, ECHO, IAC, WILL, NO_GO_AHEAD, IAC, DO, TERMINAL_TYPE])

    def __call__(self, talk, fresh):
        while spoken := SPOKEN.match(talk.taken, self.read):
            self.read = spoken.end()
            word, option, within, typed = spoken.groups()
            if word:
                self.agree(word[0], option[0])
            elif within:
                self.greet(within[2:].decode("latin-1"))
            elif typed:
                self.typed += typed
        # What was typed before the greeting is for then.
        while self.typed and self.asks:
            key, self.typed = self.typed[:1].decode("latin-1"), self.typed[1:]
            self.type(key)

    def say(self, text):
        self.talk.out += text.encode("latin-1")

    def agree(self, word, option):
        if (word, option) == (WILL, TERMINAL_TYPE):
            self.talk.out += bytes([IAC, SUBNEGOTIATION, TERMINAL_TYPE, SEND,
                                    IAC, SUBNEGOTIATION_END])
        elif (word, option) == (WONT, TERMINAL_TYPE):
            self.greet("unknown")
        elif word in (WILL, DO) and option not in (ECHO, NO_GO_AHEAD):
            self.talk.out += bytes([IAC, DONT if word == WILL else WONT, option])

    def greet(self, terminal):
        self.asks = LOGIN
        self.say(f"\r\nThe tests' computer, at a terminal of type {terminal}\r\n\r\n{LOGIN}")

    def type(self, key):
        if key == "\r":
            line, self.line = self.line, ""
            self.say("\r\n")
            self.enter(line)
        elif key == "\x03":
            # A Ctrl+C lets go of what was typed, and BSD's server says so with a mark that is
            # urgent, to overtake what is on its way.
            self.line = ""
            self.talk.out += bytes([IAC, DATA_MARK])
            self.talk.urgent = len(self.talk.out)
            self.say(f"^C\r\n{self.asks}")
        elif key in "\b\x7F":
            if self.line:
                self.line = self.line[:-1]
                self.say("\b \b")
        # An Enter's CR has a line feed or a NUL behind it (RFC 854).
        elif key not in "\n\0":
            self.line += key
            self.say(key if self.asks != PASSWORD else "")

    def enter(self, line):
        if self.asks == LOGIN:
            self.user, self.asks = line, PASSWORD
        elif self.asks == PASSWORD:
            self.asks = READY
            self.say(f"Welcome, {self.user}.\r\n")
        elif line == "quit":
            self.asks = ""
            self.say("Goodbye.\r\n")
            self.talk.ends = True
        else:
            self.say(TELNET_WORDS.get(line, f"{line}: not found\r\n"))
        self.say(self.asks)


SERVICES = {7: echo, 21: Ftp, 23: Telnet, 80: page, 81: cut, 84: silent}
# A port nobody is at whose refusal takes as long as one from far away.
FAR, FAR_SECONDS = 85, 0.05


class Conversation:
    """One, between the guest's address and port and this end's."""

    def __init__(self, network, between, service):
        self.network = network
        self.between = between
        # Whether this end is still to call the guest, and who is told once such a call is over.
        self.calls = False
        self.over = None
        self.next_in = 0
        self.taken = b""
        # What is still to be sent, how much of it is urgent, and from where on what was sent has
        # not been acknowledged.
        self.out = b""
        self.urgent = 0
        self.next_out = (FIRST_SEQUENCE + 1) & 0xFFFFFFFF
        self.acknowledged = self.next_out
        # The guest has room for nothing until it has taken the call, or knows that its own was.
        self.window = 0
        self.ends = False
        self.ended = False
        self.cut = False
        self.service = service(self) if isinstance(service, type) else service


class Conversations:
    """Every one a guest has, by its two ends."""

    def __init__(self):
        self.open = {}
        self.files = dict(FTP_FILES)

    def answers(self, between, segment):
        """The segments sent for one, each with its two ends."""
        for what in self.heard(between, segment):
            yield between, what
        # What one hears may give another something to say.
        for between, talk in list(self.open.items()):
            for what in self.send(talk):
                yield between, what

    def heard(self, between, segment):
        sequence, acknowledged, offset, flags, window = struct.unpack_from(">IIBBH", segment, 4)
        data = segment[(offset >> 4) * 4:]
        if flags & SYN and not flags & ACK:
            yield from self.called(between, sequence)
            return
        talk = self.open.get(between)
        if flags & RST:
            self.open.pop(between, None)
            if talk is not None and talk.over:
                talk.over(None)
            return
        if talk is None:
            yield Segment(RST, acknowledged, 0)
            return
        talk.acknowledged, talk.window = acknowledged, window
        if flags & SYN:
            talk.next_in = (sequence + 1) & 0xFFFFFFFF
            yield Segment(ACK, talk.next_out, talk.next_in)
        elif sequence != talk.next_in:
            # It had that already, or asks whether anybody is there.
            if data or flags & FIN or sequence == (talk.next_in - 1) & 0xFFFFFFFF:
                yield Segment(ACK, talk.next_out, talk.next_in)
        elif data or flags & FIN:
            yield from self.took(talk, data, bool(flags & FIN))

    def called(self, between, sequence):
        service = SERVICES.get(between[3])
        if service is silent:
            return
        if service is None:
            if between[3] == FAR:
                time.sleep(FAR_SECONDS)
            yield Segment(RST | ACK, 0, (sequence + 1) & 0xFFFFFFFF)
            return
        talk = self.open[between] = Conversation(self, between, service)
        talk.next_in = (sequence + 1) & 0xFFFFFFFF
        yield Segment(SYN | ACK, FIRST_SEQUENCE, talk.next_in, MSS_OPTION)

    def call(self, between, data, over):
        """Call the guest, to send it DATA or, when that is None, to take what it sends.

        OVER is called at the end with all that was taken, or with None when the guest refused the
        call or cut it.
        """
        talk = self.open[between] = Conversation(self, between, listen)
        talk.calls, talk.over = True, over
        talk.out, talk.ends = data or b"", data is not None

    def took(self, talk, data, last):
        talk.taken += data
        talk.next_in = (talk.next_in + len(data) + last) & 0xFFFFFFFF
        if data:
            talk.service(talk, data)
        if talk.cut:
            del self.open[talk.between]
            yield Segment(RST | ACK, talk.next_out, talk.next_in)
            return
        talk.ends = talk.ends or last
        yield Segment(ACK, talk.next_out, talk.next_in)

    def send(self, talk):
        if talk.calls:
            talk.calls = False
            yield Segment(SYN, FIRST_SEQUENCE, 0, MSS_OPTION)
        while talk.out:
            room = talk.window - ((talk.next_out - talk.acknowledged) & 0xFFFFFFFF)
            part = talk.out[:min(MSS, room)] if room > 0 else b""
            if not part:
                return
            talk.out = talk.out[len(part):]
            yield Segment(PSH | ACK | (URG if talk.urgent else 0), talk.next_out, talk.next_in,
                          data=part, urgent=talk.urgent)
            talk.next_out = (talk.next_out + len(part)) & 0xFFFFFFFF
            talk.urgent = max(0, talk.urgent - len(part))
        if talk.ends and not talk.ended and talk.window:
            talk.ended = True
            yield Segment(FIN | ACK, talk.next_out, talk.next_in)
            talk.next_out = (talk.next_out + 1) & 0xFFFFFFFF
            if talk.over:
                talk.over(talk.taken)
