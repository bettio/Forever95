# Building Forever95

## Running Windows programs on it

The repository holds no Microsoft files and never will. To run Windows 95's
Calculator, Notepad and games, or Windows NT 4.0's Minesweeper, FreeCell
and Solitaire, you supply them yourself, from a disk image or from an
installation. They go in `local/`, which git ignores.

### 1. Build the toolchain

First the host packages, here as Ubuntu names them:

```sh
sudo apt install build-essential curl flex bison m4 patch bzip2 xz-utils \
    cmake ninja-build python3 clang llvm
```

Clang and LLVM's tools build Forever95's Windows programs and the tests', and
any version from 19 on will do. `clang-format` is needed only for the target
`format-check`.

Then the toolchain. It is needed once per checkout, needs no root, and takes
about 40 minutes. The scripts take QEMU, GRUB, xorriso and mtools from the
Ubuntu archive. On another distribution, set `SUITE=<ubuntu codename>`, or
provide those tools yourself.

`bootstrap-tools.sh` also unpacks Open Watcom 2.0, a snapshot pinned by its
digest, into `opt/watcom`: it builds the test programs for DOS and 16-bit
Windows and nothing else, and without it they and their tests are left out. It
also fetches FreeDOS 1.3's kernel and command interpreter, each pinned by its
digest, into `opt/freedos`: they start the disk that starts Forever95 from DOS,
and without them that disk and its test are left out. With them come FreeDOS's
CD driver and CD extender, UDVD2 and SHSUCDX, and the XMS manager the driver
needs, HIMEMX, for the FreeDOS machine Setup's CD installs Forever95 on, and
the memory manager JEMM386, under which a test starts Forever95 through VCPI.
SHSUCDX's licence grants no redistribution yet, so no CD of Forever95's has it:
keep that machine's disk, `machine-freedos.img`, to yourself.

FreeDOS 1.4's base packages and some games and tools of its repository's,
listed in `tools/freedos-set.txt`, are 28 MB with their sources. These packages
are all free software or in the public domain, and Setup's CD carries them as
FreeDOS publishes them, for a PC with nothing on its hard disk, but for
7-Zip's, without its RAR unpacker, which is not free software. Without them it
is a CD for PCs that run DOS already, and `make release-setup` refuses and says
what to run.

The same snapshot has DOS/32A, a free DOS extender, which goes into
`opt/dos32a` with its licence: one test runs a 32-bit DOS program behind it,
and nothing that is released holds it. As its licence asks: "This product uses
DOS/32 Advanced DOS Extender technology."

```sh
./tools/build-cross-toolchain.sh   # i386-elf binutils and gcc into opt/cross
./tools/bootstrap-tools.sh         # qemu, grub, xorriso, mtools into opt/tools; Open Watcom; FreeDOS
```

### 2. Supply the programs

