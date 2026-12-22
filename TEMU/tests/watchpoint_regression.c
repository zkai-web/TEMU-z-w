#include "temu.h"
#include "expr.h"
#include "watchpoint.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

void init_regex(void);

static FILE *captured;
static unsigned int checks;
static const char *last_output = "";

static void check(bool condition, const char *message) {
	checks ++;
	if(!condition) {
		fprintf(stderr, "FAIL %s\nCaptured output:\n%s", message, last_output);
		exit(EXIT_FAILURE);
	}
}

static void read_output(char *output, size_t capacity) {
	check(fflush(stdout) == 0, "flush captured output");
	off_t length = lseek(fileno(captured), 0, SEEK_END);
	check(length >= 0 && (size_t)length < capacity, "captured output fits buffer");
	check(lseek(fileno(captured), 0, SEEK_SET) == 0, "seek captured output");
	check(read(fileno(captured), output, (size_t)length) == length,
			"read captured output");
	output[length] = '\0';
	last_output = output;
	check(ftruncate(fileno(captured), 0) == 0, "clear captured output");
	check(lseek(fileno(captured), 0, SEEK_SET) == 0, "reset captured output position");
}

static unsigned int occurrences(const char *output, const char *text) {
	unsigned int count = 0;
	while((output = strstr(output, text)) != NULL) {
		count ++;
		output += strlen(text);
	}
	return count;
}

