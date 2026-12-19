#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../src/battle/battle_drop.c"

static _Alignas(4) uint8_t g_battle[0x1000];
static _Alignas(4) uint8_t g_records[ENEMY_RECORD_SIZE * ENEMY_COUNT];
static _Alignas(4) uint8_t g_slot[0x84];
static uint32_t g_flag_mask;

const uint8_t * volatile game_enemy_table_ptr = g_records;
uint8_t * volatile game_battle_state_ptr = g_battle;
volatile BattleDropState p3p_battle_drop_state;

int game_flag_get(int flag)
{
    if (flag < 0 || flag >= 32) {
        return 0;
    }
    return (g_flag_mask >> flag) & 1u;
}

static void reset_env(void)
{
    memset(g_battle, 0, sizeof(g_battle));
    memset(g_records, 0, sizeof(g_records));
    memset(g_slot, 0, sizeof(g_slot));
    g_flag_mask = 0u;
    game_battle_state_ptr = g_battle;
    p3p_battle_drop_reset();
    p3p_battle_drop_state.rng = 0x12345678u;
}

static void set_enemy_normal(uint16_t enemy_id, int slot_idx, uint16_t item_id, uint8_t rate)
{
    uint8_t *rec = g_records + enemy_id * ENEMY_RECORD_SIZE;
    *(uint16_t *)(rec + 34 + slot_idx * 4) = item_id;
    rec[36 + slot_idx * 4] = rate;
}

static void set_enemy_event(uint16_t enemy_id, uint16_t ev_flag, uint16_t item_id, uint8_t rate)
{
    uint8_t *rec = g_records + enemy_id * ENEMY_RECORD_SIZE;
    *(uint16_t *)(rec + 50) = ev_flag;
    *(uint16_t *)(rec + 52) = item_id;
    rec[54] = rate;
}

static void defeat_enemy(uint16_t enemy_id)
{
    uint16_t unit[2] = {ENEMY_UNIT_FLAG, enemy_id};
    p3p_collect_enemy_drops(g_slot, (const uint8_t *)unit);
}

static int find_result_qty(const BattleDropEntry *items, int32_t count, uint16_t item_id)
{
    for (int32_t i = 0; i < count; ++i) {
        if (items[i].id == item_id) {
            return (int)items[i].qty;
        }
    }
    return -1;
}

int main(void)
{
    int32_t *count = (int32_t *)(g_battle + RESULT_COUNT_OFFSET);
    BattleDropEntry *items = (BattleDropEntry *)(g_battle + RESULT_ITEMS_OFFSET);

    /* 1. Pre-existing fixed reward preserved when defeated enemy has no drops. */
    reset_env();
    *count = 1;
    items[0] = (BattleDropEntry){101, 2};
    defeat_enemy(1);
    assert(*count == 1);
    assert(items[0].id == 101 && items[0].qty == 2);

    /* 2. Fixed reward stays prioritized alongside 4 normal drops across multiple defeats without duplication. */
    set_enemy_normal(2, 0, 201, 100);
    set_enemy_normal(2, 1, 202, 100);
    set_enemy_normal(3, 0, 203, 100);
    set_enemy_normal(3, 1, 204, 100);
    defeat_enemy(2);
    defeat_enemy(3);
    assert(*count == 3);
    assert(items[0].id == 101 && items[0].qty == 2);
    assert(find_result_qty(items, *count, 101) == 2);

    /* 3. Defeated enemy dropping the same ID as fixed reward merges qty and caps at 99. */
    reset_env();
    *count = 1;
    items[0] = (BattleDropEntry){101, 2};
    set_enemy_normal(1, 0, 101, 100);
    defeat_enemy(1);
    assert(*count == 1);
    assert(items[0].id == 101 && items[0].qty == 3);

    reset_env();
    *count = 1;
    items[0] = (BattleDropEntry){101, 98};
    set_enemy_normal(1, 0, 101, 100);
    defeat_enemy(1);
    defeat_enemy(1);
    assert(*count == 1);
    assert(items[0].id == 101 && items[0].qty == ITEM_QTY_CAP);

    /* 4. Consecutive battles reusing same btl address: reset clears battle 1 candidates and keeps battle 2 fixed reward. */
    reset_env();
    *(uint16_t *)(g_slot + 0x80) = 102;
    g_slot[0x82] = 100;
    defeat_enemy(1);
    assert(*count == 1 && items[0].id == 102 && items[0].qty == 1);

    p3p_battle_drop_reset();
    memset(g_battle, 0, sizeof(g_battle));
    memset(g_slot, 0, sizeof(g_slot));
    *count = 1;
    items[0] = (BattleDropEntry){103, 1};
    defeat_enemy(1);
    assert(*count == 1);
    assert(items[0].id == 103 && items[0].qty == 1);

    /* 5. Event/script drops prioritized over normal drops; conditional items excluded when flag is set. */
    reset_env();
    g_flag_mask = (1u << 1) | (1u << 5); /* flag 1 active for event drop; flag 5 excludes conditional 0x800 - 5 = 0x7fb */
    set_enemy_event(4, 1, 301, 100);
    set_enemy_normal(4, 0, 0x07fb, 100);
    set_enemy_normal(4, 1, 0x07fa, 100); /* flag 6 is clear -> included */
    set_enemy_normal(4, 2, 401, 100);
    set_enemy_normal(4, 3, 402, 100);
    *(uint16_t *)(g_slot + 0x80) = 302;
    g_slot[0x82] = 100;
    defeat_enemy(4);
    assert(*count == 3);
    assert(find_result_qty(items, *count, 301) == 1);
    assert(find_result_qty(items, *count, 302) == 1);
    assert(find_result_qty(items, *count, 0x07fb) == -1);
    int normal_present = (find_result_qty(items, *count, 0x07fa) == 1) +
                         (find_result_qty(items, *count, 401) == 1) +
                         (find_result_qty(items, *count, 402) == 1);
    assert(normal_present == 1);

    /* 6. 16 unique normal drops all retained, and >32 unique normal drops handled cleanly without UB/OOB. */
    reset_env();
    for (int i = 1; i <= 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            set_enemy_normal((uint16_t)i, j, (uint16_t)(100 + 4 * (i - 1) + j), 100);
        }
        defeat_enemy((uint16_t)i);
    }
    assert(p3p_battle_drop_state.count == 16);
    assert(*count == 3);

    reset_env();
    for (int i = 1; i <= 10; ++i) {
        for (int j = 0; j < 4; ++j) {
            set_enemy_normal((uint16_t)i, j, (uint16_t)(100 + 4 * (i - 1) + j), 100);
        }
        defeat_enemy((uint16_t)i);
    }
    assert(p3p_battle_drop_state.count == MAX_CANDIDATES);
    assert(*count == 3);
    for (int i = 0; i < 3; ++i) {
        assert(items[i].id >= 100 && items[i].id <= 139);
        assert(items[i].qty == 1);
    }
    /* Priority drop added when table is full replaces a normal entry. */
    set_enemy_event(11, 0, 0, 0);
    g_flag_mask = (1u << 1);
    set_enemy_event(11, 1, 999, 100);
    defeat_enemy(11);
    assert(p3p_battle_drop_state.count == MAX_CANDIDATES);
    assert(*count == 3);
    assert(find_result_qty(items, *count, 999) == 1);

    puts("All host battle_drop tests passed.");
    return 0;
}
