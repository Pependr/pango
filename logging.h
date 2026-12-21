#ifndef LOGGING_H_
#define LOGGING_H_

#include "prelude.h"

#include <stdio.h>
#include <stdarg.h>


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
} logging_color_e;

#define COLORED(str) "\x1b[1;%um"str"\x1b[0m"

#ifndef LOGGING_INDENT
#	define LOGGING_INDENT "\t"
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

#define logging_stream stderr

static bool logging_hints = true;
static bool logging_warns = true;

static void logging_trace_token(FILE *stream, logging_location_s loc, logging_color_e highlight) {
	const char *prologue = loc.text.data - loc.col + 1;
	size_t prologue_len  = loc.col - 1;

	const char *epilogue = loc.text.data + loc.text.len;
	size_t epilogue_len  = strcspn(loc.text.data, "\n") - loc.text.len;

	fprintf(stream, "%.*s", (int)prologue_len, prologue);

	fprintf(stream, "\x1b" "7");

	fprintf(stream, COLORED("%.*s"), highlight, (int)loc.text.len, loc.text.data);

	fprintf(stream, "%.*s\n", (int)epilogue_len, epilogue);

	fprintf(stream, "\x1b" "8");
	fprintf(stream, "\x1b[B");

	fprintf(stream, "\x1b[1;%um", highlight);
	for (size_t i = 0; i < loc.text.len; ++i)
		fputc('^', stream);
	fprintf(stream, "\x1b[0m\n");
}

static void logging_tracef(log_level_e lvl, logging_location_s loc, const char *fmt, ...) {
	if (lvl == LOG_WARN && !logging_warns) return;
	if (lvl == LOG_HINT && !logging_hints) return;

	if (loc.row != 0 && loc.col != 0) {
		fprintf(logging_stream, "[%s:%lu:%lu] " COLORED("%s") ": ",
			loc.filename, loc.row, loc.col,
			logging_level_info[lvl].clr, logging_level_info[lvl].str);
	}

	va_list args;
	va_start(args, fmt);

	vfprintf(logging_stream, fmt, args);

	va_end(args);

	if (loc.text.data != NULL) {
		fprintf(logging_stream, "\n"LOGGING_INDENT);
		logging_trace_token(logging_stream, loc, logging_level_info[lvl].clr);
	}

	fputc('\n', logging_stream);
}

#endif // LOGGING_H_

