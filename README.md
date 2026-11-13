# Forever95

A small i386 kernel that boots and runs unmodified 32-bit Windows 95 programs:
it loads their PE32 images and answers their KERNEL32, USER32 and GDI32 calls.

## Running Windows programs on it

The repository holds no Microsoft files and never will. To run Windows 95's
Calculator and Notepad, or Windows NT 4.0's Minesweeper, FreeCell and
Solitaire, you supply them yourself, from a disk image or from an
installation. They go in `local/`, which git ignores.

### 1. Build the toolchain

First the host packages, here as Ubuntu names them:

```sh
sudo apt install build-essential curl flex bison m4 patch bzip2 xz-utils \
    cmake ninja-build python3
```

Then the toolchain. It is needed once per checkout, needs no root, and takes
about 40 minutes.
The scripts take QEMU, GRUB, xorriso and mtools from the Ubuntu archive. On
another distribution, set `SUITE=<ubuntu codename>`, or provide those tools
yourself.

```sh
./tools/build-cross-toolchain.sh   # i386-elf binutils and gcc into opt/cross
./tools/bootstrap-tools.sh         # qemu, grub, xorriso, mtools into opt/tools
```

### 2. Supply the programs

| File | Taken from | Put it at |
|---|---|---|
| `CALC.EXE` | Windows 95, `C:\WINDOWS` | `local/CALC.EXE` |
| `NOTEPAD.EXE` | Windows 95, `C:\WINDOWS` | `local/NOTEPAD.EXE` |
| `MSVCRT40.DLL` | Windows 95, `C:\WINDOWS\SYSTEM` | `local/sys/MSVCRT40.DLL` |
| `COMCTL32.DLL` | Windows 95, `C:\WINDOWS\SYSTEM` | `local/sys/COMCTL32.DLL` |
| `WINMINE.EXE`, `FREECELL.EXE`, `SOL.EXE`, `CARDS.DLL` | Windows NT 4.0, `C:\WINNT\SYSTEM32` | `local/apps/nt4/` |
| `C01ML.EXE` and 13 more, listed in `cmake/HistoricalBinaries.cmake` | W95T programs that Visual C++ 2.0 linked with its C runtime, which is Microsoft's. A rebuild differs in its time stamp, so only a copy of the captured files will do | `local/apps/w95t/` |

The three games also need Windows 95's `MSVCRT40.DLL`. It is given to them
under the name they import, `MSVCRT.DLL`. Windows 95's own `COMCTL32.DLL`
(4.70) is loaded unchanged by the tests of the common controls. Names are
upper case. Take only the files you need: an image is built for each program
whose files are present.

**From the files**, copy them to the places above.

**From a raw disk image**, mtools reads the files without mounting it. The
offset is the partition's first sector times 512: `fdisk -l <image>` shows
it, and 32256 is sector 63, the usual one.

```sh
. ./tools/env.sh
export MTOOLS_SKIP_CHECK=1
mkdir -p local/sys local/apps/nt4

W95=win95.img@@32256
mcopy -n -i $W95 ::/WINDOWS/CALC.EXE ::/WINDOWS/NOTEPAD.EXE local/
mcopy -n -i $W95 ::/WINDOWS/SYSTEM/MSVCRT40.DLL ::/WINDOWS/SYSTEM/COMCTL32.DLL local/sys/

NT4=winnt4.img@@32256
for f in WINMINE.EXE FREECELL.EXE SOL.EXE CARDS.DLL; do
    mcopy -n -i $NT4 ::/WINNT/SYSTEM32/$f local/apps/nt4/
done
```

These are the versions it is tested with (Windows 95 OSR2; Windows NT 4.0 with
Service Pack 1, whose games are version 4.0.1371.1).
Others may work, but nothing checks them:

```
b064b0ac430264eff7b79b91e743bcd36d7b3707857f5bcdc4db146911dd0e28  CALC.EXE
6bcd5e9cbe1605fa2f36ad0f5a6d65bff016c52806afa44adde7d0932839b324  NOTEPAD.EXE
cab2e499b7ca8b3afc1901b6647dc39f5f98d33a100d10e14db72363e8c37997  MSVCRT40.DLL
414ad041beda71f38aadf843b18e994d2a5c1f18d606be4a40c893f971896dca  COMCTL32.DLL
cdee67d4fa86aa54fec0d15f48534b163986b522e0cb825995abedd085bccf9f  WINMINE.EXE
1ce59d35ba547c1f42b941edb5ddb6d7a4370e6ab0dd98ae23a1d983f87eb8b0  FREECELL.EXE
86d0c761f18af4f537d8af9b782c6114c62053251fef8cf01ef48d023646e428  SOL.EXE
7b11db2e994b4a548d8e2e9420d2a9e62bab3838dff413f5c1675d422128d372  CARDS.DLL
```

