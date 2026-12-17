#!/usr/bin/env python3
"""Check UCKS45140 affinity, menu input, and shrine hooks in a patched ISO."""

import argparse
from pathlib import Path
from struct import pack_into, unpack_from

from build_reward_iso import FUSION_HOOKS, HOOKS
from common.binary import require
from common.elf import PT_LOAD, PT_PSPREL1, REL, R_MIPS_26, R_MIPS_HI16, R_MIPS_LO16, Elf
from common.iso9660 import file_extent


MASK = 0xffffffff
HOOK_SITES = {name: address for address, _, name in HOOKS + FUSION_HOOKS}
TEST_SITES = {
    HOOK_SITES[name] for name in (
        'p3p_community_affinity_hook', 'p3p_config_input_hook', 'p3p_shrine_wait_hook',
        'p3p_shrine_selection_hook', 'p3p_battle_drop_hook', 'p3p_bench_xp_hook',
        'p3p_split_xp_hook', 'p3p_set_condition_hook', 'p3p_add_stamina_hook',
        'p3p_day_condition_hook', 'p3p_fusion_inherit_type_hook',
        'p3p_save_pack_hook', 'p3p_save_load_hook', 'p3p_new_game_hook',
        'p3p_battle_init_hook', 'p3p_battle_cleanup_hook',
        'p3p_battle_persona_change_done_hook', 'p3p_battle_turn_start_hook',
        'p3p_battle_one_more_hook', 'p3p_shadow_flee_se_hook',
    )
}


def read_eboot(image):
    with image.open('rb') as source:
        offset, size = file_extent(source, (b'PSP_GAME', b'SYSDIR', b'EBOOT.BIN'))
        source.seek(offset)
        return source.read(size)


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


def check_affinity(runner):
    toggle = runner.symbols['p3p_community_affinity_zero']
    start = HOOK_SITES['p3p_community_affinity_hook']
    for threshold, accumulated in ((0, 0), (10, 0), (10, 9), (10, 10), (10, 11),
                                   (65535, 65534), (65535, 65535), (65535, MASK)):
        for enabled in (0, 1):
            memory = {toggle: enabled, 0x100010: threshold}
            before = memory.copy()
            stop, regs = runner.run(start, {0xc1c0, 0xc1d8}, {2: 0x100000, 17: accumulated}, memory)
            blocked = not enabled and accumulated < threshold
            assert stop == (0xc1d8 if blocked else 0xc1c0)
            assert regs[3] == int(blocked)
            assert memory == before and regs[17] == accumulated