| File | Taken from | Put it at |
|---|---|---|
| `CALC.EXE` | Windows 95, `C:\WINDOWS` | `local/CALC.EXE` |
| `NOTEPAD.EXE` | Windows 95, `C:\WINDOWS` | `local/NOTEPAD.EXE` |
| `MSVCRT40.DLL` | Windows 95, `C:\WINDOWS\SYSTEM` | `local/sys/MSVCRT40.DLL` |
| `COMCTL32.DLL` | Windows 95, `C:\WINDOWS\SYSTEM` | `local/sys/COMCTL32.DLL` |
| `MSVCRT20.DLL` | Windows 95, `C:\WINDOWS\SYSTEM` | `local/sys/MSVCRT20.DLL` |
| `TASKMAN.EXE` | Windows 95, `C:\WINDOWS` | `local/apps/TASKMAN.EXE` |
| `REGEDIT.EXE` | Windows 95, `C:\WINDOWS` | `local/apps/REGEDIT.EXE` |
| `PING.EXE`, `TRACERT.EXE`, `FTP.EXE`, `TELNET.EXE` | Windows 95 with TCP/IP installed, `C:\WINDOWS` | `local/net/win95/` |
| `CRTDLL.DLL` | Windows 95, `C:\WINDOWS\SYSTEM` | `local/net/win95/CRTDLL.DLL` |
| `MSPAINT.EXE` | Windows 95, `C:\Program Files\Accessories` | `local/apps/MSPAINT.EXE` |
| `MFC30.DLL`, `MFCO30.DLL`, `MFCANS32.DLL`, `MFCUIA32.DLL` | Windows 95, `C:\WINDOWS\SYSTEM` | `local/sys/` |
| `OLEDLG.DLL` | Windows 95, `C:\WINDOWS\SYSTEM` | `local/sys/OLEDLG.DLL` |
| `WORDPAD.EXE` | Windows 95, `C:\Program Files\Accessories` | `local/apps/WORDPAD.EXE` |
| `RICHED32.DLL` | Windows 95, `C:\WINDOWS\SYSTEM` | `local/sys/RICHED32.DLL` |
| `MFC42.DLL` | the Visual C++ 6.0 runtime package's (`VC6RedistSetup_deu.exe`), 6.0.8665.0 | `local/sys/MFC42.DLL` |
| `MSVCRT.DLL` | the Windows Media Player 6.4 installer's (`wmp64.exe`), 5.00.7128 | `local/sys/MSVCRT.DLL` |
| `MSACM32.DLL` | Windows 95, `C:\WINDOWS\SYSTEM` | `local/sys/MSACM32.DLL` |
| `WRITE.EXE` | Windows 95, `C:\WINDOWS` | `local/apps/WRITE.EXE` |
| `WRITE32.WPC` | Windows 95's Write converter, `C:\Program Files\Accessories` | `local/wordpad-survey/WRITE32.WPC` |
| `EDIT.COM`, `EDIT.HLP`, `MORE.COM`, `CHOICE.COM`, `ATTRIB.EXE` | Windows 95, `C:\WINDOWS\COMMAND` | `local/dos/win95/` |
| `COMMAND.COM` | Windows 95's command interpreter, `C:\WINDOWS` | `local/dos/win95/COMMAND.COM` |
| `FIND.EXE`, `SORT.EXE`, `MEM.EXE` | Windows 95, `C:\WINDOWS\COMMAND` | `local/dos/win95/` |
| `APPS.INF` | Windows 95's list of the DOS programs it knows, `C:\WINDOWS\INF` | `local/dos/win95/APPS.INF` |
| `DOSPRMPT.PIF`, `MSDOSPRM.PIF` | Windows 95's program information files for its MS-DOS Prompt: `C:\WINDOWS\DOSPRMPT.PIF`, and the Start menu's `MS-DOS Prompt.pif` | `local/dos/win95/` |
| `DOS4GW.EXE` | DOS/4GW 1.97, a DOS extender, from the Open Watcom snapshot (`binw/dos4gw.exe`) | `local/dos/extenders/DOS4GW.EXE` |
| `WINMINE.EXE`, `SOL.EXE`, `FREECELL.EXE` | Windows 95, `C:\WINDOWS` (16-bit) | `local/apps/` |
| `CARDS.DLL` | Windows 95, `C:\WINDOWS\SYSTEM` (16-bit) | `local/w16/w95/CARDS.DLL` |
| `WINMINE.EXE`, `FREECELL.EXE`, `SOL.EXE`, `CARDS.DLL` | Windows NT 4.0, `C:\WINNT\SYSTEM32` | `local/apps/nt4/` |
| `PINBALL.EXE` and the 66 files beside it (the table and its picture, its font, two songs, 60 sounds, `wavemix.inf`) | Windows NT 4.0's 3D Pinball, `C:\Program Files\Windows NT\Pinball` | `local/apps/nt4/pinball/` |
| `winrar200.exe` | WinRAR 2.00's installer (RARLAB, 1996) | `local/apps/archivers/dl/winrar200.exe` |
| `setup.exe`, `_setup.dll` and the files beside them | Acrobat Reader 3.01's installer (Adobe, 1996), unpacked from `acrobat3.exe` | `local/w16/acro3/carve/` |
| `_INS0432._MP` | its 32-bit engine, unpacked from `_inst32i.ex_` | `local/w16/acro3/inst32i/` |
| `acrobat3.exe` | Acrobat Reader 3.01's self-extracting download (Adobe, 1996) | `local/misc-windows-programs/dl/acrobat3.exe` |
| what its install left on Windows 95: its files, keys and values listed, its three shortcuts and `ACROREAD.INI` | a run of that installer on the project's own Windows 95 | `local/w16/acro3/m1/` |
| `C01ML.EXE` and 13 more, listed in `cmake/HistoricalBinaries.cmake` | W95T programs that Visual C++ 2.0 linked with its C runtime, which is Microsoft's. A rebuild differs in its time stamp, so only a copy of the captured files will do. Nobody but the project has one, so everywhere else their tests are left out | `local/apps/w95t/` |

Windows NT 4.0's Minesweeper, FreeCell and Solitaire also need Windows 95's
`MSVCRT40.DLL`. It is given to them under the name they import, `MSVCRT.DLL`.
Windows 95's own `COMCTL32.DLL` (4.70) is loaded unchanged by the tests of the
common controls, and its `MSVCRT20.DLL` by the test of C03MD, a W95T program
built against that C runtime. Windows 95's Task Manager, `TASKMAN.EXE`, and its
Registry Editor, `REGEDIT.EXE`, run unchanged with that `COMCTL32.DLL`, which
they import. Windows 95's Paint, `MSPAINT.EXE`, runs unchanged with the four
DLLs of MFC 3.0 it was built with and that `MSVCRT20.DLL`; of the OLE DLLs and
`WINSPOOL.DRV` it reaches through them, `OLEDLG.DLL` is Windows 95's and the
others are Forever95's own (`programs/`; configuring with
`-DFOREVER95_OWN_OLEDLG=ON` gives the MFC programs Forever95's `OLEDLG.DLL`
too). Windows 95's WordPad, `WORDPAD.EXE`, runs unchanged over those and
Windows 95's rich edit control, `RICHED32.DLL`. Windows 95's MS-DOS Editor,
`EDIT.COM`, with its help, and its `MORE.COM` and `CHOICE.COM` run unchanged in
Forever95's own DOS host.

WinRAR 2.00's installer, `c:\setup\winrar20.exe` in the Run box of the shell's
image, installs WinRAR into `C:\WinRAR`. Acrobat Reader 3.01's self-extracting
installer, `acrobat3.exe`, installs Acrobat Reader into `C:\Acrobat3\Reader`
there, with its uninstaller and Start menu shortcuts, and shows its README in
WordPad through Windows 95's Write, `WRITE.EXE`, and its converter,
`WRITE32.WPC`.

Names are upper case but the installers', which keep the names they are
distributed under. Take only the files you need: the shell's image carries each
program whose files are present.

**From the files**, copy them to the places above.

**From a raw disk image**, mtools reads the files without mounting it. The
offset is the partition's first sector times 512: `fdisk -l <image>` shows
it, and 32256 is sector 63, the usual one.

