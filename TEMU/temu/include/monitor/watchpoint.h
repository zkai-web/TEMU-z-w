#ifndef __WATCHPOINT_H__
#define __WATCHPOINT_H__

#include "common.h"

#define NR_WP 32
#define WP_EXPR_LEN 256

typedef struct watchpoint {
	int NO;
	struct watchpoint *next;
	char expression[WP_EXPR_LEN];
	uint32_t value;
	bool enabled;
} WP;

void init_wp_pool(void);
bool create_watchpoint(char *expression);
bool delete_watchpoint(int no);
void display_watchpoints(void);
bool check_watchpoints(uint32_t executed_pc);
/* Read-only view of the active watchpoint list (sorted by NO), for frontends
 * such as the GTK GUI. Callers must not modify the nodes they receive. */
WP *watchpoint_head(void);

#endif
