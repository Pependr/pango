#ifndef LEXER_H_
#define LEXER_H_

#include "prelude.h"

typedef struct {
    size_t row;
    char *cursor;
    char *line_end;
    char *line_buffer;
} lexer_s;

typedef enum {
    TOKEN_NONE,
    TOKEN_PUNCT,
    TOKEN_IDENT,
    TOKEN_INT,
    TOKEN_FLOAT,
    TOKEN_STRING,
} token_type_e;

typedef struct {
    token_type_e type;
    size_t row, col;
    union {
        uint64_t integer;
        float64_t floating;
        struct {
            const char *data;
            size_t len;
        } string;
    };
} token_s;

bool lexer_next(FILE *source, lexer_s *l, token_s *t);
void lexer_trace_token(FILE *stream, const lexer_s *l, const token_s *t, size_t indent);

#ifdef LEXER_IMPLEMENTATION

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void lexer_trace_token(FILE *stream, const lexer_s *l, const token_s *t, size_t indent) {
    fprintf(stream, "\033[%zuC%s\n", indent, l->line_buffer);

    fprintf(stream, "\033[%zuC", indent + t->col - 1);
    for (char *i = l->line_buffer + t->col; i < l->cursor; ++i)
        fputc('^', stream);
    fputc('\n', stream);
}

void lexer_get_token(lexer_s *l, token_s *t) {
    if (*l->cursor == '"') {
        l->cursor += 1;
        t->string.data = l->cursor;

        while (*l->cursor++ != '"' && l->cursor < l->line_end);
        if (l->cursor >= l->line_end) return;

        t->type = TOKEN_STRING;
        t->string.len = labs(l->cursor - t->string.data);

        return;
    }

    if (ispunct(*l->cursor)) {
        t->type = TOKEN_PUNCT;
        t->string.data = l->cursor;

        while (ispunct(*l->cursor++));

        t->string.len = labs(l->cursor - t->string.data);

        return;
    }

    if (isdigit(*l->cursor)) {
        if (*l->cursor == '0') {
            switch (l->cursor[1]) {
                case 'b': {
                    t->integer = strtoul(l->cursor + 2, &l->cursor, 2);
                } break;
                case 'o': {
                    t->integer = strtoul(l->cursor + 2, &l->cursor, 8);
                } break;
                case 'x': {
                    t->integer = strtoul(l->cursor + 2, &l->cursor, 16);
                } break;
            }

            if (*l->cursor == 0 || isspace(*l->cursor) || ispunct(*l->cursor)) {
                t->type = TOKEN_INT;
            }

            return;
        }

        char *peeker = l->cursor;

        while (isdigit(*peeker++));

        if (*peeker == '.') {
            t->type = TOKEN_FLOAT;
            t->floating = strtold(l->cursor, &l->cursor);
        } else if (*peeker == 0 || isspace(*peeker) || ispunct(*peeker)) {
            t->type = TOKEN_INT;
            t->integer = strtoul(l->cursor, &l->cursor, 10);
        }

        return;
    }

    if (isalnum(*l->cursor)) {
        t->type = TOKEN_IDENT;
        t->string.data = l->cursor;

        while (isalnum(*l->cursor++));

        t->string.len = labs(l->cursor - t->string.data);

        return;
    }
}

bool lexer_next(FILE *source, lexer_s *l, token_s *t) {
    for (;;) {
        while (l->cursor < l->line_end) {
            if (isspace(*l->cursor)) {
                l->cursor += 1;
                continue;
            }

            t->type = TOKEN_NONE;
            t->row  = l->row;
            t->col  = labs(l->cursor - l->line_buffer) + 1;

            lexer_get_token(l, t);

            return true;
        }

        size_t fuck_glibc;
        ssize_t ln = getline(&l->line_buffer, &fuck_glibc, source);
        if (ln < 0) break;

        l->row += 1;
        l->cursor = l->line_buffer;
        l->line_end = l->line_buffer + ln - 1;
        *l->line_end = 0;
    }

    ASSERT_ERROR(feof(source));

    free(l->line_buffer);
    memset(l, 0, sizeof(*l));
    memset(t, 0, sizeof(*t));

    return false;
}

#endif // LEXER_IMPLEMENTATION

#endif // LEXER_H_
