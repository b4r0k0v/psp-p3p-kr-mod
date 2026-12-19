#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "common/persona.h"

typedef struct {
    uint32_t valid;
    uint32_t turn_start_persona_id;
} BattlePersonaSwitchState;

volatile BattlePersonaSwitchState p3p_battle_persona_switch_state = {0u, 0u};

static int32_t g_stock_max = 6;
static int16_t g_equipped_slot = 0;
static uint8_t g_stock[12][52];

typedef struct {
    uint8_t pad_0[0x18];
    uint16_t cmd_flags;
    uint16_t pad_1a;
    uint8_t pad_1c[0x14];
    uint8_t *unit;
} FakeBattleCtx;

typedef struct {
    uint8_t pad_0[0xA2];
    uint8_t unit_type;
    uint8_t pad_a3;
    uint16_t char_id;
} FakeBattleUnit;

int32_t game_get_persona_stock_max(void) {
    return g_stock_max;
}

int16_t game_get_equipped_persona_slot(void) {
    return g_equipped_slot;
}

const uint8_t *game_get_persona_record(int16_t slot) {
    assert(g_stock_max > 0 && g_stock_max <= 12);
    assert(slot >= 0 && slot < g_stock_max);
    uint16_t flags = *(const uint16_t *)(g_stock[slot] + 0);
    if ((flags & 1u) == 0u) {
        return NULL;
    }
    return g_stock[slot];
}

void p3p_battle_persona_switch_reset(void);
void p3p_battle_persona_on_turn_start(void *ctx);
void p3p_battle_persona_on_one_more(void *ctx);

static void set_slot(int slot, uint16_t flags, uint16_t persona_id) {
    memset(g_stock[slot], 0, sizeof(g_stock[slot]));
    *(uint16_t *)(g_stock[slot] + 0) = flags;
    *(uint16_t *)(g_stock[slot] + 2) = persona_id;
}

static void reset_env(int32_t stock_max, int16_t equipped) {
    memset(g_stock, 0, sizeof(g_stock));
    g_stock_max = stock_max;
    g_equipped_slot = equipped;
    p3p_battle_persona_switch_reset();
}

