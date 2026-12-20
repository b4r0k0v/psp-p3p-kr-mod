#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "commu/commu_warp.h"
#include "ui/draw.h"

/* Satisfy payload-only globals on host */
P3pCommuState p3p_commu_warp_state;
const char commu_str_title[] = "TITLE";
const char commu_str_empty[] = "EMPTY";
const char commu_str_move[] = "MOVE";
const char commu_str_close[] = "CLOSE";
const P3pUiPalette p3p_ui_palettes[2] = {
    { 0x112742ffu, 0x2c6099ffu, 0xffc449ffu, 0xe4f3ffffu, 0x09192cffu, 0x5eb8f2ffu },
    { 0x42152effu, 0x873460ffu, 0xffde00ffu, 0xfde8f2ffu, 0x290b1cffu, 0xff8ab8ffu },
};

/* Mock game state */
typedef struct {
    int female;
    int flags[5120];
    int day_idx;
    int dow;
    uint8_t month;
    uint8_t day;
    uint8_t time;
    int school_day;
    int stats[3];
    int32_t money;
    unsigned items[2048];
    int open[32];
    uint16_t rank[32];
    uint16_t affinity[32];
    uint16_t req_affinity[32];
    int affinity_zero_setting;
    int reversed[32];
    int broken[32];
    int event_exists[32][7]; /* [cid][type] */
    uint16_t order[32];
    int sports_club;
    int culture_club;
    int ryoji_id;
    int amada_id;
    int sanada_id;
    uint32_t cur_major;
    uint32_t cur_minor;
    int can_trans;
    int fade_out_count;
    int fade_out_type;
    int fade_out_frames;
    int fade_in_count;
    int fade_in_type;
    int fade_in_frames;
    int fade_done;
    int warp_count;
    uint32_t last_major;
    uint32_t last_minor;
    uint32_t last_entry;
    int se_count;
    int last_se;
    int pending_bind;
    int draw_text_calls;
    const uint8_t *m_tables[31];
    const uint8_t *d_tables[31];
} Mock;

static Mock g;

volatile uint32_t game_button_edges;
uint8_t * volatile game_camp_state_ptr;
uint8_t * volatile game_battle_state_ptr;
uint8_t * volatile game_scene_mgr_ptr;
const void *game_npc_cmm_table[31 * 2];

static uint32_t g_scene_state[2];
static uint8_t g_scene_mgr[0x40];

static void reset_mock(void)
{
    memset(&g, 0, sizeof(g));
    memset(&p3p_commu_warp_state, 0, sizeof(p3p_commu_warp_state));
    memset(game_npc_cmm_table, 0, sizeof(game_npc_cmm_table));
    g.month = 5;
    g.day = 10;
    g.day_idx = 40;
    g.dow = 2; /* Tue */
    g.time = 4; /* After School */
    g.school_day = 1;
    g.cur_major = 6;
    g.cur_minor = 3;
    g.can_trans = 1;
    g.sports_club = 11;
    g.culture_club = 15;
    g.ryoji_id = 14;
    g.amada_id = 16;
    g.sanada_id = 23;
    for (int i = 1; i <= 27; ++i) {
        g.order[i] = (uint16_t)i;
        for (int t = 1; t <= 6; ++t)
            g.event_exists[i][t] = 1;
    }
    /* Specific Arcana orders */
    g.order[5] = 7;  /* Lovers */
    g.order[6] = 3;  /* Priestess */
    g.order[7] = 4;  /* Empress */
    g.order[8] = 22; /* Aeon */
    g.order[2] = 2;  /* Magician */
    g.order[3] = 5;  /* Emperor */
    g.order[4] = 6;  /* Hierophant */
    g.order[21] = 16;/* Devil */
    g.order[22] = 17;/* Tower */
    g.order[25] = 20;/* Sun */
    g.order[27] = 19;/* Moon */

    g_scene_state[0] = 0u;
    *(uint32_t **)(g_scene_mgr + 0x38) = g_scene_state;
    game_scene_mgr_ptr = g_scene_mgr;
    game_camp_state_ptr = 0;
    game_battle_state_ptr = 0;
    game_button_edges = 0u;
}

