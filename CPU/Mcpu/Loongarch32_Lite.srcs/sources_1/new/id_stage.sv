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
    wire [4:0] rd = inst[4:0];
    wire [4:0] rj = inst[9:5];
    wire [4:0] rk = inst[14:10];

    // Match the complete opcode for each format, including bit 25 of I20.
    wire add_w     = inst[31:15] == 17'h020;
    wire or_r      = inst[31:15] == 17'h02a;
    wire xor_r     = inst[31:15] == 17'h02b;
    wire srl_w     = inst[31:15] == 17'h02f;
    wire slti      = inst[31:22] == 10'h008;
    wire addi_w    = inst[31:22] == 10'h00a;
    wire andi      = inst[31:22] == 10'h00d;
    wire ori       = inst[31:22] == 10'h00e;
    wire lu12i_w   = inst[31:25] == 7'h0a;
    wire pcaddu12i = inst[31:25] == 7'h0e;

    // Only true register operands participate in forwarding.
    wire use_rk = add_w || or_r || xor_r || srl_w;
    wire use_rj = use_rk || slti || addi_w || andi || ori;
    assign ra1 = use_rj ? rj : `REG_NOP;
    assign ra2 = use_rk ? rk : `REG_NOP;
    assign id_src1_o = pcaddu12i ? id_pc_i : rd1;
    assign id_src2_o = use_rk ? rd2 :
                       (lu12i_w || pcaddu12i) ? {inst[24:5], 12'b0} :
                       (slti || addi_w) ? {{20{inst[21]}}, inst[21:10]} :
                       {20'b0, inst[21:10]};

    assign id_alutype_o = (andi || ori || or_r || xor_r) ? `LOGIC :
                          (add_w || addi_w || slti || pcaddu12i) ? `ARITH :
                          srl_w ? `SHIFT : lu12i_w ? `MOVE : `NOP;
    assign id_aluop_o = add_w     ? `LoongArch32_ADD_W :
                        addi_w    ? `LoongArch32_ADDI_W :
                        andi      ? `LoongArch32_ANDI :
                        ori       ? `LoongArch32_ORI :
                        or_r      ? `LoongArch32_OR :
                        xor_r     ? `LoongArch32_XOR :
                        srl_w     ? `LoongArch32_SRL_W :
                        slti      ? `LoongArch32_SLTI :
                        lu12i_w   ? `LoongArch32_LU12I_W :
                        pcaddu12i ? `LoongArch32_PCADDU12I : 8'b0;
    assign id_wa_o = rd;
    assign id_wreg_o = (id_alutype_o != `NOP) && (rd != `REG_NOP);

    assign debug_wb_pc = id_debug_wb_pc;    // 上板测试时务必删除该语句  
    
endmodule
