/*
 * GTK3 graphical frontend for TEMU (gui-zk branch).
 *
 * It links every core module (CPU, memory, expression evaluator, watchpoints,
 * Golden Trace) and replaces only main.c and monitor/ui.c.  The window offers:
 *   - single step / continue / reset buttons
 *   - live register table (PC + 32 GPRs)
 *   - memory viewer (address expression + word count)
 *   - watchpoint manager (add by expression, list, delete selected)
 *   - expression evaluator (same syntax as the p command, incl. unary '*')
 *   - Golden Trace viewer and run log
 */
#include "temu.h"
#include "monitor.h"
#include "expr.h"
#include "watchpoint.h"

#include <gtk/gtk.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY_START 0x80000000u
#define RUN_FOREVER 0xFFFFFFFFu

extern char assembly[80];
extern char *exec_file;
void init_monitor(int, char *[]);
void restart();
void cpu_exec(uint32_t);

typedef struct {
	int no;
	uint32_t value;
	bool enabled;
	char expression[WP_EXPR_LEN];
} WpSnap;

typedef struct {
	GtkWidget *window;
	GtkWidget *reg_view;
	GtkWidget *mem_view;
	GtkWidget *wp_view;
	GtkWidget *log_view;
	GtkWidget *trace_view;
	GtkListStore *reg_store;
	GtkListStore *mem_store;
	GtkListStore *wp_store;
	GtkWidget *mem_addr_entry;
	GtkWidget *mem_count_spin;
	GtkWidget *wp_entry;
	GtkWidget *expr_entry;
	GtkWidget *expr_result_label;
	GtkTextBuffer *log_buf;
	GtkWidget *status_label;
	uint32_t mem_base;
	guint mem_words;
	bool mem_valid;
} App;

static App app;
static int selftest_mode = 0;
static int selftest_failed = 0;

/* ------------------------------------------------------------------ */
/* Small helpers                                                       */
/* ------------------------------------------------------------------ */

static void log_msg(const char *fmt, ...) {
	char buf[1024];
	char line[1100];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(buf, sizeof(buf), fmt, ap);
	va_end(ap);

	if(app.log_buf != NULL) {
		GtkTextIter end;
		GtkTextMark *mark;

		snprintf(line, sizeof(line), "%s\n", buf);
		gtk_text_buffer_get_end_iter(app.log_buf, &end);
		gtk_text_buffer_insert(app.log_buf, &end, line, -1);
		mark = gtk_text_buffer_get_insert(app.log_buf);
		gtk_text_view_scroll_mark_onscreen(GTK_TEXT_VIEW(app.log_view), mark);
	}
	printf("%s\n", buf);
	fflush(stdout);
}

static int buffer_contains(GtkTextBuffer *buffer, const char *needle) {
	GtkTextIter start, end;
	gchar *text;
	int found;

	gtk_text_buffer_get_bounds(buffer, &start, &end);
	text = gtk_text_buffer_get_text(buffer, &start, &end, FALSE);
	found = (strstr(text, needle) != NULL);
	g_free(text);
	return found;
}

static void update_status(void) {
	const char *state_text;
	char buf[256];

	if(temu_state == RUNNING) {
		state_text = "运行中";
	} else if(temu_state == END) {
		state_text = "已结束（END / HIT GOOD TRAP）";
	} else {
		state_text = "已暂停";
	}
	snprintf(buf, sizeof(buf), "状态：%s    PC = 0x%08x    程序：%s",
		state_text, cpu.pc, exec_file != NULL ? exec_file : "(unknown)");
	gtk_label_set_text(GTK_LABEL(app.status_label), buf);
}

/* ------------------------------------------------------------------ */
/* View refresh                                                        */
/* ------------------------------------------------------------------ */

static void refresh_registers(void) {
	GtkTreeIter iter;
	char name[64], hex[16], dec[16];
	int i;

	gtk_list_store_clear(app.reg_store);

	snprintf(hex, sizeof(hex), "0x%08x", cpu.pc);
	snprintf(dec, sizeof(dec), "%u", cpu.pc);
	gtk_list_store_append(app.reg_store, &iter);
	gtk_list_store_set(app.reg_store, &iter,
		0, "$pc", 1, hex, 2, dec, -1);

	for(i = 0; i < 32; i ++) {
		snprintf(name, sizeof(name), "%s ($r%d)", regfile[i], i);
		snprintf(hex, sizeof(hex), "0x%08x", cpu.gpr[i]._32);
		snprintf(dec, sizeof(dec), "%u", cpu.gpr[i]._32);
		gtk_list_store_append(app.reg_store, &iter);
		gtk_list_store_set(app.reg_store, &iter,
			0, name, 1, hex, 2, dec, -1);
	}
}