static int mock_is_female(void) { return g.female; }
static int mock_flag_get(int f) { return (f >= 0 && f < 5120) ? g.flags[f] : 0; }
static int mock_day_idx(void) { return g.day_idx; }
static int mock_dow(int d) { (void)d; return g.dow; }
static void mock_day_to_md(int d, uint32_t *m, uint32_t *dy)
{
    (void)d;
    assert(((uintptr_t)m & 3u) == 0u && ((uintptr_t)dy & 3u) == 0u);
    *m = (uint32_t)g.month;
    *dy = (uint32_t)g.day;
}
static int day_of_year_apr(int m, int d)
{
    static const int days[13] = { 0,31,28,31,30,31,30,31,31,30,31,30,31 };
    int total = d;
    int cur = m;
    while (cur != 4) {
        cur = (cur == 1) ? 12 : (cur - 1);
        total += days[cur];
    }
    return total;
}
static int mock_is_date_range(int d, int m1, int d1, int m2, int d2)
{
    (void)d;
    int cur = day_of_year_apr(g.month, g.day);
    return day_of_year_apr(m1, d1) <= cur && cur <= day_of_year_apr(m2, d2);
}
static uint8_t mock_get_time(void) { return g.time; }
static int mock_check_day_mask(uint32_t mask)
{
    int dow_ok = ((mask & 0x7fu) == 0u) || (((mask >> (g.dow & 7)) & 1u) != 0u);
    if (!dow_ok) return 0;
    if (mask & 0x80u) return g.school_day != 0;
    if (mask & 0x100u) return g.school_day == 0;
    return 1;
}
static int mock_get_stat(int16_t s) { return (s >= 0 && s < 3) ? g.stats[s] : 0; }
static int32_t mock_get_money(void) { return g.money; }
static unsigned mock_item_count(int item) { return (item >= 0 && item < 2048) ? g.items[item] : 0u; }
static int mock_cmm_is_open(uint16_t cid) { return cid < 32 ? g.open[cid] : 0; }
static uint16_t mock_cmm_rank(uint16_t cid) { return (cid < 32 && g.open[cid]) ? g.rank[cid] : 0u; }
static int mock_cmm_can_rank_up(uint16_t cid)
{
    if (cid >= 32 || !g.open[cid] || g.rank[cid] >= 10u) return 0;
    uint16_t req = g.affinity_zero_setting ? 0u : g.req_affinity[cid];
    return g.affinity[cid] >= req;
}
static int mock_cmm_is_reversed(uint16_t cid) { return cid < 32 ? g.reversed[cid] : 0; }
static int mock_cmm_is_broken(uint16_t cid) { return cid < 32 ? g.broken[cid] : 0; }
static int mock_cmm_club_id(int kind) { return kind == 0 ? g.sports_club : g.culture_club; }
static int mock_cmm_resolve_id(int16_t cid)
{
    if (cid == 14) return g.ryoji_id;
    if (cid == 16) return g.amada_id;
    if (cid == 23) return g.sanada_id;
    return cid;
}
static int mock_cmm_has_event(uint16_t cid)
{
    if (cid >= 32) return 0;
    int t = 3;
    if (g.open[cid]) {
        if (mock_cmm_can_rank_up(cid))
            t = (g.rank[cid] == 9u) ? 6 : 2;
        else
            t = 1;
    }
    return g.event_exists[cid][t];
}
static uint16_t mock_cmm_order(uint16_t cid) { return cid < 32 ? g.order[cid] : 0u; }
static const void *mock_npc_m(int slot) { return (slot >= 0 && slot < 31) ? g.m_tables[slot] : 0; }
static const void *mock_npc_d(int slot) { return (slot >= 0 && slot < 31) ? g.d_tables[slot] : 0; }
static int mock_get_cur_map(uint32_t *maj, uint32_t *minr)
{
    *maj = g.cur_major;
    *minr = g.cur_minor;
    return 1;
}
static int mock_can_trans(void) { return g.can_trans; }
static void mock_fade_out(int type, int frames)
{
    ++g.fade_out_count;
    g.fade_out_type = type;
    g.fade_out_frames = frames;
    g.fade_done = 0;
}
static void mock_fade_in(int type, int frames)
{
    ++g.fade_in_count;
    g.fade_in_type = type;
    g.fade_in_frames = frames;
}
static int mock_fade_is_done(void) { return g.fade_done; }
static void mock_do_warp(uint32_t maj, uint32_t minr, uint32_t entry)
{
    ++g.warp_count;
    g.last_major = maj;
    g.last_minor = minr;
    g.last_entry = entry;
}
static void mock_play_se(int se_id)
{
    ++g.se_count;
    g.last_se = se_id;
}