```sh
. ./tools/env.sh
export MTOOLS_SKIP_CHECK=1
mkdir -p local/sys local/apps/nt4 local/dos/win95 local/dos/extenders local/w16/w95 \
    local/wordpad-survey local/net/win95

W95=win95.img@@32256
mcopy -n -i $W95 ::/WINDOWS/CALC.EXE ::/WINDOWS/NOTEPAD.EXE local/
mcopy -n -i $W95 ::/WINDOWS/SYSTEM/MSVCRT40.DLL ::/WINDOWS/SYSTEM/COMCTL32.DLL local/sys/
mcopy -n -i $W95 ::/WINDOWS/SYSTEM/MSVCRT20.DLL ::/WINDOWS/SYSTEM/MSACM32.DLL local/sys/
mcopy -n -i $W95 ::/WINDOWS/TASKMAN.EXE ::/WINDOWS/REGEDIT.EXE ::/WINDOWS/WINMINE.EXE local/apps/
mcopy -n -i $W95 ::/WINDOWS/SOL.EXE ::/WINDOWS/FREECELL.EXE local/apps/
mcopy -n -i $W95 ::/WINDOWS/SYSTEM/CARDS.DLL local/w16/w95/
mcopy -n -i $W95 "::/Program Files/Accessories/MSPAINT.EXE" local/apps/
for f in MFC30.DLL MFCO30.DLL MFCANS32.DLL MFCUIA32.DLL OLEDLG.DLL RICHED32.DLL; do
    mcopy -n -i $W95 ::/WINDOWS/SYSTEM/$f local/sys/
done
for f in PING.EXE TRACERT.EXE FTP.EXE TELNET.EXE SYSTEM/CRTDLL.DLL; do
    mcopy -n -i $W95 ::/WINDOWS/$f local/net/win95/
done
mcopy -n -i $W95 "::/Program Files/Accessories/WORDPAD.EXE" local/apps/
mcopy -n -i $W95 ::/WINDOWS/WRITE.EXE local/apps/
mcopy -n -i $W95 "::/Program Files/Accessories/WRITE32.WPC" local/wordpad-survey/
for f in EDIT.COM EDIT.HLP MORE.COM CHOICE.COM ATTRIB.EXE FIND.EXE SORT.EXE MEM.EXE; do
    mcopy -n -i $W95 ::/WINDOWS/COMMAND/$f local/dos/win95/
done
mcopy -n -i $W95 ::/WINDOWS/COMMAND.COM local/dos/win95/
mcopy -n -i $W95 ::/WINDOWS/INF/APPS.INF local/dos/win95/
mcopy -n -i $W95 ::/WINDOWS/DOSPRMPT.PIF local/dos/win95/
mcopy -n -i $W95 "::/WINDOWS/Start Menu/Programs/MS-DOS Prompt.pif" local/dos/win95/MSDOSPRM.PIF

NT4=winnt4.img@@32256
for f in WINMINE.EXE FREECELL.EXE SOL.EXE CARDS.DLL; do
    mcopy -n -i $NT4 ::/WINNT/SYSTEM32/$f local/apps/nt4/
done
mkdir -p local/apps/nt4/pinball
mcopy -n -i $NT4 "::/Program Files/Windows NT/Pinball/*" local/apps/nt4/pinball/

xzcat opt/.cache-tools/ow-snapshot-*.tar.xz | tar -x -O ./binw/dos4gw.exe \
    > local/dos/extenders/DOS4GW.EXE
```

These are the versions it is tested with (Windows 95 OSR2; Windows NT 4.0 with
Service Pack 1, whose games are version 4.0.1371.1).
Others may work, but nothing checks them:

