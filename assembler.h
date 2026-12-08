#ifndef ASSEMBLER_H_
#define ASSEMBLER_H_

#include "prelude.h"

typedef struct {
    size_t   mapped_pages;
	size_t   reserved_pages;
	size_t   page_counter;
	uint8_t *text;
} assembler_s;

void asm_init(assembler_s *as, size_t max_pages);
void asm_destroy(assembler_s *as);

size_t asm_get_rip(const assembler_s *as);

size_t asm_reserve(assembler_s *as, size_t n);
void asm_push_byte(assembler_s *as, uint8_t b);

void asm_run(assembler_s *as, size_t entry_point_offset);

static_assert(0, "TODO: asm_reg_e");
typedef enum {
} asm_reg_e;

typedef enum {
	ASM_SZ_BYTE  = 1,
	ASM_SZ_WORD  = 2,
	ASM_SZ_DWORD = 4,
	ASM_SZ_QWORD = 8,
} asm_size_e;

void asm_mov_reg_to_reg(assembler_s *as, asm_reg_e src, asm_reg_e dst, asm_size_e sz);
void asm_mov_reg_to_mem(assembler_s *as, asm_reg_e src, asm_reg_e dst, int32_t disp, asm_size_e sz);
void asm_mov_mem_to_reg(assembler_s *as, asm_reg_e src, int32_t disp, asm_reg_e dst, asm_size_e sz);
void asm_mov_mem_to_mem(assembler_s *as, asm_reg_e src, int32_t src_disp, asm_reg_e dst, int32_t dst_disp, asm_size_e sz);
void asm_mov_imm_to_reg(assembler_s *as, int64_t val, asm_reg_e dst, asm_size_e sz);
void asm_mov_imm_to_mem(assembler_s *as, int64_t val, asm_reg_e dst, int32_t disp, asm_size_e sz);

#ifdef ASSEMBLER_IMPLEMENTATION

#include <string.h>
#include <sys/mman.h>

typedef void (*asm_entry_t)(void);

#ifndef ASSEMBLER_PAGE_SIZE
#   define ASSEMBLER_PAGE_SIZE 4096UL
#endif

#ifndef ASSEMBLER_BUILD_PROT
#   define ASSEMBLER_BUILD_PROT (PROT_READ | PROT_WRITE)
#endif

#ifndef ASSEMBLER_RUN_PROT
#   define ASSEMBLER_RUN_PROT (PROT_READ | PROT_EXEC)
#endif

void asm_init(assembler_s *as, size_t max_pages) {
	as->text = mmap(NULL, max_pages * ASSEMBLER_PAGE_SIZE,
		PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	ASSERT_ERROR(as->text != MAP_FAILED);

	void *err = mmap(as->text, ASSEMBLER_PAGE_SIZE,
		ASSEMBLER_BUILD_PROT, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	ASSERT_ERROR(err != MAP_FAILED);

	as->mapped_pages   = 1;
	as->reserved_pages = max_pages;
}

void asm_destroy(assembler_s *as) {
	int err0 = munmap(as->text, as->reserved_pages * ASSEMBLER_PAGE_SIZE);
	ASSERT_ERROR(err0 >= 0);

	void *err1 = memset(as, 0, sizeof(*as));
	ASSERT_ERROR(err1 != NULL);
}

size_t asm_get_rip(const assembler_s *as) {
	return (as->mapped_pages - 1) * ASSEMBLER_PAGE_SIZE + as->page_counter;
}

size_t asm_reserve(assembler_s *as, size_t n) {
	size_t rip = asm_get_rip(as);

	if (as->page_counter + n <= ASSEMBLER_PAGE_SIZE) {
		as->page_counter += n;
		return rip;
	}

	ASSERT(as->mapped_pages < as->reserved_pages, "Out of memory");

	void *err = mmap(as->text + as->mapped_pages * ASSEMBLER_PAGE_SIZE, ASSEMBLER_PAGE_SIZE,
		ASSEMBLER_BUILD_PROT, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	ASSERT_ERROR(err != MAP_FAILED);

	as->mapped_pages += 1;
	as->page_counter = as->page_counter + n - ASSEMBLER_PAGE_SIZE;

	return rip;
}

void asm_push_byte(assembler_s *as, uint8_t b) {
	size_t i = asm_reserve(as, 1);
	as->text[i] = b;
}

void asm_run(assembler_s *as, size_t entry_point_offset) {
	int err = mprotect(as->text, asm_get_rip(as), ASSEMBLER_RUN_PROT);
	ASSERT_ERROR(err >= 0);

	((asm_entry_t)(as->text + entry_point_offset))();

	err = mprotect(as->text, asm_get_rip(as), ASSEMBLER_BUILD_PROT);
	ASSERT_ERROR(err >= 0);
}

#endif // ASSEMBLER_IMPLEMENTATION

#endif // ASSEMBLER_H_

