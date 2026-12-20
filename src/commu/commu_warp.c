#include "commu/commu_warp.h"
#include "common/game_api.h"
#include "ui/draw.h"

extern const char commu_str_title[];
extern const char commu_str_empty[];
extern const char commu_str_move[];
extern const char commu_str_close[];

static int read_u16_le(const uint8_t *p)
{
    return (int)p[0] | ((int)p[1] << 8);
}

static int16_t read_s16_le(const uint8_t *p)
{
    return (int16_t)read_u16_le(p);
}

static uint32_t read_u32_le(const uint8_t *p)
{
    return (uint32_t)p[0]
        | ((uint32_t)p[1] << 8)
        | ((uint32_t)p[2] << 16)
        | ((uint32_t)p[3] << 24);
}

static int is_daily_major(uint32_t major)
{
    return major == 6u || major == 7u || major == 8u
        || major == 9u || major == 10u || major == 12u;
}

static int is_valid_cid(int female, int cid)
{
    if (cid <= 1 || cid >= 28)
        return 0;
    if (!female && (cid == 14 || cid == 19 || cid == 26 || cid == 27))
        return 0;
    if (female && (cid == 19 || cid == 26))
        return 0;
    return 1;
}

static int lookup_entry(uint32_t major, uint32_t minor)
{
    if (major == 6u) {
        if (minor == 1u) return 1;
        if (minor == 3u) return 0;
        if (minor == 4u) return 2;
        if (minor == 7u) return 1;
        if (minor == 11u) return 1;
        if (minor == 20u) return 0;
        return -1;
    }
    if (major == 7u && minor == 2u) return 0;
    if (major == 8u && minor == 1u) return 0;
    if (major == 8u && minor == 2u) return 0;
    if (major == 9u && minor == 1u) return 0;
    if (major == 12u && minor == 1u) return 0;
    return -1;
}

static int is_same_date(uint8_t m, uint8_t d, int tm, int td)
{
    return m == (uint8_t)tm && d == (uint8_t)td;
}

static int can_leave_map(const P3pCommuEnv *env, uint32_t cur_major,
                         uint8_t month, uint8_t day, uint8_t time)
{
    if (cur_major == 6u) {
        if (env->flag_get(3680))
            return 0;
        if (is_same_date(month, day, 4, 22) && !env->flag_get(8))
            return 0;
    } else if (cur_major == 7u) {
        if (env->flag_get(3592))
            return 0;
        if (month == 4u && (day == 7u || day == 8u || day == 9u
                            || day == 18u || day == 19u || day == 20u))
            return 0;
        if (is_same_date(month, day, 9, 18) && time == 5u)
            return 0;
    }
    return 1;
}

static int is_dest_accessible(const P3pCommuEnv *env,
                              uint32_t cur_major, uint32_t cur_minor,
                              int can_leave,
                              uint32_t dest_major, uint32_t dest_minor,
                              uint8_t month, uint8_t day, uint8_t time)
{
    if (lookup_entry(dest_major, dest_minor) < 0)
        return 0;
    if (dest_major == cur_major && dest_minor == cur_minor)
        return 1;
    if (!can_leave)
        return 0;
    if (dest_major == 6u)
        return time == 4u && env->check_day_mask(0x80u) != 0;
    if (dest_major == 7u)
        return dest_minor == 2u && (time == 3u || time == 4u || time == 5u);
    if (dest_major == 8u) {
        if (dest_minor == 1u)
            return time == 3u || time == 4u || time == 5u;
        if (dest_minor == 2u)
            return time == 5u && !is_same_date(month, day, 9, 5);
        return 0;
    }
    if (dest_major == 9u)
        return dest_minor == 1u && (time == 3u || time == 4u || time == 5u);
    if (dest_major == 12u)
        return dest_minor == 1u && (time == 3u || time == 4u || time == 5u);
    return 0;
}

static void add_candidate(const P3pCommuEnv *env,
                          P3pCommuCandidate *out, int *count, int max_out,
                          int female, uint16_t cid,
                          uint32_t cur_major, uint32_t cur_minor,
                          int can_leave,
                          uint32_t dest_major, uint32_t dest_minor,
                          uint8_t month, uint8_t day, uint8_t time,
                          uint8_t base_prio)
{
    if (!is_valid_cid(female, (int)cid))
        return;
    int entry = lookup_entry(dest_major, dest_minor);
    if (entry < 0)
        return;
    if (!is_dest_accessible(env, cur_major, cur_minor, can_leave,
                            dest_major, dest_minor, month, day, time))
        return;
    if (!env->cmm_has_event(cid))
        return;

    uint16_t order = env->cmm_order(cid);
    if (order == 0u || order > 32u)
        return;
    uint16_t rank = env->cmm_is_open(cid) ? env->cmm_rank(cid) : 0u;
    if (rank >= 10u)
        return;
    uint8_t prio = (dest_major == cur_major && dest_minor == cur_minor)
        ? (uint8_t)P3P_COMMU_PRIO_SAME_MAP
        : base_prio;

    for (int i = 0; i < *count; ++i) {
        if (out[i].cid == cid) {
            if (prio < out[i].priority) {
                out[i].major = (uint16_t)dest_major;
                out[i].minor = (uint16_t)dest_minor;
                out[i].entry = (uint16_t)entry;
                out[i].priority = prio;
            }
            return;
        }
    }

    if (*count >= max_out)
        return;
    P3pCommuCandidate *slot = &out[(*count)++];
    slot->cid = cid;
    slot->rank = rank;
    slot->order = order;
    slot->major = (uint16_t)dest_major;
    slot->minor = (uint16_t)dest_minor;
    slot->entry = (uint16_t)entry;
    slot->priority = prio;
}

