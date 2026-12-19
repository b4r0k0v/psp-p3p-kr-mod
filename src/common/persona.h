#ifndef P3P_COMMON_PERSONA_H
#define P3P_COMMON_PERSONA_H

#include <stdint.h>
#include "common/game_api.h"

enum { P3P_MAX_PERSONA_STOCK = 12 };

static inline int persona_stock_max_is_valid(int32_t stock_max) {
    return stock_max > 0 && stock_max <= P3P_MAX_PERSONA_STOCK;
}

static inline uint16_t read_persona_id(const uint8_t *record) {
    return *(const uint16_t *)(record + 2);
}

/* Returns zero on failure. Writes slot_out, if provided, only on success. */
static inline uint16_t get_equipped_persona_id(int32_t *slot_out) {
    int32_t slot = game_get_equipped_persona_slot();
    int32_t stock_max = game_get_persona_stock_max();
    /* A nonnegative slot below stock_max also requires stock_max to be positive. */
    if (slot < 0 || slot >= stock_max || stock_max > P3P_MAX_PERSONA_STOCK) {
        return 0u;
    }

    const uint8_t *record = game_get_persona_record((int16_t)slot);
    if (!record) {
        return 0u;
    }

    uint16_t id = read_persona_id(record);
    if (id != 0u && slot_out) {
        *slot_out = slot;
    }
    return id;
}

#endif /* P3P_COMMON_PERSONA_H */