/* Link-time game and ui symbols used by p3p_commu_field_update & p3p_commu_draw */
int game_is_female_route(void) { return mock_is_female(); }
int game_flag_get(int f) { return mock_flag_get(f); }
int game_get_day_index(void) { return mock_day_idx(); }
int game_get_dow(int d) { return mock_dow(d); }
void game_day_to_month_day(int d, uint32_t *m, uint32_t *dy) { mock_day_to_md(d, m, dy); }
int game_is_date_range(int d, int m1, int d1, int m2, int d2) { return mock_is_date_range(d, m1, d1, m2, d2); }
uint8_t game_get_time_of_day(void) { return mock_get_time(); }
int game_check_npc_day_mask(uint32_t mask) { return mock_check_day_mask(mask); }
int game_get_social_stat(int16_t s) { return mock_get_stat(s); }
int32_t game_get_money(void) { return mock_get_money(); }
unsigned game_item_count(int item) { return mock_item_count(item); }
int game_cmm_is_open(uint16_t cid) { return mock_cmm_is_open(cid); }
uint16_t game_cmm_rank(uint16_t cid) { return mock_cmm_rank(cid); }
int game_cmm_can_rank_up(uint16_t cid) { return mock_cmm_can_rank_up(cid); }
int game_cmm_is_reversed(uint16_t cid) { return mock_cmm_is_reversed(cid); }
int game_cmm_is_broken(uint16_t cid) { return mock_cmm_is_broken(cid); }
int game_cmm_club_id(int kind) { return mock_cmm_club_id(kind); }
int game_cmm_resolve_id(int16_t cid) { return mock_cmm_resolve_id(cid); }
const void *game_cmm_find_event(uint16_t type, int16_t cid)
{
    (void)type;
    static const uint8_t dummy = 1;
    return mock_cmm_has_event((uint16_t)cid) ? &dummy : 0;
}
const uint16_t *game_cmm_format(uint16_t cid)
{
    return (cid < 32) ? &g.order[cid] : 0;
}
const char *game_cmm_name(uint16_t cid) { (void)cid; return "TEST"; }
int game_get_current_map(uint32_t *maj, uint32_t *minr) { return mock_get_cur_map(maj, minr); }
int game_has_pending_bind(void) { return g.pending_bind; }
void game_scheduler_mark_field_change(void) {}
void game_fade_start(int type, int frames) { mock_fade_out(type, frames); }
void game_fade_in_start(int type, int frames) { mock_fade_in(type, frames); }
int game_fade_is_done(void) { return mock_fade_is_done(); }
void game_request_field_change(uint32_t maj, uint32_t minr, uint32_t entry, uint32_t arg3)
{
    (void)arg3;
    mock_do_warp(maj, minr, entry);
}
void game_play_se(int a0, int a1, int a2, int se_id)
{
    (void)a0; (void)a1; (void)a2;
    mock_play_se(se_id);
}
void p3p_ui_draw_text(uint32_t c, int x, int y, const char *s)
{
    (void)c; (void)x; (void)y; (void)s;
    ++g.draw_text_calls;
}
void p3p_ui_draw_rect(uint32_t c, int x, int y, int w, int h) { (void)c; (void)x; (void)y; (void)w; (void)h; }
void p3p_ui_draw_key_icon(int id, int x, int y, int sc) { (void)id; (void)x; (void)y; (void)sc; }
void p3p_ui_draw_panel(uint32_t bg, uint32_t bd, int x, int y, int w, int h) { (void)bg; (void)bd; (void)x; (void)y; (void)w; (void)h; }
void p3p_ui_draw_accent_row(uint32_t f, uint32_t a, int x, int y, int w, int h) { (void)f; (void)a; (void)x; (void)y; (void)w; (void)h; }

static P3pCommuEnv make_env(void)
{
    P3pCommuEnv env = {
        .is_female = mock_is_female,
        .flag_get = mock_flag_get,
        .get_day_index = mock_day_idx,
        .get_dow = mock_dow,
        .day_to_md = mock_day_to_md,
        .is_date_range = mock_is_date_range,
        .get_time = mock_get_time,
        .check_day_mask = mock_check_day_mask,
        .get_stat = mock_get_stat,
        .get_money = mock_get_money,
        .item_count = mock_item_count,
        .cmm_is_open = mock_cmm_is_open,
        .cmm_rank = mock_cmm_rank,
        .cmm_can_rank_up = mock_cmm_can_rank_up,
        .cmm_is_reversed = mock_cmm_is_reversed,
        .cmm_is_broken = mock_cmm_is_broken,
        .cmm_club_id = mock_cmm_club_id,
        .cmm_resolve_id = mock_cmm_resolve_id,
        .cmm_has_event = mock_cmm_has_event,
        .cmm_order = mock_cmm_order,
        .npc_m_table = mock_npc_m,
        .npc_d_table = mock_npc_d,
        .get_current_map = mock_get_cur_map,
        .can_transition = mock_can_trans,
        .fade_out = mock_fade_out,
        .fade_in = mock_fade_in,
        .fade_is_done = mock_fade_is_done,
        .do_warp = mock_do_warp,
        .play_se = mock_play_se,
    };
    return env;
}