static int mitsuru_story_blocked(const P3pCommuEnv *env)
{
    return (env->flag_get(2784) || env->flag_get(2785)) && !env->flag_get(2783);
}

static int koromaru_date_blocked(const P3pCommuEnv *env, uint8_t m, uint8_t d)
{
    if (is_same_date(m, d, 8, 8)) return 1;
    if (is_same_date(m, d, 8, 22) || is_same_date(m, d, 9, 27) || is_same_date(m, d, 12, 23)) return 1;
    if (is_same_date(m, d, 8, 23) && env->cmm_rank(4) >= 1u) return 1;
    if (is_same_date(m, d, 8, 27) && env->flag_get(2858)) return 1;
    if (is_same_date(m, d, 8, 29) && env->flag_get(2852)) return 1;
    if (is_same_date(m, d, 8, 30) && env->flag_get(2853)) return 1;
    if (is_same_date(m, d, 9, 6) || is_same_date(m, d, 9, 15) || is_same_date(m, d, 9, 26)) return 1;
    if (is_same_date(m, d, 10, 10) || is_same_date(m, d, 10, 11) || is_same_date(m, d, 10, 17)
        || is_same_date(m, d, 10, 25) || is_same_date(m, d, 10, 31)) return 1;
    if (is_same_date(m, d, 11, 1) || is_same_date(m, d, 11, 7) || is_same_date(m, d, 11, 20)) return 1;
    if (is_same_date(m, d, 12, 21) || is_same_date(m, d, 12, 22) || is_same_date(m, d, 12, 26)
        || is_same_date(m, d, 12, 27)) return 1;
    if (is_same_date(m, d, 1, 7) || is_same_date(m, d, 1, 16) || is_same_date(m, d, 1, 29)) return 1;
    return 0;
}

static int check_open_precond(const P3pCommuEnv *env, int female, uint16_t cid, int day_idx)
{
    if (!female) {
        if (cid == 5u)
            return env->is_date_range(day_idx, 7, 25, 3, 1) && env->get_stat(1) >= 6;
        if (cid == 6u)
            return env->get_stat(2) >= 6;
        if (cid == 7u)
            return !mitsuru_story_blocked(env)
                && env->is_date_range(day_idx, 11, 21, 3, 1)
                && env->flag_get(2805) && env->get_stat(0) >= 6;
        if (cid == 8u)
            return 1;
        if (cid == 9u)
            return env->flag_get(2789) && env->flag_get(1840) && env->flag_get(1841);
        if (cid == 10u)
            return !env->flag_get(3059) && env->flag_get(2762) && env->flag_get(2763)
                && (env->flag_get(2802) || env->flag_get(2801));
        if (cid == 18u)
            return !env->flag_get(3049) && !env->flag_get(3051) && env->flag_get(2730);
        if (cid == 21u)
            return env->get_stat(1) >= 4 && env->flag_get(2745) && env->flag_get(2747)
                && !env->flag_get(3052) && env->get_money() >= 10000;
        if (cid == 23u)
            return env->get_stat(2) >= 4;
        if (cid == 24u)
            return !env->flag_get(3050) && env->flag_get(2726) && env->item_count(1293) >= 1u;
        if (cid == 25u)
            return env->get_stat(0) >= 4 && env->flag_get(2725) && env->flag_get(540);
        return 0;
    }

    if (cid == 5u)
        return 1;
    if (cid == 6u)
        return env->get_stat(2) >= 2;
    if (cid == 7u)
        return !mitsuru_story_blocked(env)
            && env->is_date_range(day_idx, 11, 21, 3, 1)
            && env->flag_get(2805) && env->get_stat(0) >= 6;
    if (cid == 8u)
        return 1;
    if (cid == 13u)
        return env->item_count(1633) == 1u;
    if (cid == 16u || cid == 17u)
        return env->get_stat(2) >= 6;
    if (cid == 18u)
        return !env->flag_get(3049) && !env->flag_get(3051) && env->flag_get(2730);
    if (cid == 21u)
        return env->get_stat(1) >= 2 && env->flag_get(2745) && env->flag_get(2747)
            && !env->flag_get(3052) && env->get_money() >= 10000;
    if (cid == 23u || cid == 24u)
        return env->get_stat(1) >= 4;
    if (cid == 25u)
        return env->get_stat(0) >= 4 && env->flag_get(2725) && env->flag_get(540);
    if (cid == 27u)
        return 1;
    return 0;
}

static int check_active_precond(const P3pCommuEnv *env, int female, uint16_t cid)
{
    uint16_t rank = env->cmm_rank(cid);
    if (rank >= 10u)
        return 0;
    if (!female) {
        if (cid == 5u || cid == 6u || cid == 9u || cid == 10u)
            return !env->cmm_is_reversed(cid);
        if (cid == 7u)
            return !env->cmm_is_reversed(cid) && !mitsuru_story_blocked(env);
        if (cid == 11u || cid == 12u || cid == 13u)
            return env->flag_get(2789) != 0;
        return 1;
    }

    if (cid == 7u)
        return !mitsuru_story_blocked(env);
    if (cid == 11u || cid == 12u)
        return env->flag_get(2789) != 0;
    if (cid == 16u || cid == 17u) {
        if (rank == 8u && env->cmm_can_rank_up(cid) && !env->flag_get(174))
            return 0;
        if (env->flag_get(174) && !env->flag_get(2059))
            return 0;
        if (env->flag_get(2060) && rank == 8u && env->cmm_can_rank_up(cid) && !env->flag_get(2058))
            return 0;
        return 1;
    }
    if (cid == 23u || cid == 24u) {
        if (env->cmm_is_broken(cid))
            return 0;
        if (rank == 7u && env->cmm_can_rank_up(cid) && !env->flag_get(172))
            return 0;
        return 1;
    }
    if (cid == 27u) {
        if (rank == 9u && env->cmm_can_rank_up(cid)
            && env->item_count(1632) == 0u && !env->flag_get(2061))
            return 0;
        return 1;
    }
    return 1;
}

