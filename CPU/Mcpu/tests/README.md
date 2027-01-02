# 实验四 R1 · 五级流水线启动验证

吴林锦开发，朱凯复测。计划书见 [Markdown](../../../docs/lab4/开发计划.md) 和 [PDF](../../../docs/lab4/开发计划.pdf)。实验四的集成分支为 `lab4`，从实验三最终版 `v1.1-final` 起步。

后续 ALU、T1 和 T2 的独立验证见 [运算指令复测](alu/README.md)。

## 用 Vivado 2018.3 复测

在 Vivado 2018.3 命令行环境中进入仓库根目录，执行以下 PowerShell 命令。工作目录建议使用短英文路径。本机选择 PYNQ-Z2，器件为 `xc7z020clg400-1`。

```powershell
$script = (Resolve-Path CPU/Mcpu/tests/run_r1.tcl).Path
$run = New-Item -ItemType Directory -Path (Join-Path $env:TEMP ("la32-" + [guid]::NewGuid()))
Push-Location $run.FullName
vivado -mode batch -source $script
$code = $LASTEXITCODE
Pop-Location
if ($code -ne 0) { throw "R1 failed. Check $($run.FullName)/vivado.log" }
```

脚本在工作目录下单独复制工程、RTL 和 IP 定义，依据新 COE 重新生成 ROM，运行 `tb_r1`。通过时控制台会显示 `R1 PASS`，完整写回在输出目录的 `Loongarch32_Lite.sim/sim_1/behav/xsim/r1.trace`。请保留失败时的首个错误及波形。

也可直接打开 `CPU/Mcpu/Loongarch32_Lite.xpr`，运行默认行为仿真至 3.5 µs。默认测试台打印一次启动的 7 条记录，自动复测脚本另外检查中途复位和重启。

## 用实验三的 TEMU 重新生成参考

在配置了 LA32 交叉工具链的 Linux 或 WSL 下，从干净仓库根目录执行。使用独立目录运行可避免覆盖原有 TEMU 镜像和 Trace。若工具链未加入 PATH，请先设置 `CROSS_COMPILE` 为完整工具前缀。

```sh
set -eu
cd TEMU
make -C loongarch_sc USER_PROGRAM=wlj_r1
printf 'c\nq\n' | make run USER_PROGRAM=wlj_r1
diff -u ../CPU/Mcpu/tests/wlj_r1_inst.coe loongarch_sc/build/wlj_r1_inst.coe
diff -u ../CPU/Mcpu/tests/wlj_r1.expected golden_trace.txt
```

两次 diff 均应无输出。TEMU 在 `0x80000020` 命中 GOOD TRAP。该字只用于结束软件参考程序，硬件测试台按时钟和写回数结束测试。

## 首轮验收与复现要点

- 时钟 IP 将 100 MHz 输入转换为 50 MHz。失锁时拉低 CPU 复位，锁定后用两级寄存器同步释放。复位后 32 个寄存器为零。
- 组合 ROM 使用当前 PC，首个地址为 `0x80000000`。镜像首字 `8468a903` 经字节序转换后译码为 `03a96884`，即 `ori $a0, $a0, 0xa5a`。首条指令经过四个级间寄存器后向 r4 写入 `0x00000a5a`。
- [启动程序](../../../TEMU/loongarch_sc/src/wlj_r1.S) 覆盖 ori、andi、写 r0、零扩展、写回后的寄存器读取与重复写入。每次完整启动的 7 条写回按 PC、寄存器号、值逐行对照 [TEMU 参考](wlj_r1.expected)。第 2 次启动取两条指令即复位，检查第 3 次启动没有遗留写回。
- 本轮仅验证基础通路。汇编主动避开需要前推的紧邻依赖，不占 T1–T5 的名额。第 2 轮由朱凯补齐 10 条运算类指令中的另外 8 条以及前推，吴林锦准备 T1、T2。访存、分支和 SoC 按后续排期实现。

## 给后续 SoC 联调的记录

已离线比对魏继增老师班级综合测试包的 Level2 指令镜像与反汇编，759 个 32 位字一致。第一条是 `0x58002000`。该程序使用 `0x80400000` 附近的 RAM，和课件的 `0x80010000` 数据段地址有差异。第 25 组数据镜像偏移 `0x404` 和 `0x408` 按小端还原为 `0x00000824`、`0xfeed0824`。集成时验证地址映射，本轮尚未在硬件上执行该程序。
