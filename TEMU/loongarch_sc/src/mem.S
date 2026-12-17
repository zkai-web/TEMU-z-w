#include "trap.h"
    .org 0x0
    .text
    .global _start
_start:
    lu12i.w     $a0,-0x7fc00        # a0 = 0x80400000
    ori         $a1, $a0, 0x100     # a1 = 0x80400100
    lu12i.w     $t0, 0x12345
    ori         $t0, $t0, 0x678     # t0 = 0x12345678
    st.w        $t0, $a1, 0         # [0x80400100] = 0x12345678
    ld.w        $t1, $a1, 0         # t1 = 0x12345678
    ori         $t2, $zero, 0x0AB
    st.b        $t2, $a1, 1         # [0x80400101] = 0xAB -> word 0x1234AB78
    ld.b        $t3, $a1, 1         # t3 = 0xFFFFFFAB (sign extended)
    ld.b        $t4, $a1, 0         # t4 = 0x00000078
    ld.w        $t5, $a1, 0         # t5 = 0x1234AB78
    HIT_GOOD_TRAP
