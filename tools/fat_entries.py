# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Read a FAT12 or FAT16 directory's slots from a disk, and compare them.

usage: fat_entries.py dump IMAGE@@OFFSET [PATH]
       fat_entries.py compare IMAGE@@OFFSET REFERENCE

The volume starts OFFSET bytes into IMAGE. dump prints its shape, then every
32-byte slot of the directory PATH names (KEEP, KEEP\\SUB; the root when no
PATH is given), in order, up to the first slot never used:

  index, live or del, and for a long-name slot its sequence, whether it is
  the last, its checksum, type, cluster and 13 characters (<0> the end,
  '.' the padding, <XXXX> a character outside ASCII); for a short entry its
  11 bytes (<XX> outside ASCII), the checksum a long name would carry for
  them, its attributes, its case byte, its creation stamp with the
  hundredths past it, its access date, its write stamp, its high cluster
  word, first cluster and size.

compare reads a reference written by dump, Windows 95's after a probe
(w95tests/REF/OSR2/RESULTS/DISK), and reads the same directories from the
disk. Of the root it compares the slots the reference lists; of any other
directory, every slot. Both sides are masked first, for what no call can
see and nothing here models:

  - the volume label's stamps, the moment the tool that made the disk ran;
  - a first cluster that is not 0, which the file system chose;
  - a stamp after 2000, the moment of the run itself: such a stamp is only
    said to be there, so a stamp missing on one side still differs.

