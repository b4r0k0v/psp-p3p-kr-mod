from .runner import HOOK_SITES, MASK


def check_persona_memory(runner):
    symbols = runner.symbols
    stack = 0x400000
    init_start = HOOK_SITES['p3p_battle_init_hook']
    init_cont = symbols['game_battle_init_continue']
    on_start_fn = symbols['p3p_persona_memory_on_battle_start']
    drop_reset_fn = symbols['p3p_battle_drop_reset']
    start_calls = []
    init_drop_reset_calls = []

    def on_start_stub(regs, _mem):
        start_calls.append(True)
        return regs[31]

    def on_init_drop_reset_stub(regs, _mem):
        init_drop_reset_calls.append(True)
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
        {}, {
            on_start_fn: on_start_stub,
            drop_reset_fn: on_init_drop_reset_stub,
            init_cont: init_cont_stub,
        },
    )
    assert stop == 0x10e4 and regs[29] == stack
    assert start_calls == [True] and init_drop_reset_calls == [True]

    cleanup_start = HOOK_SITES['p3p_battle_cleanup_hook']
    cleanup_cont = symbols['game_battle_cleanup_continue']
    on_end_fn = symbols['p3p_persona_memory_on_battle_end']
    end_calls = []
    cleanup_drop_reset_calls = []

    def on_end_stub(regs, _mem):
        end_calls.append(True)
        return regs[31]

    def on_cleanup_drop_reset_stub(regs, _mem):
        cleanup_drop_reset_calls.append(True)
        return regs[31]

    def cleanup_cont_stub(regs, mem):
        assert regs[29] == stack - 16
        assert mem[stack - 16 + 4] == 0xabcdef01
        regs[29] += 16
        return regs[31]

    stop, regs = runner.run(
        cleanup_start, {0x20000},
        {17: 0xabcdef01, 29: stack, 31: 0x20000 + runner.base},
        {}, {
            on_end_fn: on_end_stub,
            drop_reset_fn: on_cleanup_drop_reset_stub,
            cleanup_cont: cleanup_cont_stub,
        },
    )
    assert stop == 0x20000 and regs[29] == stack
    assert end_calls == [True] and cleanup_drop_reset_calls == [True]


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
