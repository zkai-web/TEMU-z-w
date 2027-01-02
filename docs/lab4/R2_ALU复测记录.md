# 实验四 R2（ALU 与双源前推）复测记录

**被测提交**：`c6ddfc55dc`（`origin/dev-wlj`，parent `ba95a78`，吴林锦开发）
**复测人**：朱凯　　**日期**：2027-01-02　　**结论**：**通过，代码零改动，快进合入 `lab4-zk`**

## 1. 被测范围

吴林锦在 `dev-wlj` 提交 `c6ddfc5` 引入：

- `alu.sv`、`fulladder.sv`、`rca.sv`：实验一 32 位 ALU（16 种运算，单一 RCA，ZF/OF）；
- `exe_stage.sv`：10 条运算/立即数指令到实验一 ALU 4 位控制码的映射；
- `id_stage.sv`：10 条指令译码、立即数符号/零扩展、`ra1/ra2` 只对真实寄存器操作数读；
- `Loongarch32_Lite.sv`：ID/EX 前对两个源操作数做 EX > MEM > WB 优先级前推；
- 测试：`CPU/Mcpu/tests/alu/`（`run_alu.ps1`、`tb_alu.sv`、`ALU_32bits_tb.sv`、`t1.S/t2.S`、`t1/t2_inst.coe`、`t1/t2.expected`、`check_temu.sh`）。

覆盖指令：`add.w`、`addi.w`、`lu12i.w`、`pcaddu12i`、`or`、`ori`、`andi`、`xor`、`slti`、`srl.w`。

## 2. 环境与执行

- 本机 Vivado 2018.3（`C:\D\yingyong\Vivado\2018.3\bin`，含 `xvlog/xelab/xsim`），在全新的英文短路径临时副本上执行（避免中文路径）。
- 实验一向量 + T1/T2：`run_alu.ps1 -Work <临时目录>`。本机 PowerShell 限制脚本执行，实际以 `powershell -NoProfile -ExecutionPolicy Bypass -File run_alu.ps1 -Work ...` 运行。
- R1 回归：`vivado.bat -mode batch -source CPU/Mcpu/tests/run_r1.tcl`。
- Windows 宿主缺 LA32 交叉工具链与 readline，改在 Vagrant 虚拟机 `temu-dev`（Ubuntu 22.04，工具链在 `/opt/la32/bin`）中补跑 `check_temu.sh`：
  - 从 git 对象导出一份纯 LF 的临时副本挂进虚拟机（宿主工作树因 `core.autocrlf=true` 为 CRLF，会令 `set -euo pipefail` 报 `invalid option name`，属工作树换行转换问题，仓库内 blob 本身为 LF）；
  - 执行 `bash .../CPU/Mcpu/tests/alu/check_temu.sh`，在隔离临时目录重新编译 TEMU 与 `loongarch_sc`，分别重新汇编/链接 T1、T2 并跑模拟器。
  - 另用独立 Python 解释器从 COE 重算 T1/T2 写回做旁证（见第 4 节）。

## 3. 实测结果

| 测试 | 通过条件 | 实测输出 | 结果 |
|---|---|---|---|
| 实验一 ALU 原测试台 | `ALL TESTS PASSED (118/118)` | `RESULT: ALL TESTS PASSED  (118/118)` | PASS |
| T1（30 条指令 / 29 笔写回） | 每拍取指地址、r0、写使能检查 + 写回逐笔匹配 | `ALU PASS: 30 instructions, 29 TEMU writes`，`t1.trace` 29 行与 `t1.expected` 内容一致 | PASS |
| T2（31 条指令 / 30 笔写回） | 同上 | `ALU PASS: 31 instructions, 30 TEMU writes`，`t2.trace` 30 行与 `t2.expected` 内容一致 | PASS |
| R1 回归（`run_r1.tcl`） | 两次完整启动各 7 笔写回 + 中断启动无残留 + DONE | `R1 PASS: two TEMU traces match, interrupted boot flushed` | PASS |
| `check_temu.sh`（虚拟机 `temu-dev`） | T1/T2 各自重编译、模拟器 `HIT GOOD TRAP`、写回与 expected 一致、两份 COE 与仓库一致 | `PASS t1: 29 writebacks and both COEs`，`HIT GOOD TRAP at $pc = 0x80000078`；`PASS t2: 30 writebacks and both COEs`，`HIT GOOD TRAP at $pc = 0x8000007c`；退出码 0 | PASS |

