# 实验四 ALU · T1 与 T2 复测

吴林锦开发，朱凯审核。集成分支为 `lab4-zk`。以下命令从仓库根目录运行。

## 在 Vivado 2018.3 下验证

在能调用 `xvlog`、`xelab`、`xsim` 和 `vivado` 的 PowerShell 环境中执行。脚本会在指定目录下另建工作区。T1、T2 的测试台直接向 `Loongarch32_Lite` 的组合取指端口提供 COE 字节，不需要替换工程中的 R1 ROM。

```powershell
.\CPU\Mcpu\tests\alu\run_alu.ps1 -Work D:\Temp
```

| 项目 | 通过条件 |
| --- | --- |
| 实验一 ALU 原测试台 | `ALL TESTS PASSED  (118/118)`，包括结果、ZF、OF |
| [T1](t1.S) | 30 条指令，29 笔写回。检查加法回绕、立即数扩展、前推优先级和写 r0。 |
| [T2](t2.S) | 31 条指令，30 笔写回。检查当前 PC、高 20 位、有符号比较、逻辑右移 0/31/32/33 位。 |

工作目录包含 `lab1.log`、`t1.log`、`t2.log` 和两份 `.trace`、`.vcd`。每拍检查取指地址、r0 和写使能，每笔写回比较 PC、寄存器号、数据。每个程序都尝试写一次 r0。末尾 `.word 0x80000000` 仅用于结束 TEMU，硬件测试台额外注入与 I20 指令只差操作码第 25 位的两个未支持编码，确认没有误写。上述程序不依赖数据 RAM，随附的数据 COE 仅作镜像记录。

还需按 [R1 说明](../README.md) 运行原工程的 `run_r1.tcl`，验证 XPR 源文件、真实时钟 IP、ROM 与启动中途复位。应出现以 `R1 PASS:` 开头的结果，两次完整启动各 7 笔，中途复位无遗留写回。

## 用实验三 TEMU 独立复核

在 Linux / WSL 中设置 LA32 交叉工具链前缀 `CROSS_COMPILE`（含末尾连字符），或把工具链加入 PATH。执行以下命令。

```bash
bash CPU/Mcpu/tests/alu/check_temu.sh
```

脚本将工具与汇编复制到独立临时目录。汇编放在实验四目录，实验三代码和原有镜像不变。通过时 T1 在 `0x80000078`、T2 在 `0x8000007c` 命中 GOOD TRAP。两份指令 COE、两份数据 COE 和两份写回记录均应逐行一致。反汇编保存在脚本输出目录的 `loongarch_sc/build/` 中。

## 审核重点

- `id_stage.sv` 按指令格式解码。`andi/ori` 零扩展，`addi.w/slti` 符号扩展。`lu12i.w` 的第一操作数为零，`pcaddu12i` 取该指令自己的 PC。仅真实寄存器操作数参与前推。
- `exe_stage.sv` 把 8 位内部操作映射到实验一 ALU 的 4 位控制码。`add.w/addi.w/pcaddu12i` 用 ADDU 保留低 32 位，`slti` 用有符号 SLT，`srl.w` 使用移位量低 5 位。ZF、OF 不影响 LA32 寄存器写回。
- `Loongarch32_Lite.sv` 在 ID/EX 寄存器之前对两个读端口分别选择 EX、MEM、WB 或寄存器堆，以最新结果优先。后续加入 Load 时须按数据实际就绪时刻处理暂停，不能把 EX 的地址当作加载结果前推。

在 `t1.vcd` 观察 `id_pc_i`、`ra1/ra2`、`id_src1_o/id_src2_o` 和三个阶段的写地址与写回值。

| ID 级 PC | 预期现象 |
| --- | --- |
| `80000008` | EX 和 MEM 都写 r4。两个源都选 EX 的 2，r5 最终得到 4。 |
| `8000000c` | 两个源分别选 EX 的 4 和 MEM 的 2，异或得到 6。 |
| `80000054` | WB 写 r23，ID 同拍在两个读口都取到 123，结果为 246。 |

本次仅覆盖 10 条运算类指令。访存、分支、SoC 与 UART 另行验证。