static void put_u16(uint8_t *p, uint16_t v) { p[0] = v & 0xff; p[1] = v >> 8; }
static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = v & 0xff; p[1] = (v >> 8) & 0xff; p[2] = (v >> 16) & 0xff; p[3] = (v >> 24) & 0xff;
}

static void build_m_table(uint8_t *buf, int count,
                          const uint16_t recs[][10])
{
    /* rec: {tmask, dmask, obj, maj, minr, proc_idx, d0, d1, d2, d3} */
    memset(buf, 0, 8 + (size_t)count * 24);
    put_u32(buf + 4, (uint32_t)count);
    for (int i = 0; i < count; ++i) {
        uint8_t *r = buf + 8 + i * 24;
        put_u16(r + 0, recs[i][0]);
        put_u16(r + 2, recs[i][1]);
        put_u16(r + 4, recs[i][2]);
        put_u16(r + 6, recs[i][3]);
        put_u16(r + 8, recs[i][4]);
        put_u32(r + 12, recs[i][5]);
        put_u16(r + 16, recs[i][6]);
        put_u16(r + 18, recs[i][7]);
        put_u16(r + 20, recs[i][8]);
        put_u16(r + 22, recs[i][9]);
    }
}

static void build_d_table(uint8_t *buf, int count, const uint16_t ids[],
                          const uint16_t pair0_f1[], const uint16_t pair0_f2[],
                          const uint16_t inact0[])
{
    memset(buf, 0, 8 + (size_t)count * 48);
    put_u32(buf + 4, (uint32_t)count);
    for (int i = 0; i < count; ++i) {
        uint8_t *r = buf + 8 + i * 48;
        put_u16(r + 0, ids[i]);
        if (pair0_f1) put_u16(r + 4, pair0_f1[i]);
        if (pair0_f2) put_u16(r + 6, pair0_f2[i]);
        if (inact0) put_u16(r + 24, inact0[i]);
    }
}

static int find_cid(const P3pCommuCandidate *items, int n, uint16_t cid)
{
    for (int i = 0; i < n; ++i)
        if (items[i].cid == cid) return i;
    return -1;
}

static void test_affinity_and_rank_events(void)
{
    reset_mock();
    P3pCommuEnv env = make_env();
    uint8_t m5[8 + 24], d5[8 + 48];
    const uint16_t mrec[1][10] = {{ 0x10, 0x80, 52, 6, 3, 9, 0, 0xffff, 0xffff, 0xffff }};
    const uint16_t dids[1] = { 0 };
    build_m_table(m5, 1, mrec);
    build_d_table(d5, 1, dids, 0, 0, 0);
    g.m_tables[5] = m5;
    g.d_tables[5] = d5;

    /* Rank 8, needs 20 affinity, type 1 disabled, type 2 enabled */
    g.open[5] = 1;
    g.rank[5] = 8;
    g.req_affinity[5] = 20;
    g.event_exists[5][1] = 0;
    g.event_exists[5][2] = 1;
    g.event_exists[5][6] = 1;

    P3pCommuCandidate out[P3P_COMMU_MAX_ITEMS];
    /* affinity < req, setting OFF -> excluded */
    g.affinity[5] = 19;
    g.affinity_zero_setting = 0;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 0);

    /* affinity == req -> included */
    g.affinity[5] = 20;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 1);

    /* affinity > req -> included */
    g.affinity[5] = 25;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 1);

    /* affinity < req, setting ON -> included */
    g.affinity[5] = 0;
    g.affinity_zero_setting = 1;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 1);

    /* rank 9 -> uses type 6 */
    g.rank[5] = 9;
    g.event_exists[5][6] = 0;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 0);
    g.event_exists[5][6] = 1;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 1);

    /* rank 10 -> blocked for Male Yukari */
    g.rank[5] = 10;
    g.event_exists[5][1] = 1;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 0);

    /* Reversed -> blocked */
    g.rank[5] = 5;
    g.reversed[5] = 1;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 0);
}

