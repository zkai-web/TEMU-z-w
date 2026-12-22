#include "trap.h"
# 第25组随机指令回归：slti（算术）、srl.w（移位）、bgeu（分支）
# 结果统一写入 0x80010000 起的 31 个结果字，期望值见 tests/random3_cli.py
    .text
    .global _start
_start:
    lu12i.w $s8, -0x7fff0        # $s8 = 0x80010000

# ---------------- slti：有符号 12 位立即数比较 ----------------
    addi.w  $t0, $zero, -5
    slti    $t1, $t0, -4         # [0] -5 < -4  -> 1
    st.w    $t1, $s8, 0
    slti    $t1, $t0, -5         # [1] -5 < -5  -> 0
    st.w    $t1, $s8, 4
    slti    $t1, $t0, -6         # [2] -5 < -6  -> 0
    st.w    $t1, $s8, 8

    lu12i.w $t0, 0x7ffff
    ori     $t0, $t0, 0xfff      # $t0 = 0x7fffffff (INT_MAX)
    slti    $t1, $t0, -1         # [3] signed false, unsigned would be false too
    st.w    $t1, $s8, 12
    lu12i.w $t0, -0x80000        # $t0 = 0x80000000 (INT_MIN)
    slti    $t1, $t0, -1         # [4] INT_MIN < -1 -> 1
    st.w    $t1, $s8, 16
    slti    $t1, $t0, 2047       # [5] INT_MIN < 2047 -> 1
    st.w    $t1, $s8, 20

    addi.w  $t0, $zero, -2048    # 最小 si12
    slti    $t1, $t0, -2048      # [6] -2048 < -2048 -> 0
    st.w    $t1, $s8, 24
    addi.w  $t2, $zero, -2048
    addi.w  $t0, $t2, -1         # $t0 = -2049
    slti    $t1, $t0, -2048      # [7] -2049 < -2048 -> 1
    st.w    $t1, $s8, 28

    addi.w  $t0, $zero, -1
    slti    $t0, $t0, 0          # [8] rd == rj, -1 < 0 -> 1
    st.w    $t0, $s8, 32
    addi.w  $t0, $zero, 1
    slti    $t0, $t0, 0          # [9] rd == rj, 1 < 0 -> 0 (覆盖旧值)
    st.w    $t0, $s8, 36

    addi.w  $t0, $zero, -5
    slti    $zero, $t0, -10      # [10] 写 r0 必须丢弃，$zero 仍为 0
    st.w    $zero, $s8, 40
    slti    $t2, $zero, -1       # [11] rj == r0, 0 < -1 -> 0
    st.w    $t2, $s8, 44
    slti    $t2, $zero, 1        # [12] rj == r0, 0 < 1 -> 1
    st.w    $t2, $s8, 48

