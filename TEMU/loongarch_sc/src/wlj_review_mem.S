#include "trap.h"
    .text
    .global _start
_start:
    lu12i.w $a0, -0x7fff0       # data at 0x80010000
    ori     $s8, $a0, 0x200     # result table, kept apart from source data
    ld.w    $t0, $a0, 0
    st.w    $t0, $s8, 0
    ori     $a1, $a0, 0x800
    ld.w    $t1, $a1, -2048
    st.w    $t1, $s8, 4
    or      $t2, $a0, $zero
    ld.w    $t2, $t2, 4         # destination is also the base register
    st.w    $t2, $s8, 8
    lu12i.w $t3, -0x76544
    ori     $t3, $t3, 0xdef     # 0x89abcdef
    st.w    $t3, $a1, -2048
    ld.w    $t4, $a0, 0
    st.w    $t4, $s8, 12
    lu12i.w $a2, 0x10          # physical alias 0x00010000
    ld.w    $t5, $a2, 0
    st.w    $t5, $s8, 16
    st.w    $zero, $a0, 4
    ld.w    $t6, $a0, 4
    st.w    $t6, $s8, 20
    ld.w    $zero, $a0, 0
    or      $t7, $zero, $zero
    st.w    $t7, $s8, 24
    ld.w    $t8, $zero, 0
    st.w    $t8, $s8, 28
    lu12i.w $a3, -1
    ori     $a3, $a3, 0xffc    # 0xfffffffc + 4 wraps to physical zero
    ld.w    $t8, $a3, 4
    st.w    $t8, $s8, 32

    st.w    $t0, $a0, 16
    ori     $t1, $zero, 0x80
    st.b    $t1, $a0, 16
    ld.b    $t2, $a0, 16
    st.w    $t2, $s8, 36
    ori     $t1, $zero, 0xff
    st.b    $t1, $a0, 17
    ld.b    $t2, $a0, 17
    st.w    $t2, $s8, 40
    ori     $t1, $zero, 0x7f
    st.b    $t1, $a0, 18
    ld.b    $t2, $a0, 18
    st.w    $t2, $s8, 44
    lu12i.w $t1, 0x12345
    ori     $t1, $t1, 0x6ab
    st.b    $t1, $a0, 17       # only low 8 bits; preserve other three bytes
    ld.w    $t2, $a0, 16
    st.w    $t2, $s8, 48
    st.b    $t1, $a1, -2048
    ld.b    $t2, $a1, -2048
    st.w    $t2, $s8, 52
    st.b    $t1, $a0, 2047
    ld.b    $t2, $a0, 2047
    st.w    $t2, $s8, 56
    ld.w    $t2, $a0, 2044
    st.w    $t2, $s8, 60
    ld.b    $t2, $a1, -1
    st.w    $t2, $s8, 64
    st.b    $zero, $a1, -1
    ld.w    $t2, $a0, 2044
    st.w    $t2, $s8, 68

    st.w    $t0, $a0, 4
    st.w    $t3, $a0, 8
    st.b    $t1, $a0, 7        # last byte of an 8-byte DRAM burst
    ld.w    $t2, $a0, 4
    st.w    $t2, $s8, 72
    ld.w    $t2, $a0, 8
    st.w    $t2, $s8, 76
    st.w    $t0, $a0, 1020
    st.w    $t3, $a0, 1024
    st.b    $t1, $a0, 1023     # last byte of a 1024-byte DRAM row
    ld.w    $t2, $a0, 1020
    st.w    $t2, $s8, 80
    ld.w    $t2, $a0, 1024
    st.w    $t2, $s8, 84

    lu12i.w $a4, -0x60000     # 0xa0000000: one past mapped physical memory
    st.w    $t0, $a4, -4
    ld.w    $t2, $a4, -4
    st.w    $t2, $s8, 88
    st.b    $t1, $a4, -1
    ld.b    $t2, $a4, -1
    st.w    $t2, $s8, 92
    ld.w    $t2, $a4, -4
    st.w    $t2, $s8, 96
    lu12i.w $a5, -0x60001
    ori     $a5, $a5, 0x800
    ld.b    $t2, $a5, 2047     # maximum si12 reaches final physical byte
    st.w    $t2, $s8, 100
    st.w    $a0, $a0, 24      # store source and base are the same register
    ld.w    $t2, $a0, 24
    st.w    $t2, $s8, 104
    st.b    $a0, $a0, 28
    ld.b    $t2, $a0, 28
    st.w    $t2, $s8, 108
    HIT_GOOD_TRAP

    .data
    .word 0x11223344, 0x55667788
    .org 0x200
    .space 112