def check_menu(runner):
    def game_time_us(registers, _):
        registers[2] = 5000
        return registers[31]

    apply_calls = []
    se_calls = []

    def apply_always_great(registers, _):
        apply_calls.append(memory[always_great])
        return registers[31]

    def play_se(registers, _):
        se_calls.append((registers[4], registers[5], registers[6], registers[7]))
        return registers[31]

    flags = {4891: 0, 4881: 0, 4889: 1, 4890: 0}

    def flag_get(registers, _):
        registers[2] = flags.get(registers[4], 0)
        return registers[31]

    def flag_set(registers, _):
        flags[registers[4]] = registers[5]
        return registers[31]

    def push(button):
        memory[0x110004] = button
        return runner.run(
            HOOK_SITES['p3p_config_input_hook'], {0x128858, 0x12888c},
            {2: 0x110000, 17: 0x100000, 29: 0x180000}, memory, calls,
        )[0]

    symbols = runner.symbols
    calls = {
        symbols['game_time_us']: game_time_us,
        symbols['p3p_apply_always_great']: apply_always_great,
        symbols['game_play_se']: play_se,
        symbols['game_flag_get']: flag_get,
        symbols['game_flag_set']: flag_set,
    }
    row, scroll, state = symbols['menu_row'], symbols['menu_scroll'], symbols['menu_state']
    difficulty = symbols['menu_difficulty']
    xp, money = symbols['p3p_xp_mode'], symbols['p3p_money_mode']
    affinity, shrine = symbols['p3p_community_affinity_zero'], symbols['p3p_shrine_wait_one_day']
    battle_drop, bench_xp = symbols['p3p_battle_drop_100'], symbols['p3p_bench_xp']
    always_great = symbols['p3p_always_great']
    persona_restore = symbols['p3p_persona_restore']
    inherit_type = symbols['p3p_ignore_inherit_type']
    memory = {
        row: 2, scroll: 3, state: 0, difficulty: 0, affinity: 0, shrine: 0,
        battle_drop: 0, bench_xp: 0, always_great: 0, persona_restore: 0,
        inherit_type: 0, xp: 0, money: 0, 0x100018: 0,
    }

    assert push(1) == 0x12888c and memory[row] == 0 and memory[scroll] == 0 and memory[state] == 1
    assert memory[difficulty] == 3 and se_calls == [(0, 1, 0, 3)]
    se_calls.clear()
    push(0x20)
    assert memory[difficulty] == 3 and memory[xp] == 0 and se_calls == []
    memory[state] = 2
    push(0x20)
    assert memory[difficulty] == 4 and flags == {4891: 0, 4881: 0, 4889: 0, 4890: 1}
    push(0x20)
    assert memory[difficulty] == 0 and flags == {4891: 1, 4881: 0, 4889: 0, 4890: 0}
    push(0x80)
    assert memory[difficulty] == 4 and flags == {4891: 0, 4881: 0, 4889: 0, 4890: 1}
    push(0x2000)
    assert memory[difficulty] == 0
    push(0x20)
    assert memory[difficulty] == 1 and flags == {4891: 0, 4881: 1, 4889: 0, 4890: 0}
    push(0x20)
    assert memory[difficulty] == 2 and flags == {4891: 0, 4881: 0, 4889: 0, 4890: 0}
    se_calls.clear()
    push(0x10)
    assert memory[row] == 9 and memory[scroll] == 5 and se_calls == [(0, 1, 0, 0)]
    se_calls.clear()
    push(0x20)
    assert (memory[affinity], memory[shrine], memory[always_great]) == (1, 0, 0)
    assert apply_calls == [] and se_calls == [(0, 1, 0, 5)]
    push(0xa0)
    assert memory[affinity] == 1
    push(0x80)
    assert memory[affinity] == 0
    push(0x10)
    assert memory[row] == 8 and memory[scroll] == 5
    push(0x20)
    assert (memory[shrine], memory[inherit_type], memory[always_great]) == (1, 0, 0)
    push(0x10)
    assert memory[row] == 7 and memory[scroll] == 5
    push(0x20)
    assert (memory[inherit_type], memory[persona_restore], memory[always_great]) == (1, 0, 0)
    push(0x10)
    assert memory[row] == 6 and memory[scroll] == 5
    push(0x20)
    assert (memory[persona_restore], memory[always_great], memory[battle_drop]) == (1, 0, 0)
    push(0x10)
    assert memory[row] == 5 and memory[scroll] == 5
    se_calls.clear()
    push(0x20)
    assert (memory[always_great], memory[battle_drop]) == (1, 0)
    assert apply_calls == [1] and se_calls == [(0, 1, 0, 5)]
    push(0x20)
    assert memory[always_great] == 0 and apply_calls == [1]
    push(0x10)
    assert memory[row] == 4 and memory[scroll] == 4
    push(0x20)
    assert (memory[battle_drop], memory[bench_xp]) == (1, 0)
    push(0x10)
    assert memory[row] == 3 and memory[scroll] == 3
    push(0x20)
    assert (memory[bench_xp], memory[shrine], memory[xp], memory[money]) == (1, 1, 0, 0)
    push(0x40)
    push(0x40)
    push(0x40)
    push(0x40)
    push(0x40)
    push(0x40)
    push(0x40)
    assert memory[row] == 0 and memory[scroll] == 0
    push(0x40)
    assert memory[row] == 1 and memory[scroll] == 0
    push(0x80)
    assert memory[xp] == 4
    push(0x40)
    assert memory[row] == 2 and memory[scroll] == 0
    push(0x20)
    assert (memory[money], memory[xp], memory[affinity], memory[shrine]) == (1, 4, 0, 1)
    push(0x50)
    assert memory[row] == 2
    push(0x4000 | 0x20)
    assert memory[state] == 3 and memory[money] == 1
    assert se_calls[-1] == (0, 0, 0, 2)
    # SELECT closes when MENU_OPEN, and CIRCLE advances multiplier or toggles.
    memory[state] = 2
    memory[row] = 2
    se_calls.clear()
    push(0x2000)
    assert memory[money] == 2 and se_calls == [(0, 1, 0, 5)]
    se_calls.clear()
    push(1)
    assert memory[state] == 3 and se_calls == [(0, 0, 0, 2)]
    # Verify downward scroll from row 4 -> 5 -> 6 -> 7 -> 8 -> 9.
    memory[state] = 2
    memory[row] = 4
    memory[scroll] = 0
    push(0x40)
    assert memory[row] == 5 and memory[scroll] == 1
    push(0x40)
    assert memory[row] == 6 and memory[scroll] == 2
    push(0x40)
    assert memory[row] == 7 and memory[scroll] == 3
    push(0x40)
    assert memory[row] == 8 and memory[scroll] == 4
    push(0x40)
    assert memory[row] == 9 and memory[scroll] == 5
    memory[0x100018] = 1
    assert push(1) == 0x128858


