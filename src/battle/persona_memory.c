#include <stdint.h>

enum {
    P3P_MAX_PERSONA_STOCK = 12,
};

typedef struct {
    uint32_t active;
    int32_t orig_slot;
    uint32_t persona_id;
} PersonaMemoryState;

extern volatile uint32_t p3p_persona_restore;
extern volatile PersonaMemoryState p3p_persona_memory_state;

extern int32_t game_get_persona_stock_max(void);
extern int16_t game_get_equipped_persona_slot(void);
extern const uint8_t *game_get_persona_record(int16_t slot);
extern int32_t game_equip_persona(int16_t slot);
extern void game_promote_equipped_persona(void);

static uint16_t read_persona_id(const uint8_t *rec) {
    return *(const uint16_t *)(rec + 2);
}

static void restore_slot(int32_t cur_slot, int32_t target_slot) {
    if (cur_slot != target_slot && game_equip_persona((int16_t)target_slot) != 0) {
        game_promote_equipped_persona();
    }
}

/* Clear any saved battle-start Persona snapshot. */
void p3p_persona_memory_reset(void) {
    p3p_persona_memory_state.active = 0u;
    p3p_persona_memory_state.orig_slot = -1;
    p3p_persona_memory_state.persona_id = 0u;
}

/* Snapshot the protagonist's equipped Persona slot and ID at battle start. */
void p3p_persona_memory_on_battle_start(void) {
    p3p_persona_memory_reset();

    int32_t slot = (int32_t)game_get_equipped_persona_slot();
    int32_t stock_max = game_get_persona_stock_max();
    if (slot < 0 || slot >= stock_max || stock_max <= 0 || stock_max > P3P_MAX_PERSONA_STOCK) {
        return;
    }

    const uint8_t *rec = game_get_persona_record((int16_t)slot);
    if (!rec) {
        return;
    }

    uint16_t pid = read_persona_id(rec);
    if (pid == 0u) {
        return;
    }

    p3p_persona_memory_state.active = 1u;
    p3p_persona_memory_state.orig_slot = slot;
    p3p_persona_memory_state.persona_id = (uint32_t)pid;
}

/* Restore the pre-battle Persona at battle cleanup entry (before teardown) if enabled and still in stock. */
void p3p_persona_memory_on_battle_end(void) {
    uint32_t active = p3p_persona_memory_state.active;
    int32_t orig_slot = p3p_persona_memory_state.orig_slot;
    uint32_t persona_id = p3p_persona_memory_state.persona_id;
    p3p_persona_memory_reset();

    if (active == 0u || p3p_persona_restore == 0u || persona_id == 0u) {
        return;
    }

    int32_t stock_max = game_get_persona_stock_max();
    if (stock_max <= 0 || stock_max > P3P_MAX_PERSONA_STOCK) {
        return;
    }

    int32_t cur_slot = (int32_t)game_get_equipped_persona_slot();
    if (orig_slot >= 0 && orig_slot < stock_max) {
        const uint8_t *orig_rec = game_get_persona_record((int16_t)orig_slot);
        if (orig_rec && read_persona_id(orig_rec) == (uint16_t)persona_id) {
            restore_slot(cur_slot, orig_slot);
            return;
        }
    }

    /* Fall back to scanning stock in case another Persona was discarded and slots shifted. */
    for (int32_t i = 0; i < stock_max; ++i) {
        const uint8_t *rec = game_get_persona_record((int16_t)i);
        if (rec && read_persona_id(rec) == (uint16_t)persona_id) {
            restore_slot(cur_slot, i);
            return;
        }
    }
}
