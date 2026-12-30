#ifndef AST_H_
#define AST_H_

#include "prelude.h"
#include "logging.h"
#include "lexer.h"


#ifndef AST_ARENA_CAP
#	define AST_ARENA_CAP (1 << 20) // 1MB
#endif

static inline void *ast_arena_alloc(size_t n) {
	static char arena[AST_ARENA_CAP] = {0};
	static size_t arena_counter = 0;

	ASSERT(arena_counter + n <= AST_ARENA_CAP, "AST arena overflow");

	void *ptr = arena + arena_counter;
	arena_counter += n;
	
	return ptr;
}


typedef enum {
	AST_ROOT, // file top level

	// term = ident | string | int | float
	AST_IDENT,
	AST_STRING,
	AST_INT,
	AST_FLOAT,
	
	// expr = term | unary | binary | list | codeblock
	// statement = expr | keyword , ? whatever ?
	AST_UNARY_PREFIX,  // op , expr
	AST_UNARY_POSTFIX, // expr , op
	AST_BINARY,        // expr , op , expr
	AST_SUBSCRIPT,     // expr , '[' , expr , ']'
	AST_LIST,          // '[' , { expr , ',' } , ']'
	AST_CODEBLOCK,     // '{' , { statement , ';' } , '}'
} ast_type_e;

#define AST_BASE_FIELDS		\
	ast_type_e type;		\
	logging_location_s loc

typedef struct {
	AST_BASE_FIELDS;
} ast_node_s;

typedef struct ast_root ast_root_s;
struct ast_root {
	ast_node_s *node;
	ast_root_s /* nullable */ *next;
};

// term

typedef struct {
	AST_BASE_FIELDS;
	string_view_s name;
} ast_ident_s;

typedef struct {
	AST_BASE_FIELDS;
	string_view_s value;
} ast_string_s;

typedef struct {
	AST_BASE_FIELDS;
	double value;
} ast_float_s;

typedef struct {
	AST_BASE_FIELDS;
	uint64_t value;
} ast_int_s;

// non-term

typedef struct {
	AST_BASE_FIELDS;
	lexer_operator_e op;
	ast_node_s *operand;
} ast_unary_prefix_s;

typedef struct {
	AST_BASE_FIELDS;
	lexer_operator_e op;
	ast_node_s *operand;
} ast_unary_postfix_s;

typedef struct {
	AST_BASE_FIELDS;
	lexer_operator_e op;
	ast_node_s *lhs;
	ast_node_s /* nullable */ *rhs;
} ast_binary_s;

typedef struct {
	AST_BASE_FIELDS;
	ast_node_s *base;
	ast_node_s *index;
} ast_subscript_s;

typedef struct ast_list_item ast_list_item_s;
struct ast_list_item {
	ast_node_s *expr;
	ast_list_item_s /* nullable */ *next;
};

typedef struct {
	AST_BASE_FIELDS;
	size_t items_len;
	ast_list_item_s /* nullable */ *items;
} ast_list_s;

typedef struct ast_codeblock_member ast_codeblock_member_s;
struct ast_codeblock_member {
	ast_node_s *statement;
	ast_codeblock_member_s /* nullable */ *next;
};

typedef struct {
	AST_BASE_FIELDS;
	size_t members_len;
	ast_codeblock_member_s /* nullable */ *members;
} ast_codeblock_s;

typedef struct {
	size_t left, right;
} ast_binary_bp_s;

static ast_binary_bp_s ast_binary_bp[LEXER_OP_COUNT] = {
	[LEXER_OP_PLUS]  = { 1, 2 },
	[LEXER_OP_MINUS] = { 1, 2 },
	[LEXER_OP_STAR]  = { 3, 4 },
};

static size_t ast_prefix_bp[LEXER_OP_COUNT] = {
	[LEXER_OP_MINUS] = 5,
	[LEXER_OP_INC] = 6,
};

static size_t ast_postfix_bp[LEXER_OP_COUNT] = {
	[LEXER_OP_INC] = 6,
};

// statements
/* TO BE IMPELEMENTED */


static ast_node_s *ast_term(lexer_s *l);
static ast_unary_prefix_s *ast_unary_prefix(lexer_s *l);
static ast_unary_postfix_s *ast_unary_postfix(lexer_s *l, ast_node_s *lhs);
static ast_subscript_s *ast_subscript(lexer_s *l, ast_node_s *base);
static ast_binary_s *ast_binary(lexer_s *l, ast_node_s *lhs);
static ast_list_s *ast_list(lexer_s *l);