static int eval_d_match(const P3pCommuEnv *env, const uint8_t *d_ptr, int d_cnt, const int16_t d_ids[4])
{
    int matched = 0;
    for (int k = 0; k < 4; ++k) {
        if (d_ids[k] == -1)
            continue;
        const uint8_t *found = 0;
        for (int j = 0; j < d_cnt; ++j) {
            const uint8_t *rec = d_ptr + 8 + j * 48;
            if (read_u16_le(rec) == (uint16_t)d_ids[k]) {
                found = rec;
                break;
            }
        }
        if (!found)
            continue;
        int blocked = 0;
        for (int f = 0; f < 12; ++f) {
            int flg = read_u16_le(found + 24 + f * 2);
            if (flg != 0 && env->flag_get(flg)) {
                blocked = 1;
                break;
            }
        }
        if (blocked)
            continue;
        int empty_pairs = 0;
        int active = 0;
        for (int f = 0; f < 5; ++f) {
            int f1 = read_u16_le(found + 4 + f * 4);
            int f2 = read_u16_le(found + 6 + f * 4);
            if (f1 == 0) {
                if (f2 != 0) {
                    if (env->flag_get(f2)) {
                        active = 1;
                        break;
                    }
                } else {
                    ++empty_pairs;
                }
            } else if (env->flag_get(f1) && (f2 == 0 || env->flag_get(f2))) {
                active = 1;
                break;
            }
        }
        if (active || empty_pairs == 5)
            matched = 1;
    }
    return matched;
}

static void eval_npc_record(const P3pCommuEnv *env, P3pCommuCandidate *out, int *count, int max_out,
                            int female, int slot, uint32_t proc_idx,
                            uint32_t cur_major, uint32_t cur_minor, int can_leave,
                            uint32_t dest_major, uint32_t dest_minor,
                            int day_idx, uint8_t month, uint8_t day, uint8_t time)
{
    int cid = -1;
    /* mode: 1 = active only, 2 = open only, 3 = both */
    int mode = 0;

    if (!female) {
        if (slot == 1 && proc_idx == 1u) { cid = 2; mode = 1; }
        else if (slot == 5 && proc_idx == 9u) { cid = 5; mode = 1; }
        else if (slot == 5 && proc_idx == 10u) { cid = 5; mode = 2; }
        else if (slot == 6 && proc_idx == 11u) { cid = 6; mode = 1; }
        else if (slot == 6 && proc_idx == 12u) { cid = 6; mode = 2; }
        else if (slot == 7 && proc_idx == 13u) { cid = 7; mode = 1; }
        else if (slot == 7 && proc_idx == 14u) { cid = 7; mode = 2; }
        else if (slot == 8 && proc_idx == 15u) { cid = 8; mode = 1; }
        else if (slot == 8 && proc_idx == 16u) { cid = 8; mode = 2; }
        else if (slot == 9 && proc_idx == 17u) { cid = 9; mode = 1; }
        else if (slot == 10 && proc_idx == 19u) { cid = 10; mode = 1; }
        else if (slot == 10 && proc_idx == 20u) { cid = 10; mode = 2; }
        else if (slot >= 11 && slot <= 13 && proc_idx == 21u) {
            cid = env->cmm_club_id(0);
            mode = 1;
            if (!env->cmm_is_open(9) && check_open_precond(env, 0, 9, day_idx)) {
                add_candidate(env, out, count, max_out, 0, 9,
                              cur_major, cur_minor, can_leave,
                              dest_major, dest_minor, month, day, time,
                              P3P_COMMU_PRIO_NORMAL_NPC);
            }
        }
        else if (slot >= 15 && slot <= 17 && proc_idx == 23u) { cid = env->cmm_club_id(1); mode = 1; }
        else if (slot == 18 && proc_idx == 25u) { cid = 18; mode = 1; }
        else if (slot == 18 && proc_idx == 26u) { cid = 18; mode = 2; }
        else if (slot == 20 && proc_idx == 27u) { cid = 20; mode = 1; }
        else if (slot == 21 && proc_idx == 29u) { cid = 21; mode = 3; }
        else if (slot == 22 && proc_idx == 30u) { cid = 22; mode = 1; }
        else if (slot == 23 && proc_idx == 31u) { cid = 23; mode = 1; }
        else if (slot == 23 && proc_idx == 32u) { cid = 23; mode = 2; }
        else if (slot == 24 && proc_idx == 33u) { cid = 24; mode = 1; }
        else if (slot == 24 && proc_idx == 34u) { cid = 24; mode = 2; }
        else if (slot == 25 && proc_idx == 35u) { cid = 25; mode = 1; }
        else if (slot == 25 && proc_idx == 36u) { cid = 25; mode = 2; }
    } else {
        if (slot == 2 && proc_idx == 1u) { cid = 2; mode = 1; }
        else if (slot == 5 && proc_idx == 4u) { cid = 5; mode = 3; }
        else if (slot == 6 && proc_idx == 6u) { cid = 6; mode = 3; }
        else if (slot == 7 && proc_idx == 8u) { cid = 7; mode = 1; }
        else if (slot == 7 && proc_idx == 9u) { cid = 7; mode = 2; }
        else if (slot == 8 && proc_idx == 10u) { cid = 8; mode = 1; }
        else if (slot == 8 && proc_idx == 11u) { cid = 8; mode = 2; }
        else if (slot >= 9 && slot <= 10 && proc_idx == 12u) { cid = env->cmm_club_id(1); mode = 1; }
        else if (slot >= 11 && slot <= 12 && proc_idx == 13u) { cid = env->cmm_club_id(0); mode = 1; }
        else if (slot == 13 && proc_idx == 15u) {
            if (koromaru_date_blocked(env, month, day))
                return;
            cid = 13;
            mode = 3;
        }
        else if (slot >= 14 && slot <= 15 && proc_idx == 21u) { cid = env->cmm_resolve_id(14); mode = 1; }
        else if (slot >= 16 && slot <= 17 && proc_idx == 23u) { cid = env->cmm_resolve_id(16); mode = 3; }
        else if (slot == 18 && proc_idx == 24u) { cid = 18; mode = 1; }
        else if (slot == 18 && proc_idx == 25u) { cid = 18; mode = 2; }
        else if (slot == 20 && proc_idx == 26u) { cid = 20; mode = 1; }
        else if (slot == 21 && proc_idx == 28u) { cid = 21; mode = 3; }
        else if (slot == 22 && proc_idx == 29u) { cid = 22; mode = 1; }
        else if (slot >= 23 && slot <= 24 && proc_idx == 30u) { cid = env->cmm_resolve_id(23); mode = 1; }
        else if (slot >= 23 && slot <= 24 && proc_idx == 31u) { cid = env->cmm_resolve_id(23); mode = 2; }
        else if (slot == 25 && proc_idx == 32u) { cid = 25; mode = 1; }
        else if (slot == 25 && proc_idx == 33u) { cid = 25; mode = 2; }
        else if (slot == 27 && proc_idx == 34u) { cid = 27; mode = 3; }
    }

    if (mode == 0 || !is_valid_cid(female, cid))
        return;

    int is_open = env->cmm_is_open((uint16_t)cid);
    if (!is_open) {
        if ((mode & 2) == 0 || !check_open_precond(env, female, (uint16_t)cid, day_idx))
            return;
    } else {
        if ((mode & 1) == 0 || !check_active_precond(env, female, (uint16_t)cid))
            return;
    }

    add_candidate(env, out, count, max_out, female, (uint16_t)cid,
                  cur_major, cur_minor, can_leave,
                  dest_major, dest_minor, month, day, time,
                  P3P_COMMU_PRIO_NORMAL_NPC);
}

