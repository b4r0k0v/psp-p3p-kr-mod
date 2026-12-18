#include <stdint.h>

enum {
    SHUFFLE_MAX_CARDS = 8,
    SHUFFLE_CARD_STRIDE = 232,
    SHUFFLE_ROTATE_FRAMES = 10u,
    SHUFFLE_FULL_CIRCLE_DEG = 360,
    SHUFFLE_OFF_CARDS = 0x9240u,
    SHUFFLE_OFF_CARD_COUNT = 0xAEF0u,
    SHUFFLE_CARD_OFF_ANGLE = 0x28u,
    SHUFFLE_CARD_OFF_VEC0 = 0x2Cu,
    SHUFFLE_CARD_OFF_VEC1 = 0x38u,
    SHUFFLE_CARD_OFF_VEC2 = 0x44u,
    BTN_RIGHT = 0x0020u,
    BTN_LEFT = 0x0080u,
    BTN_CIRCLE = 0x2000u,
};

extern int game_shuffle_card_idle(const void *card);
extern void game_shuffle_orbit_move(void *ctx, int card_idx, uint32_t frames,
                                    const void *center, const void *axis1,
                                    const void *axis2, float start_deg,
                                    float end_deg);
extern void game_play_se(int a0, int a1, int a2, int a3);

static inline float f32_from_int(int32_t v) {
    volatile int32_t tmp = v;
    return (float)tmp;
}

static inline float read_f32(const uint8_t *p) {
    return *(const float *)p;
}

/* Handle manual Shuffle Time selection in Shuffle1's circular orbit state. */
int p3p_shuffle_handle_input(void *ctx, uint32_t edges) {
    uint8_t *base = (uint8_t *)ctx;
    int32_t count = *(const int32_t *)(base + SHUFFLE_OFF_CARD_COUNT);
    if (count <= 0 || count > SHUFFLE_MAX_CARDS) {
        return 0;
    }

    int all_idle = 1;
    for (int32_t i = 0; i < count; ++i) {
        const uint8_t *card = base + SHUFFLE_OFF_CARDS + (uint32_t)i * SHUFFLE_CARD_STRIDE;
        if (game_shuffle_card_idle(card) == 0) {
            all_idle = 0;
            break;
        }
    }

    if ((edges & BTN_CIRCLE) != 0u) {
        return all_idle ? 1 : 0;
    }

    uint32_t lr = edges & (BTN_LEFT | BTN_RIGHT);
    if (!all_idle || (lr != BTN_LEFT && lr != BTN_RIGHT)) {
        return 0;
    }

    float full = f32_from_int(SHUFFLE_FULL_CIRCLE_DEG);
    float zero = f32_from_int(0);
    float step = full / (float)count;

    for (int32_t i = 0; i < count; ++i) {
        const uint8_t *card = base + SHUFFLE_OFF_CARDS + (uint32_t)i * SHUFFLE_CARD_STRIDE;
        float start = read_f32(card + SHUFFLE_CARD_OFF_ANGLE);
        float end;
        if (lr == BTN_LEFT) {
            if (start > full) {
                start -= full;
            }
            end = start + step;
        } else {
            if (start < zero) {
                start += full;
            }
            end = start - step;
        }
        game_shuffle_orbit_move(ctx, i, SHUFFLE_ROTATE_FRAMES,
                                card + SHUFFLE_CARD_OFF_VEC0,
                                card + SHUFFLE_CARD_OFF_VEC1,
                                card + SHUFFLE_CARD_OFF_VEC2,
                                start, end);
    }

    game_play_se(0, 1, 0, 0);
    return 0;
}
