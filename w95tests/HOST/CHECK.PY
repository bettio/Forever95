#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
#
# Pre-flight check for the W95T guest tree. It refuses the sources before they
# are ever written to the disk image, because a round trip through Windows 95 is
# expensive. It checks names, line endings, the batch and makefile rules, and
# compiles every C source against the real Visual C++ 2.0 headers.

import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
GUEST = os.path.join(ROOT, "GUEST")
ROOTDIR = os.path.join(ROOT, "ROOT")

TEXT_EXT = {".BAT", ".C", ".CPP", ".H", ".DEF", ".LST", ".TXT", ".TSV", ".RC"}
# Copied into the image byte for byte; SYNCIN.SH must agree.
BINARY_EXT = {".ICO", ".BMP", ".CUR", ".WAV"}
NO_TAB_EXEMPT = {"MAKEFILE"}

errors = []
def fail(msg):
    errors.append(msg)

# ---- clang setup ------------------------------------------------------------

def clang(*args):
    return ["clang", "--target=i386-pc-windows-msvc", "-fms-extensions",
            "-fms-compatibility", "-fms-compatibility-version=9.0", "-nostdinc",
            "-Wno-nonportable-include-path"] + list(args)

def build_include_view(include_dir):
    """A case-insensitive view of the SDK headers (clang matches case)."""
    view = tempfile.mkdtemp(prefix="w95t_inc_")
    for name in os.listdir(include_dir):
        src = os.path.join(include_dir, name)
        for target in (name, name.lower(), name.upper()):
            link = os.path.join(view, target)
            if not os.path.exists(link):
                try:
                    os.symlink(src, link)
                except OSError:
                    pass
    return view

