void copy_strided(const int* source, int* out, int count, int stride, int offset) {
    for (int i = 0; i < count; ++i) {
        int index = stride * i + offset;
        out[i] = source[index];
    }
}
