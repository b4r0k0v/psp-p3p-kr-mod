"""Little-endian MIPS ELF32 tables and PSP relocations."""

import struct

from .binary import require


PT_LOAD, PT_PSPREL1 = 1, 0x700000A0
R_MIPS_26, R_MIPS_HI16, R_MIPS_LO16 = 4, 5, 6
ELF_HEADER = struct.Struct('<16sHHIIIIIHHHHHH')
PROGRAM_HEADER = struct.Struct('<8I')
SECTION_HEADER = struct.Struct('<10I')
SYMBOL = struct.Struct('<IIIBBH')
REL = struct.Struct('<II')


def name_at(strings, offset):
    end = strings.index(0, offset)
    return strings[offset:end].decode('ascii')


class Elf:
    def __init__(self, data):
        self.data = data
        self.header = list(ELF_HEADER.unpack_from(data))
        ident, _, machine, _, _, phoff, shoff, _, ehsize, phsize, phnum, shsize, shnum, names = self.header
        require(ident[:7] == b'\x7fELF\x01\x01\x01' and machine == 8, 'Expected little-endian MIPS ELF32')
        require((ehsize, phsize, shsize) == (ELF_HEADER.size, PROGRAM_HEADER.size, SECTION_HEADER.size),
                'Unexpected ELF table entry sizes')
        self.programs = [list(PROGRAM_HEADER.unpack_from(data, phoff + index*phsize)) for index in range(phnum)]
        self.sections = [list(SECTION_HEADER.unpack_from(data, shoff + index*shsize)) for index in range(shnum)]
        self.names = self.contents(self.sections[names])
        self.by_name = {name_at(self.names, row[0]): row for row in self.sections}

    def contents(self, section):
        offset, size = section[4:6]
        require(offset + size <= len(self.data), 'Section extends beyond the ELF file')
        return self.data[offset:offset+size]

    def symbols(self):
        table = self.by_name['.symtab']
        strings = self.contents(self.sections[table[6]])
        return {
            name_at(strings, name): value
            for name, value, *_ in SYMBOL.iter_unpack(self.contents(table))
        }
