#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

volatile uint32_t p3p_xp_mode = 0;
volatile uint32_t p3p_money_mode = 0;
volatile uint32_t p3p_bench_xp = 0;
volatile uint32_t p3p_battle_drop_100 = 0;
volatile uint32_t p3p_always_great = 0;
volatile uint32_t p3p_ignore_inherit_type = 0;
volatile uint32_t p3p_shrine_wait_one_day = 0;
volatile uint32_t p3p_community_affinity_zero = 0;
volatile uint32_t p3p_persona_restore = 0;
volatile uint32_t p3p_instant_analyze = 0;
volatile uint32_t p3p_shuffle_manual = 0;
volatile uint32_t p3p_tactics_initialized = 0;
volatile uint32_t p3p_golden_shadow_stealth = 0;

static int g_apply_always_great_calls = 0;
static int g_persona_memory_reset_calls = 0;
static int g_init_default_tactics_calls = 0;

void p3p_apply_always_great(void) {
    ++g_apply_always_great_calls;
}

void p3p_persona_memory_reset(void) {
    ++g_persona_memory_reset_calls;
}

void p3p_init_default_tactics(void) {
    ++g_init_default_tactics_calls;
    p3p_tactics_initialized = 1u;
}

void p3p_reset_mod_settings(void);
void p3p_save_write_settings(void *buf, uint32_t total_size);
void p3p_save_read_settings(const void *buf, uint32_t total_size);

enum {
    TEST_SAVE_SIZE = 0x159a0u,
    TEST_BLOCK_OFFSET = 0x15000u,
    TEST_MAGIC = 0x314D3350u,
    TEST_FNV_INIT = 0x811C9DC5u,
    TEST_FNV_PRIME = 0x01000193u,
};

static uint32_t read_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void write_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xffu);
    p[1] = (uint8_t)((v >> 8) & 0xffu);
    p[2] = (uint8_t)((v >> 16) & 0xffu);
    p[3] = (uint8_t)((v >> 24) & 0xffu);
}

static uint32_t fnv_word(uint32_t h, uint32_t w) {
    for (uint32_t i = 0; i < 4u; ++i) {
        h ^= (w >> (i * 8u)) & 0xffu;
        h *= TEST_FNV_PRIME;
    }
    return h;
}

static void set_all(uint32_t xp, uint32_t money, uint32_t bench, uint32_t drop,
                    uint32_t great, uint32_t inherit, uint32_t shrine, uint32_t comm,
                    uint32_t restore, uint32_t analyze, uint32_t shuffle,
                    uint32_t golden_stealth) {
    p3p_xp_mode = xp;
    p3p_money_mode = money;
    p3p_bench_xp = bench;
    p3p_battle_drop_100 = drop;
    p3p_always_great = great;
    p3p_ignore_inherit_type = inherit;
    p3p_shrine_wait_one_day = shrine;
    p3p_community_affinity_zero = comm;
    p3p_persona_restore = restore;
    p3p_instant_analyze = analyze;
    p3p_shuffle_manual = shuffle;
    p3p_golden_shadow_stealth = golden_stealth;
}

static void assert_all(uint32_t xp, uint32_t money, uint32_t bench, uint32_t drop,
                       uint32_t great, uint32_t inherit, uint32_t shrine, uint32_t comm,
                       uint32_t restore, uint32_t analyze, uint32_t shuffle,
                       uint32_t golden_stealth) {
    assert(p3p_xp_mode == xp);
    assert(p3p_money_mode == money);
    assert(p3p_bench_xp == bench);
    assert(p3p_battle_drop_100 == drop);
    assert(p3p_always_great == great);
    assert(p3p_ignore_inherit_type == inherit);
    assert(p3p_shrine_wait_one_day == shrine);
    assert(p3p_community_affinity_zero == comm);
    assert(p3p_persona_restore == restore);
    assert(p3p_instant_analyze == analyze);
    assert(p3p_shuffle_manual == shuffle);
    assert(p3p_golden_shadow_stealth == golden_stealth);
}

static void write_custom_block(uint8_t *buf, uint32_t magic, uint32_t version,
                               uint32_t count, const uint32_t *vals, int corrupt_csum) {
    uint8_t *blk = buf + TEST_BLOCK_OFFSET;
    memset(blk, 0, 256u);
    uint32_t h = TEST_FNV_INIT;
    h = fnv_word(h, magic);
    h = fnv_word(h, version);
    h = fnv_word(h, count);
    for (uint32_t i = 0; i < count; ++i) {
        h = fnv_word(h, vals[i]);
        write_le32(blk + 16u + i * 4u, vals[i]);
    }
    if (corrupt_csum) {
        h ^= 1u;
    }
    write_le32(blk + 0u, magic);
    write_le32(blk + 4u, version);
    write_le32(blk + 8u, count);
    write_le32(blk + 12u, h);
}

