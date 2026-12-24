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
		{"1+1+1+1+1+1+1+1+1+1+1+1+1+1+1+1+1", false, 0},
		/* bitwise / shift / modulo / unsigned relational */
		{"0xF0&0x3C", true, 0x30},
		{"0xF0|0x0F", true, 0xFF},
		{"0xFF^0x0F", true, 0xF0},
		{"~0", true, 0xFFFFFFFF},
		{"~0xF0&0xFF", true, 0x0F},
		{"1<<31", true, 0x80000000},
		{"0x80000000>>31", true, 1},
		{"0xFFFFFFFF>>1", true, 0x7FFFFFFF},
		{"1<<32", true, 1},
		{"0x80000000>>32", true, 0x80000000},
		{"7%4", true, 3},
		{"-1>0", true, 1},
		{"1<2", true, 1},
		{"2<=2", true, 1},
		{"2>=3", true, 0},
		{"1<<2+1", true, 8},
		{"1+2<<3", true, 24},
		{"1|2^3&1", true, 3},
		{"4==4&1", true, 1},
		{"5/2%2", true, 0},
		{"1%0", false, 0},
		/* unary '*' dereference reads one 32-bit word at phys = addr & 0x7FFFFFFF */
		{"*0x100", true, 0x12345678},
		{"*(0x100)", true, 0x12345678},
		{"*(0x100+0)", true, 0x12345678},
		{"*0x100+1", true, 0x12345679},
		{"*0x100*2", true, 0x2468ACF0},
		{"~*0x100", true, 0xEDCBA987},
		{"*(0x100-0x100)", true, 0},
		{"0&&*0x7FFFFFFF", true, 0},
		{"*0x1FFFFFFF", false, 0},
		{"*0x20000000", false, 0},
		{"1+*0x100", true, 0x12345679}
	};
	unsigned int i;
	int failures = 0;

	void init_ddr3(void);
	init_ddr3();
	mem_write(0x100, 4, 0x12345678);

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
