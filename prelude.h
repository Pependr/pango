#ifndef PRELUDE_H_
#define PRELUDE_H_

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

typedef double float64_t;

#ifdef DEBUG

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ASSERT(expr, msg, ...) do {																		\
	if (!(expr)) {																						\
		fprintf(stderr, "[%s:%d] ASSERT: %s: "msg"\n", __FILE__, __LINE__, __func__, ##__VA_ARGS__);	\
		abort();																						\
	}																									\
} while (0)

#define ASSERT_ERROR(expr) ASSERT((expr), "%s", strerror(errno))

#else // DEBUG

#define ASSERT(expr, ...) expr
#define ASSERT_ERROR(expr) expr

#endif // DEBUG

#endif // PRELUDE_H_