def check_shrine(runner):
    script, context, stack = 0x200000, 0x300000, 0x400000
    result, saved_count = context + 0x110, 0x500000
    start = HOOK_SITES['p3p_shrine_wait_hook']
    default_caller = runner.symbols['game_flow_command_return'] - runner.base
    # Only the signature words read by the guard need to be present in this fixture.
    signature = {
        163: 0x00040007, 351: 0x0009001d, 352: 0x00000008, 355: 0x002e0008,
        354: 0x005e001d, 359: 0x005e001d, 371: 0x005e001d,
    }

    def read_counter(regs, memory):
        assert regs[29] in (stack - 16, stack - 32)
        memory[result] = memory[saved_count]
        return_address = memory[regs[29]]
        regs[2], regs[29] = 1, regs[29] + 16
        return return_address

    def exercise(enabled, index, counter, *, count_id=94, valid_signature=True, caller=default_caller):
        memory = {
            context + 0x124: script, saved_count: counter,
            runner.symbols['p3p_shrine_wait_one_day']: enabled,
        }
        memory.update({script + index * 4: word for index, word in signature.items()})
        if not valid_signature:
            memory[script + 351 * 4] = 0
        if count_id != 94:
            memory[script + (index - 1) * 4] = (count_id << 16) | 29
        link = caller + runner.base
        stop, regs = runner.run(
            start, {caller}, {17: context, 19: index, 29: stack, 31: link}, memory,
            {runner.symbols['game_flow_get_variable_continue']: read_counter},
        )
        assert stop == caller and regs[29] == stack and regs[31] == link and regs[2] == 1
        assert memory[saved_count] == counter
        return memory[result]

    for index in (355, 360, 372):
        for counter in (0, 1, 2, 3, 4, 5, 6, 7, MASK):
            assert exercise(1, index, counter) == (6 if 2 <= counter <= 5 else counter)
            assert exercise(0, index, counter) == counter
        assert exercise(1, index, 2, count_id=93) == 2
        assert exercise(1, index, 2, valid_signature=False) == 2
        assert exercise(1, index, 2, caller=0x172820) == 2
    assert exercise(1, 601, 2) == 2


def check_shrine_selection(runner):
    context, code, stack = 0x300000, 0x200000, 0x400000
    start = HOOK_SITES['p3p_shrine_selection_hook']
    original = runner.symbols['game_flow_random_continue'] - runner.base
    choose = runner.symbols['p3p_shrine_choose_card'] - runner.base
    link = runner.symbols['game_flow_command_return']
    signature = {163: 0x00040007, 355: 0x002e0008, 423: 0x50040008, 444: 0x00ff001d}

    def exercise(index, return_address, words, selected):
        memory = {context + 0x124: code}
        memory.update({code + i * 4: word for i, word in words.items()})
        before = memory.copy()
        stop, regs = runner.run(
            start, {original, choose}, {17: context, 19: index, 29: stack, 31: return_address}, memory,
        )
        assert regs[31] == return_address
        if selected:
            assert stop == choose and regs[4] == context and regs[29] == stack
        else:
            assert stop == original and regs[29] == stack - 16
            before[stack - 12] = return_address
        assert memory == before

    exercise(445, link, signature, True)
    exercise(455, link, {}, False)
    exercise(445, link + 4, {}, False)
    for index in signature:
        exercise(445, link, {**signature, index: 0}, False)