static void mem_fill_model(void) {
	GtkTreeIter iter;
	guint i;

	gtk_list_store_clear(app.mem_store);
	if(!app.mem_valid) {
		return;
	}
	for(i = 0; i < app.mem_words; i ++) {
		uint32_t a = app.mem_base + (uint32_t)(i * 4);
		uint32_t v = mem_read(a & 0x7FFFFFFFu, 4);
		char addr[16], word[16];

		snprintf(addr, sizeof(addr), "0x%08x", a);
		snprintf(word, sizeof(word), "0x%08x", v);
		gtk_list_store_append(app.mem_store, &iter);
		gtk_list_store_set(app.mem_store, &iter, 0, addr, 1, word, -1);
	}
}

static void refresh_watchpoints(void) {
	GtkTreeIter iter;
	WP *wp;

	gtk_list_store_clear(app.wp_store);
	for(wp = watchpoint_head(); wp != NULL; wp = wp->next) {
		char no[16], dec[16], hex[16];

		snprintf(no, sizeof(no), "%d", wp->NO);
		snprintf(dec, sizeof(dec), "%u", wp->value);
		snprintf(hex, sizeof(hex), "0x%08x", wp->value);
		gtk_list_store_append(app.wp_store, &iter);
		gtk_list_store_set(app.wp_store, &iter,
			0, no,
			1, wp->enabled ? "启用" : "已失效",
			2, dec,
			3, hex,
			4, wp->expression,
			-1);
	}
}

static void refresh_trace(void) {
	gchar *contents = NULL;
	gsize len = 0;
	const char *shown;

	if(g_file_get_contents("golden_trace.txt", &contents, &len, NULL) && contents != NULL) {
		shown = contents;
	} else {
		shown = "(尚未生成 golden_trace.txt)";
	}
	gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(app.trace_view)), shown, -1);
	if(contents != NULL) {
		g_free(contents);
	}
}

static void refresh_all(void) {
	refresh_registers();
	if(app.mem_valid) {
		mem_fill_model();
	}
	refresh_watchpoints();
	refresh_trace();
	update_status();
}

/* ------------------------------------------------------------------ */
/* Actions                                                             */
/* ------------------------------------------------------------------ */

static int snapshot_wps(WpSnap *out) {
	int n = 0;
	WP *wp;

	for(wp = watchpoint_head(); wp != NULL && n < NR_WP; wp = wp->next) {
		out[n].no = wp->NO;
		out[n].value = wp->value;
		out[n].enabled = wp->enabled;
		g_strlcpy(out[n].expression, wp->expression, WP_EXPR_LEN);
		n ++;
	}
	return n;
}

static void do_execute(uint32_t steps, bool is_run) {
	WpSnap before[NR_WP], after[NR_WP];
	int nb, na, i, j;
	uint32_t old_pc, new_pc;

	if(temu_state == END) {
		log_msg("程序已结束（END），请先点击“复位”再继续执行。");
		update_status();
		return;
	}

	nb = snapshot_wps(before);
	old_pc = cpu.pc;
	cpu_exec(steps);
	new_pc = cpu.pc;
	na = snapshot_wps(after);

	for(i = 0; i < nb; i ++) {
		const WpSnap *now = NULL;

		for(j = 0; j < na; j ++) {
			if(after[j].no == before[i].no) {
				now = &after[j];
				break;
			}
		}
		if(now == NULL || !before[i].enabled) {
			continue;
		}
		if(!now->enabled) {
			log_msg("监视点 %d 已停用：%s 在运行时失效，需删除重建。",
				before[i].no, before[i].expression);
		} else if(now->value != before[i].value) {
			log_msg("监视点 %d 触发：%s", before[i].no, before[i].expression);
			log_msg("  Old = %u (0x%08x)    New = %u (0x%08x)",
				before[i].value, before[i].value, now->value, now->value);
		}
	}

	if(temu_state == END) {
		/* cpu_exec() still adds 4 after the trap handler returns. */
		log_msg("HIT GOOD TRAP at PC = 0x%08x（程序执行结束）", new_pc - 4);
	} else if(is_run) {
		if(old_pc == new_pc) {
			log_msg("继续运行：未执行任何指令，仍停在 PC 0x%08x", new_pc);
		} else {
			log_msg("继续运行后在 PC 0x%08x 停止", new_pc);
		}
	} else if(steps == 1) {
		log_msg("单步：PC 0x%08x -> 0x%08x", old_pc, new_pc);
		if(assembly[0] != '\0') {
			log_msg("  指令：%s", assembly);
		}
	} else {
		log_msg("执行 %u 步后停止：PC 0x%08x -> 0x%08x", steps, old_pc, new_pc);
	}
}

