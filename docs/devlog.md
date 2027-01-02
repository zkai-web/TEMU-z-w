# 开发日志（实验三 · TEMU / LoongArch32）

> 旧四人分工和固定日期已由两人协作约定覆盖。历史记录仍按原日期保留。

## 2026-12-23 · 吴林锦开发 Golden Trace

- 从 `main@0cdc48b` 更新 `dev-wlj`。先提交[开发规划](开发规划_2026-12-23_GoldenTrace.md)，再开发自编汇编、写回记录和验收脚本。#7 保持独立。
- 12 条写通用寄存器的指令统一调用 `write_gpr`。每次有效写回都记录执行前的虚拟 PC、寄存器号与写回值，保留重复写入。排除写 r0、分支、Store 和 trap。启动时新建或清空 `golden_trace.txt`，暂停时保留并刷新，输出失败返回非零。
- [复现命令和格式](../TEMU/README.md)见第 3 节。自编 `wlj_trace.S` 覆盖全部 17 条指令，结束 PC 为 `0x80000058`。在干净副本运行 `python3 tests/golden_trace_cli.py`，连续、单步、监视点续跑的 15 行记录均与手算文件逐字节一致。另验证提前退出、重启、打开与写入失败、暂停期间可读、关闭 DEBUG 和 LOG_FILE 后仍输出相同结果。
- 回归通过。表达式 31 项、监视点接口 243 个断言、调试 CLI 5 组、监视点 CLI 8 组、core14 6 组、随机三条 31 个结果和分支端点、访存 mem.S 与 28 个结果及 10 个异常用例、转换工具 8 正常及 12 错误用例。临时组合 #7 的版本也通过 Trace 与随机三条专项。
- 本轮对照实验四 testbench 核对字段，未联跑硬件仿真。朱凯审核时可检查同值写入、r0 和循环的两条同 PC 记录。

## 一、老师要求的"日志"到底是什么

PPT 第 19 页《注意事项》原文：

> - 框架代码运行环境与 NEMU 尽量一致。
> - 使用 git 进行版本控制，以组为单位进行远程仓库同步。
> - **阶段性更新远程仓库（更新频率 ≤ 3 天），并为工程打标签（git tag），标签注明代码的主要更改，作为评分参考。**
> - 本门课程所有工程均使用同一个远程仓库管理！！！
> - **实验三无需提交实验报告，只需要提交工程代码。**

**解读：老师要的"日志"不是一份 Word 周报，而是"可审查的 git 提交历史 + tag 链"。**
因为不交报告，老师只能看仓库 —— 他能看到的"日志"就是这三样：

| 老师看什么 | 你该怎么写 |
|---|---|
| commit 历史 | 一次提交做一件事，message 写"做了什么 + 怎么验证的" |
| 推送频率 | 每 2 天推一次（硬性 ≤ 3 天），不要最后一天一次性推完 |
| git tag | 每个阶段结束打一个 tag，**tag 的 message 就是阶段总结**，这是评分直接依据 |

本文件是辅助证据，真正决定分数的是 commit + tag。所以这里不必写长，写**决策、踩坑、验证证据**就够。

---

## 二、三条硬规则

**规则 1：一次提交 = 一条指令或一个命令**

```bash
git add TEMU/temu/src/cpu/3r-type.c
git commit -m "feat(cpu): 实现 or 语义与 3R 型译码

- 在 _group1_3R 表中对应槽位挂载 or
- rd = rj | rk
- 验证: si 单步 test/or.S，r4 = 0x0000000f 符合预期"
```

类型前缀：`feat` / `fix` / `refactor` / `test` / `docs` / `chore`。

**规则 2：每个 tag 必须能被"验证"，不能只是"写了点代码"**

```bash
git tag -a v0.3-core14 -m "必做14条指令全部通过，含 ld/st 的符号扩展与小端验证"
git push origin --tags
```

**规则 3：推送前先 `make` 一遍，别把编译不过的代码推上去**

**规则 4（团队）：只在自己的分支上提交，`main` 全程冻结**

4 个人同时改 `main` 必然冲突。分支按人切：

```
main                  ← 【冻结】最终互检通过前不接受任何提交与合并
├── test-zk           ← 集成分支：所有功能先汇到这里
├── feat/jia-R2       ← 吴林锦：monitor 命令层
├── feat/B-alu        ← B：3r-type.c / test/
├── feat/C-mem        ← C：i12-type.c / i20-type.c / memory/
└── feat/D-monitor    ← D：monitor/*（表达式、监视点、GUI）
```

- **`main` 从 D2 起冻结**：只保留框架基线 + `v0.0-import`，不做任何合并。等最终两人交叉互检通过后，才做唯一一次 `test-zk → main` 合并
- 日常集成分支是 **`test-zk`**：功能分支合进 `test-zk`，tag 也打在 `test-zk` 上
- 每天 **21:00** 前把分支 push 上去、开 PR，集成人当天合并进 `test-zk`
- 头文件（`include/`）是冲突重灾区：**不要私自加字段**，报给集成人统一改
- 文件所有权详见 `docs/开发计划.md` 第 2.3 节，谁碰别人的文件就是违规

---

## 三、每日条目模板

````markdown
## D07 · 2026-12-11 · tag v0.3-core14

### 今日目标
完成 beq / bne 分支指令

### 实际完成
- beq / bne：offset 符号扩展到 32 位后左移 2 位，目标地址 = 当前 pc + offset
- 踩坑：最初以 pc+4 为基准，导致循环多跑一轮；改回以当前指令 pc 为基准后正确

### 验证
```
make clean && make run
si 20          # test/branch.S
info r         # r4 最终 = 0x00000005，与手算一致
```

### 遗留 / 明日
- [ ] 分支指令尚未接入 Golden Trace 的排除逻辑（P6 阶段处理）
- [ ] 明日：lu12i.w / pcaddu12i
````

---

## 四、实际记录

### D0 · 2026-12-04 · tag v0.0-import

**今日目标**
确认指令集方向，搭好本地工程与远程仓库。

**实际完成**
- 确认老师给的两个仓库是两个**平行项目**，非同一框架的两个分支：
  - `wjztju/minimip32-lite` → MiniMIPS32_Lite_FullSyS（MIPS32，Level 1）
  - `wjztju/loongarch-lite` → LoongArch32_Lite_FullSyS（LoongArch32，Level 2）
- 本组选择 **LoongArch32（Level 2，最终得分 ×1.05）**，采用 `loongarch-lite`。
- 源码级确认指令集为 LoongArch，不是 MIPS：
  - `TEMU/temu/src/cpu/` 按 3R / 2RI12 / 2RI20 格式分文件（MIPS 会是 R/I/J 型）
  - `default.ld` 含 `OUTPUT_ARCH(loongarch)`
  - 交叉工具链 `loongarch32r-linux-gnusf-`，参数 `-mabi=ilp32s`（LA32R + 软浮点）
- 本地工程来自 zip 解压（**不含 .git 历史**），`git init -b main` 重建仓库并推送至 GitHub `zkai-web/TEMU-z-w`。
- 新增 `.gitignore`，排除 TEMU 构建产物与 Vivado **运行时**生成物（老师仓库里已带的 `.cache/`、`.hw/`、`.ip_user_files/` 保持原样入库，不做过滤）。
- 制定团队分工与 15 个工作日线性计划（见 `docs/开发计划.md`）：4 个角色按**文件所有权**切分，9 个里程碑 tag，每周一/三/五三次推送。

**框架现状盘点（重要）**
- 已实现：`help` / `c` / `q` 三条命令；指令仅 `or`、`ori`、`lu12i.w` 三条 + `temu_trap`
- 未实现：其余指令在 `exec.c` 译码表中均为 `inv`，代码里留有 `/* TODO: Add more instructions!!! */`
- 结论：**沿用现有多级译码框架填表，不要自己另起一套**

**待验证（下次补）**
- [ ] 安装交叉工具链 `loongarch32r-linux-gnusf-`（智慧树 → 实验工具 → LA32 编译环境）
- [ ] `make` 编译 TEMU 通过
- [ ] `cd TEMU/loongarch_sc && make` 生成 `inst.bin` / `data.bin`
- [ ] `make run` 进入 TEMU 提示符，`help` / `c` / `q` 正常
- [ ] 4 名成员各自 clone 仓库并跑通 `make`（有一人跑不通就是 D1 未完成）

