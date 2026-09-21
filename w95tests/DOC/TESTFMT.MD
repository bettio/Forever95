# Test and list formats

## Result line

An automatic test writes exactly one line to standard output:

```
W95T|<ID>|PASS|<key>=<value>|...
W95T|<ID>|FAIL|check=<n>|reason=<label>|<key>=<value>|...
W95T|<ID>|SKIP|<key>=<value>|...
```

- `<ID>` is the stable test id, matching `CATALOG.TSV`.
- A key or value never contains `|`.
- Machine-dependent numbers (an address, a size, a version) are printed as
  notes, never asserted, so a test is deterministic where it can be and
  descriptive where it cannot.

Exit status: `0` pass, `1` a failed check, `2` skipped/unavailable, `3` a
harness failure.

The raw fixtures produce this line with `COMMON/RAWTEST`; the CRT fixtures use
`COMMON/TEST` and `printf`. A GUI fixture given `/auto` reports the same way,
after a short timer closes its window.

## `LISTS/AUTO.LST`

One test per line: `ID EXPECTED_EXIT MODE INPUT COMMAND...`

- `MODE` is `CODE` (exit status only) or `LINE` (exit status and a
  `W95T|ID|PASS` line in the captured output).
- `INPUT` is `-`, or a file under the suite root fed to the test as standard
  input.
- `;` begins a comment line.

## `LISTS/VISUAL.LST`

One test per line: `ID|COMMAND|INSTRUCTIONS`. VISRUN shows the instructions,
runs the command, and records whether it looked right.

## Where binaries land

Every executable and every DLL is written to `OUT\BIN`, so a program finds the
DLLs it loads next to itself. Import libraries go to `OUT\LIB`, link maps to
`OUT\MAP`, objects to `OUT\OBJ`, and logs to `OUT\LOG`.
