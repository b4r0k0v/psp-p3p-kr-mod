#ifndef P3P_COMMON_SETTINGS_H
#define P3P_COMMON_SETTINGS_H

#include <stdint.h>

#define P3P_SAVE_SLOT(slot, setting, max_val) extern volatile uint32_t setting;
#include "common/settings_save_slots.inc"
#undef P3P_SAVE_SLOT

extern void p3p_apply_always_great(void);
extern void p3p_persona_memory_reset(void);
extern void p3p_init_default_tactics(void);

#endif /* P3P_COMMON_SETTINGS_H */
