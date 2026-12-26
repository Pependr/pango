#include "logging.h"
#include "lexer.h"


int main(int argc, const char **argv) {
	if (argc < 2) {
		logging_tracef(LOG_ERROR, LOGGING_LOC_NONE, "Usage: %s {INPUT_FILES}", argv[0]);
		return 1;
	}

	for (const char **end = argv + argc, *path = *++argv;
			argv < end; path = *argv++)
	{
		logging_tracef(LOG_HINT, LOGGING_LOC_NONE, "Parsing file %s", path);

		lexer_s l = lexer_from_file(path);
		token_s t = {0};
	
		while (lexer_get_token(&l, &t)) {
			switch (t.type) {
				case TOKEN_NONE: {
					ASSERT(false, "NONE is not possible");
				} break;
				case TOKEN_PUNCT: {
					logging_tracef(LOG_HINT, t.loc, "PUNCT('%c')", t.punct);
				} break;
				case TOKEN_IDENT: {
					logging_tracef(LOG_HINT, t.loc, "IDENT(%.*s)", (int)t.loc.text.len, t.loc.text.data);
				} break;
				case TOKEN_INT: {
					logging_tracef(LOG_HINT, t.loc, "INT(%lu)", t.integer);
				} break;
				case TOKEN_FLOAT: {
					logging_tracef(LOG_HINT, t.loc, "FLOAT(%lf)", t.floating);
				} break;
				case TOKEN_STRING: {
					logging_tracef(LOG_HINT, t.loc, "STRING(\"%.*s\")", (int)t.string.len, t.string.data);
				} break;
				case TOKEN_OPERATOR: {
					string_view_s op = lexer_operators[t.operator];
					logging_tracef(LOG_HINT, t.loc, "OPERATOR(%.*s)", (int)op.len, op.data);
				} break;
				case TOKEN_KEYWORD: {
					string_view_s kw = lexer_keywords[t.keyword];
					logging_tracef(LOG_HINT, t.loc, "KEYWORD(%.*s)", (int)kw.len, kw.data);
				} break;
			}
		}
	}

	return 0;
}

