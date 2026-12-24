#include "temu.h"
#include <stdlib.h>

#define ENTRY_START 0x80000000
#define SEGMENT_SIZE 0x10000u

char *exec_file;

void init_regex();
void init_wp_pool();
void init_ddr3();

FILE *log_fp = NULL;

static void init_log() {
	log_fp = fopen("log.txt", "w");
	Assert(log_fp, "Can not open 'log.txt'");
}

static void welcome() {
	printf("Welcome to TEMU!\nThe executable is %s.\nFor help, type \"help\"\n",
			exec_file);
}

void init_monitor(int argc, char *argv[]) {
	/* Perform some global initialization */

	/* Open the log file. */
	exec_file = argv[1];
	init_log();

	/* Compile the regular expressions. */
	init_regex();

	/* Initialize the watchpoint pool. */
	init_wp_pool();

	/* Display welcome message. */
	welcome();
}

static void load_entry() {
	const char *images[] = {"inst.bin", "data.bin"};
	/* Read one extra byte to detect overflow before copying into guest memory. */
	uint8_t buffer[SEGMENT_SIZE + 1];

	for(size_t i = 0; i < sizeof(images) / sizeof(images[0]); i++) {
		FILE *fp = fopen(images[i], "rb");
		if(fp == NULL) {
			perror(images[i]);
			exit(EXIT_FAILURE);
		}

		size_t size = fread(buffer, 1, sizeof(buffer), fp);
		int read_error = ferror(fp);
		if(fclose(fp) != 0 || read_error) {
			fprintf(stderr, "I/O error loading %s\n", images[i]);
			exit(EXIT_FAILURE);
		}
		if(size > SEGMENT_SIZE) {
			fprintf(stderr, "%s exceeds the %u-byte segment limit\n", images[i], SEGMENT_SIZE);
			exit(EXIT_FAILURE);
		}
		if(i == 0 && size == 0) {
			fprintf(stderr, "inst.bin is empty\n");
			exit(EXIT_FAILURE);
		}

		memcpy(hw_mem + (ENTRY_START & 0x7FFFFFFF) + i * SEGMENT_SIZE, buffer, size);
	}
}

void restart() {
	/* Perform some initialization to restart a program */

	/* Read the entry code into memory. */
	load_entry();

	/* Set the initial instruction pointer. */
	cpu.pc = ENTRY_START;

	/* Initialize DRAM. */
	init_ddr3();
}
