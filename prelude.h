#ifndef PRELUDE_H_
#define PRELUDE_H_

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include <stdio.h>
#include <assert.h>
#include <stdlib.h>

typedef struct {
	const char *data;
	size_t len;
} string_view_s;

#define SV_LIT(lit) ((string_view_s) { .data = (lit), .len = sizeof(lit) - 1 })

#define UNREACHABLE do {														\
	fprintf(stderr, "[%s:%d] %s: UNREACHABLE\n", __FILE__, __LINE__, __func__);	\
	abort();																	\
} while (0)

#ifdef DEBUG

#include <errno.h>
#include <string.h>

#define ASSERT(expr, msg, ...) do {																		\
	if (!(expr)) {																						\
		fprintf(stderr, "[%s:%d] %s: ASSERT: "msg"\n", __FILE__, __LINE__, __func__, ##__VA_ARGS__);	\
		abort();																						\
	}																									\
} while (0)

#define ASSERT_ERROR(expr) ASSERT((expr), "%s", strerror(errno))

#else // DEBUG

#define ASSERT(...)
#define ASSERT_ERROR(expr) expr

#endif // DEBUG

#endif // PRELUDE_H_

