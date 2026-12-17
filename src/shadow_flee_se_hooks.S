.set noreorder
.section .text
.include "shadow_flee_se_data.inc"

.globl p3p_shadow_flee_se_hook
p3p_shadow_flee_se_hook:
    lw      $a2, 0($sp)
    li      $a3, 1
    li      $t0, 1
    bne     $s1, $t0, .Lshadow_flee_se_orig
    nop
    li      $t0, 3
    bne     $s4, $t0, .Lshadow_flee_se_orig
    nop
    li      $t0, 9
    bne     $s3, $t0, .Lshadow_flee_se_orig
    nop
    la      $s7, p3p_shadow_flee_se_vag_data
    li      $a2, P3P_SHADOW_FLEE_SE_VAG_SIZE
.Lshadow_flee_se_orig:
    j       game_shadow_flee_se_continue
    nop
