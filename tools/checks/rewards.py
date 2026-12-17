from .runner import HOOK_SITES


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
