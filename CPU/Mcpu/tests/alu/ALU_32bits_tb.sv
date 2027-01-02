`timescale 1ns / 1ps

//============================================================
// ALU_32bits 自动化行为仿真测试平台
// 依据：实验手册 五.5 —— "对所实现的32 位ALU 单元进行行为仿真
//                        （仅对 alu.sv 文件进行仿真即可）"
//       "仿真过程中必须采用自动化测试的方法"
//
// 测试向量存放于 alu_test_vectors.txt，格式（每行一条）：
//     <aluop> <A_hex> <B_hex> <expected_alures_hex> <expected_ZF> <expected_OF>
//   aluop 为 1 位十六进制（0~F 对应 4'b0000~4'b1111）
//   A/B/alures 为 8 位十六进制（32 位）
//   ZF/OF 为 1 位十六进制
//   以 '#' 开头的行视为注释，跳过
//
// 测试向量由 Python 参考模型（golden model）离线生成，
// 与被测模块相互独立，因此本测试台结论可信。
//
// 说明：手册提示 "读取文件时，如果不使用绝对路径，请将存放测试向量的
//       文本文件拷贝到 工程路径/ALU_32bits.sim/sim_1/behave/xsim 目录下"。
//       本测试台用 $fgets 逐行读取（对注释行、空白行、空行均健壮），
//       优先使用 +VEC_FILE=<绝对路径>，否则回退到 xsim 工作目录下的
//       alu_test_vectors.txt。
//============================================================

module ALU_32bits_tb;

    //------------------------------------------------------------
    // 被测模块（手册：仅仿真 alu.sv）
    //------------------------------------------------------------
    reg  [31:0] A;
    reg  [31:0] B;
    reg  [3:0]  aluop;
    wire [31:0] alures;
    wire        ZF;
    wire        OF;

    alu U_ALU (
        .A      (A),
        .B      (B),
        .aluop  (aluop),
        .alures (alures),
        .ZF     (ZF),
        .OF     (OF)
    );

    //------------------------------------------------------------
    // 自动化测试变量
    //------------------------------------------------------------
    integer fd;
    integer scan_rc;
    integer vec_index;
    integer pass_cnt;
    integer fail_cnt;
    integer guard;          // 防止异常情况下死循环

    reg [3:0]  vec_aluop;
    reg [31:0] vec_A;
    reg [31:0] vec_B;
    reg [31:0] exp_alures;
    reg [7:0]  exp_zf;
    reg [7:0]  exp_of;

    reg [1023:0] vec_file;
    reg [8*256-1:0] line_buf;

    //------------------------------------------------------------
    // 读取测试向量并逐条比对
    //   注：注释行/空行由 $sscanf 返回值自动跳过（返回不足 6 项即丢弃），
    //       因此不需要 string 类型的 len()/substr() 方法
    //------------------------------------------------------------
    initial begin
        if (!$value$plusargs("VEC_FILE=%s", vec_file)) begin
            vec_file = "alu_test_vectors.txt";
        end

        fd = $fopen(vec_file, "r");
        if (fd == 0) begin
            $display("==========================================================");
            $display("[FATAL] 无法打开测试向量文件: %0s", vec_file);
            $display("        请把 alu_test_vectors.txt 拷贝到 xsim 工作目录,");
            $display("        或用 +VEC_FILE=<绝对路径> 指定。");
            $display("==========================================================");
            $finish;
        end

        pass_cnt   = 0;
        fail_cnt   = 0;
        vec_index  = 0;
        guard      = 0;

        $display("==========================================================");
        $display("  ALU_32bits 自动化行为仿真");
        $display("  测试向量文件: %0s", vec_file);
        $display("==========================================================");

        // 逐行读取
        while (!$feof(fd) && guard < 100000) begin
            guard = guard + 1;
            line_buf = {8*256{1'b0}};
            if ($fgets(line_buf, fd) == 0) begin
                // 读到文件尾
            end
            else begin
                scan_rc = $sscanf(line_buf, "%h %h %h %h %h %h",
                                  vec_aluop, vec_A, vec_B, exp_alures, exp_zf, exp_of);
                if (scan_rc == 6) begin
                    vec_index = vec_index + 1;
                    drive_and_check(vec_aluop, vec_A, vec_B,
                                    exp_alures, exp_zf[0], exp_of[0]);
                end
                else begin
                    $display("[SKIP] 非数据行（注释/空行）");
                end
            end
        end

        $fclose(fd);

        $display("----------------------------------------------------------");
        $display("  测试向量总数: %0d", vec_index);
        $display("  通过: %0d", pass_cnt);
        $display("  失败: %0d", fail_cnt);
        $display("----------------------------------------------------------");
        if (fail_cnt == 0 && vec_index > 0) begin
            $display("  RESULT: ALL TESTS PASSED  (%0d/%0d)", pass_cnt, vec_index);
        end
        else begin
            $display("  RESULT: FAILED  (pass=%0d fail=%0d)", pass_cnt, fail_cnt);
        end
        $display("==========================================================");
        $finish;
    end

    //------------------------------------------------------------
    // 施加激励并比对结果
    //------------------------------------------------------------
    task drive_and_check(
        input [3:0]  t_aluop,
        input [31:0] t_A,
        input [31:0] t_B,
        input [31:0] t_exp_res,
        input        t_exp_zf,
        input        t_exp_of
    );
        begin
            // 组合逻辑，赋值后等待一个时间单位让 always_comb 稳定
            aluop = t_aluop;
            A     = t_A;
            B     = t_B;
            #1;

            if ((alures === t_exp_res) && (ZF === t_exp_zf) && (OF === t_exp_of)) begin
                pass_cnt = pass_cnt + 1;
                $display("[PASS] #%0d op=%h A=%h B=%h -> res=%h ZF=%b OF=%b",
                         vec_index, t_aluop, t_A, t_B, alures, ZF, OF);
            end
            else begin
                fail_cnt = fail_cnt + 1;
                $display("[FAIL] #%0d op=%h A=%h B=%h", vec_index, t_aluop, t_A, t_B);
                $display("        expected: res=%h ZF=%b OF=%b", t_exp_res, t_exp_zf, t_exp_of);
                $display("        actual  : res=%h ZF=%b OF=%b", alures, ZF, OF);
            end
        end
    endtask

    //------------------------------------------------------------
    // VCD 波形输出（供报告截图）
    //------------------------------------------------------------
    initial begin
        $dumpfile("ALU_32bits_tb.vcd");
        $dumpvars(0, ALU_32bits_tb);
    end

endmodule
