# Preserved VC++ 2.0 programs

M14, M15 and M18 run programs and DLLs that Microsoft Visual C++ 2.0 compiled
and linked itself, not stand-ins, and so do the `w95t.*` tests at the end of
this file. The binaries are not in this directory. They stay in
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

## The M18 DLL programs

These are the W95T `D` fixtures. None of them links a C runtime.
- **The DLLs:** built with `/W3 /G3 /Od /Zl` and linked
  `/NODEFAULTLIB /SUBSYSTEM:WINDOWS /DLL /ENTRY:DllMain@12` with a `.def`, so
  they export undecorated names.
- **The programs:** linked `/SUBSYSTEM:CONSOLE /ENTRY:w95t_entry` against
  the DLL's import library and `COMMON/RAWTEST`. RAWTEST calls only
  GetStdHandle, WriteFile and ExitProcess, checks the program's claims, and
  prints one verdict line, `W95T|<id>|PASS|<notes>`. It exits 0 on a pass
  and 1 on a failure.
- **Sources:** `w95tests/GUEST/SRC/DLL/`.

**Headers.**
- **Every program:**
  - i386, PE32, console subsystem 3.10, linker 2.50.
  - ImageBase `0x400000`, characteristics `0x10E`, relocations present.
  - Sections `.text`, `.bss`, `.rdata`, `.data`, `.idata`, `.reloc`.
- **Every DLL:**
  - Characteristics `0x210E`, which is the DLL flag with relocations not
    stripped.
  - GUI subsystem 3.10, ImageBase `0x10000000`, entry point RVA `0x1000`
    (`DllMain`).
  - No import directory at all: nothing the DLLs call needs one.
  - An export table with ordinal base 1, no forwarders, and every export
    named.

`0x10000000` is a virtual address in each program's own space, so the tests
run them in 64 MiB like everything else.

### D01IMPL.EXE and D01LIB.DLL — `dll.vc2.implicit`

- **D01LIB:** exports `D01Add` (RVA `0x1017`), which adds its two
  arguments. Its DllMain does nothing but accept.
  - Its `.reloc` is a single block with no entries, which still makes it
    movable.
- **D01IMPL:** imports D01Add by name and checks `D01Add(40, 2) == 42` and
  `D01Add(-1, 1) == 0`.
- **SHA-256:**
  - D01IMPL `5cf3fb559312dea293af2eb37a1bb3e2b6f8da7a4b4f3e3084423cf1e0595ea4`,
    5120 bytes, SizeOfImage `0x7000`.
  - D01LIB `885af3a4f6bbb1e01cb855e3c327445634d9a2d01828791708b77775ed2a8ca4`,
    2048 bytes, SizeOfImage `0x4000`, sections `.text`, `.edata`, `.reloc`.
- **Imports:**
  - `D01LIB.DLL`: D01Add.
  - `KERNEL32.dll`: WriteFile, GetStdHandle, ExitProcess.
- **Expected:** `W95T|D01IMPL|PASS` and exit code 0, exactly as on Windows 95.

### D05DATA.EXE and D05LIB.DLL — `dll.vc2.data`

- **D05LIB:** exports a variable, `D05Value` (RVA `0x2000`, in `.data`,
  starting as `0x0D05DA7A`), through a `DATA` entry in its `.def`.
- **D05DATA:** reads it through its IAT slot, then writes `0xFEEDFACE`
  there and reads it back. It notes the address.
- **SHA-256:**
  - D05DATA `2a18720802690861add129503eb885a57d40d187df66bd38815c8eb1c0433186`,
    5120 bytes.
  - D05LIB `75d7f5ab756e29b5f00d22dde9b612af858bb4de7afe0ce1d7b2e66a1c52be55`,
    3072 bytes, SizeOfImage `0x5000`, sections `.text`, `.data`, `.edata`,
    `.reloc`.
- **Imports:**
  - `D05LIB.DLL`: D05Value.
  - `KERNEL32.dll`: WriteFile, GetStdHandle, ExitProcess.
- **Expected:** `W95T|D05DATA|PASS|addr=0x10002000` and exit code 0. The
  line is byte for byte the one Windows 95 printed.

### D13RELO.EXE, D13LIBA.DLL and D13LIBB.DLL — `dll.vc2.relocated`

- **The DLLs:** one source, `D13LIB.C`, built twice. Both are linked
  `/BASE:0x10000000`, so they want the same range.
  - Each exports Tag, Counter and Base.
  - Base returns the `hinstDLL` its DllMain was given at attach. That is how
    the program learns where a DLL really is.
  - Tag returns a pointer held in `.data`, which is a relocation site.