说明：`t1/t2.expected` 为 CRLF 行尾，xsim 生成的 `.trace` 为 LF，直接用 `diff` 会显示行行不同，但逐行数值完全一致。

## 4. 独立核验（不经 RTL / 不经 TEMU）

- 通读 `t1.S`、`t2.S`、`t1/t2.expected`、`t1/t2_inst.coe`，按 LA32 指令语义手算关键点：T1 的 `0x80000000 - 0x800 = 0`、`0xaaaa | 0x555 = 0xfff`、`0xaaa + 0xfff = 0x1aa9`、`0x80000000 + 0x80000000 = 0`；T2 的 `pcaddu12i` 当前 PC 基准（含负立即数 `-0x80000`、`-1`）、`slti` 有符号边界（`0x80000000 < -2048`、`-2048 < -2047`、`0x7fffffff < -1` 为假）、`srl.w` 移位量 0/31/32→0/33→1 与高 5 位截取，均与 expected 一致。
- 另写独立 Python 解释器直接读 `t1_inst.coe`、`t2_inst.coe`（按小端字节序还原指令字），模拟 10 条指令并写出写回序列：T1 31 字 / 29 笔、T2 32 字 / 30 笔，输出与两份 `expected` 逐行一致（`PASS T1` / `PASS T2`）。说明 COE 镜像与 expected 镜像之间也自洽，并非只是 RTL 与 expected 相互匹配。

## 5. 代码审阅要点（未发现需修改的缺陷）

- `id_stage.sv` 按完整操作码译码（含 I20 的 bit 25），`lu12i.w/pcaddu12i` 的邻位未支持编码不会误判为可写指令；`andi/ori` 零扩展、`addi.w/slti` 符号扩展正确；`lu12i.w` 第一操作数取 0、`pcaddu12i` 取本指令 PC。
- `ra1/ra2` 只对真实寄存器操作数置有效，立即数类指令不会被 `rj/rk` 字段别名误前推；写入 `r0` 被 `id_wreg_o` 和 regfile 双重屏蔽。
- 前推优先级 EX > MEM > WB > 寄存器堆：EX 最新，MEM/WB 按流水年龄递减，同拍读写（WB 写、ID 读）由 WB 旁路覆盖，T1 已覆盖双源分别命中 EX/MEM 及双源命中 WB 的情形。
- `exe_stage.sv`：`add.w/addi.w/pcaddu12i` 用 ADDU（低 32 位回绕），`slti` 用有符号 SLT，`srl.w` 取 `B[4:0]`，未映射操作/`NOP` 不写回。
- `alu.sv`：加减共用单一 RCA，溢出逻辑与实验一一致；`SLT/SLTU` 结果正确；乘移位等本次指令集未用到但测试台 118 条向量通过。

## 6. 结论与遗留

- 结论：R2 的 10 条运算/立即数指令、实验一 ALU 接入与双源前推**全部通过**，**无需修改任何代码**；`lab4-zk` 快进合并 `c6ddfc5`，其上仅追加本记录与 devlog。
- 遗留/提醒（后续轮次处理，不构成本轮缺陷）：
  1. 前推对 MEM 阶段直接取 `mem_dreg_o`，当前 `mem_stage` 只是透传算术结果；R3 加 `ld.w/ld.b` 后必须处理 load-use 暂停，且不能把一条 load 在 EX 阶段算出的地址当作加载数据前推；
  2. 前推路径为组合逻辑（EX 结果 → ID 源操作数 → ID/EX 寄存器），功能仿真通过；R6 综合时要关注该路径时序（50MHz），必要时改到 EX 级做前推或加约束；
  3. `top.v` 仍为 debug-only 端口，R5/R6 上板前要恢复 UART 端口并处理 `debug_wb_*`；
  4. `check_temu.sh` 已在虚拟机 `temu-dev` 补跑通过（见第 3 节）；注意宿主机工作树因 `core.autocrlf=true` 带 CRLF，若直接从共享目录执行脚本会因 CRLF 失败，需用 LF 副本或在仓库加 `.gitattributes` 固定 `*.sh text eol=lf`。
