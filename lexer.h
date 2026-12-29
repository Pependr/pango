#ifndef LEXER_H_
#define LEXER_H_

#include "prelude.h"
#include "logging.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdarg.h>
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
	LEXER_OP_INC,
	LEXER_OP_PLUS,
	LEXER_OP_MINUS,
	LEXER_OP_STAR,
	LEXER_OP_COUNT,
} lexer_operator_e;

typedef enum {
	LEXER_KEYWORD_IMPORT,
	LEXER_KEYWORD_RETURN,
	LEXER_KEYWORD_COUNT,
} lexer_keyword_e;

typedef struct {
	token_type_e type;
	logging_location_s loc;
	union {
		char punct;
		lexer_operator_e operator;
		lexer_keyword_e keyword;
		uint64_t integer;
		double floating;
		string_view_s string, ident;
	};
} token_s;

#define LEXER_PUNCTS ";,()[]{}"

static_assert(LEXER_OP_COUNT == 8, "Operators count has been updated");
static string_view_s lexer_operators[LEXER_OP_COUNT] = {
	[LEXER_OP_COLON] = SV_LIT(":"),
	[LEXER_OP_ARROW] = SV_LIT("->"),
	[LEXER_OP_EQ] = SV_LIT("="),
	[LEXER_OP_DOT] = SV_LIT("."),
	[LEXER_OP_PLUS] = SV_LIT("+"),
	[LEXER_OP_MINUS] = SV_LIT("-"),
	[LEXER_OP_STAR] = SV_LIT("*"),
	[LEXER_OP_INC] = SV_LIT("++"),
};

static_assert(LEXER_KEYWORD_COUNT == 2, "Keywords count has been updated");
static string_view_s lexer_keywords[LEXER_KEYWORD_COUNT] = {
	[LEXER_KEYWORD_IMPORT] = SV_LIT("import"),
	[LEXER_KEYWORD_RETURN] = SV_LIT("return"),
};

#ifndef LEXER_SOURCE_BUFFER_CAP
#	define LEXER_SOURCE_BUFFER_CAP (1 << 20) // 1MB
#endif

static lexer_s lexer_from_file(const char *filepath) {
	static char source_buffer[LEXER_SOURCE_BUFFER_CAP] = {0};
	static size_t source_buffer_counter = 0;

	FILE *f = fopen(filepath, "r");
	if (!f) {
		logging_tracef(LOG_ERROR, LOGGING_LOC_NONE, "%s: %s", filepath, strerror(errno));
		logging_abort();
	}

	ASSERT_ERROR(fseek(f, 0, SEEK_END) >= 0);

	long filesize = ftell(f);
	ASSERT_ERROR(filesize >= 0);

	ASSERT(source_buffer_counter + filesize <= LEXER_SOURCE_BUFFER_CAP,
		"Source buffer overflow when reading %s", filepath);

	rewind(f);

	char *file_start = source_buffer + source_buffer_counter;
	source_buffer_counter += filesize;

	clearerr(f);
	fread(file_start, 1, filesize, f);
	ASSERT_ERROR(!ferror(f));

	ASSERT_ERROR(fclose(f) >= 0);

	return (lexer_s) { .filename = filepath,
					   .cursor = file_start,
					   .line_start = file_start,
					   .end = file_start + filesize };
}

static inline logging_location_s lexer_location(const lexer_s *l) {
	return (logging_location_s) { .filename = l->filename,
								  .row = l->row + 1,
								  .col = labs(l->cursor - l->line_start) + 1,
								  .text = { l->cursor, 1 } };
}

static inline size_t lexer_lookup(const char *cursor, const char *end, const string_view_s *table, size_t table_len) {
	for (size_t i = 0; i < table_len; ++i) {
		if (cursor + table[i].len > end)
			continue;
		if (strncmp(cursor, table[i].data, table[i].len) == 0)
			return i;
	}

	return table_len;
}

static inline bool lexer_is_ident(char c) {
	return isalnum(c) || c == '_';
}

static inline bool lexer_at_num_lit_end(const char *cursor, const char *end) {
	return (cursor == end || isspace(*cursor)
		|| strchr(LEXER_PUNCTS, *cursor)
		|| lexer_lookup(cursor, end, lexer_operators, LEXER_OP_COUNT));
}

