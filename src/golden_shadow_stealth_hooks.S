.set noreorder
.set noat

.text
.global p3p_golden_shadow_stealth_hook
p3p_golden_shadow_stealth_hook:
    li $t0, 3
    bne $a0, $t0, .Lnormal_detect
    nop
    lui $t0, %hi(p3p_golden_shadow_stealth)
    lw $t0, %lo(p3p_golden_shadow_stealth)($t0)
    bnez $t0, .Lblock_detect
    nop
.Lnormal_detect:
    subu $v0, $v0, $a0
    j game_shadow_detect_continue
    sll $v0, $v0, 2
.Lblock_detect:
    j game_shadow_detect_none
    nop
