# 开发日志（实验三 · TEMU / LoongArch32）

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
