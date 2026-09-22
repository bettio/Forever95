# OSR2 reference build

The binaries in `BIN/` and `LIB/` were produced by **Microsoft Visual C++ 2.0**
(CL 9.00, LINK 2.50, NMAKE 1.50) running inside a **Windows 95 OSR2** guest, by
building the `GUEST/` sources of this suite. They are captured here because
regenerating them requires booting the guest and running the historical
toolchain by hand.

- `BIN/` — the programs and DLLs, exact bytes as linked by LINK 2.50. The
  programs with Visual C++'s C runtime inside, which is Microsoft's, are left
  out, and their maps with them: `META/SHA256SUMS` has their hashes.
- `LIB/` — the import libraries for the custom DLLs.
- `MAP/` — the linker maps (normalized to LF).
- `RESULTS/` — the run on the reference machine (normalized to LF):
  - `AUTO.TXT` — TSTRUN: **58/58 PASS** for the tests, plus the nine Q
    probes (see below).
  - `DIRECT.TXT` + `DIRECT/*.TXT` — the COMMAND.COM pass: every console fixture,
    all PASS.
  - `VIS.TXT` — the visual pass: 17/17 `seen=YES` (human-confirmed on screen).
- `META/SHA256SUMS` — hashes of the binaries.

## The Q probes (second capture)

The nine `Q*.EXE` probes were built and run in a later session than everything
else above. That run rebuilt the whole suite. The older binaries it produced
differ from the captured ones only in their link timestamp and were not
substituted; their 58 results matched the captured ones, apart from the
machine-dependent notes of M09MEMST (free memory) and T01THRD (a thread id).

A probe's output is a trace, not a check (`DOC/TESTFMT.MD`). Q09EXPOS reports
`FAIL exit=3`: some of its `order` lines, which pack sixteen messages after a
long phase name, ran past the writer's 120-character limit and were cut. The
per-message lines above them are complete and contiguous, so nothing was lost;
only the summary lines are short.
The writer now wraps an order line early instead; the lines that already
fitted come out as before. The reference above predates that change and
stays as it was captured until the probe is run again.

## Reproducibility

Two builds of the same source are byte-identical **except for the 4-byte PE
`TimeDateStamp`** that LINK 2.50 stamps into the header. So a captured binary is
not reproducible bit-for-bit; its bytes are the reference, not a rebuild.

## M14 / M15 (why this matters to the kernel)

- `C13EMPTY.EXE` (empty `main`, `/ML`) imports **exactly the historical 17**
  KERNEL32 names and nothing else.
- `C14HELLO.EXE` (`printf`, `/ML`) imports the 17 **plus five**:
  `WideCharToMultiByte`, `FlushFileBuffers`, `SetFilePointer`, `SetStdHandle`,
  `CloseHandle`.

These are the preserved-binary candidates for M14/M15. Do not replace them with
a recompile.
