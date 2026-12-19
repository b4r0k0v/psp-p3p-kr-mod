#include <stdint.h>

enum {
    SKILL_SLOTS = 8,
    MAX_CANDIDATES = 6 * SKILL_SLOTS,
    /* Twelve regular results and the separate special-fusion result fit together. */
    CACHED_RESULTS = 16,
    BUTTON_LEFT = 0x0080,
    BUTTON_RIGHT = 0x0020,
    BUTTON_UP = 0x0010,
    BUTTON_DOWN = 0x0040,
    BUTTON_CIRCLE = 0x2000,
    BUTTON_CROSS = 0x4000,
    BUTTON_TRIANGLE = 0x1000,
    KEY_ICON_CIRCLE = 178,
    KEY_ICON_CROSS = 179,
    KEY_ICON_TRIANGLE = 181,
    STOCK_HELP_VISIBLE = 0x0800,
    CANDIDATE_VISIBLE = 5,
    SKILL_NAME_LIMIT = 624,
};

typedef uint8_t Byte;

/* Game object offsets and their observed layouts are in reverse/ucks45140-fusion.md. */
typedef struct {
    const Byte *result;
    uint16_t persona;
    uint16_t candidates[MAX_CANDIDATES];
    uint8_t count;
    uint8_t limit;
} InheritancePool;

typedef struct {
    InheritancePool pools[CACHED_RESULTS];
    unsigned next_pool;
    const Byte *context;
    Byte *display;
    Byte *result;
    const InheritancePool *pool;
    uint16_t skills[SKILL_SLOTS];
    uint16_t inherited[SKILL_SLOTS];
    uint8_t slots[SKILL_SLOTS];
    uint8_t selected[SKILL_SLOTS];
    uint8_t cursor;
    uint8_t scroll;
    uint8_t hide_panel;
    uint8_t chosen;
    uint8_t limit;
} InheritanceState;

_Static_assert(sizeof(InheritanceState) <= 2048, "Fusion payload state exceeds its allocation");

extern InheritanceState p3p_fusion_state;
extern volatile uint32_t game_fusion_button_edges;
extern void game_fusion_open_help(Byte *owner);
extern void game_fusion_close_help(Byte *owner, int play_sound);
extern void game_play_se(int a0, int a1, int a2, int se_id);
extern int game_is_female_route(void);
extern const char *game_skill_name(unsigned skill_id);
extern void p3p_shrine_rect(uint32_t color, int x, int y, int width, int height);
extern void p3p_shrine_text(uint32_t color, int x, int y, const char *text);
extern void p3p_draw_panel(uint32_t bg, uint32_t border, int x, int y, int width, int height);
extern void p3p_draw_accent_row(uint32_t fill, uint32_t accent, int x, int y, int width, int height);
extern void p3p_draw_key_icon(int sprite_id, int x, int y, int scale);
extern const char fusion_inherit[], fusion_candidate[], fusion_stats[], fusion_list[], fusion_prev[];
extern const char shrine_label_decide[], shrine_label_cancel[];

static uint16_t read_half(const Byte *object, unsigned offset)
{
    return *(const uint16_t *)(object + offset);
}

static void write_half(Byte *object, unsigned offset, uint16_t value)
{
    *(uint16_t *)(object + offset) = value;
}

static Byte *read_pointer(const Byte *object, unsigned offset)
{
    return (Byte *)(uintptr_t)*(const uint32_t *)(object + offset);
}

static int stock_help_visible(const Byte *display)
{
    return read_half(display, 0x520) & STOCK_HELP_VISIBLE;
}

static int find_selected_position(const InheritanceState *state, unsigned index)
{
    for (unsigned position = 0; position < state->chosen; ++position) {
        if (state->selected[position] == index)
            return (int)position;
    }
    return -1;
}

static int is_candidate_selected(const InheritanceState *state, unsigned index)
{
    return find_selected_position(state, index) >= 0;
}

static void show_candidate_help(const InheritanceState *state)
{
    Byte *display = state->display;
    const int sel_pos = find_selected_position(state, state->cursor);
    const uint8_t slot = state->slots[sel_pos >= 0 ? (unsigned)sel_pos : state->chosen];
    if (display[0xa0] != slot) {
        display[0xa1] = display[0xa0];
        display[0xa0] = slot;
    }
}