static void collect_special_entrances(const P3pCommuEnv *env, P3pCommuCandidate *out, int *count, int max_out,
                                      int female, uint32_t cur_major, uint32_t cur_minor, int can_leave,
                                      int day_idx, int dow, uint8_t month, uint8_t day, uint8_t time)
{
    int exam = env->flag_get(2803);
    int school_block = env->flag_get(3065);

    /* Student Council (cid 3) at (6, 4) */
    if (time == 4u && !exam && !school_block && env->flag_get(1986)) {
        int dow_ok = !((dow == 1 || dow == 3 || dow == 5)
                       && (env->flag_get(3063) || env->flag_get(2781)));
        if (dow_ok) {
            int ok = env->cmm_is_open(3) ? (env->cmm_rank(3) < 10u) : env->flag_get(2724);
            if (ok) {
                add_candidate(env, out, count, max_out, female, 3,
                              cur_major, cur_minor, can_leave,
                              6, 4, month, day, time, P3P_COMMU_PRIO_SPECIAL);
            }
        }
    }

    /* Bookstore (cid 4) at (9, 1) */
    if ((time == 3u || time == 4u) && !exam && env->flag_get(1987)
        && !is_same_date(month, day, 10, 4)
        && !env->is_date_range(day_idx, 4, 5, 4, 24)
        && !(!env->flag_get(4336) && env->is_date_range(day_idx, 9, 12, 3, 31))) {
        int ok = env->cmm_is_open(4) ? (env->cmm_rank(4) < 10u) : env->flag_get(541);
        if (ok) {
            add_candidate(env, out, count, max_out, female, 4,
                          cur_major, cur_minor, can_leave,
                          9, 1, month, day, time, P3P_COMMU_PRIO_SPECIAL);
        }
    }

    /* Home Ec / Dress Club (cid 20) & Female Fuuka (cid 6) at (6, 11) */
    if (time == 4u && !exam && !school_block) {
        if (female && env->cmm_is_open(6) && env->cmm_rank(6) < 10u
            && env->flag_get(1989) && !env->flag_get(3062) && !env->flag_get(2781)
            && !env->flag_get(1520) && !env->flag_get(370)) {
            add_candidate(env, out, count, max_out, female, 6,
                          cur_major, cur_minor, can_leave,
                          6, 11, month, day, time, P3P_COMMU_PRIO_SPECIAL);
        }
        if (env->flag_get(2003)) {
            int ok = env->cmm_is_open(20) ? (env->cmm_rank(20) < 10u) : env->flag_get(2577);
            if (ok) {
                add_candidate(env, out, count, max_out, female, 20,
                              cur_major, cur_minor, can_leave,
                              6, 11, month, day, time, P3P_COMMU_PRIO_SPECIAL);
            }
        }
    }

    /* Male Culture Clubs (cid 15/16/17) at (6, 11) */
    if (!female && time == 4u && !exam && !school_block) {
        int any_open = env->cmm_is_open(15) || env->cmm_is_open(16) || env->cmm_is_open(17);
        int date_ok = !env->is_date_range(day_idx, 4, 5, 6, 16);
        for (int i = 0; i < 3; ++i) {
            uint16_t cid = (uint16_t)(15 + i);
            if (!env->flag_get(1998 + i))
                continue;
            int ok = env->cmm_is_open(cid)
                ? (!env->flag_get(2781) && env->cmm_rank(cid) < 10u)
                : (!any_open && date_ok);
            if (ok) {
                add_candidate(env, out, count, max_out, female, cid,
                              cur_major, cur_minor, can_leave,
                              6, 11, month, day, time, P3P_COMMU_PRIO_SPECIAL);
            }
        }
    }

    /* Sports Clubs at (6, 20) */
    if (time == 4u && !exam && !school_block) {
        int date_ok = !env->is_date_range(day_idx, 4, 5, 4, 22);
        if (!female) {
            int any_open = env->cmm_is_open(11) || env->cmm_is_open(12) || env->cmm_is_open(13);
            for (int i = 0; i < 3; ++i) {
                uint16_t cid = (uint16_t)(11 + i);
                if (!env->flag_get(1994 + i))
                    continue;
                int open = env->cmm_is_open(cid);
                int ok = open ? (env->cmm_rank(cid) < 10u) : (!any_open && date_ok);
                if (ok) {
                    add_candidate(env, out, count, max_out, female, cid,
                                  cur_major, cur_minor, can_leave,
                                  6, 20, month, day, time, P3P_COMMU_PRIO_SPECIAL);
                }
                if (open && !env->cmm_is_open(9) && check_open_precond(env, 0, 9, day_idx)) {
                    add_candidate(env, out, count, max_out, female, 9,
                                  cur_major, cur_minor, can_leave,
                                  6, 20, month, day, time, P3P_COMMU_PRIO_SPECIAL);
                }
            }
        } else {
            int any_open = env->cmm_is_open(11) || env->cmm_is_open(12);
            for (int i = 0; i < 2; ++i) {
                uint16_t cid = (uint16_t)(11 + i);
                if (!env->flag_get(1994 + i))
                    continue;
                int ok = env->cmm_is_open(cid)
                    ? (env->cmm_rank(cid) < 10u)
                    : (!any_open && date_ok);
                if (ok) {
                    add_candidate(env, out, count, max_out, female, cid,
                                  cur_major, cur_minor, can_leave,
                                  6, 20, month, day, time, P3P_COMMU_PRIO_SPECIAL);
                }
            }
        }
    }

    /* Female Committees (cid 9/10) at (6, 7) */
    if (female && time == 4u && !exam) {
        for (int i = 0; i < 2; ++i) {
            uint16_t cid = (uint16_t)(9 + i);
            uint16_t rank = env->cmm_is_open(cid) ? env->cmm_rank(cid) : 0u;
    if (rank >= 10u)
        return;
            if (env->flag_get(1992 + i) && rank >= 1u && rank < 10u) {
                add_candidate(env, out, count, max_out, female, cid,
                              cur_major, cur_minor, can_leave,
                              6, 7, month, day, time, P3P_COMMU_PRIO_SPECIAL);
            }
        }
    }

    /* Mutatsu Bar Open (cid 22) at (8, 2) */
    if (time == 5u && !exam && !env->cmm_is_open(22)
        && env->flag_get(2743) && env->flag_get(2005)
        && env->flag_get(2768) && env->flag_get(2769)
        && env->flag_get(2770) && env->flag_get(2771)) {
        add_candidate(env, out, count, max_out, female, 22,
                      cur_major, cur_minor, can_leave,
                      8, 2, month, day, time, P3P_COMMU_PRIO_SPECIAL);
    }
}

