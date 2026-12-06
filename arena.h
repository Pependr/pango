#ifndef ARENA_H_
#define ARENA_H_

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include <sys/mman.h>


#ifndef ARENA_PAGE_SIZE
#	define ARENA_PAGE_SIZE 4096
#endif

#ifndef ARENADEF
#	define ARENADEF
#endif


typedef struct {
	uint16_t mapped_pages;
	uint16_t reserved_pages;
	int      protection;
	size_t   page_counter;
	void    *base;
} arena_s;


ARENADEF bool arena_init(arena_s *a, size_t reserved, int prot);
ARENADEF bool arena_destroy(arena_s *a);

ARENADEF bool arena_reset(arena_s *a);
ARENADEF void *arena_alloc(arena_s *a, size_t n);
ARENADEF size_t arena_get_size(const arena_s *a);


#ifdef ARENA_IMPLEMENTATION

#include <string.h>


ARENADEF bool arena_init(arena_s *a, size_t reserved, int prot) {
	a->protection     = prot;
	a->reserved_pages = (reserved / ARENA_PAGE_SIZE) + (reserved % ARENA_PAGE_SIZE != 0);

	a->base = mmap(
		NULL, ARENA_PAGE_SIZE * a->reserved_pages,
		PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS,
		-1, 0
	);

	if (a->base == MAP_FAILED)
		return false;

	if (mmap(a->base, ARENA_PAGE_SIZE, a->protection,
		MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED,
		-1, 0) == MAP_FAILED) return NULL;
	
	return true;
}

ARENADEF bool arena_destroy(arena_s *a) {
	if (munmap(a->base, a->reserved_pages * ARENA_PAGE_SIZE) < 0)
		return false;

	if (!memset(a, 0, sizeof(*a)))
		return false;

	return true;
}

ARENADEF bool arena_reset(arena_s *a) {
	if (mmap(a->base, a->reserved_pages * ARENA_PAGE_SIZE,
		PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED,
		-1, 0) == MAP_FAILED) return false;

	a->mapped_pages = 0;
	a->page_counter = 0;

	return true;
}

ARENADEF void *arena_alloc(arena_s *a, size_t n) {
	void *ptr = a->base + arena_get_size(a);

	if (a->page_counter + n <= ARENA_PAGE_SIZE) {
		a->page_counter += n;
		return ptr;
	}

	if (a->mapped_pages >= a->reserved_pages)
		return NULL;

	a->mapped_pages += 1;
	a->page_counter = a->page_counter + n - ARENA_PAGE_SIZE;

	if (mmap(a->base + a->mapped_pages * ARENA_PAGE_SIZE, ARENA_PAGE_SIZE,
		a->protection, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED,
		-1, 0) == MAP_FAILED) return NULL;

	return ptr;
}

ARENADEF size_t arena_get_size(const arena_s *a) {
	return a->mapped_pages * ARENA_PAGE_SIZE + a->page_counter;
}

#endif // ARENA_IMPLEMENTATION

#endif // ARENA_H_

