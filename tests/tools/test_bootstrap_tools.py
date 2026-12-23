#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Hold tools/bootstrap-tools.sh to what a new machine needs of it, with no network.

  test_bootstrap_tools.py SOURCE_DIR WORK_DIR

The script runs whole, from a folder of its own where nothing is fetched yet.
Only the digests it pins are others there, those of small files made here.
Two programs stand in for curl and dpkg-deb: the one serves those files, or
answers as when the network is down, and the other makes the programs a
package lists.
  - The first run fetches everything, each file once, and ends well.
  - The next one asks for nothing: a machine that has it all needs no network.
  - With nothing fetched and the network down the script stops, says why, and
    leaves nothing in the cache that a later run would take for a file.
  - A network's sign-in page in a file's place stops it too, and stays out of
    the cache, so that the next run gets the file; one that an earlier run left
    there is replaced.
"""
import hashlib
import io
import lzma
import os
import re
import shutil
import subprocess
import sys
import tarfile
import zipfile
from pathlib import Path

UBUNTU = "http://archive.ubuntu.com/ubuntu"
FREEDOS = "https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files/repositories"
PACKAGES = {"qemu-system-x86": ("qemu-system-i386",),
            "mtools": ("mformat", "xorriso", "grub-mkrescue", "grub-file")}
# FreeDOS 1.3's packages: the group each is in, and the program taken out of it.
FREEDOS_13 = {"kernel": ("base", "KERNL386.SYS"), "freecom": ("base", "COMMAND.COM"),
              "udvd2": ("drivers", "UDVD2.SYS"), "shsucdx": ("base", "SHSUCDX.COM"),
              "himemx": ("base", "HIMEMX.EXE"), "jemm": ("base", "JEMM386.EXE")}
# FreeDOS 1.4's: the repository's folder each is in.
FREEDOS_14 = {"append": "unix", "kernel": "base"}
# One file of each kind, by a part of its address.
KINDS = ("mtools_1.0", "ow-snapshot", "1.3/base/kernel", "1.4/unix/append")
PAGE = "<html>Sign in to this network</html>\n"

CURL = r"""#!/bin/sh
out=
while [ $# -gt 0 ]; do
    case $1 in
    -o) out=$2; shift 2 ;;
    -*) shift ;;
    *) url=$1; shift ;;
    esac
done
echo "$url" >> "$SERVER/asked"
if [ "$NETWORK" = down ]; then
    echo "curl: (7) Failed to connect: Could not connect to server" >&2
    exit 7
fi
file=$SERVER/files/$(printf '%s' "$url" | tr -c 'A-Za-z0-9.' '_')
case $url in
*"$PAGE_FOR"*) file=$SERVER/page ;;
esac
if [ ! -f "$file" ]; then
    echo "curl: (22) The requested URL returned error: 404" >&2
    exit 22
fi
if [ -n "$out" ]; then cat "$file" > "$out"; else cat "$file"; fi
"""

DPKG_DEB = r"""#!/bin/sh
if [ "$1" != -x ] || [ "$(head -n 1 "$2")" != "a package" ]; then
    echo "dpkg-deb: error: '$2' is not a Debian format archive" >&2
    exit 2
fi
mkdir -p "$3/usr/bin"
for program in $(tail -n +2 "$2"); do
    printf '#!/bin/sh\n' > "$3/usr/bin/$program"
    chmod +x "$3/usr/bin/$program"
done
"""

failures = []


def expect(what, held, more=""):
    if not held:
        failures.append(f"{what}{': ' if more else ''}{more}")


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def archive(names):
    """A zip whose files hold their own names."""
    made = io.BytesIO()
    with zipfile.ZipFile(made, "w") as zipped:
        for name in names:
            zipped.writestr(name, name)
    return made.getvalue()


def watcom():
    """Open Watcom's snapshot, as much of it as the script takes."""
    made = io.BytesIO()
    with tarfile.open(fileobj=made, mode="w:xz") as tar:
        for name in ("binl64/wlink", "binw/dos32a.exe", "binw/license.d32", "h/dos.h",
                     "lib286/dos.lib", "license.txt", "readme.txt"):
            data = b"#!/bin/sh\n" if name.endswith("wlink") else name.encode("ascii")
            entry = tarfile.TarInfo("./" + name)
            entry.size, entry.mode = len(data), 0o755
            tar.addfile(entry, io.BytesIO(data))
    return made.getvalue()


class Server:
    """What the network has: each address's bytes, and what was asked for."""

    def __init__(self, folder):
        self.folder = folder
        (folder / "files").mkdir(parents=True)
        (folder / "page").write_text(PAGE, encoding="ascii")
        self.addresses = []

    def serve(self, address, data):
        name = re.sub(r"[^A-Za-z0-9.]", "_", address)
        (self.folder / "files" / name).write_bytes(data)
        self.addresses.append(address)

    def asked(self):
        """The addresses asked for since the last call."""
        log = self.folder / "asked"
        addresses = log.read_text(encoding="ascii").split() if log.exists() else []
        log.unlink(missing_ok=True)
        return addresses