**下一步**
上述四项全绿后打 `v0.1-env`，然后进入 P1（内存模型 + 寄存器 + `si`）。

### D1 · 2026-12-07 · R2 首批（吴林锦）· 分支 `feat/jia-R2`

**今日目标**
补齐 `si [N]` 与 `info r`，让 TEMU 具备最基本的单步调试能力。

**实际完成**
- `si [N]`：缺省执行 1 条；参数校验覆盖非数字、负数、`0`、溢出、多余参数五类非法输入
- `info r`：显示 32 个通用寄存器与 PC
- 顺带把 `ui.c` 里两处 `strtok(NULL, " ")` 改为 `" \t"`，支持 Tab 分隔
- 三次独立提交：`13ed020`（si）、`9846806`（info r）、`e2517e0`（文档）

**验证**
```
make clean && make run
(temu) si 4
(temu) info r          # $s0 = 0x804001ff，$pc = 0x80000010，与手算一致
(temu) si abc          # 提示 Usage，不执行
(temu) c               # 继续运行至陷阱
```

**踩坑**
- `strtoul("5abc")` 会返回 5，必须用 `*end != '\0'` 卡住尾部垃圾字符
- 32 位平台上 `steps > UINT32_MAX` 恒为假，只能靠 `errno == ERANGE` 兜底；64 位平台两者都需要

**遗留**
- [ ] `regfile[]` 中 `ra` / `a0` 缺 `$` 前缀，`%d` 打印无符号值会出负数
- [ ] `rl_gets()` 返回 NULL（Ctrl+D）时 `strlen(NULL)` 段错误
- [ ] 表达式求值、监视点尚未开始

### D2 · 2026-12-08 · tag v0.1-env · 合并 R2 并修掉遗留（朱凯）

**今日目标**
把 R2 首批并入 `test-zk`，清掉审核时发现的两处缺陷。

**实际完成**
- `test-zk` 先同步 `main`（删除 `git-setup.sh`），再 `--no-ff` 合并 `feat/jia-R2`，保留三个原始提交
- 修复 `ui_mainloop()`：`rl_gets()` 返回 NULL 时打印换行并正常退出，不再段错误
- 修复 `display_reg()`：`regfile[]` 补齐 `$` 前缀，输出改用 `%u`

**验证**
```
make clean && make run
(temu) info r          # 32 个寄存器名统一带 $，值不再出现负数
(temu) si 1
Ctrl+D                 # 正常退出，无段错误
```

**遗留 / 明日**
- [ ] 交叉工具链在组内其他成员机器上复现
- [ ] 进入 P1：内存模型、`info w`、表达式求值

### D3 · 2026-12-08 · tag v0.2-env · 真实构建环境 + LA32 交叉工具链打通（朱凯）

**今日目标**
把"能编译"从静态推断变成真跑通：搭出 Linux 构建环境，装上课程指定的 LA32 交叉工具链，用真实的 `.S` 测试程序端到端验证仿真器。

**实际完成**

1) Windows 侧先做一次快速验证（不依赖 WSL）
- 本机 MinGW gcc 8.1.0 缺 `readline` 与 POSIX `regex.h`，在仓库外造桩件（`readline` 用 `fgets` 顶替、`regex` 恒不匹配），**仅用于验证构建，未进仓库**
- 14 个源文件全部通过 `-Wall -Werror` 并链接成功
- 手工编码 4 条 LA32 指令（`lu12i.w` / `ori` / `or` / trap）验证单步、寄存器、陷阱，结果与预期一致

2) 搭真实 Linux 环境（VirtualBox 7.2 + Vagrant）
- `ubuntu/jammy64`（Ubuntu 22.04 LTS），2 核 2 GB，共享目录 `C:\D\下载\实验\数字设计\TEMU` → `/temu`
- 依赖：`build-essential`（gcc 11.4.0）、`libreadline-dev`、`git`、`binutils`
- `make` 一次通过，`-lreadline` 真实链接成功，产物 `build/temu`

3) 安装 LA32 交叉工具链
- 来源：智慧树 → 实验工具 → `loongarch32r-linux-gnusf-2022-05-20-x86.zip`（内含同名 tar.gz + 安装配置文档）
- 安装到 `/opt/la32`，PATH 写入 `/etc/profile.d/la32.sh`
- 版本：**gcc 8.3.0**，target `loongarch32r-linux-gnusf`，binutils 2.31.1，emulation `elf32loongarch`
- 冒烟测试：`nop` → `03400000`（`andi $r0,$r0,0x0`，LoongArch 标准 NOP 编码）
- 架构为 **x86-64 ELF**，不需要补 `libc6:i386`

4) `logic.S` 端到端跑通
- `cd TEMU/loongarch_sc && make` → `inst.bin`（20 B）、`data.bin`（0 B）
- `cd .. && make run` 执行 `si 4` → `info r` → `c`

**验证**
```
cd /temu/TEMU/loongarch_sc && make && cd ..
printf 'si 4\ninfo r\nc\nq\n' | ./build/temu inst.bin
```
输出：
```
   0:  15 00 80 04   lu12i.w  $a0,  0x80400
   4:  03 84 00 85   ori      $a1,  $a0,  0x100
   8:  03 83 fc 0c   ori      $t0,  $zero,  0x0ff
   c:  00 15 30 b7   or       $s0,  $a1,  $t0

$a0  0x80400000   $a1  0x80400100   $t0  0x000000ff   $s0  0x804001ff

temu: HIT GOOD TRAP at $pc = 0x80000010
```
`$s0 = 0x804001ff` 与 D1 记录的数字**完全一致**，队友那批工作经独立环境复核成立。

**踩坑**
- **`ubuntu/netproj` box 不可用**：2021 年打包的网络实验客户端，老内核在 VirtualBox 7.2 下直接 RCU stall（`rcu_sched detected stalls on CPUs/tasks`，启动日志停在 6 秒）。换官方 `ubuntu/jammy64` 解决
- **VM 里 `git status` 报 404 个文件被修改**：看着像代码被动过，实为行尾符差异 —— 宿主机 `core.autocrlf=true`（磁盘 CRLF、index LF），VM 默认 `false`（拿 CRLF 直接比）。VM 内设 `core.autocrlf=true` 后归零
- **`vagrant upload` 在 Windows 上把目标路径当宿主机路径**，文件被传到 `C:\Users\AD\AppData\Local\Temp`。改用共享目录传文件
- **`data.bin` 为 0 字节不报错**：`assert(ret == 1)` 只写在 `inst.bin` 加载那段（`monitor.c:49`），`data.bin` 那段无断言。框架本就容忍空数据段，不是隐患

**遗留 / 明日**
- [ ] **别在 VM 里 `git add -A`**：万一 `autocrlf` 配置再次漂移，一次 add 就会把 404 个文件的行尾差异提交上去。git 操作统一在 Windows 侧做
- [ ] 交叉工具链在组内其余三人机器上复现（每人跑一次 `loongarch_sc/make`）
- [ ] 进入 P1：内存模型、`info w`、表达式求值
- [ ] `main` 保持冻结，全部工作继续累积在 `test-zk`

### D4 · 2026-12-11 · tag v0.3-expr · 表达式求值 + x 扫描内存 + 三条指令（朱凯）

**今日目标**
把 monitor 层最缺的一块补上：让 TEMU 能算表达式，并用它扫描内存。选这个切入点的原因是它同时解锁两处评分项，且不依赖任何框架级改动 —— 表达式求值（15 分）本身，以及 `x N EXPR`（单步/寄存器/扫描内存 15 分的最后一块）。

**实际完成**

