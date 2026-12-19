from .runner import HOOK_SITES


def check_golden_shadow_stealth(runner):
    toggle = runner.symbols['p3p_golden_shadow_stealth']
    start = HOOK_SITES['p3p_golden_shadow_stealth_hook']
    stops = {0xDD808, 0xDD914}

    def run_case(flag, kind):
        memory = {toggle: flag}
        # Entry state at 0xDD800: a0 = kind, v0 = (kind << 4) - (kind << 2) = kind * 12.
        v0_in = kind * 12
        stop, regs = runner.run(start, stops, {2: v0_in, 4: kind}, memory, {})
        return stop, regs[2]

    # OFF: Golden Shadow (kind 3) continues normal detection with v0 = (36 - 3) << 2 = 132.
    stop, v0 = run_case(0, 3)
    assert stop == 0xDD808 and v0 == 132

    # ON: Golden Shadow (kind 3) jumps directly to detection-none return path (0xDD914).
    stop, _ = run_case(1, 3)
    assert stop == 0xDD914

    # ON: All other shadow kinds still execute original detection path with v0 = kind * 44.
    for kind in (1, 2, 4, 5):
        stop, v0 = run_case(1, kind)
        assert stop == 0xDD808 and v0 == kind * 44
