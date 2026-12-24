#include "temu.h"

/* We use the POSIX regex functions to process regular expressions.
 * Type 'man regex' for more information about POSIX regex functions.
 */
#include <sys/types.h>
#include <regex.h>
#include <stdlib.h>
#include <errno.h>
#include "burst.h"

enum {
	NOTYPE = 256, EQ, NEQ, LE, GE, LT, GT, AND, OR, NOT,
	SHL, SHR, BAND, BOR, BXOR, BITNOT, MOD, NUM, REG
};

static struct rule {
	char *regex;
	int token_type;
} rules[] = {

	/* Order matters: the first rule that matches at the current position wins,
	 * so longer operators (==, !=, ||, &&, <=, >=, <<, >>) and hex numbers
	 * must come before their shorter prefixes (=, !, |, &, <, >).
	 */

	{"[ \t]+",		NOTYPE},	// spaces
	{"0[xX][0-9a-fA-F]+",	NUM},		// hex number, e.g. 0x80000000
	{"[0-9]+",		NUM},		// decimal number
	{"\\$[a-zA-Z0-9]+",	REG},		// register, e.g. $t0 / $pc / $r12
	{"\\|\\|",		OR},		// logical or
	{"&&",			AND},		// logical and
	{"==",			EQ},		// equal
	{"!=",			NEQ},		// not equal
	{"<=",			LE},		// less or equal (unsigned)
	{">=",			GE},		// greater or equal (unsigned)
	{"<<",			SHL},		// shift left
	{">>",			SHR},		// shift right (logical)
	{"!",			NOT},		// logical not
	{"~",			BITNOT},	// bitwise not
	{"&",			BAND},		// bitwise and
	{"\\|",			BOR},		// bitwise or
	{"\\^",			BXOR},		// bitwise xor
	{"<",			LT},		// less than (unsigned)
	{">",			GT},		// greater than (unsigned)
	{"\\+",			'+'},		// plus
	{"-",			'-'},		// minus
	{"\\*",			'*'},		// multiply or unary dereference
	{"/",			'/'},		// divide
	{"%",			MOD},		// modulo
	{"\\(",			'('},		// left parenthesis
	{"\\)",			')'}		// right parenthesis
};

#define NR_REGEX (sizeof(rules) / sizeof(rules[0]) )

static regex_t re[NR_REGEX];

/* Rules are used for many times.
 * Therefore we compile them only once before any usage.
 */
void init_regex() {
	int i;
	char error_msg[128];
	int ret;

	for(i = 0; i < NR_REGEX; i ++) {
		ret = regcomp(&re[i], rules[i].regex, REG_EXTENDED);
		if(ret != 0) {
			regerror(ret, &re[i], error_msg, 128);
			Assert(ret == 0, "regex compilation failed: %s\n%s", error_msg, rules[i].regex);
		}
	}
}

#define MAX_TOKEN 32
#define MAX_TOKEN_STR 32

typedef struct token {
	int type;
	char str[MAX_TOKEN_STR];
} Token;

Token tokens[MAX_TOKEN];
int nr_token;

static bool make_token(char *e) {
	int position = 0;
	int i;
	regmatch_t pmatch;

	nr_token = 0;

	while(e[position] != '\0') {
		/* Try all rules one by one. */
		for(i = 0; i < NR_REGEX; i ++) {
			if(regexec(&re[i], e + position, 1, &pmatch, 0) == 0 && pmatch.rm_so == 0) {
				char *substr_start = e + position;
				int substr_len = pmatch.rm_eo;

				position += substr_len;

				switch(rules[i].token_type) {
					case NOTYPE:
						/* whitespace: nothing to record */
						break;
					default:
						if(nr_token >= MAX_TOKEN) {
							printf("expression too complex: more than %d tokens\n", MAX_TOKEN);
							return false;
						}
						if(substr_len > MAX_TOKEN_STR - 1) {
							printf("expression token exceeds %d characters\n", MAX_TOKEN_STR - 1);
							return false;
						}
						tokens[nr_token].type = rules[i].token_type;
						memcpy(tokens[nr_token].str, substr_start, substr_len);
						tokens[nr_token].str[substr_len] = '\0';
						nr_token ++;
						break;
				}

				break;
			}
		}

		if(i == NR_REGEX) {
			printf("no match at position %d\n%s\n%*.s^\n", position, e, position, "");
			return false;
		}
	}

	return true;
}

