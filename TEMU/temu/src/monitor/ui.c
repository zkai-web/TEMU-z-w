#include "monitor.h"
#include "temu.h"
#include "expr.h"
#include "watchpoint.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <readline/readline.h>
#include <readline/history.h>

void cpu_exec(uint32_t);

void display_reg();

/* We use the `readline' library to provide more flexibility to read from stdin. */
char* rl_gets() {
	static char *line_read = NULL;

	if (line_read) {
		free(line_read);
		line_read = NULL;
	}

	line_read = readline("(temu) ");

	if (line_read && *line_read) {
		add_history(line_read);
	}

	return line_read;
}

static int cmd_c(char *args) {
	cpu_exec(-1);
	return 0;
}

static int cmd_si(char *args) {
	char *count = args == NULL ? NULL : strtok(args, " \t");
	if(count == NULL) {
		cpu_exec(1);
		return 0;
	}

	char *end;
	errno = 0;
	unsigned long steps = strtoul(count, &end, 10);
	if(count[0] < '0' || count[0] > '9' || *end != '\0' ||
			errno == ERANGE || steps == 0 || steps > UINT32_MAX ||
			strtok(NULL, " \t") != NULL) {
		printf("Usage: si [N] (N must be a positive 32-bit decimal integer)\n");
		return 0;
	}

	cpu_exec((uint32_t)steps);
	return 0;
}

static int cmd_info(char *args) {
	char *subcmd = args == NULL ? NULL : strtok(args, " \t");
	if(subcmd == NULL || strtok(NULL, " \t") != NULL) {
		printf("Usage: info r | info w\n");
		return 0;
	}

	if(strcmp(subcmd, "r") == 0) {
		display_reg();
	}
	else if(strcmp(subcmd, "w") == 0) {
		print_watchpoints();
	}
	else {
		printf("Usage: info r | info w\n");
	}
	return 0;
}

/* w EXPR -- set a watchpoint on EXPR. The expression is evaluated at once;
 * it is re-evaluated after every executed instruction and execution stops
 * when its value changes.
 */
static int cmd_w(char *args) {
	if(args == NULL) {
		printf("Usage: w EXPR  (set a watchpoint on an expression)\n");
		return 0;
	}

	set_watchpoint(args);
	return 0;
}

/* d N -- delete watchpoint number N. */
static int cmd_d(char *args) {
	char *num = args == NULL ? NULL : strtok(args, " \t");
	char *end;
	unsigned long no;

	if(num == NULL || strtok(NULL, " \t") != NULL) {
		printf("Usage: d N  (delete watchpoint N)\n");
		return 0;
	}

	errno = 0;
	no = strtoul(num, &end, 10);
	if(num[0] < '0' || num[0] > '9' || *end != '\0' ||
			errno == ERANGE || no > INT_MAX) {
		printf("Usage: d N  (N must be a non-negative decimal integer)\n");
		return 0;
	}

	delete_watchpoint((int)no);
	return 0;
}

/* x N EXPR -- examine N consecutive 4-byte words starting at EXPR.
 * The address is masked with 0x7FFFFFFF before touching memory, exactly
 * like cpu-exec.c does when it fetches an instruction: the highest bit of
 * the virtual address is cleared to obtain the physical address.
 */
static int cmd_x(char *args) {
	char *p = args;
	char *end;
	unsigned long n;
	unsigned long i;
	uint32_t addr;
	bool ok = false;

	if(p == NULL) {
		printf("Usage: x N EXPR  (examine N consecutive 4-byte words)\n");
		return 0;
	}

	while(*p == ' ' || *p == '\t') { p ++; }

	errno = 0;
	n = strtoul(p, &end, 10);
	if(end == p || (*end != ' ' && *end != '\t') || errno == ERANGE ||
			n == 0 || n > 1024) {
		printf("Usage: x N EXPR  (N must be a decimal integer in 1..1024)\n");
		return 0;
	}

	p = end;
	while(*p == ' ' || *p == '\t') { p ++; }
	if(*p == '\0') {
		printf("Usage: x N EXPR  (missing expression)\n");
		return 0;
	}

	addr = expr(p, &ok);
	if(!ok) {
		printf("Invalid expression: %s\n", p);
		return 0;
	}

	for(i = 0; i < n; i ++) {
		uint32_t a = addr + (uint32_t)(i * 4);
		if((i % 4) == 0) {
			printf("0x%08x:", a);
		}
		printf(" 0x%08x", mem_read(a & 0x7FFFFFFF, 4));
		if((i % 4) == 3 || i == n - 1) {
			printf("\n");
		}
	}

	return 0;
}

static int cmd_q(char *args) {
	return -1;
}


static int cmd_help(char *args);

static struct {
	char *name;
	char *description;
	int (*handler) (char *);
} cmd_table [] = {
	{ "help", "Display informations about all supported commands", cmd_help },
	{ "c", "Continue the execution of the program", cmd_c },
	{ "si", "Execute N instructions, or one if N is omitted", cmd_si },
	{ "info", "Display program state (info r for registers, info w for watchpoints)", cmd_info },
	{ "x", "Examine N 4-byte words of memory (x N EXPR)", cmd_x },
	{ "w", "Set a watchpoint on an expression (w EXPR)", cmd_w },
	{ "d", "Delete a watchpoint (d N)", cmd_d },
	{ "q", "Exit TEMU", cmd_q }

	/* TODO: Add more commands */

};

#define NR_CMD (sizeof(cmd_table) / sizeof(cmd_table[0]))

static int cmd_help(char *args) {
	/* extract the first argument */
	char *arg = strtok(NULL, " \t");
	int i;

	if(arg == NULL) {
		/* no argument given */
		for(i = 0; i < NR_CMD; i ++) {
			printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
		}
	}
	else {
		for(i = 0; i < NR_CMD; i ++) {
			if(strcmp(arg, cmd_table[i].name) == 0) {
				printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
				return 0;
			}
		}
		printf("Unknown command '%s'\n", arg);
	}
	return 0;
}

void ui_mainloop() {
	while(1) {
		char *str = rl_gets();
		char *str_end;

		/* Ctrl+D (EOF) makes readline return NULL; exit instead of crashing
		 * in strlen(NULL). */
		if(str == NULL) {
			printf("\n");
			return;
		}

		str_end = str + strlen(str);

		/* extract the first token as the command */
		char *cmd = strtok(str, " \t");
		if(cmd == NULL) { continue; }

		/* treat the remaining string as the arguments,
		 * which may need further parsing
		 */
		char *args = cmd + strlen(cmd) + 1;
		if(args >= str_end) {
			args = NULL;
		}

		int i;
		for(i = 0; i < NR_CMD; i ++) {
			if(strcmp(cmd, cmd_table[i].name) == 0) {
				if(cmd_table[i].handler(args) < 0) { return; }
				break;
			}
		}

		if(i == NR_CMD) { printf("Unknown command '%s'\n", cmd); }
	}
}
