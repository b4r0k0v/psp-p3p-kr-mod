#ifndef P3P_COMMON_SETTINGS_H
#define P3P_COMMON_SETTINGS_H

#include <stdint.h>

extern volatile uint32_t p3p_xp_mode;
extern volatile uint32_t p3p_money_mode;
extern volatile uint32_t p3p_bench_xp;
extern volatile uint32_t p3p_battle_drop_100;
extern volatile uint32_t p3p_always_great;
extern volatile uint32_t p3p_ignore_inherit_type;
extern volatile uint32_t p3p_shrine_wait_one_day;
extern volatile uint32_t p3p_community_affinity_zero;
extern volatile uint32_t p3p_persona_restore;
extern volatile uint32_t p3p_instant_analyze;
extern volatile uint32_t p3p_shuffle_manual;
extern volatile uint32_t p3p_tactics_initialized;
extern volatile uint32_t p3p_golden_shadow_stealth;

extern void p3p_apply_always_great(void);
extern void p3p_persona_memory_reset(void);
extern void p3p_init_default_tactics(void);

#endif /* P3P_COMMON_SETTINGS_H */
