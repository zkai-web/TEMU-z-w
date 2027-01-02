`timescale 1ns/1ps

// Straight-line ALU programs. Feed the same byte order as the Vivado ROM.
module tb_alu;
    logic clk = 0, resetn = 0;
    always #10 clk = ~clk;

    logic [31:0] rom [0:16383];
    wire [31:0] addr, wb_pc, value;
    wire [4:0] rd;
    wire wen;
    integer words = 0;
    wire [31:0] inst = (addr[15:2] < words + 2) ? rom[addr[15:2]] : 32'b0;
    Loongarch32_Lite dut(
        .cpu_clk_50M(clk), .cpu_rst_n(resetn), .iaddr(addr), .inst(inst),
        .debug_wb_pc(wb_pc), .debug_wb_rf_wen(wen),
        .debug_wb_rf_wnum(rd), .debug_wb_rf_wdata(value)
    );

    integer image, reference, trace, cycle, writes;
    reg [1023:0] line;
    reg [31:0] word_in, expected_pc, expected_rd, expected_value;
    reg should_write;
    initial begin
        image = $fopen("inst.coe", "r");
        reference = $fopen("expected.txt", "r");
        trace = $fopen("wb.trace", "w");
        if (!image || !reference || !trace) $fatal(1, "Cannot open ALU test files");
        repeat (2) if (!$fgets(line, image)) $fatal(1, "Missing COE header");
        while ($fgets(line, image)) begin
            if ($sscanf(line, "%h", word_in) != 1 || words >= 16382)
                $fatal(1, "Invalid COE word at index %0d", words);
            rom[words] = word_in;
            words = words + 1;
        end
        $fclose(image);
        if (words < 21 || rom[words-1] !== 32'h00000080)
            $fatal(1, "Expected at least 20 ALU instructions and the TEMU end marker");

        // Neighbours of lu12i.w and pcaddu12i with bit 25 set must not write.
        rom[words]   = 32'h04000016;
        rom[words+1] = 32'h0400001e;
        $dumpfile("forwarding.vcd");
        $dumpvars(1, dut);
        repeat (4) @(negedge clk);
        resetn = 1;
        writes = 0;
        for (cycle = 0; cycle < words + 7; cycle = cycle + 1) begin
            @(posedge clk);
            if (addr !== 32'h80000000 + 4*cycle || dut.regfile0.regs[0] !== 0)
                $fatal(1, "Fetch PC or r0 mismatch at cycle %0d", cycle);
            // IF to WB takes four edges. In the raw COE, rd is bits 28:24.
            should_write = 0;
            if (cycle >= 4 && cycle-4 < words-1)
                should_write = (rom[cycle-4][28:24] != 0);
            if (wen !== should_write)
                $fatal(1, "Cycle %0d: write enable expected %b got %b", cycle, should_write, wen);
            if (wen) begin
                if ($fscanf(reference, "%h %h %h", expected_pc, expected_rd, expected_value) != 3)
                    $fatal(1, "Extra writeback at cycle %0d", cycle);
                $fdisplay(trace, "%08h %02h %08h", wb_pc, rd, value);
                if (wb_pc !== expected_pc || rd !== expected_rd || value !== expected_value)
                    $fatal(1, "Cycle %0d: expected %h r%0d %h got %h r%0d %h",
                        cycle, expected_pc, expected_rd, expected_value, wb_pc, rd, value);
                writes = writes + 1;
            end
        end
        if ($fscanf(reference, "%h", expected_pc) == 1)
            $fatal(1, "Missing writeback at PC %h", expected_pc);
        $fclose(reference);
        $fclose(trace);
        $display("ALU PASS: %0d instructions, %0d TEMU writes", words-1, writes);
        $finish;
    end
endmodule