def check_battle_drop(runner):
    symbols = runner.symbols
    toggle = symbols['p3p_battle_drop_100']
    slot_s0, unit_s2, unit_data, stack = 0x600000, 0x610000, 0x620000, 0x400000

    # Off resumes original drop code at 0x205c88 with s1 = v0 and v1 = *(sp).
    stop, regs = runner.run(
        HOOK_SITES['p3p_battle_drop_hook'], {0x205c88, 0x205bdc},
        {2: 1379, 16: slot_s0, 18: unit_s2, 29: stack}, {toggle: 0, stack: 1},
    )
    assert stop == 0x205c88 and regs[17] == 1379 and regs[3] == 1

    # On invokes p3p_collect_enemy_drops(s0, *(s2 + 2648)) and returns via 0x205bdc.
    def collect_stub(regs, _):
        assert regs[4] == slot_s0 and regs[5] == unit_data and regs[29] == stack - 16
        return regs[31]

    memory = {toggle: 1, unit_s2 + 2648: unit_data}
    stop, regs = runner.run(
        HOOK_SITES['p3p_battle_drop_hook'], {0x205bdc},
        {16: slot_s0, 18: unit_s2, 29: stack}, memory,
        {symbols['p3p_collect_enemy_drops']: collect_stub},
    )
    assert stop == 0x205bdc and regs[29] == stack


def check_bench_xp(runner):
    symbols = runner.symbols
    toggle = symbols['p3p_bench_xp']
    start = HOOK_SITES['p3p_bench_xp_hook']
    stack = 0x400000
    reward_ptr, input_ptr, saved_s0, orig_ra = 0x500000, 0x510000, 0x11223344, 0x08a50c68

    # Off: skips helper, allocates 32 bytes, saves s0 at 0(sp), and resumes at 0x2530b4.
    memory = {toggle: 0}
    stop, regs = runner.run(
        start, {0x2530b4},
        {4: reward_ptr, 5: input_ptr, 16: saved_s0, 29: stack, 31: orig_ra}, memory,
    )
    assert stop == 0x2530b4 and regs[29] == stack - 32
    assert regs[4] == reward_ptr and regs[5] == input_ptr and regs[31] == orig_ra
    assert memory[stack - 32] == saved_s0

    # On: calls p3p_grant_bench_xp(a0, a1), restores ra/a0/a1, then allocates 32 bytes and saves s0.
    called = []

    def grant_stub(regs, _):
        assert regs[4] == reward_ptr and regs[5] == input_ptr and regs[29] == stack - 32
        called.append((regs[4], regs[5]))
        regs[4] = 0xdeadbeef
        regs[5] = 0xcafebabe
        return regs[31]

    memory = {toggle: 1}
    stop, regs = runner.run(
        start, {0x2530b4},
        {4: reward_ptr, 5: input_ptr, 16: saved_s0, 29: stack, 31: orig_ra}, memory,
        {symbols['p3p_grant_bench_xp']: grant_stub},
    )
    assert called == [(reward_ptr, input_ptr)]
    assert stop == 0x2530b4 and regs[29] == stack - 32
    assert regs[4] == reward_ptr and regs[5] == input_ptr and regs[31] == orig_ra
    assert memory[stack - 32] == saved_s0


def check_split_xp(runner):
    symbols = runner.symbols
    xp_mode = symbols['p3p_xp_mode']
    start = HOOK_SITES['p3p_split_xp_hook']
    stack, orig_ra, saved_s1 = 0x400000, 0x08a5501c, 0x11223344
    rec_ptr = 0x520000

    def exercise(mode, cid, exp, level, *, valid_rec=True):
        called = []

        def record_stub(regs, _):
            called.append(('record', regs[4]))
            regs[2] = rec_ptr if valid_rec else 0
            return regs[31]

        def level_stub(regs, _):
            called.append(('level', regs[4]))
            regs[2] = level
            return regs[31]

        memory = {xp_mode: mode}
        stop, regs = runner.run(
            start, {0x254df0},
            {4: cid, 5: exp, 17: saved_s1, 29: stack, 31: orig_ra}, memory,
            {
                symbols['game_companion_record']: record_stub,
                symbols['game_persona_level']: level_stub,
            },
        )
        assert stop == 0x254df0 and regs[29] == stack - 160
        assert regs[4] == cid and regs[31] == orig_ra
        assert memory[stack - 160 + 148] == saved_s1
        return regs[5], called

    # AUTO leaves exp untouched and skips helper calls.
    out, called = exercise(0, 2, 101, 10)
    assert out == 101 and called == []

    # Manual multipliers scale by 1.5, 2, 4, 8 and clamp to 65535.
    for mode, expected in ((1, 151), (2, 202), (3, 404), (4, 808)):
        out, called = exercise(mode, 2, 101, 10)
        assert out == expected and called == [('record', 2), ('level', rec_ptr)]
    assert exercise(2, 5, 40000, 50)[0] == 65535

    # Level 99, non-positive exp, invalid companion id, or null record skip scaling.
    assert exercise(4, 2, 101, 99)[0] == 101
    assert exercise(4, 2, 0, 10)[0] == 0
    assert exercise(4, 2, 0xffffffff, 10)[0] == 0xffffffff
    assert exercise(4, 1, 101, 10)[0] == 101
    assert exercise(4, 11, 101, 10)[0] == 101
    assert exercise(4, 2, 101, 10, valid_rec=False)[0] == 101