COMCTL32.DLL is the exception: its tests are held to those bytes, and with any
others configuring warns and leaves them out.

### 3. Build the bootable images

```sh
. ./tools/env.sh
cmake --preset dev-gui
cmake --build build-dev-gui --target \
    tests/hand.calc.iso tests/hand.notepad.iso \
    tests/hand.winmine.iso tests/hand.freecell.iso tests/hand.solitaire.iso \
    tests/hand.gallery.iso tests/hand.console.iso tests/hand.shell.iso
```

Each ISO holds GRUB, the Forever95 kernel, `INIT.EXE`, and one program
together with the DLLs it needs. Init is the first program to run: it shows
the kernel's log in a console window titled Forever95, and starts the program
that `SYSTEM.INI`'s `[boot] shell=` names. Every image carries a C: drive, a FAT32 disk served
from memory, which init mounts before it starts the program and unmounts when you shut down; if
it cannot mount it, it asks in a dialog box whether to try again, to go on without it, or to shut
down. `hand.notepad` opens `C:\README.TXT` on it: change it and save it with File, Save, and the
change lasts until the machine is switched off. `hand.gallery` is a gallery of the
common controls, one of this project's own test programs, run with Windows 95's `COMCTL32.DLL`.
`hand.shell` carries all of those programs that were found at once, with `SHELL.EXE`, Forever95's
own shell (`programs/`), in place of a program: a taskbar that stays above every window, with a
Start menu that starts them, each shown with its own icon, a button for each window, which brings
it to the front, minimizes it when it is in front and restores it when it is minimized, and a
clock. The first item, Files, is `FILES.EXE`, Forever95's own file browser: it lists the drives,
then a folder at a time, opens a folder in its window and anything else as Windows does, a text
file with Notepad, and makes, renames and deletes folders and files. The image's programs are on
C: too, where Files shows them. Shut Down, at the bottom of the Start menu, ends the shell, and
init then asks as it does when a program ends.
`hand.console` needs nothing from `local/` and has no init: it runs one of
the project's console test programs, which echoes what is typed into its
console's window until a line starts with Ctrl+Z, with `CONSOLE.EXE`,
Forever95's own console window (`programs/`). Run `cmake --preset dev-gui` again after adding files to
`local/`. A target that does not exist means its files were not found.

### 4. Run one

```sh
qemu-system-i386 -cdrom build-dev-gui/tests/hand.winmine.iso \
    -m 64 -vga std -serial stdio -no-reboot
```

Click in the window to give the mouse to the guest, and press Ctrl+Alt+G to
take it back. When the program is closed, init says so in its window and
asks: press R there to start the program again, or S to shut down, which
halts the machine. Close QEMU's window to end. The serial log in the terminal shows the kernel's progress. Once the
program is up, it says `RUN: waiting for input`.

If QEMU stops before booting with "Only modules from the same build can be
loaded", it is loading display or audio modules from another QEMU build. Use
the QEMU in `opt/tools` with an empty `QEMU_MODULE_DIR`, `-audio none` and
`-display none -vnc 127.0.0.1:5`, then connect a VNC viewer to
`127.0.0.1:5905`.

### Windows 95's own pictures and fonts (optional)

By default Forever95 draws with its own icons and cursors and with Wine's
copies of the Windows 95 fonts, and the console window with its own toolbar
pictures. A local build can use Windows 95's own instead, taken from a
Windows 95 disk image into `local/win95`:

```sh
tools/win95-assets.sh win95.img
cmake --preset dev-gui-win95
cmake --build build-dev-gui-win95 --target tests/hand.notepad.iso
```

Images built this way contain Microsoft's files. Keep them to yourself.

## License

Apache-2.0 OR LGPL-2.1-or-later; see `LICENSE` and `LICENSES/`.
