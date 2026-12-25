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
  - `AUTO.TXT` — TSTRUN's verdicts, a line for each entry of all the runs.
  - `DIRECT.TXT` + `DIRECT/*.TXT` — the COMMAND.COM pass: every console fixture,
    all PASS.
  - `VIS.TXT` — the visual pass: 17/17 `seen=YES` (human-confirmed on screen).
  - `DISK/*.TXT` — what a probe left on a disk, read on the host after the run
    (`tools/fat_entries.py`'s form).
- `META/SHA256SUMS` — hashes of the binaries.

## The Q probes (second capture)

The nine `Q*.EXE` probes were built and run in a later session than everything
else above. That run rebuilt the whole suite. The older binaries it produced
differ from the captured ones only in their link timestamp and were not
substituted; their 58 results matched the captured ones, apart from the
machine-dependent notes of M09MEMST (free memory) and T01THRD (a thread id).

A probe's output is a trace, not a check (`DOC/TESTFMT.MD`). Q09EXPOS first
reported `FAIL exit=3`: some of its `order` lines, which packed sixteen
messages after a long phase name, ran past the writer's 120-character limit
and were cut. The writer now wraps an order line early instead.

## The Q probes (third capture)

Q10CHILD, Q11CLICK and Q12BUTN were built and run, and Q09EXPOS again with the
wrapping writer. Those four binaries, their maps and their results replace or
join the ones above; every other rebuilt binary was again left out. All 70
automatic tests passed. The other results matched the captured ones apart from
notes that depend on the run: handle values, the junk IsWindow returns, timer
intervals, free memory and a thread id.

Q11CLICK and Q12BUTN place the pointer themselves with `mouse_event`, in
absolute coordinates, so the run was made with the host's pointer kept out of
the guest's window.

## The keyboard probe (fourth capture)

Q13KEYS and U10KEY were built and run. Their binaries, maps and results join
the ones above; every other rebuilt binary was again left out. All 72 automatic
tests passed, and the other results matched the captured ones apart from the
same run-dependent notes.

Q13KEYS presses its keys itself with `keybd_event`, so the run was made with
nothing typed into the guest's window. What GetKeyState reports in the low
bit of a key that is not a lock key depends on how often it was pressed
since boot (Shift reads 0x0001 before the probe first presses it).

## The GDI probe (fifth capture)

Q14GDI was built and run. Its binary, map and result join the ones above; every
other rebuilt binary was again left out. All 73 automatic tests passed, and the
other results matched the captured ones apart from the same run-dependent
notes.

The reference display is 256 colours (Q06METR's `bits=8`), so a brush whose
colour is not one of the static twenty is dithered: DKGRAY_BRUSH reads back
as a checkerboard of 808080 and 000000. The probe's rows for it are also cut
short, because a row of single-pixel runs is longer than the probe's buffer;
nothing else it draws comes near that length.

## The window-management probe (sixth capture)

Q15NCWIN was built and run. Its binary, map and result join the ones above;
every other rebuilt binary was again left out. All 74 automatic tests passed,
and the other results matched the captured ones apart from the same
run-dependent notes.

The probe drags, sizes and closes its windows itself with `mouse_event` and
`keybd_event`, so the run was made with the host's pointer kept out of the
guest's window. The guest runs Explorer, whose taskbar takes the bottom 28
pixels of the screen: a maximized window is 648x460, not the 648x488 that
WM_GETMINMAXINFO proposes before the taskbar is known. The first attempt at
this capture wrote every hit-test and pixel row as one value, and the trace
writer keeps only 24 characters of a value; the probe now splits them.

The rows of the frames' top left corners that the system menu's icon
crosses (`px|w=a` and `px|w=d`, `y=3` to `y=21`, `x=0`) are left out of
the recorded trace: for a class with no icon, Windows 95 drew its logo
there, and the trace spelled it out pixel by pixel. No test compares
those rows; the title crosses them too, and it is drawn in another font
here.

## The text box probe and the form (seventh capture)

Q16EDIT and U11FORM were built and run. Their binaries, maps and results join
the ones above; every other rebuilt binary was again left out. All 76 automatic
tests passed, and the other results matched the captured ones apart from the
same run-dependent notes.

The probe types and clicks by itself with `keybd_event` and `mouse_event`,
so the run was made with the host's pointer kept out of the guest's window.
The EDIT's caret blinks on a system timer that GetMessageA hands out as
message 0x0118 (WM_SYSTIMER), at points that depend on timing.

## The heap probes (eighth capture)

Q17HEAP and Q17BAD were built and run. Their binaries, maps and results join
the ones above; every other rebuilt binary was again left out. All 78 automatic
tests passed.

Q17BAD runs each of its cases in a child process. None of them faulted,
and none needed stopping, but case 12 (a block written past its end, then
another allocation) ended its child with exit code `0xFFFFFFFF` before it
could print its line, which is why the trace has no `case` line for it.

## The resource probe (ninth capture)

Q18RES was built and run, the first W95T program with a resource script (RC,
then CVTRES). Its binary, map and results join the ones above; every other
rebuilt binary was again left out. All 79 automatic tests passed. It presses
its own keys with `keybd_event`, so the run was made with the host's pointer
out of the guest's window and no typing.

The probe writes and then deletes a `[W95TQ18]` section of WIN.INI. Handle
values and atoms are on `raw` lines and belong to that boot.

## The Calculator probes (tenth capture)

Q19DRAW, Q20MENU and Q21MBOX were built and run. Their binaries, maps and
results join the ones above; every other rebuilt binary was again left out. All
82 automatic tests passed. The probes move the pointer and press keys
themselves, so the run was made with the host's pointer out of the guest's
window and no typing.

Two earlier runs of the same probes are not kept: in the first, Q20MENU
still showed message boxes and waited for a WM_ENTERIDLE that a message box
never sends; in the second, Q21MBOX clicked at a button looked up as IDOK,
which a box with one button numbers IDCANCEL. Neither run's traces differ
from this one's where they overlap.

## The Notepad probes (eleventh capture)

Q24FIND and Q25NLS were built and run. Their binaries, maps and results join
the ones above; every other rebuilt binary was again left out. 85 of the 86
automatic tests passed. Q24FIND types and clicks for itself, so the run was
made with the host's pointer out of the guest's window and no typing.

Q22MEMO and Q23SCROL ran in the same pass and are not kept. Q22MEMO wrote
one line a character longer than the trace writer's 120, so it ended with an
overflow, TSTRUN's one FAIL, although every value it measured is in its
trace. Q23SCROL's step timer was dispatched by the scroll bar's own loop
while a press was held, so four of its gestures ran inside the one before
them and measured nothing. Both will be run again.

Registered message numbers and atoms are on `raw` lines and belong to that
boot. Q25NLS's locale, date and time answers are the reference machine's
U.S. English settings.

## The text box and scroll bar probes (twelfth capture)

Q22MEMO and Q23SCROL were built and run again, with the two fixes their first
run called for. Their binaries, maps and results join the ones above; every
other rebuilt binary was again left out, Q24FIND and Q25NLS among them. All 86
automatic tests passed. Both probes move the pointer and press keys themselves,
so the run was made with the host's pointer out of the guest's window and no
typing.

Where the two runs measured the same thing they agree. Q22MEMO's values are
the same, line for line, and only its verdict changed. Q23SCROL differs only
after the gestures that now work: the bars are where those gestures left
them, and one caret timer message falls elsewhere.

## The right button probe (thirteenth capture)

Q26RBTN was built and run. Its binary, map and result join the ones above;
every other rebuilt binary was again left out. All 87 automatic tests passed.
The probe moves the pointer, clicks and presses keys itself, so the run was
made with the host's pointer out of the guest's window and no typing.

Its first five gestures (client_r, client_m, child_r, dbl_r and left_right)
are traced under the phase name `settle`: the probe opened each phase and the
next one in the same timer tick, so their messages arrived after the second.
They are in order all the same, and the gestures are told apart by where they
land. A context menu's pixels are the reference machine's font.

## The keyboard menu probe (fourteenth capture)

Q27KMENU was built and run. Its binary, map and result join the ones above;
every other rebuilt binary was again left out. All 88 automatic tests passed.
The probe moves the pointer, clicks and presses keys itself, so the run was
made with the host's pointer out of the guest's window and no typing.

After every keyboard move or size the pointer it reads at
WM_EXITSIZEMOVE (`cursor|at=exit`) is the screen's bottom right corner, not
where the loop left it. I have not explained that, and the conformance test
does not hold it. A menu's pixels are the reference
machine's font.

## The dialog procedure probe (fifteenth capture)

Q28DLG was built and run. Its binary, map and result join the ones above; every
other rebuilt binary was again left out. All 89 automatic tests passed. The
probe moves the pointer, clicks and presses keys itself, so the run was made
with the host's pointer out of the guest's window and no typing.

One line, `|r=1` after `modal_init`'s INITDIALOG, has no head: EndDialog
called inside WM_INITDIALOG sent its own messages while the probe was
building that line. `closed|alive=` is IsWindow's answer, which on Windows 95
is not 1 but a value of its own. The list box's pixels are the reference
machine's font.

Q29BASE was built and run. Its binary, map and result join the ones above;
every other rebuilt binary was again left out. All 90 automatic tests passed.
The probe moves the pointer itself, so the run was made with the host's pointer
out of the guest's window.

WindowFromPoint, SetActiveWindow and BringWindowToTop send messages while
the probe is building the line that reports them, so those answers have no
head (`|r=g`, `|r=o`, `|r=1|first=g`). The maximized window is 648x460: the
reference machine has a taskbar. `after=other` and ACTIVATEAPP's `l=tid` name
the console the suite runs from; the class atom and the popup handle in `mii`
are that machine's. The menu bar's pixels are its font.

Q30DRAW and Q31DLGX were built and run. Their binaries, maps and results join
the ones above; every other rebuilt binary was again left out. All 92 automatic
tests passed.

The reference machine's screen has 16 colours, so an inverted button face
reads 808080 there (`G`) and an inverted blue olive (`o`). Its dialogs of the
system class sit on a multiple of 8 pixels across (56 where they would be at
59), and its taskbar takes the bottom 28 rows: the work area is 640x452, and
window s shows 109 rows of its 123, so a scroll's uncovered strip and what
follows stop above the taskbar. `after=other` and ACTIVATEAPP's `l=tid` name
the console the suite runs from, which also covered window m while it sat at
the bottom of the order (small_cursor). DrawFocusRect's answer (1550),
SPI_GETICONTITLELOGFONT's (400) and SetCursorPos's (3) are values of their
own; the handles, the brushes' handles and the registered format's atoms are
that machine's.

Q32SBAR and Q33COMBO were built and run. Their binaries, maps and results join
the ones above; every other rebuilt binary was again left out. All 94 automatic
tests passed.

The machine is the one Q30DRAW and Q31DLGX ran on: a focus rectangle XORed over a
highlighted field reads yellow there (`y`), its taskbar covers the bottom of a
dialog moved low, and `after=other` and ACTIVATEAPP's `l=tid` name the console.
Its keyboard sets lParam's bit 27 on every key message (`rsv=4`). A scroll bar's
nTrackPos away from a drag is whatever the last drag left, and the SCROLLINFO
fields that SetScrollPos and SetScrollRange send without setting hold whatever
was left there. The class atoms are that machine's.

The thirteen probes from Q34BMP to Q47ANSW (Q46PROV was written after this run)
were built and run, on a machine changed for them: a Cirrus Logic display at
True Color, 24 bits, 640x480, and Program Manager as the shell, so there is no
taskbar and the work area is the whole screen. Every one of them begins and
ends with two `env` lines that say so (`bpp=24`, `work=0,0,640,480`, `tray=0`).
Their binaries, maps and results join the ones above; every other rebuilt
binary was again left out, and so were the older probes' new results: the older
references above keep the screens they were recorded on.

Caps Lock was on for the whole run (`env2 … caps=1`), so a typed letter comes out
in upper case and GetKeyState says VK_CAPITAL is toggled, and Program Manager's
window stayed open behind the probes (`pmicon=0`). Q40MDI and Q41MDIB ended with
exit 3: the line that prints an MDICREATESTRUCT, whose four CW_USEDEFAULT values
print as -2147483648, ran past the 120 characters a line may have, and lost the
end of its `l=` field. Everything else in their traces is whole. 104 of the 107
automatic tests passed; the third failure, Q13KEYS, is its own check that Caps
Lock is off.

A second run on the same machine had Caps Lock off (`env2 … caps=0` throughout)
and passed 108 of 108; Program Manager's window again stayed open. Its binaries,
maps and results replace the first run's for Q40MDI and Q41MDIB, whose line no
longer overflows, and for Q38LBOX, Q39ODRAW and Q43USER, where Caps Lock had
changed what was measured: their typed letters, and the key states Q43USER reads.
Q46PROV, written after the first run, comes from this one. The other eight kept
the first run's: what the second run changed in them is either the environment
lines' Caps Lock or values the machine decides, such as addresses, handles and
the bytes a fresh DIB section happens to hold.

Windows 95's own pictures are not in these traces: OBM_ bitmaps, system icons and
cursors and the glyphs of its fonts appear as sizes, boxes and CRCs only.

A third run on the same machine, with Caps Lock off and Program Manager's window
open as before, passed 119 of 119. It added the programs that measure Windows 95's
own COMCTL32.DLL, version 4.70: Q48CCA (loading it, its classes, progress bars,
status bars, trackbars, up-down and hot key controls), Q49CCB (image lists,
toolbars, tooltips), Q50CCC (tabs, headers, property sheets) and Q51CCD (list and
tree views); Q52BMP2, the bitmap rules Q34BMP left open; the two applications
written for this suite on top of COMCTL32, NPAD2 (an MDI text editor) and GALLERY
(a gallery of the controls); and SHOTSU and SHOTS, which put windows in fixed
states and photograph them. SHOTS is one binary run three times, as SHOTSC (the
Calculator), SHOTSN (Notepad) and SHOTSX (four other accessories).

A fourth run on the same machine passed 129 of 132. It added Q54PROC (starting
processes), Q56DIR (names and directories on the FAT disk), Q57CON (a console of
its own and its window), Q58REG (the registry beyond Q42SYS), Q59X87 with its
Q59DLL (the x87 state a program and its threads start with) and Q60PROV (rules
measured for marks this project had guessed), and four more SHOTS entries:
SHOTSC2 (more of the Calculator) and SHOTSF, SHOTSM and SHOTSL, which photograph
Windows NT 4.0's FreeCell, Minesweeper and Solitaire, copied onto the machine for
the run and not kept here. Its SHOTS.EXE replaces the third run's: the same three
modes and four new ones. Three entries failed and are not here: Q53GAME
overflowed a line, Q55FILE did not build, and SHOTSN2 ran SHOTSN's script.

A fifth run on the same machine passed 145 of 148. It carried the fourth run's three
failures again, fixed (Q53GAME, Q55FILE and SHOTSN2), and Q61OBM, which photographs
the OBM_ pictures; and it added Q62SVC with its Q62DLL (the services DLLs lean on),
Q63PROC with Q63GUI, Q63INIT and Q63DLL, run as Q63PROC, Q63WIN and Q63RISK (the
rest of starting processes), Q65CONI with Q65CUI, run as Q65CONI and Q65RISK (a
console's input and the consoles of children), Q66GDI (the pixels of drawing calls
no probe had looked at), Q67HOOK (message filters across the modal loops), Q68HIT
(where the pointer's messages go and what paints in which order), Q69NAME and Q70FIO
(names, handles and I/O on the FAT disk), Q71INI (INI files under the private
profile calls) and Q72FLOP, which looks for a floppy in A: and found none on this
machine, saying so. Its SHOTS.EXE replaces the fourth run's: the Calculator's C key
is now clicked by its place, since no Calculator key answered GetWindowTextA across
processes, and the pointer is parked before Minesweeper's pressed square is
photographed; SHOTSC and SHOTSM are retaken and SHOTSN2 is added. Three entries
failed and are not here: Q64CON stopped inside a WriteConsoleA of 90 characters with
the output mode 0, which had not returned when TSTRUN ended it at 60 seconds;
Q65CTRL stopped after GenerateConsoleCtrlEvent in the round whose child ignores
Ctrl+C; and Q01CREAT, whose trace here comes from the second run, failed to start
once, right after G15OBJ, with no error code. Q63RISK left two of Windows 95's
"Error Starting Program" boxes on the screen, since it closes boxes only around its
fault, and they were closed by hand.

A sixth run on the same machine stopped the whole machine in Q65CTRL's round whose
child ignores Ctrl+C, a round the probe no longer plays, and its summary was lost
with it. Two shorter runs finished it, each running only the entries whose programs
had changed since the fifth run, and Q72FLOP. The first had Caps Lock on throughout,
so none of its traces are here. The second passed 16 of 16, and its Q63PROC with
Q63GUI, Q63INIT and Q63DLL (run as Q63PROC, Q63WIN and Q63RISK), Q64CON with Q64CUI,
and Q65CONI with Q65CUI (run as Q65CONI, Q65RISK and Q65CTRL) replace or join the
fifth run's. Q63RISK now closes the loader's boxes itself, and Q64CON's wide write
is made by Q64CUI, which the probe ends after five seconds. In that run Program
Manager was an icon, so Q63WIN's minimized window took the second icon place; and
the machine's Plug and Play BIOS device had been given the PCI bus driver just
before, which changed the pixels where the edges of drawn frames meet. So no
photograph of that run is used, and SHOTS.EXE stays the fifth run's. Both short runs
confirm the fifth run's F08: FreeCell's Game menu stays open after an O that no item
in it names.

A seventh run, on the machine as it was before the PCI bus driver, ran Q72FLOP
alone. This machine's floppy controller gives Windows 95 no A:, so the volume
Q72FLOP measures was the one partition of a small second IDE disk made by
`HOST/DISK2.SH`, which Windows 95 named D:. It passed, and its Q72FLOP replaces the
fifth run's, which found no volume. The raw directory entries it left in KEEP were
read from that disk on the host after the run.

An eighth run, on the seventh run's machine with a fresh second disk and the CD-ROM
drive empty as E:, ran a list of its own, RUN8.LST, and passed 15 of 15, with
Program Manager an icon and Caps Lock off. Its Q73LOAD with Q73DLL and Q73IMP (run
as Q73LOAD and Q73NAME), Q74MAP, Q75FIO2, Q76STAMP, Q77DRV (run as Q77DRV and
Q77MED), Q78PROF, Q79SHEX with Q79GUI, Q80SHL (run as Q80SHL and Q80RISK) and Q81CCE
are new, and SHOTS.EXE, rebuilt with the modes that photograph the Registry Editor
and the Task Manager (SHOTSR, SHOTSR2 and SHOTST), replaces the fifth run's. For
Q77MED the two discs `HOST/CDMEDIA.SH` makes were put in, swapped and taken out as
its window asked. Windows 95 then asked once, on a text-mode screen, for the first
disc back for a handle kept across the swap, and was answered with Esc. From that
screen on, the console window no longer scrolled its text on the screen, and stray
pixels stayed at the top of the screen until the shutdown; the windows Q80RISK reads
afterwards hold the same pixels as in the first try below, and only its CRCs of the
whole screen differ.

A first try of the same list is not used here. Q73LOAD named its `/names` trace
Q73LOAD, and Q75FIO2's console child read a handle no queued key reaches, which
neither its parent nor TSTRUN could then end until its task was ended by hand. Both
are fixed, and the run above is the second try, from a fresh copy of the seventh
run's machine. `RESULTS/DISK/Q72FLOP.TXT` holds them, with the root's first two
slots, the volume label and KEEP's own entry.

A ninth run, on the eighth run's machine with a fresh second disk and the CD-ROM drive
empty, ran RUN9.LST under Program Manager and passed 33 of 34. Its Q82MENU (run as
Q82MENU, Q82MDRW, Q82MEX and Q82RISK), Q83ACT, Q84SWCH (and Q84HOOK), Q85SHL2 (and
Q85RISK), Q86CDLG (and Q86TMPL, Q86ERR, Q86FIND and Q86RISK), Q87FIO3 (and Q87TIME and
Q87PORT), Q88DRV2, Q89PROF2 (and Q89REG and Q89CUT), Q90LOAD2 with Q90GUI, Q90FAN,
Q90ONE and the DLLs Q90D01 to Q90D20 (run as Q90LOAD2, Q90MAPS, Q90CMDL, Q90SHEX and
Q90RISK), and Q92END (and Q92RUN) are new. SHOTSR, taken again from a known selection,
replaces the eighth run's, whose states were not the ones it names, and SHOTSR3 to
SHOTSR6 join it. Q91SEND failed: Windows 95 ended it inside its own EM_GETLINE to
another process's edit control.

The run's second part was a copy of that machine made to run Explorer and to show only
what this project's shell shows (`HOST/PRUNE.SH`, then SHOTS `/prune` as SHOTSP). Under
Program Manager, with the suite built again, it ran SHOTSP and Q91SEND, whose
EM_GETLINE now goes from a child of its own, and both passed. With Explorer as the
shell, a boot with the clock set to 10:00 started TSTRUNW from WIN.INI, which
photographed the desktop, the Start menu, the folder windows, the file boxes, the
taskbar and the Recycle Bin (SHOTSD to SHOTSB2) and ran Q83TRAY, Q85TRAY and Q86BARE:
25 of 25. SHOTSE3 and SHOTSB3 did not reach the states they name there; they were taken
again in a second such boot (RUN9F). Q83TRAY, Q85TRAY and Q86BARE ran that copy's build
of programs built from the same source on the first machine; the binaries here are the
first machine's, which differ from those only in LINK's time stamp. SHOTS.EXE is that
second boot's build; the traces of its other modes came from builds that differ only in
the two modes taken again.

A tenth run, on the ninth run's machine with WinRAR 2.00's installer copied in, ran
RUN10.LST under Program Manager; its traces are kept only as a noise floor, since three
of its probes were mended before the run's second part. That part, again a copy made to
run Explorer, built the suite anew and, under Program Manager, ran RUN10P and then
RUN10.LST: 12 of 12. Its Q93WRAR (run as Q93WRAR, Q93OEM, Q93THRD, Q93PRIO, Q93FEXE,
Q93DDE, Q93SHR and Q93OPEN) and Q94RAR (run as Q94RAR, Q94XTRC, Q94UNRAR and Q94CLEAN,
which install WinRAR 2.00, extract with it and take it away again) are new and come from
that boot. With Explorer as the shell, a boot with the clock set to 10:00 started
TSTRUNW, which ran RUN10E: SHOTSD3, SHOTSA5, SHOTSE5, SHOTSA6 and SHOTSW3 join SHOTS's
modes, and Q94PM (Program Manager's DDE as Explorer answers it) is new: 6 of 6.

An eleventh run, on the tenth run's machine with a fresh second disk, ran RUN11.LST
under Program Manager. Q96RISK's child hung on Windows 95 with a 32 KB MENUEX template
(its `exc` case), which stopped the list there with 39 entries passed; the 15 entries
after it ran in a second boot of the same build (RUN11T, which adds only that list):
15 of 15. Q95ACT2 (run as Q95ACT2, Q95OWN, Q95ACT3, Q95TYPES, Q95SWCH2, Q95SWCH3,
Q95HOOK2, Q95MINR, Q95MSLP and Q95ARRG), Q96MENU2 (as Q96MENU2, Q96MENU3, Q96HOVR,
Q96HOVX and Q96THRD), Q97USER3 with Q97CUI (as Q97USER3, Q97BUTN, Q97EDIT, Q97IDLE,
Q97IDLE2, Q97RUN2 and Q97END2), Q97SEND2 (as Q97SEND2, Q97DDE2, Q97THUMB, Q97LOAD3,
Q97HUNG and Q97SHEX), Q98WAIT (and Q98WAIT2), Q98REG (and Q98BFF), Q98SHL3 (and
Q98SHL4), Q99CDLG2 (as Q99KEYS, Q99KEYS2, Q99CDLG2, Q99FLAGS, Q99CDLG3, Q99WFORM and
Q99COLOR) and Q99OPEN2 (as Q99OPEN2, Q99OPEN3 and Q99OPEN4) are new, as are SHOTS's
modes SHOTSR7 to SHOTSR11, SHOTSR13 and SHOTSR14, which photograph the Registry Editor.
Q96RISK's trace is not kept.

The run's second part, a copy of that machine made to run Explorer, ran the same build
(`runauto.bat`, never built again). Under Program Manager with the clock at 09:00 it ran
RUN11P, 5 of 5: SHOTSP2, Q95SPI and Q95STUP (Q95TRAY2's) and Q98TZ (Q98EXPL's) are new.
Q95STUP's two StartUp shortcuts started Q95TRAY2 by themselves at Explorer's first start;
those traces are not kept here. With Explorer as the shell and the clock at 10:00,
TSTRUNW ran RUN11E: 62 of 62. Its SHOTSS to SHOTSS4, taken again with the Start menu's
Suspend item hidden, are not kept; SHOTSD4, SHOTSD5, SHOTSV4 to SHOTSV6, SHOTSS5,
SHOTSS6, SHOTSW4 to SHOTSW22, SHOTSE6, SHOTSE7, SHOTSR12, SHOTSA7 to SHOTSA10 and SHOTSB4
and SHOTSB5 join SHOTS's modes, and Q95TRAY2 (as Q95LNCH, Q95PRES, Q95MALL, Q95UNDO,
Q95BTNS, Q95TIPS, Q95TIP25, Q95TIP90, Q95SMAL, Q95CUR, Q95CURW, Q95ZOOMT, Q95ICON and
Q95APPB), Q98EXPL (as Q98SHLE and Q98NOT1 to Q98NOT4), Q99BARE2 and Q98PM2 (as Q98PM2,
Q98PM3 and Q98PMX) are new. SHOTS.EXE is now this run's build; the traces of its older
modes came from earlier builds whose modes it keeps unchanged.

A twelfth run, on the eleventh run's machine with a fresh second disk, ran RUN12.LST
under Program Manager: 84 of 84. Two earlier tries of that copy are not kept: in the
first, SPI_SETDESKWALLPAPER refused a top-down bitmap and the PaintDesktop after it
ended in a fatal exception that left no program able to make a window; the second lost
five of Q100TABS' cases, whose children handed LB_SETTABSTOPS a read-only array that
Windows 95 writes into. New programs, each with the entries it ran as: Q100NLS (Q100VER,
Q100NLS), Q100SYNC (Q100DISK, Q100SYNC), Q100LOAD, Q100REGN, Q100SHOW, Q100MOVE (and
Q100CWUD), Q100NCP, Q100VIS (Q100VIS, Q100VSAV, Q100TBAR, Q100VLCK), Q100WORD, Q100CBT
and its hook DLL Q100HOOK.DLL (Q100CBT, Q100CBTG), Q100USR, Q100RAIS, Q100DLGX, Q100ACT
(Q100ACT, Q100RSH, Q100ARRG), Q100SEND (Q100LOOP, Q100DDE, Q100SEND, Q100TEND),
Q100CBDD, Q100ESEL, Q100TABS, Q100EDIT, Q100CTL (Q100CTL, Q100LIST), Q100CCX (Q100CCX,
Q100CCXT), Q100GDI (Q100GDI, Q100GSHP, Q100GCLP), Q100PAL (Q100PAL, Q100PDIB), Q100MONO,
Q100SDC, Q100TEXT, Q100META (Q100META, Q100MPLY), Q100OLE (Q100OLE, Q100OREG, Q100OCLP),
Q100DRAG (Q100DRAG, Q100DRGX), Q100MENU (Q100MENU, Q100MGRY, Q100MLVL, Q100MHOV,
Q100MTHR, Q100MORD), Q100PMBX (Q100PGC), Q100CLIP, Q100CBV, Q100CDLG (Q100CDLG,
Q100TYPE, Q100CBOX, Q100CNAM, Q100COLD, Q100CFND, Q100PULL, Q100CCOL), Q100HKEY, Q100SHL
(Q100SHL, Q100SHLR, Q100SHLX), Q100WALL, Q100BRSH, Q100SEH, Q100CXX (C++ against VC++
2.0's MSVCRT20.DLL, built only in the guest), Q100BOX (Q100BOX, Q100BOXT, Q100BOXC),
Q100HELP, Q100FOC, Q100BRWS (Q100BRWS, Q100BRWX), Q100BIN (Q100BINC) and Q100END.

Four throwaway copies of the finished machine, each used once, ran what an entry cannot
put back, from the same build (`runauto.bat`, never built again): RUN12S, where
Q100MFNT, Q100DCLK, Q100USRS, Q100WINI and Q100SHLN passed and Q100ENDF's forced log-off
ended the session as it should (its trace is not kept); RUN12Z, whose Q100ENDZ found the
log-off going through although its caller, the only window to refuse it, would have
refused (not kept either); RUN12X, 5 of 5 (Q100MGON, Q100MRSK, Q100PBAD, Q100GBAD and
Q100WBAD); RUN12Y, 3 of 3 (Q100CRSK, Q100USRX, Q100WRDX); and RUN12R, where Q100RISK
passed and Q100SYSM's system menu never closed, so its trace is not kept.

The run's second part, a copy pruned to run Explorer, ran the same build. Under Program
Manager it ran RUN12P, where Q100BANP is new (SHOTSP and SHOTSP2 ran again to prune the
copy and are not kept), and RUN12M, 16 of 16: Q100PRN, SHOTS12's Paint modes SHOTSPA to
SHOTSPA7 and WordPad modes SHOTSWP to SHOTSWP6, SHOTSR15 and Q100STUP. Q100STUP's two
StartUp shortcuts started Q100DESK's peers at Explorer's first start; their traces are
not kept here. With Explorer as the shell, TSTRUNW ran RUN12E: 40 of 40, with Q100DESK
(Q100STUK, Q100LOGO, Q100WORK, Q100NARW, Q100RCNT), Q100TASK (Q100TIPP, Q100TIP2,
Q100TIP3, Q100PRFG, Q100RUNB, Q100UNDO, Q100ATAB), Q100FOLD (Q100FTA, Q100FTB, Q100FSLW,
Q100FBND, Q100FADR, Q100FHIT, Q100FLIN, Q100FNT1, Q100FNT2), Q100PMBX's Q100PGS,
Q100PGX, Q100RCY1 and Q100RCY2, Q100SHLF, Q100CDLG's Q100PULT, Q100WALL's Q100WLAB,
Q100BIN's Q100BIN and Q100BINS, and SHOTS12's modes SHOTSDK, SHOTSDK2, SHOTSPA8 and
SHOTSFD to SHOTSFD7. Every run 12 mode of SHOTS ran from SHOTS12.EXE, the same SHOTS.OBJ
linked a second time, so that SHOTS.EXE stays the build the earlier runs' traces came
from.

The photographs themselves show Windows 95's fonts, icons and cursors, so they are
not kept here: the traces of SHOTSU, SHOTS, NPAD2 and GALLERY hold only each
window's class, rectangle and a CRC of its pixels. COMCTL32's own pictures, such as
the standard toolbar images, appear in Q49CCB as CRCs only.

Where a probe read a caption or the Start button back pixel by pixel, Windows 95's
logo is left out of its trace. Q15NCWIN and Q27KMENU have no rows `y=3` to `y=21` of the
corners it lies in, Q100LOGO has none of its picture (`px|f=startpx`), and in Q113RGNF
(`f=ellipse` and `f=moved`) the sixteen columns of the icon are dashes.

The traces of the older probes, Q01CREAT to Q33COMBO, were recorded first on the
earlier screens, 8 bits a pixel for Q01–Q21 and 16 colours for Q22–Q33, each with
a taskbar 28 pixels high. They have since been replaced by the second run's, made
on the true-colour screen with Program Manager as the shell, so that every trace
here describes the same machine; Q09EXPOS's comes from the first run, since the
second caught a race between the processes it starts. Their binaries are
unchanged. The older traces remain in this repository's history.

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
