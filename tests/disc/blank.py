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
    """The same disc with files in its root directory. Their names can be long. The contents are bytes."""
    disc, entries, table, next_cluster = (
        bytearray(fat16(clusters, root_sectors, size)),
        b'',
        [0xFFF8, 0xFFFF],
        2,
    )
    for i, (name, contents) in enumerate(files.items()):
        short = f'FILE{i:04}   '.encode()
        count = -(-len(contents) // (512 * size))
        entries += long_name(name, short)
        entries += short + b' ' + bytes(14) + struct.pack('<HI', next_cluster, len(contents))
        table += [*range(next_cluster + 1, next_cluster + count), 0xFFFF]
        at = (first_cluster(disc) + (next_cluster - 2) * size) * 512
        disc[at : at + len(contents)] = contents
        next_cluster += count
    disc[512 : 512 + 2 * len(table)] = struct.pack(f'<{len(table)}H', *table)
    at = (first_cluster(disc) - root_sectors) * 512
    disc[at : at + len(entries)] = entries
    return bytes(disc)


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
