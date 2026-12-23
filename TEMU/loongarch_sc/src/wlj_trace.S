#include "trap.h"
# Golden Trace: all 17 LA32 instructions, including writes that leave a value unchanged.
    .text
    .global _start
_start:
    addi.w     $a0, $zero, 1
    addi.w     $a0, $zero, 1       # Same value, another write
    addi.w     $zero, $a0, 3       # Discarded
    lu12i.w    $s8, -0x7fff0       # 0x80010000
    pcaddu12i  $a1, 1              # 0x80000010 + 0x1000
    ori        $a2, $zero, 0x180
    st.w       $a2, $s8, 0
    ld.w       $a3, $s8, 0
    st.b       $a3, $s8, 4
    ld.b       $a4, $s8, 4         # 0xffffff80
    ld.w       $zero, $s8, 0
    andi       $a5, $a4, 0xff
    or         $a6, $a5, $a0
    xor        $a7, $a6, $a6       # A write of zero to r11
    add.w      $t0, $a0, $a0
    slti       $t1, $a4, -1
    srl.w      $t2, $a4, $t1
    beq        $a0, $t1, taken
    addi.w     $a0, $zero, 99      # Skipped
taken:
    bgeu       $zero, $a4, done    # Unsigned comparison, not taken
loop:
    addi.w     $t0, $t0, -1
    bne        $t0, $zero, loop
done:
    HIT_GOOD_TRAP

    .data
    .space 8
