.set noreorder
.set noat

.text
.global p3p_battle_persona_change_done_hook
p3p_battle_persona_change_done_hook:
    # Skip `ins $v0, $zero, 0xa, 0x1` at 0x001C7C8C so bit 0x400 remains set
    # for unlimited Persona re-switching before committing an action.
    j game_battle_persona_change_done_continue
    lhu $a1, 20($a0)

.global p3p_battle_turn_start_hook
p3p_battle_turn_start_hook:
    addiu $sp, $sp, -16
    sw $ra, 12($sp)
    sw $v0, 8($sp)
    sw $v1, 4($sp)
    jal p3p_battle_persona_on_turn_start
    move $a0, $s8
    lw $v1, 4($sp)
    lw $v0, 8($sp)
    lw $ra, 12($sp)
    addiu $sp, $sp, 16
    # Displaced instructions from 0x001CB4D4:
    # ori $v0, $v0, 0x400; ins $v1, $zero, 0x6, 0x1 ($v1 came from lhu).
    ori $v0, $v0, 0x400
    j game_battle_turn_start_continue
    andi $v1, $v1, 0xffbf

.global p3p_battle_one_more_hook
p3p_battle_one_more_hook:
    addiu $sp, $sp, -16
    sw $ra, 12($sp)
    sw $v1, 8($sp)
    jal p3p_battle_persona_on_one_more
    move $a0, $s8
    lw $v1, 8($sp)
    lw $ra, 12($sp)
    addiu $sp, $sp, 16
    # Displaced instructions from 0x001CB3F0.
    lw $v0, 16($v1)
    j game_battle_one_more_continue
    andi $v0, $v0, 0x20

.balign 4
.global p3p_battle_persona_switch_state
p3p_battle_persona_switch_state:
    .space 8