# ---------------- srl.w：逻辑右移，移位量取 rk 低 5 位 ----------------
    lu12i.w $t0, -0x80000        # 0x80000000
    addi.w  $t1, $zero, 1
    srl.w   $t2, $t0, $t1        # [13] 0x80000000 >> 1 = 0x40000000
    st.w    $t2, $s8, 52
    addi.w  $t1, $zero, 31
    srl.w   $t2, $t0, $t1        # [14] >> 31 = 1
    st.w    $t2, $s8, 56

    addi.w  $t0, $zero, -1       # 0xffffffff
    addi.w  $t1, $zero, 4
    srl.w   $t2, $t0, $t1        # [15] 算术右移会给 0xffffffff，逻辑右移应为 0x0fffffff
    st.w    $t2, $s8, 60

    lu12i.w $t0, 0x12345
    ori     $t0, $t0, 0x678      # 0x12345678
    addi.w  $t1, $zero, 0
    srl.w   $t2, $t0, $t1        # [16] 移 0 位不变
    st.w    $t2, $s8, 64

    lu12i.w $t0, -0x80000        # 0x80000000
    addi.w  $t1, $zero, 32
    srl.w   $t2, $t0, $t1        # [17] 移位量 32 & 31 = 0 -> 0x80000000
    st.w    $t2, $s8, 68
    addi.w  $t1, $zero, 33
    srl.w   $t2, $t0, $t1        # [18] 移位量 33 & 31 = 1 -> 0x40000000
    st.w    $t2, $s8, 72

    addi.w  $t1, $zero, 4
    srl.w   $t0, $t0, $t1        # [19] rd == rj -> 0x08000000
    st.w    $t0, $s8, 76

    lu12i.w $t0, -0x80000
    addi.w  $t1, $zero, 4
    srl.w   $t1, $t0, $t1        # [20] rd == rk -> 0x08000000
    st.w    $t1, $s8, 80

    addi.w  $t0, $zero, -1
    addi.w  $t1, $zero, 4
    srl.w   $zero, $t0, $t1      # [21] 写 r0 丢弃
    st.w    $zero, $s8, 84
    srl.w   $t2, $zero, $t1      # [22] rj == r0 -> 0
    st.w    $t2, $s8, 88

    addi.w  $t0, $zero, -1
    addi.w  $t1, $zero, -28      # 0xffffffe4，低 5 位为 4
    srl.w   $t2, $t0, $t1        # [23] 只看低 5 位 -> 0x0fffffff
    st.w    $t2, $s8, 92

# ---------------- bgeu：无符号 >= 分支 ----------------
    addi.w  $a0, $zero, 7
    addi.w  $a1, $zero, 7
    addi.w  $a2, $zero, 8
    addi.w  $a3, $zero, 6

    addi.w  $t5, $zero, 0x55
    bgeu    $a0, $a1, rand3_eq_taken      # 相等 -> 跳
    addi.w  $t5, $zero, 0xaa
rand3_eq_taken:
    st.w    $t5, $s8, 96                  # [24] 0x55

    addi.w  $t5, $zero, 0x55
    bgeu    $a2, $a1, rand3_gt_taken      # 8 >= 7 -> 跳
    addi.w  $t5, $zero, 0xaa
rand3_gt_taken:
    st.w    $t5, $s8, 100                 # [25] 0x55

    addi.w  $t5, $zero, 0x55
    bgeu    $a3, $a1, rand3_lt_taken      # 6 >= 7 不成立 -> 不跳
    addi.w  $t5, $zero, 0xaa
rand3_lt_taken:
    st.w    $t5, $s8, 104                 # [26] 0xaa

    addi.w  $t0, $zero, -1                # 0xffffffff
    addi.w  $t1, $zero, 1
    addi.w  $t5, $zero, 0x55
    bgeu    $t0, $t1, rand3_unsign_big    # 无符号 0xffffffff >= 1 -> 跳
    addi.w  $t5, $zero, 0xaa
rand3_unsign_big:
    st.w    $t5, $s8, 108                 # [27] 0x55（按有符号比较会得到 0xaa）

    addi.w  $t5, $zero, 0x55
    bgeu    $zero, $t0, rand3_unsign_small  # 0 >= 0xffffffff 不成立 -> 不跳
    addi.w  $t5, $zero, 0xaa
rand3_unsign_small:
    st.w    $t5, $s8, 112                 # [28] 0xaa（按有符号比较会得到 0x55）

    addi.w  $t5, $zero, 0x55
    bgeu    $zero, $zero, rand3_zero      # rj == rd == r0 -> 跳
    addi.w  $t5, $zero, 0xaa
rand3_zero:
    st.w    $t5, $s8, 116                 # [29] 0x55

    addi.w  $t1, $zero, 0
    addi.w  $t2, $zero, 5
rand3_loop:
    addi.w  $t1, $t1, 1
    bgeu    $t2, $t1, rand3_loop          # 后向 bgeu：5 >= t1 时继续，最终 t1 = 6
    st.w    $t1, $s8, 120                 # [30] 6

rand3_trap:
    HIT_GOOD_TRAP

    .data
    .space 128