static ast_node_s *ast_expr(lexer_s *l, size_t min_bp);


static ast_node_s *ast_term(lexer_s *l) {
	token_s tok = {0};
	if (!lexer_get_token(l, &tok))
		ASSERT(false, "Unexpected end of file");

	switch (tok.type) {
		case TOKEN_IDENT: {
			ast_ident_s *ident = ast_arena_alloc(sizeof(ast_ident_s));
			ident->type = AST_IDENT;
			ident->loc  = tok.loc;
			ident->name = tok.ident;
			return (ast_node_s *)ident;
		} break;
		case TOKEN_STRING: {
			ast_string_s *string = ast_arena_alloc(sizeof(ast_string_s));
			string->type  = AST_STRING;
			string->loc   = tok.loc;
			string->value = tok.string;
			return (ast_node_s *)string;
		} break;
		case TOKEN_INT: {
			ast_int_s *integer = ast_arena_alloc(sizeof(ast_int_s));
			integer->type  = AST_INT;
			integer->loc   = tok.loc;
			integer->value = tok.integer;
			return (ast_node_s *)integer;
		} break;
		case TOKEN_FLOAT: {
			ast_float_s *floating = ast_arena_alloc(sizeof(ast_float_s));
			floating->type  = AST_FLOAT;
			floating->loc   = tok.loc;
			floating->value = tok.floating;
			return (ast_node_s *)floating;
		} break;
		default: {
			logging_tracef(LOG_ERROR, tok.loc, "Expected term");
			logging_abort();
		} break;
	}
	
	UNREACHABLE;
}


static ast_unary_prefix_s *ast_unary_prefix(lexer_s *l) {
	token_s tok = {0};

	if (!lexer_get_token(l, &tok))
		ASSERT(false, "Unexpected end of file");

	size_t bp = ast_prefix_bp[tok.operator];
	if (bp == 0) {
		string_view_s op = lexer_operators[tok.operator];
		logging_tracef(LOG_ERROR, tok.loc, "%.*s is not a prefix operator", (int)op.len, op.data);
		logging_abort();
	}

	ast_unary_prefix_s *unop = ast_arena_alloc(sizeof(ast_unary_prefix_s));
	unop->type    = AST_UNARY_PREFIX;
	unop->loc     = tok.loc;
	unop->op      = tok.operator;
	unop->operand = ast_expr(l, bp);
	
	return unop;
}


static ast_unary_postfix_s *ast_unary_postfix(lexer_s *l, ast_node_s *lhs) {
	token_s tok = {0};

	if (!lexer_get_token(l, &tok))
		ASSERT(false, "Unexpected end of file");

	if (ast_postfix_bp[tok.operator] == 0) {
		string_view_s op = lexer_operators[tok.operator];
		logging_tracef(LOG_ERROR, tok.loc, "%.*s is not a postfix operator", (int)op.len, op.data);
		logging_abort();
	}

	ast_unary_postfix_s *unop = ast_arena_alloc(sizeof(ast_unary_postfix_s));
	unop->type    = AST_UNARY_POSTFIX;
	unop->loc     = tok.loc;
	unop->op      = tok.operator;
	unop->operand = lhs;
	
	return unop;
}


static ast_binary_s *ast_binary(lexer_s *l, ast_node_s *lhs) {
	token_s tok = {0};

	if (!lexer_get_token(l, &tok))
		ASSERT(false, "Unexpected end of file");

	ast_binary_bp_s binop_bp = ast_binary_bp[tok.operator];
	if (binop_bp.left == 0 && binop_bp.right == 0) {
		string_view_s op = lexer_operators[tok.operator];
		logging_tracef(LOG_ERROR, tok.loc, "%.*s is not a binary operator", (int)op.len, op.data);
		logging_abort();
	}

	ast_binary_s *binop = ast_arena_alloc(sizeof(ast_binary_s));
	binop->type = AST_BINARY;
	binop->loc  = tok.loc;
	binop->op   = tok.operator;
	binop->lhs  = lhs;
	binop->rhs  = ast_expr(l, binop_bp.right);

	return binop;
}


