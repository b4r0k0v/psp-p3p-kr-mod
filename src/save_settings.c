#include <stdint.h>

enum {
    P3P_SAVE_OFFSET = 0x15000u,
    P3P_SAVE_BLOCK_SIZE = 256u,
    P3P_SAVE_MAGIC = 0x314D3350u,
    P3P_SAVE_VERSION = 1u,
    P3P_SAVE_COUNT = 13u,
    P3P_SAVE_MAX_COUNT = 60u,
    P3P_FNV_INIT = 0x811C9DC5u,
    P3P_FNV_PRIME = 0x01000193u,
};

#ifndef P3P_SAVE_HOST_TEST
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
#else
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
#endif

static uint32_t read_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static void write_u32_le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xffu);
    p[1] = (uint8_t)((v >> 8) & 0xffu);
    p[2] = (uint8_t)((v >> 16) & 0xffu);
    p[3] = (uint8_t)((v >> 24) & 0xffu);
}

static uint32_t fnv1a_u32(uint32_t hash, uint32_t v) {
    for (uint32_t i = 0; i < 4u; ++i) {
        hash ^= (v >> (i * 8u)) & 0xffu;
        hash *= P3P_FNV_PRIME;
    }
    return hash;
}

static uint32_t max_value_for_index(uint32_t index) {
    return (index < 2u) ? 4u : 1u;
}

static uint32_t sanitize_value(uint32_t index, uint32_t val) {
    return (val <= max_value_for_index(index)) ? val : 0u;
}

static uint32_t get_setting(uint32_t index) {
    switch (index) {
    case 0u: return p3p_xp_mode;
    case 1u: return p3p_money_mode;
    case 2u: return p3p_bench_xp;
    case 3u: return p3p_battle_drop_100;
    case 4u: return p3p_always_great;
    case 5u: return p3p_ignore_inherit_type;
    case 6u: return p3p_shrine_wait_one_day;
    case 7u: return p3p_community_affinity_zero;
    case 8u: return p3p_persona_restore;
    case 9u: return p3p_instant_analyze;
    case 10u: return p3p_shuffle_manual;
    case 11u: return p3p_tactics_initialized;
    case 12u: return p3p_golden_shadow_stealth;
    default: return 0u;
    }
}

static void set_setting(uint32_t index, uint32_t val) {
    switch (index) {
    case 0u: p3p_xp_mode = val; break;
    case 1u: p3p_money_mode = val; break;
    case 2u: p3p_bench_xp = val; break;
    case 3u: p3p_battle_drop_100 = val; break;
    case 4u: p3p_always_great = val; break;
    case 5u: p3p_ignore_inherit_type = val; break;
    case 6u: p3p_shrine_wait_one_day = val; break;
    case 7u: p3p_community_affinity_zero = val; break;
    case 8u: p3p_persona_restore = val; break;
    case 9u: p3p_instant_analyze = val; break;
    case 10u: p3p_shuffle_manual = val; break;
    case 11u: p3p_tactics_initialized = val; break;
    case 12u: p3p_golden_shadow_stealth = val; break;
    default: break;
    }
}

/* Reset all persisted mod settings to their defaults (AUTO/OFF). */
void p3p_reset_mod_settings(void) {
    for (uint32_t i = 0; i < P3P_SAVE_COUNT; ++i) {
        set_setting(i, 0u);
    }
    p3p_persona_memory_reset();
}

/* Write the v1 mod settings block into the unused tail of the save buffer. */
void p3p_save_write_settings(void *buf, uint32_t total_size) {
    if (buf == 0 || total_size < P3P_SAVE_OFFSET + P3P_SAVE_BLOCK_SIZE) {
        return;
    }

    uint8_t *dst = (uint8_t *)buf + P3P_SAVE_OFFSET;
    uint32_t values[P3P_SAVE_MAX_COUNT];
    for (uint32_t i = 0; i < P3P_SAVE_COUNT; ++i) {
        values[i] = sanitize_value(i, get_setting(i));
    }
    for (uint32_t i = P3P_SAVE_COUNT; i < P3P_SAVE_MAX_COUNT; ++i) {
        values[i] = 0u;
    }

    uint32_t checksum = P3P_FNV_INIT;
    checksum = fnv1a_u32(checksum, P3P_SAVE_MAGIC);
    checksum = fnv1a_u32(checksum, P3P_SAVE_VERSION);
    checksum = fnv1a_u32(checksum, P3P_SAVE_COUNT);
    for (uint32_t i = 0; i < P3P_SAVE_COUNT; ++i) {
        checksum = fnv1a_u32(checksum, values[i]);
    }

    write_u32_le(dst + 0u, P3P_SAVE_MAGIC);
    write_u32_le(dst + 4u, P3P_SAVE_VERSION);
    write_u32_le(dst + 8u, P3P_SAVE_COUNT);
    write_u32_le(dst + 12u, checksum);
    for (uint32_t i = 0; i < P3P_SAVE_MAX_COUNT; ++i) {
        write_u32_le(dst + 16u + i * 4u, values[i]);
    }
}

/* Read and validate the mod settings block, falling back to defaults on mismatch. */
void p3p_save_read_settings(const void *buf, uint32_t total_size) {
    p3p_reset_mod_settings();

    if (buf == 0 || total_size < P3P_SAVE_OFFSET + 16u) {
        return;
    }

    const uint8_t *src = (const uint8_t *)buf + P3P_SAVE_OFFSET;
    uint32_t magic = read_u32_le(src + 0u);
    uint32_t version = read_u32_le(src + 4u);
    uint32_t count = read_u32_le(src + 8u);
    uint32_t stored_checksum = read_u32_le(src + 12u);

    if (magic == P3P_SAVE_MAGIC && version != 0u && count != 0u &&
        count <= P3P_SAVE_MAX_COUNT &&
        total_size >= P3P_SAVE_OFFSET + 16u + count * 4u) {
        uint32_t checksum = P3P_FNV_INIT;
        checksum = fnv1a_u32(checksum, magic);
        checksum = fnv1a_u32(checksum, version);
        checksum = fnv1a_u32(checksum, count);
        for (uint32_t i = 0; i < count; ++i) {
            uint32_t val = read_u32_le(src + 16u + i * 4u);
            checksum = fnv1a_u32(checksum, val);
        }

        if (checksum == stored_checksum) {
            uint32_t n = (count < P3P_SAVE_COUNT) ? count : P3P_SAVE_COUNT;
            for (uint32_t i = 0; i < n; ++i) {
                uint32_t val = read_u32_le(src + 16u + i * 4u);
                set_setting(i, sanitize_value(i, val));
            }
        }
    }

    if (p3p_tactics_initialized == 0u) {
        p3p_init_default_tactics();
    }

    if (p3p_always_great != 0u) {
        p3p_apply_always_great();
    }
}
