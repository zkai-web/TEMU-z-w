`timescale 1ns / 1ps

//============================================================
// 1 位全加器 (Full Adder)
// 依据：实验手册 表1-1 全加器真值表
//   Cout = A & B | A & Cin | B & Cin = AB + Cin(A+B)
//   S    = A ^ B ^ Cin
//============================================================
module fulladder(
    input  wire A,
    input  wire B,
    input  wire Cin,
    output wire S,
    output wire Cout
);

    assign S    = A ^ B ^ Cin;
    assign Cout = (A & B) | (A & Cin) | (B & Cin);

endmodule
