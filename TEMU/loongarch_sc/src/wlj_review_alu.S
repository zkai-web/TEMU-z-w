#include "trap.h"
    .text
    .global _start
_start:
    lu12i.w $t0, -1
    ori     $t0, $t0, 0xfff
    ori     $t1, $zero, 1
    add.w   $t2, $t0, $t1     # 32-bit wraparound: 0
    xor     $t3, $t0, $t1     # 0xfffffffe
    andi    $t4, $t0, 0x800   # zero-extended immediate: 0x800
    add.w   $zero, $t1, $t1
    xor     $zero, $t0, $t1
    andi    $zero, $t0, 0xfff
    or      $s0, $zero, $t1   # writes to $zero above must be discarded
    xor     $s8, $t0, $t1     # register 31 is valid
    HIT_GOOD_TRAP
