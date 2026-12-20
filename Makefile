BUILD := build/mod
TEST_BUILD := build/tests
ORIGINAL_ISO ?= build/xdelta-verify/original.iso
MOD_PAYLOAD := $(BUILD)/hooks.elf
PYTHON := .venv/bin/python
HOST_CC := gcc
HOST_CFLAGS := -Wall -Wextra -Werror -Isrc

include make/sources.mk
include make/game_symbols.mk

LINK_PAYLOAD := psp-ld -EL --emit-relocs --section-start=.text=0x6be000 --entry=p3p_base_xp_hook

.PHONY: all clean test
all: $(MOD_PAYLOAD)

$(BUILD):
	mkdir -p $@

$(BUILD)/shadow_flee_se_data.inc: tools/gen_shadow_flee_se.py tools/common/iso9660.py tools/common/binary.py $(ORIGINAL_ISO) | $(BUILD)
	$(PYTHON) tools/gen_shadow_flee_se.py --iso $(ORIGINAL_ISO) --output $@

$(BUILD)/gameplay/shadow_flee_se_hooks.o: src/gameplay/shadow_flee_se_hooks.S $(BUILD)/shadow_flee_se_data.inc
	@mkdir -p $(dir $@)
	psp-gcc -Wa,--fatal-warnings,-I$(BUILD) -Isrc -G0 -mno-abicalls -fno-pic -MMD -MP -c $< -o $@

$(BUILD)/%.o: src/%.S
	@mkdir -p $(dir $@)
	psp-gcc -Wa,--fatal-warnings -Isrc -G0 -mno-abicalls -fno-pic -MMD -MP -c $< -o $@

$(BUILD)/%.o: src/%.c
	@mkdir -p $(dir $@)
	psp-gcc -Wall -Wextra -Werror -Os -Isrc -G0 -mno-abicalls -fno-pic -ffreestanding \
		-fno-strict-aliasing -fno-jump-tables -fno-tree-switch-conversion -MMD -MP -c $< -o $@

$(MOD_PAYLOAD): $(OBJECTS) Makefile make/sources.mk make/game_symbols.mk
	$(LINK_PAYLOAD) $(GAME_SYMBOLS) -o $@ $(OBJECTS)

clean:
	rm -rf $(BUILD)/hooks.elf \
		$(BUILD)/gameplay $(BUILD)/settings $(BUILD)/battle \
		$(BUILD)/fusion $(BUILD)/shrine $(BUILD)/shuffle $(BUILD)/ui $(BUILD)/commu

test:
	@mkdir -p $(TEST_BUILD)
	$(HOST_CC) $(HOST_CFLAGS) tests/test_battle_drop.c -o $(TEST_BUILD)/test_battle_drop
	$(HOST_CC) $(HOST_CFLAGS) tests/test_battle_persona_switch.c src/battle/battle_persona_switch.c -o $(TEST_BUILD)/test_battle_persona_switch
	$(HOST_CC) $(HOST_CFLAGS) tests/test_persona_memory.c src/battle/persona_memory.c -o $(TEST_BUILD)/test_persona_memory
	$(HOST_CC) $(HOST_CFLAGS) tests/test_save_settings.c src/settings/save_settings.c -o $(TEST_BUILD)/test_save_settings
	$(HOST_CC) $(HOST_CFLAGS) tests/test_shuffle_manual.c src/shuffle/shuffle_manual.c -lm -o $(TEST_BUILD)/test_shuffle_manual
	$(HOST_CC) $(HOST_CFLAGS) tests/test_commu_warp.c src/commu/commu_warp.c -o $(TEST_BUILD)/test_commu_warp
	$(TEST_BUILD)/test_battle_drop
	$(TEST_BUILD)/test_battle_persona_switch
	$(TEST_BUILD)/test_persona_memory
	$(TEST_BUILD)/test_save_settings
	$(TEST_BUILD)/test_shuffle_manual
	$(TEST_BUILD)/test_commu_warp

-include $(OBJECTS:.o=.d)