static void test_save_slot_order(uint8_t *buf) {
    /* Keep this v1 fixture independent of the production slot list. */
    static volatile uint32_t *const settings[13] = {
        [0] = &p3p_xp_mode,
        [1] = &p3p_money_mode,
        [2] = &p3p_bench_xp,
        [3] = &p3p_battle_drop_100,
        [4] = &p3p_always_great,
        [5] = &p3p_ignore_inherit_type,
        [6] = &p3p_shrine_wait_one_day,
        [7] = &p3p_community_affinity_zero,
        [8] = &p3p_persona_restore,
        [9] = &p3p_instant_analyze,
        [10] = &p3p_shuffle_manual,
        [11] = &p3p_tactics_initialized,
        [12] = &p3p_golden_shadow_stealth,
    };

    for (uint32_t slot = 0; slot < 13u; ++slot) {
        uint32_t values[13] = {0};
        uint32_t max_value = slot < 2u ? 4u : 1u;
        values[slot] = max_value;
        for (uint32_t i = 0; i < 13u; ++i) {
            *settings[i] = values[i];
        }
        p3p_save_write_settings(buf, TEST_SAVE_SIZE);
        for (uint32_t i = 0; i < 13u; ++i) {
            assert(read_le32(buf + TEST_BLOCK_OFFSET + 16u + i * 4u) == values[i]);
        }

        write_custom_block(buf, TEST_MAGIC, 1u, 13u, values, 0);
        for (uint32_t i = 0; i < 13u; ++i) {
            *settings[i] = values[i] ^ 1u;
        }
        g_init_default_tactics_calls = 0;
        p3p_save_read_settings(buf, TEST_SAVE_SIZE);
        for (uint32_t i = 0; i < 13u; ++i) {
            /* The default tactics hook also sets slot 11 when absent from the save. */
            assert(*settings[i] == (i == 11u ? 1u : values[i]));
        }
        assert(g_init_default_tactics_calls == (slot != 11u));

        values[slot] = max_value + 1u;
        *settings[slot] = values[slot];
        p3p_save_write_settings(buf, TEST_SAVE_SIZE);
        assert(read_le32(buf + TEST_BLOCK_OFFSET + 16u + slot * 4u) == 0u);

        write_custom_block(buf, TEST_MAGIC, 1u, 13u, values, 0);
        g_init_default_tactics_calls = 0;
        p3p_save_read_settings(buf, TEST_SAVE_SIZE);
        assert(*settings[slot] == (slot == 11u ? 1u : 0u));
        assert(g_init_default_tactics_calls == 1);
    }
}

