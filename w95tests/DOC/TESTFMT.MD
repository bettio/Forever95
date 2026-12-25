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

## Probe traces

The Q programs under `SRC/PROBE` record what Windows 95 does instead of
checking it, so they write many lines before the result line, through
`COMMON/PROBE`:

```
<ID>|<phase>|<nn>|<kind>|<message>|<window>|<key>=<value>|...
<ID>|order|<phase>|<chunk>|S0081,S0083,D000F,...
<ID>|<tag>|<key>=<value>|...
W95T|<ID>|PASS
```

- A trace line is one message: `S` sent to the probe's WndProc, `D` dispatched
  by its own `DispatchMessageA`, `G` returned by `GetMessageA`, `P` removed by
  `PeekMessageA`, `R` the WndProc's return value. `<nn>` counts within the
  phase, and the `order` lines repeat the phase's messages in sequence, so a
  comparison that ignores line order still pins it.
- Windows are printed by the names the probe gave them, `null` or `other`,
  and pointers as `set` or `null`, never as values. Q07HANDL and the `raw`
  lines of some probes are the exceptions: they are there to show the values.
- Mouse messages depend on where the pointer is, so they are counted in a
  `mouse` line and left out of the trace.
- No line exceeds 120 characters, and none contains `;`.

Q01CREAT, Q03PAINT and Q04QUIT call only what a plain VC++ 2.0 window program
imports, plus `PostMessageA` and `InvalidateRect`, so their traces can be
compared with another implementation's line for line. The others measure and
may call anything.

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
