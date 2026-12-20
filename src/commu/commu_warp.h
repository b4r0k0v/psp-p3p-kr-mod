#ifndef P3P_COMMU_WARP_H
#define P3P_COMMU_WARP_H

#include <stdint.h>

enum {
    P3P_COMMU_MAX_ITEMS = 24,
    P3P_COMMU_VISIBLE_ROWS = 6,
    P3P_COMMU_BTN_SELECT = 0x0001u,
    P3P_COMMU_BTN_UP = 0x0010u,
    P3P_COMMU_BTN_DOWN = 0x0040u,
    P3P_COMMU_BTN_CIRCLE = 0x2000u,
    P3P_COMMU_BTN_CROSS = 0x4000u,
    P3P_COMMU_PRIO_SAME_MAP = 0,
    P3P_COMMU_PRIO_NORMAL_NPC = 1,
    P3P_COMMU_PRIO_SPECIAL = 2,
};

typedef struct {
    uint16_t cid;
    uint16_t rank;
    uint16_t order;
    uint16_t major;
    uint16_t minor;
    uint16_t entry;
    uint8_t priority;
    uint8_t pad;
} P3pCommuCandidate;

_Static_assert(sizeof(P3pCommuCandidate) == 14, "P3pCommuCandidate layout mismatch");

typedef struct {
    uint8_t open;
    uint8_t hint_visible;
    uint8_t field_ticked;
    uint8_t pending_warp;
    uint8_t count;
    uint8_t cursor;
    uint8_t scroll;
    uint8_t pad;
    uint32_t owner_fld;
    uint16_t warp_major;
    uint16_t warp_minor;
    uint16_t warp_entry;
    uint16_t warp_pad;
    P3pCommuCandidate items[P3P_COMMU_MAX_ITEMS];
} P3pCommuState;

_Static_assert(sizeof(P3pCommuState) <= 384, "P3pCommuState exceeds payload allocation");

typedef struct {
    int (*is_female)(void);
    int (*flag_get)(int flag);
    int (*get_day_index)(void);
    int (*get_dow)(int day_index);
    void (*day_to_md)(int day_index, uint32_t *out_month, uint32_t *out_day);
    int (*is_date_range)(int day_index, int start_month, int start_day,
                         int end_month, int end_day);
    uint8_t (*get_time)(void);
    int (*check_day_mask)(uint32_t day_mask);
    int (*get_stat)(int16_t stat_id);
    int32_t (*get_money)(void);
    unsigned (*item_count)(int item);
    int (*cmm_is_open)(uint16_t cid);
    uint16_t (*cmm_rank)(uint16_t cid);
    int (*cmm_can_rank_up)(uint16_t cid);
    int (*cmm_is_reversed)(uint16_t cid);
    int (*cmm_is_broken)(uint16_t cid);
    int (*cmm_club_id)(int kind);
    int (*cmm_resolve_id)(int16_t cid);
    int (*cmm_has_event)(uint16_t cid);
    uint16_t (*cmm_order)(uint16_t cid);
    const void *(*npc_m_table)(int slot);
    const void *(*npc_d_table)(int slot);
    int (*get_current_map)(uint32_t *major, uint32_t *minor);
    int (*can_transition)(void);
    void (*fade_out)(int type, int frames);
    void (*fade_in)(int type, int frames);
    int (*fade_is_done)(void);
    void (*do_warp)(uint32_t major, uint32_t minor, uint32_t entry);
    void (*play_se)(int se_id);
} P3pCommuEnv;

extern P3pCommuState p3p_commu_warp_state;

void p3p_commu_reset_state(P3pCommuState *state);
int p3p_commu_collect(const P3pCommuEnv *env, P3pCommuCandidate *out, int max_out);
int p3p_commu_handle_input(P3pCommuState *state, const P3pCommuEnv *env,
                           uint32_t edges, uint32_t owner_fld);

void p3p_commu_reset(void);
int p3p_commu_field_update(uint8_t *fld);
void p3p_commu_draw(void);

#endif /* P3P_COMMU_WARP_H */
