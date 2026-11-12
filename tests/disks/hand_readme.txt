Forever95, drive C:

This file is on the C: drive every image carries: a FAT32 disk that a
RAM disk component serves from memory and a FAT server component reads.
Init mounted it before it started the program, and unmounts it again
when you shut down.

A program may open it, change it and save it. In the Notepad image,
Notepad opened it because its command line named it, and File, Save
writes it back. The change is kept until the machine is switched off:
the disk lives in memory, and every boot starts from the disk the image
was made with.
