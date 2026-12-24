# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""tools/net-try.sh does what it says, tried with this computer alone.

  test_net_try.py SOURCE_DIR BUILD_DIR

Its three commands, each in a machine of its own: this computer pinged, at the
address QEMU gives it, with an option of PING's; a page fetched from a web
server started here, at the same address; and callers answered, two at the same
time among them, before Ctrl+C. And the first try in a tree that has nothing
built yet, with a cmake that is played here.
"""

import http.server
import os
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import threading

SOURCE, BUILD = (os.path.abspath(path) for path in sys.argv[1:3])
SCRIPT = os.path.join(SOURCE, "tools", "net-try.sh")
# This computer, as a machine on QEMU's own network sees it.
HERE = "10.0.2.2"
SECONDS = 40

LONG = "a long line " * 20
PAGE = "\r\n".join(["first", "", "third\x07", LONG] + [f"line {n}" for n in range(200)]) + "\r\n"

failures = []


def expect(what, passed, output=""):
    if not passed:
        failures.append(what)
        print(f"FAIL {what}\n{output}")


class Page(http.server.BaseHTTPRequestHandler):
    asked = []

    def do_GET(self):
        self.asked.append((self.path, self.headers.get("Host")))
        self.send_response(200, "Here it is")
        self.end_headers()
        self.wfile.write(PAGE.encode())

    def log_message(self, *_):
        pass


def script(folder, *words, **environment):
    return subprocess.Popen([SCRIPT, *words], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True, start_new_session=True,
                            env={**os.environ, "TREE": BUILD, "LOG": os.path.join(folder, "log"),
                                 **environment})


def ended(process):
    """What it still says, once it is over: at once, or it is stopped."""
    try:
        return process.communicate(timeout=SECONDS)[0]
    except subprocess.TimeoutExpired:
        os.killpg(process.pid, signal.SIGKILL)
        return process.communicate()[0] + "\nit never ended"


def check_fetch(folder):
    server = http.server.HTTPServer(("127.0.0.1", 0), Page)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    port = server.server_port
    fetching = script(folder, "fetch", f"http://{HERE}:{port}/a/page.txt")
    output = ended(fetching)
    server.shutdown()
    lines = output.splitlines()

    expect("fetch ends well", fetching.returncode == 0, output)
    expect("the server is asked for the page, by its name",
           Page.asked == [("/a/page.txt", f"{HERE}:{port}")], Page.asked)
    expect("the network's own words are shown", any("by DHCP" in line for line in lines), output)
    body = lines.index("    first") if "    first" in lines else 0
    expect("the page's lines come as they are, long ones in pieces",
           body and lines[body + 1].strip() == "" and lines[body + 2] == "    third?"
           and "".join(line[4:] for line in lines[body + 3:body + 7]) == LONG.ljust(len(LONG))
           and lines[body + 7] == "    line 0", output)
    expect("some of them", "    line 199" not in lines and any(
        line.endswith("of which these are the first") for line in lines), output)

    server.server_close()
    fetching = script(folder, "fetch", f"{HERE}:{port}")
    output = ended(fetching)
    expect("no server there: it says so, and ends so",
           fetching.returncode == 1 and "the connection was refused" in output, output)


def check_ping(folder):
    pinging = script(folder, "ping", "-n", "2", HERE)
    output = ended(pinging)
    expect("this computer answers a ping, twice",
           pinging.returncode == 0 and output.count(f"Reply from {HERE}: bytes=32") == 2, output)
    pinging = script(folder, "ping", "-n", "1", "-w", "200", "10.0.2.99")
    output = ended(pinging)
    expect("where nobody is, that is said",
           pinging.returncode == 1 and "Request timed out." in output, output)
    pinging = script(folder, "ping")
    output = ended(pinging)
    expect("a ping needs to know whom",
           pinging.returncode == 2 and "net-try.sh ping 10.0.2.2" in output
           and "once calls were taken." in output and "set -euo" not in output, output)


def check_first_try(folder):
    """What is missing is built, once; a tree that is none, or a build that fails, is said."""
    tree, tools, asked = (os.path.join(folder, name) for name in ("tree", "tools", "asked"))
    os.makedirs(tree)
    os.makedirs(tools)
    cmake = os.path.join(tools, "cmake")
    with open(cmake, "w", encoding="utf-8") as fake:
        fake.write(f'#!/bin/sh\necho "$*" >> {asked}\n[ -z "$FAIL" ] || exit 1\n'
                   f'for f in forever95.elf systems/network components/boot programs; do\n'
                   f'mkdir -p "$(dirname {tree}/$f)" && ln -s {BUILD}/$f {tree}/$f; done\n')
    os.chmod(cmake, 0o755)
    path = {"PATH": f"{tools}:{os.environ['PATH']}", "TREE": tree}

    output = ended(script(folder, "fetch", f"{HERE}:1", **path))
    expect("a folder that is no tree", "no build tree in" in output and not os.path.exists(asked),
           output)
    open(os.path.join(tree, "build.ninja"), "w", encoding="ascii").close()
    failing = script(folder, "fetch", f"{HERE}:1", FAIL="yes", **path)
    output = ended(failing)
    expect("a build that fails is said", failing.returncode == 2 and "that failed" in output,
           output)
    for _ in range(2):
        output = ended(script(folder, "fetch", f"{HERE}:1", **path))
        expect("then it goes on", "the connection was refused" in output, output)
    with open(asked, encoding="utf-8") as lines:
        expect("built once, and no more than it needs",
               lines.read().splitlines() == [f"--build {tree} --target net-try"] * 2)
    shutil.rmtree(tree)


def check_answer(folder):
    with socket.socket() as free:
        free.bind(("127.0.0.1", 0))
        port = free.getsockname()[1]
    answering = script(folder, "answer", PORT=str(port))
    killer = threading.Timer(SECONDS, os.killpg, (answering.pid, signal.SIGKILL))
    killer.start()

    def until(words):
        said = ""
        while words not in said:
            line = answering.stdout.readline()
            if not line:
                break
            said += line
        return said

    def call(words):
        """One caller's visit, and what the script says until it waits for the next."""
        with (socket.create_connection(("127.0.0.1", port), timeout=SECONDS) as caller,
              caller.makefile("r", newline="") as heard):
            expect("a caller is greeted", heard.readline().startswith("This is Forever95."))
            for line in (f"{words}\n", f"{words} {words}\n"):
                caller.sendall(line.encode())
                expect("and gets back what they say", heard.readline() == line)
        said = until("waiting for a call")
        expect("which is shown here too",
               f"    {words}\n    {words} {words}\n" in said and "has left" in said, said)

    def call_together():
        """Two callers at the same time, the first of whom speaks last."""
        with (socket.create_connection(("127.0.0.1", port), timeout=SECONDS) as first,
              socket.create_connection(("127.0.0.1", port), timeout=SECONDS) as second,
              first.makefile("r", newline="") as to_first,
              second.makefile("r", newline="") as to_second):
            greeted = [heard.readline() for heard in (to_first, to_second)]
            second.sendall(b"second\n")
            answered = to_second.readline()
            first.sendall(b"first\n")
            expect("two callers at the same time each have an answer of their own",
                   all(line.startswith("This is Forever95.") for line in greeted)
                   and answered == "second\n" and to_first.readline() == "first\n", greeted)
        said = until("waiting for a call")
        expect("and both have left", said.count("has left") == 2, said)

    said = until("waiting for a call")
    try:
        call("ciao")
        call_together()
        call("again")
    except OSError as error:
        expect(f"a call is taken: {error}", False, said)
    try:
        os.killpg(answering.pid, signal.SIGINT)
    except ProcessLookupError:
        pass
    output = ended(answering)
    killer.cancel()
    expect("Ctrl+C ends it well", answering.returncode == 0, output)


def main():
    with tempfile.TemporaryDirectory(prefix="f95-try-") as folder:
        check_ping(folder)
        check_fetch(folder)
        check_first_try(folder)
        check_answer(folder)
    print("net_try: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
