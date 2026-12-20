"""Relocate the payload and execute hook instructions with game-call stubs."""

from struct import pack_into, unpack_from

from common.binary import require
from common.elf import PT_LOAD, PT_PSPREL1, REL, R_MIPS_26, R_MIPS_HI16, R_MIPS_LO16, Elf
from common.ucks45140 import HOOKS


MASK = 0xffffffff
HOOK_SITES = {name: address for address, _, name in HOOKS}
TEST_SITES = {
    HOOK_SITES[name] for name in (
        'p3p_community_affinity_hook', 'p3p_config_input_hook', 'p3p_shrine_wait_hook',
        'p3p_shrine_selection_hook', 'p3p_battle_drop_hook', 'p3p_bench_xp_hook',
        'p3p_split_xp_hook', 'p3p_set_condition_hook', 'p3p_add_stamina_hook',
        'p3p_day_condition_hook', 'p3p_fusion_inherit_type_hook',
        'p3p_save_pack_hook', 'p3p_save_load_hook', 'p3p_new_game_hook',
        'p3p_battle_init_hook', 'p3p_battle_cleanup_hook',
        'p3p_battle_persona_change_done_hook', 'p3p_battle_turn_start_hook',
        'p3p_battle_one_more_hook', 'p3p_instant_analyze_hook', 'p3p_shuffle_pattern_hook',
        'p3p_shuffle_flip_hook', 'p3p_shuffle_orbit_start_hook', 'p3p_shuffle_input_hook',
        'p3p_shuffle_layout_hook', 'p3p_golden_shadow_stealth_hook',
        'p3p_default_tactics_hook', 'p3p_shadow_flee_se_hook',
        'p3p_commu_field_hook', 'p3p_commu_destroy_hook',
    )
}


def signed16(word):
    return ((word & 0xffff) ^ 0x8000) - 0x8000


def relocate(elf, base):
    data = bytearray(elf.data)
    table = elf.programs[-1]
    pending_highs = []
    for offset, info in REL.iter_unpack(data[table[1]:table[1] + table[4]]):
        segment, kind = (info >> 8) & 255, info & 255
        if segment != 2 and (segment != 0 or offset not in TEST_SITES):
            continue
        position = elf.programs[segment][1] + offset
        word, = unpack_from('<I', data, position)
        if kind == R_MIPS_HI16:
            pending_highs.append((position, word))
            continue
        if kind == R_MIPS_26:
            word = (word & 0xfc000000) | (((word & 0x3ffffff) + (base >> 2)) & 0x3ffffff)
        elif kind == R_MIPS_LO16:
            for high_position, high_word in pending_highs:
                address = ((high_word & 0xffff) << 16) + signed16(word) + base
                high = ((address + 0x8000) >> 16) & 0xffff
                pack_into('<I', data, high_position, (high_word & 0xffff0000) | high)
            pending_highs.clear()
            word = (word & 0xffff0000) | ((word + base) & 0xffff)
        else:
            raise ValueError(f'Unsupported relocation {kind} at {offset:#x}')
        pack_into('<I', data, position, word)
    require(not pending_highs, 'Unpaired high relocations')
    return data


