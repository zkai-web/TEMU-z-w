`timescale 1ns / 1ps

module tb_r1;
    logic clk = 0;
    logic resetn = 0;
    always #5 clk = ~clk;

    wire [31:0] pc, value;
    wire [4:0] rd;
    wire wen;
    top dut(.clk(clk), .resetn(resetn), .debug_wb_pc(pc),
            .debug_wb_rf_wen(wen), .debug_wb_rf_wnum(rd),
            .debug_wb_rf_wdata(value));

    wire cpu_clk = dut.system_i.cpu_clk;
    wire cpu_rst_n = dut.system_i.cpu_rst_n;
    wire [31:0] fetch_pc = dut.system_i.iaddr;
    integer trace;
    integer boot, cycle, i;

    initial begin
        trace = $fopen("r1.trace", "w");
        if (!trace) $fatal(1, "Cannot create r1.trace");

        // Interrupt boot 2 with two instructions in flight, before either can retire.
        for (boot = 1; boot <= 3; boot = boot + 1) begin
            resetn = 0;
            repeat (20) @(negedge clk);
            resetn = 1;
            wait (cpu_rst_n === 1'b1);
            for (cycle = 0; cycle < (boot == 2 ? 2 : 16); cycle = cycle + 1) begin
                @(posedge cpu_clk);
                if (cpu_rst_n !== 1'b1 || fetch_pc !== 32'h80000000 + 4*cycle)
                    $fatal(1, "Unexpected fetch on boot %0d cycle %0d: %h", boot, cycle, fetch_pc);
                if (cycle == 0) begin
                    if (dut.system_i.inst !== 32'h8468a903)
                        $fatal(1, "Expected first ROM word 8468a903, got %h", dut.system_i.inst);
                    for (i = 0; i < 32; i = i + 1)
                        if (dut.system_i.Loongarch32_Lite0.regfile0.regs[i] !== 0)
                            $fatal(1, "Register r%0d not reset", i);
                end

                if (cycle == 1 && dut.system_i.Loongarch32_Lite0.id_stage0.inst !== 32'h03a96884)
                    $fatal(1, "First decoded instruction does not match the LA32 binary");

                // The four stage registers delay the write port by four clocks.
                // The second instruction targets r0. The TEMU trap never writes.
                if (wen !== (cycle >= 4 && cycle <= 11 && cycle != 5))
                    $fatal(1, "Wrong write enable on boot %0d cycle %0d: %b", boot, cycle, wen);
                if (wen) begin
                    $fdisplay(trace, "%08h %02h %08h", pc, rd, value);
                    $display("R1 WB %08h %02h %08h", pc, rd, value);
                end
            end
            @(negedge clk);
        end
        $fdisplay(trace, "DONE");
        $fclose(trace);
        $finish;
    end
endmodule