static void do_reset(void) {
	char saved[NR_WP][WP_EXPR_LEN];
	int n = 0, restored = 0, i;
	WP *wp;

	for(wp = watchpoint_head(); wp != NULL && n < NR_WP; wp = wp->next) {
		g_strlcpy(saved[n], wp->expression, WP_EXPR_LEN);
		n ++;
	}
	while(watchpoint_head() != NULL) {
		delete_watchpoint(watchpoint_head()->NO);
	}

	if(golden_trace != NULL) {
		fclose(golden_trace);
		golden_trace = NULL;
	}
	golden_trace = fopen("golden_trace.txt", "w");
	if(golden_trace == NULL) {
		log_msg("复位失败：无法打开 golden_trace.txt（%s）", strerror(errno));
		return;
	}

	memset(hw_mem, 0, HW_MEM_SIZE);
	memset(cpu.gpr, 0, sizeof(cpu.gpr));
	temu_state = STOP;
	restart();
	temu_state = STOP;

	for(i = 0; i < n; i ++) {
		if(create_watchpoint(saved[i])) {
			restored ++;
		}
	}
	refresh_all();
	log_msg("已复位：清空内存与寄存器，重新载入 inst.bin / data.bin，恢复 %d/%d 个监视点",
		restored, n);
}

static void mem_apply(void) {
	const char *text;
	bool ok = false;
	uint32_t base, phys;
	guint n;

	if(app.mem_addr_entry == NULL) {
		return;
	}
	text = gtk_entry_get_text(GTK_ENTRY(app.mem_addr_entry));
	base = expr((char *)text, &ok);
	if(!ok) {
		log_msg("内存查看：地址表达式无效（%s）", text);
		return;
	}
	n = (guint)gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(app.mem_count_spin));
	if(n < 1) {
		n = 1;
	}
	phys = base & 0x7FFFFFFFu;
	if(phys >= HW_MEM_SIZE || n > (HW_MEM_SIZE - phys) / 4) {
		log_msg("内存查看：范围越界（起始 0x%08x，共 %u 个字）", base, n);
		return;
	}
	app.mem_base = base;
	app.mem_words = n;
	app.mem_valid = true;
	mem_fill_model();
}

static void wp_add_from_entry(void) {
	const char *text = gtk_entry_get_text(GTK_ENTRY(app.wp_entry));

	if(text == NULL || text[0] == '\0') {
		log_msg("监视点：表达式为空");
		return;
	}
	if(strlen(text) >= WP_EXPR_LEN) {
		log_msg("监视点：表达式过长（最多 %d 个字符）", WP_EXPR_LEN - 1);
		return;
	}
	if(create_watchpoint((char *)text)) {
		log_msg("已添加监视点：%s", text);
		gtk_entry_set_text(GTK_ENTRY(app.wp_entry), "");
	} else {
		log_msg("添加监视点失败：表达式无效或监视点池已满（最多 %d 个）", NR_WP);
	}
	refresh_watchpoints();
}

static void wp_delete_selected(void) {
	GtkTreeSelection *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(app.wp_view));
	GtkTreeModel *model;
	GtkTreeIter iter;
	gchar *no_text = NULL;
	int no;

	if(!gtk_tree_selection_get_selected(sel, &model, &iter)) {
		log_msg("请先在监视点列表中选中一项，再点击删除。");
		return;
	}
	gtk_tree_model_get(model, &iter, 0, &no_text, -1);
	no = no_text != NULL ? atoi(no_text) : -1;
	g_free(no_text);
	if(delete_watchpoint(no)) {
		log_msg("已删除监视点 %d", no);
	}
	refresh_watchpoints();
}