/* The lottery owns this list and releases it before the preview opens. */
void p3p_fusion_record_pool(const Byte *persona, const Byte *head, unsigned limit)
{
    InheritanceState *state = &p3p_fusion_state;
    const Byte *result = persona - 4;
    unsigned index = 0;
    while (index < CACHED_RESULTS && state->pools[index].result != result)
        ++index;
    if (index == CACHED_RESULTS) {
        index = state->next_pool;
        state->next_pool = (index + 1) % CACHED_RESULTS;
    }

    InheritancePool *pool = &state->pools[index];
    pool->result = result;
    pool->persona = read_half(persona, 2);
    pool->count = 0;
    pool->limit = limit;
    for (const Byte *node = read_pointer(head, 12); node; node = read_pointer(node, 12)) {
        if (pool->count == MAX_CANDIDATES) {
            pool->count = 0;
            return;
        }
        pool->candidates[pool->count++] = read_half(node, 20);
    }
}

static const InheritancePool *find_pool(const Byte *result)
{
    InheritanceState *state = &p3p_fusion_state;
    const uint16_t persona = read_half(result, 6);
    for (unsigned index = 0; index < CACHED_RESULTS; ++index) {
        const InheritancePool *pool = &state->pools[index];
        if (pool->result == result && pool->persona == persona)
            return pool;
    }
    return 0;
}

static int begin_selection(Byte *context, Byte *display, Byte *result)
{
    InheritanceState *state = &p3p_fusion_state;
    const InheritancePool *pool = find_pool(result);
    if (!pool || !pool->count)
        return 0;

    unsigned slot_count = 0;
    for (unsigned slot = 0; slot < SKILL_SLOTS; ++slot) {
        const uint16_t skill = read_half(result, 0x10 + slot * 2);
        const uint16_t inherited = read_half(result, 0x3e + slot * 2);
        state->skills[slot] = skill;
        state->inherited[slot] = inherited;
        if (!inherited)
            continue;
        unsigned index = 0;
        while (index < pool->count && pool->candidates[index] != inherited)
            ++index;
        if (index == pool->count || skill != inherited)
            return 0;
        state->slots[slot_count++] = slot;
    }
    if (!slot_count || slot_count > pool->limit || slot_count > pool->count)
        return 0;

    state->context = context;
    state->display = display;
    state->result = result;
    state->pool = pool;
    state->chosen = 0;
    state->cursor = 0;
    state->scroll = 0;
    state->hide_panel = 0;
    state->limit = slot_count;
    return 1;
}

static void display_skills(int selecting)
{
    InheritanceState *state = &p3p_fusion_state;
    const int cursor_selected = selecting && is_candidate_selected(state, state->cursor);
    unsigned count = 0;
    unsigned inherited_mask = 0;
    for (unsigned slot = 0, position = 0; slot < SKILL_SLOTS; ++slot) {
        uint16_t skill = state->skills[slot];
        uint16_t inherited = state->inherited[slot];
        if (selecting && inherited) {
            if (position < state->chosen)
                skill = state->pool->candidates[state->selected[position]];
            else if (position == state->chosen)
                skill = cursor_selected ? 0 : state->pool->candidates[state->cursor];
            else
                skill = 0;
            inherited = skill;
            ++position;
        }
        write_half(state->display, 0xa6 + slot * 12, skill);
        if (skill)
            count = slot + 1;
        if (inherited)
            inherited_mask |= 1 << slot;
    }
    write_half(state->display, 0x104, count);
    state->display[0x106] = inherited_mask;
}

static void sync_scroll(InheritanceState *state)
{
    if (!state->pool || state->pool->count <= CANDIDATE_VISIBLE) {
        state->scroll = 0;
        return;
    }
    if (state->cursor < state->scroll)
        state->scroll = state->cursor;
    else if (state->cursor >= state->scroll + CANDIDATE_VISIBLE)
        state->scroll = state->cursor - (CANDIDATE_VISIBLE - 1);
    const unsigned max_scroll = state->pool->count - CANDIDATE_VISIBLE;
    if (state->scroll > max_scroll)
        state->scroll = max_scroll;
}

static void move_cursor(int direction)
{
    InheritanceState *state = &p3p_fusion_state;
    const int count = state->pool->count;
    int cursor = (int)state->cursor + direction;
    if (cursor < 0)
        cursor = count - 1;
    else if (cursor >= count)
        cursor = 0;
    state->cursor = cursor;
}

static void move_cursor_page(int direction)
{
    InheritanceState *state = &p3p_fusion_state;
    const int count = state->pool->count;
    int target = (int)state->cursor + direction * CANDIDATE_VISIBLE;
    while (target < 0)
        target += count;
    while (target >= count)
        target -= count;
    state->cursor = target;
}