```
b064b0ac430264eff7b79b91e743bcd36d7b3707857f5bcdc4db146911dd0e28  CALC.EXE
6bcd5e9cbe1605fa2f36ad0f5a6d65bff016c52806afa44adde7d0932839b324  NOTEPAD.EXE
cab2e499b7ca8b3afc1901b6647dc39f5f98d33a100d10e14db72363e8c37997  MSVCRT40.DLL
414ad041beda71f38aadf843b18e994d2a5c1f18d606be4a40c893f971896dca  COMCTL32.DLL
4b3b86420b99341d00b2e55c6273f54e40595978c0c671c8d2f9430a075634ee  MSVCRT20.DLL
3bd6d97b7df988e52fccc0e66cabeb16b6c84cbbe1bcf6fd935ca0109d926b63  TASKMAN.EXE
a8411f1d924e7535ae4fffe7aec05947439c0c64653044e03131f29a3e666ade  REGEDIT.EXE
d452118c4b95b556288780dbf33ca3291c481429f863ccdb83b1dd5b8c6511dc  PING.EXE
332f4933a1813622f345ab7d88cf02cac67f95f0d1f855047ce8ddfe4d50d3ca  TRACERT.EXE
a60c3b6d45aa1bae4fc9aa337b4800f25585d9f3e1fad1537dd2cd29583a1b90  FTP.EXE
4928c52d34b68b217fa8350edf641a13d9e54c2d8af2ad6295c161742e8de037  TELNET.EXE
f5e7e09f5447dc8acbbde006917e17b9e6f7c72582be03efb504f004f2df35dc  CRTDLL.DLL
86fc83f836b745566df3c509b7210f1201e2b6bb2e09367260e7cdc800186d55  MSPAINT.EXE
8b40dd7bb91ca280e90f9097697b0f93c4c1b732caeec9bb10e7d3a888a3d876  setup.exe
4a727815c5e1a2089782775e3c4e3ae54c5723c2a449326509ec839cfc2b7367  _setup.dll
9ff22ae7fea54e0e7de343f2bff19be929dba14d6db6d25016d50796774167fe  _INS0432._MP
2f68e82de117a3d0d81baab111fc56213a61c230416a2c5d33143f1eea4c5ea3  acrobat3.exe
4adcdda8035a13b8a942c8d6d65709707e1c36033006c25b7352ff0f9cbe9d82  MFC30.DLL
51f197a23106b3ebac9c3f1d08336dde95b1280ee571b412338fc5efdffe99ed  MFCO30.DLL
5f996964faa7fa750b07f32c11f40546a2d9130d82cdfcb3b3d5455017b88685  MFCANS32.DLL
8a6ba8b4eb27f3f4072ce8b98718597700c8843921886a0d18e4746ed1f5e37d  MFCUIA32.DLL
df573d03764e85f4ebc138e26599b7619eeb7515b8f05ef4ff4a630257632ef4  OLEDLG.DLL
75d4bf611b107df98b7ee3d15755e0b5baa10534fb5e2ac2babed05c608193ea  WORDPAD.EXE
73d1bc415994d52c0b0f6f98f7571ac83a624b466093f730fdd80ef2020819bd  RICHED32.DLL
ec63a85030c60716acdcf060abfaa95a6a3528631622fa60e7d17fbea2f751f9  MFC42.DLL
df9f2aab7f7119f214c5d743d961fde4bf324f19011fbbb7e9cf666856fba0ba  MSVCRT.DLL
c711bca1e7329f26abdcf0e3c055d2f9689c504aeef262bd1fb8bc95017cf751  MSACM32.DLL
760ae344e6f63ca2efde3fb6151d127003fbe0819e85fed0b218d8c813463aa2  WRITE.EXE
564345bc94f6e3e7868cbc87b12a4e6f81c5fbf774f4948d1569b3811331bbf6  WRITE32.WPC
68047c8ede4ee93cf704bdcc5d97caa3d5a5a787726d87cb39d4db9f25fa67a8  EDIT.COM
c672beda6681a6f1f702ba8e8d902f4a56137c989fac405c3ce95bbb982084e9  EDIT.HLP
5e0cf6a1a6dd8f78446d5ac7f98c290d8a3a9cbda7db46bdb028cdf675145104  MORE.COM
90905c80ad0ebb995ed42ec0b19672ec25a319f0fb400d697e87215f7002aec2  CHOICE.COM
3b3efe7df903c8c02105b09c81fa57717765f4297abf937f3da22acb2413b94e  ATTRIB.EXE
b4ba73da07374d504c426098566f4fc559580c84ae2465a827de57df4e23fddd  COMMAND.COM
0487ee5d173a3fe61f64698ea85c7f300d5ab1e555cbb64d74dd46ce32213239  FIND.EXE
29572db547712dc1b4150f989e97ea808c8468bd068d1f825a6962557e6abd4b  SORT.EXE
eecdd269787f0a390131fdfa8959dc709debbec11fa7fbde53e8fc24e0025001  MEM.EXE
8b7a77c497dd2227a654e020364791f2f3624d099117c92193bb5abfde3c332a  APPS.INF
2672bb61b14d91e5ea6a07e7c2457b5218b60f0954665b13f5f86080ae608ac6  DOSPRMPT.PIF
81a729e6e2880423729bf0d828300f55f64203a34ff7eeb1af8e12777e03b291  MSDOSPRM.PIF
b8265123ac8a189637448618409ef3ecd2e9f3e1a47062c685a02240f688dec1  DOS4GW.EXE
aa265efd40fe8ebfa74aa9fa216d1de759acb959948ceb25326f5ab33f3ccc99  winrar200.exe
2bf854d0e50d13f4cb8b28be2f44a7888d376e6bf49e50be53eb3cf764c3a3dc  apps/WINMINE.EXE
c893af023528f919c67c7831d12e669837149c8ee3516b1bdd1b35d8998a114e  apps/SOL.EXE
6255c8a6ff94e6b0227b0254a338588360b23b7035ad057a9caec35ed9d54995  apps/FREECELL.EXE
07ed76ebed79520a92e2a2ad5dfdbb230929322e75ef85b053ff54d5a8be6a02  w16/w95/CARDS.DLL
cdee67d4fa86aa54fec0d15f48534b163986b522e0cb825995abedd085bccf9f  WINMINE.EXE
1ce59d35ba547c1f42b941edb5ddb6d7a4370e6ab0dd98ae23a1d983f87eb8b0  FREECELL.EXE
86d0c761f18af4f537d8af9b782c6114c62053251fef8cf01ef48d023646e428  SOL.EXE
7b11db2e994b4a548d8e2e9420d2a9e62bab3838dff413f5c1675d422128d372  CARDS.DLL
48832d7dcabaf04e2735390dfeb4f0ee3e706bbbcadeb0d04e8d8bc1a73a7928  apps/nt4/pinball/PINBALL.EXE
de81e783d7d1e668feaab7d67a9e4e09dab5c1661fd2dd59cb86da99885ba24e  apps/nt4/pinball/PINBALL.DAT
```

COMCTL32.DLL, MSVCRT20.DLL, TASKMAN.EXE, REGEDIT.EXE, the four network programs and
CRTDLL.DLL, MSPAINT.EXE, the four MFC DLLs,
OLEDLG.DLL, WORDPAD.EXE, RICHED32.DLL, MFC42.DLL, MSVCRT.DLL, MSACM32.DLL, the DOS files,
winrar200.exe and Windows 95's 16-bit games and CARDS.DLL are the exceptions:
their tests are held to those bytes, and with any others configuring warns and
leaves them out.

### 3. Build the bootable images

```sh
. ./tools/env.sh
cmake --preset dev-gui
cmake --build build-dev-gui --target tests/hand.shell.iso tests/hand.shell.img
```

The default build leaves the bootable images out; `cmake --build build-dev-gui --target
hand-images` makes every one the tree knows at once: `hand.shell`, and those the screenshot tests
boot.