static void expr_eval_from_entry(void) {
	const char *text = gtk_entry_get_text(GTK_ENTRY(app.expr_entry));
	char buf[512];
	bool ok = false;
	uint32_t value;

	if(text == NULL || text[0] == '\0') {
		gtk_label_set_text(GTK_LABEL(app.expr_result_label), "请输入表达式");
		return;
	}
	value = expr((char *)text, &ok);
	if(ok) {
		snprintf(buf, sizeof(buf), "%s = %u (0x%08x)", text, value, value);
	} else {
		snprintf(buf, sizeof(buf), "无效表达式：%s（除零、未知寄存器或越界详见终端提示）", text);
	}
	gtk_label_set_text(GTK_LABEL(app.expr_result_label), buf);
}

/* ------------------------------------------------------------------ */
/* Signal handlers                                                     */
/* ------------------------------------------------------------------ */

static void on_step_clicked(GtkWidget *widget, gpointer data) {
	(void)widget;
	(void)data;
	do_execute(1, false);
	refresh_all();
}

static void on_run_clicked(GtkWidget *widget, gpointer data) {
	(void)widget;
	(void)data;
	do_execute(RUN_FOREVER, true);
	refresh_all();
}

static void on_reset_clicked(GtkWidget *widget, gpointer data) {
	(void)widget;
	(void)data;
	do_reset();
}

static void on_mem_refresh_clicked(GtkWidget *widget, gpointer data) {
	(void)widget;
	(void)data;
	mem_apply();
}

static void on_wp_add_clicked(GtkWidget *widget, gpointer data) {
	(void)widget;
	(void)data;
	wp_add_from_entry();
}

static void on_wp_delete_clicked(GtkWidget *widget, gpointer data) {
	(void)widget;
	(void)data;
	wp_delete_selected();
}

static void on_expr_eval_clicked(GtkWidget *widget, gpointer data) {
	(void)widget;
	(void)data;
	expr_eval_from_entry();
}

static void on_trace_refresh_clicked(GtkWidget *widget, gpointer data) {
	(void)widget;
	(void)data;
	refresh_trace();
}

static void on_window_destroy(GtkWidget *widget, gpointer data) {
	(void)widget;
	(void)data;
	if(golden_trace != NULL) {
		fclose(golden_trace);
		golden_trace = NULL;
	}
	gtk_main_quit();
}

/* ------------------------------------------------------------------ */
/* UI construction                                                     */
/* ------------------------------------------------------------------ */

static void add_text_column(GtkWidget *view, const char *title, int index) {
	GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
	GtkTreeViewColumn *column;

	g_object_set(G_OBJECT(renderer), "family", "Monospace", NULL);
	column = gtk_tree_view_column_new_with_attributes(title, renderer, "text", index, NULL);
	gtk_tree_view_column_set_resizable(column, TRUE);
	gtk_tree_view_append_column(GTK_TREE_VIEW(view), column);
}

static GtkWidget *wrap_scroll(GtkWidget *child) {
	GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);

	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw),
		GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
	gtk_container_add(GTK_CONTAINER(sw), child);
	gtk_widget_set_hexpand(sw, TRUE);
	gtk_widget_set_vexpand(sw, TRUE);
	return sw;
}

static GtkWidget *new_mono_text_view(GtkTextBuffer **out_buf) {
	GtkWidget *view = gtk_text_view_new();

	gtk_text_view_set_editable(GTK_TEXT_VIEW(view), FALSE);
	gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(view), FALSE);
	gtk_text_view_set_monospace(GTK_TEXT_VIEW(view), TRUE);
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), GTK_WRAP_WORD_CHAR);
	if(out_buf != NULL) {
		*out_buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));
	}
	return view;
}

static GtkWidget *build_registers_page(void) {
	GtkWidget *frame = gtk_frame_new("寄存器状态");
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);

	app.reg_store = gtk_list_store_new(3, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
	app.reg_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(app.reg_store));
	add_text_column(app.reg_view, "寄存器", 0);
	add_text_column(app.reg_view, "十六进制", 1);
	add_text_column(app.reg_view, "十进制", 2);
	gtk_box_pack_start(GTK_BOX(box), wrap_scroll(app.reg_view), TRUE, TRUE, 0);
	gtk_container_add(GTK_CONTAINER(frame), box);
	gtk_widget_set_size_request(frame, 390, -1);
	return frame;
}

