
#include "reg.h"

void init_monitor(int, char *[]);
void restart();
void ui_mainloop();

int main(int argc, char *argv[]) {

	/* Initialize the monitor. */
	init_monitor(argc, argv);

	/* Initialize the virtual computer system. */
	restart();

	golden_trace = fopen("golden_trace.txt", "w");
	if(golden_trace == NULL) {
		perror("open golden_trace.txt");
		return 1;
	}

	/* Receive commands from user. */
	ui_mainloop();

	if(fclose(golden_trace) != 0) {
		perror("close golden_trace.txt");
		return 1;
	}

	return 0;
}