/* Parse a numeric literal: 0x-prefixed hex, otherwise decimal.
 * A leading zero does NOT mean octal here -- a debugger user typing 010
 * almost always means ten, not eight.
 */
static bool parse_num(const char *s, uint32_t *out) {
	const char *p = s;
	int base = 10;
	char *end;
	unsigned long v;

	if(p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
		base = 16;
		p += 2;
		if(*p == '\0') {
			return false;
		}
	}

	errno = 0;
	v = strtoul(p, &end, base);
	if(end == p || *end != '\0' || errno == ERANGE) {
		return false;
	}
	if(v > 0xFFFFFFFFul) {
		printf("number 0x%lx does not fit in 32 bits\n", v);
		return false;
	}

	*out = (uint32_t)v;
	return true;
}

/* Resolve a register token to its current value.
 * Accepts the names in regfile[] ($t0 .. $s8), plus $pc and the raw
 * $r0 .. $r31 aliases used by the LoongArch manual.
 */
static bool reg_value(const char *name, uint32_t *out) {
	int i;

	if(strcmp(name, "$pc") == 0) {
		*out = cpu.pc;
		return true;
	}

	if((name[1] == 'r' || name[1] == 'R') && name[2] != '\0') {
		char *end;
		long idx;

		errno = 0;
		idx = strtol(name + 2, &end, 10);
		if(errno != ERANGE && *end == '\0' && idx >= 0 && idx < 32) {
			*out = cpu.gpr[idx]._32;
			return true;
		}
	}

	for(i = 0; i < 32; i ++) {
		if(strcmp(name, regfile[i]) == 0) {
			*out = cpu.gpr[i]._32;
			return true;
		}
	}

	return false;
}

static bool token_value(int i, uint32_t *out) {
	switch(tokens[i].type) {
		case NUM:
			return parse_num(tokens[i].str, out);
		case REG:
			return reg_value(tokens[i].str, out);
		default:
			return false;
	}
}

/* Binding power of a binary operator; 0 means "not a binary operator".
 * Mirrors C precedence, from lowest to highest; all binary operators are
 * left-associative in eval(). */
static int precedence(int type) {
	switch(type) {
		case OR:			return 1;
		case AND:			return 2;
		case BOR:			return 3;
		case BXOR:			return 4;
		case BAND:			return 5;
		case EQ: case NEQ:		return 6;
		case LT: case LE: case GT: case GE:	return 7;
		case SHL: case SHR:		return 8;
		case '+': case '-':		return 9;
		case '*': case '/': case MOD:	return 10;
		default:			return 0;
	}
}

/* Is the operator at index i a unary prefix (+x / -x / !x / ~x / *x)
 * rather than binary? A '*' is dereference exactly when an operand is
 * expected at this position: at the start, after '(' or after another
 * operator. Otherwise it is multiplication (e.g. "2 * $t0"). */
static bool is_unary(int i, int p) {
	int t = tokens[i].type;

	if(t != '+' && t != '-' && t != NOT && t != BITNOT && t != '*') {
		return false;
	}
	if(i == p) {
		return true;
	}
	if(tokens[i - 1].type == '(' || tokens[i - 1].type == NOT ||
			tokens[i - 1].type == BITNOT) {
		return true;
	}
	return precedence(tokens[i - 1].type) > 0;
}

/* Find the root operator of tokens[p..q]: the binary operator with the
 * lowest precedence outside any parentheses. On a tie we take the RIGHTMOST
 * one, which makes the operators left-associative (a-b-c == (a-b)-c).
 */
static int find_dominant_op(int p, int q) {
	int i;
	int level = 0;
	int ret = -1;
	int best = 100;

	for(i = p; i <= q; i ++) {
		int t = tokens[i].type;
		int prec;

		if(t == '(') { level ++; continue; }
		if(t == ')') { level --; continue; }
		if(level != 0) { continue; }
		if(is_unary(i, p)) { continue; }

		prec = precedence(t);
		if(prec == 0) { continue; }

		if(prec <= best) {
			best = prec;
			ret = i;
		}
	}

	return ret;
}

/* True when tokens[p..q] is exactly one pair of matching parentheses. */
static bool check_parentheses(int p, int q) {
	int i;
	int level = 0;

	if(tokens[p].type != '(' || tokens[q].type != ')') {
		return false;
	}

	for(i = p; i <= q; i ++) {
		if(tokens[i].type == '(') {
			level ++;
		}
		else if(tokens[i].type == ')') {
			level --;
			if(level == 0) {
				/* the opening paren closes before q -> not a single pair */
				return i == q;
			}
		}
	}

	return false;
}

