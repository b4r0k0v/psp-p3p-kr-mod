from .runner import HOOK_SITES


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
    commu_reset_fn = symbols['p3p_commu_reset']
    load_ret_off = 0x25ffdc
    read_calls = []
    commu_resets = []

    def orig_load_stub(regs, mem):
        assert regs[29] == stack - 16 - 48
        assert mem[stack - 16 - 48 + 28] == 0xdeadbeef
        assert regs[4] == 0x1234 and regs[5] == buf_ptr + 4 and regs[6] == total_size - 4
        regs[29] += 48
        return regs[31]

    def read_stub(regs, _mem):
        read_calls.append((regs[4], regs[5]))
        return regs[31]

    def commu_reset_stub(regs, _mem):
        commu_resets.append(True)
        return regs[31]

    stop, regs = runner.run(
        load_start, {load_ret_off},
        {4: 0x1234, 5: buf_ptr + 4, 6: total_size - 4, 19: 0xdeadbeef, 29: stack, 31: load_ret_off + runner.base},
        {}, {orig_load_cont: orig_load_stub, read_fn: read_stub, commu_reset_fn: commu_reset_stub},
    )
    assert stop == load_ret_off and regs[29] == stack and read_calls == [(buf_ptr, total_size)]
    assert commu_resets == [True]

    # 3. p3p_new_game_hook: resets settings, sets default tactics, and resumes at 0x18e9c.
    ng_start = HOOK_SITES['p3p_new_game_hook']
    reset_fn = symbols['p3p_reset_mod_settings']
    init_tactics_fn = symbols['p3p_init_default_tactics']
    ng_ret_off = 0x256038
    reset_calls = []
    tactics_calls = []

    def reset_stub(regs, _mem):
        reset_calls.append(True)
        return regs[31]

    def tactics_stub(regs, _mem):
        tactics_calls.append(True)
        return regs[31]

    stop, regs = runner.run(
        ng_start, {0x18e9c},
        {29: stack, 31: ng_ret_off + runner.base},
        {}, {reset_fn: reset_stub, init_tactics_fn: tactics_stub, commu_reset_fn: commu_reset_stub},
    )
    assert stop == 0x18e9c and regs[29] == stack - 16 and regs[4] == 12
    assert regs[31] == ng_ret_off + runner.base
    assert reset_calls == [True] and tactics_calls == [True] and commu_resets == [True, True]