class Machine:
    """A new machine: the script with nothing fetched, and the programs that stand in."""

    def __init__(self, folder, script, base_list, server):
        self.root = folder
        self.server = server
        (folder / "tools").mkdir(parents=True)
        (folder / "bin").mkdir()
        (folder / "tools" / "bootstrap-tools.sh").write_text(script, encoding="utf-8")
        (folder / "tools" / "freedos-set.txt").write_text(base_list, encoding="ascii")
        for name, text in (("curl", CURL), ("dpkg-deb", DPKG_DEB)):
            (folder / "bin" / name).write_text(text, encoding="ascii")
            (folder / "bin" / name).chmod(0o755)

    def run(self, network="up", page_for="no address"):
        env = {name: value for name, value in os.environ.items()
               if name not in ("TOOLS_DIR", "CACHE_DIR", "WATCOM_DIR", "DOS32A_DIR", "FREEDOS_DIR",
                               "MIRROR")}
        env.update(PATH=f"{self.root / 'bin'}{os.pathsep}{env['PATH']}", SUITE="test",
                   PACKAGES=" ".join(PACKAGES), SERVER=str(self.server.folder), NETWORK=network,
                   PAGE_FOR=page_for)
        return subprocess.run(["sh", str(self.root / "tools" / "bootstrap-tools.sh")], env=env,
                              capture_output=True, text=True)

    def cached(self):
        """The files a later run would find in the cache."""
        return sorted(path for path in (self.root / "opt" / ".cache-tools").glob("*")
                      if path.suffix != ".part")


def made_up(source, server):
    """The server's files, the script that pins them, and FreeDOS 1.4's list of them."""
    script = (source / "tools" / "bootstrap-tools.sh").read_text(encoding="utf-8")
    index = []
    for package, programs in PACKAGES.items():
        data = "\n".join(("a package", *programs, "")).encode("ascii")
        path = f"pool/main/{package}_1.0_amd64.deb"
        server.serve(f"{UBUNTU}/{path}", data)
        index.append(f"Package: {package}\nVersion: 1.0\nFilename: {path}\nSize: {len(data)}\n"
                     f"SHA256: {sha256(data)}\n")
    server.serve(f"{UBUNTU}/dists/test/main/binary-amd64/Packages.xz",
                 lzma.compress("\n".join(index).encode("ascii")))

    def pin(name, address, data):
        nonlocal script
        server.serve(address, data)
        script, count = re.subn(rf'(?m)^{name}="[0-9a-f]{{64}}"', f'{name}="{sha256(data)}"',
                                script)
        expect(f"the script pins {name}", count == 1)

    pin("WATCOM_SHA256", re.search(r'(?m)^WATCOM_URL="(.*)"', script).group(1), watcom())
    for package, (group, program) in FREEDOS_13.items():
        pin(f"FREEDOS_{package.upper()}_SHA256", f"{FREEDOS}/1.3/{group}/{package}.zip",
            archive((f"BIN/{program}", f"APPINFO/{package.upper()}.LSM")))
    base_list = "# The packages.\n"
    for package, folder in FREEDOS_14.items():
        data = archive((f"BIN/{package.upper()}.EXE", f"SOURCE/{package.upper()}.C"))
        server.serve(f"{FREEDOS}/1.4/{folder}/{package}.zip", data)
        base_list += f"{package} {sha256(data)} {len(data)} {folder} FILES\n"
    return script, base_list


def main():
    source, work = Path(sys.argv[1]), Path(sys.argv[2])
    shutil.rmtree(work, ignore_errors=True)
    server = Server(work / "server")
    script, base_list = made_up(source, server)

    machine = Machine(work / "new", script, base_list, server)
    result = machine.run()
    expect("the first run on a new machine ends well", result.returncode == 0, result.stderr[-300:])
    expect("and asks for each file once", sorted(server.asked()) == sorted(server.addresses))
    kernel = machine.root / "opt" / "freedos" / "KERNEL.SYS"
    expect("FreeDOS's kernel is taken out of its package",
           kernel.is_file() and kernel.read_text(encoding="ascii") == "BIN/KERNL386.SYS")
    extender = machine.root / "opt" / "dos32a"
    expect("DOS/32A and its licence have a folder of their own",
           all((extender / name).is_file() and
               (extender / name).read_text(encoding="ascii") == f"binw/{name}"
               for name in ("dos32a.exe", "license.d32")))
    result = machine.run(network="down")
    expect("the next one needs no network", result.returncode == 0 and not server.asked(),
           result.stderr[-300:])

    machine = Machine(work / "offline", script, base_list, server)
    result = machine.run(network="down")
    expect("with no network the script stops", result.returncode != 0)
    expect("and says why", "Could not connect" in result.stderr, result.stderr[-300:])
    expect("and leaves nothing for a file in the cache", not machine.cached(),
           str(machine.cached()))

    machine = Machine(work / "signed_out", script, base_list, server)
    page = PAGE.encode("ascii")
    for kind in KINDS:
        result = machine.run(page_for=kind)
        said = result.stderr.strip().splitlines()[-1:]
        expect(f"a page for {kind} stops the script, which names it",
               result.returncode != 0 and said and kind in said[0], str(said))
        expect(f"and it stays out of the cache ({kind})",
               all(path.read_bytes() != page for path in machine.cached()))
    result = machine.run()
    expect("the next run gets the files", result.returncode == 0, result.stderr[-300:])
    server.asked()
    for path in machine.cached():
        if path.name.startswith("freedos-append-"):
            path.write_bytes(page)
    result = machine.run()
    expect("a page an earlier run left is replaced",
           result.returncode == 0 and server.asked() == [f"{FREEDOS}/1.4/unix/append.zip"],
           result.stderr[-300:])

    shutil.rmtree(work, ignore_errors=True)
    for failure in failures:
        print(f"FAIL {failure}")
    print("bootstrap_tools: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