static uint32_t eval(int p, int q, bool *success, bool evaluate) {
	int op;
	int t;

	if(p > q) {
		*success = false;
		return 0;
	}

	if(check_parentheses(p, q)) {
		return eval(p + 1, q - 1, success, evaluate);
	}

	op = find_dominant_op(p, q);

	if(op == -1) {
		uint32_t v;

		if(p == q) {
			if(!token_value(p, &v)) {
				if(tokens[p].type == REG) {
					printf("unknown register '%s'\n", tokens[p].str);
				} else {
					printf("invalid operand '%s'\n", tokens[p].str);
				}
				*success = false;
				return 0;
			}
			return v;
		}

		/* must be a unary prefix operator */
		t = tokens[p].type;
		if(t != '+' && t != '-' && t != NOT && t != BITNOT && t != '*') {
			printf("invalid expression near '%s'\n", tokens[p].str);
			*success = false;
			return 0;
		}

		v = eval(p + 1, q, success, evaluate);
		if(!*success) {
			return 0;
		}

		if(t == '-') {
			return 0u - v;
		}
		if(t == NOT) {
			return (v == 0) ? 1 : 0;
		}
		if(t == BITNOT) {
			return ~v;
		}
		if(t == '*') {
			uint32_t phys;
			uint32_t off;

			/* Skipped short-circuit branch: parse only, no memory access. */
			if(!evaluate) {
				return 0;
			}
			/* Dereference reads one 32-bit word at the physical address
			 * (highest bit cleared, like instruction fetch and `x`). */
			phys = v & 0x7FFFFFFFu;
			off = phys & (BURST_LEN - 1);
			if(phys >= HW_MEM_SIZE || phys + 4 > HW_MEM_SIZE ||
					(off + 4 > BURST_LEN && phys + BURST_LEN >= HW_MEM_SIZE)) {
				printf("cannot dereference 0x%08x: address out of memory range\n", v);
				*success = false;
				return 0;
			}
			return mem_read(phys, 4);
		}
		return v;
	}

	{
		uint32_t v1 = eval(p, op - 1, success, evaluate);
		uint32_t v2;
		bool evaluate_right = evaluate;

		if(!*success) {
			return 0;
		}

		/* Parse the skipped operand too, so malformed expressions still fail. */
		if((tokens[op].type == AND && v1 == 0) ||
				(tokens[op].type == OR && v1 != 0)) {
			evaluate_right = false;
		}
		v2 = eval(op + 1, q, success, evaluate_right);
		if(!*success) {
			return 0;
		}
		if(!evaluate) {
			return 0;
		}

		switch(tokens[op].type) {
			case '+':	return v1 + v2;
			case '-':	return v1 - v2;
			case '*':	return v1 * v2;
			case '/':
				if(v2 == 0) {
					printf("division by zero\n");
					*success = false;
					return 0;
				}
				return v1 / v2;
			case MOD:
				if(v2 == 0) {
					printf("modulo by zero\n");
					*success = false;
					return 0;
				}
				return v1 % v2;
			case SHL:	return v1 << (v2 & 31);
			case SHR:	return v1 >> (v2 & 31);
			case BAND:	return v1 & v2;
			case BXOR:	return v1 ^ v2;
			case BOR:	return v1 | v2;
			case LT:	return (v1 < v2) ? 1 : 0;
			case LE:	return (v1 <= v2) ? 1 : 0;
			case GT:	return (v1 > v2) ? 1 : 0;
			case GE:	return (v1 >= v2) ? 1 : 0;
			case EQ:	return (v1 == v2) ? 1 : 0;
			case NEQ:	return (v1 != v2) ? 1 : 0;
			case AND:	return ((v1 != 0) && (v2 != 0)) ? 1 : 0;
			case OR:	return ((v1 != 0) || (v2 != 0)) ? 1 : 0;
			default:
				*success = false;
				return 0;
		}
	}
}

uint32_t expr(char *e, bool *success) {
	uint32_t val;

	if(!make_token(e)) {
		*success = false;
		return 0;
	}

	if(nr_token == 0) {
		*success = false;
		return 0;
	}

	*success = true;
	val = eval(0, nr_token - 1, success, true);
	if(!*success) {
		return 0;
	}

	return val;
}