- **D13RELO:** imports all six. It checks:
  - that both bases are non-null and different;
  - that each tag is right;
  - that each counter's address lies inside its own DLL's image;
  - that the two DLLs are not both at their preferred base.
  
  It notes both bases and whether the moved DLL's header was rewritten.
- **SHA-256:**
  - D13RELO `9b9f09709ca00f94ff06c411060bb6c30dc36bbef52f79dc35cf5e5af1d481e7`,
    5632 bytes, entry point RVA `0x111C`.
  - D13LIBA `c8f45b7eebb79e16981f39b6f587e63f1d01720f303d6c480b7560853fc8783f`,
    3584 bytes.
  - D13LIBB `de2179d9df183be88ced206dd1f76eb168ae6244edc9aa182b40be82af9f5673`,
    3584 bytes.
  - Both DLLs have SizeOfImage `0x7000` and sections `.text`, `.bss`,
    `.rdata`, `.data`, `.edata`, `.reloc`.
- **Imports:**
  - `D13LIBA.DLL`: D13ATag, D13ABase, D13ACounter.
  - `D13LIBB.DLL`: D13BTag, D13BCounter, D13BBase.
  - `KERNEL32.dll`: WriteFile, GetStdHandle, ExitProcess.
- **Expected:** exit code 0 and
  `W95T|D13RELO|PASS|base_a=0x10000000|base_b=0x00410000|moved=0x00410000|hdr_rebased=0|moved_hdr_base=0x10000000`,
  byte for byte the line Windows 95 printed.
  - D13LIBB moves to `0x00410000`, the lowest free 64 KiB boundary above
    the program, as on Windows 95.
  - The moved DLL's header keeps naming its preferred base.

### D02LOAD.EXE and D02LIB.DLL — `dll.vc2.explicit`

- **D02LIB:** exports `D02Mul` (RVA `0x1017`). Its DllMain does nothing but
  accept, and its `.reloc` has no entries, as D01LIB's does.
- **D02LOAD:** imports KERNEL32 alone. It does the following:
  - loads the DLL with `LoadLibraryA("D02LIB.DLL")`;
  - finds `D02Mul` with GetProcAddress;
  - checks `D02Mul(6, 7) == 42`;
  - frees it, and checks FreeLibrary returned TRUE.
  
  It notes the handle.
- **SHA-256:**
  - D02LOAD `9dcd2ed4b097c3ac5444344fb21e34e62ea74af29361876c70cc64de0be163ed`,
    5120 bytes.
  - D02LIB `b8dc5f83814e9f4c88ea8ff11d5fed54905ad0f3da3f743428c00b44c7fd6559`,
    2048 bytes, SizeOfImage `0x4000`.
- **Imports:** `KERNEL32.dll`: GetProcAddress, LoadLibraryA, ExitProcess,
  WriteFile, GetStdHandle, FreeLibrary.
- **Expected:** `W95T|D02LOAD|PASS|handle=0x10000000` and exit code 0. The
  line is byte for byte the one Windows 95 printed.
- **Also checked by the kernel after the exit:** that nothing of the DLL is
  left loaded, and that its range is free memory again.

### D06ATCH.EXE and D06LIB.DLL — `dll.vc2.attach`

- **D06LIB:** its DllMain counts attaches. At detach it writes `0xDE7AC4ED`
  through a pointer the program hands it. It exports:
  - `D06GetAttach`, which returns the count;
  - `D06ArmDetach`, which stores the pointer.
- **D06ATCH:** does the following:
  - loads the DLL and finds both exports;
  - checks the DLL attached exactly once;
  - arms the detach with the address of one of its own locals;
  - frees the DLL, and checks the local now holds `0xDE7AC4ED`.
  
  So the detach has to happen inside FreeLibrary, while the program's stack
  frame is still there.
- **SHA-256:**
  - D06ATCH `a5bb98836f36d13f22a12b8c9a95ad203392ed313baef6f6a1bfc4e5e13ff535`,
    5120 bytes.
  - D06LIB `8032abbf83728c1bae87f20999c5da3c14e2737456a17e12c06a56cbf135a08b`,
    2560 bytes, SizeOfImage `0x5000`. It has `.bss` for the count and the
    pointer, and five HIGHLOW relocation sites.
- **Imports:** the same six KERNEL32 names as D02LOAD.
- **Expected:** `W95T|D06ATCH|PASS` and exit code 0, exactly as on Windows 95.
- **Also checked by the kernel after the exit:** that the DLL is gone again.

## The W95T programs — `w95t.*`

Every W95T program that Forever95 can run is a test of its own, named after
it in lower case (`w95t.p01exit`, `w95t.u07bcmd`, `w95t.q22memo`, ...).
The programs come in three kinds:

- **Console programs** (P, I, M, T and C): they check themselves and print
  a verdict line. They run in both build trees.