static void copy_candidate(P3pCommuCandidate *dst, const P3pCommuCandidate *src)
{
    dst->cid = src->cid;
    dst->rank = src->rank;
    dst->order = src->order;
    dst->major = src->major;
    dst->minor = src->minor;
    dst->entry = src->entry;
    dst->priority = src->priority;
    dst->pad = src->pad;
}

static void sort_candidates(P3pCommuCandidate *items, int count)
{
    for (int i = 1; i < count; ++i) {
        P3pCommuCandidate key;
        copy_candidate(&key, &items[i]);
        int j = i - 1;
        while (j >= 0 && (items[j].order > key.order
                          || (items[j].order == key.order && items[j].cid > key.cid))) {
            copy_candidate(&items[j + 1], &items[j]);
            --j;
        }
        copy_candidate(&items[j + 1], &key);
    }
}

static void clamp_cursor(P3pCommuState *state)
{
    if (state->count == 0u) {
        state->cursor = 0u;
        state->scroll = 0u;
        return;
    }
    if (state->cursor >= state->count)
        state->cursor = (uint8_t)(state->count - 1u);
    if (state->cursor < state->scroll)
        state->scroll = state->cursor;
    else if (state->cursor >= state->scroll + P3P_COMMU_VISIBLE_ROWS)
        state->scroll = (uint8_t)(state->cursor - (P3P_COMMU_VISIBLE_ROWS - 1u));
}