1) `temu/src/monitor/expr.c` —— 从空壳写成完整实现
- 词法：15 条正则规则，覆盖十进制/十六进制数字、寄存器名、`+ - * /`、`== !=`、`&& || !`、括号
- 规则顺序按「长的在前」排列：`0x` 十六进制必须先于十进制，`!=` 必须先于 `!`，否则 `0x10` 会被切成 `0` + 垃圾
- 语法：递归下降。`find_dominant_op()` 找括号外优先级最低的二元运算符作为根；同优先级取**最右**那个，从而得到左结合（`a-b-c == (a-b)-c`）
- 优先级由低到高：`||` → `&&` → `== !=` → `+ -` → `* /`
- 一元前缀 `+ - !` 单独处理：`is_unary()` 判断「位于表达式开头 / 紧跟 `(` / 紧跟另一个运算符」即为一元
- 操作数：数字支持 `0x` 十六进制与十进制（**前导 0 不当八进制**，调试器里 `010` 几乎总是指十）；寄存器支持 `$t0`…`$s8`、`$pc`，以及手册里的 `$r0`…`$r31` 别名

2) `temu/src/monitor/ui.c` —— 新增 `x N EXPR`
- 手写解析 N 与剩余表达式，不用 `strtok`（避免把表达式拆坏）
- 每行 4 个字，地址右对齐输出
- **地址在交给 `mem_read` 前必须 `& 0x7FFFFFFF`**，与 `cpu-exec.c:43` 取指时的做法一致

3) 三条指令（全部与已有 `or` / `ori` 同构，零新逻辑）
- `cpu/3r-type.c`：`add.w`（`rd = rj + rk`）、`xor`（`rd = rj ^ rk`）
- `cpu/i12-type.c`：`andi`（`rd = rj & ui12`，复用 `decode_ui12_type`，无符号立即数正确）
- `cpu/exec.c`：`_group1_3R[0x20]=add_w`、`_group1_3R[0x2B]=xor`、`_2byte_opcode_table[0x0D]=andi`

**验证**

先核实编码，再写译码表 —— 用课程工具链实际汇编后 `objdump` 取机器码，不靠记忆：
```
loongarch32r-linux-gnusf-gcc -mabi=ilp32s -nostdinc -nostdlib -c t.S
loongarch32r-linux-gnusf-objdump -d t.o
   8:  03448dcd   andi    $r13,$r14,0x123   -> 10 位 opcode = 0x00D
   c:  00103dcd   add.w   $r13,$r14,$r15   -> opcode3 = 0x20
  10:  0015bdcd   xor     $r13,$r14,$r15   -> opcode3 = 0x2B
```

三条指令 + `x` + 表达式，在真实 Linux + 真实工具链下全部通过：
```
(temu) si 5
(temu) info r
$t0  0x12345000    $t1  0x00000678    $t2  0x12345678
$t3  0x00000670    $t4  0x12345008    $pc  0x80000014

(temu) x 7 0x80000000
0x80000000: 0x142468ac 0x0399e00d 0x0010358e 0x037fc1cf
0x80000010: 0x0015bdd0 0x15000011 0x80000000

(temu) x 1 0x80000000+4*2          -> 0x80000008   （* 先于 +）
(temu) x 1 (1+2)*3                 -> 0x00000009   （括号）
(temu) x 1 1+2==3                  -> 0x00000001   （== 低于 +）
(temu) x 1 10/3                    -> 0x00000003
(temu) x 1 1/0                     -> division by zero / Invalid expression
(temu) x 1 $pc                     -> 0x80000000
```
回归：`logic.S` 仍为 `$s0 = 0x804001ff`、`HIT GOOD TRAP at $pc = 0x80000010`，未被破坏。

参数校验（7 种非法输入全部拦住）：
```
x / x 0 0 / x 4 / x 4abc 0 / x 2000 0  -> Usage
x 1 0xzz   -> no match at position 1 / Invalid expression
x 1 $bad   -> unknown register '$bad' / Invalid expression
```

**踩坑**
- **`xor` 的 opcode3 是 `0x2B`，不是 `0x29`**。`0x29` 是 `and`。这类错误写错了不会报错，只会静默算出错误结果，所以必须先 `objdump` 核对再填表
- **`lu12i.w` 的 si20 是「有符号」20 位**，范围 −524288…524287。写 `lu12i.w $t5, 0x80000` 会直接汇编失败（`Immediate offset overflow`），要写成 `-0x80000` 才能得到 `0x80000000`
- **`x` 的地址必须 `& 0x7FFFFFFF`**。`cpu-exec.c:43` 在取指时就把最高位清掉了，`mem_read` 收到的一直是物理地址；`x` 若直接传虚拟地址会立刻触发越界断言
- **`make clean` 会 `rm -f *.bin`**，把 `inst.bin` / `data.bin` 一起删掉。而 `load_entry()` 只从**当前工作目录**读这两个文件（不认 `argv[1]` 的路径），所以跑测试要保证 CWD 里有这两个文件

**遗留**
- [ ] **越界地址会让整个进程 abort**：`x 1 -1` 之类会打到 `dram.c` 的 `Assert(addr < HW_MEM_SIZE)` 然后 core dump，会话状态全丢。这是框架既有行为，暂不修改（改它会影响后续 CPU 交叉验证的一致性）
- [ ] `expr.c` 里原先逐 token 打印的 `Log(...)` 已移除，否则 `x` 的输出会被十几行蓝色调试信息淹没
- [ ] 下一步：`ld.w` / `st.w` / `ld.b` / `st.b`（需要新增 `decode_si12_type` 做符号扩展）、`info w`、监视点 `w` / `d`
- [ ] `beq` / `bne` 仍压在后面：必须先改 `cpu-exec.c` 的 `cpu.pc += 4`，属框架级改动，需单独一个窗口 + 完整回归
- [ ] `main` 保持冻结，本次同样只推 `test-zk`

### 2026-12-11 · 吴林锦审核朱凯 test-zk（9d40c50）

- 建立审核分支 rev-wlj，保留朱凯的开发历史与首批 si/info r 提交。
- 复现并修复 x 越界断言、逻辑短路失效、超长 token 截断、INT32_MIN 取负溢出、写 r0 后零寄存器被污染的问题。
- 公共内存大小对齐已有 DRAM 的 512 MiB 容量，DRAM 复用公共定义。
- 新增 31 项表达式回归和审核汇编用例，命令行脚本覆盖新指令、内存边界、非法参数、EOF 和 logic.S。
- 实际运行 make -B build/temu DEBUG=true、带 UBSan 的 expr-regression，以及设置 CROSS_COMPILE 后的 python3 tests/review_cli.py，均通过。
- 对接文档见 docs/对接_2026-12-11_吴林锦给朱凯.md。按本次用户授权将审核结果通过 PR 合入 main，后续两人轮流 develop/review。

### 2026-12-14 · 吴林锦开发：表达式打印与监视点

- 按用户本轮安排继续由吴林锦开发、朱凯审核。从最新 main（d6dcc17）建立 dev-wlj，保留开发前 Git bundle。先单独提交规划（1c67771），再实现功能。
- 已核对双方全部 16 笔远程提交、两份 PR、团队日志及旧本地两笔文档提交。本轮补齐 p、w、d、info w 和逐指令监视点检查。
- 监视点沿用 32 个固定节点，每个保存最多 255 字符的表达式副本和上次成功值。创建失败不占节点，删除可复用；同一指令的多个变化全部更新后暂停。
- 运行期求值失败时保留最后有效值、禁用并暂停一次，避免继续运行时反复报错。提示使用执行前的虚拟 PC，检查位于 r0 恢复及 PC 更新后；trap 的 END 状态优先。
- 实际验证：make -B build/temu DEBUG=true；UBSan 表达式回归 31 项零失败；tests/review_cli.py 5 组通过；UBSan 监视点接口回归通过；tests/watchpoint_cli.py 8 组通过；git diff --check 通过。专项首次失败来自测试输出捕获和错误的文案假设，修正测试后全部通过，无 UBSan 诊断。
- 多代理按文件分工实现池管理、编写专项回归和独立复核，主代理负责 UI、执行循环、集成及提交。独立复核未发现阻塞性代码问题。
- 旧计划加注历史状态，保留原文可追溯。x 越界问题已在 12 月 11 日修复；现有 pc += 4 约定继续沿用，不将旧日志待办当成当前缺陷。
- 本轮交付为 dev-wlj → main 的待审核 PR，朱凯负责人工审核和后续合并。必做指令仍为 6/14，剩余指令、Golden Trace 和随机 3 条继续后续轮次。
- 详细规划与命令见 docs/开发规划_2026-12-14_调试器与监视点.md、docs/对接_2026-12-14_吴林锦开发给朱凯审核.md。按不超过三天更新的要求，下次更新最晚为 12 月 17 日，届时角色按双方最新安排确定。

