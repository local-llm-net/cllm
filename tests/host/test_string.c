/* Compare the kernel functions with the host libc, including writes outside n. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int cllm_strcmp(const char*, const char*);
int cllm_strncmp(const char*, const char*, size_t);
char* cllm_strncpy(char*, const char*, size_t);
int cllm_memcmp(const void*, const void*, size_t);
void* cllm_memset(void*, int, size_t);
void* cllm_memcpy(void*, const void*, size_t);

enum { WIDTH = 32, TRIALS = 5000 };

/* Only the sign of a comparison result is specified. */
static int sign(int value) {
    return (value > 0) - (value < 0);
}

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "case %d, n=%zu: %s failed\n", trial, n, #expr); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void check(int trial, const char* a, const char* b, size_t n, int fill) {
    char actual[WIDTH + 2], expected[WIDTH + 2];
    CHECK(sign(cllm_strcmp(a, b)) == sign(strcmp(a, b)));
    CHECK(sign(cllm_strncmp(a, b, n)) == sign(strncmp(a, b, n)));
    CHECK(sign(cllm_memcmp(a, b, n)) == sign(memcmp(a, b, n)));

    /* Preserve a guard byte on each side, and check all padding bytes. */
    memset(actual, 0x55, sizeof actual);
    memset(expected, 0x55, sizeof expected);
    CHECK(cllm_strncpy(actual + 1, a, n) == actual + 1);
    strncpy(expected + 1, a, n);
    CHECK(memcmp(actual, expected, sizeof actual) == 0);

    CHECK(cllm_memset(actual + 1, fill, n) == actual + 1);
    memset(expected + 1, fill, n);
    CHECK(memcmp(actual, expected, sizeof actual) == 0);

    CHECK(cllm_memcpy(actual + 1, b, n) == actual + 1);
    memcpy(expected + 1, b, n);
    CHECK(memcmp(actual, expected, sizeof actual) == 0);
}

int main(void) {
    /* Even the empty strings have n readable bytes for memcmp and memcpy. */
    static const char empty[WIDTH] = "";
    static const char high[WIDTH] = "a\x80";
    static const char low[WIDTH] = "a\x7f";
    check(0, empty, empty, WIDTH, 0);
    check(1, high, low, 0, 1);
    check(2, high, low, 1, -1);
    check(3, high, low, 2, 0x180);
    check(4, low, high, WIDTH, 0xff);
    check(5, "x\0a", "x\0b", 3, 42);

    srand(22);
    for (int i = 0; i < TRIALS; ++i) {
        char a[WIDTH + 1], b[WIDTH + 1];
        for (size_t j = 0; j < WIDTH; ++j) {
            a[j] = (char)(rand() % 256);
            b[j] = (char)(rand() % 256);
        }
        a[WIDTH] = b[WIDTH] = '\0';
        a[rand() % (WIDTH + 1)] = '\0';
        memcpy(b, a, rand() % (WIDTH + 1));
        size_t n = rand() % (WIDTH + 1);
        check(i + 6, a, b, n, rand());
    }
    printf("String tests passed (6 fixed, %d randomized)\n", TRIALS);
    return 0;
}
