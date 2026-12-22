#ifndef LEXER_H_
#define LEXER_H_

#include "prelude.h"
#include "logging.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


typedef struct {
	const char *filename;
    size_t row;
    char *cursor;
	const char *line_start;
    const char *end;
} lexer_s;

typedef enum {
    TOKEN_NONE,
    TOKEN_PUNCT,
	TOKEN_OPERATOR,
	TOKEN_KEYWORD,
    TOKEN_IDENT,
    TOKEN_STRING,
    TOKEN_INT,
    TOKEN_FLOAT,
} token_type_e;

typedef enum {
	LEXER_OP_COLON,
	LEXER_OP_ARROW,
	LEXER_OP_EQ,
	LEXER_OP_DOT,
	LEXER_OP_COUNT,
} lexer_operator_e;

typedef enum {
	LEXER_KEYWORD_IMPORT,
	LEXER_KEYWORD_RETURN,
	LEXER_KEYWORD_COUNT,
} lexer_keyword_e;

typedef struct {
    token_type_e type;
    size_t row, col;
	string_view_s text;
    union {
		char punct;
		lexer_operator_e operator;
		lexer_keyword_e keyword;
        uint64_t integer;
        double floating;
    };
} token_s;

#define LEXER_PUNCTS ";,()[]{}"

static_assert(LEXER_OP_COUNT == 4, "Operators count has been updated");
static string_view_s lexer_operators[LEXER_OP_COUNT] = {
	[LEXER_OP_COLON] = SV_LIT(":"),
	[LEXER_OP_ARROW] = SV_LIT("->"),
	[LEXER_OP_EQ] = SV_LIT("="),
	[LEXER_OP_DOT] = SV_LIT("."),
};

static_assert(LEXER_KEYWORD_COUNT == 2, "Keywords count has been updated");
static string_view_s lexer_keywords[LEXER_KEYWORD_COUNT] = {
	[LEXER_KEYWORD_IMPORT] = SV_LIT("import"),
	[LEXER_KEYWORD_RETURN] = SV_LIT("return"),
};

#ifndef LEXER_SOURCE_BUFFER_CAP
#	define LEXER_SOURCE_BUFFER_CAP (1 << 20) // 1MB
#endif

static char lexer_source_buffer[LEXER_SOURCE_BUFFER_CAP] = {0};

static lexer_s lexer_from_file(const char *filepath) {
	FILE *f = fopen(filepath, "r");
	if (!f) {
		logging_tracef(LOG_ERROR, LOGGING_LOC_NONE, "%s: %s", filepath, strerror(errno));
		return (lexer_s) {0};
	}

	ASSERT_ERROR(fseek(f, 0, SEEK_END) >= 0);

	long filesize = ftell(f);
	ASSERT_ERROR(filesize >= 0);

	ASSERT(filesize <= LEXER_SOURCE_BUFFER_CAP,
		"Source buffer overflow when reading %s: %ld", filepath, filesize);

	rewind(f);
	
	clearerr(f);
	fread(lexer_source_buffer, 1, filesize, f);
	ASSERT_ERROR(!ferror(f));

	ASSERT_ERROR(fclose(f) >= 0);

	return (lexer_s) { .filename = filepath,
					   .cursor = lexer_source_buffer,
					   .line_start = lexer_source_buffer,
					   .end = lexer_source_buffer + filesize };
}

static inline logging_location_s lexer_location_from_token(const char *filename, const token_s *t) {
	return (logging_location_s) { .filename = filename,
								  .row		= t->row,
								  .col		= t->col,
								  .text		= t->text };
}

static inline size_t lexer_lookup(const lexer_s *l, const string_view_s *table, size_t table_len) {
	size_t buffer_len = labs(l->end - l->cursor);

	for (size_t i = 0; i < table_len; ++i) {
		if (buffer_len < table[i].len)
			continue;
		if (strncmp(l->cursor, table[i].data, table[i].len) == 0)
			return i;
	}

	return table_len;
}

static inline int lexer_is_ident(int c) {
	return isalnum(c) || c == '_';
}