class HookRunner:
    """Execute the instruction subset used by the hooks, with explicit game-call stubs."""

    def __init__(self, eboot, symbols, base):
        elf = Elf(eboot)
        require(elf.header[1] == 0xffa0, 'Expected a patched PSP EBOOT')
        require([segment[0] for segment in elf.programs] == [PT_LOAD] * 3 + [PT_PSPREL1],
                'Unexpected patched EBOOT segments')
        self.data = relocate(elf, base) if base else elf.data
        self.segments = elf.programs[:3]
        self.base = base
        self.symbols = {name: address + base for name, address in symbols.items()}

    def instruction(self, pc):
        address = pc - self.base
        for segment in self.segments:
            if segment[2] <= address < segment[2] + segment[4]:
                return unpack_from('<I', self.data, segment[1] + address - segment[2])[0]
        raise AssertionError(f'PC outside loaded segments: {pc:#x}')

    def run(self, start, stops, registers, memory, calls=None):
        registers_full = [0] * 32
        for register, value in registers.items():
            registers_full[register] = value
        stop_addresses = {offset + self.base: offset for offset in stops}
        calls = calls or {}
        pc = start + self.base
        branch_target = None
        for _ in range(150):
            if pc in stop_addresses:
                return stop_addresses[pc], registers_full
            if pc in calls:
                pc = calls[pc](registers_full, memory)
                continue

            word = self.instruction(pc)
            op = word >> 26
            rs, rt, rd = (word >> 21) & 31, (word >> 16) & 31, (word >> 11) & 31
            immediate = word & 0xffff
            displacement = signed16(word)
            left, right = registers_full[rs], registers_full[rt]
            next_pc = pc + 4 if branch_target is None else branch_target
            branch_target = None
            match op:
                case 0:
                    match word & 63:
                        case 0: registers_full[rd] = right << ((word >> 6) & 31)
                        case 2: registers_full[rd] = right >> ((word >> 6) & 31)
                        case 4: registers_full[rd] = right << (left & 31)
                        case 8: branch_target = left
                        case 10:
                            if right == 0:
                                registers_full[rd] = left
                        case 11:
                            if right != 0:
                                registers_full[rd] = left
                        case 33: registers_full[rd] = left + right
                        case 35: registers_full[rd] = left - right
                        case 36: registers_full[rd] = left & right
                        case 37: registers_full[rd] = left | right
                        case 38: registers_full[rd] = left ^ right
                        case 42:
                            s_left = (left ^ 0x80000000) - 0x80000000
                            s_right = (right ^ 0x80000000) - 0x80000000
                            registers_full[rd] = int(s_left < s_right)
                        case 43: registers_full[rd] = int(left < right)
                        case _: raise AssertionError(f'Unsupported instruction {word:#010x} at {pc:#x}')
                case 2 | 3:
                    branch_target = ((pc + 4) & 0xf0000000) | ((word & 0x3ffffff) << 2)
                    if op == 3:
                        registers_full[31] = pc + 8
                case 1 | 4 | 5 | 6 | 7:
                    if op == 1:
                        assert rt == 1, f'Unsupported REGIMM branch at {pc:#x}'
                    take = {
                        1: left < 0x80000000,
                        4: left == right,
                        5: left != right,
                        6: left == 0 or left >= 0x80000000,
                        7: 0 < left < 0x80000000,
                    }[op]
                    branch_target = pc + 4 + displacement * 4 if take else pc + 8
                case 20 | 21:
                    take = (left == right) if op == 20 else (left != right)
                    if take:
                        branch_target = pc + 4 + displacement * 4
                    else:
                        next_pc = pc + 8
                case 9: registers_full[rt] = left + displacement
                case 10:
                    s_left = (left ^ 0x80000000) - 0x80000000
                    registers_full[rt] = int(s_left < displacement)
                case 11: registers_full[rt] = int(left < (displacement & MASK))
                case 12: registers_full[rt] = left & immediate
                case 13: registers_full[rt] = left | immediate
                case 14: registers_full[rt] = left ^ immediate
                case 15: registers_full[rt] = immediate << 16
                case 31:
                    if ((word >> 6) & 31) == 24 and (word & 63) == 32:
                        val = right & 0xffff
                        registers_full[rd] = (val | 0xffff0000) if (val & 0x8000) else val
                    elif (word & 63) == 4:
                        pos = (word >> 6) & 31
                        size = ((word >> 11) & 31) - pos + 1
                        mask = ((1 << size) - 1) << pos
                        registers_full[rt] = (right & ~mask) | ((left & ((1 << size) - 1)) << pos)
                    else:
                        raise AssertionError(f'Unsupported instruction {word:#010x} at {pc:#x}')
                case 33:
                    addr = (left + displacement) & MASK
                    val = (memory[addr & ~3] >> ((addr & 2) * 8)) & 0xffff
                    registers_full[rt] = (val | 0xffff0000) if (val & 0x8000) else val
                case 35: registers_full[rt] = memory[(left + displacement) & MASK]
                case 36:
                    addr = (left + displacement) & MASK
                    registers_full[rt] = (memory[addr & ~3] >> ((addr & 3) * 8)) & 0xff
                case 37:
                    addr = (left + displacement) & MASK
                    registers_full[rt] = (memory[addr & ~3] >> ((addr & 2) * 8)) & 0xffff
                case 40:
                    addr = (left + displacement) & MASK
                    shift = (addr & 3) * 8
                    base_val = memory.get(addr & ~3, 0)
                    memory[addr & ~3] = (base_val & ~(0xff << shift)) | ((right & 0xff) << shift)
                case 41:
                    addr = (left + displacement) & MASK
                    shift = (addr & 2) * 8
                    base_val = memory.get(addr & ~3, 0)
                    memory[addr & ~3] = (base_val & ~(0xffff << shift)) | ((right & 0xffff) << shift)
                case 43: memory[(left + displacement) & MASK] = right
                case _: raise AssertionError(f'Unsupported instruction {word:#010x} at {pc:#x}')
            registers_full = [0] + [value & MASK for value in registers_full[1:]]
            pc = next_pc
        raise AssertionError(f'Hook at {start:#x} did not return')
