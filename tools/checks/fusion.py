from .runner import HOOK_SITES


def check_inherit_type(runner):
    toggle = runner.symbols['p3p_ignore_inherit_type']
    start = HOOK_SITES['p3p_fusion_inherit_type_hook']
    stop_addr = 0x5743c
    for enabled, v1, expected_v0, expected_v1 in (
        (0, 0, 0, 0),
        (0, 200, 1600, 400),
        (1, 0, 800, 200),
        (1, 200, 1600, 400),
    ):
        stop, regs = runner.run(start, {stop_addr}, {3: v1}, {toggle: enabled})
        assert stop == stop_addr and regs[2] == expected_v0 and regs[3] == expected_v1
