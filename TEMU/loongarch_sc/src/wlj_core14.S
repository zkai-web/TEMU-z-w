#include "trap.h"
    .text
    .global _start
_start:
    lu12i.w $s8, -0x7fff0       # result table at 0x80010000
    addi.w  $t0, $zero, 123
    st.w    $t0, $s8, 0
    addi.w  $t1, $t0, -23
    st.w    $t1, $s8, 4
    addi.w  $t2, $zero, -2048
    st.w    $t2, $s8, 8
    addi.w  $t3, $zero, 2047
    st.w    $t3, $s8, 12
    lu12i.w $t4, 0x7ffff
    ori     $t4, $t4, 0xfff
    addi.w  $t4, $t4, 1
    st.w    $t4, $s8, 16
    addi.w  $t5, $zero, -1
    addi.w  $t5, $t5, 1
    st.w    $t5, $s8, 20
    lu12i.w $t6, -0x80000
    addi.w  $t6, $t6, -1
    st.w    $t6, $s8, 24
    addi.w  $t0, $t0, -124      # rd == rj
    st.w    $t0, $s8, 28
    addi.w  $zero, $t3, 2047
    st.w    $zero, $s8, 32
    addi.w  $t7, $zero, 1
    st.w    $t7, $s8, 36

core_pc_zero:
    pcaddu12i $t0, 0
    st.w    $t0, $s8, 40
core_pc_positive:
    pcaddu12i $t0, 1
    st.w    $t0, $s8, 44
core_pc_negative:
    pcaddu12i $t0, -1
    st.w    $t0, $s8, 48
core_pc_max:
    pcaddu12i $t0, 0x7ffff
    st.w    $t0, $s8, 52
core_pc_min:
    pcaddu12i $t0, -0x80000
    st.w    $t0, $s8, 56
    pcaddu12i $zero, 1
    st.w    $zero, $s8, 60

    addi.w  $a0, $zero, 7
    addi.w  $a1, $zero, 7
    addi.w  $a2, $zero, 8
core_beq_probe:
    beq     $a0, $a1, core_beq_target
    ori     $s0, $s0, 1        # taken beq must skip this failure bit
core_beq_target:
core_bne_probe:
    bne     $a0, $a2, core_bne_target
    ori     $s0, $s0, 2        # taken bne must skip this failure bit
core_bne_target:
    beq     $a0, $a2, core_beq_not_taken
    ori     $s1, $s1, 1
core_beq_not_taken:
    bne     $a0, $a1, core_bne_not_taken
    ori     $s1, $s1, 2
core_bne_not_taken:
    beq     $a0, $a0, core_same_register
    ori     $s0, $s0, 4
core_same_register:
    bne     $a0, $a0, core_same_not_taken
    ori     $s1, $s1, 4
core_same_not_taken:
    addi.w  $t0, $zero, 3
    addi.w  $t1, $zero, 0
core_bne_loop:
    addi.w  $t1, $t1, 1
    addi.w  $t0, $t0, -1
    bne     $t0, $zero, core_bne_loop
    addi.w  $a2, $zero, 1
    addi.w  $a3, $zero, 0
core_beq_loop:
    addi.w  $a3, $a3, 1
    beq     $a3, $a2, core_beq_loop
    st.w    $s0, $s8, 64
    st.w    $s1, $s8, 68
    st.w    $t1, $s8, 72
    st.w    $a3, $s8, 76
core_trap:
    HIT_GOOD_TRAP

    .data
    .space 80