void p3p_commu_reset_state(P3pCommuState *state)
{
    state->open = 0u;
    state->hint_visible = 0u;
    state->field_ticked = 0u;
    state->pending_warp = 0u;
    state->count = 0u;
    state->cursor = 0u;
    state->scroll = 0u;
    state->pad = 0u;
    state->owner_fld = 0u;
    state->warp_major = 0u;
    state->warp_minor = 0u;
    state->warp_entry = 0u;
    state->warp_pad = 0u;
}

int p3p_commu_collect(const P3pCommuEnv *env, P3pCommuCandidate *out, int max_out)
{
    if (!env || !out || max_out <= 0)
        return 0;

    uint32_t cur_major = 0u, cur_minor = 0u;
    if (!env->get_current_map(&cur_major, &cur_minor))
        return 0;
    if (!is_daily_major(cur_major))
        return 0;

    uint8_t time = env->get_time();
    if (time != 3u && time != 4u && time != 5u)
        return 0;

    int day_idx = env->get_day_index();
    uint32_t month_u32 = 0u, day_u32 = 0u;
    env->day_to_md(day_idx, &month_u32, &day_u32);
    if (month_u32 == 3u)
        return 0;
    uint8_t month = (uint8_t)month_u32;
    uint8_t day = (uint8_t)day_u32;

    int female = env->is_female() != 0;
    int dow = env->get_dow(day_idx);
    int can_leave = can_leave_map(env, cur_major, month, day, time);
    int count = 0;

    /* Pass A: Read-only evaluation of vanilla npcCMMtable m/d placements */
    for (int slot = 1; slot <= 28; ++slot) {
        const uint8_t *m_ptr = (const uint8_t *)env->npc_m_table(slot);
        const uint8_t *d_ptr = (const uint8_t *)env->npc_d_table(slot);
        if (!m_ptr || !d_ptr)
            continue;
        int m_cnt = (int)read_u32_le(m_ptr + 4);
        int d_cnt = (int)read_u32_le(d_ptr + 4);
        if (m_cnt <= 0 || m_cnt > 32 || d_cnt <= 0 || d_cnt > 32)
            continue;

        for (int i = 0; i < m_cnt; ++i) {
            const uint8_t *m_rec = m_ptr + 8 + i * 24;
            uint32_t t_mask = (uint32_t)read_u16_le(m_rec + 0);
            uint32_t d_mask = (uint32_t)read_u16_le(m_rec + 2);
            int obj_id = read_u16_le(m_rec + 4);
            uint32_t dest_major = (uint32_t)read_u16_le(m_rec + 6);
            uint32_t dest_minor = (uint32_t)read_u16_le(m_rec + 8);
            uint32_t proc_idx = read_u32_le(m_rec + 12);
            if ((dest_major == 0u && dest_minor == 0u) || dest_major == 14u
                || obj_id == 0 || proc_idx == 0u)
                continue;
            if (((t_mask >> time) & 1u) == 0u)
                continue;
            if (!env->check_day_mask(d_mask))
                continue;

            int16_t d_ids[4];
            for (int k = 0; k < 4; ++k)
                d_ids[k] = read_s16_le(m_rec + 16 + k * 2);
            if (!eval_d_match(env, d_ptr, d_cnt, d_ids))
                continue;

            eval_npc_record(env, out, &count, max_out,
                            female, slot, proc_idx,
                            cur_major, cur_minor, can_leave,
                            dest_major, dest_minor,
                            day_idx, month, day, time);
        }
    }

    /* Pass B: Special-entrance door / bar interactions */
    collect_special_entrances(env, out, &count, max_out,
                              female, cur_major, cur_minor, can_leave,
                              day_idx, dow, month, day, time);

    sort_candidates(out, count);
    return count;
}

int p3p_commu_handle_input(P3pCommuState *state, const P3pCommuEnv *env,
                           uint32_t edges, uint32_t owner_fld)
{
    if (state->owner_fld != owner_fld) {
        p3p_commu_reset_state(state);
        state->owner_fld = owner_fld;
    }

    if (state->pending_warp == 1u) {
        state->field_ticked = 1u;
        state->hint_visible = 0u;
        if (env->fade_is_done()) {
            if (env->can_transition()) {
                state->pending_warp = 2u;
                env->do_warp(state->warp_major, state->warp_minor, state->warp_entry);
            } else {
                state->pending_warp = 0u;
                env->fade_in(1, 10);
            }
        }
        return 1;
    }

    if (state->pending_warp != 0u) {
        state->field_ticked = 1u;
        state->hint_visible = 0u;
        return 1;
    }

    state->field_ticked = 1u;

    if (!state->open) {
        state->hint_visible = 1u;
        if ((edges & P3P_COMMU_BTN_SELECT) != 0u) {
            state->count = (uint8_t)p3p_commu_collect(env, state->items, P3P_COMMU_MAX_ITEMS);
            state->cursor = 0u;
            state->scroll = 0u;
            state->open = 1u;
            state->hint_visible = 0u;
            env->play_se(3);
            return 1;
        }
        return 0;
    }

    state->hint_visible = 0u;

    /* Close with Cross ONLY; ignore SELECT while open. */
    if ((edges & P3P_COMMU_BTN_CROSS) != 0u) {
        state->open = 0u;
        env->play_se(4);
        return 1;
    }

    if (state->count == 0u)
        return 1;

    if ((edges & P3P_COMMU_BTN_UP) != 0u) {
        if (state->cursor == 0u)
            state->cursor = (uint8_t)(state->count - 1u);
        else
            --state->cursor;
        clamp_cursor(state);
        env->play_se(1);
        return 1;
    }

    if ((edges & P3P_COMMU_BTN_DOWN) != 0u) {
        if (state->cursor + 1u >= state->count)
            state->cursor = 0u;
        else
            ++state->cursor;
        clamp_cursor(state);
        env->play_se(1);
        return 1;
    }

    if ((edges & P3P_COMMU_BTN_CIRCLE) != 0u) {
        P3pCommuCandidate selected;
        copy_candidate(&selected, &state->items[state->cursor]);
        P3pCommuCandidate refreshed[P3P_COMMU_MAX_ITEMS];
        int n = p3p_commu_collect(env, refreshed, P3P_COMMU_MAX_ITEMS);
        int found = -1;
        for (int i = 0; i < n; ++i) {
            if (refreshed[i].cid == selected.cid
                && refreshed[i].major == selected.major
                && refreshed[i].minor == selected.minor
                && refreshed[i].entry == selected.entry) {
                found = i;
                break;
            }
        }
        if (found < 0) {
            for (int i = 0; i < n; ++i)
                copy_candidate(&state->items[i], &refreshed[i]);
            state->count = (uint8_t)n;
            clamp_cursor(state);
            env->play_se(4);
            return 1;
        }

        uint32_t cur_major = 0u, cur_minor = 0u;
        if (!env->get_current_map(&cur_major, &cur_minor)) {
            state->open = 0u;
            env->play_se(4);
            return 1;
        }
        if (cur_major == (uint32_t)selected.major && cur_minor == (uint32_t)selected.minor) {
            state->open = 0u;
            env->play_se(3);
            return 1;
        }
        if (!env->can_transition()) {
            state->pending_warp = 0u;
            state->open = 0u;
            env->play_se(4);
            return 1;
        }
        state->warp_major = selected.major;
        state->warp_minor = selected.minor;
        state->warp_entry = selected.entry;
        state->pending_warp = 1u;
        state->open = 0u;
        env->play_se(3);
        env->fade_out(3, 20);
        return 1;
    }

    return 1;
}

