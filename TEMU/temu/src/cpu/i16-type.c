#include "helper.h"

extern uint32_t instr;
extern char assembly[80];

make_helper(beq) {
	uint32_t rj = (instr >> 5) & 0x1F;
	uint32_t rd = instr & 0x1F;
	int32_t offset = ((int32_t)((instr >> 10) & 0xFFFF) ^ 0x8000) - 0x8000;
	if(reg_w(rj) == reg_w(rd)) {
		/* cpu_exec adds four after the helper, including taken branches. */
		cpu.pc += (uint32_t)(offset * 4) - 4u;
	}
	sprintf(assembly, "beq\t%s,\t%s,\t%d", REG_NAME(rj), REG_NAME(rd), offset * 4);
}

make_helper(bne) {
	uint32_t rj = (instr >> 5) & 0x1F;
	uint32_t rd = instr & 0x1F;
	int32_t offset = ((int32_t)((instr >> 10) & 0xFFFF) ^ 0x8000) - 0x8000;
	if(reg_w(rj) != reg_w(rd)) {
		cpu.pc += (uint32_t)(offset * 4) - 4u;
	}
	sprintf(assembly, "bne\t%s,\t%s,\t%d", REG_NAME(rj), REG_NAME(rd), offset * 4);
}

/* bgeu rj, rd, offs16: unsigned ">= " branch. Same PC contract as beq/bne. */
make_helper(bgeu) {
	uint32_t rj = (instr >> 5) & 0x1F;
	uint32_t rd = instr & 0x1F;
	int32_t offset = ((int32_t)((instr >> 10) & 0xFFFF) ^ 0x8000) - 0x8000;
	if(reg_w(rj) >= reg_w(rd)) {
		cpu.pc += (uint32_t)(offset * 4) - 4u;
	}
	sprintf(assembly, "bgeu\t%s,\t%s,\t%d", REG_NAME(rj), REG_NAME(rd), offset * 4);
}