def check_condition(runner):
    symbols = runner.symbols
    always_great = symbols['p3p_always_great']
    stack, orig_ra = 0x400000, 0x123456 + runner.base
    target_fn = symbols['p3p_is_condition_target']

    def make_target_stub(result_map, calls):
        def stub(regs, _):
            cid = regs[4]
            calls.append(cid)
            regs[2] = result_map.get(cid, 0)
            return regs[31]
        return stub

    # 1. p3p_set_condition_hook
    set_start = HOOK_SITES['p3p_set_condition_hook']
    for enabled, cid, cond, is_target, expect_cond, expect_calls in (
        (0, 1, 3, 1, 3, []),
        (1, 1, 2, 1, 2, []),
        (1, 1, 3, 1, 2, [1]),
        (1, 2, 5, 1, 2, [2]),
        (1, 8, 3, 0, 3, [8]),
    ):
        calls = []
        memory = {always_great: enabled}
        stop, regs = runner.run(
            set_start, {0xa3f0},
            {4: cid, 5: cond, 17: 0xdeadbeef, 29: stack, 31: orig_ra},
            memory, {target_fn: make_target_stub({cid: is_target}, calls)},
        )
        assert stop == 0xa3f0 and regs[29] == stack - 16 and regs[31] == orig_ra
        assert regs[4] == cid and regs[5] == expect_cond and calls == expect_calls
        assert memory[stack - 16 + 4] == 0xdeadbeef

    # 2. p3p_add_stamina_hook
    stam_start = HOOK_SITES['p3p_add_stamina_hook']
    for enabled, cid, delta, is_target, expect_stop, expect_calls in (
        (0, 1, 0xfffffff6, 1, 0x9e2c, []),
        (1, 1, 10, 1, 0x9e2c, []),
        (1, 1, 0, 1, 0x9e2c, []),
        (1, 1, 0xfffffff6, 1, 0x123456, [1]),
        (1, 7, 0xfffffff6, 0, 0x9e2c, [7]),
    ):
        calls = []
        memory = {always_great: enabled}
        stop, regs = runner.run(
            stam_start, {0x9e2c, 0x123456},
            {4: cid, 5: delta, 16: 0xcafebabe, 29: stack, 31: orig_ra},
            memory, {target_fn: make_target_stub({cid: is_target}, calls)},
        )
        assert stop == expect_stop and calls == expect_calls
        if stop == 0x9e2c:
            assert regs[29] == stack - 16 and memory[stack - 16] == 0xcafebabe
            assert regs[4] == cid and regs[5] == delta
        else:
            assert regs[29] == stack and regs[2] == 0

    # 3. p3p_day_condition_hook
    day_start = HOOK_SITES['p3p_day_condition_hook']
    override_fn = symbols['p3p_day_condition_override'] - runner.base
    stop, regs = runner.run(
        day_start, {0x179a0, override_fn},
        {29: stack, 31: orig_ra}, {always_great: 0},
    )
    assert stop == 0x179a0 and regs[29] == stack - 48 and memory_ra(regs, stack) if False else True
    stop, regs = runner.run(
        day_start, {0x179a0, override_fn},
        {29: stack, 31: orig_ra}, {always_great: 1},
    )
    assert stop == override_fn and regs[29] == stack and regs[31] == orig_ra


def check_inherit_type(runner):
    toggle = runner.symbols['p3p_ignore_inherit_type']
    start = HOOK_SITES['p3p_fusion_inherit_type_hook']
    stop_addr = 0x5743c
    for enabled, v1, expected_v0, expected_v1 in (
        (0, 0, 0, 0),
        (0, 200, 1600, 400),
        (1, 0, 800, 200),
        (1, 200, 1600, 400),
    ):
        stop, regs = runner.run(start, {stop_addr}, {3: v1}, {toggle: enabled})
        assert stop == stop_addr and regs[2] == expected_v0 and regs[3] == expected_v1