### 2026-12-17 · 朱凯审核修复（dev-wlj）

- 在 dev-wlj 最新 6e2da55 上复现验证：VM（Ubuntu 22.04/gcc 11.4）`make` 零警告，`watchpoint_cli.py` 8 组、`review_cli.py` 5 组、UBSan `expr_regression`（31 项）与 `watchpoint_regression`（201 项）全部通过；另做 363 组随机表达式差分测试（对照独立实现的 uint32 参考求值器）0 不一致，ASan+UBSan 随机命令流 500 条无诊断。功能主干无阻塞性问题，修掉 4 处边角缺陷：
- `watchpoint.c`：满池检查提前到表达式求值之前（满池时直接报 `No free watchpoints`，不再先打印 `division by zero` 等误导性表达式错误）；活动链表按 NO 升序插入，`info w` 不再随创建/删除复用出现编号倒序。
- `exec.c`：`make_group` 表 `0x34` 行 `item54, item54` 笔误改为 `item54, item55`（此前 opcode3=0x37 槽位被重复占位，当前全为 `inv` 无功能影响，属潜在缺陷）。
- `loongarch_sc/convert.c`：`malloc(80)` 未初始化即 `strcat` 的未定义行为改为 `snprintf` 到栈数组并校验长度；补 `argc` 与 `fopen` 失败检查，读取循环改为 `while(fread(...)==4)` 写法。
- `tests/watchpoint_regression.c`：`long_expression` 只写了末两字节、其余 254 字节未初始化就传给 `strlen` 的测试缺陷改为 `memset` 填满；新增满池先判容量、`info w` 升序两条断言（201 → 236 项）。
- 修复后重跑：`make` 零警告；`watchpoint_cli.py` 8 组、`review_cli.py` 5 组全过；UBSan `watchpoint_regression` 236 项 0 失败；`convert` 在 `-Wall -Wextra` 下零警告并正常生成 `.coe`。修复提交直接推送至 `dev-wlj`，`main` 未改动。


> 以下 D5/D6 为朱凯分支的原始开发记录；本次合并保留供追溯，最终整合行为以 2026-12-17 审核记录为准。


### D5 · 2026-12-16 · tag v0.4-mem · 访存指令四条（朱凯）

**改动**
- `temu/src/cpu/i12-type.c`
  - 新增 `decode_si12_type`：si12（bits 21:10）符号扩展 `(int32_t)(instr << 10) >> 20`，与无符号的 `decode_ui12_type` 严格分开
  - 新增 `ld_w` / `st_w` / `ld_b` / `st_b`：有效地址 = 基址 + 符号扩展偏移，再过 `& 0x7FFFFFFF`（与取指、`x` 命令一致）；`ld_b` 读出后 `(int32_t)(int8_t)` 符号扩展，`st_b` 只写低 8 位
  - 新增统一入口 `ldst`：所有 load/store 的 opcode1 都是 `0x0A`，按 `(instr >> 22) & 0xF` 分发（0=`ld.b`、2=`ld.w`、4=`st.b`、6=`st.w`），其余落 `inv`
- `temu/src/cpu/exec.c`：`opcode_table[0x0A] = ldst`
- `temu/include/cpu/i12-type.h`：补 5 条声明
- `loongarch_sc/src/mem.S`：访存回归用例（新增）

**验证**（Ubuntu 22.04 + gcc 11.4，`-Wall -Werror` 零警告）
- 编码经 objdump 核对：`st.w=0x298000ac`、`ld.w=0x288000ad`、`st.b=0x290004ae`、`ld.b=0x280004af`
- `make USER_PROGRAM=mem` → `si 11` → `info r` / `x 4 0x80400100`：
  - `$t1=0x12345678`（st.w 后 ld.w 读回）、`$t3=0xffffffab`（ld.b 负数符号扩展）、`$t4=0x00000078`、`$t5=0x1234ab78`
  - 内存 `0x80400100: 0x1234ab78`，证明 `st.b` 只改写了 1 个字节
  - `HIT GOOD TRAP at $pc = 0x8000002c`
- 回归 `logic.S`：`$s0=0x804001ff`、`HIT GOOD TRAP at $pc=0x80000010`

**踩坑**
- `ld.b` 的 `mem_read` 是零扩展的，不手动符号扩展会把 `0xAB` 变成 `0x000000AB`
- 四条指令 opcode1 相同，不能各占一个表项，必须用一个入口再按 bits 25:22 二级分发

**遗留**
- [ ] `ld.h` / `st.h` / `ld.bu` / `ld.hu`（同一入口补 case 即可）
- [ ] `info w`、监视点 `w` / `d`（下一步，依赖 v0.3 的表达式求值）
- [ ] `beq` / `bne` 仍需先改 `cpu-exec.c` 的 `cpu.pc += 4`
- [ ] Golden Trace 未开始
- [ ] `main` 保持冻结，本 tag 仍只落在 `test-zk`

### D6 · 2026-12-17 · tag v0.5-watchpoint · 监视点与 info w / w / d 命令（朱凯）

**改动**
- `temu/include/monitor/watchpoint.h`：`WP` 增加 `expr[128]`（表达式文本）、`value`（上次检查值）、`used`；声明 `init_wp_pool` / `set_watchpoint` / `delete_watchpoint` / `print_watchpoints` / `check_watchpoints`
- `temu/src/monitor/watchpoint.c`：32 个监视点的空闲池与活动链表
  - `set_watchpoint`：去首尾空白并限制长度 < 128；**先求值一次**，非法表达式直接拒绝、不占池；按 NO 升序插入活动链表，输出 `Watchpoint N: EXPR (value = 0x...)`；池满报 `No free watchpoint left (max 32)`
  - `delete_watchpoint`：从活动链表摘除、头插回空闲链表并清空字段；不存在报 `No watchpoint number N`
  - `print_watchpoints`：空表输出 `No watchpoints.`，否则按 `Num / Value / Expr` 三列输出（`0x%08x`）
  - `check_watchpoints`：遍历活动监视点逐个重新 `expr()` 求值，值变化打印 `Watchpoint N: EXPR` + `Old value` / `New value`（十六进制与十进制各一行），并**立即更新缓存值**；返回是否至少有一个变化
- `temu/src/monitor/cpu-exec.c`：`exec` 与 `cpu.pc += 4` 之后，若 `temu_state == RUNNING` 则调用 `check_watchpoints()`，有变化置 `temu_state = STOP` 并 return（停在触发指令的下一条）；替换原 `TODO`
- `temu/src/monitor/ui.c`：新增 `w EXPR`、`d N` 两条命令；`info` 支持 `info r | info w`（原只接受 `r`，错误提示改为 `Usage: info r | info w`）；`d` 严格校验非负十进制且 ≤ `INT_MAX`；`help` 表补 `w` / `d`；`expr.c` 未改，直接复用 v0.3 求值器

**验证**（Ubuntu 22.04 + gcc 11.4，`-Wall -Werror` 零警告）
- 构建：`make clean && make -Wall -Werror` 无任何 warning
- 用例准备：`make -C loongarch_sc USER_PROGRAM=logic` / `USER_PROGRAM=mem` 生成 `inst.bin` / `data.bin`
- logic.S
  - `w $t0` → `Watchpoint 0: $t0 (value = 0x00000000)`；`si 3` 停在 `ori $t0,$zero,0x0ff` 之后（pc=0x8000000c），打印 Old 0x00000000 → New 0x000000ff（255）；`info w` 值同步为 0x000000ff
  - `w $s0` 后 `c`：停在 `or $s0,$a1,$t0` 之后（$pc=0x80000010），Old 0 → New 0x804001ff；`d 0` 后再 `c` → `HIT GOOD TRAP at $pc = 0x80000010`
  - `w $pc`：`si 2` 触发 0x80000000 → 0x80000004；`c` 再触发 0x80000004 → 0x80000008
  - 复合表达式 `w $t0 == 0x100` 可正常注册并每步重算（logic 中 $t0=0xff，结果保持 0，不误触发）
