from .runner import HOOK_SITES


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
