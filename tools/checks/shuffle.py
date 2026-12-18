from .runner import HOOK_SITES


def check_shuffle_manual(runner):
    symbols = runner.symbols
    toggle_addr = symbols['p3p_shuffle_manual']

    # 1. p3p_shuffle_pattern_hook: OFF keeps original pattern ($s2); ON forces Shuffle1 (0).
    pat_start = HOOK_SITES['p3p_shuffle_pattern_hook']
    pat_cont = symbols['game_shuffle_pattern_continue'] - runner.base
    ctx_hi = 0x510000
    for setting, expected_pattern in ((0, 3), (1, 0)):
        memory = {toggle_addr: setting, ctx_hi - 20752: 0, ctx_hi - 20764: 0xdeadbeef}
        stop, regs = runner.run(pat_start, {pat_cont}, {2: ctx_hi, 18: 3, 19: 5}, memory)
        assert stop == pat_cont
        assert regs[18] == expected_pattern
        assert memory[ctx_hi - 20752] == 5
        assert memory[ctx_hi - 20764] == expected_pattern

    # 2. p3p_shuffle_flip_hook: OFF sets a0=s2, a1=s1 -> continue; ON skips to flip_skip.
    flip_start = HOOK_SITES['p3p_shuffle_flip_hook']
    flip_cont = symbols['game_shuffle_flip_continue'] - runner.base
    flip_skip = symbols['game_shuffle_flip_skip'] - runner.base
    stop, regs = runner.run(flip_start, {flip_cont, flip_skip}, {17: 2, 18: 0x500000}, {toggle_addr: 0})
    assert stop == flip_cont and regs[4] == 0x500000 and regs[5] == 2
    stop, regs = runner.run(flip_start, {flip_cont, flip_skip}, {17: 2, 18: 0x500000}, {toggle_addr: 1})
    assert stop == flip_skip and regs[17] == 2 and regs[18] == 0x500000

    # 3. p3p_shuffle_orbit_start_hook: ON clears auto-spin bit, sets state=5, timer=0, wait=0.
    orb_start = HOOK_SITES['p3p_shuffle_orbit_start_hook']
    orb_cont = symbols['game_shuffle_orbit_start_continue'] - runner.base
    orb_skip = symbols['game_shuffle_orbit_start_skip'] - runner.base
    s3_addr = 0x50AD70
    a1_addr = 0x510000
    mem_off = {
        toggle_addr: 0,
        s3_addr: 0x00000003,
        s3_addr + 4: 0x12340005,
        a1_addr - 20768: 0,
        a1_addr - 20776: 0x00000007,
    }
    stop, regs = runner.run(orb_start, {orb_cont, orb_skip}, {5: a1_addr, 19: s3_addr}, mem_off)
    assert stop == orb_cont and regs[2] == 3 and regs[3] == 5

    mem_on = {
        toggle_addr: 1,
        s3_addr: 0x00000003,
        s3_addr + 4: 0x12340005,
        a1_addr - 20768: 0,
        a1_addr - 20776: 0x00000007,
    }
    stop, regs = runner.run(orb_start, {orb_cont, orb_skip}, {5: a1_addr, 19: s3_addr}, mem_on)
    assert stop == orb_skip
    assert mem_on[a1_addr - 20768] == 5
    assert mem_on[s3_addr] == 0x00000002
    assert (mem_on[a1_addr - 20776] & 0xffff) == 0
    assert (mem_on[s3_addr + 4] & 0xffff) == 0

    # 4. p3p_shuffle_input_hook: OFF uses 0x2000 edge check; ON delegates to p3p_shuffle_handle_input.
    inp_start = HOOK_SITES['p3p_shuffle_input_hook']
    inp_loop = symbols['game_shuffle_input_loop'] - runner.base
    inp_conf = symbols['game_shuffle_input_confirm'] - runner.base
    handle_fn = symbols['p3p_shuffle_handle_input']
    stack = 0x400000

    stop, _ = runner.run(inp_start, {inp_loop, inp_conf}, {2: 0x0020, 18: 0x500000, 29: stack}, {toggle_addr: 0})
    assert stop == inp_loop
    stop, _ = runner.run(inp_start, {inp_loop, inp_conf}, {2: 0x2000, 18: 0x500000, 29: stack}, {toggle_addr: 0})
    assert stop == inp_conf

    for handle_ret, expected_stop in ((0, inp_loop), (1, inp_conf)):
        calls_seen = []

        def handle_stub(regs, _mem, ret=handle_ret):
            calls_seen.append((regs[4], regs[5]))
            regs[2] = ret
            return regs[31]

        stop, regs = runner.run(
            inp_start, {inp_loop, inp_conf},
            {2: 0x0080, 18: 0x500000, 29: stack},
            {toggle_addr: 1},
            {handle_fn: handle_stub},
        )
        assert stop == expected_stop
        assert calls_seen == [(0x500000, 0x0080)]
        assert regs[29] == stack

    # 5. p3p_shuffle_layout_hook: ON routes 2-card layout to 0x149e34; >=3 and OFF use 0x149dbc.
    lay_start = HOOK_SITES['p3p_shuffle_layout_hook']
    lay_cont = symbols['game_shuffle_layout_continue'] - runner.base
    lay_2card = symbols['game_shuffle_layout_2card'] - runner.base

    stop, regs = runner.run(lay_start, {lay_cont, lay_2card}, {17: 2}, {toggle_addr: 1})
    assert stop == lay_2card and regs[2] == 0

    stop, regs = runner.run(lay_start, {lay_cont, lay_2card}, {17: 3}, {toggle_addr: 1})
    assert stop == lay_cont and regs[3] == 0 and regs[2] == 1

    stop, regs = runner.run(lay_start, {lay_cont, lay_2card}, {17: 2}, {toggle_addr: 0})
    assert stop == lay_cont and regs[3] == 0xffffffff and regs[2] == 0
