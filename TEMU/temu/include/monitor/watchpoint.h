#ifndef __WATCHPOINT_H__
#define __WATCHPOINT_H__

#include "common.h"

#define WP_EXPR_LEN 128

typedef struct watchpoint {
	int NO;
	struct watchpoint *next;

	/* TODO: Add more members if necessary */
	char expr[WP_EXPR_LEN];	// expression text, re-evaluated after every step
	uint32_t value;		// value of expr at the last check
	bool used;		// true while in the active list (for sanity checks)
} WP;

void init_wp_pool(void);
int set_watchpoint(const char *e);
bool delete_watchpoint(int no);
void print_watchpoints(void);
bool check_watchpoints(void);

#endif
