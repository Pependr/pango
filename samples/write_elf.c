#include <stdio.h>

#include <elf.h>


size_t inc_n(size_t *x, size_t n) {
	size_t old = *x;
	*x += n;
	return old;
}


int main() {
	Elf64_Ehdr header = {
		.e_ident = {
			0x7f, 'E', 'L', 'F',
			ELFCLASS64,
			ELFDATA2LSB,
			EV_CURRENT,
			ELFOSABI_SYSV,
		},
		.e_type      = ET_REL,
		.e_machine   = EM_X86_64,
		.e_version   = EV_CURRENT,
		.e_ehsize    = sizeof(Elf64_Ehdr),
		.e_shentsize = sizeof(Elf64_Shdr),
		.e_shstrndx  = 2,
		.e_shnum     = 5,

		.e_shoff     = 0,
	};

	int data = 69;

	char data_name[]     = ".data";
	char shstrtab_name[] = ".shstrtab";
	char symtab_name[]   = ".symtab";
	char strtab_name[]   = ".strtab";

	Elf64_Sym data_sym = {
		.st_name =  1,
		.st_info =  (STB_GLOBAL << 4) | STT_OBJECT,
		.st_shndx = 1,
		.st_size  = sizeof(data),
	};
	
	char data_sym_name[] = "x";
	
	size_t name_offset = 1;
	size_t offset = sizeof(header);

	size_t data_sz = sizeof(data);

	Elf64_Shdr data_sec = {
		.sh_name      = inc_n(&name_offset, sizeof(data_name)),
		.sh_type      = SHT_PROGBITS,
		.sh_flags     = SHF_WRITE | SHF_ALLOC,
		.sh_offset    = inc_n(&offset, data_sz),
		.sh_size      = data_sz,
		.sh_addralign = 1,
	};

	size_t shstrtab_sz = 1 + sizeof(data_name) + sizeof(shstrtab_name) + sizeof(symtab_name) + sizeof(strtab_name);

	Elf64_Shdr shstrtab_sec = {
		.sh_name      = inc_n(&name_offset, sizeof(shstrtab_name)),
		.sh_type      = SHT_STRTAB,
		.sh_offset    = inc_n(&offset, shstrtab_sz),
		.sh_size      = shstrtab_sz,
		.sh_addralign = 1,
	};

	size_t symtab_sz = sizeof(data_sym) * 2;

	Elf64_Shdr symtab_sec = {
		.sh_name      = inc_n(&name_offset, sizeof(symtab_name)),
		.sh_type      = SHT_SYMTAB,
		.sh_offset    = inc_n(&offset, symtab_sz),
		.sh_size      = symtab_sz,
		.sh_addralign = 8,
		.sh_entsize   = sizeof(data_sym),
		.sh_link      = 4,
		.sh_info      = 1,
	};

	size_t strtab_sz = 1 + sizeof(data_sym_name);

	Elf64_Shdr strtab_sec = {
		.sh_name      = inc_n(&name_offset, sizeof(strtab_name)),
		.sh_type      = SHT_STRTAB,
		.sh_offset    = inc_n(&offset, strtab_sz),
		.sh_size      = strtab_sz,
		.sh_addralign = 1,
	};

	header.e_shoff = offset;

	FILE *elf = fopen("out.o", "wb");
	if (!elf) return 1;

	fwrite(&header, sizeof(header), 1, elf);

	fwrite(&data, sizeof(data), 1, elf);
	
	fputc(0, elf);
	fwrite(data_name, 1, sizeof(data_name), elf);
	fwrite(shstrtab_name, 1, sizeof(shstrtab_name), elf);
	fwrite(symtab_name, 1, sizeof(symtab_name), elf);
	fwrite(strtab_name, 1, sizeof(strtab_name), elf);

	Elf64_Sym undef_sym = {0};
	fwrite(&undef_sym, sizeof(undef_sym), 1, elf);
	fwrite(&data_sym, sizeof(data_sym), 1, elf);

	fputc(0, elf);
	fwrite(data_sym_name, 1, sizeof(data_sym_name), elf);

	Elf64_Shdr undef_sec = {0};
	fwrite(&undef_sec, sizeof(undef_sec), 1, elf);
	fwrite(&data_sec, sizeof(data_sec), 1, elf);
	fwrite(&shstrtab_sec, sizeof(shstrtab_sec), 1, elf);
	fwrite(&symtab_sec, sizeof(symtab_sec), 1, elf);
	fwrite(&strtab_sec, sizeof(strtab_sec), 1, elf);

	if (fclose(elf) < 0) return 1;

	return 0;
}

