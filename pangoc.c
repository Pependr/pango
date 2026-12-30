#include "lexer.h"
#include "ast.h"

#define INDENT "\x1b[%luC"

static void print_ast(ast_node_s *ast, size_t indent) {
	switch (ast->type) {
		case AST_IDENT: {
			ast_ident_s *ident = (ast_ident_s *)ast;
			printf(INDENT"%.*s\n", indent, (int)ident->name.len, ident->name.data);
		} break;
		case AST_STRING: {
			ast_string_s *string = (ast_string_s *)ast;
			printf(INDENT"\"%.*s\"\n", indent, (int)string->value.len, string->value.data);
		} break;
		case AST_INT: {
			ast_int_s *integer = (ast_int_s *)ast;
			printf(INDENT"%lu\n", indent, integer->value);
		} break;
		case AST_FLOAT: {
			ast_float_s *floating = (ast_float_s *)ast;
			printf(INDENT"%lf\n", indent, floating->value);
		} break;
		case AST_BINARY: {
			ast_binary_s *binop = (ast_binary_s *)ast;
			string_view_s op = lexer_operators[binop->op];
			printf(INDENT"%.*s\n", indent, (int)op.len, op.data);
			print_ast(binop->lhs, indent + 4);
			print_ast(binop->rhs, indent + 4);
		} break;
		case AST_UNARY_PREFIX: {
			ast_unary_prefix_s *unop = (ast_unary_prefix_s *)ast;
			string_view_s op = lexer_operators[unop->op];
			printf(INDENT"%.*sx\n", indent, (int)op.len, op.data);
			print_ast(unop->operand, indent + 4);
		} break;
		case AST_UNARY_POSTFIX: {
			ast_unary_postfix_s *unop = (ast_unary_postfix_s *)ast;
			string_view_s op = lexer_operators[unop->op];
			printf(INDENT"x%.*s\n", indent, (int)op.len, op.data);
			print_ast(unop->operand, indent + 4);
		} break;
		case AST_SUBSCRIPT: {
			ast_subscript_s *sub = (ast_subscript_s *)ast;
			printf(INDENT"a[i]\n", indent);
			print_ast(sub->base, indent + 4);
			print_ast(sub->index, indent + 4);
		} break;
		case AST_LIST: {
			ast_list_s *list = (ast_list_s *)ast;
			printf(INDENT"list\n", indent);
			for (ast_list_item_s *i = list->items; i; i = i->next)
				print_ast(i->expr, indent + 4);
		} break;
		default: {
			ASSERT(false, "Unsupported node type");
		} break;
	}
}

int main(int argc, const char **argv) {
	if (argc < 2) {
		logging_tracef(LOG_ERROR, LOGGING_LOC_NONE, "No input files");
		fprintf(LOGGING_STREAM, "Usage: %s <INPUT-FILE>\n", argv[0]);
		logging_abort();
	}

	lexer_s lexer = lexer_from_file(argv[1]);
	ast_node_s *ast = ast_expr(&lexer, 0);
	print_ast(ast, 4);

	return 0;
}