static GtkWidget *build_memory_page(void) {
	GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	GtkWidget *btn = gtk_button_new_with_label("查看内存");

	app.mem_addr_entry = gtk_entry_new();
	gtk_entry_set_placeholder_text(GTK_ENTRY(app.mem_addr_entry), "地址表达式，如 0x80000000 或 $sp");
	gtk_entry_set_text(GTK_ENTRY(app.mem_addr_entry), "0x80000000");
	gtk_entry_set_width_chars(GTK_ENTRY(app.mem_addr_entry), 22);
	gtk_widget_set_hexpand(app.mem_addr_entry, TRUE);

	app.mem_count_spin = gtk_spin_button_new_with_range(1, 256, 1);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(app.mem_count_spin), 8);

	g_signal_connect(btn, "clicked", G_CALLBACK(on_mem_refresh_clicked), NULL);
	g_signal_connect(app.mem_addr_entry, "activate", G_CALLBACK(on_mem_refresh_clicked), NULL);

	gtk_box_pack_start(GTK_BOX(bar), gtk_label_new("起始地址"), FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(bar), app.mem_addr_entry, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(bar), gtk_label_new("字数"), FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(bar), app.mem_count_spin, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(bar), btn, FALSE, FALSE, 0);

	app.mem_store = gtk_list_store_new(2, G_TYPE_STRING, G_TYPE_STRING);
	app.mem_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(app.mem_store));
	add_text_column(app.mem_view, "地址", 0);
	add_text_column(app.mem_view, "32 位字（十六进制）", 1);

	gtk_box_pack_start(GTK_BOX(page), bar, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(page), wrap_scroll(app.mem_view), TRUE, TRUE, 0);
	return page;
}

static GtkWidget *build_watchpoint_page(void) {
	GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	GtkWidget *add_btn = gtk_button_new_with_label("添加监视点 (w)");
	GtkWidget *del_btn = gtk_button_new_with_label("删除选中 (d)");
	GtkWidget *hint = gtk_label_new("表达式值在每条指令后重新求值，发生变化时自动暂停；共 32 个槽位");
	gtk_label_set_xalign(GTK_LABEL(hint), 0.0f);

	app.wp_entry = gtk_entry_new();
	gtk_entry_set_placeholder_text(GTK_ENTRY(app.wp_entry), "如 $a0 == 0x80400100 或 *0x80400100");
	gtk_widget_set_hexpand(app.wp_entry, TRUE);
	g_signal_connect(app.wp_entry, "activate", G_CALLBACK(on_wp_add_clicked), NULL);
	g_signal_connect(add_btn, "clicked", G_CALLBACK(on_wp_add_clicked), NULL);
	g_signal_connect(del_btn, "clicked", G_CALLBACK(on_wp_delete_clicked), NULL);

	gtk_box_pack_start(GTK_BOX(bar), app.wp_entry, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(bar), add_btn, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(bar), del_btn, FALSE, FALSE, 0);

	app.wp_store = gtk_list_store_new(5, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING,
		G_TYPE_STRING, G_TYPE_STRING);
	app.wp_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(app.wp_store));
	add_text_column(app.wp_view, "编号", 0);
	add_text_column(app.wp_view, "状态", 1);
	add_text_column(app.wp_view, "值（十进制）", 2);
	add_text_column(app.wp_view, "值（十六进制）", 3);
	add_text_column(app.wp_view, "表达式", 4);
	gtk_tree_selection_set_mode(
		gtk_tree_view_get_selection(GTK_TREE_VIEW(app.wp_view)),
		GTK_SELECTION_SINGLE);

	gtk_box_pack_start(GTK_BOX(page), bar, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(page), hint, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(page), wrap_scroll(app.wp_view), TRUE, TRUE, 0);
	return page;
}