static void advance_to_unselected(InheritanceState *state)
{
    const int count = state->pool->count;
    for (int i = 0; i < count; ++i) {
        move_cursor(1);
        if (!is_candidate_selected(state, state->cursor))
            return;
    }
}

static unsigned format_pair(char *buf, unsigned a, unsigned b)
{
    unsigned len = 0;
    if (a >= 10)
        buf[len++] = '0' + a / 10;
    buf[len++] = '0' + a % 10;
    buf[len++] = '/';
    if (b >= 10)
        buf[len++] = '0' + b / 10;
    buf[len++] = '0' + b % 10;
    buf[len] = 0;
    return len;
}

int p3p_fusion_preview_input(Byte *context)
{
    InheritanceState *state = &p3p_fusion_state;
    const uint32_t buttons = game_fusion_button_edges;
    Byte *result = read_pointer(context, 0xa70);
    Byte *owner = read_pointer(context, 0);
    Byte *display = owner ? read_pointer(owner, 0x38) : 0;

    /* The preview input handler also handles the material tabs. */
    if (!display || !result || read_pointer(display, 0) != result + 4 ||
        read_half(context, 0xa76) + read_half(context, 0xa78) + 1 != read_half(context, 0xa74)) {
        state->context = 0;
        return 0;
    }

    if (state->context != context || state->display != display || state->result != result) {
        state->context = 0;
        if (!(buttons & BUTTON_CIRCLE))
            return 0;
        if (stock_help_visible(display))
            return 1;
        if ((result[0] & 2) ||
            !begin_selection(context, display, result))
            return 0;
        display_skills(1);
        game_fusion_open_help(owner);
        show_candidate_help(state);
        return 1;
    }

    if (buttons & BUTTON_CROSS) {
        game_play_se(0, 0, 0, 2);
        if (state->chosen > 0) {
            state->cursor = state->selected[--state->chosen];
            sync_scroll(state);
            display_skills(1);
            show_candidate_help(state);
        } else {
            game_fusion_close_help(owner, 0);
            display_skills(0);
            state->context = 0;
        }
    } else if (buttons & BUTTON_CIRCLE) {
        if (is_candidate_selected(state, state->cursor)) {
            game_play_se(0, 0, 0, 2);
            return 1;
        }
        state->selected[state->chosen++] = state->cursor;
        if (state->chosen == state->limit) {
            display_skills(1);
            for (unsigned position = 0; position < state->limit; ++position) {
                const unsigned slot = state->slots[position];
                const uint16_t skill = state->pool->candidates[state->selected[position]];
                write_half(result, 0x10 + slot * 2, skill);
                write_half(result, 0x3e + slot * 2, skill);
            }
            /* Let this Circle press open the game's confirmation and close skill help. */
            state->context = 0;
            return 0;
        }
        game_play_se(0, 0, 0, 1);
        advance_to_unselected(state);
        sync_scroll(state);
        display_skills(1);
        show_candidate_help(state);
    } else if (buttons & (BUTTON_LEFT | BUTTON_UP | BUTTON_RIGHT | BUTTON_DOWN)) {
        uint8_t prev = state->cursor;
        if (buttons & (BUTTON_UP | BUTTON_DOWN))
            move_cursor((buttons & BUTTON_UP) ? -1 : 1);
        else if (state->pool->count > CANDIDATE_VISIBLE)
            move_cursor_page((buttons & BUTTON_LEFT) ? -1 : 1);
        else
            move_cursor((buttons & BUTTON_LEFT) ? -1 : 1);
        if (state->cursor != prev)
            game_play_se(0, 1, 0, 0);
        sync_scroll(state);
        display_skills(1);
        show_candidate_help(state);
    } else if (buttons & BUTTON_TRIANGLE) {
        state->hide_panel ^= 1;
        game_play_se(0, 1, 0, 5);
    }
    return 1;
}

/* The game draws its stock footer once for the current preview context. */
int p3p_fusion_is_selecting(const Byte *context)
{
    return p3p_fusion_state.context == context;
}

