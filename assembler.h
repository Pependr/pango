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
void asm_push_dword(assembler_s *as, uint32_t d);

void asm_run(assembler_s *as, size_t entry_point_offset);

typedef enum {
	ASM_REG_RAX, // 0b000
	ASM_REG_RCX, // 0b001
	ASM_REG_RDX, // 0b010
	ASM_REG_RBX, // 0b011
	ASM_REG_RSP, // 0b100
	ASM_REG_RBP, // 0b101
	ASM_REG_RSI, // 0b110
	ASM_REG_RDI, // 0b111
} asm_reg_e;

typedef enum {
	ASM_SZ_BYTE  = 1,
	ASM_SZ_WORD  = 2,
	ASM_SZ_DWORD = 4,
	ASM_SZ_QWORD = 8,
} asm_size_e;

void   asm_mov_reg_to_reg(assembler_s *as, asm_reg_e src, asm_reg_e dst, asm_size_e sz);
void   asm_mov_reg_to_mem(assembler_s *as, asm_reg_e src, asm_reg_e dst, int32_t disp, asm_size_e sz);
void   asm_mov_mem_to_reg(assembler_s *as, asm_reg_e src, int32_t disp, asm_reg_e dst, asm_size_e sz);
void   asm_mov_mem_to_mem(assembler_s *as, asm_reg_e src, int32_t src_disp, asm_reg_e dst, int32_t dst_disp, asm_size_e sz);
size_t asm_mov_imm_to_reg(assembler_s *as, int64_t val, asm_reg_e dst, asm_size_e sz);
size_t asm_mov_imm_to_mem(assembler_s *as, int64_t val, asm_reg_e dst, int32_t disp, asm_size_e sz);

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

void asm_push_dword(assembler_s *as, uint32_t d) {
	size_t i = asm_reserve(as, 4);
	as->text[i++] = (d >> 0) & (~0b11);
	as->text[i++] = (d >> 2) & (~0b11);
	as->text[i++] = (d >> 4) & (~0b11);
	as->text[i++] = (d >> 6) & (~0b11);
}

void asm_run(assembler_s *as, size_t entry_point_offset) {
	int err = mprotect(as->text, asm_get_rip(as), ASSEMBLER_RUN_PROT);
	ASSERT_ERROR(err >= 0);

	((asm_entry_t)(as->text + entry_point_offset))();

	err = mprotect(as->text, asm_get_rip(as), ASSEMBLER_BUILD_PROT);
	ASSERT_ERROR(err >= 0);
}

#ifdef DEBUG
#	define ASM_IS_SZ(x) ((x) == ASM_SZ_BYTE || (x) == ASM_SZ_WORD || (x) == ASM_SZ_DWORD || (x) == ASM_SZ_QWORD)
#endif

enum {
	ASM_MODRM_MEMORY, // 0b00
	ASM_MODRM_DISP8,  // 0b01
	ASM_MODRM_DISP32, // 0b10
	ASM_MODRM_DIRECT, // 0b11
};

#define ASM_OPERAND_SZ_OVERRIDE 0x66
#define ASM_ADDRESS_SZ_OVERRIDE 0x67

#define ASM_REX_HEAD (1 << 7) // 0b0100 << 4

enum {
	ASM_REX_W = 1 << 3,
	ASM_REX_R = 1 << 2,
	ASM_REX_X = 1 << 1,
	ASM_REX_B = 1 << 0,
};

void asm_mov_reg_to_reg(assembler_s *as, asm_reg_e src, asm_reg_e dst, asm_size_e sz) {
	ASSERT(ASM_IS_SZ(sz), "%u is not a member of asm_size_e", sz);

	switch (sz) {
		case ASM_SZ_BYTE: {
			asm_push_byte(as, 0x88);
		} break;
		case ASM_SZ_WORD: {
			asm_push_byte(as, ASM_OPERAND_SZ_OVERRIDE);
			asm_push_byte(as, 0x89);
		} break;
		case ASM_SZ_DWORD: {
			asm_push_byte(as, 0x89);
		} break;
		case ASM_SZ_QWORD: {
			asm_push_byte(as, ASM_REX_HEAD | ASM_REX_W);
			asm_push_byte(as, 0x89);
		} break;
	}

	asm_push_byte(as, ASM_MODRM_DIRECT << 6 | src << 3 | dst);
}