`hand.shell.iso` holds GRUB, the Forever95 kernel, `INIT.EXE` and `SHELL.EXE`. Init is the first
program to run: it shows the kernel's log in a console window titled Forever95, and starts the
program that `SYSTEM.INI`'s `[boot] shell=` names. The word `messages` on the kernel's command line
asks for that console; without it, as in the releases, init shows a small window with the step it is
at, where Esc opens the console. The image carries a C: drive, a FAT32 disk,
which init mounts before it starts the program and unmounts when you shut down; if it cannot mount
it, it asks in a dialog box whether to try again, to go on without it, or to shut down. Beside the
ISO the build writes the same disk as a file of its own, `hand.shell.img`, of 64 MiB: attached as
the machine's first IDE disk, it is C:, and what the programs write to it is there at the next
boot: their files, their INI files, and the registry, which init keeps in `C:\WINDOWS` as
`SYSTEM.REG` and `USER.REG`. Without it, C: is the image's own copy of the disk, served from
memory, and every boot starts from that copy again. The build writes the `.img` again whenever its
disk changes: keep the copy you use elsewhere, as you would the ISO.
`hand.shell` carries every program of `local/` that was found but Windows NT 4.0's Minesweeper,
FreeCell and Solitaire, with `SHELL.EXE`, Forever95's own shell (`programs/`), in place of a
program: a taskbar that stays above every window, with a Start menu that starts them, each shown
with its own icon, a button for each window, which brings it to the front, minimizes it when it is
in front and restores it when it is minimized, and a clock.

My Computer on its desktop opens folder windows as Windows 95's Explorer shows them, one a folder:
the drives, then each folder in its own window, with its toolbar, status bar and four views, which
opens a folder in its window and anything else as Windows does, a text file with Notepad, makes,
renames and deletes folders and files, keeps up with the disk, and remembers each window's place
and view; deleted files go to the Recycle Bin, whose window restores them or empties it.