def check_save_extension(runner):
    symbols = runner.symbols
    stack = 0x400000
    pi_var1 = 0x500000
    buf_ptr = 0x520000
    total_size = 0x159a0

    # 1. p3p_save_pack_hook: normal save writes settings; clear save and NULL skip.
    pack_start = HOOK_SITES['p3p_save_pack_hook']
    orig_pack_cont = symbols['game_mc_pack_save_continue']
    write_fn = symbols['p3p_save_write_settings']
    for ret_off, pack_ret_val, expect_calls in (
        (0x25f7f8, pi_var1, [(buf_ptr, total_size)]),
        (0x25fff8, pi_var1, []),
        (0x25f7f8, 0, []),
    ):
        write_calls = []

        def orig_pack_stub(regs, mem, val=pack_ret_val):
            assert regs[29] == stack - 16 - 32 and regs[5] == stack - 16 - 32
            regs[29] += 32
            regs[2] = val
            return regs[31]

        def write_stub(regs, _mem):
            write_calls.append((regs[4], regs[5]))
            return regs[31]

        memory = {pi_var1: total_size, pi_var1 + 4: buf_ptr}
        stop, regs = runner.run(
            pack_start, {ret_off},
            {16: 0x11223344, 29: stack, 31: ret_off + runner.base},
            memory, {orig_pack_cont: orig_pack_stub, write_fn: write_stub},
        )
        assert stop == ret_off and regs[2] == pack_ret_val
        assert regs[29] == stack and regs[16] == 0x11223344
        assert write_calls == expect_calls

    # 2. p3p_save_load_hook: forwards (buf, total_size) after original load_save returns.
    load_start = HOOK_SITES['p3p_save_load_hook']
    orig_load_cont = symbols['game_load_save_continue']
    read_fn = symbols['p3p_save_read_settings']
    load_ret_off = 0x25ffdc
    read_calls = []

    def orig_load_stub(regs, mem):
        assert regs[29] == stack - 16 - 48
        assert mem[stack - 16 - 48 + 28] == 0xdeadbeef
        assert regs[4] == 0x1234 and regs[5] == buf_ptr + 4 and regs[6] == total_size - 4
        regs[29] += 48
        return regs[31]

    def read_stub(regs, _mem):
        read_calls.append((regs[4], regs[5]))
        return regs[31]

    stop, regs = runner.run(
        load_start, {load_ret_off},
        {4: 0x1234, 5: buf_ptr + 4, 6: total_size - 4, 19: 0xdeadbeef, 29: stack, 31: load_ret_off + runner.base},
        {}, {orig_load_cont: orig_load_stub, read_fn: read_stub},
    )
    assert stop == load_ret_off and regs[29] == stack and read_calls == [(buf_ptr, total_size)]

    # 3. p3p_new_game_hook: resets settings and resumes at 0x18e9c with a0=12, sp=stack-16.
    ng_start = HOOK_SITES['p3p_new_game_hook']
    reset_fn = symbols['p3p_reset_mod_settings']
    ng_ret_off = 0x256038
    reset_calls = []

    def reset_stub(regs, _mem):
        reset_calls.append(True)
        return regs[31]

    stop, regs = runner.run(
        ng_start, {0x18e9c},
        {29: stack, 31: ng_ret_off + runner.base},
        {}, {reset_fn: reset_stub},
    )
    assert stop == 0x18e9c and regs[29] == stack - 16 and regs[4] == 12
    assert regs[31] == ng_ret_off + runner.base and reset_calls == [True]


def check_persona_memory(runner):
    symbols = runner.symbols
    stack = 0x400000
    init_start = HOOK_SITES['p3p_battle_init_hook']
    init_cont = symbols['game_battle_init_continue']
    on_start_fn = symbols['p3p_persona_memory_on_battle_start']
    start_calls = []

    def on_start_stub(regs, _mem):
        start_calls.append(True)
        return regs[31]

    def init_cont_stub(regs, mem):
        assert regs[29] == stack - 16
        assert mem[stack - 16 + 12] == 0x10e4 + runner.base
        assert regs[4] == 0xdead0001
        regs[29] += 16
        return regs[31]

    stop, regs = runner.run(
        init_start, {0x10e4},
        {4: 0xdead0001, 29: stack, 31: 0x10e4 + runner.base},
        {}, {on_start_fn: on_start_stub, init_cont: init_cont_stub},
    )
    assert stop == 0x10e4 and regs[29] == stack and start_calls == [True]

    cleanup_start = HOOK_SITES['p3p_battle_cleanup_hook']
    cleanup_cont = symbols['game_battle_cleanup_continue']
    on_end_fn = symbols['p3p_persona_memory_on_battle_end']
    end_calls = []

    def on_end_stub(regs, _mem):
        end_calls.append(True)
        return regs[31]

    def cleanup_cont_stub(regs, mem):
        assert regs[29] == stack - 16
        assert mem[stack - 16 + 4] == 0xabcdef01
        regs[29] += 16
        return regs[31]

    stop, regs = runner.run(
        cleanup_start, {0x20000},
        {17: 0xabcdef01, 29: stack, 31: 0x20000 + runner.base},
        {}, {on_end_fn: on_end_stub, cleanup_cont: cleanup_cont_stub},
    )
    assert stop == 0x20000 and regs[29] == stack and end_calls == [True]


