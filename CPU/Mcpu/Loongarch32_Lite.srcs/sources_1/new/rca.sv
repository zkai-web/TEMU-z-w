`timescale 1ns / 1ps

//============================================================
// 32 位行波进位加法器 (Ripple-Carry Adder)
// 依据：实验手册 图1-2 —— N 个全加器串联，每级 Cout 即下一级 Cin
//
//   S = A + B + Cin
//
// 关键：本模块是整个 ALU 中"唯一"的加法器。
//       加法与减法共用它：
//         加法：A + B        -> Cin = 0,  B 直接送入
//         减法：A + ~B + 1   -> Cin = 1,  B 取反后送入（补码加法）
//============================================================
module rca #(
    parameter WIDTH = 32
)(
    input  wire [WIDTH-1:0] A,
    input  wire [WIDTH-1:0] B,
    input  wire              Cin,
    output wire [WIDTH-1:0] S,
    output wire              Cout
);

    // 各级进位链：carry[0] 为外部 Cin，carry[WIDTH] 为最终 Cout
    wire [WIDTH:0] carry;

    assign carry[0] = Cin;

    // 行波进位：第 i 级全加器的 Cout 接第 i+1 级的 Cin
    genvar i;
    generate
        for (i = 0; i < WIDTH; i = i + 1) begin : gen_ripple
            fulladder u_fulladder (
                .A   (A[i]),
                .B   (B[i]),
                .Cin (carry[i]),
                .S   (S[i]),
                .Cout(carry[i+1])
            );
        end
    endgenerate

    assign Cout = carry[WIDTH];

endmodule
