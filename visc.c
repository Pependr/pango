#define ASSEMBLER_IMPLEMENTATION
#include "assembler.h"


int main() {
    assembler_s as = {0};
    asm_init(&as, 1);

    asm_push_byte(&as, 0xc3);

    asm_run(&as, 0);

    asm_destroy(&as);

    return 0;
}