int p3p_fusion_draw_help_guide(const Byte *context)
{
    const InheritanceState *state = &p3p_fusion_state;
    if (state->context != context)
        return 0;

    const int female = game_is_female_route() != 0;
    const uint32_t panel_bg = female ? 0x540a20ff : 0x003b5dff;
    const uint32_t header_bg = female ? 0x3b0616ff : 0x002842ff;
    const uint32_t border = female ? 0xff8ab8ff : 0x5eb8f2ff;
    const uint32_t divider = female ? 0xff8ab899 : 0x5eb8f299;
    const uint32_t header_color = female ? 0xffc8dfff : 0x9ce2ffff;
    const uint32_t row_sel_bg = female ? 0x851c48ff : 0x165a8eff;
    const uint32_t accent_gold = female ? 0xffde00ff : 0xffc449ff;
    const uint32_t chosen_dot = female ? 0xffde00ff : 0x8cc63fff;
    const uint32_t chosen_text = female ? 0xb07c92ff : 0x7ca2bdff;
    const uint32_t normal_text = female ? 0xfff0f6ff : 0xeaf6ffff;
    const uint32_t sub_color = female ? 0xffe2eeff : 0xd8f0ffff;
    const uint32_t scroll_track = female ? 0x3b0616ff : 0x002842ff;

    if (!state->hide_panel && state->pool && state->pool->count) {
        const unsigned count = state->pool->count;
        const unsigned visible = count < CANDIDATE_VISIBLE ? count : CANDIDATE_VISIBLE;
        const int has_scroll = count > CANDIDATE_VISIBLE;
        const int row_w = has_scroll ? 204 : 212;

        p3p_draw_panel(panel_bg, border, 21, 59, 224, 123);
        p3p_shrine_rect(header_bg, 22, 60, 222, 20);
        p3p_shrine_text(header_color, 30, 62, fusion_inherit);
        p3p_shrine_text(header_color, 58, 62, fusion_candidate);

        char counter[8];
        const unsigned len = format_pair(counter, state->cursor + 1, count);
        p3p_shrine_text(0xffffffff, 237 - (int)(len * 10), 62, counter);
        p3p_shrine_rect(divider, 22, 80, 222, 1);

        for (unsigned i = 0; i < visible; ++i) {
            const unsigned idx = state->scroll + i;
            const int row_y = 84 + (int)(i * 19);
            const unsigned skill_id = state->pool->candidates[idx];
            const char *name = (skill_id && skill_id < SKILL_NAME_LIMIT) ? game_skill_name(skill_id) : 0;

            const int is_chosen = is_candidate_selected(state, idx);
            if (idx == state->cursor) {
                if (is_chosen) {
                    p3p_draw_accent_row(row_sel_bg, chosen_dot, 27, row_y, row_w, 17);
                    p3p_shrine_rect(chosen_dot, 32, row_y + 6, 4, 4);
                    if (name)
                        p3p_shrine_text(chosen_text, 40, row_y - 1, name);
                } else {
                    p3p_draw_accent_row(row_sel_bg, accent_gold, 27, row_y, row_w, 17);
                    if (name)
                        p3p_shrine_text(0xffffffff, 35, row_y - 1, name);
                }
            } else if (is_chosen) {
                p3p_shrine_rect(chosen_dot, 29, row_y + 6, 4, 4);
                if (name)
                    p3p_shrine_text(chosen_text, 37, row_y - 1, name);
            } else if (name) {
                p3p_shrine_text(normal_text, 35, row_y - 1, name);
            }
        }

        if (has_scroll) {
            p3p_shrine_rect(scroll_track, 237, 84, 3, 93);
            int thumb_h = (93 * CANDIDATE_VISIBLE) / (int)count;
            if (thumb_h < 14)
                thumb_h = 14;
            const int thumb_y = 84 + ((93 - thumb_h) * (int)state->scroll) / (int)(count - CANDIDATE_VISIBLE);
            p3p_shrine_rect(border, 237, thumb_y, 3, thumb_h);
        }
    }

    char progress[8];
    format_pair(progress, state->chosen + 1, state->limit);

    const int width = 244;
    p3p_shrine_rect(panel_bg, 21, 251, width, 18);
    p3p_shrine_rect(border, 21, 251, width, 1);
    p3p_shrine_rect(accent_gold, 21, 251, 3, 18);
    /* Draw each token separately so 0x20 does not render as a dot glyph. */
    p3p_shrine_text(header_color, 31, 250, fusion_inherit);
    p3p_shrine_text(0xffffffff, 60, 250, progress);
    p3p_shrine_rect(divider, 96, 254, 1, 12);
    p3p_draw_key_icon(KEY_ICON_CIRCLE, 104, 252, 0x0c00);
    p3p_shrine_text(sub_color, 122, 250, shrine_label_decide);
    p3p_draw_key_icon(KEY_ICON_CROSS, 156, 252, 0x0c00);
    p3p_shrine_text(sub_color, 174, 250, state->chosen ? fusion_prev : shrine_label_cancel);
    p3p_draw_key_icon(KEY_ICON_TRIANGLE, 208, 252, 0x0c00);
    p3p_shrine_text(sub_color, 226, 250, state->hide_panel ? fusion_list : fusion_stats);
    return 1;
}
