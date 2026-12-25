# Forever95's mark

<img src="svg/forever95-on-paper.svg" alt="The Forever95 ribbon" width="320">

Forever95's mark is a flat ribbon in the shape of an infinity sign. The name goes beside it, or the
ribbon stands alone where the name would be too small to read. The name is Forever95, with a
capital F and no space, in the system's own font: there is no drawn lettering.

## The ribbon

- One ribbon makes both loops. Where it crosses itself, the strand that rises from the lower left to
  the upper right is in front, and its contours go on through the crossing.
- From left to right it is coral, amber, fern and sky. The colours meet along vertical lines, with
  nothing between them, and ink draws the contours.
- It is flat: no gradient, no gloss, no bevel, no shadow.

## The colours

| Name | sRGB | What it is for |
|---|---|---|
| Coral | `#E65B4F` | the ribbon, first from the left |
| Amber | `#F2C14E` | the ribbon, second |
| Fern | `#64AA76` | the ribbon, third |
| Sky | `#579CCB` | the ribbon, last |
| Ink | `#17191C` | the ribbon's contours, and text on the bright colours |
| Paper | `#F5F2E9` | behind the ribbon where the ground is dark or busy |
| Silver | `#C5C6C8` | surfaces outside the system, a web page's for one |
| Teal | `#246B70` | the same |

White is not for text on the bright colours: on amber its contrast is 1.7 to 1, ink's 10.5.

The colours of the desktop and of the windows are not in this table. They are Windows 95's, which
programs read and count on, and the ribbon goes on them as it is.

## The files

| File | What it is for |
|---|---|
| `svg/forever95.svg` | the master, twice as wide as it is high: every size above 48 pixels |
| `svg/forever95-icon.svg` | the same in the middle of a square |
| `png/forever95-16.png`, `-32.png`, `-48.png` | those sizes, in pixels of the screen |
| `forever95.ico` | 16, 32, 48 and 256 pixels in one file |
| `palette.json`, `Forever95.gpl` | the colours, the second for GIMP |

The three small ones are drawn pixel by pixel, each for its own size, so a larger one is never made
smaller to stand in for them. On a screen that shows everything twice as large, a place for 16
pixels takes the 32 pixel drawing.

Every drawing is clear around the ribbon and inside its two loops. The files whose names end in
`-on-paper` have paper there instead. They are for dark or busy grounds, where the ink contour would
be lost: the ribbon itself is never changed for its ground.

A large ribbon wants room around it, about as much as the ribbon is thick. The small drawings have
their margin inside.

`SHA256SUMS` holds the files to these bytes, and the test `tools.brand_art` checks it.

## What is not done to it

- It is not coloured differently, inverted, or given a white contour.
- It is not turned, mirrored, stretched or cut.
- It does not stand in for an ordinary picture. It means Forever95, so a document, a program or a
  setting has a picture of its own.

## Where it is shown

- in the caption of a window with no icon of its own, in the box Alt+Tab brings, in the About box
  and in the Shut Down box: `kernel/gfx/icons/winlogo.txt` and `winlogo16.txt`, the system's logo,
  which a program gets as IDI_WINLOGO;
- on the Start button and as SHELL.EXE's icon, from the same two files;
- on Setup's screen and as F95SETUP.EXE's icon, from those and `programs/setup/art/ribbon48.txt`;
- in the window that Forever95 starts and shuts down with, 144 pixels wide: `tools/ribbon_bitmap.py`
  draws the master at any size as the build runs, and no picture of it is kept;
- at the top of the repository's `README.md`, from `svg/`.

The `.txt` files are character art, a letter a pixel. The test `tools.brand_art` compares each with
the PNG of its size; a new one is named in its command, in `tests/CMakeLists.txt`.

## Licence

The files here, as most of Forever95's, are under Apache-2.0 OR LGPL-2.1-or-later. That covers the
drawings. It gives no right to use the ribbon or the name Forever95 as the mark of something else,
or to say that something else is Forever95.