static void test_open_conditions_and_d_flags(void)
{
    reset_mock();
    P3pCommuEnv env = make_env();
    uint8_t m21[8 + 24], d21[8 + 48];
    const uint16_t mrec[1][10] = {{ 0x20, 0x7f, 51, 8, 1, 29, 0, 0xffff, 0xffff, 0xffff }};
    const uint16_t dids[1] = { 0 };
    const uint16_t f1[1] = { 100 };
    const uint16_t f2[1] = { 0 };
    const uint16_t inact[1] = { 200 };
    build_m_table(m21, 1, mrec);
    build_d_table(d21, 1, dids, f1, f2, inact);
    g.m_tables[21] = m21;
    g.d_tables[21] = d21;
    g.time = 5;
    g.cur_major = 7; g.cur_minor = 2;

    P3pCommuCandidate out[P3P_COMMU_MAX_ITEMS];
    /* Active flag missing */
    g.stats[1] = 4; g.flags[2745] = 1; g.flags[2747] = 1; g.money = 10000;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 0);
    /* Active flag set -> Tanaka openable (rank 0) */
    g.flags[100] = 1;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 1);
    assert(out[0].cid == 21 && out[0].rank == 0 && out[0].major == 8 && out[0].minor == 1);
    /* Inactive flag blocks */
    g.flags[200] = 1;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 0);
    g.flags[200] = 0;
    /* Not enough money blocks */
    g.money = 9999;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 0);
    /* Female Tanaka needs Charm 2 instead of 4 */
    g.money = 10000;
    g.female = 1;
    g.stats[1] = 2;
    const uint16_t mrecF[1][10] = {{ 0x20, 0x7f, 51, 8, 1, 28, 0, 0xffff, 0xffff, 0xffff }};
    build_m_table(m21, 1, mrecF);
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 1);
    assert(out[0].cid == 21);
}

static void test_special_entrances_and_blockades(void)
{
    reset_mock();
    P3pCommuEnv env = make_env();
    P3pCommuCandidate out[P3P_COMMU_MAX_ITEMS];

    /* Student council open */
    g.flags[1986] = 1; g.flags[2724] = 1;
    /* Bookstore open on May 10 */
    g.flags[1987] = 1; g.flags[541] = 1;
    /* Dress club open */
    g.flags[2003] = 1; g.flags[2577] = 1;
    /* Culture club 15 */
    g.flags[1998] = 1;
    g.month = 6; g.day = 20;
    int n = p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS);
    assert(n == 4);
    /* Sorted by Arcana order: 3(5), 4(6), 15(15), 20(20) */
    assert(out[0].cid == 3 && out[0].major == 6 && out[0].minor == 4 && out[0].entry == 2);
    assert(out[1].cid == 4 && out[1].major == 9 && out[1].minor == 1 && out[1].entry == 0);
    assert(out[2].cid == 15 && out[2].major == 6 && out[2].minor == 11 && out[2].entry == 1);
    assert(out[3].cid == 20 && out[3].major == 6 && out[3].minor == 11 && out[3].entry == 1);

    /* School lockdown flag 3680 blocks leaving (6,3) */
    g.flags[3680] = 1;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 0);
    g.flags[3680] = 0;

    /* Bookstore closed Apr 5..24 */
    g.month = 4; g.day = 24;
    n = p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS);
    assert(find_cid(out, n, 4) < 0);

    /* March returns empty */
    g.month = 3; g.day = 2;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 0);

    /* Mutatsu bar open at night only */
    g.month = 6; g.day = 20;
    g.flags[2743] = g.flags[2005] = g.flags[2768] = g.flags[2769] = g.flags[2770] = g.flags[2771] = 1;
    g.time = 4;
    n = p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS);
    assert(find_cid(out, n, 22) < 0);
    g.time = 5;
    n = p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS);
    int idx22 = find_cid(out, n, 22);
    assert(idx22 >= 0 && out[idx22].major == 8 && out[idx22].minor == 2 && out[idx22].entry == 0);
    /* Blocked on Sep 5 */
    g.month = 9; g.day = 5;
    assert(find_cid(out, p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS), 22) < 0);
}