static GtkWidget *build_expr_page(void) {
	GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	GtkWidget *btn = gtk_button_new_with_label("计算 (p)");
	GtkWidget *hint = gtk_label_new(
		"支持：$r0..$r31 / $pc / $t0..$s8、十进制与 0x 十六进制、"
		"+ - * / %、<< >>、& | ^ ~、== != < <= > >=、&& || !、括号、一元 * 解引用；"
		"结果为 uint32_t，移位量取低 5 位，*expr 读取 (expr & 0x7FFFFFFF) 处的 32 位字。");
	gtk_label_set_line_wrap(GTK_LABEL(hint), TRUE);
	gtk_label_set_xalign(GTK_LABEL(hint), 0.0f);
	gtk_label_set_max_width_chars(GTK_LABEL(hint), 70);

	app.expr_entry = gtk_entry_new();
	gtk_entry_set_placeholder_text(GTK_ENTRY(app.expr_entry), "如 $t0 ^ 0xFF 或 *0x80400100 + 1");
	gtk_widget_set_hexpand(app.expr_entry, TRUE);
	g_signal_connect(app.expr_entry, "activate", G_CALLBACK(on_expr_eval_clicked), NULL);
	g_signal_connect(btn, "clicked", G_CALLBACK(on_expr_eval_clicked), NULL);

	gtk_box_pack_start(GTK_BOX(bar), app.expr_entry, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(bar), btn, FALSE, FALSE, 0);

	app.expr_result_label = gtk_label_new("等待输入表达式");
	gtk_label_set_xalign(GTK_LABEL(app.expr_result_label), 0.0f);
	gtk_label_set_selectable(GTK_LABEL(app.expr_result_label), TRUE);
	gtk_label_set_line_wrap(GTK_LABEL(app.expr_result_label), TRUE);

	gtk_box_pack_start(GTK_BOX(page), bar, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(page), app.expr_result_label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(page), hint, FALSE, FALSE, 0);
	return page;
}

static GtkWidget *build_trace_page(void) {
	GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	GtkWidget *btn = gtk_button_new_with_label("刷新 Golden Trace");
	GtkWidget *hint = gtk_label_new("格式：PC(8位十六进制) 目标寄存器号(2位) 写回值(8位)；每条写 GPR 指令一行，写 r0 不记录");
	gtk_label_set_xalign(GTK_LABEL(hint), 0.0f);
	GtkTextView *tv;

	g_signal_connect(btn, "clicked", G_CALLBACK(on_trace_refresh_clicked), NULL);
	gtk_box_pack_start(GTK_BOX(bar), btn, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(bar), hint, FALSE, FALSE, 0);

	app.trace_view = new_mono_text_view(NULL);
	tv = GTK_TEXT_VIEW(app.trace_view);
	gtk_text_view_set_left_margin(tv, 6);

	gtk_box_pack_start(GTK_BOX(page), bar, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(page), wrap_scroll(app.trace_view), TRUE, TRUE, 0);
	return page;
}