uint8_t asm_dispatch_modrm(int32_t disp) {
	if (disp == 0) return ASM_MODRM_MEMORY;

	if (INT8_MIN <= disp && disp <= INT8_MAX)
		return ASM_MODRM_DISP8;

	return ASM_MODRM_DISP32;
}

void asm_mov_reg_to_mem(assembler_s *as, asm_reg_e src, asm_reg_e dst, int32_t disp, asm_size_e sz) {
	ASSERT(ASM_IS_SZ(sz), "%u is not a member of asm_size_e", sz);

	switch (sz) {
		case ASM_SZ_BYTE: {
			asm_push_byte(as, 0x88);
		} break;
		case ASM_SZ_WORD: {
			asm_push_byte(as, ASM_OPERAND_SZ_OVERRIDE);
			asm_push_byte(as, 0x89);
		} break;
		case ASM_SZ_DWORD: {
			asm_push_byte(as, 0x89);
		} break;
		case ASM_SZ_QWORD: {
			asm_push_byte(as, ASM_REX_HEAD | ASM_REX_W);
			asm_push_byte(as, 0x89);
		} break;
	}

	uint8_t modrm = asm_dispatch_modrm(disp);

	asm_push_byte(as, modrm << 6 | src << 3 | dst);

	switch (modrm) {
		case ASM_MODRM_DISP8: {
			asm_push_byte(as, disp);
		} break;
		case ASM_MODRM_DISP32: {
			asm_push_dword(as, disp);
		} break;
	}
}

void asm_mov_mem_to_reg(assembler_s *as, asm_reg_e src, int32_t disp, asm_reg_e dst, asm_size_e sz) {
	ASSERT(ASM_IS_SZ(sz), "%u is not a member of asm_size_e", sz);

	switch (sz) {
		case ASM_SZ_BYTE: {
			asm_push_byte(as, 0x8a);
		} break;
		case ASM_SZ_WORD: {
			asm_push_byte(as, ASM_OPERAND_SZ_OVERRIDE);
			asm_push_byte(as, 0x8b);
		} break;
		case ASM_SZ_DWORD: {
			asm_push_byte(as, 0x8b);
		} break;
		case ASM_SZ_QWORD: {
			asm_push_byte(as, ASM_REX_HEAD | ASM_REX_W);
			asm_push_byte(as, 0x8b);
		} break;
	}

	uint8_t modrm = asm_dispatch_modrm(disp);

	asm_push_byte(as, modrm << 6 | src << 3 | dst);

	switch (modrm) {
		case ASM_MODRM_DISP8: {
			asm_push_byte(as, disp);
		} break;
		case ASM_MODRM_DISP32: {
			asm_push_dword(as, disp);
		} break;
	}
}

void asm_mov_mem_to_mem(assembler_s *as, asm_reg_e src, int32_t src_disp, asm_reg_e dst, int32_t dst_disp, asm_size_e sz) {
	ASSERT(ASM_IS_SZ(sz), "%u is not a member of asm_size_e", sz);

	switch (sz) {
		case ASM_SZ_BYTE: {
			asm_push_byte(as, 0xa4);
		} break;
		case ASM_SZ_WORD: {
			asm_push_byte(as, ASM_OPERAND_SZ_OVERRIDE);
			asm_push_byte(as, 0xa5);
		} break;
		case ASM_SZ_DWORD: {
			asm_push_byte(as, 0xa5);
		} break;
		case ASM_SZ_QWORD: {
			asm_push_byte(as, ASM_REX_HEAD | ASM_REX_W);
			asm_push_byte(as, 0xa5);
		} break;
	}

	uint8_t modrm = asm_dispatch_modrm(abs(src_disp) > abs(dest_disp) ? src_disp : dest_disp);

	asm_push_byte(as, modrm << 6 | src << 3 | dst);

	switch (modrm) {
		case ASM_MODRM_DISP8: {
			asm_push_byte(as, src_disp);
			asm_push_byte(as, dest_disp);
		} break;
		case ASM_MODRM_DISP32: {
			asm_push_dword(as, src_disp);
			asm_push_dword(as, dest_disp);
		} break;
	}
}

size_t asm_mov_imm_to_reg(assembler_s *as, int64_t val, asm_reg_e dst, asm_size_e sz);
size_t asm_mov_imm_to_mem(assembler_s *as, int64_t val, asm_reg_e dst, int32_t disp, asm_size_e sz);

#endif // ASSEMBLER_IMPLEMENTATION

#endif // ASSEMBLER_H_

