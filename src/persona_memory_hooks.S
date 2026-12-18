.set noreorder
.set noat

.text
.global p3p_battle_init_hook
p3p_battle_init_hook:
    addiu $sp, $sp, -32
    sw $ra, 28($sp)
    sw $a0, 24($sp)
    sw $a1, 20($sp)
    sw $a2, 16($sp)
    jal p3p_persona_memory_on_battle_start
    sw $a3, 12($sp)
    jal p3p_battle_drop_reset
    nop
    lw $a3, 12($sp)
    lw $a2, 16($sp)
    lw $a1, 20($sp)
    lw $a0, 24($sp)
    lw $ra, 28($sp)
    addiu $sp, $sp, 32
    # Displaced prologue instructions from 0x001B62A8.
    addiu $sp, $sp, -16
    j game_battle_init_continue
    sw $ra, 12($sp)

.global p3p_battle_cleanup_hook
p3p_battle_cleanup_hook:
    addiu $sp, $sp, -32
    sw $ra, 28($sp)
    sw $a0, 24($sp)
    sw $a1, 20($sp)
    sw $a2, 16($sp)
    jal p3p_persona_memory_on_battle_end
    sw $a3, 12($sp)
    jal p3p_battle_drop_reset
    nop
    lw $a3, 12($sp)
    lw $a2, 16($sp)
    lw $a1, 20($sp)
    lw $a0, 24($sp)
    lw $ra, 28($sp)
    addiu $sp, $sp, 32
    # Displaced prologue instructions from 0x001B615C.
    addiu $sp, $sp, -16
    j game_battle_cleanup_continue
    sw $s1, 4($sp)

.balign 4
.global p3p_persona_memory_state
p3p_persona_memory_state:
    .space 12
