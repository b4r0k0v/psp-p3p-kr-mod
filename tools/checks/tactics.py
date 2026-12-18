from .runner import HOOK_SITES


def check_default_tactics(runner):
    symbols = runner.symbols
    start = HOOK_SITES['p3p_default_tactics_hook']
    cont = symbols['game_default_tactics_continue'] - runner.base
    assert cont == 0xa020
    after_orig = 0xa024
    buf = 0x410000

    for cid in range(2, 11):
        memory = {
            buf + 4: 0x0000AABB,
            buf + 8: 0xCCDDFFFF,
            buf + 20: 0x11223300,
        }
        stop, regs = runner.run(
            start, {after_orig},
            {3: cid, 16: buf, 17: cid},
            memory,
        )
        assert stop == after_orig
        assert regs[3] == cid
        assert regs[16] == buf
        assert regs[17] == cid
        assert memory[buf + 4] == ((cid << 16) | 0x0000AABB)
        assert memory[buf + 8] == (0xCCDD0000 | cid)
        assert memory[buf + 20] == 0x11223304

    init_start = symbols['p3p_init_default_tactics'] - runner.base
    tactics_init_addr = symbols['p3p_tactics_initialized']
    set_tactics_fn = symbols['game_set_tactics']
    ret_off = 0x18e94
    stack = 0x400000
    tactics_calls = []

    def set_tactics_stub(regs, _mem):
        tactics_calls.append((regs[4], regs[5]))
        return regs[31]

    memory = {tactics_init_addr: 0}
    stop, regs = runner.run(
        init_start, {ret_off},
        {16: 0x55667788, 29: stack, 31: ret_off + runner.base},
        memory,
        {set_tactics_fn: set_tactics_stub},
    )
    assert stop == ret_off
    assert regs[16] == 0x55667788
    assert regs[29] == stack
    assert regs[31] == ret_off + runner.base
    assert tactics_calls == [(cid, 4) for cid in range(2, 11)]
    assert memory[tactics_init_addr] == 1
