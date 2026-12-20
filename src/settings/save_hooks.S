.set noreorder
.set noat

.text
.global p3p_save_pack_hook
p3p_save_pack_hook:
    addiu $sp, $sp, -16
    sw $ra, 12($sp)
    sw $s0, 8($sp)

    lui $t0, %hi(game_mc_normal_save_return)
    addiu $t0, $t0, %lo(game_mc_normal_save_return)
    xor $t1, $ra, $t0
    sltiu $s0, $t1, 1

    jal .Lcall_orig_pack_save
    nop

    beqz $v0, .Lpack_done
    nop
    beqz $s0, .Lpack_done
    nop

    sw $v0, 4($sp)
    lw $a0, 4($v0)
    lw $a1, 0($v0)
    jal p3p_save_write_settings
    nop
    lw $v0, 4($sp)

.Lpack_done:
    lw $s0, 8($sp)
    lw $ra, 12($sp)
    jr $ra
    addiu $sp, $sp, 16

.Lcall_orig_pack_save:
    addiu $sp, $sp, -32
    j game_mc_pack_save_continue
    move $a1, $sp

.global p3p_save_load_hook
p3p_save_load_hook:
    addiu $sp, $sp, -16
    sw $ra, 12($sp)
    sw $a1, 8($sp)
    sw $a2, 4($sp)

    jal .Lcall_orig_load_save
    nop

    lw $a0, 8($sp)
    lw $a1, 4($sp)
    addiu $a0, $a0, -4
    addiu $a1, $a1, 4
    jal p3p_save_read_settings
    nop

    jal p3p_commu_reset
    nop

    lw $ra, 12($sp)
    jr $ra
    addiu $sp, $sp, 16

.Lcall_orig_load_save:
    addiu $sp, $sp, -48
    j game_load_save_continue
    sw $s3, 28($sp)

.global p3p_new_game_hook
p3p_new_game_hook:
    addiu $sp, $sp, -16
    sw $ra, 12($sp)

    jal p3p_reset_mod_settings
    nop

    jal p3p_init_default_tactics
    nop

    jal p3p_commu_reset
    nop

    lw $ra, 12($sp)
    addiu $sp, $sp, 16

    addiu $sp, $sp, -16
    j game_new_game_continue
    addiu $a0, $zero, 12
