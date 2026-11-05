# W95T — Windows 95 / Visual C++ 2.0 compatibility test suite

This is a set of small Win32 programs, compiled by the historical Microsoft
Visual C++ 2.0 toolchain **inside a real Windows 95 OSR2 guest**, that serve as
executable compatibility fixtures for the Forever95 kernel. The exact bytes the
1994 toolchain emits are the point: they are what Forever95 must load and run.

## Workflow

The sources live here on the host; Windows 95 builds and runs them; the built
binaries and results come back here.

1. **Write the suite into the disk image** (Windows 95 shut down first):

   ```sh
   ./HOST/SYNCIN.SH /path/to/win95hd.img
   ```

   This stages `GUEST/` into `C:\W95T` and `ROOT/MAKEALL.BAT` into `C:\`, after
   `HOST/CHECK.PY` has vetted every file and compiled every source against the
   guest's own headers.

   A few programs drive accessories that are not ours to publish and that the
   image does not hold: SHOTS' `/freecell`, `/winmine` and `/sol` modes run
   Windows NT 4.0's FreeCell, Minesweeper and Solitaire from `C:\W95T\NT4`,
   with NT 4.0's CARDS.DLL and Windows 95's MSVCRT40.DLL beside them under the
   name MSVCRT.DLL. A second argument names a directory whose entries are
   copied into `C:\W95T` as they are; it must lie outside the repository or be
   one git ignores:

   ```sh
   ./HOST/SYNCIN.SH /path/to/win95hd.img ../local/run4
   ```

   Without those files, the three modes report the missing program and pass
   with nothing captured.

2. **In Windows 95**, double-click `C:\MAKEALL.BAT` (build + automatic tests),
   then `C:\W95T\RUNVIS.BAT` (the on-screen window and drawing tests). Shut down
   from the Start menu. With Program Manager as the shell (`HOST/SHELL.SH`), start
   it with File, Run and shut down with File, Exit Windows.

3. **Read the results back out** into a directory of their own:

   ```sh
   ./HOST/SYNCOUT.SH /path/to/win95hd.img /tmp/w95t-out
   ```

   SYNCOUT refuses a directory that exists. A run rebuilds every binary, and a
   rebuild differs from the one in `REF/OSR2/` in its time stamp, so only what is
   new is copied from there into `REF/OSR2/`, text with LF line ends.

   The screenshot programs (SHOTSU, SHOTS, and the `/auto` runs of NPAD2 and
   GALLERY) write `C:\W95T\SHOTS\*.BMP`. They show Windows 95's own fonts, icons
   and cursors, so they never go into `REF/` or anything git tracks: a third
   argument copies them to a fresh directory under the git-ignored `local/`:

   ```sh
   ./HOST/SYNCOUT.SH /path/to/win95hd.img /tmp/w95t-out ../local/shots/run3
   ```

   Their traces, which hold only rectangles and CRCs, go into `REF/` as usual.

## Layout

- `GUEST/` becomes `C:\W95T`: sources, `MAKEFILE`, the `.BAT` drivers, `COMMON/`
  reporters, and the `LISTS/` and `DATA/` the runners use. `COMMON/CC470.H` holds
  what the programs from Q48 on need of COMCTL32 4.70 (VC++ 2.0's COMMCTRL.H is
  from 1994), and `COMMON/PROBESH` takes the screenshots. `SRC/APPS/` holds the
  programs that are applications rather than probes: NPAD2, GALLERY, SHOTSU and
  SHOTS.
- `ROOT/MAKEALL.BAT` becomes `C:\MAKEALL.BAT`, the one-click entry point.
- `HOST/` holds the host scripts: `CHECK.PY`, `SYNCIN.SH`, `SYNCOUT.SH`.
- `CATALOG.TSV` is the machine-readable index of every fixture.
- `REF/OSR2/` (created on the way back) holds the built binaries, logs and
  results captured from the reference machine.

## Result protocol

Every automatic test prints one line and exits 0 (pass), 1 (assertion failed),
2 (skipped) or 3 (harness error):

```
W95T|<ID>|PASS|key=value|...
W95T|<ID>|FAIL|check=<n>|reason=<label>|...
```

`DOC/TESTFMT.MD` has the full format; `DOC/ADDTEST.MD` explains how to add one
test without working out the build first.

## What this first round deliberately leaves out

Malformed-PE fixtures and the `PEPATCH` generator, the QMP screenshot helper,
the generated `API-COV.TSV`, and the registry/network phases. They are additive
and do not change anything here. See the Forever95 knowledge base for the
milestone mapping.
