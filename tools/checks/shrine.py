from .runner import HOOK_SITES, MASK


def check_shrine(runner):
    script, context, stack = 0x200000, 0x300000, 0x400000
    result, saved_count = context + 0x110, 0x500000
    start = HOOK_SITES['p3p_shrine_wait_hook']
    default_caller = runner.symbols['game_flow_command_return'] - runner.base
    # Only the signature words read by the guard need to be present in this fixture.
    signature = {
        163: 0x00040007, 351: 0x0009001d, 352: 0x00000008, 355: 0x002e0008,
        354: 0x005e001d, 359: 0x005e001d, 371: 0x005e001d,
    }

    def read_counter(regs, memory):
        assert regs[29] in (stack - 16, stack - 32)
        memory[result] = memory[saved_count]
        return_address = memory[regs[29]]
        regs[2], regs[29] = 1, regs[29] + 16
        return return_address

    def exercise(enabled, index, counter, *, count_id=94, valid_signature=True, caller=default_caller):
        memory = {
            context + 0x124: script, saved_count: counter,
            runner.symbols['p3p_shrine_wait_one_day']: enabled,
        }
        memory.update({script + index * 4: word for index, word in signature.items()})
        if not valid_signature:
            memory[script + 351 * 4] = 0
        if count_id != 94:
            memory[script + (index - 1) * 4] = (count_id << 16) | 29
        link = caller + runner.base
        stop, regs = runner.run(
            start, {caller}, {17: context, 19: index, 29: stack, 31: link}, memory,
            {runner.symbols['game_flow_get_variable_continue']: read_counter},
        )
        assert stop == caller and regs[29] == stack and regs[31] == link and regs[2] == 1
        assert memory[saved_count] == counter
        return memory[result]

    for index in (355, 360, 372):
        for counter in (0, 1, 2, 3, 4, 5, 6, 7, MASK):
            assert exercise(1, index, counter) == (6 if 2 <= counter <= 5 else counter)
            assert exercise(0, index, counter) == counter
        assert exercise(1, index, 2, count_id=93) == 2
        assert exercise(1, index, 2, valid_signature=False) == 2
        assert exercise(1, index, 2, caller=0x172820) == 2
    assert exercise(1, 601, 2) == 2


def check_shrine_selection(runner):
    context, code, stack = 0x300000, 0x200000, 0x400000
    start = HOOK_SITES['p3p_shrine_selection_hook']
    original = runner.symbols['game_flow_random_continue'] - runner.base
    choose = runner.symbols['p3p_shrine_choose_card'] - runner.base
    link = runner.symbols['game_flow_command_return']
    signature = {163: 0x00040007, 355: 0x002e0008, 423: 0x50040008, 444: 0x00ff001d}

    def exercise(index, return_address, words, selected):
        memory = {context + 0x124: code}
        memory.update({code + i * 4: word for i, word in words.items()})
        before = memory.copy()
        stop, regs = runner.run(
            start, {original, choose}, {17: context, 19: index, 29: stack, 31: return_address}, memory,
        )
        assert regs[31] == return_address
        if selected:
            assert stop == choose and regs[4] == context and regs[29] == stack
        else:
            assert stop == original and regs[29] == stack - 16
            before[stack - 12] = return_address
        assert memory == before

    exercise(445, link, signature, True)
    exercise(455, link, {}, False)
    exercise(445, link + 4, {}, False)
    for index in signature:
        exercise(445, link, {**signature, index: 0}, False)