The image's programs are not boot modules: they are files on C:, each in a folder as Windows 95
keeps them, Calculator, Notepad and Windows 95's own 16-bit games in `C:\WINDOWS` (FreeCell's
`CARDS.DLL` in `C:\WINDOWS\SYSTEM`), Windows NT 4.0's 3D Pinball in `C:\Program Files\Windows
NT\Pinball` with its shortcut among the games, GALLERY, the test suite's gallery of the common
controls, in `C:\GALLERY` with `COMCTL32.DLL` in `C:\WINDOWS\SYSTEM`, and they start from there,
from the Start menu or from their folders' windows.

Windows 95's Task Manager, `TASKMAN.EXE`, is in `C:\WINDOWS`, started by typing `taskman` in the
Start menu's Run box: it lists the windows, and cascades, tiles, arranges, minimizes and switches
to them, opens the Run box, and from its File menu's Shutdown Windows ends the session as Windows
95 does: shut down, restart, or close every program and start the shell again. Windows 95's
Registry Editor, `REGEDIT.EXE`, is there too, started by typing `regedit`: it shows and edits the
registry, exports and imports `.REG` files through Forever95's own Open and Save boxes, and finds,
as Windows 95 does with no network, no computer to connect to and no printer to print on.

Display Properties is Forever95's own, `DESK.CPL` in `C:\WINDOWS\SYSTEM` opened by `CONTROL.EXE` in
`C:\WINDOWS`: the desktop's context menu, Properties, or Start, Settings, Control Panel, which
opens a folder of the applets, then Display, open it at its four pages. Background puts a pattern
from `C:\WINDOWS\CONTROL.INI` or a wallpaper on the desktop, tiled or centred, and Settings changes
the screen's size to any the display card lists, which Forever95 keeps if you say so within 15
seconds and puts back otherwise; Screen Saver and Appearance are there, grayed. It runs over
Windows 95's `COMCTL32.DLL` when `local/` has it, and over Forever95's own, in `C:\WINDOWS\SYSTEM`,
otherwise.

Paint is in `C:\Program Files\Accessories`, as Windows 95 installs it, with its MFC DLLs in
`C:\WINDOWS\SYSTEM`, and in the Start menu's Accessories beside Calculator and Notepad; WordPad is
there too, beside it.

A DOS program runs there as well: typed in the Run box, `c:\dos\hello.com` or `c:\dos\hello.exe`
runs in Forever95's own DOS host, `DOSHOST.EXE` in `C:\WINDOWS\SYSTEM`, in a console window of its
own, which stays titled "Finished - hello" once the program has printed its line, as Windows 95's
did, until you close it.

A 16-bit Windows program runs there too: `c:\win16\hello.exe`, typed in the Run box, runs in
Forever95's own Win16 host, `W16HOST.EXE` in `C:\WINDOWS\SYSTEM`, and says "Hello, world!" in a box
of its own; `c:\win16\demo.exe` opens a 16-bit window with its own icon and menu, paints in it,
counts the seconds and shows its About box; `c:\win16\faults.exe` has a button for each fault that
Windows 95 answers in a way of its own for a 16-bit program, and shows its boxes: the white one
that asks before ending the program, the one that ends it, and System Error for a file in use.

With Acrobat Reader 3.01's `acrobat3.exe` in `local/`, it is in `C:\SETUP`: `c:\setup\acrobat3.exe`
in the Run box installs Acrobat Reader from its first box to its last (Alt+Y accepts its licence),
shows its README in WordPad at Finish, and leaves its shortcuts in Start, Programs, Adobe Acrobat.
The install needs the image's own disk (`-drive`): the RAM disk keeps too little for it.

Windows 95's MS-DOS Editor is in `C:\WINDOWS\COMMAND`, where Windows 95 keeps it, with MORE and
CHOICE: `c:\windows\command\edit.com c:\notes.txt` in the Run box opens it in a window of its own,
to type, use its menus with Alt and save. The window is titled "MS-DOS Editor", and File, Exit
closes it: the DOS host knows the editor from `C:\WINDOWS\INF\APPS.INF`, Windows 95's list of DOS
programs when `local/` has it and Forever95's own short one (`programs/vmhost/APPS.INF`) otherwise,
and takes a program's settings from its `.PIF` file where it finds one.

Start, Programs, MS-DOS Prompt opens `COMMAND.COM` in a window of that name, at `C:\WINDOWS>`:
Windows 95's when `local/` has it, with FIND and SORT beside the editor, and otherwise FreeDOS's,
FreeCOM, out of the package `tools/bootstrap-tools.sh` fetches; `exit` closes the window. A batch
file runs through it from the Run box or a folder window, as `c:\dos\hello.bat` does, and so does a
`.PIF`, the program it names started with its settings.

A DOS program's window opens in Windows 95's size, 492 by 259 pixels on a screen of 640 by 480; the
list in its toolbar chooses the text's size, and under Auto the window's size chooses it. Closing
the window of a DOS program that still runs asks first. A DOS program that draws has the whole
screen, as on Windows 95. Alt+Enter puts its picture in such a window and back, and Ctrl+Esc or
Alt+Tab leaves it as an icon on the taskbar; a VESA mode's picture is shown on the whole screen
alone, and its window says so.

Each program or DLL started from a drive is named in the kernel's log, which init's console window
shows, as a `LOADED:` line with its path. Shut Down, at the bottom of the Start menu, asks whether
to shut the machine down, to restart it, to restart it in MS-DOS mode, or to close every program
and start again; should the shell end by itself, init asks what to do.

The image's start list has Forever95's driver for a Sound Blaster 16 and its audio server, and init
starts `MMTASK.EXE`, beside `WINMM.DLL` in `C:\WINDOWS\SYSTEM`, once the shell is up: it plays the
sounds the registry's sound scheme names, at the start, at Shut Down, and when a program beeps or
shows a message box. The scheme is Forever95's own, Glass, whose seven sounds
`tools/make_sounds.py` makes at every build, in `C:\WINDOWS\MEDIA`. The card's FM chip has a driver
of its own, and `WINMM.DLL` plays a program's MIDI files on it with Freedoom's instruments
(`third_party/freedoom-genmidi/`). With no card in the machine the image is silent.

Run `cmake --preset dev-gui` again after adding files to `local/`. A target that does not exist
means its files were not found.

`make release-qemu` makes `release/qemu/` in the build tree, `build-test-gui` where there is one and
`build-dev-gui` otherwise: Forever95 booted straight into one program, with no
desktop, the program given to its `run-qemu.sh` or `run-kvm.sh` as its `.EXE` or `.COM` file, or
as a folder that holds it and the DLLs it loads. `boot/` holds the kernel and everything such a
boot needs, Forever95's own DLLs and the hosts of DOS and 16-bit programs among them, and `c.img`
a blank C:, which no run writes. Its `README.txt` says how:

```sh
build-dev-gui/release/qemu/run-kvm.sh local/CALC.EXE
build-dev-gui/release/qemu/run-qemu.sh my-program/ -- /argument
```

`make release-live` makes `release/live/`: `forever95-live.iso`, Forever95 started from its own
CD with only Forever95's own programs, its C: in memory, which touches no hard disk; nothing on it
comes from `local/`, so it may be published. `run-qemu.sh` and `run-kvm.sh` beside it start a PC
with no hard disk that boots it, and Start, Programs holds its demos: a DirectDraw one, two 16-bit
Windows ones and a DOS one, and the MS-DOS Prompt with FreeDOS's `COMMAND.COM`, whose package is
on the CD with its sources. A program brought on another CD (`--cd FILE`) finds Forever95's DLLs
in `C:\WINDOWS\SYSTEM`.

`make release-preinstalled-assets` makes `release/preinstalled-assets/`: the desktop machine with
every program of `local/` that `hand.shell` carries installed in its folders on a C: of 512 MiB
(`c.img`), and the CD it starts from (`forever95.iso`). It holds Microsoft's files: keep it to
yourself. Its `C:\WINDOWS\SYSTEM` also has `MFC42.DLL` and `MSVCRT.DLL`, which Windows 95 lacks
and many programs of its last years count on, their installers included, and Windows 95's own
`MSACM32.DLL`, through which music players play WAV files.
No run writes its C:; `run-qemu.sh --d FILE` attaches a disk of your own as D:, raw or
qcow2, which keeps what is installed on it from run to run and from one release to the next. When
D: holds a `FOREVER95` folder, Forever95 keeps the registry there instead of in `C:\WINDOWS`, so the
programs installed on D: keep their settings, and the shell starts what the registry's `Run` keys
name as it comes up, as Explorer does: a batch file there can put back what an installer left in
`C:\WINDOWS\SYSTEM`.

The machines of the releases have a network card, an RTL8139, on a network that QEMU makes
for each alone: from inside it reaches what the host does, and nobody reaches it. Forever95 gets an
address there by DHCP as it starts and says in its log which; where no server answers it picks one
of its own in 169.254, as Windows 98 does. A PC that Setup installs has the same, with nothing asked.
Programs use it through `WSOCK32.DLL`, Winsock 1.1's as Windows 95 has it: names, connections,
datagrams and window messages about them; and through `ICMP.DLL`, which `PING.EXE` calls.
`--no-network` leaves the card out; the first program that asks for a socket there gets a network of
the machine with itself alone.

The releases' scripts open QEMU's SDL window where it has one, because its usual one, GTK's, stands
still while a sound plays; a `-display` of your own goes first.

`F95.COM`, Forever95's own DOS command, starts Forever95 from DOS as `WIN.COM` started Windows
95: Setup (below) puts it at the end of a DOS machine's `AUTOEXEC.BAT`. Shut Down's "Restart
this computer in MS-DOS mode" restarts the machine into DOS's prompt, and `exit` there starts
Forever95 again. With Windows 95's own MS-DOS 7.1, which `tools/msdos-files.sh win95.img` takes
into `local/msdos`, its `IO.SYS` starts `C:\WINDOWS\WIN.COM`, which is F95 too, as it started
Windows 95; F8, pressed as it starts, gives its startup menu, whose "Command prompt only" stops at
DOS's prompt, where `f95` starts Forever95. The tests start Forever95 from both DOSes.

The releases are folders of the tree's `release/`, each something to run and use: `make
releases` at the repository's root makes them all, `make release-<name>` one (or `cmake --build
<tree> --target release-<name>`). They are made only from `main`'s tip with nothing
uncommitted; with `FOREVER95_RELEASE_UNCHECKED=1` in the environment, from any state of the tree,
a source archive's included. The default build makes none of them. `make release-setup` makes
`release/setup/`: `forever95-setup.iso`, Forever95's Setup CD; `machine-empty.img`, an empty hard
disk to install it on, and `machine-freedos.img`, a FreeDOS machine with a CD driver and nothing
of Forever95's; and `run-qemu.sh` and `run-kvm.sh`, which start the first in QEMU with the CD in
its drive, or with `--freedos` the second, the machine's disk never written, so every start is a
clean PC. Its `README.txt` says how.

A PC with nothing on its hard disk starts from the CD: Setup's wizard makes one partition of the
disk, formats it, and installs FreeDOS, with the groups of its packages left chosen, and Forever95,
then restarts the PC from its hard disk. A disk with one FAT partition and no system keeps its
files; any other disk is left as it is, and the wizard says why.

On a PC that runs DOS, as the FreeDOS machine does, `d:\setup` at its prompt runs Setup's DOS
stage: it copies Forever95 to `C:\WINDOWS`,
keeping in `C:\F95OLD` what it replaces, makes Forever95 the machine's start and starts it.
Forever95's first start shows Setup's wizard, which takes Windows 95's programs that Forever95
runs from a Windows source, if there is one, makes their Start menu shortcuts, and restarts the
machine into Forever95. A Windows 95 CD is one: put it in a CD-ROM drive before the wizard comes
(`run-qemu.sh --cd FILE` puts one in the second drive), and Forever95 reads its `WIN95` folder
itself (a copy of that folder in `C:\WIN95` is taken first, as an OEM's machine has it).
`tools/win95-cabinets.sh --cd win95.img` takes a Windows 95 disk image's CD cabinets into
`local/f95/win95cd`, from which the build makes a Windows 95 CD for the local tests;
`tools/win95-machine.sh win95.img` takes its `C:\WINDOWS` and `C:\Program Files` into
`local/f95/win95machine`, from which the local tests make a Windows 95 machine at MS-DOS mode's
prompt for Setup to take over. Both folders, and what is made from them, hold Microsoft's files:
keep them to yourself. Nothing in a release comes from `local/`.

A PC with no DOS that cannot start from a CD takes DOS from a boot floppy first, as the CD's
`INSTALL.TXT` says: FDISK,
FORMAT (and SYS, for FreeDOS), the CD copied into `C:\F95SETUP`, then `C:\F95SETUP\SETUP` from the
hard disk. To try it in QEMU, give it a blank disk of your own (`truncate -s 256M blank.img`) and
a boot floppy of your own: FreeDOS's (its 1.4 Floppy Edition, `FD14-FloppyEdition.zip`, starts its
own installer; leave it for a prompt) or a Windows 95 or 98 startup disk.

### 4. Run the tests

```sh
cmake --preset test-serial && cmake --build --preset test-serial
ctest --test-dir build-test-serial -j8 --output-on-failure
cmake --preset test-gui && cmake --build --preset test-gui
ctest --test-dir build-test-gui -j8 --output-on-failure
```

The first pair is Forever95 on a serial line, the second the one with windows. Most of the tests
start it in QEMU, each for a few seconds, and none needs a display, root or KVM. A test whose
programs are not in `local/` is left out as the tree is configured: without that folder there are
about 1,000 tests in the first tree and 2,000 in the second, and all of them are to pass. With
`FOREVER95_SKIP_IDLE=1` in the environment, `ctest -L skips_idle` runs those that mostly wait in a
quarter of their time. `ctest -N` lists the tests, `-R` takes some by their names, and a test's log
and its QEMU command are in the tree's `tests/logs/`.

`host.engine_recorded` holds the processor that is to run DOS and Windows programs where there is no
x86 to what an Intel 386 did with 106,776 single instructions. The results are SingleStepTests'
and in the public domain, but too large for this repository. This fetches them once, some 38 MB, and
the next configuration finds them:

```sh
python3 tools/real386_cases.py local/real386/cases.bin
```

A third tree runs those programs on that processor, inside Forever95: the DOSHOST.EXE and W16HOST.EXE
on its disks and CDs are the second ones, which go on an engine instead of the PC's own processor, and its
tests boot second kernels, which have one for the code of every Win32 program. Its DDRAW.DLL is a second
one too, which has the pixels moved by the PC. So the same tests say there whether the two processors
agree: DOS's, 16-bit Windows', Notepad's and the W95T programs', some 600 in all, in about ten minutes.
Without the `-R` below every other test runs as well, but for the seven that `tests/engine/left_out.cmake`
names, each with its reason. The tree is for tests alone and makes no release; in the others only the
`run.engine_*` tests have those programs and that kernel.

```sh
cmake --preset test-gui-engine && cmake --build --preset test-gui-engine
ctest --test-dir build-test-gui-engine -j8 --output-on-failure -R '\.(dos|dpmi|w16|notepad)_|^w95t\.'
```

### 5. Run one

```sh
qemu-system-i386 -cdrom build-dev-gui/tests/hand.shell.iso \
    -drive file=build-dev-gui/tests/hand.shell.img,format=raw,if=ide,index=0 -boot d \
    -m 64 -vga std -serial stdio -no-reboot
