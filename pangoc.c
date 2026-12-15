#define LEXER_IMPLEMENTATION
#include "lexer.h"


int main() {
    lexer_s l = {0};
    token_s t = {0};

    FILE *f = fopen(__FILE__, "r");

    while (lexer_next(f, &l, &t)) {
        fprintf(stderr, "[%s:%lu:%lu] token: ", __FILE__, t.row, t.col);

        switch (t.type) {
                case TOKEN_NONE: {
                    fprintf(stderr, "NONE");
                } break;
                case TOKEN_PUNCT: {
                    fprintf(stderr, "PUNCT('%.*s')", (uint32_t)t.string.len, t.string.data);
                } break;
                case TOKEN_IDENT: {
                    fprintf(stderr, "IDENT(%.*s)", (uint32_t)t.string.len, t.string.data);
                } break;
                case TOKEN_INT: {
                    fprintf(stderr, "INT(%lu)", t.integer);
                } break;
                case TOKEN_FLOAT: {
                    fprintf(stderr, "FLOAT(%lf)", t.floating);
                } break;
                case TOKEN_STRING: {
                    fprintf(stderr, "STRING(\"%.*s\")", (uint32_t)t.string.len, t.string.data);
                } break;
        }

        fputc('\n', stderr);

        lexer_trace_token(stderr, &l, &t, 4);

        if (t.type == TOKEN_NONE) break;
    }

    ASSERT_ERROR(fclose(f) >= 0);

    return 0;
}
