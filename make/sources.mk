MOD_SRCS := \
	ui/draw_hooks.S \
	ui/draw.c \
	gameplay/gameplay_hooks.S \
	settings/settings_data.S \
	settings/menu.S \
	fusion/fusion_hooks.S \
	fusion/fusion_inheritance.c \
	shrine/shrine_hooks.S \
	shrine/shrine_selection.c \
	battle/battle_drop_hooks.S \
	battle/battle_drop.c \
	battle/bench_xp_hooks.S \
	battle/bench_xp.c \
	gameplay/condition_hooks.S \
	gameplay/condition.c \
	battle/persona_memory_hooks.S \
	battle/persona_memory.c \
	battle/battle_persona_switch_hooks.S \
	battle/battle_persona_switch.c \
	battle/instant_analyze_hooks.S \
	shuffle/shuffle_manual_hooks.S \
	shuffle/shuffle_manual.c \
	gameplay/golden_shadow_stealth_hooks.S \
	battle/default_tactics_hooks.S \
	gameplay/shadow_flee_se_hooks.S \
	settings/save_hooks.S \
	settings/save_settings.c \
	commu/commu_warp_hooks.S \
	commu/commu_warp.c

OBJECTS := $(patsubst %,$(BUILD)/%.o,$(basename $(MOD_SRCS)))