```

Without the `-drive` and `-boot d`, the image boots with its own copy of C:, and nothing written
to it outlives the boot.

The screen's mode is Forever95's own: GRUB's picture shows until the display driver, which runs
as a component, sets 640x480 through the card's VBE BIOS, at the deepest of 32, 24, 16 and 15
bits the card has, and draws the desktop in it. `-vga cirrus` works as well as `-vga std`; on
Cirrus the desktop is shown in 24 bits. The serial log says which mode it took.

To give `hand.shell` its Sound Blaster 16, at 220h, IRQ 5 and DMA 1 and 5 as QEMU has it, and the
card's FM chip, which is a device of its own in QEMU, played through the host's sound server, add

```sh
    -audiodev pa,id=snd0 -device sb16,audiodev=snd0 -device adlib,audiodev=snd0
```

with `pipewire` or `alsa` in place of `pa` where PulseAudio is not there, and without the last
device where `qemu-system-i386 -device help` does not list `adlib`.

Where the PC has a sound card, a DOS program finds a Sound Blaster 16 at port 220h, interrupt 5 and
DMA channels 1 and 5, whatever the PC's own is set to, and `BLASTER` in its environment says so. A
program set to interrupt 7, as many of the first cards were, is heard there. Its effects are mixed
with every other program's sound. Its music goes to the PC's FM chip, which one program at a time
has. QEMU's is the first Sound Blaster's, of 9 voices: where a game's setup asks for its music's
card, choose AdLib or Sound Blaster, not Sound Blaster Pro or 16, whose chip has twice as many.

`hand.shell` has a CD-ROM drive as D:, the secondary channel's master, where `-cdrom` puts the
image's own ISO: My Computer shows D: by that disc's label and opens it as any drive. In QEMU's
monitor, `change ide1-cd0 <another>.iso` puts another disc in and `eject ide1-cd0` takes it out;
the next look at D: finds the change.

Setup's release starts its machine itself, with KVM or without:

```sh
build-dev-gui/release/setup/run-kvm.sh
build-dev-gui/release/setup/run-qemu.sh --cd win95.iso
```

A Windows 95 CD, if you have one, goes in the second CD-ROM drive with `--cd`, and any other
option goes to QEMU. On a blank disk of your own, the boot floppy goes in the floppy drive, and
the machine starts from it until you take it out, with `eject floppy0` in QEMU's monitor:

```sh
qemu-system-i386 -drive file=blank.img,format=raw,if=ide,index=0 \
    -drive file=boot.img,format=raw,if=floppy -cdrom build-dev-gui/release/setup/forever95-setup.iso \
    -boot order=ac -m 64 -vga std -serial stdio
