void nested(int n, int m, int* out) {
    for (int outer = 0; outer < n; ++outer) {
        for (int inner = 0; inner < m; ++inner) {
            int relative = outer * 4;
            int derived = relative + 1;
            int absolute = m + 3;
            *out = derived + inner + absolute;
        }
    }
}
