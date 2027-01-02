#include "trap.h"
    .text
    .global _start
_start:
    ori     $a0, $a0, 0xa5a       # r4 must start at zero
    ori     $zero, $zero, 0xfff   # no architectural write
    andi    $a1, $zero, 0xfff
    ori     $t0, $zero, 0x800
    andi    $t1, $a0, 0xff        # read after WB, before R2 forwarding
    ori     $s8, $zero, 0xfff
    ori     $a0, $zero, 0xa5a     # a repeated value still commits
    andi    $t2, $t0, 0x800
    HIT_GOOD_TRAP