- mem.S（fp 同测三个监视点）
  - `w $t1`、`w $t3`、`w $t0 == 0x12345678` 后 `c`：先停在 ori $t0 之后，监视点 2 由 0 → 1；继续 `c` 停在 `ld.w $t1` 之后，监视点 0 由 0 → 0x12345678；`x 1 0x80400100` = 0x12345678；继续 `c` 停在 `ld.b $t3` 之后（pc=0x80000024），监视点 1 由 0 → 0xffffffab（符号扩展正确进入监视值）
  - `d 0` / `d 1` / `d 2` 全部删除后 `c` → `HIT GOOD TRAP at $pc = 0x8000002c`
  - 回归无监视点全速跑：`si 12` 后 `$t1=0x12345678`、`$t3=0xffffffab`、`$t4=0x00000078`、`$t5=0x1234ab78`，内存 `0x80400100=0x1234ab78`，与 D5 结果一致
- 参数与边界
  - `w` / `w    ` → Usage；`w 0xzz` / `w $bad` → 报错并 `Invalid expression`，不占监视点
  - `d` / `d abc` / `d 0 1` → Usage；`d 99` → `No watchpoint number 99`
  - `info` / `info x` → `Usage: info r | info w`
  - 连续建 32 个后第 33 个报 `No free watchpoint left (max 32)`；`d 5`、`d 31` 后再 `w` 成功复用编号 31（空闲链表头插）
  - `info w` 初始输出 `No watchpoints.`

**踩坑 / 设计说明**
- **监视点必须保存表达式副本，不能存 `args` 指针**：`rl_gets()` 每次调用都会 `free` 上一行 `line_read`，只存指针会在下一步求值时读到已释放内存
- 触发比较放在 `cpu.pc += 4` 之后：停下时 `$pc` 已指向下一条待执行指令，与 `si` 停下的语义一致（如 `w $t0` 触发时 pc=0x8000000c）
- 触发后立即把 `value` 更新为新值：否则用户 `c` 继续时会用旧值反复命中同一次变化；同一拍多个监视点变化时全部打印后再停
- 当前 `expr.c` 只有寄存器与算术/逻辑/关系运算，没有解引用运算符，所以还不能写 `w *(0x80400100)` 这类直接监视内存字，内存变化只能用监视载入结果的寄存器（如 `$t1`）或 `x` 间接观察
- `make clean` 会删掉 `*.bin`，且 `load_entry()` 只读当前目录的 `inst.bin`/`data.bin`；重建测试程序要用 `make -C loongarch_sc USER_PROGRAM=logic|mem`，只在根目录 `make` 不会生成镜像

**遗留**
- [ ] 给表达式加一元 `*` 解引用后可支持直接监视内存字（如 `w *(0x80400100)`）
- [ ] 监视值固定为 32 位整字，不支持按字节/半字监视
- [ ] 每步对全部监视点重算（满载 32 个时每步 32 次递归求值），未做 AST 缓存/预编译优化
- [ ] `beq` / `bne`、`ld.h` / `st.h` 等仍待做（原计划）
- [ ] `main` 保持冻结，本 tag 仍只落在 `test-zk`


### 2026-12-17 · 吴林锦审核并整合朱凯新提交

- 审核 test-zk 的 a3e0f5f、6d837b2 和 dev-wlj 的 65be195。在 rev-wlj 保留双方提交历史，解决监视点、UI、执行循环和日志共五个冲突；保留已验收 monitor 行为与前轮表达式、x、r0 修复，接入朱凯四条访存指令。
- 复现 st.b 引出的 DRAM 未对齐 uint32_t 主机写入：原版 UBSan 报 store to misaligned address，改为 memcpy 后同例读回0xab。为字访问增加自然对齐及完整物理范围前置检查，沿用框架 Assert 错误机制。
- 复现 convert.c 在目录输入或 /dev/full 输出时返回0，补输入/输出流及 fclose 的错误检查，失败返回非零并报告路径与原因。
- 通过全量编译、UBSan 表达式31项、监视点接口回归、原CLI5组、监视点CLI8组、访存mem.S+28结果+10隔离错误、转换工具8正常+12错误。专项脚本与独立访存汇编已入库。
- 审核分支必做指令达到10/14，尚缺addi.w/pcaddu12i/beq/bne；main合并前仍为旧验收基线。完整审核结论、命令和边界见 docs/审核对接_2026-12-17_吴林锦给朱凯.md。


### 2026-12-20 · 吴林锦开发：补齐四条必做指令

- PR #4仍未合并，本轮从已验证的rev-wlj=d5e7f55继续dev-wlj开发；规划先提交60be6ce，再提交实现与回归e16e4b7。
- 新增addi.w、pcaddu12i、beq、bne，保留统一pc += 4契约和监视点执行前PC提示。I20增加完整7位opcode检查，避免相邻未实现指令误译。
- 真实LA32工具链和objdump核实编码；新增core14_cli.py及wlj_core14.S，在UBSan下6组/20结果与边界验证全部通过。
- 全量编译、表达式31项、监视点接口、原CLI5组、监视点CLI8组、访存专项、转换工具8正常+12失败全部通过，无UBSan诊断。
- 开发分支必做指令14/14；随机三条、Golden Trace和可选GUI等后续继续，不将本轮称为实验整体完成。
- 详见 docs/对接_2026-12-20_吴林锦开发给朱凯审核.md。本轮增量PR基线为rev-wlj，请朱凯按PR #4和本轮PR顺序审核。

### 2026-12-21 · 朱凯审核并同步 test-zk（v0.6-core14）

- 审核 dev-wlj 最新 f4675f7（含 3140dd6 双方整合、3f31c9f 访存/转换修复、e16e4b7 四条新指令、f4675f7 文档），确认 origin/test-zk 是 origin/dev-wlj 的祖先，将 test-zk 快进到 f4675f7 并在其上提交本次审核修复，main 保持冻结未动。
- 逐行核对 addi.w（si12 有符号加、uint32 回绕）、pcaddu12i（cpu.pc 虚拟地址 + imm20<<12，低 12 位保留）、beq/bne（offs16 符号扩展、taken 时 pc += offset*4-4 配合循环末尾 +4）、I20 七位 opcode 守卫（拒绝 lu32i.d/pcaddu18i）以及 exec.c 分发槽位，未发现功能性缺陷。
- VM 实测：make 零警告；core14_cli 6 组、review_cli 5 组、watchpoint_cli 8 组、memory_review_cli 3 组、convert_regression 8+12 组全过；UBSan expr_regression 31 项、watchpoint_regression 243 项零失败；ASan+UBSan 跑 wlj_core14 无诊断；另用独立 Python 参考模型生成 80 组随机程序（addi.w/pcaddu12i/add.w/xor/or/ori/andi/beq/bne 混合）差分全部一致。
- 修 2 处：`tests/convert_regression.py` 的临时目录从 `build/` 改为系统临时目录，修复 VirtualBox/CIFS 共享目录下无法创建 `/dev/full` 符号链接导致测试报 EPROTO 的环境问题（之前只能在 /tmp 拷贝里通过，现在在 /temu/TEMU 直接通过）；`watchpoint.c` 去掉文件尾多余空行，使 `git diff --check` 干净。
- 遗留不变：随机三条、Golden Trace、可选 GUI、直接内存解引用监视未做；beq/bne 已在 dev-wlj 完成，旧日志中“分支需先改 pc += 4”的条目已是历史记录。

### 2026-12-21 · 第25组随机三条 slti / srl.w / bgeu（tag v0.7-random3）

