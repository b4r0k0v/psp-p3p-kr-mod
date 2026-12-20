from .runner import HOOK_SITES


def check_commu_warp(runner):
    symbols = runner.symbols
    stack = 0x400000
    fld = 0x500000
    fld_sub = 0x510000

    field_start = HOOK_SITES['p3p_commu_field_hook']
    field_cont = symbols['game_field_state14_continue'] - runner.base
    field_ret = symbols['game_field_state14_return'] - runner.base
    update_fn = symbols['p3p_commu_field_update']
    assert field_cont == 0x1910d0
    assert field_ret == 0x1911b0

    # 1. NULL fld_sub skips directly to state14 return without calling update.
    calls = []

    def update_stub(regs, _mem, ret_val=0):
        calls.append(regs[4])
        regs[2] = ret_val
        return regs[31]

    stop, regs = runner.run(
        field_start, {field_cont, field_ret},
        {18: fld, 29: stack, 31: 0x123456},
        {fld + 28: 0},
        {update_fn: update_stub},
    )
    assert stop == field_ret and regs[29] == stack and regs[4] == 0 and calls == []

    # 2. Normal frame (update returns 0) continues to 0x1910d0 with $a0 == fld_sub.
    stop, regs = runner.run(
        field_start, {field_cont, field_ret},
        {18: fld, 29: stack, 31: 0x123456},
        {fld + 28: fld_sub},
        {update_fn: lambda r, m: update_stub(r, m, 0)},
    )
    assert stop == field_cont and regs[29] == stack and regs[4] == fld_sub
    assert regs[31] == 0x123456 and calls == [fld]

    # 3. Consumed frame (update returns 1) returns cleanly to 0x1911b0.
    calls.clear()
    stop, regs = runner.run(
        field_start, {field_cont, field_ret},
        {18: fld, 29: stack, 31: 0x123456},
        {fld + 28: fld_sub},
        {update_fn: lambda r, m: update_stub(r, m, 1)},
    )
    assert stop == field_ret and regs[29] == stack and regs[4] == fld_sub
    assert regs[31] == 0x123456 and calls == [fld]

    # 4. p3p_commu_destroy_hook resets state and continues at 0x190ba4.
    destroy_start = HOOK_SITES['p3p_commu_destroy_hook']
    destroy_cont = symbols['game_field_destroy_continue'] - runner.base
    reset_fn = symbols['p3p_commu_reset']
    assert destroy_cont == 0x190ba4
    reset_calls = []

    def reset_stub(regs, _mem):
        reset_calls.append(True)
        return regs[31]

    mem = {}
    stop, regs = runner.run(
        destroy_start, {destroy_cont},
        {4: fld, 16: 0xdeadbeef, 29: stack, 31: 0x654321},
        mem,
        {reset_fn: reset_stub},
    )
    assert stop == destroy_cont and regs[29] == stack - 16
    assert regs[4] == fld and regs[31] == 0x654321
    assert mem[stack - 16] == 0xdeadbeef and reset_calls == [True]
