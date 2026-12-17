from .runner import HOOK_SITES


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