- 随机指令依据《随机指令分配（魏继增老师班级）.docx》第25组（Level2/LA32）：算术运算 slti（3）、移位运算 srl.w（2）、分支转移 bgeu（4）。三条均为必做清单之外、PPT 第10页列出的候选池成员。
- 编码经真实工具链 objdump 核实：slti `0x023fed07`（10 位操作码 0x08）、srl.w `0x0017b58b`（3R 的 opcode3=0x2F）、bgeu `0x6c001b9d`（opcode1=0x1B）；sltui 立即数为有符号 si12，4000 会溢出，不能按无符号扩展。
- 实现：`i12-type.c` 新增 `slti`，复用 `decode_si12_type` 的 si12 符号扩展并按 `int32_t` 比较；`3r-type.c` 新增 `srl.w`，逻辑右移且移位量取 `rk` 低 5 位；`i16-type.c` 新增 `bgeu`，按 `uint32_t` 无符号比较，taken 时 `cpu.pc += offs16*4 - 4` 沿用统一 +4 契约。挂载点：`_2byte_opcode_table[0x08]`、`_group1_3R` 槽 `0x2F`、`opcode_table[0x1B]`，头文件补 3 条声明。
- 踩坑：第一次把 `slti` 写在 `_2byte_opcode_table` 的 `0x08` 行第二格（实际槽位 0x09），编译不报错但运行 rand3 第一条 slti 即 `inv`；该行首格对应槽位 0x08，改正后通过。
- 新增 `loongarch_sc/src/rand3.S`（31 个结果字）与 `tests/random3_cli.py`。VM 实测：`make` `-Wall -Werror` 零警告；random3_cli PASS 31 个结果字（slti 正负 / ±2048 边界 / INT_MIN；srl.w 逻辑右移高位移入 0、移位量 0/31/32/33 取低 5 位；bgeu 相等/大于/小于/0xffffffff 无符号边界/r0/后向循环）与 bgeu ±offs16 两端编码及目标 PC；回归 core14_cli 6 组、review_cli 5 组、watchpoint_cli 8 组、memory_review_cli 3 组全过。
- 遗留：Golden Trace（15 分）、可选 GUI（5 分）、表达式位运算与解引用监视、完整 CSR/ALE 异常模型未做；`main` 保持冻结，本次只推 `test-zk`。

### 2026-12-22 · 吴林锦审核第 25 组随机指令（rev-wlj）

