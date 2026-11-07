#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/run_qemu_test.py's prefix mode (--stdout-until), held without QEMU.

A guest of my own, a Python process, prints program lines and then hangs: the
run ends at the first whole line that holds the text, long before its
timeout, and not when that line has only begun, in the same piece of output
as a whole line before it. The program's lines are held
only up to that line, with skips and masks as before; a run that never
printed it fails. With no done marker, the guest's verdict is not looked for.

  test_run_qemu_test.py TOOLS_DIR WORK_DIR
"""
import importlib.util
import os
import sys
import time

sys.dont_write_bytecode = True


def load(directory, name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(directory, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


GUEST = """
import sys, time
out = sys.stdout
out.write("APP_STDOUT: P|start|00|S|SIZE\\r\\n")
out.write("APP_STDOUT: P|env|bpp=24\\r\\n")
out.flush()
time.sleep(0.3)
out.write("APP_STDOUT: P|shot|crc=0x1234\\r\\nAPP_STDOUT: P|list|00|S|NOT")
out.flush()
time.sleep(0.3)
out.write("IFY\\r\\n")
out.write("APP_STDOUT: P|after|the cut\\r\\n")
out.flush()
time.sleep(60)
"""


def main():
    tools, work = sys.argv[1], sys.argv[2]
    harness = load(tools, "run_qemu_test")
    failures = []

    def expect(what, condition):
        if not condition:
            failures.append(what)

    os.makedirs(work, exist_ok=True)
    reference = os.path.join(work, "stdout.txt")
    with open(reference, "w", encoding="latin-1") as file:
        file.write("=P|start|00|S|SIZE\n=P|shot|crc=*\n")

    started = time.monotonic()
    output, timed_out, errors = harness.run_guest([sys.executable, "-c", GUEST], 30,
                                                  until="P|list|00|")
    took = time.monotonic() - started
    expect("the run ends at the line, not at its timeout", not timed_out and took < 10)
    expect("the line that ends it was printed whole", "P|list|00|S|NOTIFY" in output)
    expect("nothing the guest had no time to print", errors == [])

    masks = [(r"(\|crc=)0x[0-9A-F]+", r"\1*")]
    expect("the lines up to it are held",
           harness.check_stdout(output, reference, [r"\|env\|"], masks=masks,
                                until="P|list|00|") == [])
    expect("a line before it that differs is seen",
           harness.check_stdout(output, reference, [], masks=masks, until="P|list|00|") != [])
    expect("without the cut, the lines after it are seen",
           harness.check_stdout(output, reference, [r"\|env\|"], masks=masks) != [])
    expect("a line never printed fails",
           harness.check_stdout(output, reference, [r"\|env\|"], masks=masks,
                                until="P|tree|00|") != [])

    expect("no done marker: the verdict is not looked for",
           harness.evaluate(output, False, [], [], False, None) == [])
    expect("with one, it is",
           harness.evaluate(output, False, [], [], False, harness.PASS_MARKER) != [])

    for failure in failures:
        print(f"FAIL {failure}")
    print("run_qemu_test: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
