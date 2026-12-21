#include "logging.h"
#include "lexer.h"


int main(int argc, const char **argv) {
	if (argc < 2) {
		logging_tracef(LOG_ERROR, LOGGING_LOC_NONE, "Usage: %s <INPUT_FILE>", argv[0]);
		return 1;
	}

	const char *path = argv[1];

    lexer_s l = lexer_from_file(path);
    token_s t = {0};

    while (lexer_get_token(&l, &t)) {
		logging_location_s loc = lexer_location_from_token(path, &t);

        switch (t.type) {
                case TOKEN_NONE: {
					ASSERT(false, "NONE is not possible");
                } break;
                case TOKEN_PUNCT: {
                    logging_tracef(LOG_HINT, loc, "PUNCT('%c')", t.punct);
                } break;
                case TOKEN_IDENT: {
                    logging_tracef(LOG_HINT, loc, "IDENT(%.*s)", (int)t.text.len, t.text.data);
                } break;
                case TOKEN_INT: {
                    logging_tracef(LOG_HINT, loc, "INT(%lu)", t.integer);
                } break;
                case TOKEN_FLOAT: {
                    logging_tracef(LOG_HINT, loc, "FLOAT(%lf)", t.floating);
                } break;
                case TOKEN_STRING: {
                    logging_tracef(LOG_HINT, loc, "STRING(%.*s)", (int)t.text.len, t.text.data);
                } break;
                case TOKEN_OPERATOR: {
                    logging_tracef(LOG_HINT, loc, "OPERATOR(%.*s)", (int)t.text.len, t.text.data);
                } break;
                case TOKEN_KEYWORD: {
                    logging_tracef(LOG_HINT, loc, "KEYWORD(%.*s)", (int)t.text.len, t.text.data);
                } break;
        }
    }

    return 0;
}