def extract_headers_from_image(image):
    off = fat_offset(image)
    view_src = tempfile.mkdtemp(prefix="w95t_hdr_")
    env = dict(os.environ, MTOOLS_SKIP_CHECK="1")
    subprocess.run(["mcopy", "-s", "-n", "-i", "%s@@%d" % (image, off),
                    "::/MSVC20/INCLUDE", view_src], check=True, env=env,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    inner = os.path.join(view_src, "INCLUDE")
    return inner if os.path.isdir(inner) else view_src

# ---- disk image helpers -----------------------------------------------------

def fat_offset(image):
    with open(image, "rb") as handle:
        mbr = handle.read(512)
    if mbr[510:512] != b"\x55\xaa":
        fail("image %s has no MBR signature" % image)
        return 0
    ptype = mbr[450]
    lba = int.from_bytes(mbr[454:458], "little")
    if ptype not in (0x06, 0x0B, 0x0C, 0x0E):
        fail("partition 1 type 0x%02X is not FAT" % ptype)
    return lba * 512

# ---- name and text checks ---------------------------------------------------

def check_names_and_text():
    for base in (GUEST, ROOTDIR):
        for dirpath, dirnames, filenames in os.walk(base):
            for name in dirnames + filenames:
                full = os.path.join(dirpath, name)
                rel = os.path.relpath(full, base)
                if os.path.islink(full):
                    fail("symlink not allowed: %s" % rel)
                if not is_8_3_upper(name):
                    fail("not uppercase 8.3: %s" % rel)
            for name in filenames:
                full = os.path.join(dirpath, name)
                check_text_file(full, os.path.relpath(full, base))

def is_8_3_upper(name):
    if name != name.upper():
        return False
    if name == "MAKEFILE":
        return True
    parts = name.split(".")
    if len(parts) == 1:
        return len(name) <= 8 and bool(re.match(r"^[A-Z0-9_]+$", name))
    if len(parts) != 2:
        return False
    stem, ext = parts
    return (1 <= len(stem) <= 8 and len(ext) <= 3 and
            bool(re.match(r"^[A-Z0-9_]+$", stem)) and bool(re.match(r"^[A-Z0-9]+$", ext)))

def check_text_file(full, rel):
    name = os.path.basename(full)
    ext = os.path.splitext(name)[1].upper()
    if ext in BINARY_EXT:
        return
    if name != "MAKEFILE" and ext not in TEXT_EXT:
        fail("unknown extension (teach the staging list): %s" % rel)
        return
    with open(full, "rb") as handle:
        data = handle.read()
    if b"\r" in data:
        fail("CR byte in git-tracked file (must be LF): %s" % rel)
    if data and not data.endswith(b"\n"):
        fail("no final newline: %s" % rel)
    allow_tab = name in NO_TAB_EXEMPT or ext == ".TSV"
    for number, line in enumerate(data.split(b"\n"), 1):
        if line.rstrip(b" \t") != line:
            fail("trailing whitespace: %s:%d" % (rel, number))
        if b"\t" in line and not allow_tab:
            fail("tab in %s:%d" % (rel, number))

# ---- batch checks -----------------------------------------------------------

CMD_ONLY = [r"%~", r"(?i)\bsetlocal\b", r"(?i)\bendlocal\b", r"(?i)\bfor\s+/",
            r"(?i)\bif\s+/i\b", r"(?i)\bexit\s+/b", r"(?i)\bcall\s+:", r"&&",
            r"\|\|", r"2>", r"\^"]

def check_batch(full, rel):
    with open(full, "r", newline="") as handle:
        lines = handle.read().split("\n")
    labels = set()
    gotos = []
    for number, line in enumerate(lines, 1):
        if len(line) > 127:
            fail("batch line over 127 chars: %s:%d (%d)" % (rel, number, len(line)))
        for pattern in CMD_ONLY:
            if re.search(pattern, line):
                fail("cmd.exe-only syntax %r: %s:%d" % (pattern, rel, number))
        if re.search(r"(?i)\bfor\s+%[A-Za-z]\b", line):
            fail("single-%% FOR variable (batch needs %%%%): %s:%d" % (rel, number))
        stripped = line.strip()
        if stripped.startswith(":") and not stripped.startswith("::"):
            label = stripped[1:].split()[0] if stripped[1:].split() else ""
            if len(label) > 8:
                fail("label longer than 8 chars: %s:%d" % (rel, number))
            labels.add(label.upper()[:8])
        mo = re.match(r"(?i)\s*(?::\s*)?goto\s+(\S+)", line)
        if mo and not stripped.startswith("::"):
            gotos.append((mo.group(1).upper()[:8], number))
        # ECHO text (before any redirection) must not contain < > |
        mo = re.match(r"(?i)\s*echo\s(.*)$", line)
        if mo:
            text = re.split(r"[<>]", mo.group(1))[0]
            if "|" in text:
                fail("pipe in ECHO text: %s:%d" % (rel, number))
    for target, number in gotos:
        if target not in labels:
            fail("GOTO %s has no label: %s:%d" % (target, rel, number))

# ---- makefile checks --------------------------------------------------------

RESERVED_MACROS = {"LIB", "INCLUDE", "PATH", "CL", "LINK", "TMP", "TEMP"}

def check_makefile(full):
    with open(full, "r", newline="") as handle:
        raw = handle.read()
    lines = raw.split("\n")
    targets = set()
    macros = {}
    for line in lines:
        mo = re.match(r"^([A-Za-z_][A-Za-z0-9_]*)\s*=", line)
        if mo:
            macros[mo.group(1)] = True
            if mo.group(1) in RESERVED_MACROS:
                fail("makefile defines reserved macro %s" % mo.group(1))
        mo = re.match(r"^([^\t#\s][^:=]*):(?!=)(.*)$", line)
        if mo:
            for t in mo.group(1).split():
                targets.add(t)
        if line.endswith("\\"):
            fail("line continuation in makefile: %s" % line)
    # inline-file balance
    opens = raw.count("@<<")
    closes = len(re.findall(r"(?m)^<<", raw))
    if opens != closes:
        fail("unbalanced inline files: %d @<< vs %d <<" % (opens, closes))
    # pseudo-targets must not collide with a GUEST root entry
    roots = set(os.listdir(GUEST))
    for pseudo in ("ALL","F95","PE","INPUT","MEM","THRD","DLLS","CRT","USER","GDI","PROBE","PROBE2",
                   "PROBE3","PROBE4","PROBE5","APPS","RUNNERS"):
        if pseudo in roots:
            fail("pseudo-target %s collides with a directory" % pseudo)
    return targets

# ---- consistency ------------------------------------------------------------

def check_consistency():
    auto = os.path.join(GUEST, "LISTS", "AUTO.LST")
    ids = []
    with open(auto) as handle:
        for line in handle:
            line = line.strip()
            if not line or line.startswith(";"):
                continue
            ids.append(line.split()[0])
    catalog = os.path.join(ROOT, "CATALOG.TSV")
    cat_ids = set()
    if os.path.exists(catalog):
        with open(catalog) as handle:
            for line in handle:
                if line.strip() and not line.startswith("ID"):
                    cat_ids.add(line.split("\t")[0])
        for i in ids:
            if i not in cat_ids:
                fail("AUTO.LST id %s missing from CATALOG.TSV" % i)
    # A list TSTRUN runs in AUTO.LST's place (MAKEALL RESUME) takes AUTO.LST's
    # own lines, so an entry runs there as the whole run would have run it.
    with open(auto) as handle:
        auto_lines = set(line.strip() for line in handle)
    lists = os.path.join(GUEST, "LISTS")
    for name in sorted(os.listdir(lists)):
        if name in ("AUTO.LST", "VISUAL.LST") or not name.endswith(".LST"):
            continue
        with open(os.path.join(lists, name)) as handle:
            for line in handle:
                line = line.strip()
                if line and not line.startswith(";") and line not in auto_lines:
                    fail("%s line not in AUTO.LST: %s" % (name, line))

# ---- compile ----------------------------------------------------------------

RAW_ALLOW = re.compile(r"^(__imp__|_?(rawtest_|winutil_|probe_|test_|w95t_)|_D[0-9])")
# VC2's MMSYSTEM.H declares WINMM's calls without dllimport, so a probe of
# them leaves their plain stdcall names, which WINMM.LIB's thunks answer.
WINMM_ALLOW = re.compile(
    r"^_(wave|midi|aux|mixer|time|joy|mmio|mci|snd|PlaySound|mmsystem)[A-Za-z0-9]*@[0-9]+$")

def source_kind(rel):
    if rel.endswith(".CPP"):
        return "cpp"
    if rel.startswith("SRC/CRT/") or rel.startswith("TOOLS/") or rel == "COMMON/TEST.C":
        return "crt"
    return "raw"

def compile_check(view):
    common = os.path.join(GUEST, "COMMON")
    srcs = []
    for dirpath, _, filenames in os.walk(GUEST):
        for name in filenames:
            if name.endswith((".C", ".CPP")):
                srcs.append(os.path.relpath(os.path.join(dirpath, name), GUEST))
    for rel in sorted(srcs):
        full = os.path.join(GUEST, rel)
        kind = source_kind(rel)
        defs = []
        if rel == "SRC/CRT/CRTSTART.C":
            defs = ["-DW95T_ML"]
        if rel == "SRC/DLL/D13LIB.C":
            defs = ["-DD13LIB_A"]
        base = clang("-isystem", view, "-isystem", common, "-Wall", "-Wextra", "-Werror")
        if kind == "cpp":
            cmd = base + ["-x", "c++", "-fsyntax-only"] + defs + [full]
        else:
            cmd = base + ["-x", "c", "-std=gnu89", "-pedantic",
                          "-Wdeclaration-after-statement", "-fsyntax-only"] + defs + [full]
        result = subprocess.run(cmd, capture_output=True, text=True)
        if result.returncode != 0:
            fail("compile failed: %s\n%s" % (rel, result.stderr[:800]))
            continue
        if rel == "TOOLS/TSTRUN.C":
            # The build makes it twice: TSTRUN, and TSTRUNW as a Windows program.
            result = subprocess.run(cmd + ["-DTSTRUN_GUI"], capture_output=True, text=True)
            if result.returncode != 0:
                fail("compile failed: %s (TSTRUN_GUI)\n%s" % (rel, result.stderr[:800]))
        if kind == "raw":
            with tempfile.NamedTemporaryFile(suffix=".o", delete=False) as obj:
                objpath = obj.name
            cmd = base + ["-x", "c", "-std=gnu89", "-c", "-O0", "-march=i386",
                          "-mno-sse", "-fno-builtin", "-Wframe-larger-than=2048",
                          "-o", objpath] + defs + [full]
            result = subprocess.run(cmd, capture_output=True, text=True)
            if result.returncode != 0:
                # The object's flags refuse what the syntax pass allows: a
                # stack frame over 2 KiB, a margin under the page at which VC2
                # calls __chkstk, which a raw program does not link.
                fail("object failed: %s\n%s" % (rel, result.stderr[:800]))
            else:
                nm = subprocess.run(["llvm-nm-21", "-u", objpath], capture_output=True, text=True)
                for undef in nm.stdout.split("\n"):
                    parts = undef.split()
                    if (len(parts) >= 2 and not RAW_ALLOW.match(parts[-1]) and
                            not WINMM_ALLOW.match(parts[-1])):
                        fail("raw fixture %s pulls %s" % (rel, parts[-1]))
            # clang removes its output when it fails.
            if os.path.exists(objpath):
                os.unlink(objpath)
            with open(full, "rb") as handle:
                text = handle.read().decode("latin-1")
            # The words are banned from the code; prose in a comment ("a
            # double click") may use them.
            code = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
            for token in ("//", "float ", "double ", "__int64", "__try"):
                if token in code:
                    fail("banned %r in raw fixture %s" % (token, rel))
            # VC2 still knows the 16-bit keywords and refuses them as names
            # (Q55FILE's "huge" broke the fourth guest run's build); clang
            # does not know them, so the compile stage cannot catch it.
            names = re.sub(r'"(\\.|[^"\\])*"', '""', code)
            for word in ("huge", "near", "far", "pascal", "fortran", "cdecl"):
                if re.search(r"\b%s\b" % word, names):
                    fail("VC2 keyword %r used as a name in raw fixture %s" % (word, rel))

def rc_check():
    """
    The guest's RC.EXE is the one that counts, but llvm-rc catches a syntax
    error or a missing file here, before a round trip through the guest.
    The guest runs RC in the tree's root, so paths in a script start there
    and are spelled with doubled backslashes; they become slashes here.
    """
    for dirpath, _, filenames in os.walk(os.path.join(GUEST, "SRC")):
        for name in filenames:
            if name.endswith(".RC"):
                full = os.path.join(dirpath, name)
                with open(full) as handle:
                    text = handle.read().replace("\\\\", "/")
                work = tempfile.mkdtemp()
                script = os.path.join(work, name)
                with open(script, "w") as handle:
                    handle.write(text)
                out = os.path.join(work, "w95t.res")
                result = subprocess.run(["llvm-rc-21", "-fo", out, script],
                                        capture_output=True, text=True, cwd=GUEST)
                if result.returncode != 0:
                    fail("bad RC %s: %s" % (name, (result.stdout + result.stderr)[:400]))

def art_check():
    """The probes' pictures are generated; one edited by hand would be lost."""
    result = subprocess.run([sys.executable, "-B", os.path.join(HERE, "MKART.PY"), "--check"],
                            capture_output=True, text=True)
    if result.returncode != 0:
        fail("pictures differ from MKART.PY's: %s" % (result.stdout + result.stderr)[:400])

def def_check():
    for dirpath, _, filenames in os.walk(os.path.join(GUEST, "SRC", "DLL")):
        for name in filenames:
            if name.endswith(".DEF"):
                full = os.path.join(dirpath, name)
                result = subprocess.run(["llvm-dlltool-21", "-m", "i386", "-d", full,
                                         "-l", os.path.join(tempfile.gettempdir(), "w95t.lib")],
                                        capture_output=True, text=True)
                if result.returncode != 0:
                    fail("bad DEF %s: %s" % (name, result.stderr[:200]))

# ---- main -------------------------------------------------------------------

def main():
    include_dir = None
    image = None
    args = sys.argv[1:]
    i = 0
    while i < len(args):
        if args[i] == "--include":
            include_dir = args[i + 1]; i += 2
        elif args[i] == "--image":
            image = args[i + 1]; i += 2
        else:
            i += 1

    check_names_and_text()
    for name in ("BUILDALL.BAT", "CONFIG.BAT", "CLEANALL.BAT", "RUNAUTO.BAT", "RUNVIS.BAT"):
        check_batch(os.path.join(GUEST, name), name)
    check_batch(os.path.join(GUEST, "DIAG.BAT"), "DIAG.BAT")
    check_batch(os.path.join(GUEST, "TOOLS", "RUNONE.BAT"), "TOOLS/RUNONE.BAT")
    check_batch(os.path.join(ROOTDIR, "MAKEALL.BAT"), "ROOT/MAKEALL.BAT")
    check_makefile(os.path.join(GUEST, "MAKEFILE"))
    check_consistency()
    art_check()
    rc_check()

    if image:
        include_dir = extract_headers_from_image(image)
    if include_dir:
        view = build_include_view(include_dir)
        compile_check(view)
        def_check()
    else:
        print("CHECK.PY: no --include or --image; skipped the compile stage")

    if errors:
        print("CHECK.PY: %d problem(s):" % len(errors))
        for e in errors:
            print("  - " + e)
        return 1
    print("CHECK.PY: all checks passed")
    return 0

if __name__ == "__main__":
    sys.exit(main())