- **Window programs** (U and G): they run with `/auto`, given after `--` on
  the module line (ADR-071), and close themselves. The G programs' frames
  are pinned as well (`gui.gdi.*`). They run in the GUI tree.
- **Probes** (Q): these print a trace of what Windows 95 did: messages in
  order, answers, pixel strips. They check nothing themselves. Here they
  are held to that trace line for line.

All of them go through one generic suite, `w95t.run`, and
`forever95_add_w95t_test` (`cmake/W95tTests.cmake`) builds each test from
the reference record. Nothing about them is written down twice:

- **The binary** is `REF/OSR2/BIN/<ID>.EXE`, pinned by SHA-256 like the ones
  above, and so is any DLL a test brings with it.
- **The exit status and the standard input file** come from
  `w95tests/GUEST/LISTS/AUTO.LST`, the list the suite's own runner used.
  Configure refuses a test whose status disagrees with
  `REF/OSR2/RESULTS/AUTO.TXT`.
- **The output** is `REF/OSR2/RESULTS/AUTO/<ID>.TXT`, every line of it, in
  order. The programs end their lines with CR LF and the records keep LF,
  so each line is asserted with its CR.
- **Standard input** is the data file converted to CR LF, as
  `w95tests/HOST/SYNCIN.SH` converted it before the guest saw it.
- **The kernel checks** what a program cannot see for itself: that it
  exited rather than being stopped, and that the boot objects are unchanged
  afterwards.

### Where the lines differ from Windows 95, and why

Some lines depend on the machine, not on what the program did. Examples
are the reference machine's screen depth, what else it had open, handle
values, and timings. Some others depend on something Forever95 deliberately
does differently. For those lines, a test may replace text in the reference
(`REPLACE`), leave lines out (`SKIP`), mask a field on both sides (`MASK`),
compare a probe's messages without their indexes (`UNINDEX`), read a key's
toggle bit the other way (`TOGGLED`), stop the verdict line at a value
(`UNTIL`), or give its lines outright (`LINES`). Each of these carries a
comment in `tests/CMakeLists.txt` that says why. Every other line is Windows
95's, byte for byte.

Two cases that are policy rather than the machine:

- A program that prints its own path says `C:\APP.EXE` here, not
  `C:\W95T\OUT\BIN\<ID>.EXE`. P07ARGS, P09MODUL and C04ARGV give their
  lines for that reason. They are run with the arguments they had on
  Windows 95.
- M01VALL prints the base its reservation got. Where a reservation goes is
  placement policy, so only the line up to `base=0x` is asserted.

### What is not here yet

The suite's other programs wait for something Forever95 does not have yet,
or are captures rather than tests:

- C03MD needs MSVCRT20.DLL, which is Microsoft's and is not published here. It
  runs as a test where a build has Windows 95's own copy in `local/sys/` and
  the program in `local/apps/w95t/`, and only in the GUI tree, since the DLL
  imports MessageBoxA.
- Q40MDI and Q41MDIB need MDI. The COMCTL32 probes Q49CCB to Q51CCD need
  the complex common controls, and so does the application NPAD2. GALLERY
  is held as far as its List page.
- The file probes run on disks made for them: Q55FILE, Q56DIR, Q69NAME,
  Q70FIO and Q71INI on a C:, and Q72FLOP with a second drive, D:, whose
  directory entries are read back afterwards and held to the ones Windows
  95 left. Q70FIO's mappings of files, and its looks at its own program's
  file, wait for programs run from C:.
- Q57CON, the console probe, runs whole with the console's window in the
  boot. Where its lines differ from Windows 95's the test names why:
  Program Manager is not running and the screen has 32 bits; the program is
  `C:\APP.EXE`, so its console's first title is APP; there is no file system
  to save its screenshots in, and the `shots.*` tests hold their pixels
  rather than their checksums; and IsWindow answers TRUE as 1, where
  Windows 95 answered with a pointer.
- Q54PROC runs whole on the W95T disk. Its program is a module of the boot,
  not a file on C:, so the starts that look for it there are refused, and
  the test names those lines.
- Some probes are measurements, read as data rather than run as tests.
  Q46PROV and Q53GAME settled rules the kernel follows now. Q44PLACE,
  Q45PIX, Q47ANSW and Q60PROV hold the answers to rules still marked
  PROVISIONAL, which nothing uses yet. Q61OBM holds Windows 95's pictures
  of the three system bitmaps drawn here by my own rules; they wait to go
  into the local assets build.
- The screenshot programs (SHOTSU and the SHOTS modes) capture Windows 95's
  screen. Their pictures stay local, and the `shots.*` tests in the Windows
  95 assets build compare against them.