static bool lexer_get_token(lexer_s *l, token_s *t) {
	while (l->cursor < l->end && isspace(*l->cursor)) {
		if (*l->cursor == '\n') {
			l->line_start = ++l->cursor;
			l->row += 1;
			continue;
		}
		l->cursor += 1;
	}

	t->type = TOKEN_NONE;
	t->row  = l->row + 1;
	t->col  = labs(l->cursor - l->line_start) + 1;

	t->text.data = l->cursor;
	t->text.len  = 1;

	if (l->cursor == l->end) return false;

	if (*l->cursor == '"') {
		l->cursor += 1;

        while (*l->cursor != '"' && l->cursor < l->end) {
			if (*l->cursor == '\n') {
				logging_tracef(LOG_ERROR, lexer_location_from_token(l->filename, t),
					"Unterminated string literal");
				return false;
			}
			l->cursor += 1;
		}

		if (l->cursor == l->end) {
			logging_tracef(LOG_ERROR, lexer_location_from_token(l->filename, t),
				"Unterminated string literal");
			return false;
		}

        t->type = TOKEN_STRING;
        t->text.len = labs(++l->cursor - t->text.data);

        return true;
    }

	if (isdigit(*l->cursor)) {
        if (*l->cursor == '0') {
			l->cursor += 1;

			if (*l->cursor == 0 || isspace(*l->cursor) || ispunct(*l->cursor)) {
                t->type = TOKEN_INT;
				t->integer = 0;
				t->text.len = labs(l->cursor - t->text.data);
				return true;
            }

			char *start = l->cursor + 1;

			switch (*l->cursor) {
                case 'b': {
                    t->integer = strtoul(start, &l->cursor, 2);
                } break;
                case 'o': {
                    t->integer = strtoul(start, &l->cursor, 8);
                } break;
                case 'x': {
                    t->integer = strtoul(start, &l->cursor, 16);
                } break;
            }
			
			t->text.len = labs(l->cursor - t->text.data);

            if (l->cursor != start && (*l->cursor == 0 || isspace(*l->cursor) || ispunct(*l->cursor))) {
                t->type = TOKEN_INT;
				return true;
            }

			logging_tracef(LOG_ERROR, lexer_location_from_token(l->filename, t),
				"Invalid integer literal");
            return false;
        }

        char *peeker = l->cursor;

        while (isdigit(*peeker)) peeker++;

        if (*peeker == '.') {
            t->type = TOKEN_FLOAT;
            t->floating = strtold(l->cursor, &l->cursor);
			t->text.len = labs(l->cursor - t->text.data);

			if (*l->cursor == 0 || isspace(*l->cursor) || ispunct(*l->cursor)) return true;
			
			t->text.len += 1;
			logging_tracef(LOG_ERROR, lexer_location_from_token(l->filename, t),
				"Invalid floating point literal");
			return false;
        }

		if (*peeker == 0 || isspace(*peeker) || ispunct(*peeker)) {
            t->type = TOKEN_INT;
            t->integer = strtoul(l->cursor, &l->cursor, 10);
			t->text.len = labs(l->cursor - t->text.data);

			if (*l->cursor == 0 || isspace(*l->cursor) || ispunct(*l->cursor)) return true;
			
			t->text.len += 1;
			logging_tracef(LOG_ERROR, lexer_location_from_token(l->filename, t),
				"Invalid integer literal with base 10");
			return false;
        }

		t->text.data = peeker;
		logging_tracef(LOG_ERROR, lexer_location_from_token(l->filename, t),
			"Invaild numeric literal");

        return false;
    }
	
	if (strchr(LEXER_PUNCTS, *l->cursor) != NULL) {
        t->type = TOKEN_PUNCT;
		t->punct = *l->cursor++;
        return true;
    }

	lexer_operator_e op = lexer_lookup(l, lexer_operators, LEXER_OP_COUNT);
	if (op != LEXER_OP_COUNT) {
		t->type = TOKEN_OPERATOR;
		t->operator = op;
		t->text.len = lexer_operators[op].len;

		l->cursor += t->text.len;

		return true;
	}
	
	lexer_keyword_e kw = lexer_lookup(l, lexer_keywords, LEXER_KEYWORD_COUNT);
	if (kw != LEXER_KEYWORD_COUNT) {
		t->type = TOKEN_KEYWORD;
		t->keyword = kw;
		t->text.len = lexer_keywords[kw].len;

		l->cursor += t->text.len;

		return true;
	}
	
	if (lexer_is_ident(*l->cursor)) {
		t->type = TOKEN_IDENT;

		while (l->cursor < l->end && lexer_is_ident(*(++l->cursor)))
			t->text.len += 1;

		return true;
	}

	logging_tracef(LOG_ERROR, lexer_location_from_token(l->filename, t), "Unknown token");

	return false;
}

#endif // LEXER_H_
