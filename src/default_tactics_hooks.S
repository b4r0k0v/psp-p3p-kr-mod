.set noreorder
.section .text

.globl p3p_default_tactics_hook
p3p_default_tactics_hook:
    sh      $v1, 8($s0)
    li      $t0, 4
    sb      $t0, 20($s0)
    j       game_default_tactics_continue
    nop

.globl p3p_init_default_tactics
p3p_init_default_tactics:
    addiu   $sp, $sp, -16
    sw      $ra, 12($sp)
    sw      $s0, 8($sp)
    li      $s0, 2

.Linit_default_tactics_loop:
    move    $a0, $s0
    jal     game_set_tactics
    li      $a1, 4
    addiu   $s0, $s0, 1
    slti    $t0, $s0, 11
    bnez    $t0, .Linit_default_tactics_loop
    nop

    lui     $t0, %hi(p3p_tactics_initialized)
    li      $t1, 1
    sw      $t1, %lo(p3p_tactics_initialized)($t0)

    lw      $s0, 8($sp)
    lw      $ra, 12($sp)
    jr      $ra
    addiu   $sp, $sp, 16

.balign 4
.globl p3p_tactics_initialized
p3p_tactics_initialized:
    .word 0
