#include <stdint.h>

enum {
    P3P_MAX_PERSONA_STOCK = 12,
    P3P_CMD_FLAG_PERSONA_READY = 0x0400u,
};

typedef struct {
    uint32_t valid;
    uint32_t turn_start_persona_id;
} BattlePersonaSwitchState;

extern volatile BattlePersonaSwitchState p3p_battle_persona_switch_state;

extern int32_t game_get_persona_stock_max(void);
extern int16_t game_get_equipped_persona_slot(void);
extern const uint8_t *game_get_persona_record(int16_t slot);

static int is_protagonist_ctx(const void *ctx) {
    if (!ctx) {
        return 0;
    }
    const uint8_t *ctx_bytes = (const uint8_t *)ctx;
    const uint8_t *unit = *(const uint8_t * const *)(ctx_bytes + 0x30);
    if (!unit) {
        return 0;
    }
    if (unit[0xA2] != 0u) {
        return 0;
    }
    return *(const uint16_t *)(unit + 0xA4) == 1u;
}

static uint16_t current_equipped_persona_id(void) {
    int32_t slot = (int32_t)game_get_equipped_persona_slot();
    int32_t stock_max = game_get_persona_stock_max();
    if (slot < 0 || slot >= stock_max || stock_max <= 0 || stock_max > P3P_MAX_PERSONA_STOCK) {
        return 0u;
    }
    const uint8_t *rec = game_get_persona_record((int16_t)slot);
    if (!rec) {
        return 0u;
    }
    return *(const uint16_t *)(rec + 2);
}

/* Clear any saved turn-start Persona snapshot. */
void p3p_battle_persona_switch_reset(void) {
    p3p_battle_persona_switch_state.valid = 0u;
    p3p_battle_persona_switch_state.turn_start_persona_id = 0u;
}

/* Snapshot the protagonist's equipped Persona ID at the start of their turn. */
void p3p_battle_persona_on_turn_start(void *ctx) {
    if (!is_protagonist_ctx(ctx)) {
        return;
    }
    uint16_t pid = current_equipped_persona_id();
    if (pid == 0u) {
        p3p_battle_persona_switch_reset();
        return;
    }
    p3p_battle_persona_switch_state.valid = 1u;
    p3p_battle_persona_switch_state.turn_start_persona_id = (uint32_t)pid;
}

/* Enforce the once-per-turn Persona switch rule when entering a 1 MORE continuation. */
void p3p_battle_persona_on_one_more(void *ctx) {
    if (!is_protagonist_ctx(ctx) || p3p_battle_persona_switch_state.valid == 0u) {
        return;
    }
    uint16_t cur_pid = current_equipped_persona_id();
    if (cur_pid != 0u && cur_pid != (uint16_t)p3p_battle_persona_switch_state.turn_start_persona_id) {
        uint16_t *flags = (uint16_t *)((uint8_t *)ctx + 0x18);
        *flags &= (uint16_t)~P3P_CMD_FLAG_PERSONA_READY;
    }
}