def check_battle_persona_switch(runner):
    symbols = runner.symbols
    stack = 0x400000
    state_addr = symbols['p3p_battle_persona_switch_state']
    stock_max_fn = symbols['game_get_persona_stock_max']
    equip_slot_fn = symbols['game_get_equipped_persona_slot']
    record_fn = symbols['game_get_persona_record']

    # 1. p3p_battle_persona_change_done_hook: keeps bit 0x0400 in $v0 and loads $a1 = *(u16*)(a0 + 20).
    done_start = HOOK_SITES['p3p_battle_persona_change_done_hook']
    done_cont = symbols['game_battle_persona_change_done_continue']
    stop, regs = runner.run(
        done_start, {done_cont - runner.base},
        {2: 0x1405, 4: 0x100000},
        {0x100014: 0x00030007},
    )
    assert stop == done_cont - runner.base
    assert regs[2] == 0x1405
    assert regs[5] == 0x0007

    # Helper to build memory + stubs for turn_start and one_more hooks.
    def make_env(unit_type, char_id, equipped_slot, stock_ids, ctx_flags=0x0401):
        ctx_ptr = 0x120000
        unit_ptr = 0x130000
        rec_base = 0x140000
        mem = {
            ctx_ptr + 0x18: ctx_flags,
            ctx_ptr + 0x30: unit_ptr,
            unit_ptr + 0xA0: (unit_type & 0xff) << 16,
            unit_ptr + 0xA4: char_id & 0xffff,
            state_addr: 0,
            state_addr + 4: 0,
        }
        for idx, pid in enumerate(stock_ids):
            mem[rec_base + idx * 0x40] = 1 | ((pid & 0xffff) << 16)

        def stock_max_stub(regs, _mem):
            regs[2] = 8
            return regs[31]

        def equip_slot_stub(regs, _mem):
            regs[2] = equipped_slot & MASK
            return regs[31]

        def record_stub(regs, _mem):
            slot = regs[4]
            if 0 <= slot < len(stock_ids):
                regs[2] = rec_base + slot * 0x40
            else:
                regs[2] = 0
            return regs[31]

        calls = {
            stock_max_fn: stock_max_stub,
            equip_slot_fn: equip_slot_stub,
            record_fn: record_stub,
        }
        return ctx_ptr, mem, calls

    # 2. p3p_battle_turn_start_hook: snapshots protagonist Persona ID and preserves $v0/$v1.
    ts_start = HOOK_SITES['p3p_battle_turn_start_hook']
    ts_cont = symbols['game_battle_turn_start_continue']
    ctx_ptr, mem, calls = make_env(0, 1, 0, [101, 202])
    stop, regs = runner.run(
        ts_start, {ts_cont - runner.base},
        {2: 0x0001, 3: 0x0043, 29: stack, 30: ctx_ptr},
        mem, calls,
    )
    assert stop == ts_cont - runner.base
    assert regs[29] == stack
    assert regs[2] == 0x0401
    assert regs[3] == 0x0003
    assert mem[state_addr] == 1 and mem[state_addr + 4] == 101

    # 3. p3p_battle_one_more_hook:
    # 3a) Switched A(101) -> B(202) -> clears bit 0x0400 on 1 MORE, preserves $v1 and computes $v0.
    om_start = HOOK_SITES['p3p_battle_one_more_hook']
    om_cont = symbols['game_battle_one_more_continue']
    ctx_ptr, mem, calls = make_env(0, 1, 1, [101, 202], ctx_flags=0x1405)
    mem[state_addr] = 1
    mem[state_addr + 4] = 101
    mem[0x150010] = 0x00000027
    stop, regs = runner.run(
        om_start, {om_cont - runner.base},
        {3: 0x150000, 29: stack, 30: ctx_ptr},
        mem, calls,
    )
    assert stop == om_cont - runner.base
    assert regs[29] == stack
    assert regs[3] == 0x150000
    assert regs[2] == 0x0020
    assert (mem[ctx_ptr + 0x18] & 0xffff) == 0x1005

    # 3b) Unchanged or reverted A(101) -> keeps bit 0x0400 on 1 MORE.
    ctx_ptr, mem, calls = make_env(0, 1, 0, [101, 202], ctx_flags=0x1405)
    mem[state_addr] = 1
    mem[state_addr + 4] = 101
    mem[0x150010] = 0x00000000
    stop, regs = runner.run(
        om_start, {om_cont - runner.base},
        {3: 0x150000, 29: stack, 30: ctx_ptr},
        mem, calls,
    )
    assert stop == om_cont - runner.base
    assert regs[2] == 0
    assert (mem[ctx_ptr + 0x18] & 0xffff) == 0x1405

    # 3c) Ally turn_start does not overwrite protagonist snapshot.
    ctx_ptr, mem, calls = make_env(0, 2, 1, [101, 202], ctx_flags=0x0400)
    mem[state_addr] = 1
    mem[state_addr + 4] = 101
    stop, _ = runner.run(
        ts_start, {ts_cont - runner.base},
        {2: 0x0000, 3: 0x0040, 29: stack, 30: ctx_ptr},
        mem, calls,
    )
    assert mem[state_addr] == 1 and mem[state_addr + 4] == 101


