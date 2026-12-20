#!/usr/bin/env python3
"""Check UCKS45140 v1.00 hooks offline at both load bases."""

import argparse
from pathlib import Path

from checks import affinity, analyze, commu, condition, fusion, golden_shadow, menu, persona, rewards, save, shadow_flee_se, shrine, shuffle, tactics
from checks.runner import HookRunner
from common.binary import require
from common.elf import Elf
from common.iso9660 import file_extent
from common.ucks45140 import DEFAULT_PAYLOAD, PAYLOAD_SECTION


GROUPS = {
    'affinity': (affinity.check_affinity,),
    'menu': (menu.check_menu,),
    'shrine': (shrine.check_shrine, shrine.check_shrine_selection),
    'rewards': (rewards.check_battle_drop, rewards.check_bench_xp, rewards.check_split_xp),
    'condition': (condition.check_condition,),
    'fusion': (fusion.check_inherit_type,),
    'save': (save.check_save_extension,),
    'persona': (persona.check_persona_memory, persona.check_battle_persona_switch),
    'analyze': (analyze.check_instant_analyze,),
    'shuffle': (shuffle.check_shuffle_manual,),
    'golden_shadow': (golden_shadow.check_golden_shadow_stealth,),
    'tactics': (tactics.check_default_tactics,),
    'shadow_flee_se': (shadow_flee_se.check_shadow_flee_se,),
    'commu': (commu.check_commu_warp,),
}


def read_eboot(image):
    with image.open('rb') as source:
        offset, size = file_extent(source, (b'PSP_GAME', b'SYSDIR', b'EBOOT.BIN'))
        source.seek(offset)
        return source.read(size)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('iso', type=Path, nargs='?')
    parser.add_argument('--payload', type=Path, default=DEFAULT_PAYLOAD)
    options = parser.add_mutually_exclusive_group()
    options.add_argument('--list', action='store_true', help='list available groups')
    options.add_argument('--only', metavar='GROUPS', help='comma-separated groups, e.g. save,persona')
    args = parser.parse_args()
    if args.list:
        for name, checks in GROUPS.items():
            print(name, *(check.__name__ for check in checks))
        return
    if args.iso is None:
        parser.error('iso is required for verification')
    selected = GROUPS if args.only is None else {name.strip() for name in args.only.split(',')}
    for name in selected:
        if name not in GROUPS:
            parser.error(f'unknown group {name!r}, see --list')
    checks = [check for name, group in GROUPS.items() if name in selected for check in group]
    require(__debug__, 'Run without Python optimization so assertions are checked')
    eboot = read_eboot(args.iso)
    payload = Elf(args.payload.read_bytes())
    elf = Elf(eboot)
    embedded = elf.by_name.get(PAYLOAD_SECTION)
    require(embedded is not None, 'ISO does not contain a P3P mod payload')
    require(elf.contents(embedded) == payload.contents(payload.by_name['.text']),
            'ISO payload differs from --payload')
    symbols = payload.symbols()
    bases = (0, 0x08804000)
    for base in bases:
        runner = HookRunner(eboot, symbols, base)
        for check in checks:
            try:
                check(runner)
            except AssertionError as error:
                raise AssertionError(f'{check.__name__} failed at load base {base:#010x}') from error
    print(f'PASS  {len(checks)} checks × {len(bases)} bases')


if __name__ == '__main__':
    main()
