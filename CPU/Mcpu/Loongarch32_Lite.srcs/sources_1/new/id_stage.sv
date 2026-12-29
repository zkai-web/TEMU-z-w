`include "defines.v"

module id_stage(

    // 从取指阶段获得的PC值
    input  wire [`INST_ADDR_BUS]    id_pc_i,
    input  wire [`INST_ADDR_BUS]    id_debug_wb_pc,  // 供调试使用的PC值，上板测试时务必删除该信号
    
    // 从指令存储器读出的指令字
    input  wire [`INST_BUS     ]    id_inst_i,
    
    // 从通用寄存器堆读出的数据 
    input  wire [`REG_BUS      ]    rd1,
    input  wire [`REG_BUS      ]    rd2,         
    
    // 送至执行阶段的译码信息
    output wire [`ALUTYPE_BUS  ]    id_alutype_o,
    output wire [`ALUOP_BUS    ]    id_aluop_o,
    output wire [`REG_ADDR_BUS ]    id_wa_o,
    output wire                     id_wreg_o,

    // 送至执行阶段的源操作数1、源操作数2
    output wire [`REG_BUS      ]    id_src1_o,
    output wire [`REG_BUS      ]    id_src2_o,
    
    // 送至读通用寄存器堆端口地址
    output wire [`REG_ADDR_BUS ]    ra1,
    output wire [`REG_ADDR_BUS ]    ra2,
    
    output       [`INST_ADDR_BUS] 	debug_wb_pc  // 供调试使用的PC值，上板测试时务必删除该信号
    );
    
    // 根据小端模式组织指令字
    wire [`INST_BUS     ]    inst;
    assign inst = {id_inst_i[7:0], id_inst_i[15:8], id_inst_i[23:16], id_inst_i[31:24]};
    
    // 提取指令字中各个字段的信息
    wire [9:0] op = inst[31:22];
    wire [4:0] rd = inst[4:0];
    wire [4:0] rj = inst[9:5];
    wire inst_andi = (op == 10'h00d);
    wire inst_ori  = (op == 10'h00e);
    wire logic_imm = inst_andi || inst_ori;

    assign ra1 = rj;
    assign ra2 = `REG_NOP;
    assign id_src1_o = rd1;
    assign id_src2_o = {20'b0, inst[21:10]};
    assign id_alutype_o = logic_imm ? `LOGIC : `NOP;
    assign id_aluop_o = inst_andi ? `LoongArch32_ANDI :
                        inst_ori  ? `LoongArch32_ORI : 8'b0;
    assign id_wa_o = rd;
    assign id_wreg_o = logic_imm && (rd != `REG_NOP);

    assign debug_wb_pc = id_debug_wb_pc;    // 上板测试时务必删除该语句  
    
endmodule
