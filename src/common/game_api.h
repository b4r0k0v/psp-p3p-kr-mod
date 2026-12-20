#ifndef P3P_COMMON_GAME_API_H
#define P3P_COMMON_GAME_API_H

#include <stdint.h>

/* Input / route / time / audio */
extern volatile uint32_t game_button_edges;
extern volatile uint32_t game_fusion_button_edges;
extern int game_is_female_route(void);
extern uint32_t game_time_us(void);
extern void game_play_se(int a0, int a1, int a2, int se_id);

/* Flags / flow script */
extern int game_flag_get(int flag);
extern void game_flag_set(int flag_id, int value);
extern int game_get_flow_variable(int index);

/* Condition / stamina / party availability */
extern int game_is_member_available(int char_id);
extern void game_set_condition(int16_t char_id, uint16_t cond);
extern uint16_t game_get_max_stamina(int16_t char_id);
extern void game_set_stamina(int16_t char_id, int16_t val);

/* Battle / camp / enemy state pointers */
extern const uint8_t * volatile game_enemy_table_ptr;
extern uint8_t * volatile game_battle_state_ptr;
extern uint8_t * volatile game_camp_state_ptr;

/* Persona / companion / XP */
extern int32_t game_get_persona_stock_max(void);
extern int16_t game_get_equipped_persona_slot(void);
extern const uint8_t *game_get_persona_record(int16_t slot);
extern int32_t game_equip_persona(int16_t slot);
extern void game_promote_equipped_persona(void);
extern uint8_t *game_companion_record(int char_id);
extern uint32_t game_persona_level(const uint8_t *rec);
extern uint32_t game_persona_exp(const uint8_t *rec);
extern uint32_t game_persona_exp_for_level(const uint8_t *rec, uint32_t lv);
extern int32_t game_calc_base_xp(uint32_t lv, const uint8_t *battle_input);
extern void game_persona_calc_level_up(uint8_t *rec, uint8_t *out_lvlup, int32_t delta_exp);
extern void game_persona_add_exp(uint8_t *rec, int32_t delta_exp);
extern int game_persona_can_level_up(const uint8_t *rec);
extern void game_persona_apply_level_up(uint8_t *rec, const uint8_t *lvlup);

/* Items / skills / BMD text */
extern const uint8_t *game_item_record(int item);
extern unsigned game_item_count(int item);
extern const char *game_item_name(int item);
extern volatile int32_t game_skill_help_handle;
extern unsigned game_bmd_count(int handle);
extern const char *game_skill_name(unsigned skill_id);

/* Fusion */
extern void game_fusion_open_help(uint8_t *owner);
extern void game_fusion_close_help(uint8_t *owner, int play_sound);

/* Shuffle */
extern int game_shuffle_card_idle(const void *card);
extern void game_shuffle_orbit_move(void *ctx, int card_idx, uint32_t frames,
                                    const void *center, const void *axis1,
                                    const void *axis2, float start_deg,
                                    float end_deg);

/* Field / calendar / community */
extern uint8_t * volatile game_scene_mgr_ptr;
extern const void *game_npc_cmm_table[31 * 2];
extern int game_get_current_map(uint32_t *major, uint32_t *minor);
extern int game_has_pending_bind(void);
extern int game_field_has_shortcut(const void *fld_sub);
extern void game_scheduler_mark_field_change(void);
extern void game_request_field_change(uint32_t major, uint32_t minor,
                                      uint32_t entry, uint32_t arg3);
extern int game_get_day_index(void);
extern int game_get_dow(int day_index);
extern void game_day_to_month_day(int day_index, uint32_t *out_month, uint32_t *out_day);
extern int game_is_date_range(int day_index, int start_month, int start_day,
                              int end_month, int end_day);
extern uint8_t game_get_time_of_day(void);
extern int game_check_npc_day_mask(uint32_t day_mask);
extern int game_get_social_stat(int16_t stat_id);
extern int32_t game_get_money(void);
extern int game_cmm_is_open(uint16_t cid);
extern uint16_t game_cmm_rank(uint16_t cid);
extern int game_cmm_can_rank_up(uint16_t cid);
extern int game_cmm_is_reversed(uint16_t cid);
extern int game_cmm_is_broken(uint16_t cid);
extern int game_cmm_club_id(int club_kind);
extern int game_cmm_resolve_id(int16_t cid);
extern const void *game_cmm_find_event(uint16_t type, int16_t cid);
extern const uint16_t *game_cmm_format(uint16_t cid);
extern const char *game_cmm_name(uint16_t cid);
extern void game_fade_start(int type, int frames);
extern void game_fade_in_start(int type, int frames);
extern int game_fade_is_done(void);

#endif /* P3P_COMMON_GAME_API_H */
