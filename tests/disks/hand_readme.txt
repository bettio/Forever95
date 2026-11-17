Forever95, drive C:

This file is on the C: drive every image carries. Each image comes
with a disk file beside it, named as the image is, with .img for .iso:
attached to the machine as its first IDE disk, that file is C:, and
what is written to it is kept there. Without it, C: is a copy of the
same disk that the image itself carries, kept in memory: a change to
it lasts until the machine is switched off, and every boot starts
again from the copy. Init mounts C: before it starts the program, and
unmounts it when you shut down.

A program may open this file, change it and save it. In the Notepad
image, Notepad opened it because its command line named it, and File,
Save writes it back.

C:\WINDOWS holds what Windows programs keep there: the INI files they
write, and the registry, which init keeps as SYSTEM.REG and USER.REG,
in REGEDIT4's text, a little after it changes and when you shut down.
Both hold only what differs from what the system starts with. Its TEMP
directory is where programs make their temporary files.
