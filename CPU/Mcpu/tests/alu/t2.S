    .text
    .global _start
_start:
    # I20 uses the current instruction PC and never reads an aliased rj.
    ori        $a0, $zero, 0xfff
    pcaddu12i  $a1, 4
    lu12i.w    $a2, 4
    pcaddu12i  $a3, -1
    pcaddu12i  $a4, -0x80000
    pcaddu12i  $a5, 0x7ffff
    lu12i.w    $a6, -0x80000
    slti       $a7, $a6, -2048

    # Signed extremes, equality, self-dependency and the r0 destination.
    lu12i.w    $t0, 0x7ffff
    ori        $t0, $t0, 0xfff
    slti       $t1, $t0, -1
    addi.w     $t2, $zero, -2048
    slti       $t3, $t2, -2048
    slti       $t4, $t2, -2047
    slti       $t2, $t2, 0
    slti       $zero, $zero, 1
    slti       $t5, $zero, 0
    slti       $t6, $zero, 2047

    # Shift data has its sign bit set. The shift count is a register operand.
    ori        $s0, $a6, 3
    srl.w      $s1, $s0, $zero
    addi.w     $t7, $zero, 31
    srl.w      $s2, $s0, $t7
    addi.w     $t7, $t7, 1
    srl.w      $s3, $s0, $t7
    addi.w     $t7, $t7, 1
    srl.w      $s4, $s0, $t7
    addi.w     $t7, $zero, -1
    srl.w      $s5, $s0, $t7
    srl.w      $s6, $s4, $s5
    pcaddu12i  $s7, 0
    add.w      $s8, $s7, $s6
    .word      0x80000000

    .data
    .word      0