static ast_subscript_s *ast_subscript(lexer_s *l, ast_node_s *base) {
	token_s tok = {0};

	if (!lexer_get_token(l, &tok) || !token_eq(&tok, TOKEN_PUNCT, '[')) {
		logging_tracef(LOG_ERROR, tok.loc, "Expected '['");
		logging_abort();
	}
	
	ast_subscript_s *sub = ast_arena_alloc(sizeof(ast_subscript_s));
	sub->type  = AST_SUBSCRIPT;
	sub->loc   = tok.loc;
	sub->base  = base;
	sub->index = ast_expr(l, 0);

	if (!lexer_get_token(l, &tok) || !token_eq(&tok, TOKEN_PUNCT, ']')) {
		logging_tracef(LOG_ERROR, tok.loc, "Expected ']'");
		logging_abort();
	}
	
	return sub;
}


static ast_list_s *ast_list(lexer_s *l) {
	token_s tok = {0};

	if (!lexer_get_token(l, &tok) || !token_eq(&tok, TOKEN_PUNCT, '['))
		ASSERT(false, "Unexpected end of file");
	
	ast_list_s *list = ast_arena_alloc(sizeof(ast_list_s));
	list->type = AST_LIST;
	list->loc = tok.loc;
	list->items_len = 0;
	list->items = NULL;

	if (lexer_peek_token(l, &tok) && token_eq(&tok, TOKEN_PUNCT, ']')) {
		lexer_skip_token(l);
		return list;
	}

	ast_list_item_s *item = ast_arena_alloc(sizeof(ast_list_item_s));
	item->expr = ast_expr(l, 0);

	list->items = item;
	list->items_len = 1;

	while (lexer_peek_token(l, &tok) && !token_eq(&tok, TOKEN_PUNCT, ']')) {
		if (!token_eq(&tok, TOKEN_PUNCT, ',')) {
			logging_tracef(LOG_ERROR, tok.loc, "Expected ','");
			logging_abort();
		}

		lexer_skip_token(l);
		if (lexer_peek_token(l, &tok) && token_eq(&tok, TOKEN_PUNCT, ']')) break;

		list->items_len += 1;
		item->next = ast_arena_alloc(sizeof(*item));
		item = item->next;
		item->expr = ast_expr(l, 0);
	}

	if (!lexer_get_token(l, &tok) || !token_eq(&tok, TOKEN_PUNCT, ']')) {
		logging_tracef(LOG_ERROR, tok.loc, "Expected ']'");
		logging_abort();
	}

	return list;
}


static ast_node_s *ast_expr(lexer_s *l, size_t min_bp) {
	token_s tok = {0};

	if (!lexer_peek_token(l, &tok))
		ASSERT(false, "Unexpected end of file");

	ast_node_s *lhs = NULL;

	switch (tok.type) {
		case TOKEN_IDENT:
		case TOKEN_STRING:
		case TOKEN_INT:
		case TOKEN_FLOAT: {
			lhs = ast_term(l);
		} break;
		case TOKEN_OPERATOR: {
			lhs = (ast_node_s *)ast_unary_prefix(l);
		} break;
		case TOKEN_PUNCT: {
			switch (tok.punct) {
				case '(': {
					lexer_skip_token(l);
					lhs = ast_expr(l, 0);
		
					if (!lexer_get_token(l, &tok) || !token_eq(&tok, TOKEN_PUNCT, ')')) {
						logging_tracef(LOG_ERROR, tok.loc, "Expected ')'");
						logging_abort();
					}
				} break;
				case '[': {
					lhs = (ast_node_s *)ast_list(l);
				} break;
				case '{': {
					ASSERT(false, "Codeblocks are not implemented");
				} break;
				default: {
					logging_tracef(LOG_ERROR, tok.loc, "Unexpected punctuation mark");
					logging_abort();
				} break;
			}
		} break;
		default: {
			logging_tracef(LOG_ERROR, tok.loc, "Unexpected token type");
			logging_abort();
		} break;
	}

	while (lexer_peek_token(l, &tok)) {
		if (token_eq(&tok, TOKEN_PUNCT, '[')) {
			lhs = (ast_node_s *)ast_subscript(l, lhs);
			continue;
		}

		if (tok.type != TOKEN_OPERATOR) break;

		size_t unop_bp = ast_postfix_bp[tok.operator];
		if (unop_bp != 0) {
			if (unop_bp < min_bp) break;
			lhs = (ast_node_s *)ast_unary_postfix(l, lhs);
			continue;
		}

		ast_binary_bp_s binop_bp = ast_binary_bp[tok.operator];
		if (binop_bp.left != 0 && binop_bp.right != 0) {
			if (binop_bp.left < min_bp) break;
			lhs = (ast_node_s *)ast_binary(l, lhs);
			continue;
		}
		
		break;
	}

	return lhs;
}


#endif // AST_H_

