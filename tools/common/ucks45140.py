"""UCKS45140 v1.00 payload layout and hook sites."""

from pathlib import Path


DEFAULT_PAYLOAD = Path('build/mod/hooks.elf')
# Released ISOs use this section name for the entire mod payload.
PAYLOAD_SECTION = '.p3p_rewards'

# Module offset, original instruction pair, replacement symbol.

HOOKS = (
    (0x252B8C, (0x00A01021, 0x03E00008), 'p3p_base_xp_hook'),
    (0x252F70, (0x2A620063, 0x1440000A), 'p3p_persona_xp_hook'),
    (0x156614, (0x02111021, 0x3484967F), 'p3p_coin_hook'),
    (0x128850, (0x8C440004, 0x30832000), 'p3p_config_input_hook'),
    (0x126ECC, (0x27BDFF60, 0xAFB20048), 'p3p_config_draw_hook'),
    (0xC1B0, (0x94430010, 0x0223182B), 'p3p_community_affinity_hook'),
    (0x175AE8, (0x27BDFFF0, 0xAFBF0000), 'p3p_shrine_wait_hook'),
    (0x1757D4, (0x27BDFFF0, 0xAFBF0004), 'p3p_shrine_selection_hook'),
    (0x310F9C, (0xAFBF0014, 0xAFB40010), 'p3p_shrine_draw_hook'),
    (0x205C80, (0x00408821, 0x8FA30000), 'p3p_battle_drop_hook'),
    (0x2530AC, (0x27BDFFE0, 0xAFB00000), 'p3p_bench_xp_hook'),
    (0x254DE8, (0x27BDFF60, 0xAFB10094), 'p3p_split_xp_hook'),
    (0xA3E8, (0x27BDFFF0, 0xAFB10004), 'p3p_set_condition_hook'),
    (0x9E24, (0x27BDFFF0, 0xAFB00000), 'p3p_add_stamina_hook'),
    (0x17998, (0x27BDFFD0, 0xAFBF0020), 'p3p_day_condition_hook'),
    (0x25EEF0, (0x27BDFFE0, 0x03A02821), 'p3p_save_pack_hook'),
    (0x138A0, (0x27BDFFD0, 0xAFB3001C), 'p3p_save_load_hook'),
    (0x18E94, (0x27BDFFF0, 0x2404000C), 'p3p_new_game_hook'),
    (0x1B62A8, (0x27BDFFF0, 0xAFBF000C), 'p3p_battle_init_hook'),
    (0x1B615C, (0x27BDFFF0, 0xAFB10004), 'p3p_battle_cleanup_hook'),
    (0x1C7C88, (0x94850014, 0x7C025284), 'p3p_battle_persona_change_done_hook'),
    (0x1CB4D4, (0x34420400, 0x7C033184), 'p3p_battle_turn_start_hook'),
    (0x1CB3F0, (0x8C620010, 0x30420020), 'p3p_battle_one_more_hook'),
    (0x1CCC54, (0x1040005B, 0x00000000), 'p3p_instant_analyze_hook'),
    (0x14AE60, (0xAC53AEF0, 0xAC52AEE4), 'p3p_shuffle_pattern_hook'),
    (0x149DB4, (0x2623FFFD, 0x2C620006), 'p3p_shuffle_layout_hook'),
    (0x15170C, (0x02402021, 0x02202821), 'p3p_shuffle_flip_hook'),
    (0x1513DC, (0x96620000, 0x24030005), 'p3p_shuffle_orbit_start_hook'),
    (0x151230, (0x30422000, 0x5040FFA3), 'p3p_shuffle_input_hook'),
    (0xDD800, (0x00441023, 0x00021080), 'p3p_golden_shadow_stealth_hook'),
    (0xA018, (0xA6030008, 0xA2000014), 'p3p_default_tactics_hook'),
    (0x2B3C5C, (0x8FA60000, 0x24070001), 'p3p_shadow_flee_se_hook'),
    # Fusion preview and inheritance
    (0x57434, (0x000310C0, 0x00031840), 'p3p_fusion_inherit_type_hook'),
    (0x57608, (0x12E00042, 0x0040A021), 'p3p_fusion_pool_hook'),
    (0x4D0AC, (0x27BDFFC0, 0xAFB10034), 'p3p_fusion_input_hook'),
    (0x542A0, (0x02402021, 0x24050010), 'p3p_fusion_help_guide_hook'),
    # Community list and instant warp
    (0x1910C4, (0x8E44001C, 0x1080003A), 'p3p_commu_field_hook'),
    (0x190B9C, (0x27BDFFF0, 0xAFB00000), 'p3p_commu_destroy_hook'),
)
