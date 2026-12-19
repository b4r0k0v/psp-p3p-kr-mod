#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    uint32_t active;
    int32_t orig_slot;
    uint32_t persona_id;
} PersonaMemoryState;

volatile uint32_t p3p_persona_restore = 0u;
volatile PersonaMemoryState p3p_persona_memory_state = {0u, -1, 0u};

static int32_t g_stock_max = 6;
static int16_t g_equipped_slot = 0;
static uint8_t g_stock[12][52];
static int g_equip_calls = 0;
static int16_t g_last_equip_slot = -1;
static int g_promote_calls = 0;
static char g_lookup_calls[64];
static size_t g_lookup_count;

static void record_lookup(char call) {
    assert(g_lookup_count + 1 < sizeof(g_lookup_calls));
    g_lookup_calls[g_lookup_count++] = call;
    g_lookup_calls[g_lookup_count] = '\0';
}

int32_t game_get_persona_stock_max(void) {
    record_lookup('M');
    return g_stock_max;
}

int16_t game_get_equipped_persona_slot(void) {
    record_lookup('S');
    return g_equipped_slot;
}

const uint8_t *game_get_persona_record(int16_t slot) {
    record_lookup('R');
    if (slot < 0 || slot >= g_stock_max || slot >= 12) {
        return NULL;
    }
    uint16_t flags = *(const uint16_t *)(g_stock[slot] + 0);
    if ((flags & 1u) == 0u) {
        return NULL;
    }
    return g_stock[slot];
}

int32_t game_equip_persona(int16_t slot) {
    ++g_equip_calls;
    g_last_equip_slot = slot;
    if (game_get_persona_record(slot) == NULL) {
        return 0;
    }
    g_equipped_slot = slot;
    return 1;
}

void game_promote_equipped_persona(void) {
    ++g_promote_calls;
    if (g_equipped_slot <= 0 || g_equipped_slot >= g_stock_max) {
        return;
    }
    uint8_t tmp[52];
    memcpy(tmp, g_stock[g_equipped_slot], sizeof(tmp));
    for (int i = g_equipped_slot; i > 0; --i) {
        memcpy(g_stock[i], g_stock[i - 1], sizeof(tmp));
    }
    memcpy(g_stock[0], tmp, sizeof(tmp));
    g_equipped_slot = 0;
}

void p3p_persona_memory_reset(void);
void p3p_persona_memory_on_battle_start(void);
void p3p_persona_memory_on_battle_end(void);

static void set_slot(int slot, uint16_t flags, uint16_t persona_id) {
    memset(g_stock[slot], 0, sizeof(g_stock[slot]));
    *(uint16_t *)(g_stock[slot] + 0) = flags;
    *(uint16_t *)(g_stock[slot] + 2) = persona_id;
}

static void reset_env(int32_t stock_max, int16_t equipped, uint32_t restore_flag) {
    memset(g_stock, 0, sizeof(g_stock));
    g_stock_max = stock_max;
    g_equipped_slot = equipped;
    g_equip_calls = 0;
    g_last_equip_slot = -1;
    g_promote_calls = 0;
    g_lookup_count = 0;
    g_lookup_calls[0] = '\0';
    p3p_persona_restore = restore_flag;
    p3p_persona_memory_reset();
}

