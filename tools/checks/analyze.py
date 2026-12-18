from .runner import HOOK_SITES


def check_instant_analyze(runner):
    symbols = runner.symbols
    start = HOOK_SITES['p3p_instant_analyze_hook']
    wait_start = symbols['game_analyze_wait_start'] - runner.base
    complete_now = symbols['game_analyze_complete_now'] - runner.base
    toggle_addr = symbols['p3p_instant_analyze']

    # v0 == 0 (unanalyzed) & OFF -> start navigator wait loop (0x1ccdc4)
    stop, _ = runner.run(start, {wait_start, complete_now}, {2: 0}, {toggle_addr: 0})
    assert stop == wait_start

    # v0 == 0 (unanalyzed) & ON -> complete analyze immediately (0x1ccc5c)
    stop, _ = runner.run(start, {wait_start, complete_now}, {2: 0}, {toggle_addr: 1})
    assert stop == complete_now

    # v0 != 0 (already analyzed) -> always complete immediately regardless of toggle
    for setting in (0, 1):
        stop, _ = runner.run(start, {wait_start, complete_now}, {2: 1}, {toggle_addr: setting})
        assert stop == complete_now