static int env_cmm_has_event(uint16_t cid)
{
    return game_cmm_find_event(0, (int16_t)cid) != 0;
}

static uint16_t env_cmm_order(uint16_t cid)
{
    const uint16_t *fmt = game_cmm_format(cid);
    return fmt ? fmt[0] : 0u;
}

static const void *env_npc_m_table(int slot)
{
    if (slot < 0 || slot >= 31)
        return 0;
    return game_npc_cmm_table[slot * 2];
}

static const void *env_npc_d_table(int slot)
{
    if (slot < 0 || slot >= 31)
        return 0;
    return game_npc_cmm_table[slot * 2 + 1];
}

static int env_can_transition(void)
{
    uint8_t *mgr = game_scene_mgr_ptr;
    if (!mgr)
        return 0;
    const uint32_t *state = *(const uint32_t * const *)(mgr + 0x38);
    if (!state)
        return 0;
    return (state[0] & 1u) == 0u;
}

static void env_do_warp(uint32_t major, uint32_t minor, uint32_t entry)
{
    game_scheduler_mark_field_change();
    game_request_field_change(major, minor, entry, 0u);
}

static void env_play_se(int se_id)
{
    game_play_se(0, 1, 0, se_id);
}

static int is_controllable_field(const uint8_t *fld)
{
    if (!fld)
        return 0;
    const uint8_t *fld_sub = *(const uint8_t * const *)(fld + 0x1c);
    if (!fld_sub)
        return 0;
    if (*(const uint32_t *)(fld_sub + 0x74) == 0u)
        return 0;
    if (*(const uint32_t *)(fld_sub + 0x78) != 0u)
        return 0;
    if ((*(const uint32_t *)fld_sub & 0x20u) != 0u)
        return 0;
    if (game_camp_state_ptr != 0 || game_battle_state_ptr != 0)
        return 0;
    if (game_has_pending_bind() != 0)
        return 0;

    uint32_t cur_major = 0u, cur_minor = 0u;
    if (!game_get_current_map(&cur_major, &cur_minor))
        return 0;
    if (!is_daily_major(cur_major))
        return 0;

    uint8_t time = game_get_time_of_day();
    if (time != 3u && time != 4u && time != 5u)
        return 0;

    uint32_t month_u32 = 0u, day_u32 = 0u;
    game_day_to_month_day(game_get_day_index(), &month_u32, &day_u32);
    if (month_u32 == 3u)
        return 0;

    return 1;
}

void p3p_commu_reset(void)
{
    p3p_commu_reset_state(&p3p_commu_warp_state);
}

int p3p_commu_field_update(uint8_t *fld)
{
    if (!is_controllable_field(fld)) {
        if (p3p_commu_warp_state.pending_warp == 1u)
            game_fade_in_start(1, 10);
        p3p_commu_warp_state.open = 0u;
        p3p_commu_warp_state.hint_visible = 0u;
        p3p_commu_warp_state.pending_warp = 0u;
        return 0;
    }

    P3pCommuEnv env;
    env.is_female = game_is_female_route;
    env.flag_get = game_flag_get;
    env.get_day_index = game_get_day_index;
    env.get_dow = game_get_dow;
    env.day_to_md = game_day_to_month_day;
    env.is_date_range = game_is_date_range;
    env.get_time = game_get_time_of_day;
    env.check_day_mask = game_check_npc_day_mask;
    env.get_stat = game_get_social_stat;
    env.get_money = game_get_money;
    env.item_count = game_item_count;
    env.cmm_is_open = game_cmm_is_open;
    env.cmm_rank = game_cmm_rank;
    env.cmm_can_rank_up = game_cmm_can_rank_up;
    env.cmm_is_reversed = game_cmm_is_reversed;
    env.cmm_is_broken = game_cmm_is_broken;
    env.cmm_club_id = game_cmm_club_id;
    env.cmm_resolve_id = game_cmm_resolve_id;
    env.cmm_has_event = env_cmm_has_event;
    env.cmm_order = env_cmm_order;
    env.npc_m_table = env_npc_m_table;
    env.npc_d_table = env_npc_d_table;
    env.get_current_map = game_get_current_map;
    env.can_transition = env_can_transition;
    env.fade_out = game_fade_start;
    env.fade_in = game_fade_in_start;
    env.fade_is_done = game_fade_is_done;
    env.do_warp = env_do_warp;
    env.play_se = env_play_se;

    return p3p_commu_handle_input(&p3p_commu_warp_state, &env,
                                  game_button_edges, (uint32_t)(uintptr_t)fld);
}

