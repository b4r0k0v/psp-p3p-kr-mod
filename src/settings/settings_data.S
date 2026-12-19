.macro setting name
    .global \name
\name:
    .word 0
.endm

.text
.balign 4
.global p3p_reward_settings
p3p_reward_settings:
    .ascii "P3PRWD01"

# Menu order starts at XP because difficulty uses game flags.
    setting p3p_xp_mode
    setting p3p_money_mode
    setting p3p_bench_xp
    setting p3p_battle_drop_100
    setting p3p_always_great
    setting p3p_persona_restore
    setting p3p_instant_analyze
    setting p3p_shuffle_manual
    setting p3p_golden_shadow_stealth
    setting p3p_ignore_inherit_type
    setting p3p_shrine_wait_one_day
    setting p3p_community_affinity_zero
