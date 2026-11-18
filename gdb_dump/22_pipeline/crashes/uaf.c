#include <stdlib.h>
int main(void) { int *p = malloc(16); free(p); *p = 42; return 0; }