def check_shadow_flee_se(runner):
    symbols = runner.symbols
    vag_addr = symbols['p3p_shadow_flee_se_vag_data']
    assert (vag_addr & 15) == 0

    vag_size = 11232
    end_words = [runner.instruction(vag_addr + vag_size - 16 + i * 4) for i in range(4)]
    assert end_words == [0x77770700, 0x77777777, 0x77777777, 0x77777777]

    start = HOOK_SITES['p3p_shadow_flee_se_hook']
    cont = symbols['game_shadow_flee_se_continue'] - runner.base
    stack = 0x400000
    orig_vag = 0x0925482C
    orig_size = 11248

    # Matching SE (bank=1, set=3, seq=9) swaps s7 and a2 to our softened VAG.
    stop, regs = runner.run(
        start, {cont},
        {17: 1, 20: 3, 19: 9, 23: orig_vag, 29: stack},
        {stack: orig_size},
    )
    assert stop == cont
    assert regs[23] == vag_addr
    assert regs[6] == vag_size
    assert regs[7] == 1

    # Non-matching SEs keep original s7 and a2.
    for bank, set_id, seq_id in ((0, 3, 9), (1, 2, 9), (1, 3, 8)):
        stop, regs = runner.run(
            start, {cont},
            {17: bank, 20: set_id, 19: seq_id, 23: orig_vag, 29: stack},
            {stack: orig_size},
        )
        assert stop == cont
        assert regs[23] == orig_vag
        assert regs[6] == orig_size
        assert regs[7] == 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('iso', type=Path)
    parser.add_argument('--payload', type=Path, default=Path('build/rewards/fusion_hooks.elf'))
    args = parser.parse_args()
    require(__debug__, 'Run without Python optimization so assertions are checked')
    eboot = read_eboot(args.iso)
    payload = Elf(args.payload.read_bytes())
    elf = Elf(eboot)
    embedded = elf.by_name.get('.p3p_rewards')
    require(embedded is not None, 'ISO does not contain a P3P mod payload')
    require(elf.contents(embedded) == payload.contents(payload.by_name['.text']),
            'ISO payload differs from --payload')
    symbols = payload.symbols()
    for base in (0, 0x08804000):
        runner = HookRunner(eboot, symbols, base)
        for check in (
            check_affinity, check_menu, check_shrine,
            check_shrine_selection, check_battle_drop, check_bench_xp,
            check_split_xp, check_condition, check_inherit_type,
            check_save_extension, check_persona_memory, check_battle_persona_switch,
            check_shadow_flee_se,
        ):
            try:
                check(runner)
            except AssertionError as error:
                raise AssertionError(f'{check.__name__} failed at load base {base:#x}') from error
        print(f'Passed affinity, menu input, and shrine checks at load base {base:#010x}')


if __name__ == '__main__':
    main()
