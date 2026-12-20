.set noreorder
.set noat

.text
.global p3p_shrine_selection_hook
p3p_shrine_selection_hook:
    lui $t0, %hi(game_flow_command_return)
    addiu $t0, $t0, %lo(game_flow_command_return)
    bne $ra, $t0, .Lrandom
    li $t0, 445
    bne $s3, $t0, .Lrandom
    nop

    # The index alone can occur in an unrelated FlowScript.
    lw $t0, 0x124($s1)
    lw $t1, 163*4($t0)
    li $t2, 0x00040007
    bne $t1, $t2, .Lrandom
    lw $t1, 355*4($t0)
    li $t2, 0x002e0008
    bne $t1, $t2, .Lrandom
    lw $t1, 423*4($t0)
    li $t2, 0x50040008
    bne $t1, $t2, .Lrandom
    lw $t1, 444*4($t0)
    li $t2, 0x00ff001d
    bne $t1, $t2, .Lrandom
    nop

    j p3p_shrine_choose_card
    move $a0, $s1
.Lrandom:
    addiu $sp, $sp, -16
    j game_flow_random_continue
    sw $ra, 4($sp)

.global p3p_shrine_draw_hook
p3p_shrine_draw_hook:
    # Run while the current frame's display list is open.
    sw $ra, 20($sp)
    sw $s4, 16($sp)
    lui $t0, %hi(p3p_shrine_selection_state)
    lw $t0, %lo(p3p_shrine_selection_state)($t0)
    beqz $t0, .Lframe_finish
    nop
    addiu $sp, $sp, -16
    sw $v0, 0($sp)
    jal p3p_shrine_draw_selection
    sw $a0, 4($sp)
    lw $v0, 0($sp)
    lw $a0, 4($sp)
    addiu $sp, $sp, 16
.Lframe_finish:
    lui $t0, %hi(p3p_bench_toast_count)
    lw $t0, %lo(p3p_bench_toast_count)($t0)
    beqz $t0, .Lframe_done
    nop
    addiu $sp, $sp, -16
    sw $v0, 0($sp)
    jal p3p_draw_bench_toast
    sw $a0, 4($sp)
    lw $v0, 0($sp)
    lw $a0, 4($sp)
    addiu $sp, $sp, 16
.Lframe_done:
    addiu $sp, $sp, -16
    sw $v0, 0($sp)
    jal p3p_commu_draw
    sw $a0, 4($sp)
    lw $v0, 0($sp)
    lw $a0, 4($sp)
    addiu $sp, $sp, 16
    j game_frame_finish_continue
    nop

.global shrine_list_title
shrine_list_title:
    # 복제할 카드 선택
    .byte 0x8a, 0xc8, 0x8f, 0xc7, 0x94, 0xa7, 0x20, 0x91, 0xe6, 0x87, 0x9e
    .byte 0x20, 0x8b, 0xfc, 0x92, 0xdc, 0
.global shrine_quantity
shrine_quantity:
    # 보유
    .byte 0x8a, 0xc7, 0x8e, 0xf2, 0
.global shrine_confirm_title
shrine_confirm_title:
    # 카드를 맡기겠습니까?
    .byte 0x91, 0xe6, 0x87, 0x9e, 0x88, 0xf9, 0x20, 0x89, 0x96, 0x84, 0xa3
    .byte 0x83, 0xbd, 0x8c, 0xe9, 0x86, 0xaa, 0x84, 0xaf, '?', 0
.global shrine_label_back
shrine_label_back:
    # 뒤로
    .byte 0x87, 0x93, 0x88, 0xc3, 0
.global shrine_label_page
shrine_label_page:
    # 페이지
    .byte 0x93, 0xdb, 0x8f, 0x8f, 0x90, 0x97, 0
.global shrine_label_deposit
shrine_label_deposit:
    # 맡기기
    .byte 0x89, 0x96, 0x84, 0xa3, 0x84, 0xa3, 0
.global shrine_label_slash
shrine_label_slash:
    .asciz "/"

.balign 4
.global p3p_shrine_selection_state
p3p_shrine_selection_state:
    .space 528