static void test_female_splits_and_multi_map_dedup(void)
{
    reset_mock();
    g.female = 1;
    g.sanada_id = 24;
    g.open[24] = 1;
    g.rank[24] = 7;
    g.affinity[24] = 99;
    g.req_affinity[24] = 10;
    g.cur_major = 6; g.cur_minor = 11;

    uint8_t m24[8 + 48], d24[8 + 48];
    const uint16_t recs[2][10] = {
        { 0x10, 0x80, 70, 6, 4, 30, 0, 0xffff, 0xffff, 0xffff },
        { 0x10, 0x80, 70, 6, 11, 30, 0, 0xffff, 0xffff, 0xffff },
    };
    const uint16_t dids[1] = { 0 };
    build_m_table(m24, 2, recs);
    build_d_table(d24, 1, dids, 0, 0, 0);
    g.m_tables[24] = m24;
    g.d_tables[24] = d24;

    P3pCommuEnv env = make_env();
    P3pCommuCandidate out[P3P_COMMU_MAX_ITEMS];

    /* Rank 7 + rank_ready + !flag(172) blocks Sanada */
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 0);
    g.flags[172] = 1;
    int n = p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS);
    /* Deduplicated to 1 entry, preferring current map (6, 11) over (6, 4)! */
    assert(n == 1 && out[0].cid == 24 && out[0].major == 6 && out[0].minor == 11);

    /* Broken link blocks Sanada */
    g.broken[24] = 1;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 0);

    /* Invalid / corrupt table counts and excluded PC/auto slots are ignored */
    reset_mock();
    static uint8_t bad_m[16];
    put_u32(bad_m + 4, 999u);
    g.m_tables[5] = bad_m;
    g.d_tables[5] = d24;
    g.m_tables[14] = m24; /* PC slot */
    g.d_tables[14] = d24;
    g.cur_major = 14; g.cur_minor = 2; /* Kyoto excluded */
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 0);
}

static void test_ui_state_machine(void)
{
    reset_mock();
    P3pCommuEnv env = make_env();
    P3pCommuState st;
    p3p_commu_reset_state(&st);

    /* Populate 8 candidates across special entrances + NPCs for scroll testing */
    g.flags[1986] = g.flags[2724] = 1; /* cid 3 -> (6,4) */
    g.flags[1987] = g.flags[541] = 1;  /* cid 4 -> (9,1) */
    g.flags[1998] = 1;                 /* cid 15 -> (6,11) */
    g.flags[1999] = 1;                 /* cid 16 -> (6,11) */
    g.flags[2000] = 1;                 /* cid 17 -> (6,11) */
    g.flags[2003] = g.flags[2577] = 1; /* cid 20 -> (6,11) */
    g.flags[1994] = 1;                 /* cid 11 -> (6,20) */
    g.flags[1995] = 1;                 /* cid 12 -> (6,20) */
    g.month = 6; g.day = 20;

    /* Normal frame shows hint, consumes nothing */
    assert(p3p_commu_handle_input(&st, &env, 0u, 0x1000u) == 0);
    assert(!st.open && st.hint_visible);

    /* SELECT opens list at cursor 0 */
    assert(p3p_commu_handle_input(&st, &env, P3P_COMMU_BTN_SELECT, 0x1000u) == 1);
    assert(st.open && !st.hint_visible && st.count == 8 && st.cursor == 0 && st.scroll == 0);

    /* SELECT while open MUST NOT close list */
    assert(p3p_commu_handle_input(&st, &env, P3P_COMMU_BTN_SELECT, 0x1000u) == 1);
    assert(st.open);

    /* Wrap UP goes to last item and scrolls */
    assert(p3p_commu_handle_input(&st, &env, P3P_COMMU_BTN_UP, 0x1000u) == 1);
    assert(st.cursor == 7 && st.scroll == 2);

    /* Wrap DOWN goes back to 0 */
    assert(p3p_commu_handle_input(&st, &env, P3P_COMMU_BTN_DOWN, 0x1000u) == 1);
    assert(st.cursor == 0 && st.scroll == 0);

    /* Cross closes list */
    assert(p3p_commu_handle_input(&st, &env, P3P_COMMU_BTN_CROSS, 0x1000u) == 1);
    assert(!st.open);

    /* Reopen -> stale selection refreshes without warping */
    assert(p3p_commu_handle_input(&st, &env, P3P_COMMU_BTN_SELECT, 0x1000u) == 1);
    assert(st.items[0].cid == 3);
    g.flags[1986] = 0; /* Invalidate Student Council right before confirm */
    assert(p3p_commu_handle_input(&st, &env, P3P_COMMU_BTN_CIRCLE, 0x1000u) == 1);
    assert(st.open && g.warp_count == 0 && st.count == 7 && st.items[0].cid == 4);

    /* Same-map confirm closes without warping */
    g.cur_major = 9; g.cur_minor = 1;
    assert(p3p_commu_handle_input(&st, &env, P3P_COMMU_BTN_CIRCLE, 0x1000u) == 1);
    assert(!st.open && g.warp_count == 0);

    /* Transition blocked at commit closes and clears pending_warp */
    g.cur_major = 6; g.cur_minor = 3;
    g.can_trans = 0;
    assert(p3p_commu_handle_input(&st, &env, P3P_COMMU_BTN_SELECT, 0x1000u) == 1);
    assert(p3p_commu_handle_input(&st, &env, P3P_COMMU_BTN_CIRCLE, 0x1000u) == 1);
    assert(!st.open && !st.pending_warp && g.warp_count == 0);

    /* Valid warp starts vanilla fade-out (3, 20), waits until fade_is_done, then dispatches once */
    g.can_trans = 1;
    assert(p3p_commu_handle_input(&st, &env, P3P_COMMU_BTN_SELECT, 0x1000u) == 1);
    assert(p3p_commu_handle_input(&st, &env, P3P_COMMU_BTN_CIRCLE, 0x1000u) == 1);
    assert(st.pending_warp == 1u && !st.open);
    assert(g.fade_out_count == 1 && g.fade_out_type == 3 && g.fade_out_frames == 20);
    assert(g.warp_count == 0);
    /* Still fading out -> blocks duplicate confirm and does not dispatch yet */
    assert(p3p_commu_handle_input(&st, &env, P3P_COMMU_BTN_CIRCLE, 0x1000u) == 1);
    assert(g.warp_count == 0 && st.pending_warp == 1u);
    /* Fade completes -> dispatches warp once */
    g.fade_done = 1;
    assert(p3p_commu_handle_input(&st, &env, 0u, 0x1000u) == 1);
    assert(st.pending_warp == 2u && g.warp_count == 1);
    assert(g.last_major == 9 && g.last_minor == 1 && g.last_entry == 0);
    assert(p3p_commu_handle_input(&st, &env, P3P_COMMU_BTN_CIRCLE, 0x1000u) == 1);
    assert(g.warp_count == 1);

    /* If can_transition becomes 0 when fade completes -> roll back with fade_in(1, 10) */
    assert(p3p_commu_handle_input(&st, &env, 0u, 0x2000u) == 0);
    assert(!st.pending_warp && !st.open);
    g.can_trans = 1;
    assert(p3p_commu_handle_input(&st, &env, P3P_COMMU_BTN_SELECT, 0x2000u) == 1);
    assert(p3p_commu_handle_input(&st, &env, P3P_COMMU_BTN_CIRCLE, 0x2000u) == 1);
    assert(st.pending_warp == 1u && g.fade_out_count == 2);
    g.can_trans = 0;
    g.fade_done = 1;
    assert(p3p_commu_handle_input(&st, &env, 0u, 0x2000u) == 1);
    assert(st.pending_warp == 0u && g.warp_count == 1);
    assert(g.fade_in_count == 1 && g.fade_in_type == 1 && g.fade_in_frames == 10);

    /* Closed state draws zero HUD badges */
    p3p_commu_warp_state = st;
    p3p_commu_warp_state.open = 0u;
    p3p_commu_warp_state.hint_visible = 1u;
    p3p_commu_warp_state.field_ticked = 1u;
    g.draw_text_calls = 0;
    p3p_commu_draw();
    assert(g.draw_text_calls == 0);

    /* Draw heartbeat closes if field stops ticking */
    st.open = 1; st.field_ticked = 1;
    p3p_commu_warp_state = st;
    p3p_commu_draw();
    assert(p3p_commu_warp_state.open == 1 && p3p_commu_warp_state.field_ticked == 0);
    p3p_commu_draw();
    assert(p3p_commu_warp_state.open == 0);
}