- 审核朱凯的 `test-zk@9403bd3`，核心提交为 `462a5b7`。[审核记录](https://github.com/zkai-web/TEMU-z-w/pull/6#pullrequestreview-6452107521)包括指令语义和复现结果。#5 合入 rev-wlj 后经 #4 合入 main，#3 随提交历史合入。#6 将朱凯的随机指令合入 main，基线为 `0cdc48b`。
- 按 LA32 手册核对 slti 的有符号比较、srl.w 的低 5 位移位量和 bgeu 的无符号比较与跳转目标。三条指令的执行结果正确。3R 的 rk 统一通过 reg 字段写入和读取，原来写 imm、读 reg 的两个字段是同一联合体中的 uint32_t，行为保持不变。
- rand3.S 结果 [10] 原来以 -5 < -10 向 r0 写 0，不能检测错误写入。改为 -5 < -4 尝试写 1，期望读回 0。隔离副本中临时取消 slti 后的 r0 清零，旧用例仍读到 0，新用例读到 1，正常版本读回 0。另修正结果 [3] 对无符号比较的注释。
- 本机 WSL 复跑 random3_cli（31 个结果字及 bgeu 两端）、core14_cli（6 组）、review_cli（5 组）、watchpoint_cli（8 组）、memory_review_cli（mem.S、28 个结果、10 个异常用例）、convert_regression（8 正常、12 错误）、expr_regression（31 项）、watchpoint_regression（243 个断言），全部通过。隔离检查另用固定种子 20261222 生成三条指令各 160 组输入，修正前后各 480 个结果与 Python 参考值一致。已恢复 logic.S 镜像。

### 2026-12-24 · 朱凯审核 Golden Trace 并同步 test-zk（tag v0.8-trace）

- 审核 `dev-wlj@1943c5d`（含 `9bc97a5` 规划、`cb4b59d` 写回记录与样例、`1943c5d` 文档），基线 `0cdc48b` 已包含我方 `test-zk@9403bd3`，将 `test-zk` 快进到 `1943c5d`。
- 逐项核对：`write_gpr(rd, value)` 在 `rd==0` 时直接返回（写 r0 不记录、不改寄存器）；其余先 `reg_w(rd)=value` 再 `fprintf("%08x %02x %08x\n", cpu.pc, rd, value)` 并 `fflush`，记录的是执行前虚拟 PC（`exec` 不改 `cpu.pc`，循环末尾统一 +4，分支/Store/trap 均不经过 `write_gpr`）。12 条写 GPR 指令（or/add.w/xor/srl.w/ori/andi/addi.w/slti/ld.w/ld.b/lu12i.w/pcaddu12i）全部改走该函数，无遗漏；`ld.w/ld.b` 目标为 r0 时仍先完成访存检查，符合预期。`golden_trace.txt` 在 `restart()` 后、`ui_mainloop()` 前以 `"w"` 打开，EOF 正常关闭；打开失败返回 1，`fprintf/fflush` 失败 `perror` 后 `exit(EXIT_FAILURE)`，关闭失败返回 1。`.gitignore` 与 `make clean` 均覆盖生成文件。
- 发现遗漏：吴林锦 12-22 的审核提交 `434b1f4`（`rand3.S` 结果 [10] 改 `-5 < -4` 真正检测 r0 保护、结果 [3] 注释修正、`3r-type.c` `op_src2->imm` 改 `->reg`、devlog 12-22 条）只在 `rev-wlj`，未进 `main`/`dev-wlj`。已 `git cherry-pick 434b1f4` 到 `test-zk`（`6d092f2`，保留原作者），补上该弱用例修复。
- VM 实测：`make -B` `-Wall -Werror` 零警告；`golden_trace_cli.py` 5 组全过（连续/单步/监视点续跑 15 行逐字节一致、提前 EOF 只留 2 行、重启清空、调试命令不产生记录、打开/写入失败返回非零）；`random3_cli` 31 个结果字与 bgeu 两端、`core14_cli` 6 组、`review_cli` 5 组、`watchpoint_cli` 8 组、`memory_review_cli` 3 组、`convert_regression` 13 组、UBSan `expr_regression` 31 项、`watchpoint_regression` 243 项全过。
- 遗留：可选 GUI（5 分）、表达式位运算与一元 `*` 解引用、完整 CSR/ALE 异常模型；Golden Trace 尚未与实验四 testbench 联跑。`main` 仍停在 `0cdc48b`（未含本次 Golden Trace 与 12-22 审核修复），本次只推 `test-zk` 与标签。

### 2026-12-24 · 朱凯补全表达式求值（位运算/比较/移位/取模/一元 * 解引用）（tag v0.9-expr）

- 无图形界面版本（`test-zk`）补齐表达式求值的剩余能力：新增 `& | ^ ~ << >> %` 与无符号关系运算符 `< <= > >=`，补齐 C 语言优先级层次（`||` < `&&` < `|` < `^` < `&` < `== !=` < `< <= > >=` < `<< >>` < `+ -` < `* / %`），全部左结合；移位量取低 5 位（`v2 & 31`），避免 C 未定义行为，与 LA32 移位语义一致。
- 实现选做任务 2 指针解引用：`*expr` 一元运算符，按表达式位置区分乘法与解引用（位于表达式首、`(` 或一元/二元运算符之后为解引用）；地址先 `& 0x7FFFFFFF` 取物理地址，再 `mem_read(phys, 4)` 读一个 32 位字，跨 burst 边界与越界前先检查并报 `cannot dereference ...`（不触发框架 Assert）；短路分支中的解引用只解析不访存。
- `p`、`x`、`w` 命令共用 `expr()`，因此 `p *0x80400100`、`x 4 *$sp`、`w *0x80400100`（监视内存字变化）自动可用；监视点每步重算表达式的既有机制不变。
- 测试：`tests/expr_regression.c` 由 31 项扩到 63 项（位运算/移位/取模/关系/优先级/解引用/越界/短路，UBSan 零失败）；新增 `tests/expr_ext_cli.py` 3 组：CLI 下位运算优先级、`p *0x80000000` 与 `x 1 0x80000000` 结果一致且越界拒绝、`w *0x80400100` 在 `mem.S` 的 `st.w` 后触发（Old=0，New=0x12345678，PC 0x80000010）。
- VM 实测：`make -B` `-Wall -Werror` 零警告；`expr_ext_cli` 3 组、`watchpoint_cli` 8 组、`golden_trace_cli` 5 组、`core14_cli` 6 组、`review_cli` 5 组、`random3_cli` 2 组、`memory_review_cli` 3 组、`convert_regression` 13 组全过；UBSan `expr_regression` 63 项、`watchpoint_regression` 243 项零失败。注意 `expr.c` 现已调用 `mem_read`，单独编译 `watchpoint_regression` 等接口回归时需一并链接 `memory.c`、`dram.c`。
- 遗留：可选图形界面（另建 `gui-zk` 分支实现，`test-zk` 保持无 GUI）、完整 CSR/ALE 异常模型；`main` 仍冻结在 `0cdc48b`。

### 2026-12-24 · 朱凯新增图形界面分支 gui-zk（GTK3，无 GUI 版仍在 test-zk）（tag v1.0-gui）

- 分支：`gui-zk` 从 `test-zk@1551146` 拉出，保留全部无 GUI 功能和测试；`test-zk` 保持无图形界面完整版不变。界面依赖 GTK3（VM 安装 `libgtk-3-dev pkg-config`，另装 `xvfb xdotool imagemagick fonts-wqy-zenhei` 用于无显示验收）。
- 新增 `temu/src/gui/gui.c`（GTK3 前端，约 780 行），链接全部核心模块，仅排除 `main.c` 与 `monitor/ui.c`：
  - 工具栏：单步 (si)、继续运行 (c)、复位 (restart)；复位清空内存/寄存器、重新载入 inst.bin/data.bin、清空 golden_trace.txt 并按原表达式恢复监视点。
  - 寄存器表：`$pc` + `$r0..$r31`（名称/十六进制/十进制）每步刷新。
  - 内存查看：起始地址走 `expr()` 支持表达式，1..256 个 4 字节字，越界拒绝。
  - 监视点：按表达式添加、列表显示编号/状态/值/表达式、选中删除；`do_execute` 前后快照对比，触发时日志输出 Old/New 并暂停，表达式失效显示“已停用”。
  - 表达式求值：直接调用 `expr()`，与新补全的位运算/比较/移位/一元 `*` 解引用一致。
  - Golden Trace：每次刷新读取 `golden_trace.txt` 显示；底部运行日志同步记录单步 PC、指令汇编、陷阱与监视点事件。
  - 隐藏验收模式 `--selftest`：在 Xvfb 下自动执行 18 项检查（初始状态、4 次单步 logic.S 结果、继续到 GOOD TRAP、复位清空、GUI 添加/触发/删除监视点、Trace 显示、表达式 0xF0&0x3C、内存查看 4 字、`*0x80000000` 解引用与内存表一致）。
- 其它改动：`monitor/watchpoint.h/.c` 增加只读访问器 `watchpoint_head()` 供 GUI 遍历活动监视点；`Makefile` 增加 `gui` / `run-gui` 目标（pkg-config 取 GTK3 编译与链接参数），默认 `make` 仍构建命令行版 `build/temu`；`README.md` 第 4 节写图形界面安装、构建、功能与测试；新增 `tests/gui_cli.py` 封装 Xvfb 自测。
- 验证（VM Ubuntu 22.04 / gcc 11.4 / GTK 3.24.33）：`make -B gui` 与 `make -B build/temu` 在 `-Wall -Werror` 下零警告；`tests/gui_cli.py` PASS（18 项）；Xvfb 截图确认中文界面布局正常；CLI 回归 `watchpoint_cli` 8 组、`core14_cli` 6 组、`golden_trace_cli` 5 组通过。
- 本地目录：老目录 `C:/D/下载/实验/数字设计/TEMU` 保持 `test-zk`（无 GUI）；在上一级新建 `C:/D/下载/实验/数字设计/TEMU-gui`（git worktree 对应 `gui-zk`）为图形界面版本。`main` 仍冻结在 `0cdc48b`。

### 2026-12-24 · 吴林锦修复 trap 显示和镜像加载（rev-wlj）

- 旧版执行 trap 时会在单步和 log.txt 中复用上一条指令的文本。现在明确写入 `trap`，保留原有结束状态和提示。
- 按课件第 11 页对 inst.bin 和 data.bin 分别限制为 64 KiB。使用有上限的临时缓冲区，读取后关闭文件，校验通过才复制到对应段。空数据段允许，空指令段、超限、打开、读取或关闭失败均报错退出。
- `python3 tests/review_cli.py` 增加边界回归。两段恰好满 64 KiB 时分别验证末字，任一段超出一字节时拒绝启动。文件描述符上限为 5 时旧版无法打开 data.bin，修复后正常。另检查空数据、空指令、缺失镜像和七份汇编的日志末行。
- 分支自身 8 套、临时合入 #8 后 9 套回归均通过。为避免 WSL 捕获预期的断言退出导致超时，仅在本地运行 core14_cli 和 memory_review_cli 时调整测试子进程的核心转储限制，保留 45 秒超时和全部断言。七份汇编共执行 331 条指令，寄存器和写入内存与参考结果相符，组合版 191 条 Golden Trace 一致。

### 2026-12-26 · 最终提交版：合并 rev-wlj 修复到 GUI 版（final-zk，tag v1.1-final）

- 以 `gui-zk@6ef5712`（`test-zk@1551146` + GTK3 图形界面）为基线，合并 `origin/rev-wlj@ac096bd`（吴林锦 trap 反汇编显示与 inst.bin/data.bin 各 64 KiB 校验），合并提交 `be41b39`；仅 `docs/devlog.md` 一处冲突，保留双方记录。新建分支 `final-zk` 作为最终提交版，打附注标签 `v1.1-final`。
- 最终版包含：17 条 LoongArch32 指令（必做 14 条 + 第 25 组 `slti`/`srl.w`/`bgeu`）、单步/寄存器/内存扫描、表达式求值（位运算/比较/移位/取模/一元 `*` 内存解引用）、监视点、Golden Trace、GTK3 图形界面（`make gui`）；`main` 仍冻结在 `0cdc48b`。
- 全面复测（Vagrant VM `temu-dev`，`TEMU-gui` 经 VirtualBox 临时共享目录挂载到 `/temu-gui`）：
  - 构建：`make -B gui`、`make -B build/temu`、默认 `make` 均 0 警告 0 错误。
  - `tests/` 下 9 套自动化全部通过：`review_cli`、`golden_trace_cli`、`random3_cli`、`core14_cli`、`watchpoint_cli`、`memory_review_cli`、`convert_regression`、`expr_ext_cli`、`gui_cli`（18 项）。
  - UBSan：`expr_regression` 63 项 0 失败；`watchpoint_regression` 243 项 0 失败。
  - 深度测试 19/19 通过：64 KiB 镜像与 fd 上限、trap 首条/逐条前驱显示、`slti` 边界、300 组随机 ALU 差分、200 组随机分支差分、12 条写 GPR 指令 Golden Trace 逐行核对、500 条随机表达式与 Python 参考一致、监视点运行中失效等。
  - 图形界面真实交互（Xvfb + xdotool，逐张截图核对）：单步/继续到 GOOD TRAP/复位、寄存器与内存查看（`wlj_review_mem` 8 个结果字与期望一致）、`*0x80010200` 内存监视点运行中自动暂停并继续到 trap、表达式 `0x8000 >> 3 ^ *0x80000000 = 0x15009004` 与 `1/0` 报错、Golden Trace 视图、32 个监视点池满拒绝、监视点运行中失效停用、`golden_trace.txt` 不可写时复位失败提示及恢复后可复位，全部符合预期。
  - 合并后缺失 `inst.bin`/`data.bin` 或 `inst.bin` 为目录时 GUI 干净报错退出（rc=1，旧版为断言中止）；仅只读目录导致 `log.txt` 无法打开时仍触发框架 `init_log` 断言（与 CLI 相同）。
- 遗留：完整 CSR/ALE 异常模型；Golden Trace 未与实验四 testbench 联跑；GUI 无独立反汇编视图与 ELF 直接加载；trap 后状态栏 `$pc` 显示 trap 地址 +4（框架 `cpu_exec` 统一 `+4` 的既有行为）。

### 2026-12-29 · 实验四 R1 · 吴林锦开发，待朱凯审核

- 第 25 组选定 LA32 五级流水线。按 [八轮计划](lab4/开发计划.md) 从实验三最终版 `cb99f39` 开始，在 CPU/Mcpu 验证复位到首笔有效写回。
- 组合 ROM 使用当前 PC，修正首拍提前取到 0x80000004 的问题。去掉 r4 的示例初值，同步释放复位，对齐顶层端口及调试输出，支持 ori 和 andi。同步 ROM 的相对路径、Vivado IP 元数据与初始化内容，避免默认工程沿用旧镜像。
- [复测方法](../CPU/Mcpu/tests/README.md) 包含 TEMU 与 Vivado 2018.3 两条路径。wlj_r1.S 在 TEMU 的 0x80000020 命中 GOOD TRAP。默认工程行为仿真得到 7 笔写回。自动测试运行两次完整启动，中间插入一次未到写回就复位的启动，两份写回序列分别匹配参考。单独恢复旧取指模块时测试按预期在第一个地址报错。
- `synth_design -top Loongarch32_Lite -part xc7z020clg400-1 -mode out_of_context` 完成，0 个错误，0 个严重警告。72 条普通警告均为暂未使用的 id_pc_i、rd2、mem_aluop_i 端口位。此结果限于首轮 CPU 核，不包含 SoC 布线、时序或实板验收。
- 下轮朱凯开发其余运算指令与前推，吴林锦测试。

### 2027-01-01 · 实验四 R1 复测通过（朱凯）

- 目标：复测吴林锦 R1 提交 `65eeeba`（LA32 五级流水线复位→取指→写回），判断是否需要修正。
- 实际完成：`lab4` 快进合并 `origin/dev-wlj@65eeeba` 并推送；本地 `实验四\代码` 作为 `lab4` 的 worktree。复测未发现缺陷，代码零改动，仅追加复测记录。
- 验证：本机 Vivado 2018.3 batch 在全新英文短路径临时目录运行 `CPU/Mcpu/tests/run_r1.tcl`，输出 `R1 PASS: two TEMU traces match, interrupted boot flushed`；`r1.trace` 为两次完整启动各 7 笔写回（均等于 `wlj_r1.expected`）+ 中间一次中断启动无残留写回 + `DONE`。另按 `wlj_r1.S` 手算 7 笔写回一致。详见 [R1 复测记录](lab4/R1复测记录.md)。
- 遗留：R1 仅覆盖 `ori`/`andi` 与基础通路；`top.v` 改为 debug-only 端口，R5 上板前需恢复 UART 端口并处理 `debug_wb_*`。
- 下一步（R2）：朱凯补其余运算/立即数指令与前推，吴林锦写 T1/T2。

### 2027-01-01 · 分支更名 lab4-zk 并验证远端推送

- 目标：将实验四集成分支由 `lab4` 更名为 `lab4-zk`，确认远端该分支可正常接收推送。
- 实际完成：本地分支更名并把上游切到 `origin/lab4-zk`；远端新建 `refs/heads/lab4-zk`（沿用 `988a7cc`）并删除旧 `refs/heads/lab4`，`lab4-r01` 标签保留。本条追加仅为推送记录，RTL 代码零改动。
- 验证：本机代理对 `github.com:443` 的 git 通道返回 502/Empty reply（直连超时），同一代理下 GitHub REST API 可达；按团队约定走 Git Data API 推送本提交与附注标签 `lab4-r02`，随后核对 `refs/heads/lab4-zk` 与 `refs/tags/lab4-r02^{}` 均指向本提交，旧 `refs/heads/lab4` 为 404。
- 遗留：无。后续 R2 起继续在该分支推送。

### 2027-01-02 · 实验四 ALU · 吴林锦开发，待朱凯审核

- 从 `lab4-zk@ba95a78` 开发。沿用实验一 `fulladder.sv`、`rca.sv` 和 `alu.sv`，接入 Vivado 工程及五级流水线。保留 ori、andi，新增 add.w、addi.w、or、xor、lu12i.w、pcaddu12i、slti、srl.w。两路源寄存器独立前推，按 EX、MEM、WB 顺序选取最近的有效结果。
- [复测命令、汇编与波形观察点](../CPU/Mcpu/tests/alu/README.md)。实验一 118 组向量全部通过。Vivado 2018.3 运行原 R1 启动和中途复位回归通过。T1、T2 分别执行 30、31 条，29、30 笔有效写回与 TEMU 逐笔一致。交叉编译重建的指令、数据 COE 均一致。
- 另在临时目录用固定种子 20270102 生成 4096 条混合指令，独立 Python 模型、TEMU、XSim 的 3848 笔写回一致。临时改错 T1 第三笔参考值后，测试台在第 6 拍定位到 `0x80000008` 的 r5 差异。
- `xc7z020clg400-1` CPU 核单独综合 0 错误、0 严重警告，8 个普通综合警告来自尚未使用的 `mem_aluop_i`。未做整机布线或实板验收。后续接 RAM 和分支时要检查 Load-use 暂停和错误路径冲刷，UART 仍由朱凯开发。

### 2027-01-02 · R2 ALU 审核复测通过（朱凯）

- 目标：复核吴林锦 `dev-wlj@c6ddfc5`（接入实验一 ALU、10 条运算/立即数指令、双源前推、T1/T2）。
- 实际完成：`lab4-zk` 快进合入 `c6ddfc5`（`ba95a78..c6ddfc5`）；**未修改任何 RTL/测试代码**，仅新增复测记录 `docs/lab4/R2_ALU复测记录.md` 并追加本条 devlog。
- 验证：本机 Vivado 2018.3 在全新英文短路径临时目录运行 `CPU/Mcpu/tests/alu/run_alu.ps1`：实验一向量 `ALL TESTS PASSED (118/118)`；`t1` `ALU PASS: 30 instructions, 29 TEMU writes`；`t2` `ALU PASS: 31 instructions, 30 TEMU writes`；两份 trace 与 `expected` 数值逐行一致。运行原 `run_r1.tcl`：`R1 PASS: two TEMU traces match, interrupted boot flushed`。另用独立 Python 解释器直接读 `t1/t2_inst.coe`、按 LA32 语义重算写回，与 expected 逐行一致（31 字/29 笔、32 字/30 笔）。本机未复跑 `check_temu.sh`（需 Linux/VM 与交叉工具链）。
- 遗留：前推 MEM 路径在 R3 加入 Load 后须处理 load-use 暂停且不能前推 EX 阶段算出的地址；EX→ID 组合前推路径留待 R6 综合关注时序；`top.v` 仍为 debug-only 端口，R5/R6 处理。
- 下一步（R3）：吴林锦接 RAM、补 4 条访存与 3 条分支，朱凯准备 T3/T4 审核。

### 2027-01-02 · 补跑 check_temu.sh 并确认通过（朱凯）

- 目标：在虚拟机环境补跑 `CPU/Mcpu/tests/alu/check_temu.sh`，确认 TEMU 与 `loongarch_sc` 重编译、T1/T2 重汇编、模拟器运行、trace/COE 比对全链路可执行。
- 实际完成：仅更新 `docs/lab4/R2_ALU复测记录.md` 与本次 devlog，RTL 及测试代码零改动。宿主工作树为 CRLF（`core.autocrlf=true`），脚本在 LF 下才能正确执行；从 git 对象导出纯 LF 临时副本经 `temu-dev` 虚拟机共享目录运行脚本。
- 验证：`bash .../check_temu.sh` 退出码 0；T1 `PASS t1: 29 writebacks and both COEs`（`HIT GOOD TRAP at $pc = 0x80000078`），T2 `PASS t2: 30 writebacks and both COEs`（`HIT GOOD TRAP at $pc = 0x8000007c`）；`t1/t2.trace` 与 expected 一致，`t1/t2_inst.coe`、`t1/t2_data.coe` 与仓库内 COE 一致。
- 遗留：无。后续 R3 起继续。
