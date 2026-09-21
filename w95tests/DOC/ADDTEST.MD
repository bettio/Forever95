# Adding one test

1. **Write the source** under the right `GUEST/SRC/<group>/` directory, using an
   8.3 uppercase name and a new stable id. Start from a neighbour:
   - a console check: copy a `SRC/PE` fixture; include `RAWTEST.H`, call
     `rawtest_begin`, some `rawtest_check*`, and `rawtest_finish`;
   - a CRT check: copy a `SRC/CRT` fixture; include `TEST.H` and return
     `test_finish()` from `main`;
   - a window or drawing check: copy a `SRC/GDI` fixture; fill a `WinutilTest`
     and let `winutil_run` drive it.

   Raw fixtures link no C runtime, so do not call `memset`/`memcpy` or use
   floating point, `__int64` or `__try`.

2. **Add a rule** to `GUEST/MAKEFILE` for the object and the image, following the
   pattern for its group, and add the image to that group's target list.

3. **Register it** in `CATALOG.TSV`, and add a line to `LISTS/AUTO.LST` (and, if
   it draws on screen, `LISTS/VISUAL.LST`). Add its artifact to the missing-file
   check in `BUILDALL.BAT`.

4. **Check locally** before touching the image:

   ```sh
   ./HOST/CHECK.PY --include /path/to/extracted/MSVC20/INCLUDE
   ```

   or `--image /path/to/win95hd.img` to pull the headers straight from the
   guest. `CHECK.PY` must pass before `SYNCIN.SH` will write anything.
