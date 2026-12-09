void operands(int x, int divisor, int limit, volatile int* p) {
    int base = x + 3;
    int phase = 0;

    for (int i = 0; i < limit; ++i) {
        int seed = base * 4;
        int derived = seed + 1;
        int quotient = derived / divisor;
        int loaded = *p;
        *p = loaded + quotient + i + phase;
        phase = 1;
    }
}