static int append_uint_dec(char *buf, int pos, unsigned val)
{
    if (val >= 10u)
        buf[pos++] = (char)('0' + (val / 10u) % 10u);
    buf[pos++] = (char)('0' + val % 10u);
    return pos;
}

static void format_row(char *buf, const char *name, unsigned rank)
{
    int pos = 0;
    if (name) {
        while (name[pos] && pos < 60) {
            buf[pos] = name[pos];
            ++pos;
        }
    }
    buf[pos++] = ' ';
    buf[pos++] = '(';
    pos = append_uint_dec(buf, pos, rank);
    buf[pos++] = ')';
    buf[pos] = 0;
}

static void format_counter(char *buf, unsigned cur, unsigned total)
{
    int pos = 0;
    pos = append_uint_dec(buf, pos, cur);
    buf[pos++] = '/';
    pos = append_uint_dec(buf, pos, total);
    buf[pos] = 0;
}

void p3p_commu_draw(void)
{
    P3pCommuState *state = &p3p_commu_warp_state;
    if (!state->field_ticked) {
        state->open = 0u;
        state->hint_visible = 0u;
        state->pending_warp = 0u;
        return;
    }
    state->field_ticked = 0u;

    const int female = game_is_female_route() != 0;
    const P3pUiPalette *pal = &p3p_ui_palettes[female];

    if (!state->open)
        return;

    const int px = 84, py = 34, pw = 312, ph = 204;
    p3p_ui_draw_panel(pal->background, pal->border, px, py, pw, ph);
    p3p_ui_draw_rect(pal->desc_bg, px + 1, py + 1, pw - 2, 24);
    p3p_ui_draw_rect(pal->heading, px + 9, py + 6, 3, 14);
    p3p_ui_draw_text(pal->heading, px + 17, py + 5, commu_str_title);

    if (state->count == 0u) {
        p3p_ui_draw_text(0xffffffffu, px + 34, py + 92, commu_str_empty);
        p3p_ui_draw_rect(pal->border, px + 8, py + 176, pw - 16, 1);
        p3p_ui_draw_key_icon(P3P_KEY_ICON_CROSS, px + 14, py + 183, 0x0d00);
        p3p_ui_draw_text(pal->controls, px + 32, py + 182, commu_str_close);
        return;
    }

    char counter[8];
    format_counter(counter, (unsigned)state->cursor + 1u, (unsigned)state->count);
    p3p_ui_draw_text(pal->controls, px + 266, py + 5, counter);

    int has_scroll = state->count > P3P_COMMU_VISIBLE_ROWS;
    int row_w = has_scroll ? (pw - 26) : (pw - 16);
    int visible = (int)state->count - (int)state->scroll;
    if (visible > P3P_COMMU_VISIBLE_ROWS)
        visible = P3P_COMMU_VISIBLE_ROWS;

    for (int i = 0; i < visible; ++i) {
        int idx = (int)state->scroll + i;
        int ry = py + 32 + i * 24;
        if (idx == (int)state->cursor)
            p3p_ui_draw_accent_row(pal->highlight, pal->heading, px + 8, ry, row_w, 22);
        char line[80];
        format_row(line, game_cmm_name(state->items[idx].cid), (unsigned)state->items[idx].rank);
        p3p_ui_draw_text(0xffffffffu, px + 18, ry + 3, line);
    }

    if (has_scroll) {
        int track_x = px + pw - 11;
        int track_y = py + 32;
        int track_h = P3P_COMMU_VISIBLE_ROWS * 24 - 2;
        int thumb_h = (track_h * P3P_COMMU_VISIBLE_ROWS) / (int)state->count;
        if (thumb_h < 18)
            thumb_h = 18;
        int max_scroll = (int)state->count - P3P_COMMU_VISIBLE_ROWS;
        int thumb_y = track_y + ((track_h - thumb_h) * (int)state->scroll) / max_scroll;
        p3p_ui_draw_rect(pal->desc_bg, track_x, track_y, 4, track_h);
        p3p_ui_draw_rect(pal->border, track_x, thumb_y, 4, thumb_h);
    }

    p3p_ui_draw_rect(pal->border, px + 8, py + 176, pw - 16, 1);
    p3p_ui_draw_key_icon(P3P_KEY_ICON_CIRCLE, px + 14, py + 183, 0x0d00);
    p3p_ui_draw_text(pal->controls, px + 32, py + 182, commu_str_move);
    p3p_ui_draw_key_icon(P3P_KEY_ICON_CROSS, px + 84, py + 183, 0x0d00);
    p3p_ui_draw_text(pal->controls, px + 102, py + 182, commu_str_close);
}
