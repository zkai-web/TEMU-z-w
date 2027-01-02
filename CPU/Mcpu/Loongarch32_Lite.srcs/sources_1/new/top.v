`timescale 1ns / 1ps
module top(
    input  wire        clk,
    input  wire        resetn,
    output wire [31:0] debug_wb_pc,
    output wire        debug_wb_rf_wen,
    output wire [4:0]  debug_wb_rf_wnum,
    output wire [31:0] debug_wb_rf_wdata
);
    Loongarch32_Lite_FullSyS system_i(
        .sys_clk(clk),
        .sys_rst_n(resetn),
        .debug_wb_pc(debug_wb_pc),
        .debug_wb_rf_wen(debug_wb_rf_wen),
        .debug_wb_rf_wnum(debug_wb_rf_wnum),
        .debug_wb_rf_wdata(debug_wb_rf_wdata)
    );
endmodule