#ifndef LEXER_STRING_BUFFER_CAP
#	define LEXER_STRING_BUFFER_CAP (1 << 12) // 4KB
#endif

static char lexer_string_buffer[LEXER_STRING_BUFFER_CAP] = {0};
static size_t lexer_string_buffer_counter = 0;

static inline void lexer_sb_push(char c) {
	ASSERT(lexer_string_buffer_counter < LEXER_STRING_BUFFER_CAP, "String buffer overflow");
	lexer_string_buffer[lexer_string_buffer_counter++] = c;
}

static inline string_view_s lexer_sb_make_sv(size_t base) {
	return (string_view_s) { lexer_string_buffer + base,
							 lexer_string_buffer_counter - base };
}

#ifndef LEXER_MAX_NESTED_COMMENTS
#	define LEXER_MAX_NESTED_COMMENTS 16
#endif

static bool lexer_get_token(lexer_s *l, token_s *t) {
	while (l->cursor < l->end) {
		if (*l->cursor == '\n') {
			l->line_start = ++l->cursor;
			l->row += 1;
			continue;
		}
		if (isspace(*l->cursor)) {
			l->cursor += 1;
			continue;
		}

		if (l->cursor + 1 >= l->end) break;

		if (strncmp(l->cursor, "//", 2) == 0) {
			l->cursor += 2;
			while (l->cursor < l->end && *l->cursor++ != '\n');
			continue;
		}
		if (strncmp(l->cursor, "/*", 2) == 0) {
			size_t depth = 1;
			logging_location_s locs[LEXER_MAX_NESTED_COMMENTS] = { lexer_location(l) };

			l->cursor += 2;

			while (depth > 0 && l->cursor + 1 < l->end) {
				if (strncmp(l->cursor, "/*", 2) == 0) {
					ASSERT(depth + 1 < LEXER_MAX_NESTED_COMMENTS, "Location buffer overflow");
					locs[depth++] = lexer_location(l);
				} else if (strncmp(l->cursor, "*/", 2) == 0) {
					depth -= 1;
				}

				if (*l->cursor == '\n') {
					l->row += 1;
					l->line_start = l->cursor + 1;
				}

				l->cursor += 1;
			}

			if (depth != 0) {
				logging_location_s loc = locs[depth - 1];
				loc.text.len = 2;

				logging_tracef(LOG_ERROR, loc, "Unterminated multiline comment");
				logging_abort();
			}

			l->cursor += 1;

			continue;
		}

		break;
	}

	t->type = TOKEN_NONE;
	t->loc  = lexer_location(l);

	if (l->cursor == l->end) return false;

	if (*l->cursor == '"') {
		l->cursor += 1;

		size_t base = lexer_string_buffer_counter;

		while (*l->cursor != '"' && l->cursor < l->end) {
			char c = *l->cursor++;

			if (c == '\n') {
				logging_tracef(LOG_ERROR, t->loc, "Unterminated string literal");
				logging_abort();
			}

			if (c != '\\') {
				lexer_sb_push(c);
				continue;
			}

			if (l->cursor == l->end) {
				logging_tracef(LOG_ERROR, t->loc, "Unterminated string literal");
				logging_abort();
			}

			c = *l->cursor++;

			switch (c) {
				case 'a': {
					lexer_sb_push('\a');
				} break;
				case 'b': {
					lexer_sb_push('\b');
				} break;
				case 'f': {
					lexer_sb_push('\f');
				} break;
				case 'n': {
					lexer_sb_push('\n');
				} break;
				case 'r': {
					lexer_sb_push('\r');
				} break;
				case 't': {
					lexer_sb_push('\t');
				} break;
				case 'v': {
					lexer_sb_push('\v');
				} break;
				case '\\': {
					lexer_sb_push('\\');
				} break;
				case '"': {
					lexer_sb_push('"');
				} break;
				default: {
					logging_location_s loc = lexer_location(l);
					loc.text.data -= 2;
					loc.text.len   = 2;
					loc.col       -= 2;
					logging_tracef(LOG_ERROR, loc, "Unknown escape sequence: '\\%c'", c);
					logging_abort();
				} break;
			}
		}

		if (l->cursor == l->end) {
			logging_tracef(LOG_ERROR, t->loc, "Unterminated string literal");
			logging_abort();
		}

		t->type = TOKEN_STRING;
		t->loc.text.len = labs(++l->cursor - t->loc.text.data);
		t->string = lexer_sb_make_sv(base);

		return true;
	}

	if (isdigit(*l->cursor)) {
		if (*l->cursor == '0') {
			l->cursor += 1;

			if (lexer_at_num_lit_end(l->cursor, l->end)) {
				t->type = TOKEN_INT;
				t->integer = 0;
				t->loc.text.len = labs(l->cursor - t->loc.text.data);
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
			
			t->loc.text.len = labs(l->cursor - t->loc.text.data);

			if (l->cursor != start && lexer_at_num_lit_end(l->cursor, l->end)) {
				t->type = TOKEN_INT;
				return true;
			}

			logging_tracef(LOG_ERROR, t->loc, "Invalid integer literal");
			logging_abort();
		}

		char *peeker = l->cursor;

		while (isdigit(*peeker)) peeker++;

		if (*peeker == '.') {
			t->type = TOKEN_FLOAT;
			t->floating = strtold(l->cursor, &l->cursor);
			t->loc.text.len = labs(l->cursor - t->loc.text.data);

			if (lexer_at_num_lit_end(l->cursor, l->end))
				return true;
			
			t->loc.text.len += 1;
			logging_tracef(LOG_ERROR, t->loc, "Invalid floating point literal");
			logging_abort();
		}

		if (lexer_at_num_lit_end(peeker, l->end)) {
			t->type = TOKEN_INT;
			t->integer = strtoul(l->cursor, &l->cursor, 10);
			t->loc.text.len = labs(l->cursor - t->loc.text.data);

			if (lexer_at_num_lit_end(l->cursor, l->end))
				return true;
			
			t->loc.text.len += 1;
			logging_tracef(LOG_ERROR, t->loc, "Invalid integer literal with base 10");
			logging_abort();
		}

		t->loc.text.data = peeker;
		logging_tracef(LOG_ERROR, t->loc, "Invaild numeric literal");

		logging_abort();
	}
	
	if (strchr(LEXER_PUNCTS, *l->cursor) != NULL) {
		t->type = TOKEN_PUNCT;
		t->punct = *l->cursor++;
		return true;
	}

	lexer_operator_e op = lexer_lookup(l->cursor, l->end, lexer_operators, LEXER_OP_COUNT);
	if (op != LEXER_OP_COUNT) {
		t->type = TOKEN_OPERATOR;
		t->operator = op;
		t->loc.text.len = lexer_operators[op].len;

		l->cursor += t->loc.text.len;

		return true;
	}
	
	lexer_keyword_e kw = lexer_lookup(l->cursor, l->end, lexer_keywords, LEXER_KEYWORD_COUNT);
	if (kw != LEXER_KEYWORD_COUNT) {
		t->type = TOKEN_KEYWORD;
		t->keyword = kw;
		t->loc.text.len = lexer_keywords[kw].len;

		l->cursor += t->loc.text.len;

		return true;
	}
	
	if (lexer_is_ident(*l->cursor)) {
		t->type = TOKEN_IDENT;

		while (l->cursor < l->end && lexer_is_ident(*(++l->cursor)))
			t->loc.text.len += 1;

		t->ident = t->loc.text;

		return true;
	}

	logging_tracef(LOG_ERROR, t->loc, "Unknown token");
	logging_abort();
}

static inline bool lexer_peek_token(const lexer_s *l, token_s *t) {
	lexer_s copy = *l;
	return lexer_get_token(&copy, t);
}

static bool token_eq(const token_s *t, token_type_e type, uint32_t val) {
	if (t->type != type) return false;

	switch (type) {
		case TOKEN_PUNCT: {
			return t->punct == (char)val;
		} break;
		case TOKEN_OPERATOR: {
			return t->operator == (lexer_operator_e)val;
		} break;
		case TOKEN_KEYWORD: {
			return t->keyword == (lexer_keyword_e)val;
		} break;
		default: break;
	}

	UNREACHABLE;
}

static inline bool lexer_skip_token(lexer_s *l) {
	token_s t = {0};
	return lexer_get_token(l, &t);
}

#endif // LEXER_H_

