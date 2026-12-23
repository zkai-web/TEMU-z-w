#include "helper.h"
#include "monitor.h"
#include "reg.h"
#include "special.h"

extern uint32_t instr;
extern char assembly[80];

/* decode I12-type instrucion with unsigned immediate */
static void decode_ui12_type(uint32_t instr) {

	op_src1->type = OP_TYPE_REG;
	op_src1->reg = (instr >> 5) & 0x0000001F;
	op_src1->val = reg_w(op_src1->reg);

	op_src2->type = OP_TYPE_IMM;
	op_src2->imm = (instr >> 10) & 0x00000FFF;
	op_src2->val = op_src2->imm;

	op_dest->type = OP_TYPE_REG;
	op_dest->reg = instr & 0x0000001F;
}


make_helper(ori) {

	decode_ui12_type(instr);
	write_gpr(op_dest->reg, op_src1->val | op_src2->val);
	sprintf(assembly, "ori\t%s,\t%s,\t0x%03x", REG_NAME(op_dest->reg), REG_NAME(op_src1->reg), op_src2->imm);
}

/* andi uses the same zero-extended 12-bit immediate as ori, so the unsigned
 * decoder is correct here -- do NOT reuse it for addi.w, which is signed. */
make_helper(andi) {

	decode_ui12_type(instr);
	write_gpr(op_dest->reg, op_src1->val & op_src2->val);
	sprintf(assembly, "andi\t%s,\t%s,\t0x%03x", REG_NAME(op_dest->reg), REG_NAME(op_src1->reg), op_src2->imm);
}

/* decode I12-type instruction with SIGNED 12-bit immediate (si12, bits 21:10).
 * Used by loads/stores and addi.w -- never reuse decode_ui12_type here. */
static void decode_si12_type(uint32_t instr) {

	op_src1->type = OP_TYPE_REG;
	op_src1->reg = (instr >> 5) & 0x0000001F;
	op_src1->val = reg_w(op_src1->reg);

	op_src2->type = OP_TYPE_IMM;
	op_src2->simm = (int32_t)(instr << 10) >> 20;
	op_src2->val = (uint32_t)op_src2->simm;

	op_dest->type = OP_TYPE_REG;
	op_dest->reg = instr & 0x0000001F;
}

make_helper(addi_w) {

	decode_si12_type(instr);
	write_gpr(op_dest->reg, op_src1->val + op_src2->val);
	sprintf(assembly, "addi.w\t%s,\t%s,\t%d", REG_NAME(op_dest->reg), REG_NAME(op_src1->reg), op_src2->simm);
}

/* slti rd, rj, si12: signed less-than against the sign-extended si12. */
make_helper(slti) {

	decode_si12_type(instr);
	write_gpr(op_dest->reg, ((int32_t)op_src1->val < op_src2->simm) ? 1u : 0u);
	sprintf(assembly, "slti\t%s,\t%s,\t%d", REG_NAME(op_dest->reg), REG_NAME(op_src1->reg), op_src2->simm);
}

/* effective address: base + sign-extended offset, then strip the cached
 * segment bit the same way instruction fetch and the x command do. */
static uint32_t si12_ea(size_t len) {
	uint32_t address = op_src1->val + (uint32_t)op_src2->simm;
	uint32_t physical = address & 0x7FFFFFFF;
	Assert(len != 4 || (address & 3) == 0,
		"unaligned word access at virtual address 0x%08x", address);
	Assert(physical < HW_MEM_SIZE && len <= HW_MEM_SIZE - physical,
		"memory access out of bounds at virtual address 0x%08x (length %zu)", address, len);
	return physical;
}

make_helper(ld_w) {

	decode_si12_type(instr);
	write_gpr(op_dest->reg, mem_read(si12_ea(4), 4));
	sprintf(assembly, "ld.w\t%s,\t%s,\t%d", REG_NAME(op_dest->reg), REG_NAME(op_src1->reg), op_src2->simm);
}

make_helper(st_w) {

	decode_si12_type(instr);
	mem_write(si12_ea(4), 4, reg_w(op_dest->reg));
	sprintf(assembly, "st.w\t%s,\t%s,\t%d", REG_NAME(op_dest->reg), REG_NAME(op_src1->reg), op_src2->simm);
}

make_helper(ld_b) {

	decode_si12_type(instr);
	/* mem_read zero-extends 1 byte; sign-extend it to 32 bits */
	write_gpr(op_dest->reg, (uint32_t)(int32_t)(int8_t)mem_read(si12_ea(1), 1));
	sprintf(assembly, "ld.b\t%s,\t%s,\t%d", REG_NAME(op_dest->reg), REG_NAME(op_src1->reg), op_src2->simm);
}

make_helper(st_b) {

	decode_si12_type(instr);
	mem_write(si12_ea(1), 1, reg_w(op_dest->reg) & 0xFF);
	sprintf(assembly, "st.b\t%s,\t%s,\t%d", REG_NAME(op_dest->reg), REG_NAME(op_src1->reg), op_src2->simm);
}

/* All loads/stores share opcode1 = 0x0A (bits 31:26); bits 25:22 pick the
 * operation: 0 ld.b, 2 ld.w, 4 st.b, 6 st.w. */
make_helper(ldst) {

	switch ((instr >> 22) & 0x0000000F) {
	case 0x0: ld_b(pc); break;
	case 0x2: ld_w(pc); break;
	case 0x4: st_b(pc); break;
	case 0x6: st_w(pc); break;
	default:  inv(pc);  break;
	}
}

