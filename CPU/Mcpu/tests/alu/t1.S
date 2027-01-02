    .text
    .global _start
_start:
    # Both inputs require the latest write to a0, then two different bypasses.
    ori     $a0, $zero, 1
    ori     $a0, $zero, 2
    add.w   $a1, $a0, $a0
    xor     $a2, $a1, $a0
    or      $a3, $a0, $a1

    # Signed and zero-extended I12 limits, wraparound and zero-valued writes.
    addi.w  $t0, $zero, -2048
    addi.w  $t1, $t0, 2047
    andi    $t2, $t1, 0xfff
    ori     $t3, $zero, 0x800
    add.w   $t4, $t0, $t3
    xor     $t5, $t1, $t1
    addi.w  $t6, $t1, 1
    or      $t7, $t1, $zero

    # Writes to r0 must never be forwarded. The immediate 4 aliases rk = a0.
    addi.w  $zero, $t7, -5
    add.w   $a4, $zero, $zero
    addi.w  $a0, $zero, 99
    ori     $a5, $zero, 4
    andi    $a6, $a0, 0x800

    # The third consumer reads s0 in the same cycle as WB, once on each port.
    addi.w  $s0, $zero, 123
    ori     $s1, $zero, 0x555
    ori     $s2, $zero, 0xaaa
    add.w   $s3, $s0, $s0
    or      $s4, $s1, $s2
    xor     $s5, $s4, $s1
    add.w   $s6, $s5, $s4

    # Cross the signed limit and consume the wrapped result immediately.
    lu12i.w $s7, 0x7ffff
    ori     $s7, $s7, 0xfff
    addi.w  $s7, $s7, 1
    add.w   $s8, $s7, $s7
    addi.w  $s8, $s8, -1
    .word   0x80000000

    .data
    .word   0
