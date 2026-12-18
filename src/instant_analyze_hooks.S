.set noreorder
.section .text

.globl p3p_instant_analyze_hook
p3p_instant_analyze_hook:
    bnez    $v0, .Linstant_analyze_now
    nop
    lui     $t0, %hi(p3p_instant_analyze)
    lw      $t0, %lo(p3p_instant_analyze)($t0)
    bnez    $t0, .Linstant_analyze_now
    nop
    j       game_analyze_wait_start
    nop
.Linstant_analyze_now:
    j       game_analyze_complete_now
    nop