It prints every slot that differs and exits 1 when one does.
"""

import re
import struct
import sys

DIRECTORY_ENTRY = 32
LONG_NAME = 0x0F
LABEL = 0x08
DELETED = 0xE5
NEVER_USED = 0
FAT12_CLUSTERS = 4085
# The last year a probe gives a file's times in; later ones are the run's own.
LAST_GIVEN_YEAR = 2000


class Volume:
    """A FAT12 or FAT16 volume's shape, read from its boot sector."""

    def __init__(self, data):
        self.data = data
        (self.sector, self.per_cluster, self.reserved, self.fats, self.root_entries, small,
         self.media, self.per_fat) = struct.unpack('<HBHBHHBH', data[11:24])
        self.sectors = small or struct.unpack('<I', data[32:36])[0]
        self.oem = data[3:11]
        if self.sector == 0 or self.per_cluster == 0 or self.root_entries == 0:
            raise ValueError('not a FAT12 or FAT16 volume')
        self.fat_at = self.reserved * self.sector
        self.root_at = (self.reserved + self.fats * self.per_fat) * self.sector
        root_sectors = (self.root_entries * DIRECTORY_ENTRY + self.sector - 1) // self.sector
        self.data_at = self.root_at + root_sectors * self.sector
        clusters = (self.sectors - self.data_at // self.sector) // self.per_cluster
        self.fat12 = clusters < FAT12_CLUSTERS

    def shape(self):
        return ('oem=%r sector=%d cluster=%d reserved=%d fats=%d root=%d sectors=%d media=0x%02X '
                'fat=%d %s' % (self.oem, self.sector, self.per_cluster, self.reserved, self.fats,
                               self.root_entries, self.sectors, self.media, self.per_fat,
                               'FAT12' if self.fat12 else 'FAT16'))

    def next_cluster(self, cluster):
        if self.fat12:
            at = self.fat_at + cluster * 3 // 2
            pair = struct.unpack('<H', self.data[at:at + 2])[0]
            value = pair >> 4 if cluster & 1 else pair & 0xFFF
            return None if value >= 0xFF8 else value
        at = self.fat_at + cluster * 2
        value = struct.unpack('<H', self.data[at:at + 2])[0]
        return None if value >= 0xFFF8 else value

    def chain(self, cluster):
        """The bytes of the clusters a chain holds, in its order."""
        size = self.per_cluster * self.sector
        seen = set()
        out = b''
        while cluster is not None and cluster >= 2 and cluster not in seen:
            seen.add(cluster)
            at = self.data_at + (cluster - 2) * size
            out += self.data[at:at + size]
            cluster = self.next_cluster(cluster)
        return out

    def root(self):
        return self.data[self.root_at:self.root_at + self.root_entries * DIRECTORY_ENTRY]


def slots(raw):
    for index in range(len(raw) // DIRECTORY_ENTRY):
        yield index, raw[index * DIRECTORY_ENTRY:(index + 1) * DIRECTORY_ENTRY]


def checksum(short_name):
    total = 0
    for byte in short_name:
        total = (((total & 1) << 7) + (total >> 1) + byte) & 0xFF
    return total


def long_characters(entry):
    """A long-name slot's 13 UTF-16 characters, in order."""
    units = entry[1:11] + entry[14:26] + entry[28:32]
    return [struct.unpack('<H', units[at:at + 2])[0] for at in range(0, len(units), 2)]


def day(date):
    if date == 0:
        return '-'
    return '%04d-%02d-%02d' % (1980 + (date >> 9), (date >> 5) & 0xF, date & 0x1F)


def moment(time, date):
    if time == 0 and date == 0:
        return '-'
    return '%s %02d:%02d:%02d' % (day(date), time >> 11, (time >> 5) & 0x3F, (time & 0x1F) * 2)


def names(volume, raw, wanted):
    """The first cluster of the live entry whose short or long name is WANTED, in any case."""
    pieces = []
    for _, entry in slots(raw):
        if entry[0] == NEVER_USED:
            break
        if entry[0] == DELETED:
            pieces = []
            continue
        if entry[11] == LONG_NAME:
            pieces.insert(0, entry)
            continue
        long_name = ''
        for piece in pieces:
            for code in long_characters(piece):
                if code in (0, 0xFFFF):
                    break
                long_name += chr(code)
        pieces = []
        base = entry[:8].rstrip(b' ').decode('latin-1')
        extension = entry[8:11].rstrip(b' ').decode('latin-1')
        short_name = base + ('.' + extension if extension else '')
        if wanted.upper() in (short_name.upper(), long_name.upper()):
            return struct.unpack('<H', entry[26:28])[0]
    raise ValueError('no entry %r' % wanted)


def directory(volume, path):
    raw = volume.root()
    for part in [piece for piece in path.replace('/', '\\').split('\\') if piece]:
        raw = volume.chain(names(volume, raw, part))
    return raw


def describe(raw):
    """One line a slot, up to and including the first slot never used."""
    lines = []
    for index, entry in slots(raw):
        if entry[0] == NEVER_USED:
            lines.append('%3d unused (and every slot after it)' % index)
            break
        state = 'del ' if entry[0] == DELETED else 'live'
        if entry[11] == LONG_NAME:
            sequence = 0 if entry[0] == DELETED else entry[0]
            text = ''
            for code in long_characters(entry):
                if code == 0:
                    text += '<0>'
                elif code == 0xFFFF:
                    text += '.'
                elif 32 <= code < 127:
                    text += chr(code)
                else:
                    text += '<%04X>' % code
            lines.append('%3d %s lfn  seq=0x%02X%s chk=0x%02X type=%d cluster=%d %s' % (
                index, state, sequence, ' last' if sequence & 0x40 else '', entry[13], entry[12],
                struct.unpack('<H', entry[26:28])[0], text))
            continue
        name = entry[:11]
        (attributes, case, hundredths, made_time, made_date, used_date, high, written_time,
         written_date, cluster, size) = struct.unpack('<BBBHHHHHHHI', entry[11:32])
        shown = ''.join(chr(byte) if 32 <= byte < 127 else '<%02X>' % byte for byte in name)
        lines.append('%3d %s short "%s" chk=0x%02X attr=0x%02X case=0x%02X c=%s+%d0ms a=%s w=%s '
                     'hi=%d cluster=%d size=%d' % (
                         index, state, shown, checksum(name), attributes, case,
                         moment(made_time, made_date), hundredths, day(used_date),
                         moment(written_time, written_date), high, cluster, size))
    return lines


def dump(volume, path):
    return ([volume.shape(), 'directory \\' + path.replace('/', '\\').strip('\\')] +
            describe(directory(volume, path)))


def run_stamp(match):
    return match.group(1) + 'set' if int(match.group(2)) > LAST_GIVEN_YEAR else match.group(0)


def masked(line):
    label = re.match(r'(\s*\d+ \S+ short "[^"]*") chk=0x[0-9A-F]+ attr=0x08 ', line)
    if label:
        return label.group(1) + ' attr=0x08'
    line = re.sub(r'\bcluster=[1-9][0-9]*', 'cluster=*', line)
    line = re.sub(r'\b(c=)(\d{4})-\d\d-\d\d \d\d:\d\d:\d\d\+\d+ms', run_stamp, line)
    line = re.sub(r'\b(a=)(\d{4})-\d\d-\d\d', run_stamp, line)
    return re.sub(r'\b(w=)(\d{4})-\d\d-\d\d \d\d:\d\d:\d\d', run_stamp, line)


def sections(lines):
    """A reference's volume shape, and its directories' slot lines in order."""
    if not lines or not lines[0].startswith('oem='):
        raise ValueError('a reference starts with the volume\'s shape')
    found = []
    for line in lines[1:]:
        if line.startswith('directory '):
            found.append((line[len('directory '):], []))
        elif line.strip():
            if not found:
                raise ValueError('a slot before any directory: %r' % line)
            found[-1][1].append(line)
    return lines[0], found


def slot_index(line):
    return int(line.split()[0])


def compare(volume, reference_lines):
    """The differences between a reference and the disk, as lines; none when they agree."""
    shape, directories = sections(reference_lines)
    differences = []
    if volume.shape() != shape:
        differences += ['the volume:', '  windows 95: ' + shape, '  here:       ' + volume.shape()]
    for path, theirs in directories:
        try:
            ours = describe(directory(volume, path))
        except ValueError as error:
            differences.append('%s: %s' % (path, error))
            continue
        if path.strip('\\') == '':
            listed = set(slot_index(line) for line in theirs)
            ours = [line for line in ours if slot_index(line) in listed]
        for at in range(max(len(theirs), len(ours))):
            want = masked(theirs[at]) if at < len(theirs) else '(nothing)'
            got = masked(ours[at]) if at < len(ours) else '(nothing)'
            if want != got:
                differences += ['%s, line %d:' % (path, at + 1), '  windows 95: ' + want,
                                '  here:       ' + got]
    return differences


def open_volume(argument):
    if '@@' not in argument:
        raise ValueError('the image needs @@ and the volume\'s offset in bytes')
    image, offset = argument.rsplit('@@', 1)
    with open(image, 'rb') as handle:
        handle.seek(int(offset))
        return Volume(handle.read())


def main(arguments):
    try:
        if len(arguments) in (2, 3) and arguments[0] == 'dump':
            path = arguments[2] if len(arguments) == 3 else ''
            print('\n'.join(dump(open_volume(arguments[1]), path)))
            return 0
        if len(arguments) == 3 and arguments[0] == 'compare':
            with open(arguments[2], encoding='ascii') as handle:
                reference = handle.read().splitlines()
            differences = compare(open_volume(arguments[1]), reference)
            for line in differences:
                print(line)
            if differences:
                print('fat_entries: the disk differs from %s' % arguments[2])
                return 1
            print('fat_entries: the disk matches %s' % arguments[2])
            return 0
    except (OSError, ValueError, struct.error) as error:
        print('fat_entries: %s' % error, file=sys.stderr)
        return 2
    print(__doc__, file=sys.stderr)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
