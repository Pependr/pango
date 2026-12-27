#ifndef LOGGING_H_
#define LOGGING_H_

#include "prelude.h"

#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stdnoreturn.h>


typedef struct {
	const char *filename;
	size_t row, col;
	string_view_s text;
} logging_location_s;

#define LOGGING_LOC_NONE ((logging_location_s) {0})

typedef enum {
	COLOR_RED = 31,
	COLOR_MAGENTA = 35,
	COLOR_CYAN = 36,
	COLOR_WHITE = 37,
} logging_color_e;


#define LOGGING_COLORED_BEGIN "\x1b[1;%um"
#define LOGGING_COLORED_END "\x1b[0m"
#define LOGGING_COLORED(str) LOGGING_COLORED_BEGIN str LOGGING_COLORED_END

#ifndef LOGGING_INDENT
#	define LOGGING_INDENT "    "
#endif

typedef enum {
	LOG_ERROR,
	LOG_WARN,
	LOG_HINT,
	LOG_COUNT,
} log_level_e;

typedef struct {
	const char *str;
	logging_color_e clr;
} log_level_info_s;

static_assert(LOG_COUNT == 3, "Log levels count has been updated");
static log_level_info_s logging_level_info[LOG_COUNT] = {
	[LOG_ERROR] = { "error", COLOR_RED },
	[LOG_WARN]  = { "warn", COLOR_MAGENTA },
	[LOG_HINT]  = { "hint", COLOR_CYAN },
};

#ifndef LOGGING_STREAM
#	define LOGGING_STREAM stderr
#endif

static bool logging_hints = true;
static bool logging_warns = true;

static void logging_trace_token(FILE *stream, logging_location_s loc, logging_color_e highlight) {
	const char *prologue = loc.text.data - loc.col + 1;
	size_t prologue_len  = loc.col - 1;

	const char *epilogue = NULL;
	size_t epilogue_len  = 0;
	
	if (*loc.text.data != '\n') {
		epilogue = loc.text.data + loc.text.len;
		epilogue_len = strcspn(loc.text.data, "\n") - loc.text.len;
	}

	fprintf(stream, "%.*s", (int)prologue_len, prologue);

	fprintf(stream, "\x1b" "7");

	fprintf(stream, LOGGING_COLORED("%.*s"), highlight, (int)loc.text.len, loc.text.data);

	if (*loc.text.data != '\n') {
		fprintf(stream, "%.*s\n", (int)epilogue_len, epilogue);
	}

	fprintf(stream, "\x1b" "8" "\x1b[B");

	fprintf(stream, LOGGING_COLORED_BEGIN, highlight);
	for (size_t i = 0; i < loc.text.len; ++i)
		fputc('^', stream);
	fprintf(stream, LOGGING_COLORED_END"\n");
}

static void logging_tracef(log_level_e lvl, logging_location_s loc, const char *fmt, ...) {
	if (lvl == LOG_WARN && !logging_warns) return;
	if (lvl == LOG_HINT && !logging_hints) return;

	if (loc.filename != NULL && loc.row != 0 && loc.col != 0)
		fprintf(LOGGING_STREAM, "[%s:%lu:%lu] ", loc.filename, loc.row, loc.col);

	log_level_info_s info = logging_level_info[lvl];

	fprintf(LOGGING_STREAM, LOGGING_COLORED("%s") ": ", info.clr, info.str);

	va_list args;
	va_start(args, fmt);

	vfprintf(LOGGING_STREAM, fmt, args);

	va_end(args);

	fputc('\n', LOGGING_STREAM);

	if (loc.text.data) {
		fprintf(LOGGING_STREAM, LOGGING_INDENT);
		logging_trace_token(LOGGING_STREAM, loc, logging_level_info[lvl].clr);
	}
}

static inline logging_location_s logging_loc_from_sv(string_view_s text, size_t start, size_t len) {
	return (logging_location_s) { .col	= start + 1,
								  .text	= { text.data + start, len } };
}

#define LOGGING_SUGGESTF(fmt, ...) do {																			\
	if (logging_hints) {																						\
		fprintf(LOGGING_STREAM, "\x1b" "8" "\x1b[2B" LOGGING_COLORED(fmt) "\n", COLOR_WHITE, ##__VA_ARGS__);	\
	}																											\
} while (0)

static inline noreturn void logging_abort(void) {
	fprintf(LOGGING_STREAM, "Compilation aborted\n");
	exit(1);
}

#endif // LOGGING_H_
