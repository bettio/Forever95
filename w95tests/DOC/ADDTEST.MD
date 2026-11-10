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
     and is built by the `PROBE2` group; `PROBE.C` itself stays as it is, so the
     older probes keep printing what they printed.

   Raw fixtures link no C runtime, so do not call `memset`/`memcpy` or use
   floating point, `__int64` or `__try`.

2. **Add a rule** to `GUEST/MAKEFILE` for the object and the image, following the
   pattern for its group, and add the image to that group's target list.

3. **Register it** in `CATALOG.TSV`, and add a line to `LISTS/AUTO.LST` (and, if
   it draws on screen, `LISTS/VISUAL.LST`). Add its artifact to the missing-file
   check in `BUILDALL.BAT`. AUTO.LST runs in three blocks: ordinary programs
   first; then, after the `; --- programs that change system state, last ---`
   line, those that change the registry, SPI, WIN.INI or the caret, with the
   SHOTS modes at the block's end; and after every other, under its own line,
   those that may leave a box or a window on the screen.

4. **Check locally** before touching the image:

   ```sh
   ./HOST/CHECK.PY --include /path/to/extracted/MSVC20/INCLUDE
   ```

   or `--image /path/to/win95hd.img` to pull the headers straight from the
   guest. `CHECK.PY` must pass before `SYNCIN.SH` will write anything.
