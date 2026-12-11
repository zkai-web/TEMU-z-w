#include "temu.h"
#include "expr.h"

void init_regex(void);

int main(void) {
	struct {
		char *text;
		bool valid;
		uint32_t expected;
	} cases[] = {
		{"4+3*2", true, 10},
		{"(4+3)*2", true, 14},
		{"10-3-2", true, 5},
		{"20/2/2", true, 5},
		{"010", true, 10},
		{"0xFFFFFFFF+1", true, 0},
		{"-0x80000000", true, 0x80000000},
		{"--0x80000000", true, 0x80000000},
		{"1+-2", true, 0xFFFFFFFF},
		{"!0+2", true, 3},
		{"1+2==3", true, 1},
		{"1!=2&&0||1", true, 1},
		{"0&&(1/0)", true, 0},
		{"1||(1/0)", true, 1},
		{"0&&(1+)", false, 0},
		{"1||(1+)", false, 0},
		{"0&&(0x100000000)", false, 0},
		{"$pc+4", true, 0x80000004},
		{"$a0==$r4", true, 1},
		{"$s8==$r31", true, 1},
		{"$bad", false, 0},
		{"$r32", false, 0},
		{"1/0", false, 0},
		{"(1+2", false, 0},
		{"1+2)", false, 0},
		{"()", false, 0},
		{"", false, 0},
		{"0x100000000", false, 0},
		{"0000000000000000000000000000000000000001", false, 0},
		{"$r000000000000000000000000000000000000001", false, 0},
		{"1+1+1+1+1+1+1+1+1+1+1+1+1+1+1+1+1", false, 0}
	};
	unsigned int i;
	int failures = 0;

	cpu.pc = 0x80000000;
	cpu.gpr[4]._32 = 0x12345678;
	cpu.gpr[31]._32 = 0x87654321;
	init_regex();
	for(i = 0; i < sizeof(cases) / sizeof(cases[0]); i ++) {
		bool valid = false;
		uint32_t value = expr(cases[i].text, &valid);
		if(valid != cases[i].valid || (valid && value != cases[i].expected)) {
			printf("FAIL %s: valid=%u value=0x%08x\n", cases[i].text, valid, value);
			failures ++;
		}
	}
	printf("Expression cases: %u, failures: %d\n", i, failures);
	return failures != 0;
}
