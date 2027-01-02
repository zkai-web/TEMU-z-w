#include "watchpoint.h"
#include "expr.h"

static WP wp_pool[NR_WP];
static WP *head, *free_;

void init_wp_pool(void) {
	int i;
	for(i = 0; i < NR_WP; i ++) {
		wp_pool[i].NO = i;
		wp_pool[i].next = &wp_pool[i + 1];
		wp_pool[i].expression[0] = '\0';
		wp_pool[i].value = 0;
		wp_pool[i].enabled = false;
	}
	wp_pool[NR_WP - 1].next = NULL;

	head = NULL;
	free_ = wp_pool;
}

bool create_watchpoint(char *expression) {
	bool success;
	uint32_t value;
	WP *wp;

	if(expression == NULL || expression[0] == '\0') {
		printf("Invalid watchpoint expression.\n");
		return false;
	}
	/* Check the pool before evaluating: when all 32 slots are taken the
	 * creation cannot succeed anyway, and evaluating first would print
	 * misleading expression errors (e.g. division by zero) for a command
	 * that is going to fail on capacity. */
	if(free_ == NULL) {
		printf("No free watchpoints (maximum %d).\n", NR_WP);
		return false;
	}
	if(strlen(expression) >= WP_EXPR_LEN) {
		printf("Watchpoint expression is too long (maximum %d characters).\n", WP_EXPR_LEN - 1);
		return false;
	}
	value = expr(expression, &success);
	if(!success) {
		printf("Invalid watchpoint expression.\n");
		return false;
	}

	wp = free_;
	free_ = wp->next;
	strcpy(wp->expression, expression);
	wp->value = value;
	wp->enabled = true;

	/* Keep the active list sorted by NO so `info w` always prints
	 * watchpoints in ascending number order, regardless of when slots
	 * were deleted and reused. */
	{
		WP **link = &head;
		while(*link != NULL && (*link)->NO < wp->NO) {
			link = &(*link)->next;
		}
		wp->next = *link;
		*link = wp;
	}

	printf("Watchpoint %d: %s = %u (0x%08x)\n", wp->NO, wp->expression, wp->value, wp->value);
	return true;
}

bool delete_watchpoint(int no) {
	WP **link = &head;
	WP *wp;

	while(*link != NULL && (*link)->NO != no) {
		link = &(*link)->next;
	}
	if(*link == NULL) {
		printf("Watchpoint %d does not exist.\n", no);
		return false;
	}

	wp = *link;
	*link = wp->next;
	wp->expression[0] = '\0';
	wp->value = 0;
	wp->enabled = false;
	wp->next = free_;
	free_ = wp;
	printf("Deleted watchpoint %d.\n", no);
	return true;
}

void display_watchpoints(void) {
	WP *wp;

	if(head == NULL) {
		printf("No watchpoints.\n");
		return;
	}
	printf("Num State    Value                   Expression\n");
	for(wp = head; wp != NULL; wp = wp->next) {
		printf("%3d %-8s %10u (0x%08x) %s\n", wp->NO,
			wp->enabled ? "enabled" : "disabled", wp->value, wp->value, wp->expression);
	}
}

bool check_watchpoints(uint32_t executed_pc) {
	WP *wp;
	bool stopped = false;

	for(wp = head; wp != NULL; wp = wp->next) {
		bool success;
		uint32_t value;

		if(!wp->enabled) {
			continue;
		}
		value = expr(wp->expression, &success);
		if(!success) {
			wp->enabled = false;
			stopped = true;
			printf("Watchpoint %d disabled at PC 0x%08x: %s\n", wp->NO, executed_pc, wp->expression);
			printf("  Expression is invalid; last value = %u (0x%08x). Delete and recreate to re-enable.\n",
				wp->value, wp->value);
			continue;
		}
		if(value != wp->value) {
			printf("Watchpoint %d triggered at PC 0x%08x: %s\n", wp->NO, executed_pc, wp->expression);
			printf("  Old value = %u (0x%08x)\n", wp->value, wp->value);
			printf("  New value = %u (0x%08x)\n", value, value);
			wp->value = value;
			stopped = true;
		}
	}
	return stopped;
}

WP *watchpoint_head(void) {
	return head;
}