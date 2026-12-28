# Adding one test

1. **Write the source** under the right `GUEST/SRC/<group>/` directory, using an
   8.3 uppercase name and a new stable id. Start from a neighbour:
   - a console check: copy a `SRC/PE` fixture; include `RAWTEST.H`, call
     `rawtest_begin`, some `rawtest_check*`, and `rawtest_finish`;
   - a CRT check: copy a `SRC/CRT` fixture; include `TEST.H` and return
     `test_finish()` from `main`;
   - a window or drawing check: copy a `SRC/GDI` fixture; fill a `WinutilTest`
     and let `winutil_run` drive it;
   - a probe (a trace of what Windows 95 does, not a check): from Q34 on, start
     from the newest `SRC/PROBE` probe. It links `PROBEPX` (pixels on any screen,
     the `env` lines), `PROBEIN` (guarded input, the watchdog and the deadline)
     and `PROBEMS` (message kinds, structure lines, subclassing) beside `PROBE`,
     and is built by the group of its run: `PROBE2` up to run 10, `PROBE3` for
     run 11, `PROBE4` for run 12, up to Q114 and for Q122 to Q124, `PROBE5` for
     Q119, Q120 and Q114MORE (a group's target line grows with every program;
     PROBE4's reached 2,018 characters). `PROBE.C` itself stays as it is, so the older
     probes keep printing what they printed.

   Raw fixtures link no C runtime, so do not call `memset`/`memcpy` or use
   floating point, `__int64` or `__try`; a raw probe builds its exception frames
   in `__asm`. A program that needs the C runtime (C++ exceptions) goes under
   `SRC/CRT` with a rule of its own, as `C11CPP` has.

   Names are 8.3: a three-digit family (`Q100CBDD`) leaves four letters. A
   program with an `.RC` gets a resource object named after its first seven
   characters, so two such programs must differ there. The probe's id counts
   toward every trace line's 120 characters, and a picture's name is at most 8
   characters (`shots_compare.py` reads no longer one).

2. **Add a rule** to `GUEST/MAKEFILE` for the object and the image, following the
   pattern for its group, and add the image to that group's target list.

3. **Register it** in `CATALOG.TSV`, and add a line to `LISTS/AUTO.LST` (and, if
   it draws on screen, `LISTS/VISUAL.LST`). Add its artifact to the missing-file
   check in `BUILDALL.BAT`. AUTO.LST runs in blocks, each opened by a `; ---`
   line: the families up to the Q34-on probes; then `programs that change system
   state, last` (the registry, SPI, WIN.INI, the caret), with the SHOTS modes at
   the block's end; `programs that may leave a box or a window behind, after
   every other`; `last of all` (Windows 95's profile calls handed files past 64
   KB); and `the very last` (programs that move the activation, take the shell's
   roles or refuse a log-off). A named list in `LISTS/` (a run's `RUN12.LST`)
   holds AUTO.LST's own lines in the order that run needs; `CHECK.PY` refuses
   any other line.

4. **Check locally** before touching the image:

   ```sh
   python3 HOST/CHECK.PY --include /path/to/extracted/MSVC20/INCLUDE
   ```

   or `--image /path/to/win95hd.img` to pull the headers straight from the
   guest. `CHECK.PY` must pass before `SYNCIN.SH` will write anything.
