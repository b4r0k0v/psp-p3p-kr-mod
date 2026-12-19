.set noreorder
.set noat

.text
# RRGGBBAA, x, y, string. The original font API takes float coordinates.
.global p3p_ui_draw_text
p3p_ui_draw_text:
    mtc1 $a1, $f12
    mtc1 $a2, $f13
    cvt.s.w $f12, $f12
    cvt.s.w $f13, $f13
    mtc1 $zero, $f14
    move $a1, $zero
    li $a2, 1
    move $t0, $zero
    j game_draw_text
    move $t1, $zero

# RRGGBBAA, x, y, bmd_handle, message_index.
.global p3p_ui_draw_bmd_text
p3p_ui_draw_bmd_text:
    mtc1 $a1, $f12
    mtc1 $a2, $f13
    cvt.s.w $f12, $f12
    cvt.s.w $f13, $f13
    mtc1 $zero, $f14
    move $t1, $t0
    move $t0, $a3
    li $a1, 1
    move $a2, $zero
    j game_draw_bmd_text
    li $a3, 1

# RRGGBBAA, x, y, width, height. Match the rectangle API used by mod settings.
.global p3p_ui_draw_rect
p3p_ui_draw_rect:
    addiu $sp, $sp, -32
    sw $ra, 28($sp)
    wsbw $a0, $a0
    sw $a0, 0($sp)
    mtc1 $a1, $f0
    mtc1 $a2, $f1
    mtc1 $a3, $f2
    mtc1 $t0, $f3
    cvt.s.w $f0, $f0
    cvt.s.w $f1, $f1
    cvt.s.w $f2, $f2
    cvt.s.w $f3, $f3
    swc1 $f0, 4($sp)
    swc1 $f1, 8($sp)
    swc1 $f2, 12($sp)
    jal game_prepare_rect
    swc1 $f3, 16($sp)
    move $a0, $sp
    addiu $a1, $sp, 4
    move $a2, $zero
    jal game_draw_rect
    mtc1 $zero, $f12
    lw $ra, 28($sp)
    jr $ra
    addiu $sp, $sp, 32

# sprite_id, x, y, scale (0x1000 = 1.0) using the resident c_main_01.spr sheet.
.global p3p_ui_draw_key_icon
p3p_ui_draw_key_icon:
    addiu $sp, $sp, -48
    sw $ra, 44($sp)
    sw $a0, 24($sp)
    sw $a1, 28($sp)
    sw $a2, 32($sp)
    sw $a3, 36($sp)
    lui $a0, %hi(c_main_01_name)
    jal game_find_sprite
    addiu $a0, $a0, %lo(c_main_01_name)
    beqz $v0, .Lkey_icon_done
    nop
    lw $t4, 28($sp)
    lw $t5, 32($sp)
    mtc1 $t4, $f12
    mtc1 $t5, $f13
    cvt.s.w $f12, $f12
    cvt.s.w $f13, $f13
    mtc1 $zero, $f14
    mtc1 $zero, $f15
    move $a0, $v0
    lw $a1, 24($sp)
    li $a2, 255
    li $a3, 255
    li $t0, 255
    li $t1, 255
    lw $t2, 36($sp)
    move $t3, $t2
    sw $zero, 0($sp)
    jal game_draw_sprite
    sw $zero, 4($sp)
.Lkey_icon_done:
    lw $ra, 44($sp)
    jr $ra
    addiu $sp, $sp, 48

c_main_01_name:
    .asciz "c_main_01.spr"

.global p3p_ui_label_decide
p3p_ui_label_decide:
    # 결정
    .byte 0x83, 0xc4, 0x8f, 0xc5, 0
.global p3p_ui_label_cancel
p3p_ui_label_cancel:
    # 취소
    .byte 0x91, 0xc8, 0x8c, 0x9d, 0

#include "palette.inc"
