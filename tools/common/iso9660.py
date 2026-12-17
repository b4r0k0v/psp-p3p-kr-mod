"""ISO9660 directory lookup and dual-endian record fields."""

import struct

from .binary import align, require


BLOCK = 2048


def both_endian(value):
    return struct.pack('<I', value) + struct.pack('>I', value)


def iso_number(record, offset):
    value = struct.unpack_from('<I', record, offset)[0]
    require(record[offset:offset+8] == both_endian(value), 'Inconsistent ISO9660 number')
    return value


def iso_entry(iso, path):
    iso.seek(16*BLOCK)
    primary = iso.read(BLOCK)
    require(primary[:7] == b'\x01CD001\x01' and primary[128:132] == b'\x00\x08\x08\x00',
            'Unexpected ISO9660 primary descriptor')
    record = primary[156:190]
    for component in path:
        require(record[25] & 2, 'Expected an ISO9660 directory')
        base = iso_number(record, 2)*BLOCK
        size = iso_number(record, 10)
        iso.seek(base)
        directory = iso.read(size)
        require(len(directory) == size, 'Truncated ISO9660 directory')
        offset = 0
        while offset < size:
            length = directory[offset]
            if length == 0:
                offset = align(offset + 1, BLOCK)
                continue
            record = directory[offset:offset+length]
            require(len(record) >= 34 and len(record) >= 33+record[32], 'Truncated ISO9660 directory record')
            name = record[33:33+record[32]].split(b';', 1)[0]
            if name == component:
                break
            offset += length
        else:
            raise ValueError(f'ISO9660 entry not found: {component!r}')
    return base + offset, record, primary


def file_extent(iso, path):
    _, record, _ = iso_entry(iso, path)
    return iso_number(record, 2) * BLOCK, iso_number(record, 10)