static void test_max_rank_exclusion(void)
{
    P3pCommuEnv env = make_env();
    P3pCommuCandidate out[P3P_COMMU_MAX_ITEMS];

    /* Male Tomochika (slot 1, proc 1, cid 2) — rank 9 included via type 1, rank 10 excluded */
    reset_mock();
    uint8_t m1[8 + 24], d1[8 + 48];
    const uint16_t mrec1[1][10] = {{ 0x10, 0x80, 10, 6, 3, 1, 0, 0xffff, 0xffff, 0xffff }};
    const uint16_t dids0[1] = { 0 };
    build_m_table(m1, 1, mrec1);
    build_d_table(d1, 1, dids0, 0, 0, 0);
    g.m_tables[1] = m1;
    g.d_tables[1] = d1;
    g.open[2] = 1;
    g.rank[2] = 9;
    g.affinity[2] = 0;
    g.req_affinity[2] = 20;
    g.event_exists[2][1] = 1;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 1 && out[0].cid == 2);
    g.rank[2] = 10;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 0);

    /* Male Tanaka (slot 21, proc 29, cid 21) — rank 9 included via type 1, rank 10 excluded */
    reset_mock();
    uint8_t m21[8 + 24], d21[8 + 48];
    const uint16_t mrec21[1][10] = {{ 0x20, 0x7f, 51, 8, 1, 29, 0, 0xffff, 0xffff, 0xffff }};
    build_m_table(m21, 1, mrec21);
    build_d_table(d21, 1, dids0, 0, 0, 0);
    g.m_tables[21] = m21;
    g.d_tables[21] = d21;
    g.time = 5;
    g.cur_major = 7;
    g.cur_minor = 2;
    g.open[21] = 1;
    g.rank[21] = 9;
    g.affinity[21] = 0;
    g.req_affinity[21] = 20;
    g.event_exists[21][1] = 1;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 1 && out[0].cid == 21);
    g.rank[21] = 10;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 0);

    /* Female Koromaru (slot 13, proc 15, cid 13) with d[3] (act=1996,1068) active at rank 10 */
    reset_mock();
    g.female = 1;
    g.month = 9;
    g.day = 10;
    uint8_t m13[8 + 24], d13[8 + 48];
    const uint16_t mrec13[1][10] = {{ 0x10, 0x7f, 60, 12, 1, 15, 3, 0xffff, 0xffff, 0xffff }};
    const uint16_t dids3[1] = { 3 };
    const uint16_t kf1[1] = { 1996 };
    const uint16_t kf2[1] = { 1068 };
    build_m_table(m13, 1, mrec13);
    build_d_table(d13, 1, dids3, kf1, kf2, 0);
    g.m_tables[13] = m13;
    g.d_tables[13] = d13;
    g.flags[1996] = 1;
    g.flags[1068] = 1;
    g.open[13] = 1;
    g.rank[13] = 9;
    g.affinity[13] = 0;
    g.req_affinity[13] = 20;
    g.event_exists[13][1] = 1;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 1 && out[0].cid == 13);
    g.rank[13] = 10;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 0);

    /* Female Mitsuru (slot 7, proc 8, cid 7) at rank 10 with type 1 enabled */
    reset_mock();
    g.female = 1;
    uint8_t m7[8 + 24], d7[8 + 48];
    const uint16_t mrec7[1][10] = {{ 0x10, 0x80, 54, 6, 4, 8, 0, 0xffff, 0xffff, 0xffff }};
    build_m_table(m7, 1, mrec7);
    build_d_table(d7, 1, dids0, 0, 0, 0);
    g.m_tables[7] = m7;
    g.d_tables[7] = d7;
    g.open[7] = 1;
    g.rank[7] = 10;
    g.event_exists[7][1] = 1;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 0);

    /* Special entrances: Student Council (cid 3) & Bookstore (cid 4) at rank 10 */
    reset_mock();
    g.flags[1986] = 1;
    g.flags[1987] = 1;
    g.open[3] = 1;
    g.rank[3] = 10;
    g.event_exists[3][1] = 1;
    g.open[4] = 1;
    g.rank[4] = 10;
    g.event_exists[4][1] = 1;
    assert(p3p_commu_collect(&env, out, P3P_COMMU_MAX_ITEMS) == 0);
}

