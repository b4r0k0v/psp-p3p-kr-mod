.set noreorder
.set noat

.text
.global p3p_commu_field_hook
p3p_commu_field_hook:
    # Original instructions at 0x1910C4:
    #   lw   $a0, 28($s2)
    #   beqz $a0, 0x1911B4
    lw $a0, 28($s2)
    beqz $a0, .Lcommu_skip_field
    nop

    addiu $sp, $sp, -16
    sw $ra, 12($sp)
    sw $a0, 8($sp)
    jal p3p_commu_field_update
    move $a0, $s2
    lw $a0, 8($sp)
    lw $ra, 12($sp)
    addiu $sp, $sp, 16

    bnez $v0, .Lcommu_skip_field
    nop
    j game_field_state14_continue
    nop

.Lcommu_skip_field:
    j game_field_state14_return
    nop

.global p3p_commu_destroy_hook
p3p_commu_destroy_hook:
    addiu $sp, $sp, -16
    sw $ra, 12($sp)
    sw $a0, 8($sp)
    jal p3p_commu_reset
    nop
    lw $a0, 8($sp)
    lw $ra, 12($sp)
    addiu $sp, $sp, 16

    addiu $sp, $sp, -16
    j game_field_destroy_continue
    sw $s0, 0($sp)

.global commu_str_title
commu_str_title:
    # 커뮤 목록
    .byte 0x91, 0xfa, 0x89, 0xf3, 0x20, 0x89, 0xc4, 0x88, 0xc4, 0
.global commu_str_empty
commu_str_empty:
    # 지금 진행할 수 있는 커뮤가 없습니다
    .byte 0x90, 0x97, 0x84, 0x9e, 0x20, 0x90, 0x99, 0x94, 0xb5, 0x94, 0xa7
    .byte 0x20, 0x8c, 0xc1, 0x20, 0x8f, 0x99, 0x86, 0x9d, 0x20, 0x91, 0xfa
    .byte 0x89, 0xf3, 0x83, 0x84, 0x20, 0x8d, 0xff, 0x8c, 0xe9, 0x86, 0xaa
    .byte 0x86, 0xb4, 0
.global commu_str_move
commu_str_move:
    # 이동
    .byte 0x8f, 0x8f, 0x86, 0xf8, 0
.global commu_str_close
commu_str_close:
    # 닫기
    .byte 0x86, 0xb8, 0x84, 0xa3, 0

.balign 4
.global p3p_commu_warp_state
p3p_commu_warp_state:
    .space 384
