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

2. **In Windows 95**, run `C:\MAKEALL.BAT` (build, automatic tests and probes).
   `C:\W95T\RUNVIS.BAT` (the on-screen window and drawing tests, which need a
   person) is only needed when those changed. The reference guest uses Program
   Manager as its shell (`HOST/SHELL.SH`), so start it with File, Run and shut
   down with File, Exit Windows. With Explorer, use the Start menu.

   The probes' traces depend on the machine, so every run is made the same way:
   - QEMU with `-vga cirrus` and Windows 95's Cirrus driver in True Color;
     without it Windows 95 falls back to 16 colours;
   - Caps Lock off before MAKEALL starts;
   - Program Manager minimized;
   - the host's pointer kept out of the guest's window until `TSTRUN TOTAL`,
     because the probes move the mouse themselves;
   - for Q72FLOP, which measures a small FAT12 volume labelled W95TFLOP and
     leaves `KEEP` in its root to be read on the host afterwards, a second IDE
     disk made by `HOST/DISK2.SH` and attached as the primary slave
     (`-drive file=<image>,format=raw,if=ide,index=1`). It holds one
     partition formatted as a 1.44 MB floppy is; Windows 95 gives it D: and
     moves the CD-ROM to E:. The reference machine's floppy controller gives
     Windows 95 no A:, so a floppy (`-fda`) is not enough there; Q72FLOP still
     takes A: first where a floppy labelled W95TFLOP works. Without the
     volume, Q72FLOP says so and passes;
   - for Q77DRV, the same second disk and the CD-ROM drive left empty; for
     Q77MED, whoever runs the machine puts in the disc labelled W95TCD1 when
     its window reads "Q77 INSERT", the one labelled W95TCD2 at "Q77 SWAP",
     and takes it out at "Q77 EJECT" (`HOST/CDMEDIA.SH` makes both; over QMP,
     `blockdev-change-medium` and `eject` on `ide1-cd0`). Each wait gives up
     after 15 s and says so;
   - for Q88DRV2, the same second disk and the CD-ROM drive left empty.

   `C:\MAKEALL.BAT <list>` runs one of `LISTS\` after the build in place of
   the whole AUTO.LST, into `RESULTS\<list>.TXT`: RESUME and DISK for the sixth
   and seventh runs, RUN8 for the eighth, RUN9 for the ninth, RUN10 for the
   tenth, RUN11 for the eleventh, RUN12 for the twelfth.

   The ninth run also photographs Explorer, on a copy of the image made after
   RUN9 and switched to it (copy B). `HOST/PRUNE.SH prune` empties the Start
   menu but for Accessories and StartUp, empties the Desktop, SendTo and
   Recent folders, puts the games and GALLERY in their folders and marks the
   copy; under Program Manager, `MAKEALL RUN9P` then builds the suite again
   and runs SHOTS `/prune`, which sets Explorer's policies and makes the
   fixture folder, and Q91SEND, whose first run ended early. `SHELL.SH`
   makes Explorer the shell, and `PRUNE.SH run` has WIN.INI's `run=` start
   TSTRUNW, TSTRUN built as a Windows program, which runs RUN9E with no
   console window in the pictures and shows its verdict in a box. RUN9F,
   started the same way after a second `MAKEALL RUN9P`, took again the two
   modes whose first pictures went astray.

   The tenth run runs WinRAR 2.00: RUN10 needs its installer, WINRAR20.EXE,
   in `C:\W95T\WINRAR` (`SYNCIN.SH`'s second argument), and ends with
   Q94CLEAN, which takes WinRAR off the machine again. Its copy B, made from
   RUN10's finished image as the ninth run's was, takes RUN10P (`MAKEALL
   RUN10P`: the build, SHOTS `/prune`, and Q93DDE and Q94XTRC again, which
   copy A ran with faults of their own) and RUN10E (TSTRUNW): the states the
   ninth run did not reach, and what Explorer makes of Program Manager's DDE.

   The eleventh run's copy A (RUN11, with the second disk as D: and the CD-ROM
   drive, E:, empty) runs the probes Q95 to Q99, the Registry Editor's new
   SHOTS modes, and Q82MENU, Q83ACT and Q84SWCH again as a noise floor. Its
   copy B boots three times. Under Program Manager `C:\W95T\RUNAUTO.BAT
   RUN11P` runs SHOTS `/prune` and `/prune2` (run 11's fixtures in
   `C:\W95T\FIX11`, Suspend's row hidden, StuckRects deleted), the cases that
   cannot be put back on copy A, and the StartUp shortcuts; it does not build
   again, so copy B runs the binaries copy A ran. Explorer's first start then
   runs the StartUp peers, which write `RESULTS\STARTUP\Q95PEERA.TXT` and
   `Q95PEERB.TXT` themselves, while whoever drives the machine photographs
   "Click here to begin", the app-starting cursor and the minimize animation
   from the host; TSTRUNW then runs RUN11E. The new programs build in a group
   of their own, PROBE3.

   The twelfth run's copy A (RUN12, under Program Manager, with the second disk
   as D:) runs the Q100 probes, each entry putting back what it changes, and
   ends with the log-offs that a window refuses. Four throwaway copies of its
   finished image then take what no entry can put back, each copy used once and
   deleted after: `C:\W95T\RUNAUTO.BAT RUN12S` (another menu font, the
   double-click time and the wallpaper written to WIN.INI, ShellExecuteA on a
   folder with no shell running, and last the log-off forced, which ends the
   session), then on its next boot TSTRUNW, started from File > Run, runs
   RUN12Z (a log-off that only the caller refuses); RUN12X (bad input to 16-bit
   GDI, and wallpaper files of the rarer kinds), RUN12Y (bad input to 16-bit
   USER and COMMDLG) and RUN12R (WM_POPUPSYSTEMMENU sent from another process,
   then the menu cases Q96RISK left), one copy each. Copy B, pruned as the eleventh run's
   was, takes RUN12P under Program Manager (SHOTS `/prune` and `/prune2` again,
   then SHRestricted's answers) and RUN12M (printing with no printer installed,
   Paint's and WordPad's modes, the Registry Editor's decimal DWORD, and the
   StartUp shortcuts last); Explorer's first start runs the StartUp peers, and
   TSTRUNW then runs RUN12E. Run 12's SHOTS modes run from SHOTS12.EXE, the
   same SHOTS.OBJ linked a second time, so that `REF/OSR2/BIN/SHOTS.EXE` stays
   the binary the earlier runs' traces came from. The new programs build in a
   group of their own, PROBE4.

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
- `HOST/` holds the host scripts: `CHECK.PY` (vets every file and compiles every
  source against the guest's headers), `SYNCIN.SH` and `SYNCOUT.SH` (in and out
  of the image), `MKART.PY` (draws the probes' own bitmaps, icons and cursors,
  so no Windows 95 picture is ever needed), `SHELL.SH` (makes Program
  Manager or Explorer the guest's shell), `DISK2.SH` (the small second disk),
  `CDMEDIA.SH` (Q77MED's two discs) and `PRUNE.SH` (the ninth run's copy B).
- `CATALOG.TSV` is the machine-readable index of every fixture.
- `REF/OSR2/` holds the built binaries, logs and results captured from the
  reference machine, but not the 14 programs that have Visual C++'s C runtime
  inside; `REF/OSR2/META/README.md` says what each run up to the twelfth
  measured.
  Forever95's `w95t.*` tests run these binaries and hold them to these results
  (`tests/historical/README.md`).

## Result protocol

Every automatic test prints one line and exits 0 (pass), 1 (assertion failed),
2 (skipped) or 3 (harness error):

```
W95T|<ID>|PASS|key=value|...
W95T|<ID>|FAIL|check=<n>|reason=<label>|...
```

`DOC/TESTFMT.MD` has the full format; `DOC/ADDTEST.MD` explains how to add one
test without working out the build first.

## What the suite leaves out

Malformed-PE fixtures (the kernel's own `pe.*` tests build those on the host)
and DOS programs. Programs that need something only a guest run can show are
written as probes and wait for the next batched guest run.