static void build_ui(const char *program) {
	GtkWidget *vbox, *toolbar, *paned, *notebook, *right;
	GtkWidget *step_btn, *run_btn, *reset_btn, *title_label;
	GtkWidget *log_frame, *log_sw, *status_box;
	char title[256];

	app.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
	snprintf(title, sizeof(title), "TEMU GUI - LoongArch32 指令集仿真器  [%s]", program);
	gtk_window_set_title(GTK_WINDOW(app.window), title);
	gtk_window_set_default_size(GTK_WINDOW(app.window), 1180, 820);
	g_signal_connect(app.window, "destroy", G_CALLBACK(on_window_destroy), NULL);

	vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	gtk_container_set_border_width(GTK_CONTAINER(vbox), 8);
	gtk_container_add(GTK_CONTAINER(app.window), vbox);

	toolbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	step_btn = gtk_button_new_with_label("单步 (si)");
	run_btn = gtk_button_new_with_label("继续运行 (c)");
	reset_btn = gtk_button_new_with_label("复位 (restart)");
	title_label = gtk_label_new("输入：当前目录 inst.bin / data.bin（ELF 请先经 convert 生成 .bin）");
	gtk_label_set_xalign(GTK_LABEL(title_label), 1.0f);
	gtk_widget_set_hexpand(title_label, TRUE);

	g_signal_connect(step_btn, "clicked", G_CALLBACK(on_step_clicked), NULL);
	g_signal_connect(run_btn, "clicked", G_CALLBACK(on_run_clicked), NULL);
	g_signal_connect(reset_btn, "clicked", G_CALLBACK(on_reset_clicked), NULL);

	gtk_box_pack_start(GTK_BOX(toolbar), step_btn, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(toolbar), run_btn, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(toolbar), reset_btn, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(toolbar), title_label, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), toolbar, FALSE, FALSE, 0);

	paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_set_vexpand(paned, TRUE);
	gtk_paned_pack1(GTK_PANED(paned), build_registers_page(), TRUE, FALSE);

	right = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	notebook = gtk_notebook_new();
	gtk_notebook_append_page(GTK_NOTEBOOK(notebook), build_memory_page(), gtk_label_new("内存查看"));
	gtk_notebook_append_page(GTK_NOTEBOOK(notebook), build_watchpoint_page(), gtk_label_new("监视点"));
	gtk_notebook_append_page(GTK_NOTEBOOK(notebook), build_expr_page(), gtk_label_new("表达式求值"));
	gtk_notebook_append_page(GTK_NOTEBOOK(notebook), build_trace_page(), gtk_label_new("Golden Trace"));
	gtk_box_pack_start(GTK_BOX(right), notebook, TRUE, TRUE, 0);
	gtk_paned_pack2(GTK_PANED(paned), right, TRUE, TRUE);
	gtk_paned_set_position(GTK_PANED(paned), 400);
	gtk_box_pack_start(GTK_BOX(vbox), paned, TRUE, TRUE, 0);

	log_frame = gtk_frame_new("运行日志");
	log_sw = wrap_scroll(new_mono_text_view(&app.log_buf));
	gtk_widget_set_vexpand(log_sw, FALSE);
	app.log_view = gtk_bin_get_child(GTK_BIN(log_sw));
	gtk_widget_set_size_request(log_sw, -1, 120);
	gtk_container_add(GTK_CONTAINER(log_frame), log_sw);
	gtk_box_pack_start(GTK_BOX(vbox), log_frame, FALSE, FALSE, 0);

	status_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	app.status_label = gtk_label_new("状态：初始化中");
	gtk_label_set_xalign(GTK_LABEL(app.status_label), 0.0f);
	gtk_label_set_selectable(GTK_LABEL(app.status_label), TRUE);
	gtk_box_pack_start(GTK_BOX(status_box), app.status_label, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(vbox), status_box, FALSE, FALSE, 0);
}

/* ------------------------------------------------------------------ */
/* Self test (runs automatically with --selftest under Xvfb)           */
/* ------------------------------------------------------------------ */