static void test_field_update_controllable(void)
{
    reset_mock();
    uint8_t fld[0x40];
    uint8_t fld_sub[0x80];
    memset(fld, 0, sizeof(fld));
    memset(fld_sub, 0, sizeof(fld_sub));
    *(uint8_t **)(fld + 0x1c) = fld_sub;
    *(uint32_t *)(fld_sub + 0x00) = 0u;
    *(uint32_t *)(fld_sub + 0x74) = 1u;
    *(uint32_t *)(fld_sub + 0x78) = 0u;

    /* Normal day: calls game_day_to_month_day with aligned 32-bit pointers and handles SELECT */
    g.flags[1986] = g.flags[2724] = 1;
    game_button_edges = 0u;
    assert(p3p_commu_field_update(fld) == 0);
    assert(p3p_commu_warp_state.hint_visible == 1u && !p3p_commu_warp_state.open);

    game_button_edges = P3P_COMMU_BTN_SELECT;
    assert(p3p_commu_field_update(fld) == 1);
    assert(p3p_commu_warp_state.open == 1u && p3p_commu_warp_state.count == 1u);

    /* March: is_controllable_field() blocks and closes open menu */
    g.month = 3;
    g.day = 2;
    game_button_edges = P3P_COMMU_BTN_SELECT;
    assert(p3p_commu_field_update(fld) == 0);
    assert(!p3p_commu_warp_state.open && !p3p_commu_warp_state.hint_visible);
}

int main(void)
{
    test_affinity_and_rank_events();
    test_open_conditions_and_d_flags();
    test_special_entrances_and_blockades();
    test_female_splits_and_multi_map_dedup();
    test_max_rank_exclusion();
    test_ui_state_machine();
    test_field_update_controllable();
    puts("PASS  test_commu_warp");
    return 0;
}
