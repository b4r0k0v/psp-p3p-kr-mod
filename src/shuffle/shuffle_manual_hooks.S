.set noreorder
.section .text

.globl p3p_shuffle_pattern_hook
p3p_shuffle_pattern_hook:
    lui     $t0, %hi(p3p_shuffle_manual)
    lw      $t0, %lo(p3p_shuffle_manual)($t0)
    beqz    $t0, .Lshuffle_pattern_orig
    nop
    move    $s2, $zero
.Lshuffle_pattern_orig:
    sw      $s3, -20752($v0)
    sw      $s2, -20764($v0)
    j       game_shuffle_pattern_continue
    nop

.globl p3p_shuffle_flip_hook
p3p_shuffle_flip_hook:
    lui     $t0, %hi(p3p_shuffle_manual)
    lw      $t0, %lo(p3p_shuffle_manual)($t0)
    bnez    $t0, .Lshuffle_flip_skip
    nop
    move    $a0, $s2
    j       game_shuffle_flip_continue
    move    $a1, $s1
.Lshuffle_flip_skip:
    j       game_shuffle_flip_skip
    nop

.globl p3p_shuffle_orbit_start_hook
p3p_shuffle_orbit_start_hook:
    lui     $t0, %hi(p3p_shuffle_manual)
    lw      $t0, %lo(p3p_shuffle_manual)($t0)
    beqz    $t0, .Lshuffle_orbit_orig
    nop
    li      $v1, 5
    sw      $v1, -20768($a1)
    lhu     $v0, 0($s3)
    ins     $v0, $zero, 0, 1
    sh      $v0, 0($s3)
    sh      $zero, -20776($a1)
    sh      $zero, 4($s3)
    j       game_shuffle_orbit_start_skip
    nop
.Lshuffle_orbit_orig:
    lhu     $v0, 0($s3)
    j       game_shuffle_orbit_start_continue
    li      $v1, 5

.globl p3p_shuffle_input_hook
p3p_shuffle_input_hook:
    lui     $t0, %hi(p3p_shuffle_manual)
    lw      $t0, %lo(p3p_shuffle_manual)($t0)
    beqz    $t0, .Lshuffle_input_orig
    nop
    addiu   $sp, $sp, -16
    sw      $ra, 12($sp)
    move    $a0, $s2
    jal     p3p_shuffle_handle_input
    move    $a1, $v0
    lw      $ra, 12($sp)
    addiu   $sp, $sp, 16
    bnez    $v0, .Lshuffle_input_confirm
    nop
    j       game_shuffle_input_loop
    nop
.Lshuffle_input_orig:
    andi    $v0, $v0, 0x2000
    beqz    $v0, .Lshuffle_input_loop
    nop
.Lshuffle_input_confirm:
    j       game_shuffle_input_confirm
    nop
.Lshuffle_input_loop:
    j       game_shuffle_input_loop
    nop

.globl p3p_shuffle_layout_hook
p3p_shuffle_layout_hook:
    lui     $t0, %hi(p3p_shuffle_manual)
    lw      $t0, %lo(p3p_shuffle_manual)($t0)
    beqz    $t0, .Lshuffle_layout_orig
    nop
    li      $t0, 2
    bne     $s1, $t0, .Lshuffle_layout_orig
    nop
    j       game_shuffle_layout_2card
    addiu   $v0, $s1, -2
.Lshuffle_layout_orig:
    addiu   $v1, $s1, -3
    sltiu   $v0, $v1, 6
    j       game_shuffle_layout_continue
    nop
