#include "watchpoint.h"
#include "expr.h"

#include <stdio.h>
#include <string.h>

#define NR_WP 32

static WP wp_pool[NR_WP];
static WP *head, *free_;

void init_wp_pool() {
	int i;
	for(i = 0; i < NR_WP; i ++) {
		wp_pool[i].NO = i;
		wp_pool[i].next = &wp_pool[i + 1];
		wp_pool[i].expr[0] = '\0';
		wp_pool[i].value = 0;
		wp_pool[i].used = false;
	}
	wp_pool[NR_WP - 1].next = NULL;

	head = NULL;
	free_ = wp_pool;
}

/* Take one WP off the free list. Caller guarantees free_ != NULL. */
static WP *new_wp(void) {
	WP *wp = free_;
	free_ = free_->next;
	wp->next = NULL;
	wp->expr[0] = '\0';
	wp->value = 0;
	wp->used = true;
	return wp;
}

/* Put a WP back on the free list. */
static void free_wp(WP *wp) {
	wp->next = free_;
	free_ = wp;
	wp->expr[0] = '\0';
	wp->value = 0;
	wp->used = false;
}

/* Copy e into buf with leading/trailing blanks stripped.
 * Returns false if the result is empty or does not fit in buf. */
static bool trim_expr(const char *e, char *buf, size_t size) {
	size_t len;

	while(*e == ' ' || *e == '\t') { e ++; }
	len = strlen(e);
	while(len > 0 && (e[len - 1] == ' ' || e[len - 1] == '\t')) { len --; }

	if(len == 0) {
		printf("Usage: w EXPR  (expression is empty)\n");
		return false;
	}
	if(len >= size) {
		printf("Expression is too long (max %u characters)\n", (unsigned)(size - 1));
		return false;
	}

	memcpy(buf, e, len);
	buf[len] = '\0';
	return true;
}

/* Set a watchpoint on expression e.
 * The expression is evaluated once here so that a bad expression is rejected
 * immediately and the initial value is known.
 * Returns the watchpoint number, or -1 on failure.
 */
int set_watchpoint(const char *e) {
	char buf[WP_EXPR_LEN];
	bool ok = false;
	uint32_t val;
	WP *wp, **p;

	if(e == NULL || !trim_expr(e, buf, sizeof(buf))) {
		return -1;
	}

	if(free_ == NULL) {
		printf("No free watchpoint left (max %d), delete one with 'd N' first\n", NR_WP);
		return -1;
	}

	val = expr(buf, &ok);
	if(!ok) {
		printf("Invalid expression: %s\n", buf);
		return -1;
	}

	wp = new_wp();
	strcpy(wp->expr, buf);
	wp->value = val;

	/* Keep the active list sorted by watchpoint number so that "info w"
	 * output is stable. */
	p = &head;
	while(*p != NULL && (*p)->NO < wp->NO) {
		p = &(*p)->next;
	}
	wp->next = *p;
	*p = wp;

	printf("Watchpoint %d: %s (value = 0x%08x)\n", wp->NO, wp->expr, wp->value);
	return wp->NO;
}

bool delete_watchpoint(int no) {
	WP **p = &head;

	while(*p != NULL && (*p)->NO != no) {
		p = &(*p)->next;
	}
	if(*p == NULL) {
		printf("No watchpoint number %d\n", no);
		return false;
	}

	WP *wp = *p;
	*p = wp->next;
	free_wp(wp);
	printf("Deleted watchpoint %d\n", no);
	return true;
}

void print_watchpoints(void) {
	WP *wp;

	if(head == NULL) {
		printf("No watchpoints.\n");
		return;
	}

	printf("Num\tValue\t\tExpr\n");
	for(wp = head; wp != NULL; wp = wp->next) {
		printf("%d\t0x%08x\t%s\n", wp->NO, wp->value, wp->expr);
	}
}

/* Re-evaluate every active watchpoint and compare with its stored value.
 * Any change is reported; the stored value is then updated so the same
 * change is not reported twice.
 * Returns true if at least one watchpoint changed (the caller should stop).
 */
bool check_watchpoints(void) {
	WP *wp;
	bool triggered = false;

	for(wp = head; wp != NULL; wp = wp->next) {
		bool ok = false;
		uint32_t new_val = expr(wp->expr, &ok);

		if(!ok) {
			printf("Watchpoint %d: %s cannot be evaluated now, skipped\n", wp->NO, wp->expr);
			continue;
		}
		if(new_val != wp->value) {
			printf("Watchpoint %d: %s\n", wp->NO, wp->expr);
			printf("Old value = 0x%08x (%u)\n", wp->value, wp->value);
			printf("New value = 0x%08x (%u)\n", new_val, new_val);
			wp->value = new_val;
			triggered = true;
		}
	}

	return triggered;
}