int main(void) {
    static uint8_t buf[TEST_SAVE_SIZE];

    /* 1. Round-trip with always_great=1/0, tactics_initialized=1/0, golden_shadow_stealth=1/0 */
    memset(buf, 0, sizeof(buf));
    set_all(4u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u);
    p3p_tactics_initialized = 1u;
    p3p_save_write_settings(buf, sizeof(buf));
    assert(read_le32(buf + TEST_BLOCK_OFFSET) == TEST_MAGIC);
    assert(read_le32(buf + TEST_BLOCK_OFFSET + 4u) == 1u);
    assert(read_le32(buf + TEST_BLOCK_OFFSET + 8u) == 13u);

    set_all(0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
    p3p_tactics_initialized = 0u;
    g_apply_always_great_calls = 0;
    g_init_default_tactics_calls = 0;
    p3p_save_read_settings(buf, sizeof(buf));
    assert_all(4u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u);
    assert(p3p_tactics_initialized == 1u);
    assert(g_apply_always_great_calls == 1);
    assert(g_init_default_tactics_calls == 0);

    set_all(1u, 3u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 0u);
    p3p_tactics_initialized = 0u;
    p3p_save_write_settings(buf, sizeof(buf));
    set_all(4u, 4u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 1u);
    p3p_tactics_initialized = 0u;
    g_apply_always_great_calls = 0;
    g_init_default_tactics_calls = 0;
    p3p_save_read_settings(buf, sizeof(buf));
    assert_all(1u, 3u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 0u);
    assert(p3p_tactics_initialized == 1u);
    assert(g_apply_always_great_calls == 0);
    assert(g_init_default_tactics_calls == 1);

    /* 2. Uninitialized (zeroed) legacy save resets to defaults and initializes tactics once */
    memset(buf, 0, sizeof(buf));
    set_all(2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u);
    p3p_tactics_initialized = 0u;
    g_apply_always_great_calls = 0;
    g_init_default_tactics_calls = 0;
    p3p_save_read_settings(buf, sizeof(buf));
    assert_all(0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
    assert(p3p_tactics_initialized == 1u);
    assert(g_apply_always_great_calls == 0);
    assert(g_init_default_tactics_calls == 1);

    /* 3. Corruption & invalid header fallbacks */
    uint32_t valid_vals[13] = {3u, 1u, 1u, 0u, 1u, 1u, 0u, 1u, 1u, 1u, 1u, 1u, 1u};
    write_custom_block(buf, TEST_MAGIC ^ 1u, 1u, 13u, valid_vals, 0);
    set_all(1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u);
    p3p_tactics_initialized = 1u;
    g_init_default_tactics_calls = 0;
    p3p_save_read_settings(buf, sizeof(buf));
    assert_all(0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
    assert(p3p_tactics_initialized == 1u);
    assert(g_init_default_tactics_calls == 1);

    write_custom_block(buf, TEST_MAGIC, 1u, 13u, valid_vals, 1);
    set_all(1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u);
    p3p_tactics_initialized = 1u;
    g_init_default_tactics_calls = 0;
    p3p_save_read_settings(buf, sizeof(buf));
    assert_all(0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
    assert(p3p_tactics_initialized == 1u);
    assert(g_init_default_tactics_calls == 1);

    write_custom_block(buf, TEST_MAGIC, 0u, 13u, valid_vals, 0);
    set_all(1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u);
    p3p_tactics_initialized = 1u;
    g_init_default_tactics_calls = 0;
    p3p_save_read_settings(buf, sizeof(buf));
    assert_all(0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
    assert(p3p_tactics_initialized == 1u);
    assert(g_init_default_tactics_calls == 1);

    write_custom_block(buf, TEST_MAGIC, 1u, 0u, valid_vals, 0);
    set_all(1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u);
    p3p_tactics_initialized = 1u;
    g_init_default_tactics_calls = 0;
    p3p_save_read_settings(buf, sizeof(buf));
    assert_all(0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
    assert(p3p_tactics_initialized == 1u);
    assert(g_init_default_tactics_calls == 1);

    uint32_t vals61[61];
    memset(vals61, 0, sizeof(vals61));
    for (uint32_t i = 0; i < 13u; ++i) {
        vals61[i] = 1u;
    }
    write_custom_block(buf, TEST_MAGIC, 1u, 61u, vals61, 0);
    set_all(1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u);
    p3p_tactics_initialized = 1u;
    g_init_default_tactics_calls = 0;
    p3p_save_read_settings(buf, sizeof(buf));
    assert_all(0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
    assert(p3p_tactics_initialized == 1u);
    assert(g_init_default_tactics_calls == 1);

    /* 4. Out-of-range value clamping with valid checksum */
    uint32_t oob_vals[13] = {5u, 4u, 2u, 1u, 0u, 1u, 99u, 1u, 7u, 2u, 3u, 5u, 2u};
    write_custom_block(buf, TEST_MAGIC, 1u, 13u, oob_vals, 0);
    g_init_default_tactics_calls = 0;
    p3p_save_read_settings(buf, sizeof(buf));
    assert_all(0u, 4u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u);
    assert(p3p_tactics_initialized == 1u);
    assert(g_init_default_tactics_calls == 1);

    /* 5. Forward/backward version compatibility (8/9/10/11/12-item legacy & 20-item future) */
    uint32_t v100_vals[8] = {2u, 3u, 1u, 1u, 0u, 1u, 1u, 1u};
    write_custom_block(buf, TEST_MAGIC, 1u, 8u, v100_vals, 0);
    set_all(4u, 4u, 0u, 0u, 1u, 0u, 0u, 0u, 1u, 1u, 1u, 1u);
    g_init_default_tactics_calls = 0;
    p3p_save_read_settings(buf, sizeof(buf));
    assert_all(2u, 3u, 1u, 1u, 0u, 1u, 1u, 1u, 0u, 0u, 0u, 0u);
    assert(p3p_tactics_initialized == 1u);
    assert(g_init_default_tactics_calls == 1);

    uint32_t v140_vals[9] = {1u, 4u, 0u, 1u, 0u, 1u, 0u, 1u, 1u};
    write_custom_block(buf, TEST_MAGIC, 1u, 9u, v140_vals, 0);
    set_all(4u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 0u, 1u, 1u, 1u);
    g_init_default_tactics_calls = 0;
    p3p_save_read_settings(buf, sizeof(buf));
    assert_all(1u, 4u, 0u, 1u, 0u, 1u, 0u, 1u, 1u, 0u, 0u, 0u);
    assert(p3p_tactics_initialized == 1u);
    assert(g_init_default_tactics_calls == 1);

    uint32_t v150_vals[10] = {2u, 1u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 1u};
    write_custom_block(buf, TEST_MAGIC, 1u, 10u, v150_vals, 0);
    set_all(4u, 0u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 0u, 1u, 1u);
    g_init_default_tactics_calls = 0;
    p3p_save_read_settings(buf, sizeof(buf));
    assert_all(2u, 1u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 1u, 0u, 0u);
    assert(p3p_tactics_initialized == 1u);
    assert(g_init_default_tactics_calls == 1);

    uint32_t v162_vals[11] = {2u, 1u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 1u, 1u};
    write_custom_block(buf, TEST_MAGIC, 1u, 11u, v162_vals, 0);
    set_all(4u, 0u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 1u);
    g_init_default_tactics_calls = 0;
    p3p_save_read_settings(buf, sizeof(buf));
    assert_all(2u, 1u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 1u, 1u, 0u);
    assert(p3p_tactics_initialized == 1u);
    assert(g_init_default_tactics_calls == 1);

    uint32_t v163_vals[12] = {1u, 2u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 1u, 1u, 1u};
    write_custom_block(buf, TEST_MAGIC, 1u, 12u, v163_vals, 0);
    set_all(4u, 4u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 1u);
    g_apply_always_great_calls = 0;
    g_init_default_tactics_calls = 0;
    p3p_save_read_settings(buf, TEST_BLOCK_OFFSET + 64u);
    assert_all(1u, 2u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 1u, 1u, 0u);
    assert(p3p_tactics_initialized == 1u);
    assert(g_apply_always_great_calls == 1);
    assert(g_init_default_tactics_calls == 0);

    uint32_t future_vals[20] = {
        1u, 2u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 1u, 1u, 1u, 1u,
        9u, 9u, 9u, 9u, 9u, 9u, 9u
    };
    write_custom_block(buf, TEST_MAGIC, 2u, 20u, future_vals, 0);
    set_all(0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
    g_apply_always_great_calls = 0;
    g_init_default_tactics_calls = 0;
    p3p_save_read_settings(buf, sizeof(buf));
    assert_all(1u, 2u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 1u, 1u, 1u);
    assert(p3p_tactics_initialized == 1u);
    assert(g_apply_always_great_calls == 1);
    assert(g_init_default_tactics_calls == 0);

    /* 6. Short buffer and NULL guards */
    memset(buf, 0xaa, sizeof(buf));
    set_all(3u, 3u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u);
    p3p_tactics_initialized = 1u;
    p3p_save_write_settings(NULL, sizeof(buf));
    p3p_save_write_settings(buf, TEST_BLOCK_OFFSET + 255u);
    assert(buf[TEST_BLOCK_OFFSET] == 0xaa);

    g_init_default_tactics_calls = 0;
    p3p_save_read_settings(NULL, sizeof(buf));
    assert_all(0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
    assert(p3p_tactics_initialized == 0u);
    assert(g_init_default_tactics_calls == 0);
    set_all(3u, 3u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u);
    p3p_tactics_initialized = 1u;
    p3p_save_read_settings(buf, TEST_BLOCK_OFFSET + 15u);
    assert_all(0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
    assert(p3p_tactics_initialized == 0u);
    assert(g_init_default_tactics_calls == 0);

    /* 7. Explicit reset */
    set_all(4u, 4u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u);
    p3p_tactics_initialized = 1u;
    g_persona_memory_reset_calls = 0;
    p3p_reset_mod_settings();
    assert_all(0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
    assert(p3p_tactics_initialized == 0u);
    assert(g_persona_memory_reset_calls == 1);

    test_save_slot_order(buf);

    puts("All host save_settings tests passed.");
    return 0;
}
