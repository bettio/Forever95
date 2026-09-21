# Preserved VC++ 2.0 programs

M14 and M15 run programs that Microsoft Visual C++ 2.0 compiled and linked
itself, not stand-ins. The binaries are not in this directory. They stay in
the reference build where they were captured, `w95tests/REF/OSR2/BIN/`, and
`tests/CMakeLists.txt` pins each one by SHA-256. It refuses to configure if
the bytes, the hash written there, or the reference build's
`META/SHA256SUMS` disagree.

The programs that Visual C++ linked with its C runtime are the exception: that
runtime is Microsoft's, so they are not in this repository. A local copy has
them in `local/apps/w95t/`, pinned by the same hashes, and where they are
missing their tests are left out: C13EMPTY, C14HELLO and the other `C` programs
below.

A rebuild is not a substitute. Two links of the same source differ in the
4-byte `TimeDateStamp`, so the captured bytes are the fixture.

## Provenance

- **Toolchain:** CL 9.00, LINK 2.50 and NMAKE 1.50 from Visual C++ 2.0,
  running inside Windows 95 OSR2 (`Version 4.00.1111`).
- **Sources:** `w95tests/GUEST/SRC/CRT/`, built by `w95tests/GUEST/MAKEFILE`
  through the CL driver with `/W3 /G3 /Od /ML` and
  `/link /INCREMENTAL:NO /MACHINE:I386`. There is no `/SUBSYSTEM` and no
  `/nologo`, so the output is what the driver produces by default.
- **The same binaries run on Windows 95:** `RESULTS/DIRECT/` and
  `RESULTS/AUTO.TXT` beside them.

## C13EMPTY.EXE — M14, `crt.vc2.empty_main`

```c
int main(void) { return 0; }
```

- **SHA-256:** `a39c69538155e06b1e9ff6b4f1d66e8a46edb46908a86cde53dbdc234c7ee28e`
- **Size:** 10240 bytes.
- **Headers:**
  - i386, PE32, console subsystem 3.10, linker 2.50.
  - ImageBase `0x400000`, SizeOfImage `0x8000`, entry point RVA `0x1012`
    (`_mainCRTStartup`).
  - Section alignment `0x1000`, file alignment `0x200`.
  - Characteristics `0x10E`. Relocations are **not** stripped: `.reloc` is
    present, HIGHLOW and ABSOLUTE entries only.
  - No TLS, bound import, debug or load-config directory.
- **Sections, in file order:** `.text`, `.bss`, `.rdata`, `.data`, `.idata`,
  `.reloc`.
  - Every section with raw data has more of it than its VirtualSize.
- **Imports:** one descriptor, `KERNEL32.dll`, by name, with a name table.
  These seventeen, in IAT order:
  - GetCPInfo, GetCommandLineA, GetVersion, ExitProcess, RtlUnwind,
    UnhandledExceptionFilter
  - GetModuleFileNameA, GetACP, GetOEMCP, GetEnvironmentStrings,
    GetStdHandle, GetFileType
  - GetStartupInfoA, VirtualFree, VirtualAlloc, WriteFile, GetLastError
- **Expected:** exit code 0 and no output.
- **What the kernel checks:**
  - Before entry, the import table against its own list.
  - After the exit, that the CRT reserved memory for its heap. An empty
    `main` leaves no other trace.

## C14HELLO.EXE — M15, `crt.vc2.hello`

```c
#include <stdio.h>
int main(void) { printf("Hello from VC2\n"); return 0; }
```

- **SHA-256:** `ac4ac2608d61d7f11a406fae93d306e53cf27983699ee76936c8ea0372807bfa`
- **Size:** 17408 bytes.
- **Headers:** as C13EMPTY, except SizeOfImage `0xA000` and entry point RVA
  `0x105B`. The same six sections in the same order, and relocations present.
- **Imports:** one descriptor, `KERNEL32.dll`. The seventeen above plus five
  that stdio pulls in:
  - WideCharToMultiByte, FlushFileBuffers, SetFilePointer, SetStdHandle,
    CloseHandle
- **Expected:** one line of output and exit code 0.
  - The line is `Hello from VC2` followed by CR LF: a single WriteFile of 16
    bytes. The other five have tests of their own (`k32.handles`,
    `k32.widechar`), for this program calls none of them.
- **What the kernel checks:** as for C13EMPTY, against a list of all
  twenty-two names.