```

Click in the window to give the mouse to the guest, and press Ctrl+Alt+G to
take it back. Start, Shut Down ends the session; once the machine has stopped,
close QEMU's window. The serial log in the terminal shows the kernel's
progress: once the shell is up, it says `RUN: waiting for input`.

If QEMU stops before booting with "Only modules from the same build can be
loaded", it is loading display or audio modules from another QEMU build. Use
the QEMU in `opt/tools` with an empty `QEMU_MODULE_DIR`, `-audio none` and
`-display none -vnc 127.0.0.1:5`, then connect a VNC viewer to
`127.0.0.1:5905`.

### Windows 95's own pictures and fonts (optional)

By default Forever95 draws with its own icons and cursors and with Wine's
fonts, drawn to the widths of Windows 95's, the console window with its own toolbar
pictures, and the shell's desktop, Start button and Start menu with their
own pictures and banner. A local build can use Windows 95's own instead,
taken from a Windows 95 disk image into `local/win95`:

```sh
tools/win95-assets.sh win95.img
cmake --preset dev-gui-win95
cmake --build build-dev-gui-win95 --target tests/hand.shell.iso
```

Images built this way contain Microsoft's files. Keep them to yourself. Of
the releases, such a tree makes `preinstalled-assets` alone, and refuses the
three that are meant to be shared.

## Trying the network

`tools/net-try.sh` runs three small Windows programs of ours in a machine in QEMU with no window. In a
tree that is configured (`cmake --preset test-serial` makes one) it builds what it needs at the first
try:

```sh
tools/net-try.sh ping 10.0.2.2        # asks this computer, as the machine sees it, for an answer
tools/net-try.sh fetch info.cern.ch   # looks the name up, asks the web server there for its page
tools/net-try.sh answer               # waits for calls: nc 127.0.0.1 2323 from another terminal
```

The first, `PING.EXE`, takes a name too, and Windows 95's options, which it lists when it is started
with nothing. A computer outside answers only where this one lets QEMU ping: on Linux, where
`sysctl net.ipv4.ping_group_range` shows a range that has one of your groups in it. The second,
`FETCH.EXE`, shows how the page begins. The third, `ANSWER.EXE`, greets whoever calls, several at the
same time if they like, and sends back what they type, until Ctrl+C. Every Forever95 disk has all
three in `C:\WINDOWS`, and the `qemu` release in `programs/`.

## Keeping NetBSD's network stack up to date

The TCP/IP stack is NetBSD's, and so is the code that reads the answers of
name servers: the files of its `netbsd-11` branch that this takes, unchanged,
are in `third_party/netbsd`, each pinned by its digest. To see whether NetBSD
has fixed anything in them since, and to take it:

```sh
python3 tools/netbsd_sync.py check     # a few seconds; lists what is newer, and then exits 1
python3 tools/netbsd_sync.py update    # takes it and writes the new digests; then build and test
```
