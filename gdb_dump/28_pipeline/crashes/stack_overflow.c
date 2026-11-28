static void recurse(int n) { char buf[64]; buf[0] = n; recurse(n + 1); }
int main(void) { recurse(0); return 0; }