int main(void) {
    /* 1. Basic restore when ON and switched mid-battle (vanilla promotes switched persona to slot 0) */
    reset_env(8, 0, 1u);
    set_slot(0, 1u, 101u); /* Orpheus / auto-buff */
    set_slot(1, 1u, 202u); /* Apsaras */
    set_slot(2, 1u, 303u); /* Pixie */
    p3p_persona_memory_on_battle_start();
    assert(p3p_persona_memory_state.active == 1u);
    assert(p3p_persona_memory_state.orig_slot == 0);
    assert(p3p_persona_memory_state.persona_id == 101u);
    /* Simulate switching to slot 1 and game calling 0xec60 at battle end */
    g_equipped_slot = 1;
    game_promote_equipped_persona();
    g_promote_calls = 0;
    p3p_persona_memory_on_battle_end();
    assert(g_equip_calls == 1 && g_last_equip_slot == 1);
    assert(g_promote_calls == 1 && g_equipped_slot == 0);
    assert(*(uint16_t *)(g_stock[0] + 2) == 101u);
    assert(*(uint16_t *)(g_stock[1] + 2) == 202u);
    assert(p3p_persona_memory_state.active == 0u);

    /* Duplicate end call does nothing */
    p3p_persona_memory_on_battle_end();
    assert(g_equip_calls == 1 && g_promote_calls == 1);

    /* 2. OFF keeps final equipped persona */
    reset_env(8, 1, 0u);
    set_slot(1, 1u, 202u);
    set_slot(2, 1u, 303u);
    p3p_persona_memory_on_battle_start();
    g_equipped_slot = 2;
    p3p_persona_memory_on_battle_end();
    assert(g_equip_calls == 0 && g_equipped_slot == 2);

    /* 3. No switch during battle -> does not call game_equip_persona */
    reset_env(8, 1, 1u);
    set_slot(1, 1u, 202u);
    p3p_persona_memory_on_battle_start();
    p3p_persona_memory_on_battle_end();
    assert(g_equip_calls == 0 && g_equipped_slot == 1);

    /* 4. Earlier slot deleted in Shuffle Time -> original persona shifted from slot 2 to slot 1 */
    reset_env(8, 2, 1u);
    set_slot(0, 1u, 101u);
    set_slot(1, 1u, 150u);
    set_slot(2, 1u, 202u);
    set_slot(3, 1u, 303u);
    p3p_persona_memory_on_battle_start();
    /* Simulate deleting slot 1 and shifting slots down, currently equipped slot 2 (now 303) */
    set_slot(1, 1u, 202u);
    set_slot(2, 1u, 303u);
    set_slot(3, 0u, 0u);
    g_equipped_slot = 2;
    p3p_persona_memory_on_battle_end();
    assert(g_equip_calls == 1 && g_last_equip_slot == 1);
    assert(g_promote_calls == 1 && g_equipped_slot == 0);
    assert(*(uint16_t *)(g_stock[0] + 2) == 202u);

    /* 5. Original persona itself discarded/replaced in Shuffle Time -> keep current */
    reset_env(8, 1, 1u);
    set_slot(0, 1u, 101u);
    set_slot(1, 1u, 202u);
    set_slot(2, 1u, 303u);
    p3p_persona_memory_on_battle_start();
    set_slot(1, 1u, 404u); /* replaced with new persona */
    g_equipped_slot = 2;
    p3p_persona_memory_on_battle_end();
    assert(g_equip_calls == 0 && g_equipped_slot == 2);

    /* 6. Invalid / unequipped at battle start -> no snapshot */
    reset_env(6, -1, 1u);
    p3p_persona_memory_on_battle_start();
    assert(p3p_persona_memory_state.active == 0u);
    p3p_persona_memory_on_battle_end();
    assert(g_equip_calls == 0);

    reset_env(6, 0, 1u);
    set_slot(0, 0u, 202u); /* unoccupied flag */
    p3p_persona_memory_on_battle_start();
    assert(p3p_persona_memory_state.active == 0u);

    /* Lookup order differs between start and cleanup. Cleanup can restore when unequipped. */
    reset_env(12, 11, 1u);
    set_slot(11, 1u, 202u);
    p3p_persona_memory_on_battle_start();
    assert(strcmp(g_lookup_calls, "SMR") == 0);
    assert(p3p_persona_memory_state.active == 1u);
    assert(p3p_persona_memory_state.orig_slot == 11);
    assert(p3p_persona_memory_state.persona_id == 202u);
    g_equipped_slot = -1;
    p3p_persona_memory_on_battle_end();
    assert(strcmp(g_lookup_calls, "SMRMSRR") == 0);
    assert(g_equip_calls == 1 && g_last_equip_slot == 11 && g_promote_calls == 1);

    /* Cleanup rejects invalid stock before reading the equipped slot or any record. */
    reset_env(1, 0, 1u);
    set_slot(0, 1u, 202u);
    p3p_persona_memory_on_battle_start();
    assert(p3p_persona_memory_state.active == 1u);
    g_stock_max = 13;
    p3p_persona_memory_on_battle_end();
    assert(strcmp(g_lookup_calls, "SMRM") == 0);
    assert(g_equip_calls == 0);
    assert(p3p_persona_memory_state.active == 0u);

    puts("All host persona_memory tests passed.");
    return 0;
}
