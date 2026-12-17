from .runner import HOOK_SITES, MASK


def check_affinity(runner):
    toggle = runner.symbols['p3p_community_affinity_zero']
    start = HOOK_SITES['p3p_community_affinity_hook']
    for threshold, accumulated in ((0, 0), (10, 0), (10, 9), (10, 10), (10, 11),
                                   (65535, 65534), (65535, 65535), (65535, MASK)):
        for enabled in (0, 1):
            memory = {toggle: enabled, 0x100010: threshold}
            before = memory.copy()
            stop, regs = runner.run(start, {0xc1c0, 0xc1d8}, {2: 0x100000, 17: accumulated}, memory)
            blocked = not enabled and accumulated < threshold
            assert stop == (0xc1d8 if blocked else 0xc1c0)
            assert regs[3] == int(blocked)
            assert memory == before and regs[17] == accumulated