static gboolean selftest_run(gpointer data) {
	int failures = 0;
	int i;
	GtkTreeModel *wpm;
	GtkTreeIter wp_iter;

	(void)data;
#define CHECK(cond, msg) do { \
	if(cond) { printf("SELFTEST PASS: %s\n", msg); } \
	else { printf("SELFTEST FAIL: %s\n", msg); failures ++; } \
} while(0)

	CHECK(temu_state == STOP && cpu.pc == ENTRY_START, "initial state STOP at 0x80000000");

	for(i = 0; i < 4; i ++) {
		on_step_clicked(NULL, NULL);
	}
	CHECK(cpu.pc == 0x80000010, "four single steps advance PC to 0x80000010");
	CHECK(cpu.gpr[4]._32 == 0x80400000, "logic.S sets $a0 = 0x80400000");
	CHECK(cpu.gpr[5]._32 == 0x80400100, "logic.S sets $a1 = 0x80400100");
	CHECK(cpu.gpr[23]._32 == 0x804001ff, "logic.S sets $s0 = 0x804001ff");

	on_run_clicked(NULL, NULL);
	CHECK(temu_state == END, "continue reaches HIT GOOD TRAP state END");
	CHECK(buffer_contains(app.log_buf, "HIT GOOD TRAP at PC = 0x80000010"),
		"log reports HIT GOOD TRAP at 0x80000010");

	on_reset_clicked(NULL, NULL);
	CHECK(temu_state == STOP && cpu.pc == ENTRY_START, "reset restores STOP at 0x80000000");
	CHECK(cpu.gpr[23]._32 == 0 && cpu.gpr[4]._32 == 0, "reset clears GPRs");

	gtk_entry_set_text(GTK_ENTRY(app.wp_entry), "$pc");
	on_wp_add_clicked(NULL, NULL);
	CHECK(watchpoint_head() != NULL && strcmp(watchpoint_head()->expression, "$pc") == 0,
		"watchpoint added through GUI entry");
	on_step_clicked(NULL, NULL);
	CHECK(cpu.pc == 0x80000004, "step after adding watchpoint executes exactly one instruction");
	CHECK(watchpoint_head() != NULL && watchpoint_head()->value == 0x80000004,
		"watchpoint value refreshed after trigger");
	CHECK(buffer_contains(app.log_buf, "监视点 0 触发"), "log records watchpoint trigger");
	CHECK(buffer_contains(gtk_text_view_get_buffer(GTK_TEXT_VIEW(app.trace_view)),
		"80000000 04 80400000"), "Golden Trace view shows first write record");

	wpm = GTK_TREE_MODEL(app.wp_store);
	if(gtk_tree_model_get_iter_first(wpm, &wp_iter)) {
		gtk_tree_selection_select_iter(
			gtk_tree_view_get_selection(GTK_TREE_VIEW(app.wp_view)), &wp_iter);
		on_wp_delete_clicked(NULL, NULL);
	}
	CHECK(watchpoint_head() == NULL && gtk_tree_model_iter_n_children(wpm, NULL) == 0,
		"selected watchpoint deleted");

	gtk_entry_set_text(GTK_ENTRY(app.expr_entry), "0xF0&0x3C");
	on_expr_eval_clicked(NULL, NULL);
	CHECK(strstr(gtk_label_get_text(GTK_LABEL(app.expr_result_label)), "48 (0x00000030)") != NULL,
		"expression 0xF0&0x3C evaluates to 48");

	gtk_entry_set_text(GTK_ENTRY(app.mem_addr_entry), "0x80000000");
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(app.mem_count_spin), 4);
	on_mem_refresh_clicked(NULL, NULL);
	CHECK(gtk_tree_model_iter_n_children(GTK_TREE_MODEL(app.mem_store), NULL) == 4,
		"memory view lists 4 words at 0x80000000");
	{
		GtkTreeIter mit;
		gchar *word_hex = NULL;
		char expr_text[64];

		if(gtk_tree_model_get_iter_first(GTK_TREE_MODEL(app.mem_store), &mit)) {
			gtk_tree_model_get(GTK_TREE_MODEL(app.mem_store), &mit, 1, &word_hex, -1);
		}
		snprintf(expr_text, sizeof(expr_text), "*0x80000000");
		gtk_entry_set_text(GTK_ENTRY(app.expr_entry), expr_text);
		on_expr_eval_clicked(NULL, NULL);
		CHECK(word_hex != NULL &&
			strstr(gtk_label_get_text(GTK_LABEL(app.expr_result_label)), word_hex) != NULL,
			"dereference expression equals memory view first word");
		g_free(word_hex);
	}

#undef CHECK
	printf("SELFTEST %s: %d failure(s)\n", failures == 0 ? "PASSED" : "FAILED", failures);
	fflush(stdout);
	selftest_failed = failures != 0;
	gtk_main_quit();
	return G_SOURCE_REMOVE;
}

/* ------------------------------------------------------------------ */
/* Entry point                                                         */
/* ------------------------------------------------------------------ */

int main(int argc, char *argv[]) {
	char *prog_argv[2];
	const char *program = "inst.bin";
	int i;

	for(i = 1; i < argc; i ++) {
		if(strcmp(argv[i], "--selftest") == 0) {
			selftest_mode = 1;
		} else if(argv[i][0] != '-') {
			program = argv[i];
		}
	}

	/* init_monitor() uses argv[1] as the program name shown in the banner. */
	prog_argv[0] = argv[0];
	prog_argv[1] = (char *)program;
	init_monitor(2, prog_argv);

	restart();
	temu_state = STOP;

	golden_trace = fopen("golden_trace.txt", "w");
	if(golden_trace == NULL) {
		perror("open golden_trace.txt");
		return 1;
	}

	gtk_init(&argc, &argv);
	build_ui(program);
	refresh_registers();
	refresh_watchpoints();
	refresh_trace();
	mem_apply();
	update_status();
	log_msg("初始化完成：已载入 inst.bin / data.bin，PC = 0x%08x", cpu.pc);
	gtk_widget_show_all(app.window);

	if(selftest_mode) {
		g_timeout_add(300, selftest_run, NULL);
	}

	gtk_main();

	if(golden_trace != NULL) {
		fclose(golden_trace);
		golden_trace = NULL;
	}
	return selftest_failed ? 1 : 0;
}
