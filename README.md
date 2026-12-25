# Forever95

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="branding/svg/forever95-on-paper.svg">
  <img src="branding/svg/forever95.svg" alt="The Forever95 ribbon" width="320">
</picture>

Forever95 is an operating system for DOS and classic Windows applications: a
modern reinterpretation of Windows 95, on a simple, modern architecture of its
own.

It runs them as they are: Windows 95's own programs, such as Paint and WordPad,
16-bit Windows programs and DOS programs, on a desktop that works like Windows
95's.

<p>
  <img src="docs/desktop.png" alt="Forever95's desktop with a folder window and a DOS prompt" width="49%">
  <img src="docs/start-menu.png" alt="Forever95's desktop with the Start menu open" width="49%">
</p>

## Try it

There are two CD images:

- **`forever95-live.iso`** starts straight into the desktop. It installs nothing
  and keeps nothing.
- **`forever95-setup.iso`** installs Forever95 on a hard disk, together with
  FreeDOS if the disk is empty.

Neither has any of Microsoft's programs on it. Setup can take Windows 95's own
from your Windows 95 CD.

With QEMU, start the live image like this:

```sh
qemu-system-i386 -m 128 -cdrom forever95-live.iso -nic user,model=rtl8139 \
    -device sb16
```

and Setup like this, on a new disk:

```sh
qemu-img create -f qcow2 forever95.qcow2 512M
qemu-system-i386 -m 128 -cdrom forever95-setup.iso -hda forever95.qcow2 \
    -nic user,model=rtl8139 -device sb16
```

If your computer has KVM, add `-accel kvm`: it is much faster. You can also use
the images with VirtualBox, or install Forever95 on a real PC.

## How it differs from Windows 95

Windows 95 starts from MS-DOS, keeps a good deal of 16-bit code inside, and runs
its drivers in the kernel. Forever95 is a system of its own, and works in
another way:

- **A small 32-bit kernel** loads each program unchanged and answers its Windows
  calls itself. There is no DOS and no 16-bit Windows beneath it.
- **The drivers are outside the kernel.** Disks, sound, the display and the
  network each have a process of their own, and so have the file systems. They
  are Forever95's own drivers, built after the model of
  [sDDF](https://github.com/au-ts/sddf), the seL4 Device Driver Framework; those
  for sound and the network use its interfaces.
- **The network stack is NetBSD's,** unchanged, in a process too.
- **16-bit and DOS programs run apart,** each in a process of its own.

[BUILDING.md](BUILDING.md) says how to build it.

## License

Forever95 is under the GNU Lesser General Public License, version 2.1 or later
(LGPL-2.1-or-later), but for Setup's program, `F95SETUP.EXE`, which is under
version 2.1 alone. Most of the files may also be used under the Apache License
2.0: `LICENSE` says which, and the texts are in `LICENSES/`. What is in
`third_party/` has its authors' own licences, which each folder names.

The network stack is NetBSD's. This product includes software developed by the
University of California, Berkeley and its contributors; at the Information
Technology Division, US Naval Research Laboratory; by the University of
California, Lawrence Berkeley Laboratory and its contributors; for the NetBSD
Project (https://www.NetBSD.org/), by Wasabi Systems, Inc., Christopher G.
Demetriou, Jonathan Stone and Jason R. Thorpe among others; and by the Alice
Group, Rolf Grossmann and Emmanuel Dreyfus. `third_party/netbsd/NOTICES.txt`
has the notices of all its authors.

Forever95 is an independent project, not made or endorsed by Microsoft. Windows
and MS-DOS are trademarks of Microsoft.
