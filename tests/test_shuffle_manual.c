#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern int p3p_shuffle_handle_input(void *ctx, uint32_t edges);

typedef struct {
    int default_idle;
    const void *busy_card;
    int move_count;
    int se_count;
    struct {
        int card_idx;
        uint32_t frames;
        float start_deg;
        float end_deg;
    } moves[8];
} MockShuffleState;

static MockShuffleState g_mock;

int game_shuffle_card_idle(const void *card) {
    if (g_mock.busy_card != NULL && card == g_mock.busy_card) {
        return 0;
    }
    return g_mock.default_idle;
}

void game_shuffle_orbit_move(void *ctx, int card_idx, uint32_t frames,
                             const void *center, const void *axis1,
                             const void *axis2, float start_deg,
                             float end_deg) {
    (void)ctx;
    (void)center;
    (void)axis1;
    (void)axis2;
    assert(g_mock.move_count < 8);
    g_mock.moves[g_mock.move_count].card_idx = card_idx;
    g_mock.moves[g_mock.move_count].frames = frames;
    g_mock.moves[g_mock.move_count].start_deg = start_deg;
    g_mock.moves[g_mock.move_count].end_deg = end_deg;
    ++g_mock.move_count;
}

void game_play_se(int a0, int a1, int a2, int a3) {
    assert(a0 == 0 && a1 == 1 && a2 == 0 && a3 == 0);
    ++g_mock.se_count;
}

static _Alignas(16) uint8_t g_ctx[0xB000];

static void setup_ctx(int32_t count, const float *angles) {
    memset(g_ctx, 0, sizeof(g_ctx));
    memset(&g_mock, 0, sizeof(g_mock));
    g_mock.default_idle = 1;
    *(int32_t *)(g_ctx + 0xAEF0u) = count;
    for (int32_t i = 0; i < count; ++i) {
        uint8_t *card = g_ctx + 0x9240u + (uint32_t)i * 232u;
        *(float *)(card + 0x28u) = angles[i];
    }
}

static int near_f(float a, float b) {
    return fabsf(a - b) < 1e-4f;
}

int main(void) {
    /* 1. LEFT rotation (CCW, +step) across 3 cards, including >360 wraparound */
    float ang3[3] = {0.0f, 120.0f, 380.0f};
    setup_ctx(3, ang3);
    assert(p3p_shuffle_handle_input(g_ctx, 0x0080u) == 0);
    assert(g_mock.move_count == 3);
    assert(g_mock.se_count == 1);
    assert(g_mock.moves[0].frames == 10u && near_f(g_mock.moves[0].start_deg, 0.0f) && near_f(g_mock.moves[0].end_deg, 120.0f));
    assert(near_f(g_mock.moves[1].start_deg, 120.0f) && near_f(g_mock.moves[1].end_deg, 240.0f));
    assert(near_f(g_mock.moves[2].start_deg, 20.0f) && near_f(g_mock.moves[2].end_deg, 140.0f));

    /* 2. RIGHT rotation (CW, -step) across 5 cards, including <0 wraparound */
    float ang5[5] = {-10.0f, 72.0f, 144.0f, 216.0f, 288.0f};
    setup_ctx(5, ang5);
    assert(p3p_shuffle_handle_input(g_ctx, 0x0020u) == 0);
    assert(g_mock.move_count == 5);
    assert(g_mock.se_count == 1);
    assert(near_f(g_mock.moves[0].start_deg, 350.0f) && near_f(g_mock.moves[0].end_deg, 278.0f));
    assert(near_f(g_mock.moves[4].start_deg, 288.0f) && near_f(g_mock.moves[4].end_deg, 216.0f));

    /* 3. 8 cards LEFT rotation step size 45 deg */
    float ang8[8] = {0, 45, 90, 135, 180, 225, 270, 315};
    setup_ctx(8, ang8);
    assert(p3p_shuffle_handle_input(g_ctx, 0x0080u) == 0);
    assert(g_mock.move_count == 8);
    assert(near_f(g_mock.moves[7].start_deg, 315.0f) && near_f(g_mock.moves[7].end_deg, 360.0f));

    /* 4. Simultaneous LEFT+RIGHT ignored */
    setup_ctx(3, ang3);
    assert(p3p_shuffle_handle_input(g_ctx, 0x00A0u) == 0);
    assert(g_mock.move_count == 0 && g_mock.se_count == 0);

    /* 5. All-busy or single-card-busy blocks rotation and confirm */
    setup_ctx(3, ang3);
    g_mock.default_idle = 0;
    assert(p3p_shuffle_handle_input(g_ctx, 0x0020u) == 0);
    assert(p3p_shuffle_handle_input(g_ctx, 0x2000u) == 0);
    assert(g_mock.move_count == 0 && g_mock.se_count == 0);

    setup_ctx(5, ang5);
    g_mock.busy_card = g_ctx + 0x9240u + 3u * 232u;
    assert(p3p_shuffle_handle_input(g_ctx, 0x0020u) == 0);
    assert(p3p_shuffle_handle_input(g_ctx, 0x2000u) == 0);
    assert(g_mock.move_count == 0 && g_mock.se_count == 0);

    /* 6. Idle CIRCLE confirms (and takes priority over direction buttons); CROSS is a no-op */
    setup_ctx(3, ang3);
    assert(p3p_shuffle_handle_input(g_ctx, 0x2000u) == 1);
    assert(p3p_shuffle_handle_input(g_ctx, 0x2020u) == 1);
    assert(g_mock.move_count == 0);

    assert(p3p_shuffle_handle_input(g_ctx, 0x4000u) == 0);
    assert(g_mock.move_count == 0 && g_mock.se_count == 0);

    /* 7. Invalid card counts safely return 0 without OOB array reads */
    setup_ctx(0, ang3);
    assert(p3p_shuffle_handle_input(g_ctx, 0x2000u) == 0);
    setup_ctx(8, ang8);
    *(int32_t *)(g_ctx + 0xAEF0u) = 9;
    assert(p3p_shuffle_handle_input(g_ctx, 0x2000u) == 0);

    puts("All host shuffle_manual tests passed.");
    return 0;
}
