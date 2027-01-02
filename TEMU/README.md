# 1. TEMU工程目录介绍

· 目录结构：

	+--loongarch_sc/        	: 测试程序目录
   	|        
   	|--temu/		        	: temu源程序目录
  	|
   	|--Makefile			        : make脚本

· 目录"loongarch_sc"用于保存测试程序，并对其进行编译，包含build和src文件夹，convert.c，default.ld， Makefile文件。
目前测试程序仅支持汇编形式。

# 2. TEMU的使用步骤

· (1). 在终端进入目录”loongarch_sc“，输入“make”，编译测试程序。此时，在TEMU工程根目录下生成两个可加载的二进制文件“inst.bin”和“data.bin”，分别对应测试程序的指令段和数据段。

· (2). 在终端退回TEMU工程根目录，输入“make run”，编译temu指令集仿真器并启动。

· (3). 如果需要重新编译测试程序和temu仿真器源代码，请在TEMU工程根目录下输入“make clean”，然后重复前两步。

· (4). 如果只想编译temu仿真器源代码，请在TEMU工程根目录下输入“make clean-temu”，然后再输入“make run”即可。

# 3. Golden Trace

启动 TEMU 并成功加载镜像后，程序在当前目录新建或清空 `golden_trace.txt`。每次写入非零寄存器就记录一行并刷新。单步、继续和监视点暂停共用同一文件。保留旧结果时请在下次启动或 `make clean` 前另存。

从仓库的 `TEMU/` 目录运行以下命令。若工具链不在 PATH 中，请先把 `CROSS_COMPILE` 设为完整工具前缀（含末尾的连字符）。

```sh
make -C loongarch_sc USER_PROGRAM=wlj_trace
printf 'c\nq\n' | make run USER_PROGRAM=wlj_trace
diff -u tests/wlj_trace.expected golden_trace.txt
```

样例执行所有 17 条指令，预期在 `0x80000058` 命中 GOOD TRAP。文件共 15 行，`diff` 无输出即匹配。前四行如下。

```text
80000000 04 00000001
80000004 04 00000001
8000000c 1f 80010000
80000010 05 80001010
```

各列依次为执行该指令时的虚拟 PC、目标寄存器编号和写回值。三列均用小写十六进制，分别补足 8、2、8 位，无表头。与实验四的 `debug_wb_pc`、`debug_wb_rf_wnum`、`debug_wb_rf_wdata` 比对时，取写使能有效且目标编号非零的记录。

前两条指令向 r4 写入同一个值，各有一行。第三条指令写 r0，因此记录跳过 `80000008`。分支、Store 和 trap 不产生记录。原有调试日志仍在 `log.txt`。

在 Linux 或 WSL 中运行 `python3 tests/golden_trace_cli.py` 可自动验证三种运行方式、提前退出、重新启动和输出错误。专项脚本使用独立临时目录，保留当前目录的镜像和 Trace。

# 4. 图形界面（`gui-zk` 分支）

`gui-zk` 分支在无图形界面完整版（`test-zk`）之上提供 GTK3 图形界面。控制台版本完全保留，两个目标互不影响：`make` / `make run` 仍构建命令行版，新增 `make gui` / `make run-gui` 构建图形版 `build/temu-gui`。

```sh
sudo apt-get install -y libgtk-3-dev pkg-config
make -C loongarch_sc USER_PROGRAM=logic
make gui
./build/temu-gui logic          # 或：make run-gui USER_PROGRAM=logic
```

界面功能：

- **单步 (si) / 继续运行 (c) / 复位 (restart)**：复位会清空内存与寄存器、重新载入当前目录的 `inst.bin` / `data.bin`、清空 `golden_trace.txt`，并按原表达式恢复监视点。
- **寄存器状态**：`$pc` 与 `$r0..$r31` 十六进制/十进制实时刷新。
- **内存查看**：起始地址支持任意表达式（如 `$sp`、`0x80000000`），按 4 字节字显示。
- **监视点**：按表达式添加（如 `$a0 == 0x80400100`、`*0x80400100`），列表显示编号/状态/值/表达式，选中可删除；值变化时自动暂停并在日志中输出 Old/New。
- **表达式求值**：与控制台 `p` 使用同一求值器，支持位运算、移位、比较、取模、括号与一元 `*` 内存解引用。
- **Golden Trace**：实时查看 `golden_trace.txt` 内容。

无显示环境可运行 `python3 tests/gui_cli.py`（或 `xvfb-run -a -s "-screen 0 1280x900x24" ./build/temu-gui logic --selftest`）执行界面自测，覆盖单步、运行至 GOOD TRAP、复位、监视点添加/触发/删除、Trace 显示、表达式求值与解引用。