int main(void) {
    FakeBattleUnit mc_unit;
    FakeBattleCtx ctx;
    memset(&mc_unit, 0, sizeof(mc_unit));
    memset(&ctx, 0, sizeof(ctx));
    mc_unit.unit_type = 0u;
    mc_unit.char_id = 1u;
    ctx.unit = (uint8_t *)&mc_unit;

    /* 1. Turn start snapshots equipped Persona ID; A -> B then 1 MORE clears bit 0x0400. */
    reset_env(8, 0);
    set_slot(0, 1u, 101u);
    set_slot(1, 1u, 202u);
    set_slot(2, 1u, 303u);
    ctx.cmd_flags = 0x1405u;
    p3p_battle_persona_on_turn_start(&ctx);
    assert(p3p_battle_persona_switch_state.valid == 1u);
    assert(p3p_battle_persona_switch_state.turn_start_persona_id == 101u);

    g_equipped_slot = 1; /* Switch A -> B */
    p3p_battle_persona_on_one_more(&ctx);
    assert(ctx.cmd_flags == 0x1005u); /* Only bit 0x0400 cleared */

    /* 2. A unchanged then 1 MORE keeps bit 0x0400 set. */
    reset_env(8, 0);
    set_slot(0, 1u, 101u);
    set_slot(1, 1u, 202u);
    ctx.cmd_flags = 0x0401u;
    p3p_battle_persona_on_turn_start(&ctx);
    p3p_battle_persona_on_one_more(&ctx);
    assert(ctx.cmd_flags == 0x0401u);

    /* 3. A -> B -> A reverted before committing action, then 1 MORE keeps bit 0x0400 set. */
    g_equipped_slot = 1;
    g_equipped_slot = 0;
    p3p_battle_persona_on_one_more(&ctx);
    assert(ctx.cmd_flags == 0x0401u);

    /* 4. A -> 1 MORE (allowed) -> switch to B in 1 MORE -> 2nd 1 MORE clears bit 0x0400. */
    g_equipped_slot = 1;
    p3p_battle_persona_on_one_more(&ctx);
    assert(ctx.cmd_flags == 0x0001u);

    /* 5. Ally and enemy turns/1 MORE do not clobber protagonist snapshot or clear their flags. */
    reset_env(8, 0);
    set_slot(0, 1u, 101u);
    set_slot(1, 1u, 202u);
    ctx.cmd_flags = 0x0400u;
    p3p_battle_persona_on_turn_start(&ctx);

    FakeBattleUnit ally_unit;
    FakeBattleCtx ally_ctx;
    memset(&ally_unit, 0, sizeof(ally_unit));
    memset(&ally_ctx, 0, sizeof(ally_ctx));
    ally_unit.unit_type = 0u;
    ally_unit.char_id = 2u;
    ally_ctx.unit = (uint8_t *)&ally_unit;
    ally_ctx.cmd_flags = 0x0400u;
    g_equipped_slot = 1;
    p3p_battle_persona_on_turn_start(&ally_ctx);
    assert(p3p_battle_persona_switch_state.valid == 1u);
    assert(p3p_battle_persona_switch_state.turn_start_persona_id == 101u);
    p3p_battle_persona_on_one_more(&ally_ctx);
    assert(ally_ctx.cmd_flags == 0x0400u);

    FakeBattleUnit enemy_unit;
    FakeBattleCtx enemy_ctx;
    memset(&enemy_unit, 0, sizeof(enemy_unit));
    memset(&enemy_ctx, 0, sizeof(enemy_ctx));
    enemy_unit.unit_type = 1u;
    enemy_unit.char_id = 1u;
    enemy_ctx.unit = (uint8_t *)&enemy_unit;
    enemy_ctx.cmd_flags = 0x0400u;
    p3p_battle_persona_on_turn_start(&enemy_ctx);
    p3p_battle_persona_on_one_more(&enemy_ctx);
    assert(enemy_ctx.cmd_flags == 0x0400u);
    assert(p3p_battle_persona_switch_state.valid == 1u);
    assert(p3p_battle_persona_switch_state.turn_start_persona_id == 101u);

    /* 6. Null ctx / null unit / unequipped / invalid stock are handled safely. */
    p3p_battle_persona_on_turn_start(NULL);
    p3p_battle_persona_on_one_more(NULL);
    FakeBattleCtx null_unit_ctx;
    memset(&null_unit_ctx, 0, sizeof(null_unit_ctx));
    null_unit_ctx.cmd_flags = 0x0400u;
    p3p_battle_persona_on_turn_start(&null_unit_ctx);
    p3p_battle_persona_on_one_more(&null_unit_ctx);
    assert(null_unit_ctx.cmd_flags == 0x0400u);

    reset_env(8, -1);
    ctx.cmd_flags = 0x0400u;
    p3p_battle_persona_on_turn_start(&ctx);
    assert(p3p_battle_persona_switch_state.valid == 0u);
    p3p_battle_persona_on_one_more(&ctx);
    assert(ctx.cmd_flags == 0x0400u);

    reset_env(99, 0);
    set_slot(0, 1u, 101u);
    p3p_battle_persona_on_turn_start(&ctx);
    assert(p3p_battle_persona_switch_state.valid == 0u);

    /* The highest valid stock slot can supply a turn-start ID. */
    reset_env(12, 11);
    set_slot(11, 1u, 202u);
    int32_t slot_out = -123;
    assert(get_equipped_persona_id(&slot_out) == 202u);
    assert(slot_out == 11);
    p3p_battle_persona_on_turn_start(&ctx);
    assert(p3p_battle_persona_switch_state.valid == 1u);
    assert(p3p_battle_persona_switch_state.turn_start_persona_id == 202u);

    /* Invalid current snapshots leave 1 MORE flags alone and clear a stale snapshot on turn start. */
    static const struct {
        int32_t stock_max;
        int16_t equipped_slot;
        uint16_t record_flags;
        uint16_t persona_id;
    } invalid_snapshots[] = {
        {-1, 0, 1u, 101u},
        {0, 0, 1u, 101u},
        {13, 0, 1u, 101u},
        {12, -1, 1u, 101u},
        {12, 12, 1u, 101u},
        {1, 1, 1u, 101u},
        {1, 0, 0u, 101u},
        {1, 0, 1u, 0u},
    };
    for (size_t i = 0; i < sizeof(invalid_snapshots) / sizeof(invalid_snapshots[0]); ++i) {
        p3p_battle_persona_switch_state.valid = 1u;
        p3p_battle_persona_switch_state.turn_start_persona_id = 202u;
        g_stock_max = invalid_snapshots[i].stock_max;
        g_equipped_slot = invalid_snapshots[i].equipped_slot;
        if (g_equipped_slot >= 0 && (size_t)g_equipped_slot < sizeof(g_stock) / sizeof(g_stock[0])) {
            set_slot(g_equipped_slot, invalid_snapshots[i].record_flags, invalid_snapshots[i].persona_id);
        }
        slot_out = -123;
        assert(get_equipped_persona_id(&slot_out) == 0u);
        assert(slot_out == -123);
        ctx.cmd_flags = 0x0401u;
        p3p_battle_persona_on_one_more(&ctx);
        assert(ctx.cmd_flags == 0x0401u);
        p3p_battle_persona_on_turn_start(&ctx);
        assert(p3p_battle_persona_switch_state.valid == 0u);
        assert(p3p_battle_persona_switch_state.turn_start_persona_id == 0u);
    }

    puts("test_battle_persona_switch: ALL PASSED");
    return 0;
}
