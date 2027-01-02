#include "temu.h"
#include <stdlib.h>

CPU_state cpu;
FILE *golden_trace;

void write_gpr(uint32_t rd, uint32_t value) {
	if(rd == 0) { return; }

	reg_w(rd) = value;
	/* Writeback happens before cpu_exec advances the virtual PC. */
	if(fprintf(golden_trace, "%08x %02x %08x\n", cpu.pc, rd, value) < 0 ||
			fflush(golden_trace) != 0) {
		perror("write golden_trace.txt");
		exit(EXIT_FAILURE);
	}
}

const char *regfile[] = {"$zero", "$ra", "$tp", "$sp", "$a0", "$a1", "$a2", "$a3", "$a4", "$a5", "$a6", "$a7", "$t0", "$t1", "$t2", "$t3", "$t4", "$t5", "$t6", "$t7", "$t8", "$x", "$fp", "$s0", "$s1", "$s2", "$s3", "$s4", "$s5", "$s6", "$s7", "$s8"};

void display_reg() {
        int i;
        for(i = 0; i < 32; i ++) {
                printf("%s\t\t0x%08x\t\t%u\n", regfile[i], cpu.gpr[i]._32, cpu.gpr[i]._32);
        }

        printf("%s\t\t0x%08x\t\t%u\n", "$pc", cpu.pc, cpu.pc);
}

