"""Make discs for tests, without any other program. Most are empty."""

import struct


def adfs_check_byte(sector):
    total, carry = 0xFF, 0
    for b in reversed(sector[:255]):
        total += b + carry
        total, carry = total & 0xFF, total >> 8
    return total


def adfs(sectors):
    """An ADFS disc with the old map: its two sectors, and then the root directory's five."""
    starts, lengths = bytearray(256), bytearray(256)
    starts[0:3], lengths[0:3] = (7).to_bytes(3, 'little'), (sectors - 7).to_bytes(3, 'little')
    starts[0xFC:0xFF], lengths[0xFE] = sectors.to_bytes(3, 'little'), 3
    for sector in (starts, lengths):
        sector[0xFF] = adfs_check_byte(sector)
    root = bytearray(1280)
    root[1:5] = root[0x4FB:0x4FF] = b'Hugo'
    root[0x4CC:0x4D6], root[0x4D6:0x4D9] = b'$'.ljust(10, b'\r'), b'\2\0\0'
    return bytes(starts + lengths + root).ljust(sectors * 256, b'\0')


def fat16(clusters=5000, root_sectors=8, size=1):
    """A FAT16 disc with "size" sectors in each cluster, and one copy of its table. A sector of the root directory has 16
    entries, and a file with a long name needs 2."""
    table = (clusters + 2) * 2 // 512 + 1
    total = 1 + table + root_sectors + clusters * size
    boot = bytearray(512)
    boot[0:3], boot[3:11] = b'\xeb\x3c\x90', b'BLANK   '
    boot[11:13], boot[13], boot[14:16], boot[16] = (512).to_bytes(2, 'little'), size, b'\1\0', 1
    boot[17:19], boot[19:21] = (
        (root_sectors * 16).to_bytes(2, 'little'),
        (total if total < 1 << 16 else 0).to_bytes(2, 'little'),
    )
    boot[32:36] = (total if total >= 1 << 16 else 0).to_bytes(4, 'little')
    boot[21], boot[22:24], boot[510:] = 0xF8, table.to_bytes(2, 'little'), b'\x55\xaa'
    return bytes(boot + b'\xf8\xff\xff\xff').ljust(total * 512, b'\0')


def fat16_with(files, clusters=5000, root_sectors=8, size=1):
    """The same disc with files. A name can be long, and have directories in front: "Src/hello.c". The contents are bytes."""
    disc = bytearray(fat16(clusters, root_sectors, size))
    table = [0xFFF8, 0xFFFF]
    start = first_cluster(disc)

    def store(contents):
        """Put something in the next clusters. Return the first, or 0 for an empty file."""
        first, count = len(table), -(-len(contents) // (512 * size))
        if count == 0:
            return 0
        table.extend([*range(first + 1, first + count), 0xFFFF])
        at = (start + (first - 2) * size) * 512
        disc[at : at + len(contents)] = contents
        return first

    def entries_of(tree):
        """The entries of a directory. What is in it is stored first, as an entry says where that is."""
        entries = b''
        for i, (name, contents) in enumerate(tree.items()):
            short = f'FILE{i:04}   '.encode()
            is_directory = isinstance(contents, dict)
            stored = own_entries() + entries_of(contents) if is_directory else contents
            first, length = store(stored), 0 if is_directory else len(contents)
            entries += long_name(name, short) + short + (b'\x10' if is_directory else b' ')
            entries += bytes(14) + struct.pack('<HI', first, length)
        return entries

    def own_entries():
        """The two that every directory but the root begins with. Nothing here follows them."""
        return b''.join(n.ljust(11).encode() + b'\x10' + bytes(20) for n in ('.', '..'))

    entries = entries_of(tree_of(files))
    disc[512 : 512 + 2 * len(table)] = struct.pack(f'<{len(table)}H', *table)
    at = (start - root_sectors) * 512
    disc[at : at + len(entries)] = entries
    return bytes(disc)


def tree_of(files):
    """Make directories, which are dicts, from names such as "Src/hello.c"."""
    tree = {}
    for name, contents in files.items():
        *directories, last = name.split('/')
        place = tree
        for directory in directories:
            place = place.setdefault(directory, {})
        place[last] = contents
    return tree


def first_cluster(disc):
    """The sector where the files begin: after the first sector, the table and the root directory."""
    return 1 + int.from_bytes(disc[22:24], 'little') + int.from_bytes(disc[17:19], 'little') // 16


def long_name(name, short):
    """The entry for a name of up to 13 characters. It comes before the ordinary one, and has a sum of that one's name."""
    total = 0
    for b in short:
        total = ((total & 1) << 7 | total >> 1) + b & 0xFF
    text = (name + '\0').encode('utf-16-le')[:26].ljust(26, b'\xff')
    return b'\x41' + text[:10] + b'\x0f\0' + bytes([total]) + text[10:22] + b'\0\0' + text[22:]
