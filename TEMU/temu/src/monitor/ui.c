#include "monitor.h"
#include "temu.h"

#include <errno.h>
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
	if(subcmd == NULL || strcmp(subcmd, "r") != 0 || strtok(NULL, " \t") != NULL) {
		printf("Usage: info r\n");
		return 0;
	}

	display_reg();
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
	{ "info", "Display program state (info r for registers)", cmd_info },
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