int main(void) {
	char output[32768];
	char long_expression[WP_EXPR_LEN + 1];
	char copied_expression[] = "$r4 + 1";
	int console = dup(STDOUT_FILENO);
	check(console >= 0, "save stdout");
	captured = tmpfile();
	check(captured != NULL, "open capture file");
	check(setvbuf(stdout, NULL, _IONBF, 0) == 0, "disable stdout buffering");
	check(dup2(fileno(captured), STDOUT_FILENO) >= 0, "capture stdout");
	init_regex();
	init_wp_pool();

	check(!create_watchpoint(NULL), "reject NULL expression");
	check(!create_watchpoint(""), "reject empty expression");
	check(!create_watchpoint(" \t "), "reject whitespace expression");
	check(!create_watchpoint("1+"), "reject malformed expression");
	check(!create_watchpoint("1/0"), "reject initial division by zero");
	check(!create_watchpoint("$bad"), "reject unknown register");
	memset(long_expression, ' ', sizeof(long_expression) - 2);
	long_expression[sizeof(long_expression) - 2] = '1';
	long_expression[sizeof(long_expression) - 1] = '\0';
	check(!create_watchpoint(long_expression), "reject expression beyond storage");
	display_watchpoints();
	read_output(output, sizeof(output));
	check(strstr(output, "No watchpoints.") != NULL, "failed creations leave active list empty");

	for(int i = 0; i < NR_WP; i ++) {
		check(create_watchpoint("1"), "every pool slot remains available after failures");
	}
	check(!create_watchpoint("2"), "reject creation when pool is full");
	check(!create_watchpoint("1/0"), "capacity check happens before expression evaluation");
	display_watchpoints();
	read_output(output, sizeof(output));
	check(occurrences(output, "Watchpoint ") == NR_WP, "all 32 nodes allocated exactly once");
	check(strstr(output, "No free watchpoints (maximum 32).") != NULL, "pool exhaustion diagnostic");
	check(strstr(output, "division by zero") == NULL, "full pool does not evaluate the expression");
	check(occurrences(output, "enabled") == NR_WP, "all 32 allocated nodes remain listed");
	{
		const char *scan = output;
		for(int i = 0; i < NR_WP; i ++) {
			char needle[32];
			snprintf(needle, sizeof(needle), "\n%3d enabled ", i);
			const char *found = strstr(scan, needle);
			check(found != NULL, "info w lists nodes in ascending number order");
			if(found == NULL) { break; }
			scan = found + 1;
		}
	}
	check(!check_watchpoints(0x80000000), "unchanged full pool does not pause");
	read_output(output, sizeof(output));
	check(output[0] == '\0', "unchanged pool produces no events");

	check(delete_watchpoint(31), "delete active-list tail");
	check(delete_watchpoint(15), "delete active-list middle");
	check(delete_watchpoint(0), "delete active-list head");
	check(!delete_watchpoint(0), "reject deleting an already deleted node");
	check(!delete_watchpoint(-1), "reject negative node number");
	check(!delete_watchpoint(NR_WP), "reject node number beyond pool");
	read_output(output, sizeof(output));
	check(create_watchpoint("10"), "reuse deleted head slot");
	check(create_watchpoint("20"), "reuse deleted middle slot");
	check(create_watchpoint("30"), "reuse deleted tail slot");
	check(!create_watchpoint("40"), "reused pool is full again");
	read_output(output, sizeof(output));
	check(strstr(output, "Watchpoint 0: 10 = 10 (0x0000000a)") != NULL, "head node number reused");
	check(strstr(output, "Watchpoint 15: 20 = 20 (0x00000014)") != NULL, "middle node number reused");
	check(strstr(output, "Watchpoint 31: 30 = 30 (0x0000001e)") != NULL, "tail node number reused");
	display_watchpoints();
	read_output(output, sizeof(output));
	const char *first = strstr(output, "\n  0 enabled ");
	const char *middle = strstr(output, "\n 15 enabled ");
	const char *last = strstr(output, "\n 31 enabled ");
	check(first != NULL && middle != NULL && last != NULL && first < middle && middle < last,
			"reused head, middle and tail nodes remain in ascending order");

	init_wp_pool();
	/* Build the maximum-length input explicitly before evaluating it. */
	memset(long_expression, ' ', WP_EXPR_LEN - 2);
	long_expression[WP_EXPR_LEN - 2] = '1';
	long_expression[WP_EXPR_LEN - 1] = '\0';
	check(strlen(long_expression) == WP_EXPR_LEN - 1, "maximum stored expression has expected length");
	check(create_watchpoint(long_expression), "accept maximum stored expression length");
	check(delete_watchpoint(0), "delete maximum-length expression");
	cpu.gpr[4]._32 = 10;
	check(create_watchpoint(copied_expression), "create from mutable input buffer");
	strcpy(copied_expression, "$bad");
	cpu.gpr[4]._32 = 20;
	read_output(output, sizeof(output));
	check(check_watchpoints(0x80000000), "copied expression observes changed register");
	read_output(output, sizeof(output));
	check(strstr(output, "$r4 + 1") != NULL && strstr(output, "$bad") == NULL,
			"watchpoint owns expression independent of caller buffer");
	check(strstr(output, "Old value = 11 (0x0000000b)") != NULL, "copied expression old value");
	check(strstr(output, "New value = 21 (0x00000015)") != NULL, "copied expression new value");

	init_wp_pool();
	cpu.gpr[4]._32 = 0;
	cpu.gpr[5]._32 = 0;
	check(create_watchpoint("$r4"), "create first simultaneous watchpoint");
	check(create_watchpoint("$r4 + $r5"), "create second simultaneous watchpoint");
	read_output(output, sizeof(output));
	cpu.gpr[4]._32 = 3;
	cpu.gpr[5]._32 = 4;
	check(check_watchpoints(0x80000004), "simultaneous changes request pause");
	read_output(output, sizeof(output));
	check(occurrences(output, "triggered at PC 0x80000004:") == 2, "both changed nodes report executed PC");
	check(strstr(output, "New value = 3 (0x00000003)") != NULL, "first simultaneous value updated");
	check(strstr(output, "New value = 7 (0x00000007)") != NULL, "second simultaneous value updated");
	check(!check_watchpoints(0x80000008), "all simultaneous values saved before return");
	read_output(output, sizeof(output));
	check(output[0] == '\0', "saved values do not trigger again");
	cpu.gpr[5]._32 = 5;
	check(check_watchpoints(0x8000000c), "later dependent value changes");
	read_output(output, sizeof(output));
	check(occurrences(output, "triggered at PC") == 1, "unchanged peer stays silent");
	check(strstr(output, "Old value = 7 (0x00000007)") != NULL, "second check uses saved value");
	check(strstr(output, "New value = 8 (0x00000008)") != NULL, "second check stores latest value");

	init_wp_pool();
	cpu.gpr[4]._32 = 2;
	check(create_watchpoint("10/$r4"), "create initially valid runtime expression");
	read_output(output, sizeof(output));
	cpu.gpr[4]._32 = 0;
	check(check_watchpoints(0x80000010), "runtime failure requests one pause");
	read_output(output, sizeof(output));
	check(occurrences(output, "disabled at PC 0x80000010:") == 1, "runtime failure disables node once");
	check(strstr(output, "last value = 5 (0x00000005)") != NULL, "runtime failure preserves last successful value");
	check(!check_watchpoints(0x80000014), "disabled failure does not pause again");
	cpu.gpr[4]._32 = 5;
	check(!check_watchpoints(0x80000018), "disabled node does not reactivate implicitly");
	read_output(output, sizeof(output));
	check(output[0] == '\0', "disabled checks produce no repeated diagnostics");
	display_watchpoints();
	read_output(output, sizeof(output));
	check(strstr(output, "disabled") != NULL && strstr(output, "0x00000005") != NULL,
			"disabled node remains visible with last value");
	check(delete_watchpoint(0), "delete disabled node");
	check(create_watchpoint("10/$r4"), "recreate disabled node with current valid value");
	read_output(output, sizeof(output));
	check(strstr(output, "Watchpoint 0: 10/$r4 = 2 (0x00000002)") != NULL, "recreation reuses node and refreshes value");
	check(!check_watchpoints(0x8000001c), "recreated unchanged value does not pause");
	check(delete_watchpoint(0), "delete final node");
	display_watchpoints();
	read_output(output, sizeof(output));
	check(strstr(output, "No watchpoints.") != NULL, "final active list is empty");

	check(dup2(console, STDOUT_FILENO) >= 0, "restore stdout");
	check(close(console) == 0, "close saved stdout");
	check(fclose(captured) == 0, "close capture file");
	printf("Watchpoint checks: %u, failures: 0\n", checks);
	return 0;
}
