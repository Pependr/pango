#include <stdio.h>
#include <unistd.h>


int main() {
	int page_size = sysconf(_SC_PAGE_SIZE);
	if (page_size < 0) return 1;

	printf("%dUL\n", page_size);

	return 0;
}

